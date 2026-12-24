// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmRowAreas.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Internationalization/Regex.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHICH METRES OF A SKILL OR AN ENCHANTMENT GROW WITH AREA OF EFFECT. The rule, ruled on 2026-12-23, stands at
 * `FCataclysmRowAreas`: a circle or a cone grows, one's own side's among them, a line gets wider and never longer, a
 * weapon's swing of less than a full circle is the weapon's reach, and a distance that says whom a skill picks or counts,
 * what sets something off or how far something goes stays as written, as does an area of no single skill.
 *
 * ONE TEST OVER EVERY ROW, and one strike in the world for each kind of area: a circle and a line here, a cone in
 * `CataclysmWarcryGallowsCaromTests.cpp`, an explosion in `CataclysmDeathSkillsTests.cpp`, each beside the tools it needs
 * and in the group `Cataclysm.RowAreas.`.
 */
namespace CataclysmRowAreasTest
{
	constexpr float RowAreasMetre = 100.0f;

	/** A player with its ability system on a player state, at the origin, facing +X, with an attack damage of 100. */
	ACataclysmPlayerCharacter* RowAreasPlayer(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Made =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!State || !Made)
		{
			return nullptr;
		}
		Made->SetPlayerState(State);
		Made->OnRep_PlayerState();
		if (UCataclysmAbilitySystemComponent* Its = State->GetCataclysmAbilitySystemComponent())
		{
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			return Made;
		}
		return nullptr;
	}

	/** A creature of the monsters' side at (X, Y) metres with 100,000 health. */
	ACataclysmEnemyCharacter* RowAreasCreature(UWorld* World, float X, float Y)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * RowAreasMetre, Y * RowAreasMetre, 0.0f), FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(100000.0f);
		}
		return Made;
	}

	float RowAreasHealth(const AActor* Of)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Of);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** A strike in the heavy slot with these tags, granted to `Its`, or null. */
	UCataclysmStrikeSkill* RowAreasStrike(UCataclysmAbilitySystemComponent* Its, AActor* Owner, const TCHAR* Tags)
	{
		const FGameplayAbilitySpecHandle Handle =
			Its->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Owner);
		const FGameplayAbilitySpec* Spec = Its->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Made = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Made)
		{
			Made->SkillName = TEXT("A blow of the heavy slot");
			Made->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=60"));
			Made->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Made;
	}

	/** A self buff in the support slot with this cell, with no cooldown, granted to `Its`, or null. */
	UCataclysmSelfBuffSkill* RowAreasBuff(UCataclysmAbilitySystemComponent* Its, AActor* Owner, const TCHAR* Cell)
	{
		const FGameplayAbilitySpecHandle Handle = Its->GiveAbilityInSlot(
			UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/1, Owner);
		const FGameplayAbilitySpec* Spec = Its->FindAbilitySpecFromHandle(Handle);
		UCataclysmSelfBuffSkill* Made = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Made)
		{
			Made->SkillName = TEXT("A buff of the support slot");
			Made->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Made->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Buff, Slot.Support"));
			Made->CooldownOverride = 0.0f;
			Made->ManaCostOverride = 0.0f;
		}
		return Made;
	}

	/** Make `Its` stat line one flat row on `Stat`, or no row for a nought. */
	void RowAreasHolds(UCataclysmAbilitySystemComponent* Its, const TCHAR* Stat, float Value)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		if (Value > 0.0f)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
		}
		Its->SetStatInputs(MoveTemp(Inputs));
	}

	constexpr const TCHAR* RowAreasSkillTags = TEXT("Item.Weapon.Sword, Element.War, Type.Melee, Slot.Heavy");

	/** An action on the enemies near the wearer, answering the end of a skill with `Tags`, as an item builds it. */
	FCataclysmPoolAction RowAreasAction(ECataclysmNearbyAction Kind, const TCHAR* Pool, float EventValue, const TCHAR* Tags)
	{
		FCataclysmPoolAction Made;
		Made.Event = FName(UCataclysmAbilitySystemComponent::SkillEndEvent);
		Made.Pool = FName(Pool);
		Made.Nearby = Kind;
		Made.Percent = 100.0f;
		Made.EventValue = EventValue;
		Made.TriggerCooldownSeconds = 0.0f;
		Made.TriggerKey = FName(*FString::Printf(TEXT("Row_areas_test:%s"), Pool));
		Made.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		return Made;
	}
}

