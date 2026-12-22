// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDoublesDamage.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerBuild.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmTimedClock.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A Timed dungeon's clock. `docs/Cataclysm_GDD_v2.md`, Dungeon Sub-Types: "Failing the time limit is treated as dying.
 * Killing enemies adds time." `Cataclysm.TimedDungeon.` IS A NEW GROUP and selects these and nothing else.
 *
 * WHAT THESE COVER: the figures of every tier; which dungeons have a clock; what a floor and a kill give; the death at
 * nought and that it is an ordinary one; that the clock stands still while the game is paused; the save; the items the
 * last floor's boss drops for the time left; and the words a player reads before entering. NOT COVERED: how the clock and
 * the line under it look on the screen, which no headless run draws.
 */
namespace CataclysmTimedDungeonTest
{
	using Clock = FCataclysmTimedClock;
	using Vital = UCataclysmVitalAttributeSet;

	/** The tier every walk here is at, so that its figures are not tier 1's. */
	static constexpr int32 Tier = 2;

	/** A world with a game instance, a possessed character and a dungeon game mode that listens to deaths. What its save
	 *  writer saves is deleted when the test ends (`FCataclysmTestSaves`). */
	struct FTimedScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;

		FTimedScene()
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				return;
			}
			Instance = NewObject<UCataclysmGameInstance>();
			World->SetGameInstance(Instance);
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (State && Controller && Character)
			{
				Controller->SetPlayerState(State);
				Controller->Possess(Character);
				State->SetCataclysmOrderSeed(24681357);
			}
			Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
			if (Mode)
			{
				Mode->StartPlay(); // Where it begins to listen to deaths, without which no kill gives a second.
				Mode->ImpRarityStep = 0;
				Mode->DungeonModifiers = {};
			}
		}

		~FTimedScene()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FTimedScene(const FTimedScene&) = delete;
		FTimedScene& operator=(const FTimedScene&) = delete;

		bool IsUsable() const { return World && Instance && State && Character && Mode; }
		float Left() const { return Mode->ClockOfTheWalk().SecondsLeft(); }
		bool Runs() const { return Mode->ClockOfTheWalk().IsRunning(); }
	};

	/** A run on day 1 with one dungeon of three floors, of this sub-type and kind. Answers its number, or `INDEX_NONE`. */
	int32 BeginARunWith(FTimedScene& Scene, ECataclysmDungeonSubType SubType, ECataclysmDungeonType Type)
	{
		Scene.State->SetDifficultyTier(Tier);
		UCataclysmEmpireRun* Run = Scene.Instance->BeginACharactersEmpireRun(
			31, Scene.State->GetCataclysmOrderSeed(), ECataclysmSurgeMode::Static, /* LethalityRung */ 0, Tier);
		if (!Run || !Run->Map || !Run->Clock || Run->ActiveCataclysms.IsEmpty())
		{
			return INDEX_NONE;
		}
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		const FCataclysmCity* Outpost = Run->Map->Cities.FindByPredicate([](const FCataclysmCity& City)
			{ return City.Tier == ECataclysmCityTier::Outpost && !City.bFallen; });
		if (!Outpost)
		{
			return INDEX_NONE;
		}

		const bool bTheBoss = Type == ECataclysmDungeonType::Cataclysm;
		FCataclysmDungeon Placed;
		Placed.DungeonId = Run->NextDungeonId;
		Placed.Type = Type;
		Placed.SubType = SubType;
		Placed.SpawnedDay = Run->Day();
		Placed.CityId = bTheBoss ? INDEX_NONE : Outpost->CityId;
		Placed.CityTier = bTheBoss ? ECataclysmCityTier::Pillar : Outpost->Tier;
		Placed.Floors = 3;
		Placed.ResolveDays = bTheBoss ? UCataclysmSurgeScheduler::NeverResolveDays : 100.0f;
		if (bTheBoss)
		{
			Placed.Cataclysm = Run->ActiveCataclysms.Last();
			Placed.Arenas = Run->ActiveCataclysms;
		}
		Placed.WalkDays = 3.0f;
		Run->NextDungeonId = Placed.DungeonId + 1;
		Run->Dungeons.Add(Placed);
		return Run->Clock->AddDungeon(Placed.DungeonId, Placed.Floors)
				&& Run->Clock->SetResolveDays(Placed.DungeonId, Placed.ResolveDays)
			? Placed.DungeonId
			: INDEX_NONE;
	}

	/** Play of `Seconds`, in frames of a quarter of a second, with nothing on the floor to hurt the character. */
	void Play(FTimedScene& Scene, float Seconds)
	{
		Scene.Mode->ClearFloorEnemies();
		for (float Played = 0.0f; Played < Seconds; Played += ACataclysmDungeonGameMode::SecondsBetweenWaveChecks)
		{
			Scene.Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
		}
	}

	ACataclysmEnemyCharacter* Creature(UWorld* World, float Along)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), FVector(Along, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		}
		return Made;
	}

	/** Kills `Victim` by a blow of `Killer`'s. A blow and not a loss of health: a death names its killer by the last blow. */
	void KillByABlow(AActor* Killer, AActor* Victim)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotBeRetaliatedAgainst = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Killer, Victim, 100000000.0f, Delivery);
	}
}

