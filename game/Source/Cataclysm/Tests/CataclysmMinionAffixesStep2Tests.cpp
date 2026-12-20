// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Step 2 of the minion defence work, 2026-12-19, ruled by the coordinating session: two affix rows.
 *
 * "Flat minion all resistances" (`minion_all_resistances`): a summoner's points added to each of its minions' resistance
 * to every damage type, in the resistance step beside the share "Summoned minions inherit 10%-25% of your armor and
 * resistances" gives, the attacker's penetration applying and the minion's own cap of 70 holding the sum.
 *
 * "Flat minion life leech" (`minion_life_leech`): a minion's or a thrall's blow pays THE MINION that per cent of the
 * damage it dealt as health, over the minion's own leech time, from `UCataclysmLeech::NoteMinionHit`, beside Shared
 * Leech, which pays the commander.
 */
namespace CataclysmMinionAffixesStep2Test
{
	using Vital = UCataclysmVitalAttributeSet;
	using Resist = UCataclysmResistanceAttributeSet;

	constexpr float M = 100.0f;
	const TCHAR* const ResistanceKey = TEXT("Stat_Flat_minion_all_resistances");
	const TCHAR* const LeechKey = TEXT("Stat_Flat_minion_life_leech");

	/** A living summoner: combat, vital and typed resistance sets, 1,000 health. */
	struct FStep2Summoner
	{
		FStep2Summoner(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			Actor->SetActorLocation(Where);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1'000.0f);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1'000.0f);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** A character a minion can strike: vitals, combat and both resistance sets, 10,000 health. */
	struct FStep2Target
	{
		FStep2Target(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			Actor->SetActorLocation(Where);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmAllResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 10'000.0f);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 10'000.0f);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	const FCataclysmAffixRow* AffixRow(const TCHAR* Key)
	{
		const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
		return Affixes ? Affixes->FindRow<FCataclysmAffixRow>(FName(Key), TEXT("MinionAffixesStep2"), false) : nullptr;
	}

	/** A +0 ring carrying this affix at its top tier and top roll. */
	FCataclysmItem TopRing(const TCHAR* Affix)
	{
		FCataclysmItem Ring;
		Ring.Base = FName(TEXT("Ring_Band"));
		Ring.GearLevel = 0;
		FCataclysmRolledAffix Rolled;
		Rolled.Affix = FName(Affix);
		Rolled.Tier = UCataclysmItemValues::MaxAffixTier;
		Rolled.Roll = 1.0f;
		Ring.Affixes.Add(Rolled);
		return Ring;
	}

	/** What one such ring grants, as stat lines. */
	TMap<FName, FCataclysmStatInputs> TopRingLines(const TCHAR* Affix)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Row : UCataclysmItemModifiers::ModifiersFor(
				 TopRing(Affix), UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable()))
		{
			Lines.FindOrAdd(Row.Key).Modifiers = Row.Value;
		}
		return Lines;
	}

