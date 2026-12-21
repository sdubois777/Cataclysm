// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * THE OWNER'S EDIT OF THE SHADOW TREE, THE PARTS THAT NEEDED C++ (2026-12-20), slice S3: Quick Ward's "Evading a hit
 * starts your Energy Shield recharge at once.", Slow Exhale's "Evading a hit restores 5 health per point", What Doesn't
 * Kill You's "For 4 seconds after you evade a hit, +1% increased Maximum Energy Shield per point", and the points of
 * the removed Sidestep returned when a saved character loads. Blood Debt's doubling on a Deathmarked enemy is tested
 * beside Blood Debt in `CataclysmKillMarksTests.cpp`, and the real rows in `CataclysmEvadeAndFullTests.cpp`.
 */

namespace CataclysmShadowEditTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;
	using CataclysmTestWorld::RunClock;

	const FName Sidestep(TEXT("Shadow_keystone_d_kC"));
	const FName WhatDoesntKillYou(TEXT("Shadow_basic_d_c1"));
	const FName SlowExhale(TEXT("Shadow_basic_spine_006"));
	const FName QuickWard(TEXT("Shadow_keystone_d_kD"));

	/** A character on the players' side with 1000 health, of which `Health` is held, and 100 maximum energy shield. */
	UCataclysmAbilitySystemComponent* EvaderAt(UWorld* World, const FVector& Where, float Health = 1000.0f)
	{
		ACataclysmEnemyCharacter* Holder = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (!Holder)
		{
			return nullptr;
		}
		Holder->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Holder->SetAttackDamage(0.0f);
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent());
		if (System)
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 100.0f);
		}
		return System;
	}

	ACataclysmCharacterBase* CharacterOf(const UCataclysmAbilitySystemComponent* System)
	{
		return System ? Cast<ACataclysmCharacterBase>(System->GetAvatarActor()) : nullptr;
	}

	/** An allocation as "node points, ..." for a log line. */
	FString Describe(const FCataclysmPassiveAllocation& Allocation)
	{
		TArray<FString> Parts;
		for (const FCataclysmSpentNode& Spent : Allocation.Nodes)
		{
			Parts.Add(FString::Printf(TEXT("%s %d"), *Spent.Node.ToString(), Spent.Points));
		}
		return Parts.IsEmpty() ? FString(TEXT("nothing")) : FString::Join(Parts, TEXT(", "));
	}
}

// NO `using namespace` AT FILE SCOPE: in a unity build it would reach the files compiled after this one. Each test
// opens the namespace inside its body.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowEditQuickWardTest,
	"Cataclysm.ShadowEdit.QuickWardStartsTheShieldRechargeOnAnEvasion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Quick Ward's row, `shield_recharge_starts` on `dodge`: a character hit at 0 that evades at 1 second may refill its
 * energy shield at once, its wait of 3 seconds counted as run. THE CONTROLS: the same hit and evasion without the row,
 * and the shield may not refill until 3 seconds; and a character with the row that was never hurt keeps "never".
 * Prints "QUICK WARD".
 */