#define CATACLYSM_TIMED_DUNGEON_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/** The clock alone: each tier's seconds, the first and the last floor's, a kill's, what stops it, and how it is shown. */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedFiguresTest, "Cataclysm.TimedDungeon.EachTierGivesItsSecondsAndTheyCarryOver")
{
	using namespace CataclysmTimedDungeonTest;

	const float Expected[] = {180.0f, 165.0f, 150.0f, 135.0f, 120.0f, 105.0f, 90.0f, 75.0f};
	for (int32 AtTier = 1; AtTier <= 8; ++AtTier)
	{
		TestEqual(FString::Printf(TEXT("tier %d: a floor's seconds"), AtTier), Clock::SecondsAFloor(AtTier),
				  Expected[AtTier - 1]);
	}
	TestEqual(TEXT("a tier below the first is the first"), Clock::SecondsAFloor(0), 180.0f);
	TestEqual(TEXT("and one above the last is the last"), Clock::SecondsAFloor(9), 75.0f);

	Clock One;
	One.ReachFloor(1, true, false);
	One.NoteKill();
	TestEqual(TEXT("CONTROL: a clock that has not begun is given nothing"), One.SecondsLeft(), 0.0f);
	TestFalse(TEXT("and never runs out"), One.Step(1.0f));

	One.Begin();
	One.ReachFloor(1, true, false);
	TestEqual(TEXT("the first floor gives twice its seconds"), One.SecondsLeft(), 360.0f);
	TestFalse(TEXT("play takes seconds off"), One.Step(100.0f));
	One.ReachFloor(1, false, false);
	TestEqual(TEXT("what is left carries over to the next floor"), One.SecondsLeft(), 440.0f);
	One.NoteKill();
	TestEqual(TEXT("a kill gives one"), One.SecondsLeft(), 441.0f);
	One.ReachFloor(1, false, true);
	TestEqual(TEXT("the last floor gives its seconds and a minute"), One.SecondsLeft(), 681.0f);
	TestEqual(TEXT("and all of it is counted as given"), One.SecondsGiven(), 781.0f);
	TestTrue(TEXT("it runs out"), One.Step(1000.0f));
	TestEqual(TEXT("at nought and not below"), One.SecondsLeft(), 0.0f);
	TestTrue(TEXT("and says so again on the next step, for a character something kept alive"), One.Step(0.25f));
	One.Stop();
	TestFalse(TEXT("a stopped clock never runs out"), One.Step(1.0f));

	TestEqual(TEXT("shown rounded up"), Clock::Shown(244.2f), FString(TEXT("4:05")));
	TestEqual(TEXT("so a part of a second still shows"), Clock::Shown(0.1f), FString(TEXT("0:01")));
	TestEqual(TEXT("and nought shows as nought"), Clock::Shown(0.0f), FString(TEXT("0:00")));
	return true;
}

