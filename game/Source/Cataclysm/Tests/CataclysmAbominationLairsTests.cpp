// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dom/JsonObject.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Death's quest: Abomination lairs. Issue #51 slice B5.
 *
 * THE DESIGN, Dead Rising: "Cursed Abominations spawn as cities fall, growing stronger with each subsequent loss.
 * Players must defeat Abominations in their quest dungeon lairs to collect 5 Seeds of Undeath ... Each fallen city adds
 * a more powerful Abomination." Accepted by the owner on 2026-11-24; L1 to L9 ruled by the coordinating session on
 * 2026-11-25.
 *
 * THE STEP IS `UCataclysmSurgeScheduler::AbominationStep`, sized by the simulation slice A2. Every strength check here is
 * written as the step to a power, so it holds at any step; at a step of 1 the strength checks cannot tell a scaled boss
 * from an unscaled one, which the decisions entry says.
 *
 * EVERY RULE HAS A CONTROL. The model's half is `sim/tests/test_an_abomination_lair.py`, and
 * `tools/tests/test_abomination_lairs_port.py` holds the two to the same rules.
 */
namespace CataclysmAbominationLairsTest
{
	/** A run begun on `Seed` facing `Facing`, a day passed, its board and timers cleared. */
	UCataclysmEmpireRun* MakeEmptyRun(ECataclysmType Facing, int32 Seed = 1)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed, ECataclysmSurgeMode::Static);
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		Run->ActiveCataclysms = { Facing };
		return Run;
	}

	/** A dungeon put down by hand on `City`, with its timer. */
	void Place(UCataclysmEmpireRun& Run, int32 DungeonId, ECataclysmDungeonType Type, ECataclysmType Sender,
			   const FCataclysmCity& City, float ResolveDays = 10000.0f)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.Type = Type;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.Cataclysm = Sender;
		Dungeon.CityId = City.CityId;
		Dungeon.CityTier = City.Tier;
		Dungeon.Floors = 4;
		Dungeon.ResolveDays = ResolveDays;
		Dungeon.SpawnedDay = Run.Day();
		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(DungeonId, Dungeon.Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
	}

	/** Fells `CityId` tomorrow with an ordinary dungeon `Sender` sent; the day's report. */
	FCataclysmDayReport FellTomorrow(UCataclysmEmpireRun& Run, int32 CityId, ECataclysmType Sender, int32 DungeonId)
	{
		FCataclysmCity* City = Run.Map->FindMutable(CityId);
		City->Defence = 1.0f;
		Place(Run, DungeonId, ECataclysmDungeonType::Basic, Sender, *City, 1.0f);
		Run.Dungeons.Last().DefenceDamage = 1000000.0f;
		return Run.AdvanceDay();
	}

	/** An ordinary dungeon that never runs out, on the Pillar, so no empty-board wave lands. */
	void HoldTheBoard(UCataclysmEmpireRun& Run)
	{
		Place(Run, 9999, ECataclysmDungeonType::Basic, ECataclysmType::None, *Run.Map->Find(Run.Map->PillarId));
	}

	/** An exposed city that is not the Pillar and has an exposed neighbour, or INDEX_NONE. */
	int32 AFrontCity(const UCataclysmEmpireRun& Run)
	{
		for (const int32 CityId : Run.Map->ExposedCities())
		{
			const FCataclysmCity* City = Run.Map->Find(CityId);
			for (const int32 Next : UCataclysmSurgeScheduler::AdjacentCities(*City))
			{
				if (Next != Run.Map->PillarId && Run.Map->IsExposed(Next))
				{
					return CityId;
				}
			}
		}
		return INDEX_NONE;
	}

	/** The lairs on the map. */
	TArray<const FCataclysmDungeon*> Lairs(const UCataclysmEmpireRun& Run)
	{
		TArray<const FCataclysmDungeon*> Found;
		for (const FCataclysmDungeon& Dungeon : Run.Dungeons)
		{
			if (Dungeon.IsALair())
			{
				Found.Add(&Dungeon);
			}
		}
		return Found;
	}

	/** A player possessed by a controller, as the dungeon game mode finds one. */
	struct FLairPlayer
	{
		explicit FLairPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (State && Controller && Character)
			{
				Controller->SetPlayerState(State);
				Controller->Possess(Character);
			}
		}
		bool IsUsable() const { return State && Controller && Character && Character->GetAbilitySystemComponent(); }
		ACataclysmPlayerState* State = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
	};

	/**
	 * Enters a dungeon of `Floors` floors of this kind and sender, Horde, carrying no modifiers, counting `Fallen` cities,
	 * with only its boss on a floor, and walks to its last floor, a wave. Answers its last-floor boss, or null: a Gatekeeper, and
	 * the Abyssal Warden where Demonic sent it (2026-12-23).
	 */
	ACataclysmEnemyCharacter* TheLastWavesGatekeeper(FAutomationTestBase& Test, UWorld* World, ECataclysmType Sender,
													  int32 Fallen, ACataclysmDungeonGameMode*& OutMode, int32 Killed = 0,
													  int32 Floors = 2)
	{
		OutMode = World->SpawnActor<ACataclysmDungeonGameMode>();
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		if (!OutMode || !Run)
		{
			return nullptr;
		}
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(1);
		Run->AdvanceDay();
		OutMode->SetEmpireRunForTests(Run);
		OutMode->EnemyScale = 0.0f; // The boss and nothing else on a floor.
		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			Chosen = Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel ? Index : INDEX_NONE;
		}
		if (!Test.TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return nullptr;
		}
		FCataclysmDungeon& Dungeon = Run->Dungeons[Chosen];
		Dungeon.Floors = Floors;
		Dungeon.Type = ECataclysmDungeonType::Quest;
		Dungeon.Cataclysm = Sender;
		Dungeon.SubType = ECataclysmDungeonSubType::Horde;
		Dungeon.CitiesFallenBefore = Fallen;
		Run->QuestObjectivesByCataclysm.FindOrAdd(ECataclysmType::Death) = Killed;
		Dungeon.Modifiers.Reset();
		Dungeon.ModifierScore = 0.0f;
		if (!Test.TestTrue(TEXT("set-up: the dungeon was entered"), OutMode->EnterEmpireDungeon(Dungeon.DungeonId))
			|| !Test.TestTrue(TEXT("set-up: the last floor was reached"), Floors == 1 || OutMode->GoToFloor(Floors)))
		{
			return nullptr;
		}
		for (ACataclysmEnemyCharacter* Enemy : OutMode->FloorEnemies)
		{
			if (IsValid(Enemy) && ACataclysmDungeonGameMode::CouldBeTheFloorsBoss(*Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				return Enemy;
			}
		}
		return nullptr;
	}
}