bool FCataclysmShadowEditQuickWardTest::RunTest(const FString&)
{
	using namespace CataclysmShadowEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UCataclysmAbilitySystemComponent* System = EvaderAt(World, FVector::ZeroVector);
	UCataclysmAbilitySystemComponent* Bare = EvaderAt(World, FVector(0.0f, 2000.0f, 0.0f));
	UCataclysmAbilitySystemComponent* Unhurt = EvaderAt(World, FVector(0.0f, 4000.0f, 0.0f));
	ACataclysmCharacterBase* Warded = CharacterOf(System);
	ACataclysmCharacterBase* Plain = CharacterOf(Bare);
	ACataclysmCharacterBase* Untouched = CharacterOf(Unhurt);
	if (!TestNotNull(TEXT("set-up: an evader"), Warded) || !TestNotNull(TEXT("set-up: one with no row"), Plain)
		|| !TestNotNull(TEXT("set-up: one never hurt"), Untouched))
	{
		return false;
	}
	FCataclysmPoolAction Ward;
	Ward.Event = FName(TEXT("dodge"));
	Ward.Percent = 1.0f;
	Ward.bStartShieldRecharge = true;
	Ward.TriggerKey = FName(TEXT("Passive_Shadow_keystone_d_kD:shield_recharge_starts:dodge"));
	System->SetPoolActions({Ward});
	Unhurt->SetPoolActions({Ward});

	Warded->NoteDamageTaken();
	Plain->NoteDamageTaken();
	RunClock(World, 1.0f);
	System->NoteEvaded();
	Bare->NoteEvaded();
	Unhurt->NoteEvaded();
	const float WardedSince = Warded->SecondsSinceLastDamage();
	const float PlainSince = Plain->SecondsSinceLastDamage();
	const float UntouchedSince = Untouched->SecondsSinceLastDamage();

	AddInfo(FString::Printf(TEXT("QUICK WARD: seconds since damage after the evasion at 1 s: with the row %.2f, "
								 "without %.2f, never hurt %.2f; the wait is %.1f"),
							WardedSince, PlainSince, UntouchedSince, UCataclysmRegeneration::ShieldRefillDelaySeconds));
	TestTrue(TEXT("with the row, the shield may refill at once"), UCataclysmRegeneration::ShieldMayRefill(WardedSince));
	TestFalse(TEXT("CONTROL: without it, 1 second after the hit it may not"),
			  UCataclysmRegeneration::ShieldMayRefill(PlainSince));
	TestEqual(TEXT("and its time since damage is the 1 second"), PlainSince, 1.0f, 0.05f);
	TestTrue(TEXT("CONTROL: a character never hurt is still never hurt"),
			 UntouchedSince > UCataclysmRegeneration::ShieldRefillDelaySeconds + 1000.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowEditSlowExhaleTest,
	"Cataclysm.ShadowEdit.SlowExhaleRestoresAFlatAmountOfHealthOnAnEvasion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Slow Exhale at 8 points, a flat 40 health (`points`) on `dodge`: a character at 500 of 1000 health evades and holds
 * 540. THE CONTROLS: the same evasion without the row leaves 500, and the same flat row on mana pays nothing.
 */
bool FCataclysmShadowEditSlowExhaleTest::RunTest(const FString&)
{
	using namespace CataclysmShadowEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UCataclysmAbilitySystemComponent* System = EvaderAt(World, FVector::ZeroVector, 500.0f);
	UCataclysmAbilitySystemComponent* Bare = EvaderAt(World, FVector(0.0f, 2000.0f, 0.0f), 500.0f);
	if (!TestNotNull(TEXT("set-up: an evader"), System) || !TestNotNull(TEXT("set-up: one with no row"), Bare))
	{
		return false;
	}
	FCataclysmPoolAction Exhale;
	Exhale.Event = FName(TEXT("dodge"));
	Exhale.Pool = FName(TEXT("health"));
	Exhale.Base = ECataclysmPoolActionBase::Points;
	Exhale.Percent = 40.0f;
	Exhale.TriggerKey = FName(TEXT("Passive_Shadow_basic_spine_006:health:dodge"));
	FCataclysmPoolAction OnMana = Exhale;
	OnMana.Pool = FName(TEXT("mana"));
	OnMana.TriggerKey = FName(TEXT("Test_flat_mana:mana:dodge"));
	System->SetPoolActions({Exhale});
	Bare->SetPoolActions({OnMana});
	const float BareManaBefore = Bare->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());

	System->NoteEvaded();
	Bare->NoteEvaded();
	TestEqual(TEXT("with the row, 500 + 40"),
			  System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()), 540.0f, 0.01f);
	TestEqual(TEXT("CONTROL: without it, 500"),
			  Bare->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()), 500.0f, 0.01f);
	TestEqual(TEXT("CONTROL: and a flat row on mana pays nothing"),
			  Bare->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()), BareManaBefore, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowEditShieldAfterEvadeTest,
	"Cataclysm.ShadowEdit.WhatDoesntKillYouRaisesTheShieldMaximumForFourSecondsAfterAnEvasion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What Doesn't Kill You at 6 points, 6 increased `max_energy_shield` under `seconds_after_dodge` 4, on a maximum of
 * 100: before any evasion the maximum is 100; just after one, 106; 4.5 seconds after it, 100 again. THE CONTROL: a
 * character with the same line that never evades is at 100 when the first is at 106.
 */