/** Walks a Timed dungeon of three floors to its last; and CONTROLS, one of no sub-type and a Timed boss dungeon. */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedWalkTest, "Cataclysm.TimedDungeon.OnlyATimedDungeonHasAClockAndEachFloorAddsToIt")
{
	using namespace CataclysmTimedDungeonTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest;

	struct FCase { const TCHAR* Name; ECataclysmDungeonSubType SubType; ECataclysmDungeonType Type; bool bHasOne; };
	for (const FCase& Case : {
			 FCase{TEXT("a Timed dungeon"), ECataclysmDungeonSubType::Timed, ECataclysmDungeonType::Basic, true},
			 FCase{TEXT("a Timed Quest dungeon"), ECataclysmDungeonSubType::Timed, ECataclysmDungeonType::Quest, true},
			 FCase{TEXT("CONTROL, no sub-type"), ECataclysmDungeonSubType::None, ECataclysmDungeonType::Basic, false},
			 FCase{TEXT("a Timed boss dungeon"), ECataclysmDungeonSubType::Timed, ECataclysmDungeonType::Cataclysm, false}})
	{
		FTimedScene Scene;
		const int32 Dungeon = Scene.IsUsable() ? BeginARunWith(Scene, Case.SubType, Case.Type) : INDEX_NONE;
		if (!TestTrue(FString::Printf(TEXT("set-up: %s was entered"), Case.Name),
					  Dungeon != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Dungeon)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("CLOCK: %s: runs %s, %.0f seconds on floor 1"), Case.Name,
								Scene.Runs() ? TEXT("yes") : TEXT("no"), Scene.Left()));
		TestEqual(FString::Printf(TEXT("%s: whether a clock runs"), Case.Name), Scene.Runs(), Case.bHasOne);
		TestEqual(FString::Printf(TEXT("%s: its first floor's seconds"), Case.Name), Scene.Left(),
				  Case.bHasOne ? 330.0f : 0.0f);

		// WHAT THE PLAYER READS BEFORE ENTERING, on the empire map and the city screen.
		const FString Told = UCataclysmEmpireMapLayout::ClockPartFor(Scene.Instance->EmpireRun, Dungeon);
		TestEqual(FString::Printf(TEXT("%s: whether its clock is explained"), Case.Name), !Told.IsEmpty(), Case.bHasOne);
		if (Case.Type == ECataclysmDungeonType::Cataclysm)
		{
			TestTrue(TEXT("a Timed boss dungeon says it has no clock"),
					 UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Scene.Instance->EmpireRun)
						 .Contains(TEXT("It is Timed, but a boss dungeon has no clock.")));
		}
		if (!Case.bHasOne)
		{
			continue;
		}
		TestTrue(TEXT("with this tier's own figure"),
				 Told.Contains(TEXT("Each floor gives 2:45, the first one twice that, the last one 1:00 more.")));

		TestTrue(TEXT("set-up: down to floor 2"), Scene.Mode->GoDownOneFloor(Scene.Character));
		TestEqual(TEXT("floor 2 adds its seconds to what is left"), Scene.Left(), 495.0f);
		TestTrue(TEXT("set-up: down to floor 3, the last"),
				 Scene.Mode->GoDownOneFloor(Scene.Character) && Scene.Mode->IsOnTheLastFloor());
		TestEqual(TEXT("the last floor adds a minute more"), Scene.Left(), 720.0f);
		Scene.Mode->LeaveEmpireDungeon();
		TestFalse(TEXT("and no clock runs once the dungeon is left"), Scene.Runs());
	}
	return true;
}

/** The player's kill gives a second. CONTROLS: a creature whose death pays nothing, and one another creature killed. */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedKillTest, "Cataclysm.TimedDungeon.AKillThatPaysGivesASecondAndNoOtherDeathDoes")
{
	using namespace CataclysmTimedDungeonTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest;

	FTimedScene Scene;
	const int32 Dungeon = Scene.IsUsable()
		? BeginARunWith(Scene, ECataclysmDungeonSubType::Timed, ECataclysmDungeonType::Basic)
		: INDEX_NONE;
	if (!TestTrue(TEXT("set-up: a Timed dungeon was entered"),
				  Dungeon != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Dungeon)))
	{
		return false;
	}
	Scene.Mode->ClearFloorEnemies();
	const float Before = Scene.Left();

	ACataclysmEnemyCharacter* Paying = Creature(Scene.World, 300.0f);
	ACataclysmEnemyCharacter* Unpaid = Creature(Scene.World, 600.0f);
	ACataclysmEnemyCharacter* Others = Creature(Scene.World, 900.0f);
	ACataclysmEnemyCharacter* Killer = Creature(Scene.World, 1200.0f);
	if (!TestTrue(TEXT("set-up: four creatures"), Paying && Unpaid && Others && Killer))
	{
		return false;
	}
	Unpaid->bDiesUnpaid = true;

	KillByABlow(Scene.Character, Unpaid);
	TestTrue(TEXT("set-up: the unpaid creature died"), UCataclysmSkillEffects::IsDead(Unpaid));
	TestEqual(TEXT("CONTROL: a death that pays nothing gives nothing"), Scene.Left(), Before);

	KillByABlow(Killer, Others);
	TestTrue(TEXT("set-up: the other creature's victim died"), UCataclysmSkillEffects::IsDead(Others));
	TestEqual(TEXT("CONTROL: a kill that is not the player's gives nothing"), Scene.Left(), Before);

	KillByABlow(Scene.Character, Paying);
	TestTrue(TEXT("set-up: the player's victim died"), UCataclysmSkillEffects::IsDead(Paying));
	TestEqual(TEXT("the player's kill gives a second"), Scene.Left(), Before + 1.0f);
	return true;
}