	/** A stat line with this base and one flat modifier per figure, as several items each rolling the stat would give. */
	FCataclysmStatInputs LineOf(const TArray<float>& Figures, float Base = 0.0f)
	{
		FCataclysmStatInputs Line;
		Line.Base = Base;
		for (const float Figure : Figures)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::GearAffix;
			Flat.Value = Figure;
			Line.Modifiers.Add(Flat);
		}
		return Line;
	}

	/** The top of a row's T7 band, at +0. */
	int32 TopOf(const FCataclysmAffixRow& Row)
	{
		int32 Low = 0;
		int32 High = 0;
		Row.TierRange(UCataclysmItemValues::MaxAffixTier, Low, High);
		return High;
	}

	float HealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		return System ? System->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
	}

	float MaximumOf(const AActor* Who)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		return System ? System->GetNumericAttribute(Vital::GetMaxHealthAttribute()) : -1.0f;
	}

	/** An enemy striker of 100 attack damage that cannot critically strike, at `Where`. */
	ACataclysmEnemyCharacter* StrikerAt(FAutomationTestBase& Test, UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Striker =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Striker);
		if (!Test.TestNotNull(TEXT("set-up: a striker"), System))
		{
			return nullptr;
		}
		Striker->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Striker->SetHealth(1'000'000.0f);
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
		return Striker;
	}

	/** A follower of `Summoner`'s of `TypeName`, at a million health so no blow here kills it. */
	ACataclysmMinion* SturdyFollower(AActor* Summoner, const FVector& Where, const TCHAR* TypeName)
	{
		ACataclysmMinion* Follower = ACataclysmMinion::Spawn(Summoner, Where, 60.0f, false, TypeName);
		if (UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Follower))
		{
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1'000'000.0f);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1'000'000.0f);
		}
		return Follower;
	}

	/** The health one War blow of 100 from `Striker` costs `Follower`, struck again if evaded; -1 when twenty are. */
	float WarBlowLoss(FAutomationTestBase& Test, AActor* Striker, AActor* Follower)
	{
		FCataclysmHitDelivery War;
		War.DamageType = FName(TEXT("War"));
		for (int32 Try = 0; Try < 20; ++Try)
		{
			const float Was = HealthOf(Follower);
			FCataclysmDamageResult Resolved;
			UCataclysmSkillEffects::ApplyHit(Striker, Follower, 100.0f, FGameplayTagContainer(), War, &Resolved);
			if (!Resolved.bEvaded)
			{
				return Was - HealthOf(Follower);
			}
		}
		Test.AddError(TEXT("twenty blows were all evaded"));
		return -1.0f;
	}

	/**
	 * Leech from the affix on a follower of `TypeName`: two summoners, one holding a top ring of the affix and one holding
	 * nothing. Each one's follower strikes a target once through its own attack. The holder's follower is owed the ring's
	 * per cent of what the blow took, as one health payment, and is paid a third of it in a second and all of it in three;
	 * the holder is paid nothing from it. THE CONTROL: the plain summoner's follower is owed nothing. Prints `Label`.
	 */
	void LeechesFromTheRing(FAutomationTestBase& Test, const TCHAR* TypeName, const TCHAR* Label)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FCataclysmAffixRow* Row = AffixRow(LeechKey);
		if (!Test.TestNotNull(TEXT("set-up: the affix is a row of the affix table. If missing, DT_Affixes may be older "
								   "than game/Data/Affixes.csv"),
							  Row))
		{
			return;
		}
		FStep2Summoner Holding(World, FVector::ZeroVector);
		FStep2Summoner Plain(World, FVector(0.0f, 40.0f * M, 0.0f));
		FStep2Target StruckByHeld(World, FVector(3.0f * M, 0.0f, 0.0f));
		FStep2Target StruckByBare(World, FVector(3.0f * M, 40.0f * M, 0.0f));
		Holding.AbilitySystem->SetStatInputs(TopRingLines(LeechKey));
		ACataclysmMinion* Held =
			ACataclysmMinion::Spawn(Holding.Actor, FVector(2.0f * M, 0.0f, 0.0f), 60.0f, false, TypeName);
		ACataclysmMinion* Bare =
			ACataclysmMinion::Spawn(Plain.Actor, FVector(2.0f * M, 40.0f * M, 0.0f), 60.0f, false, TypeName);
		UCataclysmAbilitySystemComponent* HeldSystem =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Held));
		UCataclysmAbilitySystemComponent* BareSystem =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Bare));
		if (!Test.TestNotNull(*FString::Printf(TEXT("set-up: a %s of the holder's. If missing, DT_MinionTypes may be "
													"older than game/Data/MinionTypes.csv"), TypeName),
							  HeldSystem)
			|| !Test.TestNotNull(TEXT("set-up: one of the plain summoner's"), BareSystem))
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			if (IsValid(Held)) { Held->Destroy(); }
			if (IsValid(Bare)) { Bare->Destroy(); }
		};

		Held->AttackTarget(StruckByHeld.Actor);
		Bare->AttackTarget(StruckByBare.Actor);
		const float Took = 10'000.0f - HealthOf(StruckByHeld.Actor);
		const float Percent = static_cast<float>(TopOf(*Row));
		const float Owed = Took * Percent / 100.0f;
		const int32 HeldPayments = HeldSystem->GetLeechPayments().Num();
		const bool bHealth = HeldPayments == 1 && HeldSystem->GetLeechPayments()[0].Pool == ECataclysmLeechPool::Health;
		const float Remaining = HeldPayments == 1 ? HeldSystem->GetLeechPayments()[0].Remaining : -1.0f;
		const float SecondsLeft = HeldPayments == 1 ? HeldSystem->GetLeechPayments()[0].SecondsLeft : -1.0f;
		const int32 BarePayments = BareSystem->GetLeechPayments().Num();
		const int32 HolderPayments = Holding.AbilitySystem->GetLeechPayments().Num();

		// THE PAYOUT, OVER THE FOLLOWER'S OWN LEECH TIME, from half its health.
		const float Half = MaximumOf(Held) * 0.5f;
		HeldSystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Half);
		UCataclysmLeech::PayOutStep(Held, 1.0f);
		const float AfterOne = HealthOf(Held);
		UCataclysmLeech::PayOutStep(Held, 1.0f);
		UCataclysmLeech::PayOutStep(Held, 1.0f);
		const float AfterThree = HealthOf(Held);
		Test.AddInfo(FString::Printf(TEXT("%s: the T7 top is %.0f; the blow took %.3f; owed %.3f; payments %d (remaining "
										  "%.3f over %.2f s); from %.3f, %.3f after a second and %.3f after three; the "
										  "plain summoner's follower has %d; the holder has %d"),
									 Label, Percent, Took, Owed, HeldPayments, Remaining, SecondsLeft, Half, AfterOne,
									 AfterThree, BarePayments, HolderPayments));

		Test.TestTrue(TEXT("set-up: the follower's blow took health"), Took > 0.0f);
		Test.TestTrue(TEXT("set-up: the follower is commanded by its summoner"),
					  UCataclysmCommand::CommanderOf(Held) == Holding.Actor);
		if (!Test.TestEqual(TEXT("THE FOLLOWER IS OWED ONE PAYMENT"), HeldPayments, 1))
		{
			return;
		}
		Test.TestTrue(TEXT("A HEALTH PAYMENT"), bHealth);
		Test.TestEqual(TEXT("OF THE RING'S PER CENT OF WHAT THE BLOW TOOK"), Remaining, Owed, 0.001f);
		Test.TestEqual(TEXT("OVER THE FOLLOWER'S OWN LEECH TIME, THREE SECONDS"), SecondsLeft,
					   UCataclysmLeech::PayoutSeconds, 0.001f);
		Test.TestEqual(TEXT("A THIRD OF IT ARRIVES IN THE FIRST SECOND"), AfterOne, Half + Owed / 3.0f, 0.01f);
		Test.TestEqual(TEXT("ALL OF IT IN THREE"), AfterThree, Half + Owed, 0.01f);
		Test.TestEqual(TEXT("THE SUMMONER IS PAID NOTHING FROM IT"), HolderPayments, 0);
		Test.TestEqual(TEXT("CONTROL: A FOLLOWER OF A SUMMONER HOLDING NOTHING IS OWED NOTHING"), BarePayments, 0);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAffixesStep2RowsTest,
	"Cataclysm.MinionAffixesStep2.TheTwoRowsAreTheRuledAffixes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The two rows, read from the affix table: stat, position, slots and T1 and T7 bands, as ruled on 2026-12-19. The
 * resistance rolls where step 1's defence rows roll, and the leech where its ailment chances roll.
 */