bool FCataclysmShadowEditShieldAfterEvadeTest::RunTest(const FString&)
{
	using namespace CataclysmShadowEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UCataclysmAbilitySystemComponent* System = EvaderAt(World, FVector::ZeroVector);
	UCataclysmAbilitySystemComponent* Still = EvaderAt(World, FVector(0.0f, 2000.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an evader"), System) || !TestNotNull(TEXT("set-up: one that never evades"), Still))
	{
		return false;
	}
	for (UCataclysmAbilitySystemComponent* Each : {System, Still})
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Increased;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = 6.0f;
		Row.Condition = ECataclysmStatCondition::WithinSecondsOfEvade;
		Row.ConditionValue = 4.0f;
		TMap<FName, FCataclysmStatInputs> Lines;
		FCataclysmStatInputs& Shield = Lines.Add(FName(TEXT("max_energy_shield")));
		Shield.Base = 100.0f;
		Shield.Modifiers = {Row};
		Each->SetStatInputs(MoveTemp(Lines));
	}

	const float Before = System->MaximumEnergyShield();
	System->NoteEvaded();
	const float Just = System->MaximumEnergyShield();
	const float StillJust = Still->MaximumEnergyShield();
	RunClock(World, 4.5f);
	const float After = System->MaximumEnergyShield();

	AddInfo(FString::Printf(
		TEXT("SHIELD AFTER EVADE: before %.2f, just after %.2f, 4.5 s after %.2f; never evading %.2f"), Before, Just,
		After, StillJust));
	TestEqual(TEXT("before any evasion, 100"), Before, 100.0f, 0.01f);
	TestEqual(TEXT("just after one, 106"), Just, 106.0f, 0.01f);
	TestEqual(TEXT("4.5 seconds after it, 100 again"), After, 100.0f, 0.01f);
	TestEqual(TEXT("CONTROL: a character that never evades, 100"), StillJust, 100.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowEditRetiredNodeTest,
	"Cataclysm.ShadowEdit.ARemovedNodesPointsAreReturned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmPassiveTree::ReturnPointsOfRetiredNodes` on the real node table: an allocation of Sidestep 10 and What
 * Doesn't Kill You 6 returns Sidestep's 10 and keeps the 6. THE CONTROLS: an allocation of only nodes the table has
 * returns nothing and keeps both, and with no table, or a node table with no rows, nothing is returned or forgotten.
 * Prints "RETIRED PASSIVE".
 */
bool FCataclysmShadowEditRetiredNodeTest::RunTest(const FString&)
{
	using namespace CataclysmShadowEditTest;

	const UDataTable* Nodes = UCataclysmPassiveTree::LoadNodeTable();
	if (!TestNotNull(TEXT("set-up: the passive node table"), Nodes))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the table has no Sidestep row"),
			 UCataclysmPassiveTree::FindNode(Nodes, Sidestep) == nullptr);
	TestTrue(TEXT("set-up: it has What Doesn't Kill You's, Slow Exhale's and Quick Ward's"),
			 UCataclysmPassiveTree::FindNode(Nodes, WhatDoesntKillYou) != nullptr
				 && UCataclysmPassiveTree::FindNode(Nodes, SlowExhale) != nullptr
				 && UCataclysmPassiveTree::FindNode(Nodes, QuickWard) != nullptr);

	FCataclysmPassiveAllocation Held;
	Held.Add(WhatDoesntKillYou, 6);
	Held.Add(Sidestep, 10);
	const int32 Returned = UCataclysmPassiveTree::ReturnPointsOfRetiredNodes(Nodes, Held);

	FCataclysmPassiveAllocation Live;
	Live.Add(WhatDoesntKillYou, 6);
	Live.Add(SlowExhale, 8);
	const int32 LiveReturned = UCataclysmPassiveTree::ReturnPointsOfRetiredNodes(Nodes, Live);

	FCataclysmPassiveAllocation NoTable;
	NoTable.Add(Sidestep, 10);
	const int32 NoTableReturned = UCataclysmPassiveTree::ReturnPointsOfRetiredNodes(nullptr, NoTable);

	// AN EMPTY NODE TABLE, as an asset that failed to read its rows would load: it must refund nothing either.
	UDataTable* Empty = NewObject<UDataTable>();
	Empty->RowStruct = FCataclysmPassiveNodeRow::StaticStruct();
	FCataclysmPassiveAllocation EmptyTable;
	EmptyTable.Add(WhatDoesntKillYou, 6);
	EmptyTable.Add(Sidestep, 10);
	const int32 EmptyReturned = UCataclysmPassiveTree::ReturnPointsOfRetiredNodes(Empty, EmptyTable);

	AddInfo(FString::Printf(TEXT("RETIRED PASSIVE: returned %d, left %s; control returned %d, left %s; no table "
								 "returned %d, left %s; empty table returned %d, left %s"),
							Returned, *Describe(Held), LiveReturned, *Describe(Live), NoTableReturned,
							*Describe(NoTable), EmptyReturned, *Describe(EmptyTable)));
	TestEqual(TEXT("Sidestep's 10 points come back"), Returned, 10);
	TestEqual(TEXT("Sidestep leaves the allocation"), Held.PointsIn(Sidestep), 0);
	TestEqual(TEXT("What Doesn't Kill You is left alone"), Held.Nodes.Num(), 1);
	TestEqual(TEXT("with its 6 points"), Held.PointsIn(WhatDoesntKillYou), 6);
	TestEqual(TEXT("CONTROL: an allocation of live nodes returns nothing"), LiveReturned, 0);
	TestEqual(TEXT("and keeps all 14 points"), Live.Total(), 14);
	TestEqual(TEXT("with no table, nothing is returned"), NoTableReturned, 0);
	TestEqual(TEXT("and nothing is forgotten"), NoTable.PointsIn(Sidestep), 10);
	TestEqual(TEXT("with an empty node table, nothing is returned"), EmptyReturned, 0);
	TestEqual(TEXT("and the whole allocation is kept"), EmptyTable.Total(), 16);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShadowEditRetiredOnLoadTest,
	"Cataclysm.ShadowEdit.ASaveHoldingSidestepLoadsWithItsPointsUnspent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character record holding Sidestep 10 and What Doesn't Kill You 6 loads, through the restore a load uses
 * (`FCataclysmSaveApply::CharacterInto`), with only What Doesn't Kill You's 6 spent, so Sidestep's 10 are unspent
 * again. THE CONTROL: the same record holding What Doesn't Kill You 6 and Slow Exhale 8 loads both, 14 spent. Prints
 * "RETIRED PASSIVE ON LOAD".
 */
bool FCataclysmShadowEditRetiredOnLoadTest::RunTest(const FString&)
{
	using namespace CataclysmShadowEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player state"), State) || !TestNotNull(TEXT("set-up: a controller"), Controller)
		|| !TestNotNull(TEXT("set-up: a player"), Character))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Character);
	FCataclysmCharacterPartition Partition;
	Partition.Lethality = ECataclysmLethality::Standard;
	Partition.Population = ECataclysmPopulation::Offline;
	State->SetIdentity(TEXT("Shade"), Partition);

	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	const bool bGathered = FCataclysmSaveGather::CharacterFrom(*Character, *Record);
	Record->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;

	FCataclysmPassiveAllocation Held;
	Held.Add(WhatDoesntKillYou, 6);
	Held.Add(Sidestep, 10);
	Record->PassiveAllocation = Held;
	int32 SkillsRefused = 0;
	FString Why;
	const bool bRestored = bGathered && FCataclysmSaveApply::CharacterInto(*Record, *Character, SkillsRefused, Why);
	const FCataclysmPassiveAllocation Loaded = State->GetPassiveAllocation();

	FCataclysmPassiveAllocation Live;
	Live.Add(WhatDoesntKillYou, 6);
	Live.Add(SlowExhale, 8);
	Record->PassiveAllocation = Live;
	FString WhyLive;
	const bool bRestoredLive = bGathered
		&& FCataclysmSaveApply::CharacterInto(*Record, *Character, SkillsRefused, WhyLive);
	const FCataclysmPassiveAllocation LiveLoaded = State->GetPassiveAllocation();

	AddInfo(FString::Printf(TEXT("RETIRED PASSIVE ON LOAD: restored %s (%s), tree %s; control restored %s (%s), "
								 "tree %s"),
							bRestored ? TEXT("yes") : TEXT("NO"), *Why, *Describe(Loaded),
							bRestoredLive ? TEXT("yes") : TEXT("NO"), *WhyLive, *Describe(LiveLoaded)));
	TestTrue(TEXT("set-up: the record is gathered"), bGathered);
	TestTrue(TEXT("the record holding Sidestep is restored"), bRestored);
	TestEqual(TEXT("without Sidestep"), Loaded.PointsIn(Sidestep), 0);
	TestEqual(TEXT("so 6 points are spent, What Doesn't Kill You's"), Loaded.Total(), 6);
	TestEqual(TEXT("and What Doesn't Kill You keeps them"), Loaded.PointsIn(WhatDoesntKillYou), 6);
	TestTrue(TEXT("CONTROL: the record holding only live nodes is restored"), bRestoredLive);
	TestEqual(TEXT("with all 14 points spent"), LiveLoaded.Total(), 14);
	TestEqual(TEXT("and Slow Exhale's 8 among them"), LiveLoaded.PointsIn(SlowExhale), 8);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