/**
 * The clock runs out on a marked character within the seconds in which its own debt would count as its double's kill: it
 * dies, and the death is an ordinary one, so the walk ends and the run goes on. Prints "OUT OF TIME".
 */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedDeathTest, "Cataclysm.TimedDungeon.AtNoughtTheCharacterDiesAnOrdinaryDeath")
{
	using namespace CataclysmTimedDungeonTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest;

	FTimedScene Scene;
	const int32 Dungeon = Scene.IsUsable()
		? BeginARunWith(Scene, ECataclysmDungeonSubType::Timed, ECataclysmDungeonType::Basic)
		: INDEX_NONE;
	UCataclysmEmpireRun* Run = Scene.Instance ? Scene.Instance->EmpireRun : nullptr;
	if (!TestTrue(TEXT("set-up: a Timed dungeon was entered"),
				  Dungeon != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Dungeon)))
	{
		return false;
	}
	Scene.State->MarkByConsumption();
	Scene.State->SetConsumptionBuild(FCataclysmPlayerBuild::Of(*Scene.Character));

	UCataclysmAbilitySystemComponent* Abilities =
		Cast<UCataclysmAbilitySystemComponent>(Scene.Character->GetAbilitySystemComponent());
	const auto Dead = [&]() { return UCataclysmSkillEffects::IsDead(Scene.Character); };

	// PLAYED DOWN TO THE LAST TWO SECONDS BY THE CLOCK ITSELF.
	Play(Scene, Scene.Left() - 2.0f);
	if (!TestTrue(TEXT("set-up: about two seconds are left"), Scene.Left() > 0.5f && Scene.Left() < 3.0f)
		|| !TestFalse(TEXT("CONTROL: with time left the character lives"), Dead())
		|| !TestNotNull(TEXT("set-up: an ability system"), Abilities))
	{
		return false;
	}
	Abilities->TheDoubleLastTookHealthAtSeconds = Scene.World->GetTimeSeconds();
	Play(Scene, 3.0f);
	const bool bDied = Dead();
	const bool bTheDoubles = Scene.Mode->ThePlayerWasKilledByTheDouble();
	Scene.Character->Revive();
	AddInfo(FString::Printf(TEXT("OUT OF TIME: died %s; the double's %s; the run %s; the walk %s"),
							bDied ? TEXT("yes") : TEXT("NO"), bTheDoubles ? TEXT("YES") : TEXT("no"),
							Run && Run->bLost ? TEXT("LOST") : TEXT("kept"),
							Scene.Mode->EmpireDungeonId == INDEX_NONE ? TEXT("ended") : TEXT("GOES ON")));

	TestTrue(TEXT("at nought the character dies"), bDied);
	TestFalse(TEXT("and it is not the double's kill"), bTheDoubles);
	TestFalse(TEXT("so the run is not lost"), Run && Run->bLost);
	TestEqual(TEXT("the walk ended, as for any death"), Scene.Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));
	TestNull(TEXT("and the dungeon resolved"), Run ? Run->FindDungeon(Dungeon) : nullptr);
	TestFalse(TEXT("and no clock runs"), Scene.Runs());
	return true;
}