// ---------------------------------------------------------------------------
// What a lair is, and its count
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsWhatTest,
	"Cataclysm.AbominationLairs.ALairIsAQuestDungeonDeathSentAndItsBossGrowsByTheStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsWhatTest::RunTest(const FString& Parameters)
{
	FCataclysmDungeon Dungeon;
	Dungeon.Type = ECataclysmDungeonType::Quest;
	Dungeon.Cataclysm = ECataclysmType::Death;
	Dungeon.CitiesFallenBefore = 3;
	TestTrue(TEXT("a Quest dungeon Death sent is a lair"), Dungeon.IsALair());
	TestEqual(TEXT("its boss grows by the step to the power of three"), Dungeon.AbominationMultiplier(0),
			  FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 3.0f), 1e-5f);
	TestEqual(TEXT("and on top of that by the other step for each of two killed"), Dungeon.AbominationMultiplier(2),
			  FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 3.0f)
				  * FMath::Pow(UCataclysmSurgeScheduler::AbominationStepPerKill, 2.0f), 1e-5f);
	Dungeon.Cataclysm = ECataclysmType::War;
	TestFalse(TEXT("CONTROL: War's is not"), Dungeon.IsALair());
	TestEqual(TEXT("CONTROL: and its multiplier is one, whatever was killed"), Dungeon.AbominationMultiplier(2), 1.0f);
	Dungeon.Cataclysm = ECataclysmType::Death;
	Dungeon.Type = ECataclysmDungeonType::Basic;
	TestFalse(TEXT("CONTROL: nor an ordinary dungeon Death sent"), Dungeon.IsALair());
	TestEqual(TEXT("Death's Quest dungeons are Hordes"),
			  static_cast<int32>(UCataclysmSurgeScheduler::QuestSubTypeFor(ECataclysmType::Death)),
			  static_cast<int32>(ECataclysmDungeonSubType::Horde));
	return true;
}