#define CATACLYSM_ROW_AREAS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasTableTest,
	"Cataclysm.RowAreas.EveryRowThatStatesMetresIsListedAndGrowsAsItsKindSays")
{
	using namespace CataclysmRowAreasTest;
	const UDataTable* Effects = UCataclysmItemModifiers::LoadEnchantmentEffectTable();
	const UDataTable* Positive = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negative = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	if (!TestTrue(TEXT("set-up: the three enchantment tables"), Effects && Positive && Negative))
	{
		return false;
	}

	// THE NAMES OF EACH ENCHANTMENT'S ROWS: what the row moves, what it does and what it asks.
	TMap<FName, TSet<FName>> NamesOf;
	Effects->ForeachRow<FCataclysmEnchantmentEffectRow>(TEXT("row areas"),
		[this, &NamesOf](const FName&, const FCataclysmEnchantmentEffectRow& Row)
	{
		TSet<FName>& Names = NamesOf.FindOrAdd(FName(*Row.Enchantment));
		for (const FString& Name : {Row.Stat, Row.Action, Row.ActionEvent, Row.Condition, Row.Condition2, Row.Scale})
		{
			if (Name.IsEmpty())
			{
				continue;
			}
			Names.Add(FName(*Name));
			if (Name.Contains(TEXT("metres")))
			{
				TestTrue(FString::Printf(TEXT("%s states metres and is listed in CataclysmRowAreas.cpp"), *Name),
						 FCataclysmRowAreas::KindOf(FName(*Name)).IsSet());
			}
		}
	});

	// EVERY TEXT WITH A FIGURE IN METRES HAS A LISTED NAME, and so has one that says "nearby" and states none.
	const FRegexPattern Metres(TEXT("[0-9]\\s*-?\\s*(centi)?(meter|metre)|nearby|near you|around you"),
							   ERegexPatternFlags::CaseInsensitive);
	TSet<FName> Listed;
	int32 Texts = 0;
	for (const UDataTable* Table : {Positive, Negative})
	{
		Table->ForeachRow<FCataclysmEnchantmentRow>(TEXT("row areas"),
			[this, &NamesOf, &Metres, &Listed, &Texts](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			if (!FRegexMatcher(Metres, Row.Effect).FindNext())
			{
				return;
			}
			++Texts;
			const TSet<FName>* Names = NamesOf.Find(Key);
			if (!Names)
			{
				return;
			}
			bool bAny = false;
			for (const FName& Name : *Names)
			{
				if (FCataclysmRowAreas::KindOf(Name).IsSet())
				{
					bAny = true;
					Listed.Add(Name);
				}
			}
			TestTrue(FString::Printf(TEXT("\"%s\" states an area or a distance: decide in CataclysmRowAreas.cpp whether its stat or action "
										  "is an area, a line, a distance or of no single skill"), *Row.Effect), bAny);
		});
	}
	// THE CHECK REPORTS ITS OWN SCOPE. 172 texts on 2026-12-23, 149 of them with a figure in metres.
	AddInfo(FString::Printf(TEXT("%d texts state an area or a distance, by %d listed names"), Texts, Listed.Num()));
	TestTrue(TEXT("set-up: the search finds the texts"), Texts >= 160 && Listed.Num() >= 110);

	// AND EACH ONE GROWS AS ITS KIND SAYS, for a skill with twice the area of effect.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	UCataclysmStrikeSkill* Skill = Its ? RowAreasStrike(Its, Player, RowAreasSkillTags) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with a strike"), Skill))
	{
		return false;
	}
	Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), 200.0f);
	for (const FName& Name : Listed)
	{
		const bool bArea = FCataclysmRowAreas::KindOf(Name).GetValue() == ECataclysmRowMetres::Area;
		TestEqual(FString::Printf(TEXT("%s: 5 m with twice the area of effect"), *Name.ToString()),
				  FCataclysmRowAreas::GrownCm(Name, 500.0f, *Skill), bArea ? 1000.0f : 500.0f, 0.1f);
	}
	const auto Named = [Its](const TCHAR* Tags)
	{
		return FCataclysmRowAreas::OfTheSkillARowNames(Its, UCataclysmSkillShapes::TagsFromCell(Tags));
	};
	TestEqual(TEXT("a row that names the skill's slot takes its area"), Named(TEXT("Element.War, Slot.Heavy")), 2.0f, 0.001f);
	TestEqual(TEXT("a row that names no slot does not"), Named(TEXT("Type.Melee")), 1.0f, 0.001f);
	return true;
}

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasCircleTest,
	"Cataclysm.RowAreas.ACircleARowAddsToOneSkillReachesTwiceAsFarAndOneOfNoSingleSkillDoesNot")
{
	using namespace CataclysmRowAreasTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	UCataclysmStrikeSkill* Skill = Its ? RowAreasStrike(Its, Player, RowAreasSkillTags) : nullptr;
	ACataclysmEnemyCharacter* Near = RowAreasCreature(World, -3.0f, 0.0f);
	ACataclysmEnemyCharacter* Far = RowAreasCreature(World, -8.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a player with a strike and two creatures"), Skill && Near && Far))
	{
		return false;
	}

	// EACH ENDING OF THE SKILL, with the health the two creatures lost by it.
	const auto End = [&](const TCHAR* RowTags, float AreaPercent, float& LostNear, float& LostFar)
	{
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), AreaPercent);
		Its->SetPoolActions({RowAreasAction(ECataclysmNearbyAction::Smite,
											UCataclysmAbilitySystemComponent::SmiteNearbyAction, 0.0f, RowTags)});
		const float NearHad = RowAreasHealth(Near);
		const float FarHad = RowAreasHealth(Far);
		Its->ActOnEvent(FName(UCataclysmAbilitySystemComponent::SkillEndEvent), &Skill->SkillTags);
		LostNear = NearHad - RowAreasHealth(Near);
		LostFar = FarHad - RowAreasHealth(Far);
	};
	float LostNear = 0.0f;
	float LostFar = 0.0f;
	End(TEXT("Element.War, Slot.Heavy"), 100.0f, LostNear, LostFar);
	TestTrue(TEXT("the circle of 5 m strikes the creature 3 m away"), LostNear > 0.0f);
	TestEqual(TEXT("and not the one 8 m away"), LostFar, 0.0f, 0.01f);
	End(TEXT("Element.War, Slot.Heavy"), 200.0f, LostNear, LostFar);
	TestTrue(TEXT("**with twice the area of effect it strikes the one 8 m away too**"), LostNear > 0.0f && LostFar > 0.0f);
	End(TEXT("Type.Melee"), 200.0f, LostNear, LostFar);
	TestTrue(TEXT("a row of every melee skill strikes the near one"), LostNear > 0.0f);
	TestEqual(TEXT("and still not the one 8 m away: its circle belongs to no single skill"), LostFar, 0.0f, 0.01f);
	return true;
}

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasLineTest,
	"Cataclysm.RowAreas.ALineARowAddsToOneSkillGetsTwiceAsWideAndNoLonger")
{
	using namespace CataclysmRowAreasTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	UCataclysmStrikeSkill* Skill = Its ? RowAreasStrike(Its, Player, RowAreasSkillTags) : nullptr;
	// THE LINE IS 8 M LONG AND 2 M WIDE: a creature on it, one 1.6 m to its side, and one 3 m past its end,
	// because a line's ends are round and as wide as it is.
	ACataclysmEnemyCharacter* OnIt = RowAreasCreature(World, 4.0f, 0.0f);
	ACataclysmEnemyCharacter* Beside = RowAreasCreature(World, 6.0f, 1.6f);
	ACataclysmEnemyCharacter* Past = RowAreasCreature(World, 11.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a player with a strike and three creatures"), Skill && OnIt && Beside && Past))
	{
		return false;
	}
	Its->SetPoolActions({RowAreasAction(ECataclysmNearbyAction::SmiteLineByHit,
										UCataclysmAbilitySystemComponent::SmiteLineByHitAction, 8.0f,
										TEXT("Element.War, Slot.Heavy"))});
	struct FCase { float AreaPercent; bool bStrikesBeside; };
	for (const FCase& Case : {FCase{100.0f, false}, FCase{200.0f, true}})
	{
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), Case.AreaPercent);
		const float OnItHad = RowAreasHealth(OnIt);
		const float BesideHad = RowAreasHealth(Beside);
		const float PastHad = RowAreasHealth(Past);
		Its->ActOnEvent(FName(UCataclysmAbilitySystemComponent::SkillEndEvent), &Skill->SkillTags, /*EventAmount=*/100.0f);
		TestTrue(FString::Printf(TEXT("area %.0f%%: the creature on the line is struck"), Case.AreaPercent),
				 RowAreasHealth(OnIt) < OnItHad);
		TestEqual(FString::Printf(TEXT("**area %.0f%%: the creature 1.6 m beside the line is struck: %s**"), Case.AreaPercent,
								  Case.bStrikesBeside ? TEXT("yes") : TEXT("no")),
				  RowAreasHealth(Beside) < BesideHad, Case.bStrikesBeside);
		TestEqual(FString::Printf(TEXT("area %.0f%%: the creature 3 m past its end is not"), Case.AreaPercent),
				  RowAreasHealth(Past), PastHad, 0.01f);
	}
	return true;
}

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasSwingTest,
	"Cataclysm.RowAreas.ASwingARowMakesWiderKeepsTheWeaponsReachAndAFullCircleGrowsWithAreaAndNotWithRange")
{
	using namespace CataclysmRowAreasTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	UCataclysmStrikeSkill* Skill = Its ? RowAreasStrike(Its, Player, RowAreasSkillTags) : nullptr;
	UCataclysmSelfBuffSkill* Coil =
		Its ? RowAreasBuff(Its, Player, TEXT("Duration=10; Interval=1; Radius=3; RangeIncrease=30; Knockback=3")) : nullptr;
	if (!TestTrue(TEXT("set-up: a player with a strike of 3 m and Coil of Embers"), Skill && Coil))
	{
		return false;
	}
	Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), 200.0f);

	// TWICE THE AREA OF EFFECT THROUGHOUT; without and then with 30% more attack range.
	struct FCase { const TCHAR* What; const TCHAR* Stat; float Value; float ReachCm; float InTheCoilCm; };
	const FCase Cases[] = {
		{TEXT("a swing of 60 degrees"), UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 0.0f, 300.0f, 390.0f},
		{TEXT("one a row makes 180 degrees wide"), UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 180.0f, 300.0f, 390.0f},
		{TEXT("**one a row makes a full circle**"), UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 360.0f, 600.0f, 600.0f},
		{TEXT("one a passive makes a full circle"), UCataclysmStrikeSkill::MeleeArcFullCircleStat, 1.0f, 600.0f, 600.0f},
	};
	for (const FCase& Case : Cases)
	{
		RowAreasHolds(Its, Case.Stat, Case.Value);
		TestEqual(FString::Printf(TEXT("%s reaches"), Case.What), Skill->ScaledRadiusCm(), Case.ReachCm, 0.1f);
	}
	RowAreasHolds(Its, TEXT(""), 0.0f);
	TestTrue(TEXT("set-up: the coil goes up"),
			 Its->TryActivateAbility(Coil->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false));
	for (const FCase& Case : Cases)
	{
		RowAreasHolds(Its, Case.Stat, Case.Value);
		TestEqual(FString::Printf(TEXT("%s, with 30%% more attack range, reaches"), Case.What), Skill->ScaledRadiusCm(),
				  Case.InTheCoilCm, 0.1f);
	}
	// AND A CIRCLE THAT STRIKES ONE ENEMY ONLY SAYS FROM WHERE THAT ONE IS PICKED.
	RowAreasHolds(Its, UCataclysmStrikeSkill::MeleeArcFullCircleStat, 1.0f);
	Skill->Params.MaxTargets = 1;
	TestEqual(TEXT("a full circle that strikes one enemy keeps the weapon's reach"), Skill->ScaledRadiusCm(), 390.0f, 0.1f);
	return true;
}

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasBuffTest,
	"Cataclysm.RowAreas.WhatABuffDoesForYourSideAndToEveryPinnedEnemyReachesTwiceAsFarAndWhomItCountsDoesNot")
{
	using namespace CataclysmRowAreasTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	// WAR SHOUT'S CELL, and an ally 15 metres away. ITS DAMAGE ALONE: a grant on any other stat writes the character's stats again, and
	// the area of effect set below with them.
	UCataclysmSelfBuffSkill* Shout = Its ? RowAreasBuff(Its, Player,
		TEXT("Duration=10; Grants=damage:increased:20; AllyRadius=10; AllySharePercent=50")) : nullptr;
	ACataclysmEnemyCharacter* Ally = RowAreasCreature(World, 15.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a player with a shout, and an ally"), Shout && Ally))
	{
		return false;
	}
	Ally->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));

	const auto HelpedWith = [&](float AreaPercent)
	{
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), AreaPercent);
		TestTrue(TEXT("set-up: the shout is used"),
				 Its->TryActivateAbility(Shout->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false));
		const int32 Helped = Shout->AlliesHelpedAtCast;
		Its->CancelAbilityHandle(Shout->GetCurrentAbilitySpecHandle());
		return Helped;
	};
	TestEqual(TEXT("a shout of 10 m does not help the ally 15 m away"), HelpedWith(100.0f), 0);
	TestEqual(TEXT("**with twice the area of effect it does**"), HelpedWith(200.0f), 1);

	// ITS ROW'S BANNER AND PHALANX STANCE'S VOLLEY.
	RowAreasHolds(Its, UCataclysmSelfBuffSkill::BuffPlantedAsBannerMetresStat, 6.0f);
	TestEqual(TEXT("a banner of 6 m reaches 12"), Shout->BannerReachCmWithRows(), 1200.0f, 0.1f);
	RowAreasHolds(Its, UCataclysmSelfBuffSkill::BuffGadgetsVolleyMetresStat, 10.0f);
	TestEqual(TEXT("a volley of the gadgets within 10 m reaches 20"), Shout->GadgetsVolleyCm(), 2000.0f, 0.1f);
	RowAreasHolds(Its, TEXT(""), 0.0f);

	// AND WHAT A BUFF'S OWN RADIUS SAYS.
	struct FCase { const TCHAR* What; const TCHAR* Cell; float ReachCm; };
	for (const FCase& Case : {
			FCase{TEXT("Held Fast sets every pinned enemy within 12 m alight: 24"),
				  TEXT("Duration=10; Interval=1; Radius=12; Burn=1; MoreDamagePer=10; ScalingSource=Pinned"), 2400.0f},
			FCase{TEXT("Burning Wrath counts the burning enemies within 15 m: 15"),
				  TEXT("Duration=10; Radius=15; Burn=1; BurnsAttackers=1; MoreDamagePer=4; ScalingSource=Burning"), 1500.0f},
			FCase{TEXT("Coil of Embers hauls off an enemy that comes within 3 m: 3"),
				  TEXT("Duration=10; Interval=1; Radius=3; RangeIncrease=30; Knockback=3"), 300.0f}})
	{
		Shout->Params = UCataclysmSkillShapes::ParseParams(Case.Cell);
		TestEqual(Case.What, Shout->ScaledRadiusCm(), Case.ReachCm, 0.1f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