/** The world ticked while it runs, and as long again while it is paused through the engine's own pause. */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedPauseTest, "Cataclysm.TimedDungeon.TheClockStandsStillWhileTheGameIsPaused")
{
	using namespace CataclysmTimedDungeonTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest;

	FTimedScene Scene;
	const int32 Dungeon = Scene.IsUsable()
		? BeginARunWith(Scene, ECataclysmDungeonSubType::Timed, ECataclysmDungeonType::Basic)
		: INDEX_NONE;
	if (!TestTrue(TEXT("set-up: a Timed dungeon was entered"),
				  Dungeon != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Dungeon)))
	{
		return false;
	}
	Scene.Mode->ClearFloorEnemies();
	const auto TickTheWorld = [&]()
	{
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			++GFrameCounter; // The engine ticks an actor at most once a frame number.
			Scene.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	};
	const float AtFirst = Scene.Left();
	TickTheWorld();
	const float AfterPlay = Scene.Left();
	Scene.World->GetWorldSettings()->SetPauserPlayerState(Scene.State);
	const bool bPaused = Scene.World->IsPaused();
	TickTheWorld();
	const float AfterThePause = Scene.Left();
	Scene.World->GetWorldSettings()->SetPauserPlayerState(nullptr);
	AddInfo(FString::Printf(TEXT("PAUSED: %.2f at first, %.2f after a second of play, %.2f after a second of pause"),
							AtFirst, AfterPlay, AfterThePause));

	TestTrue(TEXT("CONTROL: a second of play takes about a second"), FMath::IsNearlyEqual(AtFirst - AfterPlay, 1.0f, 0.1f));
	TestTrue(TEXT("set-up: the world was paused"), bPaused);
	TestEqual(TEXT("a second of pause takes nothing"), AfterThePause, AfterPlay);
	return true;
}

/** A walk left and resumed from its record on floor 2; and one whose record was written before there was a clock. */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedSaveTest, "Cataclysm.TimedDungeon.ALoadedWalkHasTheSecondsItWasSavedWith")
{
	using namespace CataclysmTimedDungeonTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest;

	for (const bool bFromBeforeTheClock : {false, true})
	{
		const TCHAR* Case = bFromBeforeTheClock ? TEXT("a record from before the clock") : TEXT("a record with a clock");
		FTimedScene Scene;
		const int32 Dungeon = Scene.IsUsable()
			? BeginARunWith(Scene, ECataclysmDungeonSubType::Timed, ECataclysmDungeonType::Basic)
			: INDEX_NONE;
		if (!TestTrue(FString::Printf(TEXT("set-up: %s: entered, and down to floor 2"), Case),
					  Dungeon != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Dungeon)
						  && Scene.Mode->GoDownOneFloor(Scene.Character)))
		{
			return false;
		}
		Play(Scene, 10.0f);
		const float Left = Scene.Left();
		const float Given = Scene.Mode->ClockOfTheWalk().SecondsGiven();
		FCataclysmSavedWalk Walk = Scene.Mode->WalkStateNow();
		if (bFromBeforeTheClock)
		{
			Walk.bTimedClockRuns = false;
			Walk.TimedSecondsLeft = 0.0f;
			Walk.TimedSecondsGiven = 0.0f;
		}
		Scene.Mode->LeaveEmpireDungeon();
		TestEqual(FString::Printf(TEXT("%s: CONTROL: the clock is gone once left"), Case), Scene.Left(), 0.0f);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s: resumed on floor 2"), Case),
					  Scene.Mode->ResumeEmpireDungeon(Dungeon, 2, false, 0, &Walk)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: the clock runs"), Case), Scene.Runs());
		TestEqual(FString::Printf(TEXT("%s: the seconds left"), Case), Scene.Left(), bFromBeforeTheClock ? 165.0f : Left);
		TestEqual(FString::Printf(TEXT("%s: the seconds given"), Case), Scene.Mode->ClockOfTheWalk().SecondsGiven(),
				  bFromBeforeTheClock ? 165.0f : Given);
	}
	return true;
}