/**
 * A surge's lair counts the cities fallen as it lands. Two cities felled by hand; a wave Death sends counts two on
 * every lair. CONTROL: a wave War sends counts nought on its Quest dungeons. Over 200 seeds, since Quest dungeons are
 * 12 in 100. Prints "SURGE LAIRS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsSurgeCountTest,
	"Cataclysm.AbominationLairs.ASurgesLairCountsTheCitiesFallenAsItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsSurgeCountTest::RunTest(const FString& Parameters)
{
	UCataclysmSurgeScheduler* Scheduler = NewObject<UCataclysmSurgeScheduler>();
	UCataclysmEmpireMap* Map = NewObject<UCataclysmEmpireMap>();
	Map->Build();
	const TArray<int32> Exposed = Map->ExposedCities();
	if (!TestTrue(TEXT("set-up: three exposed cities"), Exposed.Num() >= 3))
	{
		return false;
	}
	Map->Fall(Exposed[0]);
	Map->Fall(Exposed[1]);
	if (!TestEqual(TEXT("set-up: two fallen"), Map->FallenCityCount(), 2))
	{
		return false;
	}
	int32 Lairs = 0;
	int32 WrongCount = 0;
	int32 WarQuests = 0;
	int32 WarCounted = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		FRandomStream Death(Seed);
		FRandomStream War(Seed);
		for (const FCataclysmDungeon& Made : Scheduler->RollWave(*Map, 1, 0, Death, {}, {},
																 []() { return ECataclysmType::Death; }))
		{
			if (Made.IsALair())
			{
				++Lairs;
				WrongCount += Made.CitiesFallenBefore == 2 ? 0 : 1;
			}
		}
		for (const FCataclysmDungeon& Made : Scheduler->RollWave(*Map, 1, 0, War, {}, {},
																 []() { return ECataclysmType::War; }))
		{
			if (Made.Type == ECataclysmDungeonType::Quest)
			{
				++WarQuests;
				WarCounted += Made.CitiesFallenBefore;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("SURGE LAIRS: %d lairs, %d with a count other than 2; %d War Quest dungeons counting %d"),
							Lairs, WrongCount, WarQuests, WarCounted));
	TestTrue(TEXT("set-up: lairs were made"), Lairs > 0 && WarQuests > 0);
	TestEqual(TEXT("every lair counts the two fallen"), WrongCount, 0);
	TestEqual(TEXT("CONTROL: War's Quest dungeons count nothing"), WarCounted, 0);
	return true;
}

// ---------------------------------------------------------------------------
// A fall while Death is active adds a lair
// ---------------------------------------------------------------------------

/**
 * A city's fall while Death is active makes one lair on a neighbour, counting the fall (L1). CONTROL: the same fall
 * with Death not active makes none. Prints "FALL LAIR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsFallTest,
	"Cataclysm.AbominationLairs.AFallWhileDeathIsActiveMakesALairThatCountsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsFallTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	UCataclysmEmpireRun* Control = MakeEmptyRun(ECataclysmType::War);
	HoldTheBoard(*Run);
	HoldTheBoard(*Control);
	const int32 Front = AFrontCity(*Run);
	if (!TestTrue(TEXT("set-up: a front city"), Front != INDEX_NONE))
	{
		return false;
	}
	const FCataclysmDayReport Report = FellTomorrow(*Run, Front, ECataclysmType::Demonic, 9001);
	const FCataclysmDayReport ControlReport = FellTomorrow(*Control, Front, ECataclysmType::Demonic, 9001);
	// THE FALL'S OWN LAIR, BY ITS NUMBER. It is not the only one on the map: the fall also brings a wave, and since
	// 2026-12-30 every wave holds a Quest dungeon that counts, which is a lair when Death sent it.
	const FCataclysmDungeon* Made = Report.LairOnAFall.Num() == 1 ? Run->FindDungeon(Report.LairOnAFall[0]) : nullptr;
	AddInfo(FString::Printf(TEXT("FALL LAIR: fell %s, %d lairs made on the fall, %d on the map; CONTROL %d"),
							Report.Fallen.Contains(Front) ? TEXT("yes") : TEXT("NO"), Report.LairOnAFall.Num(),
							Lairs(*Run).Num(), ControlReport.LairOnAFall.Num()));
	if (!TestTrue(TEXT("set-up: both fell"), Report.Fallen.Contains(Front) && ControlReport.Fallen.Contains(Front)))
	{
		return false;
	}
	TestEqual(TEXT("one lair made on the fall"), Report.LairOnAFall.Num(), 1);
	if (TestNotNull(TEXT("and it stands on the map"), Made))
	{
		TestTrue(TEXT("a lair"), Made->IsALair());
		TestTrue(TEXT("on a neighbour of the fallen city"),
				 UCataclysmSurgeScheduler::AdjacentCities(*Run->Map->Find(Front)).Contains(Made->CityId));
		TestEqual(TEXT("counting the fall that made it"), Made->CitiesFallenBefore, Run->Map->FallenCityCount());
		TestTrue(TEXT("at least one"), Made->CitiesFallenBefore >= 1);
		TestEqual(TEXT("a Horde"), static_cast<int32>(Made->SubType), static_cast<int32>(ECataclysmDungeonSubType::Horde));
		TestTrue(TEXT("listed among the day's new dungeons"), Report.Spawned.Contains(Made->DungeonId));
	}
	TestEqual(TEXT("CONTROL: with Death not active, none"), ControlReport.LairOnAFall.Num(), 0);
	TestEqual(TEXT("CONTROL: and no lair on its map"), Lairs(*Control).Num(), 0);
	return true;
}

/** Every fall makes one, with no cap (L2): two falls on two days, two lairs, counting one and two. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsNoCapTest,
	"Cataclysm.AbominationLairs.EveryFallMakesOneWithNoCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsNoCapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	HoldTheBoard(*Run);
	TArray<int32> Counts;
	TArray<int32> FallLairs;
	TArray<int32> SurgeLairs;
	for (int32 Fall = 0; Fall < 2; ++Fall)
	{
		const int32 Front = AFrontCity(*Run);
		if (!TestTrue(TEXT("set-up: a front city"), Front != INDEX_NONE))
		{
			return false;
		}
		const FCataclysmDayReport Report = FellTomorrow(*Run, Front, ECataclysmType::Demonic, 9001 + Fall);
		if (!TestEqual(TEXT("one lair made on each fall"), Report.LairOnAFall.Num(), 1))
		{
			return false;
		}
		FallLairs.Add(Report.LairOnAFall[0]);
		Counts.Add(Run->FindDungeon(Report.LairOnAFall[0])->CitiesFallenBefore);
		// A SURGE THAT DAY LANDS A LAIR OF ITS OWN while Death is active: Death's Quest dungeon is a lair. Window
		// b4-w1 counted three lairs after two falls; this says where any lair beyond the falls' came from.
		for (const int32 Spawned : Report.Spawned)
		{
			const FCataclysmDungeon* Dungeon = Run->FindDungeon(Spawned);
			if (Dungeon != nullptr && Dungeon->IsALair() && !Report.LairOnAFall.Contains(Spawned))
			{
				SurgeLairs.Add(Spawned);
			}
		}
	}
	AddInfo(FString::Printf(TEXT("LAIRS: %d on the map, %d from the falls, %d a surge landed"), Lairs(*Run).Num(),
							FallLairs.Num(), SurgeLairs.Num()));
	int32 FallLairsStanding = 0;
	for (const int32 Id : FallLairs)
	{
		const FCataclysmDungeon* Dungeon = Run->FindDungeon(Id);
		FallLairsStanding += Dungeon != nullptr && Dungeon->IsALair() ? 1 : 0;
	}
	TestEqual(TEXT("two lairs, one from each fall, both on the map"), FallLairsStanding, 2);
	TestNotEqual(TEXT("and they are two lairs, not one counted twice"), FallLairs[0], FallLairs[1]);
	TestEqual(TEXT("every other lair on the map is one a surge landed"), Lairs(*Run).Num(), 2 + SurgeLairs.Num());
	TestEqual(TEXT("the second counts one more than the first"), Counts[1], Counts[0] + 1);
	return true;
}

// ---------------------------------------------------------------------------
// The Cursed Abomination
// ---------------------------------------------------------------------------

/**
 * A lair's last-wave Gatekeeper is its Cursed Abomination: flagged, at the Boss rung (L3), named "Cursed Abomination"
 * under its bar (L5), its gear's step the lair's multiplier. CONTROL: the same Horde Quest dungeon Demonic sent has a
 * Gatekeeper that is not flagged, not so named and without the lair's gear step. SENT BY DEMONIC, NOT WAR, since War
 * creature squads slice S2 (2026-12-12): a War floor's boss is the Champion, a Centurion, and no Gatekeeper. Since issue #3047 (2026-12-02) it stands
 * at the Boss rung too, as every floor's boss does, so the control asserts no rung. Prints "CURSED ABOMINATION".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsBossTest,
	"Cataclysm.AbominationLairs.ALairsLastWaveHoldsTheCursedAbominationAtTheBossRung",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsBossTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	if (!TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = nullptr;
	ACataclysmEnemyCharacter* Boss = TheLastWavesGatekeeper(*this, World, ECataclysmType::Death, 3, Mode);
	ACataclysmDungeonGameMode* ControlMode = nullptr;
	ACataclysmEnemyCharacter* ControlBoss = TheLastWavesGatekeeper(*this, World, ECataclysmType::Demonic, 3, ControlMode);
	if (!TestNotNull(TEXT("the lair's last wave holds a Gatekeeper"), Boss)
		|| !TestNotNull(TEXT("and so does the control's"), ControlBoss))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CURSED ABOMINATION: flag %s, rung %d, text '%s', gear %.3f; CONTROL flag %s"),
							Boss->bIsTheCursedAbomination ? TEXT("yes") : TEXT("no"), Boss->RarityStep,
							*UCataclysmCombatOverlay::CursedAbominationTextFor(Boss), Boss->AbominationGearMore,
							ControlBoss->bIsTheCursedAbomination ? TEXT("YES") : TEXT("no")));
	TestTrue(TEXT("the walk is a lair"), Mode->IsALair());
	TestTrue(TEXT("its Gatekeeper is the Cursed Abomination"), Boss->bIsTheCursedAbomination);
	TestEqual(TEXT("at the Boss rung"), Boss->RarityStep, ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestEqual(TEXT("named under its bar"), UCataclysmCombatOverlay::CursedAbominationTextFor(Boss),
			  FString(TEXT("Cursed Abomination")));
	TestEqual(TEXT("its gear's step is the lair's"), Boss->AbominationGearMore,
			  FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 3.0f), 1e-5f);
	TestFalse(TEXT("CONTROL: Demonic's Horde is no lair"), ControlMode->IsALair());
	TestFalse(TEXT("CONTROL: its boss is no Abomination"), ControlBoss->bIsTheCursedAbomination);
	TestEqual(TEXT("CONTROL: nor named one"), UCataclysmCombatOverlay::CursedAbominationTextFor(ControlBoss), FString());
	TestEqual(TEXT("CONTROL: and its gear is not stepped"), ControlBoss->AbominationGearMore, 1.0f);
	return true;
}

/**
 * The Cursed Abomination's health and damage are the step to the power of the lair's count times those of the same
 * boss counting nought. Prints "ABOMINATION STRENGTH". AT A STEP OF 1 THE TWO ARE EQUAL and this cannot tell a scaled
 * boss from an unscaled one; the decisions entry says so.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsStrengthTest,
	"Cataclysm.AbominationLairs.TheCursedAbominationGrowsByTheStepForEachFallenCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsStrengthTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	ACataclysmDungeonGameMode* Mode = nullptr;
	ACataclysmDungeonGameMode* BaseMode = nullptr;
	ACataclysmEnemyCharacter* Grown = TheLastWavesGatekeeper(*this, World, ECataclysmType::Death, 4, Mode);
	if (!TestNotNull(TEXT("the grown lair's boss"), Grown))
	{
		return false;
	}
	const float Step4 = FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 4.0f);
	// READ AS THE FLOOR LEAVES IT, BEFORE A SECOND GAME MODE IS MADE IN THIS WORLD: `GoToFloor` populates the floor and
	// then applies its rules, and until window b4-w1 that reset the Abomination's damage (it was on the placed key).
	const float GrownDamage = Grown->GetAbominationDamageMultiplier();
	ACataclysmEnemyCharacter* Base = TheLastWavesGatekeeper(*this, World, ECataclysmType::Death, 0, BaseMode);
	if (!TestNotNull(TEXT("and the base lair's"), Base))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("ABOMINATION STRENGTH: step %.3f, x%.3f; health %.1f against %.1f; damage x%.3f"),
							UCataclysmSurgeScheduler::AbominationStep, Step4, Grown->GetStartingMaxHealth(),
							Base->GetStartingMaxHealth(), GrownDamage));
	TestEqual(TEXT("its health is the step to the fourth times the base boss's"), Grown->GetStartingMaxHealth(),
			  Base->GetStartingMaxHealth() * Step4, Base->GetStartingMaxHealth() * 1e-4f);
	TestEqual(TEXT("its damage multiplier is the same, once its floor's rules have been applied"), GrownDamage, Step4,
			  1e-4f);
	TestEqual(TEXT("and still is after another floor in the world applied its rules"),
			  Grown->GetAbominationDamageMultiplier(), Step4, 1e-4f);
	TestEqual(TEXT("CONTROL: the base boss's damage multiplier is one"), Base->GetAbominationDamageMultiplier(), 1.0f);
	return true;
}

/**
 * THE OWNER, 2026-12-24: "for each one you kill the next gets stronger." With two killed in this run the Abomination of a lair
 * that counts one city has 1.1 to the third times the health of one with neither, and its damage and gear as much. CONTROL:
 * a Demonic Horde's boss, with the same two killed, is not multiplied. Prints "ABOMINATION AFTER KILLS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsKillsStrengthTest,
	"Cataclysm.AbominationLairs.TheCursedAbominationGrowsWithEachOneKilled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsKillsStrengthTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	ACataclysmDungeonGameMode* Mode = nullptr;
	ACataclysmDungeonGameMode* BaseMode = nullptr;
	ACataclysmDungeonGameMode* ControlMode = nullptr;
	ACataclysmEnemyCharacter* const Grown = TheLastWavesGatekeeper(*this, World, ECataclysmType::Death, 1, Mode, /*Killed=*/2);
	ACataclysmEnemyCharacter* const Base = TheLastWavesGatekeeper(*this, World, ECataclysmType::Death, 0, BaseMode);
	ACataclysmEnemyCharacter* const Control = TheLastWavesGatekeeper(*this, World, ECataclysmType::Demonic, 1, ControlMode, /*Killed=*/2);
	if (!TestNotNull(TEXT("the grown lair's boss"), Grown) || !TestNotNull(TEXT("the base lair's"), Base)
		|| !TestNotNull(TEXT("and the control's"), Control))
	{
		return false;
	}
	const float Expected = UCataclysmSurgeScheduler::AbominationStep
		* FMath::Pow(UCataclysmSurgeScheduler::AbominationStepPerKill, 2.0f);
	AddInfo(FString::Printf(TEXT("ABOMINATION AFTER KILLS: x%.3f; health %.1f against %.1f; damage x%.3f; gear x%.3f"), Expected,
							Grown->GetStartingMaxHealth(), Base->GetStartingMaxHealth(), Grown->GetAbominationDamageMultiplier(),
							Grown->AbominationGearMore));
	TestTrue(TEXT("two kills and a city make it stronger than a city alone"), Expected > UCataclysmSurgeScheduler::AbominationStep);
	TestEqual(TEXT("its health"), Grown->GetStartingMaxHealth(), Base->GetStartingMaxHealth() * Expected,
			  Base->GetStartingMaxHealth() * 1e-4f);
	TestEqual(TEXT("its damage"), Grown->GetAbominationDamageMultiplier(), Expected, 1e-4f);
	TestEqual(TEXT("its gear"), Grown->AbominationGearMore, Expected, 1e-4f);
	TestEqual(TEXT("CONTROL: another Cataclysm's boss does not grow"), Control->GetAbominationDamageMultiplier(), 1.0f);
	TestEqual(TEXT("CONTROL: nor its gear"), Control->AbominationGearMore, 1.0f);
	return true;
}