bool FCataclysmMinionAffixesStep2RowsTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAffixesStep2Test;

	struct FExpected
	{
		const TCHAR* Key;
		const TCHAR* Stat;
		const TCHAR* Slots;
		int32 T1Low;
		int32 T1High;
		int32 T7Low;
		int32 T7High;
	};
	const FExpected Expected[] = {
		{ResistanceKey, TEXT("minion_all_resistances"), TEXT("Belt, Boots, Chest, Head, Pants, Ring, Shoulders"), 5, 7,
		 23, 25},
		{LeechKey, TEXT("minion_life_leech"), TEXT("Gloves, Necklace, Relic, Ring, Weapon"), 1, 2, 13, 14},
	};
	for (const FExpected& Each : Expected)
	{
		const FCataclysmAffixRow* Row = AffixRow(Each.Key);
		if (!TestNotNull(*FString::Printf(TEXT("%s is a row of the affix table. If missing, DT_Affixes may be older "
											   "than game/Data/Affixes.csv"), Each.Key),
						 Row))
		{
			continue;
		}
		int32 Low1 = 0;
		int32 High1 = 0;
		int32 Low7 = 0;
		int32 High7 = 0;
		Row->TierRange(1, Low1, High1);
		Row->TierRange(UCataclysmItemValues::MaxAffixTier, Low7, High7);
		TestEqual(*FString::Printf(TEXT("%s rolls %s"), Each.Key, Each.Stat), Row->Stat, FString(Each.Stat));
		TestEqual(*FString::Printf(TEXT("%s is a suffix"), Each.Key), Row->Position, FString(TEXT("suffix")));
		TestEqual(*FString::Printf(TEXT("%s rolls on %s"), Each.Key, Each.Slots), Row->AllowedSlots, FString(Each.Slots));
		TestEqual(*FString::Printf(TEXT("%s's ValueKind is flat"), Each.Key), Row->ValueKind, FString(TEXT("flat")));
		TestTrue(*FString::Printf(TEXT("%s is a percentage"), Each.Key), Row->Percent);
		TestTrue(*FString::Printf(TEXT("%s's T1 is %d to %d"), Each.Key, Each.T1Low, Each.T1High),
				 Low1 == Each.T1Low && High1 == Each.T1High);
		TestTrue(*FString::Printf(TEXT("%s's T7 is %d to %d"), Each.Key, Each.T7Low, Each.T7High),
				 Low7 == Each.T7Low && High7 == Each.T7High);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAffixesStep2ResistTest,
	"Cataclysm.MinionAffixesStep2.AnImpTakesLessOfATypedBlowFromTheAffix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same enemy strikes two imps with a War blow: one of a summoner holding a +0 ring of "Flat minion all resistances"
 * at its top tier and top roll, R points (25 on 2026-12-19), and one of a summoner holding nothing. The first costs
 * (1 - R/100) of the second, R being under the minion's cap of 70. Prints "MINION RESISTANCE".
 */
bool FCataclysmMinionAffixesStep2ResistTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAffixesStep2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FCataclysmAffixRow* Row = AffixRow(ResistanceKey);
	if (!TestNotNull(TEXT("set-up: the affix is a row of the affix table. If missing, DT_Affixes may be older than "
						  "game/Data/Affixes.csv"),
					 Row))
	{
		return false;
	}
	FStep2Summoner Holding(World, FVector::ZeroVector);
	FStep2Summoner Plain(World, FVector(0.0f, 40.0f * M, 0.0f));
	Holding.AbilitySystem->SetStatInputs(TopRingLines(ResistanceKey));
	ACataclysmEnemyCharacter* Striker = StrikerAt(*this, World, FVector(4.0f * M, 20.0f * M, 0.0f));
	ACataclysmMinion* Held = SturdyFollower(Holding.Actor, FVector(3.0f * M, 0.0f, 0.0f), TEXT("Imp"));
	ACataclysmMinion* Bare = SturdyFollower(Plain.Actor, FVector(3.0f * M, 40.0f * M, 0.0f), TEXT("Imp"));
	if (!Striker || !TestNotNull(TEXT("set-up: the holder's Imp"), Held)
		|| !TestNotNull(TEXT("set-up: the plain summoner's Imp"), Bare))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		if (IsValid(Held)) { Held->Destroy(); }
		if (IsValid(Bare)) { Bare->Destroy(); }
	};
	const float Points = UCataclysmDamageCalculation::MinionAllResistancesFromCommander(Held);
	const float WithRing = WarBlowLoss(*this, Striker, Held);
	const float Without = WarBlowLoss(*this, Striker, Bare);
	const float Share = 1.0f - static_cast<float>(TopOf(*Row)) / 100.0f;
	AddInfo(FString::Printf(TEXT("MINION RESISTANCE: the T7 top is %d; the commander's affix reads %.3f; a War blow cost "
								 "the Imp %.3f with the ring and %.3f without (%.4f of it)"),
							TopOf(*Row), Points, WithRing, Without, Without > 0.0f ? WithRing / Without : 0.0f));
	if (!TestTrue(TEXT("set-up: the blow hurt the plain summoner's Imp"), Without > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("PREMISE: THE +0 RING'S TOP ROLL GIVES THE BAND'S TOP"), Points, static_cast<float>(TopOf(*Row)),
			  1.0e-3f);
	TestTrue(TEXT("PREMISE: IT IS UNDER THE MINION'S CAP OF 70"),
			 static_cast<float>(TopOf(*Row)) < UCataclysmDamageCalculation::ResistanceCap);
	TestEqual(TEXT("THE RING'S IMP TAKES (1 - R/100) OF THE BLOW"), WithRing / Without, Share, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAffixesStep2CapTest,
	"Cataclysm.MinionAffixesStep2.TheAffixAndTheInheritedShareSumUnderTheMinionsCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The affix adds to what a minion inherits, and the minion's own cap of 70 holds the sum. The summoner has 40 War
 * resistance and "Summoned minions inherit 25% of your resistances", a share of 10. War blows on an Imp cost, of a blow
 * with nothing: 0.90 with the share alone; 0.65 with the share and 25 points of the affix (35); and 0.30, NOT 0.15, with
 * the share and three items of 25 (85, capped at 70). A Ballista, a placed machine, takes the last blow as the Imp does.
 * Prints "MINION RESISTANCE CAP".
 */
bool FCataclysmMinionAffixesStep2CapTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAffixesStep2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStep2Summoner Summoner(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Striker = StrikerAt(*this, World, FVector(4.0f * M, 0.0f, 0.0f));
	ACataclysmMinion* Imp = SturdyFollower(Summoner.Actor, FVector(3.0f * M, 0.0f, 0.0f), TEXT("Imp"));
	ACataclysmMinion* Ballista = SturdyFollower(Summoner.Actor, FVector(3.0f * M, 3.0f * M, 0.0f), TEXT("Ballista"));
	if (!Striker || !TestNotNull(TEXT("set-up: an Imp"), Imp)
		|| !TestNotNull(TEXT("set-up: a Ballista. If missing, DT_MinionTypes may be older than "
							 "game/Data/MinionTypes.csv"),
						Ballista))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		if (IsValid(Imp)) { Imp->Destroy(); }
		if (IsValid(Ballista)) { Ballista->Destroy(); }
	};
	const FName Affix(UCataclysmDamageCalculation::MinionAllResistancesStat);
	const FName Share(UCataclysmDamageCalculation::MinionDefencesPercentOfYoursStat);
	const auto Lines = [&Summoner, &Affix, &Share](const TArray<float>& AffixFigures)
	{
		TMap<FName, FCataclysmStatInputs> Set;
		Set.Add(Share, LineOf({25.0f}));
		if (AffixFigures.Num() > 0)
		{
			Set.Add(Affix, LineOf(AffixFigures));
		}
		Summoner.AbilitySystem->SetStatInputs(MoveTemp(Set));
	};

	const float Nothing = WarBlowLoss(*this, Striker, Imp);
	const float BallistaNothing = WarBlowLoss(*this, Striker, Ballista);
	Summoner.AbilitySystem->SetNumericAttributeBase(Resist::GetWarResistanceAttribute(), 40.0f);
	Lines({});
	const float ShareAlone = WarBlowLoss(*this, Striker, Imp);
	Lines({25.0f});
	const float WithOne = WarBlowLoss(*this, Striker, Imp);
	Lines({25.0f, 25.0f, 25.0f});
	const float WithThree = WarBlowLoss(*this, Striker, Imp);
	const float BallistaThree = WarBlowLoss(*this, Striker, Ballista);
	const float AffixRead = UCataclysmDamageCalculation::MinionAllResistancesFromCommander(Imp);
	AddInfo(FString::Printf(TEXT("MINION RESISTANCE CAP: a War blow cost the Imp %.3f with nothing, %.3f with the share "
								 "alone (%.4f), %.3f with one item (%.4f), %.3f with three (%.4f; the affix reads %.3f); "
								 "the Ballista %.3f with nothing and %.3f with three (%.4f); cap %.1f"),
							Nothing, ShareAlone, Nothing > 0.0f ? ShareAlone / Nothing : 0.0f, WithOne,
							Nothing > 0.0f ? WithOne / Nothing : 0.0f, WithThree,
							Nothing > 0.0f ? WithThree / Nothing : 0.0f, AffixRead, BallistaNothing, BallistaThree,
							BallistaNothing > 0.0f ? BallistaThree / BallistaNothing : 0.0f,
							UCataclysmDamageCalculation::ResistanceCap));
	if (!TestTrue(TEXT("set-up: the blow hurt the Imp and the Ballista"), Nothing > 0.0f && BallistaNothing > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("PREMISE: THREE ITEMS OF 25 SUM TO 75"), AffixRead, 75.0f, 1.0e-3f);
	TestEqual(TEXT("THE SHARE ALONE: 10 OF RESISTANCE, 0.90 OF THE BLOW"), ShareAlone / Nothing, 0.90f, 0.001f);
	TestEqual(TEXT("THE SHARE AND ONE ITEM OF 25 ADD: 35, 0.65 OF THE BLOW"), WithOne / Nothing, 0.65f, 0.001f);
	TestEqual(TEXT("THE SHARE AND THREE ITEMS: 85 HELD AT THE CAP OF 70, 0.30 OF THE BLOW AND NOT 0.15"),
			  WithThree / Nothing, 0.30f, 0.001f);
	TestEqual(TEXT("A BALLISTA IS HELD THE SAME WAY: 0.30"), BallistaThree / BallistaNothing, 0.30f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAffixesStep2ImpLeechTest,
	"Cataclysm.MinionAffixesStep2.AnImpsBlowHealsTheImpFromTheAffixOverItsLeechTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A summoner holding a +0 ring of "Flat minion life leech" at its top tier and top roll, L per cent (14 on 2026-12-19).
 * Its imp's blow, through the imp's own attack, leaves the imp owed L per cent of what the blow took, paid over three
 * seconds; the summoner is paid nothing from it. THE CONTROL: an imp of a summoner holding nothing is owed nothing.
 * Prints "IMP LEECH".
 */
bool FCataclysmMinionAffixesStep2ImpLeechTest::RunTest(const FString&)
{
	CataclysmMinionAffixesStep2Test::LeechesFromTheRing(*this, TEXT("Imp"), TEXT("IMP LEECH"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAffixesStep2BallistaLeechTest,
	"Cataclysm.MinionAffixesStep2.ABallistasBoltHealsTheBallistaFromTheAffix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same with a Ballista, a placed machine: its bolt lands with the Ballista as the hit's instigator, so the Ballista
 * is the one owed. The coordinating session asked for it as the run's check of that instigator (2026-12-19). Prints
 * "BALLISTA LEECH".
 */
bool FCataclysmMinionAffixesStep2BallistaLeechTest::RunTest(const FString&)
{
	CataclysmMinionAffixesStep2Test::LeechesFromTheRing(*this, TEXT("Ballista"), TEXT("BALLISTA LEECH"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAffixesStep2BothLeechesTest,
	"Cataclysm.MinionAffixesStep2.SharedLeechAndMinionLeechEachPayTheirOwnReceiver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A summoner with 10% minion life leech, 5% Shared Leech and twice the normal leech payout rate. One imp blow that took
 * 200: the summoner is owed 10 over 1.5 seconds, its own rate; the imp is owed 20 over three seconds, ITS OWN leech time,
 * because no player stat reaches a minion (the coordinating session's ruling). Neither is paid the other's. Prints
 * "BOTH LEECHES".
 */
bool FCataclysmMinionAffixesStep2BothLeechesTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAffixesStep2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStep2Summoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Summoner.Actor, FVector(3.0f * M, 0.0f, 0.0f), 60.0f, false,
													TEXT("Imp"));
	UCataclysmAbilitySystemComponent* ImpSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Imp));
	if (!TestNotNull(TEXT("set-up: an Imp"), ImpSystem))
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
	TMap<FName, FCataclysmStatInputs> Lines;
	Lines.Add(FName(UCataclysmLeech::MinionLifeLeechStat), LineOf({10.0f}));
	Lines.Add(FName(UCataclysmLeech::MinionDamageLeechedStat), LineOf({5.0f}));
	Lines.Add(FName(UCataclysmLeech::PayoutRateStat), LineOf({}, 2.0f * UCataclysmLeech::NormalPayoutRate));
	Summoner.AbilitySystem->SetStatInputs(MoveTemp(Lines));
	UCataclysmLeech::NoteMinionHit(ImpSystem, 200.0f);

	const TArray<FCataclysmLeechPayment>& ToSummoner = Summoner.AbilitySystem->GetLeechPayments();
	const TArray<FCataclysmLeechPayment>& ToImp = ImpSystem->GetLeechPayments();
	AddInfo(FString::Printf(TEXT("BOTH LEECHES: the summoner has %d payment(s), %.3f over %.2f s; the imp %d, %.3f over "
								 "%.2f s"),
							ToSummoner.Num(), ToSummoner.Num() ? ToSummoner[0].Remaining : -1.0f,
							ToSummoner.Num() ? ToSummoner[0].SecondsLeft : -1.0f, ToImp.Num(),
							ToImp.Num() ? ToImp[0].Remaining : -1.0f, ToImp.Num() ? ToImp[0].SecondsLeft : -1.0f));
	const bool bSummonerOne = TestEqual(TEXT("THE SUMMONER IS OWED ONE PAYMENT"), ToSummoner.Num(), 1);
	const bool bImpOne = TestEqual(TEXT("THE IMP IS OWED ONE PAYMENT"), ToImp.Num(), 1);
	if (!bSummonerOne || !bImpOne)
	{
		return false;
	}
	TestEqual(TEXT("SHARED LEECH: 5% OF 200 TO THE SUMMONER"), ToSummoner[0].Remaining, 10.0f, 0.001f);
	TestEqual(TEXT("OVER ITS OWN RATE, 1.5 SECONDS"), ToSummoner[0].SecondsLeft, 1.5f, 0.001f);
	TestEqual(TEXT("MINION LIFE LEECH: 10% OF 200 TO THE IMP"), ToImp[0].Remaining, 20.0f, 0.001f);
	TestEqual(TEXT("OVER THE IMP'S OWN LEECH TIME, THREE SECONDS: THE SUMMONER'S RATE DOES NOT REACH IT"),
			  ToImp[0].SecondsLeft, UCataclysmLeech::PayoutSeconds, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionAffixesStep2TooltipTest,
	"Cataclysm.MinionAffixesStep2.TheTooltipSaysWhatTheTwoAffixesDo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The ruled wording, 2026-12-19. "Of their own attacks" says what the leech does not cover: a skill a gadget casts is the
 * player's skill. A +0 ring with each affix at its top tier and top roll; each line begins with its sentence.
 */
bool FCataclysmMinionAffixesStep2TooltipTest::RunTest(const FString&)
{
	using namespace CataclysmMinionAffixesStep2Test;

	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const FCataclysmAffixRow* Resistance = AffixRow(ResistanceKey);
	const FCataclysmAffixRow* Leech = AffixRow(LeechKey);
	if (!TestTrue(TEXT("set-up: both tables and both rows. If a row is missing, DT_Affixes may be older than "
					   "game/Data/Affixes.csv"),
				  Bases && Affixes && Resistance && Leech))
	{
		return false;
	}
	const FCataclysmItem ResistanceRing = TopRing(ResistanceKey);
	const FCataclysmItem LeechRing = TopRing(LeechKey);
	const FString ResistanceLine =
		UCataclysmItemTooltip::AffixLine(ResistanceRing.Affixes[0], ResistanceRing, Bases, Affixes);
	const FString LeechLine = UCataclysmItemTooltip::AffixLine(LeechRing.Affixes[0], LeechRing, Bases, Affixes);
	const FString ResistanceSentence =
		FString::Printf(TEXT("Minions have +%d%% to all resistances"), TopOf(*Resistance));
	const FString LeechSentence =
		FString::Printf(TEXT("Minions leech %d%% of the damage of their own attacks as life"), TopOf(*Leech));
	AddInfo(FString::Printf(TEXT("MINION AFFIX LINES: \"%s\" and \"%s\""), *ResistanceLine, *LeechLine));

	TestTrue(*FString::Printf(TEXT("THE RESISTANCE LINE BEGINS \"%s\""), *ResistanceSentence),
			 ResistanceLine.StartsWith(ResistanceSentence, ESearchCase::CaseSensitive));
	TestTrue(*FString::Printf(TEXT("THE LEECH LINE BEGINS \"%s\""), *LeechSentence),
			 LeechLine.StartsWith(LeechSentence, ESearchCase::CaseSensitive));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