/** The scale alone, at each side of both steps, worked by hand; and the words that state it for a dungeon of 12 floors. */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedLootScaleTest, "Cataclysm.TimedDungeon.AQuarterAndAHalfOfTheTimeLeftAddItems")
{
	using namespace CataclysmTimedDungeonTest;

	struct FRow { int32 Items; float Share; int32 Dropped; };
	for (const FRow& Row : {FRow{2, 0.0f, 2}, FRow{2, 0.2499f, 2}, FRow{2, 0.25f, 3}, FRow{2, 0.4999f, 3}, FRow{2, 0.5f, 4},
							FRow{2, 1.0f, 4}, FRow{3, 0.25f, 5}, FRow{3, 0.5f, 6}, FRow{4, 0.25f, 6}, FRow{8, 0.5f, 16}})
	{
		TestEqual(FString::Printf(TEXT("%d items with %.2f%% of the time left"), Row.Items, Row.Share * 100.0f),
				  Clock::ItemsWithLeft(Row.Items, Row.Share), Row.Dropped);
	}
	TestTrue(TEXT("the entry text states the scale in this dungeon's own numbers"),
			 Clock::HowItWorks(1, 12).Contains(TEXT("That boss is sure to drop 3 items besides its other loot: 5 with 25% or "
													"more of all the time given still left, 6 with 50% or more.")));

	// A DUNGEON OF ONE FLOOR HAS NO BOSS, so nothing is said of one's items.
	TestEqual(TEXT("one floor: no boss and no items"), Clock::LastBossItems(1), 0);
	TestEqual(TEXT("CONTROL: two floors: two items"), Clock::LastBossItems(2), 2);
	TestFalse(TEXT("one floor: the entry text promises no items"), Clock::HowItWorks(1, 1).Contains(TEXT("sure to drop")));
	TestTrue(TEXT("one floor: and says that there is no boss"),
			 Clock::HowItWorks(1, 1).Contains(TEXT("A dungeon of one floor has no boss, so the clock runs until you leave.")));
	return true;
}

/**
 * The last floor's boss of a dungeon of three floors, killed with more than half, more than a quarter and less than a
 * quarter of the time left: 4, 3 and 2 guaranteed items, as the line under the clock said before the kill. CONTROL: 2 in
 * a dungeon with no clock. Prints "TIME LEFT".
 */
CATACLYSM_TIMED_DUNGEON_TEST(FCataclysmTimedLootTest, "Cataclysm.TimedDungeon.TheTimeLeftAsTheLastBossDiesDecidesItsItems")
{
	using namespace CataclysmTimedDungeonTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest;

	struct FCase { ECataclysmDungeonSubType SubType; int32 SecondsPlayed; int32 Items; };
	for (const FCase& Case : {FCase{ECataclysmDungeonSubType::Timed, 300, 4}, FCase{ECataclysmDungeonSubType::Timed, 480, 3},
							  FCase{ECataclysmDungeonSubType::Timed, 600, 2}, FCase{ECataclysmDungeonSubType::None, 0, 2}})
	{
		FTimedScene Scene;
		const int32 Dungeon = Scene.IsUsable() ? BeginARunWith(Scene, Case.SubType, ECataclysmDungeonType::Basic) : INDEX_NONE;
		if (!TestTrue(FString::Printf(TEXT("set-up: %d seconds: down to floor 3, the last"), Case.SecondsPlayed),
					  Dungeon != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Dungeon)
						  && Scene.Mode->GoDownOneFloor(Scene.Character) && Scene.Mode->GoDownOneFloor(Scene.Character)
						  && Scene.Mode->IsOnTheLastFloor()))
		{
			return false;
		}
		for (int32 Second = 0; Second < Case.SecondsPlayed; ++Second)
		{
			Scene.Mode->Tick(1.0f); // The game mode alone: the creatures of the floor stand still.
		}
		const float Share = Scene.Mode->ClockOfTheWalk().ShareLeft();
		const int32 Said = Clock::LastBossItems(3) + Scene.Mode->ItemsMoreForTheTimeLeft();

		ACataclysmEnemyCharacter* Boss = Scene.Mode->FloorBossNow();
		if (!TestNotNull(FString::Printf(TEXT("set-up: %d seconds: the last floor's boss"), Case.SecondsPlayed), Boss))
		{
			return false;
		}
		KillByABlow(Scene.Character, Boss);
		TestTrue(TEXT("set-up: the boss died"), UCataclysmSkillEffects::IsDead(Boss));
		int32 Dropped = 0;
		for (TActorIterator<ACataclysmDroppedItem> It(Scene.World); It; ++It)
		{
			Dropped += It->bAPlacedBossesGuaranteedItem ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("TIME LEFT: %d seconds played, %.1f%% left: %d items said, %d dropped"),
								Case.SecondsPlayed, Share * 100.0f, Said, Dropped));
		TestEqual(FString::Printf(TEXT("%d seconds played: the guaranteed items dropped"), Case.SecondsPlayed), Dropped,
				  Case.Items);
		TestEqual(FString::Printf(TEXT("%d seconds played: as the line under the clock said"), Case.SecondsPlayed), Said,
				  Case.Items);
		TestFalse(TEXT("and the clock stopped"), Scene.Runs());
	}
	return true;
}

#undef CATACLYSM_TIMED_DUNGEON_TEST

#endif // WITH_AUTOMATION_TESTS