/**
 * A LAIR CUT TO ONE FLOOR IS ONE WAVE, AND THE CURSED ABOMINATION WALKS IN WITH IT. The owner, 2026-12-27: "If you reduce the
 * number of floors in a dungeon to 1, they stop spawning bosses. Even the abomination quests."
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsOneFloorTest,
	"Cataclysm.AbominationLairs.ALairOfOneFloorHasTheCursedAbominationInItsOneWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsOneFloorTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	ACataclysmDungeonGameMode* TwoMode = nullptr;
	const ACataclysmEnemyCharacter* const OfTwo = TheLastWavesGatekeeper(*this, World, ECataclysmType::Death, 0, TwoMode);
	ACataclysmDungeonGameMode* Mode = nullptr;
	const ACataclysmEnemyCharacter* const OfOne =
		TheLastWavesGatekeeper(*this, World, ECataclysmType::Death, 0, Mode, /*Killed=*/0, /*Floors=*/1);
	if (!TestNotNull(TEXT("CONTROL: a lair of two floors has its boss in its last wave"), OfTwo)
		|| !TestNotNull(TEXT("**a lair of one floor has its boss**"), OfOne))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it is one floor deep"), Mode->ChooseTotalFloors(), 1);
	TestTrue(TEXT("set-up: and that floor is a wave"), Mode->FloorBrief.bWaveWalksIn);
	TestTrue(TEXT("and it is the same boss, the Cursed Abomination"), OfOne->GetClass() == OfTwo->GetClass());
	return true;
}

