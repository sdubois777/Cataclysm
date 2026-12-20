// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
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
 * Step 1 of the minion defence work, 2026-12-19. The owner made minion gear the priority; the coordinating session
 * accepted ten affix rows as judgements: the eight minion ailment chances the first three did not cover, minion life
 * regeneration every ten seconds, and minion damage taken reduction, summed and capped at 50. The last two roll new
 * stats in whole numbers, because an affix rolls whole numbers of at least 1 (issue #2883).
 *
 * The eight chances: each stat is read by `UCataclysmAilments::MinionChancesFor`, which the stat exemption probes check
 * stat by stat. One of them, poison, is carried from a real ring through an imp's blow here, its roll pinned either side
 * of the ring's figure (`AnImpsBlowPoisonsFromTheAffixOnItsSummonersRing`).
 */
namespace CataclysmMinionDefenceAffixesTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Army = UCataclysmNecromancerArmy;

	constexpr float M = 100.0f;

	/** A bare summoner with combat and vital sets, at `Where`. */
	struct FDefenceSummoner
	{
		FDefenceSummoner(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			Actor->SetActorLocation(Where);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** The affix table's row, or null. */
	const FCataclysmAffixRow* AffixRow(const TCHAR* Key)
	{
		const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
		return Affixes ? Affixes->FindRow<FCataclysmAffixRow>(FName(Key), TEXT("MinionDefenceAffixes"), false) : nullptr;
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

	/** A flat stat line of one modifier per figure, as several items each rolling the stat would give. */
	FCataclysmStatInputs FlatsOf(const TArray<float>& Figures)
	{
		FCataclysmStatInputs Line;
		Line.Base = 0.0f;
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

	/** Health after `Follower`, set to half its maximum, takes one army step of a second. */
	float HalfThenOneSecond(AActor* Follower)
	{
		UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Follower);
		const float Maximum = System->GetNumericAttribute(Vital::GetMaxHealthAttribute());
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Maximum * 0.5f);
		Army::Step(Follower, 1.0f);
		return System->GetNumericAttribute(Vital::GetHealthAttribute());
	}

	float MaximumOf(const AActor* Follower)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Follower);
		return System ? System->GetNumericAttribute(Vital::GetMaxHealthAttribute()) : -1.0f;
	}

	float HealthOf(const AActor* Follower)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Follower);
		return System ? System->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
	}

	/**
	 * Regeneration from the affix on a follower of `TypeName`: two summoners, one holding a top ring of the affix and
	 * one holding nothing, each with one follower at half health, one army step of a second each. Prints `Label`.
	 */
	void RegeneratesFromTheRing(FAutomationTestBase& Test, const TCHAR* TypeName, const TCHAR* Label, bool bMachine)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FCataclysmAffixRow* Row = AffixRow(TEXT("Stat_Flat_minion_life_regeneration_every_ten_seconds"));
		if (!Test.TestNotNull(TEXT("set-up: the affix is a row of the affix table. If missing, DT_Affixes may be older "
								   "than game/Data/Affixes.csv"),
							  Row))
		{
			return;
		}

		FDefenceSummoner Holding(World, FVector::ZeroVector);
		FDefenceSummoner Plain(World, FVector(0.0f, 20.0f * M, 0.0f));
		Holding.AbilitySystem->SetStatInputs(TopRingLines(TEXT("Stat_Flat_minion_life_regeneration_every_ten_seconds")));
		ACataclysmMinion* Held = ACataclysmMinion::Spawn(Holding.Actor, FVector(3.0f * M, 0.0f, 0.0f), 60.0f, false,
														 TypeName);
		ACataclysmMinion* Bare = ACataclysmMinion::Spawn(Plain.Actor, FVector(3.0f * M, 20.0f * M, 0.0f), 60.0f, false,
														 TypeName);
		if (!Test.TestNotNull(*FString::Printf(TEXT("set-up: a %s of the holder's. If missing, DT_MinionTypes may be "
													"older than game/Data/MinionTypes.csv"), TypeName),
							  Held)
			|| !Test.TestNotNull(TEXT("set-up: one of the plain summoner's"), Bare))
		{
			return;
		}
		ON_SCOPE_EXIT
		{
			if (IsValid(Held)) { Held->Destroy(); }
			if (IsValid(Bare)) { Bare->Destroy(); }
		};

		const float Maximum = MaximumOf(Held);
		const float HeldAfter = HalfThenOneSecond(Held);
		const float BareAfter = HalfThenOneSecond(Bare);
		// THE FIGURE THE CODE SHOULD GIVE, from the tier cell rather than typed: the top roll of a +0 ring is the band's
		// top, a per cent every ten seconds, so a tenth of it each second.
		const float Expected = Maximum * 0.5f + Maximum * static_cast<float>(TopOf(*Row)) / 10.0f / 100.0f;
		Test.AddInfo(FString::Printf(TEXT("%s: the T7 top is %d every ten seconds; maximum %.3f; after a second at half, "
										  "%.3f with the ring (expected %.3f) and %.3f without"),
									 Label, TopOf(*Row), Maximum, HeldAfter, Expected, MaximumOf(Bare) * 0.5f));

		Test.TestTrue(TEXT("set-up: the follower is commanded by its summoner"),
					  UCataclysmCommand::CommanderOf(Held) == Holding.Actor);
		Test.TestEqual(TEXT("set-up: the follower is a machine exactly when this case says"), Held->IsDeployable(),
					   bMachine);
		Test.TestFalse(TEXT("set-up: it is not a permanent minion, so Mending Dead's row could not be what reaches it"),
					   Army::IsPermanentMinion(Held));
		Test.TestTrue(TEXT("set-up: the band's top is above nought"), TopOf(*Row) > 0);
		Test.TestEqual(TEXT("A FOLLOWER OF A SUMMONER HOLDING THE RING REGAINS A TENTH OF ITS TOP EACH SECOND"), HeldAfter,
					   Expected, 0.01f);
		Test.TestEqual(TEXT("CONTROL: ONE WHOSE SUMMONER HOLDS NOTHING STAYS AT HALF"), BareAfter,
					   MaximumOf(Bare) * 0.5f, 0.01f);
	}

	/** A character an imp can strike: vitals, combat and both resistance sets, 10,000 health. */
	struct FDefenceTarget
	{
		FDefenceTarget(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			Actor->SetActorLocation(Where);
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			UCataclysmVitalAttributeSet* NewVitals = NewObject<UCataclysmVitalAttributeSet>(Actor);
			UCataclysmCombatAttributeSet* NewCombat = NewObject<UCataclysmCombatAttributeSet>(Actor);
			UCataclysmResistanceAttributeSet* NewResist = NewObject<UCataclysmResistanceAttributeSet>(Actor);
			UCataclysmAllResistanceAttributeSet* NewAllResist = NewObject<UCataclysmAllResistanceAttributeSet>(Actor);
			AbilitySystem->AddAttributeSetSubobject(NewVitals);
			AbilitySystem->AddAttributeSetSubobject(NewCombat);
			AbilitySystem->AddAttributeSetSubobject(NewResist);
			AbilitySystem->AddAttributeSetSubobject(NewAllResist);
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 10'000.0f);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 10'000.0f);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** The running poison on `Who`, or null. */
	const FActiveGameplayEffect* PoisonOn(const AActor* Who)
	{
		const FGameplayTag Poison =
			FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison")), /*ErrorIfNotFound=*/false);
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		if (!System || !Poison.IsValid())
		{
			return nullptr;
		}
		const TArray<FActiveGameplayEffectHandle> Handles = System->GetActiveEffects(
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Poison)));
		return Handles.Num() > 0 ? System->GetActiveGameplayEffect(Handles[0]) : nullptr;
	}

	/** One blow of a fresh imp of `Summoner`'s on `Target`; whether a poison it laid runs there after. */
	bool AnImpsBlowPoisons(AActor* Summoner, AActor* Target)
	{
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner, Target->GetActorLocation() - FVector(1.0f * M, 0.0f, 0.0f), /*Lifetime=*/20.0f,
			/*bBurns=*/false, TEXT("Imp"));
		if (!Imp)
		{
			return false;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		Imp->AttackTarget(Target);
		const FActiveGameplayEffect* Laid = PoisonOn(Target);
		return Laid
			&& (Laid->Spec.GetContext().GetInstigator() == Imp || Laid->Spec.GetContext().GetEffectCauser() == Imp);
	}

	/** The health one blow from `Striker` costs `Imp`, struck again if evaded; -1 when twenty are evaded. */
	float LandedLoss(FAutomationTestBase& Test, AActor* Striker, AActor* Imp)
	{
		for (int32 Try = 0; Try < 20; ++Try)
		{
			const float Was = HealthOf(Imp);
			FCataclysmDamageResult Resolved;
			UCataclysmSkillEffects::ApplyHit(Striker, Imp, 100.0f, FGameplayTagContainer(), FCataclysmHitDelivery(),
											 &Resolved);
			if (!Resolved.bEvaded)
			{
				return Was - HealthOf(Imp);
			}
		}
		Test.AddError(TEXT("twenty blows were all evaded"));
		return -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDefenceAffixesRowsTest,
	"Cataclysm.MinionDefenceAffixes.TheTenRowsAreTheRuledAffixes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The ten rows, read from the affix table: each one's stat, position, slots and its T1 and T7 bands, as the coordinating
 * session accepted them on 2026-12-19. Every one is a percentage.
 */
bool FCataclysmMinionDefenceAffixesRowsTest::RunTest(const FString&)
{
	using namespace CataclysmMinionDefenceAffixesTest;

	struct FExpected
	{
		const TCHAR* Key;
		const TCHAR* Stat;
		const TCHAR* Position;
		const TCHAR* Slots;
		int32 T1Low;
		int32 T1High;
		int32 T7Low;
		int32 T7High;
	};
	const TCHAR* Attack = TEXT("Gloves, Necklace, Relic, Ring, Weapon");
	const TCHAR* Defence = TEXT("Belt, Boots, Chest, Head, Pants, Ring, Shoulders");
	const FExpected Expected[] = {
		{TEXT("Stat_Flat_minion_chance_to_poison"), TEXT("minion_poison_chance"), TEXT("suffix"), Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_chance_to_disease"), TEXT("minion_disease_chance"), TEXT("suffix"), Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_chance_to_apply_void_splinter"), TEXT("minion_void_splinter_chance"), TEXT("suffix"),
		 Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_chance_to_madden"), TEXT("minion_madness_chance"), TEXT("suffix"), Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_chance_to_cripple"), TEXT("minion_cripple_chance"), TEXT("suffix"), Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_chance_to_weaken"), TEXT("minion_weaken_chance"), TEXT("suffix"), Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_chance_to_shred"), TEXT("minion_shred_chance"), TEXT("suffix"), Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_chance_to_stun"), TEXT("minion_stun_chance"), TEXT("suffix"), Attack, 5, 7, 23, 25},
		{TEXT("Stat_Flat_minion_life_regeneration_every_ten_seconds"),
		 TEXT("minion_health_regen_percent_per_ten_seconds"), TEXT("suffix"), Defence, 2, 3, 14, 15},
		{TEXT("Stat_Flat_minion_damage_taken_reduction"), TEXT("minion_damage_taken_reduction"), TEXT("prefix"), Defence,
		 3, 4, 15, 16},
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
		TestEqual(*FString::Printf(TEXT("%s is a %s"), Each.Key, Each.Position), Row->Position, FString(Each.Position));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDefenceAffixesRegenTest,
	"Cataclysm.MinionDefenceAffixes.AMinionThatIsNotPermanentRegeneratesFromTheAffix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A summoner holding a +0 ring with "Flat minion life regeneration every ten seconds" at its top tier and top roll. Its
 * imp, not a permanent minion, at half health regains the band's top / 10 per cent of its maximum in one army step of a
 * second. THE CONTROL: an imp of a summoner holding nothing stays at half. Prints "MINION REGENERATION".
 */
bool FCataclysmMinionDefenceAffixesRegenTest::RunTest(const FString&)
{
	CataclysmMinionDefenceAffixesTest::RegeneratesFromTheRing(*this, TEXT("Imp"), TEXT("MINION REGENERATION"),
															  /*bMachine=*/false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDefenceAffixesMachineRegenTest,
	"Cataclysm.MinionDefenceAffixes.APlacedMachineRegeneratesFromTheAffix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same with a Ballista, a placed machine. Ruled 2026-12-19 under the owner's consistency rule: the affix says
 * minions, and a machine already takes the minion damage taken rows, so a player should not have to test whether the
 * regeneration reaches it. Until this change the army step left a machine before regeneration. Prints "MACHINE
 * REGENERATION".
 */
bool FCataclysmMinionDefenceAffixesMachineRegenTest::RunTest(const FString&)
{
	CataclysmMinionDefenceAffixesTest::RegeneratesFromTheRing(*this, TEXT("Ballista"), TEXT("MACHINE REGENERATION"),
															  /*bMachine=*/true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDefenceAffixesReductionTest,
	"Cataclysm.MinionDefenceAffixes.TheReductionCutsAMinionsBlowAndMultipliesWithGravePact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same enemy strikes the same imp three times through `UCataclysmSkillEffects::ApplyHit`: with nothing; with a +0
 * ring of "Flat minion damage taken reduction" at its top tier and top roll, R per cent (16 on 2026-12-19), the blow
 * costs (1 - R/100) of the first; and with that ring and Grave Pact's 30% less on `minion_damage_taken`, it costs
 * (1 - R/100) x 0.7, the two multiplying (the coordinating session's judgement). The enemy cannot critically strike.
 * Prints "MINION REDUCTION".
 */
bool FCataclysmMinionDefenceAffixesReductionTest::RunTest(const FString&)
{
	using namespace CataclysmMinionDefenceAffixesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FCataclysmAffixRow* Row = AffixRow(TEXT("Stat_Flat_minion_damage_taken_reduction"));
	if (!TestNotNull(TEXT("set-up: the affix is a row of the affix table. If missing, DT_Affixes may be older than "
						  "game/Data/Affixes.csv"),
					 Row))
	{
		return false;
	}

	FDefenceSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Striker =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(4.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator);
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Summoner.Actor, FVector(3.0f * M, 0.0f, 0.0f), 60.0f, false,
													TEXT("Imp"));
	UAbilitySystemComponent* StrikerSystem = UCataclysmTargeting::AbilitySystemOf(Striker);
	UAbilitySystemComponent* ImpSystem = UCataclysmTargeting::AbilitySystemOf(Imp);
	if (!TestNotNull(TEXT("set-up: a striker"), StrikerSystem) || !TestNotNull(TEXT("set-up: an Imp"), ImpSystem))
	{
		return false;
	}
	Striker->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Striker->SetHealth(1'000'000.0f);
	StrikerSystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	StrikerSystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	ImpSystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1'000'000.0f);
	ImpSystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1'000'000.0f);

	const float Without = LandedLoss(*this, Striker, Imp);
	TMap<FName, FCataclysmStatInputs> Ring = TopRingLines(TEXT("Stat_Flat_minion_damage_taken_reduction"));
	Summoner.AbilitySystem->SetStatInputs(TMap<FName, FCataclysmStatInputs>(Ring));
	const float Reduction = UCataclysmDamageCalculation::MinionDamageTakenReductionPercent(Imp);
	const float WithRing = LandedLoss(*this, Striker, Imp);
	FCataclysmStatModifier GravePact;
	GravePact.Bucket = ECataclysmStatBucket::More;
	GravePact.Source = ECataclysmModifierSource::PassiveKeystone;
	GravePact.Value = -30.0f;
	Ring.FindOrAdd(FName(TEXT("minion_damage_taken"))).Modifiers = {GravePact};
	Summoner.AbilitySystem->SetStatInputs(MoveTemp(Ring));
	const float WithBoth = LandedLoss(*this, Striker, Imp);

	const float Share = 1.0f - static_cast<float>(TopOf(*Row)) / 100.0f;
	AddInfo(FString::Printf(TEXT("MINION REDUCTION: the T7 top is %d; the summoner's reduction reads %.3f; the Imp lost "
								 "%.3f with nothing, %.3f with the ring (%.4f of it), %.3f with the ring and Grave Pact "
								 "(%.4f of it)"),
							TopOf(*Row), Reduction, Without, WithRing, Without > 0.0f ? WithRing / Without : 0.0f,
							WithBoth, Without > 0.0f ? WithBoth / Without : 0.0f));
	if (!TestTrue(TEXT("set-up: the blow hurt the Imp"), Without > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("PREMISE: THE +0 RING'S TOP ROLL GIVES THE BAND'S TOP"), Reduction,
			  static_cast<float>(TopOf(*Row)), 1.0e-3f);
	TestEqual(TEXT("THE RING ALONE: (1 - R/100) OF THE BLOW"), WithRing / Without, Share, 0.001f);
	TestEqual(TEXT("THE RING AND GRAVE PACT: (1 - R/100) x 0.7, THE TWO MULTIPLYING"), WithBoth / Without, Share * 0.7f,
			  0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDefenceAffixesCapTest,
	"Cataclysm.MinionDefenceAffixes.TheReductionIsSummedAndCappedAtFifty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling, 2026-12-19: several items each rolling the reduction must not stack towards
 * immunity, so the rolls sum and the sum is capped at 50. Three flat lines stand for three items. 16 and 16 read 32,
 * so the rolls sum; 16, 16 and 30 read 50, not 62. Prints "MINION REDUCTION CAP".
 */
bool FCataclysmMinionDefenceAffixesCapTest::RunTest(const FString&)
{
	using namespace CataclysmMinionDefenceAffixesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FDefenceSummoner Summoner(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Summoner.Actor, FVector(3.0f * M, 0.0f, 0.0f), 60.0f, false,
													TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: an Imp"), Imp))
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
	const FName Stat(UCataclysmDamageCalculation::MinionDamageTakenReductionStat);

	const float Nothing = UCataclysmDamageCalculation::MinionDamageTakenReductionPercent(Imp);
	TMap<FName, FCataclysmStatInputs> Two;
	Two.Add(Stat, FlatsOf({16.0f, 16.0f}));
	Summoner.AbilitySystem->SetStatInputs(MoveTemp(Two));
	const float TwoItems = UCataclysmDamageCalculation::MinionDamageTakenReductionPercent(Imp);
	TMap<FName, FCataclysmStatInputs> Three;
	Three.Add(Stat, FlatsOf({16.0f, 16.0f, 30.0f}));
	Summoner.AbilitySystem->SetStatInputs(MoveTemp(Three));
	const float ThreeItems = UCataclysmDamageCalculation::MinionDamageTakenReductionPercent(Imp);
	AddInfo(FString::Printf(TEXT("MINION REDUCTION CAP: nothing %.3f; 16 and 16 %.3f; 16, 16 and 30 %.3f; cap %.1f"),
							Nothing, TwoItems, ThreeItems, UCataclysmDamageCalculation::MinionDamageTakenReductionCap));

	TestEqual(TEXT("CONTROL: A SUMMONER HOLDING NONE GIVES NONE"), Nothing, 0.0f, 1.0e-3f);
	TestEqual(TEXT("16 AND 16 SUM TO 32"), TwoItems, 32.0f, 1.0e-3f);
	TestEqual(TEXT("16, 16 AND 30 ARE CAPPED AT 50, NOT 62"), ThreeItems, 50.0f, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDefenceAffixesPoisonTest,
	"Cataclysm.MinionDefenceAffixes.AnImpsBlowPoisonsFromTheAffixOnItsSummonersRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * One of the eight new ailment rows carried all the way: a summoner holding a +0 ring with "Flat minion chance to poison"
 * at its top tier and top roll, C per cent (25 on 2026-12-19), read from the real tables. With the ailment roll pinned at
 * C - 1, a fresh imp's blow poisons its target, laid by the imp. THE CONTROLS: at C + 1 an imp of the same summoner lays
 * none, so it is the ring's C that decides; and at C - 1 an imp of a summoner holding nothing lays none. Critical strikes
 * are pinned off. Prints "MINION POISON AFFIX".
 */
bool FCataclysmMinionDefenceAffixesPoisonTest::RunTest(const FString&)
{
	using namespace CataclysmMinionDefenceAffixesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FCataclysmAffixRow* Row = AffixRow(TEXT("Stat_Flat_minion_chance_to_poison"));
	if (!TestNotNull(TEXT("set-up: the affix is a row of the affix table. If missing, DT_Affixes may be older than "
						  "game/Data/Affixes.csv"),
					 Row))
	{
		return false;
	}

	FDefenceSummoner Holding(World, FVector::ZeroVector);
	FDefenceSummoner Plain(World, FVector(0.0f, 40.0f * M, 0.0f));
	FDefenceTarget UnderTheChance(World, FVector(3.0f * M, 0.0f, 0.0f));
	FDefenceTarget OverTheChance(World, FVector(3.0f * M, 10.0f * M, 0.0f));
	FDefenceTarget StruckByPlain(World, FVector(3.0f * M, 40.0f * M, 0.0f));
	Holding.AbilitySystem->SetStatInputs(TopRingLines(TEXT("Stat_Flat_minion_chance_to_poison")));
	const float Chance = static_cast<float>(TopOf(*Row));
	FGameplayTagContainer ImpTags;
	ImpTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Minion"))));
	const float Read = UCataclysmAilments::MinionChancesFor(Holding.Actor, ImpTags)
						   .FindRef(FName(TEXT("Cataclysm.AilmentChance.Poison")));

	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	bool bUnder = false;
	bool bByPlain = false;
	{
		const CataclysmTestWorld::FScopedAilmentRoll Under(Chance - 1.0f);
		bUnder = AnImpsBlowPoisons(Holding.Actor, UnderTheChance.Actor);
		bByPlain = AnImpsBlowPoisons(Plain.Actor, StruckByPlain.Actor);
	}
	bool bOver = false;
	{
		const CataclysmTestWorld::FScopedAilmentRoll Over(Chance + 1.0f);
		bOver = AnImpsBlowPoisons(Holding.Actor, OverTheChance.Actor);
	}
	const float Took = 10'000.0f - UnderTheChance.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	AddInfo(FString::Printf(TEXT("MINION POISON AFFIX: the T7 top is %.0f; the summoner's minion poison chance reads "
								 "%.3f; poisoned by the imp: %d (roll %.0f), %d (roll %.0f), %d (no ring, roll %.0f); "
								 "the first blow took %.3f"),
							Chance, Read, bUnder, Chance - 1.0f, bOver, Chance + 1.0f, bByPlain, Chance - 1.0f, Took));

	TestTrue(TEXT("set-up: the blow under the chance landed"), Took > 0.0f);
	TestEqual(TEXT("PREMISE: THE +0 RING'S TOP ROLL GIVES THE MINIONS THE BAND'S TOP AS THEIR POISON CHANCE"), Read,
			  Chance, 1.0e-3f);
	TestTrue(TEXT("AN IMP'S BLOW UNDER THE RING'S CHANCE POISONS, LAID BY THE IMP"), bUnder);
	TestFalse(TEXT("CONTROL: OVER THE CHANCE IT LAYS NONE"), bOver);
	TestFalse(TEXT("CONTROL: AN IMP OF A SUMMONER HOLDING NOTHING LAYS NONE"), bByPlain);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionDefenceAffixesTooltipTest,
	"Cataclysm.MinionDefenceAffixes.TheTooltipSaysWhatTheTwoNewAffixesDo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's wording, 2026-12-19: the item line says the whole sentence rather than "+15% to <name>".
 * A +0 ring with each affix at its top tier and top roll. Each line begins with its sentence; the tier note follows it.
 */
bool FCataclysmMinionDefenceAffixesTooltipTest::RunTest(const FString&)
{
	using namespace CataclysmMinionDefenceAffixesTest;

	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const FCataclysmAffixRow* Regen = AffixRow(TEXT("Stat_Flat_minion_life_regeneration_every_ten_seconds"));
	const FCataclysmAffixRow* Reduction = AffixRow(TEXT("Stat_Flat_minion_damage_taken_reduction"));
	if (!TestTrue(TEXT("set-up: both tables and both rows. If a row is missing, DT_Affixes may be older than "
					   "game/Data/Affixes.csv"),
				  Bases && Affixes && Regen && Reduction))
	{
		return false;
	}
	const FCataclysmItem RegenRing = TopRing(TEXT("Stat_Flat_minion_life_regeneration_every_ten_seconds"));
	const FCataclysmItem ReductionRing = TopRing(TEXT("Stat_Flat_minion_damage_taken_reduction"));
	const FString RegenLine = UCataclysmItemTooltip::AffixLine(RegenRing.Affixes[0], RegenRing, Bases, Affixes);
	const FString ReductionLine =
		UCataclysmItemTooltip::AffixLine(ReductionRing.Affixes[0], ReductionRing, Bases, Affixes);
	const FString RegenSentence =
		FString::Printf(TEXT("Minions regenerate %d%% of their life every ten seconds"), TopOf(*Regen));
	const FString ReductionSentence = FString::Printf(TEXT("Minions take %d%% reduced damage"), TopOf(*Reduction));
	AddInfo(FString::Printf(TEXT("MINION AFFIX LINES: \"%s\" and \"%s\""), *RegenLine, *ReductionLine));

	TestTrue(*FString::Printf(TEXT("THE REGENERATION LINE BEGINS \"%s\""), *RegenSentence),
			 RegenLine.StartsWith(RegenSentence, ESearchCase::CaseSensitive));
	TestTrue(*FString::Printf(TEXT("THE REDUCTION LINE BEGINS \"%s\""), *ReductionSentence),
			 ReductionLine.StartsWith(ReductionSentence, ESearchCase::CaseSensitive));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