/**
 * A lair cleared makes the lair that stands already stronger at once, and the map and the city screen say why. CONTROLS: a
 * cleared Quest dungeon of War's and an ordinary dungeon of Death's change nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsKillCountsTest,
	"Cataclysm.AbominationLairs.AClearedLairMakesTheOneStandingStrongerAndBothScreensSayWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsKillCountsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	const FCataclysmCity& City = *Run->Map->Find(Run->Map->ExposedCities()[0]);
	Place(*Run, 821, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Run->Dungeons.Last().CitiesFallenBefore = 3;
	Place(*Run, 822, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Place(*Run, 823, ECataclysmDungeonType::Quest, ECataclysmType::War, City);
	Place(*Run, 824, ECataclysmDungeonType::Basic, ECataclysmType::Death, City);
	const float Before = Run->AbominationMultiplierFor(821);
	const auto OnTheMap = [Run] { return UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 821); };
	const FString MapBefore = OnTheMap();
	TestTrue(TEXT("before any kill the map names the cities alone"), MapBefore.EndsWith(TEXT("1.33 times as strong (3 cities lost)")));
	TestTrue(TEXT("set-up: two others were cleared"), Run->ClearDungeon(823) && Run->ClearDungeon(824));
	TestEqual(TEXT("CONTROL: neither counts as an Abomination killed"), Run->AbominationsKilled(), 0);
	TestEqual(TEXT("CONTROL: nor makes one stronger"), Run->AbominationMultiplierFor(821), Before);

	TestTrue(TEXT("set-up: the other lair was cleared"), Run->ClearDungeon(822));
	TestEqual(TEXT("one Abomination has been killed"), Run->AbominationsKilled(), 1);
	TestEqual(TEXT("the lair standing already is stronger by the step"), Run->AbominationMultiplierFor(821),
			  Before * UCataclysmSurgeScheduler::AbominationStepPerKill, 1e-5f);
	const TCHAR* const Says = TEXT("its Abomination 1.46 times as strong (3 cities lost, 1 Abomination killed)");
	const TArray<FString> OnTheCity = UCataclysmCityScreenLayout::DungeonLinesFor(Run, City.CityId);
	AddInfo(FString::Printf(TEXT("AFTER A KILL: '%s' | '%s'"), *OnTheMap(), OnTheCity.IsEmpty() ? TEXT("") : *OnTheCity[0]));
	TestTrue(TEXT("the map says so and why"), OnTheMap().EndsWith(Says));
	TestTrue(TEXT("and so does the city screen"), OnTheCity.Num() == 1 && OnTheCity[0].Contains(Says));
	return true;
}

// ---------------------------------------------------------------------------
// The map and the save
// ---------------------------------------------------------------------------

/** The capital map names a lair and how strong its Abomination is. CONTROL: War's Quest dungeon reads as before. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsMapTest,
	"Cataclysm.AbominationLairs.TheMapNamesALairAndItsAbominationsStrength",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsMapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	const FCataclysmCity& City = *Run->Map->Find(Run->Map->ExposedCities()[0]);
	Place(*Run, 801, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Run->Dungeons.Last().SubType = ECataclysmDungeonSubType::Horde;
	Run->Dungeons.Last().CitiesFallenBefore = 2;
	Place(*Run, 802, ECataclysmDungeonType::Quest, ECataclysmType::War, City);
	Run->Dungeons.Last().SubType = ECataclysmDungeonSubType::Siege;
	const FString Lair = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 801);
	const FString War = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 802);
	AddInfo(FString::Printf(TEXT("MAP: '%s' | '%s'"), *Lair, *War));
	TestTrue(TEXT("a lair is named as one"), Lair.StartsWith(TEXT("Abomination lair of 4 floors")));
	TestTrue(TEXT("with its Abomination's strength"), Lair.Contains(TEXT("its Abomination ")));
	TestFalse(TEXT("CONTROL: War's Quest dungeon is no lair"), War.Contains(TEXT("Abomination")));
	return true;
}

/** A gathered run record carries a lair's count, and a load reads it. CONTROL: a dungeon that is no lair, nought. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsSaveTest,
	"Cataclysm.AbominationLairs.AGatheredRunRecordCarriesTheCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsSaveTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	const FCataclysmCity& City = *Run->Map->Find(Run->Map->ExposedCities()[0]);
	Place(*Run, 811, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Run->Dungeons.Last().CitiesFallenBefore = 5;
	Place(*Run, 812, ECataclysmDungeonType::Basic, ECataclysmType::Death, City);

	UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>();
	FString Why;
	if (!TestTrue(TEXT("the dungeons are gathered"), FCataclysmSaveGather::DungeonsFrom(*Run, *Record, Why)))
	{
		AddError(Why);
		return false;
	}
	Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
	FString Text;
	FString Error;
	if (!TestTrue(TEXT("it is written"), FCataclysmSaveStorage::ToJson(Record, Text, Error)))
	{
		AddError(Error);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("and read back"), Read))
	{
		AddError(Message);
		return false;
	}
	const FCataclysmDungeon* Lair = Read->Dungeons.FindByPredicate(
		[](const FCataclysmDungeon& Dungeon) { return Dungeon.DungeonId == 811; });
	const FCataclysmDungeon* Other = Read->Dungeons.FindByPredicate(
		[](const FCataclysmDungeon& Dungeon) { return Dungeon.DungeonId == 812; });
	if (!TestNotNull(TEXT("the lair is read"), Lair) || !TestNotNull(TEXT("and the other"), Other))
	{
		return false;
	}
	TestEqual(TEXT("its count is carried"), Lair->CitiesFallenBefore, 5);
	TestEqual(TEXT("CONTROL: a dungeon that is no lair, nought"), Other->CitiesFallenBefore, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
