// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dom/JsonObject.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * A death in an arena of the Cataclysm boss dungeon loses the run, and the next run begins at once at the SAME tier,
 * against the same Cataclysms by name. Issue #3034, slice S5 of `docs/Proposal_Cataclysm_Boss_Room.md`. The owner,
 * 2026-12-04: "Either you beat it and move to the next tier, or you lose and have to restart that tier". The rulings R1
 * to R7 are the coordinating session's of 2026-12-04, recorded in `docs/DECISIONS.md`.
 *
 * `Cataclysm.LosingTheRun.` IS A NEW GROUP and selects these and nothing else. The win's counterpart is
 * `Cataclysm.WinningTheRun.`, whose scene this group's copies.
 *
 * THE DEATH GOES THROUGH THE PATH EVERY DEATH GOES THROUGH: the character's health taken to nothing, then
 * `ACataclysmPlayerCharacter::Revive`, which the respawn timer calls in play and which calls
 * `ACataclysmDungeonGameMode::EndTheDungeonForADeath`.
 *
 * THESE TESTS TOUCH THE DISK: a death writes both records, and the trip back to the capital writes them again. Every
 * slot is named by an identifier made for the test, and the test's account slot (which ends in `_AutomationTest` while
 * a test runs), are deleted on every way out.
 */
namespace CataclysmLosingTheRunTest
{
	static constexpr int32 SaveUserIndex = UCataclysmSaveWriter::UserIndex;

	/** The character's Cataclysm order seed every test gives it, which nothing else depends on. */
	static constexpr int32 TheCharactersSeed = 13572468;

	/** Waits, briefly, for a slot to exist with no write to it in flight. */
	bool WaitForTheSlot(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FPlatformTime::Seconds() < GiveUpAt)
		{
			if (UGameplayStatics::DoesSaveGameExist(SlotName, SaveUserIndex)
				&& !FCataclysmSaveStorage::HasAWriteInFlight(SlotName))
			{
				return true;
			}
			FPlatformProcess::Sleep(0.01f);
		}
		return false;
	}

	/** Deletes a slot once nothing is writing it. */
	void DeleteTheSlot(const FString& SlotName)
	{
		if (SlotName.IsEmpty())
		{
			return;
		}
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		if (UGameplayStatics::DoesSaveGameExist(SlotName, SaveUserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(SlotName, SaveUserIndex);
		}
	}

	/** Reads a record out of a slot, or null. */
	template <typename TRecord>
	TRecord* ReadTheSlot(const FString& SlotName)
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
		FString Message;
		return Cast<TRecord>(FCataclysmSaveStorage::ReadFromSlot(SlotName, SaveUserIndex, TRecord::StaticClass(),
																	GetTransientPackage(), Result, Message));
	}

	/**
	 * A world with a game instance, a possessed character of the Standard offline partition, a save writer writing to
	 * the test's own slots, and a dungeon game mode that has begun play: `Cataclysm.WinningTheRun.`'s scene, with the
	 * character given a partition so it has an account record to bank in and hold gold in.
	 */
	struct FLossScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmSaveWriter* Writer = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		FCataclysmCharacterPartition Partition;

		FString StartRunSlot;
		FString StartCharacterSlot;
		FGuid RunId;
		FGuid CharacterId;

		bool IsUsable() const
		{
			return World && Instance && State && Character && Character->GetAbilitySystemComponent() && Writer && Mode;
		}

		FString RunSlot() const { return UCataclysmSavePartition::RunSlotName(RunId); }
		FString CharacterSlot() const { return UCataclysmSavePartition::CharacterSlotName(CharacterId); }

		/** Every slot this scene could have written, deleted, the test's account slot with them. */
		void ForgetTheSlots() const
		{
			DeleteTheSlot(RunSlot());
			DeleteTheSlot(CharacterSlot());
			DeleteTheSlot(StartRunSlot);
			DeleteTheSlot(StartCharacterSlot);
			DeleteTheSlot(UCataclysmGameInstance::AccountSlotFor(Partition));
		}
	};

	FLossScene MakeLossScene()
	{
		FLossScene Out;
		Out.Partition.Lethality = ECataclysmLethality::Standard;
		Out.Partition.Population = ECataclysmPopulation::Offline;
		DeleteTheSlot(UCataclysmGameInstance::AccountSlotFor(Out.Partition));

		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}

		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);

		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			Out.State->SetIdentity(TEXT("Loses A Run"), Out.Partition);
			Out.State->SetCataclysmOrderSeed(TheCharactersSeed);
		}

		Out.Writer = UCataclysmSaveWriter::In(Out.World);
		Out.Mode = Out.World->SpawnActor<ACataclysmDungeonGameMode>();
		if (Out.Mode)
		{
			Out.Mode->StartPlay();
		}
		if (Out.Writer && Out.Mode)
		{
			Out.StartRunSlot = Out.Writer->RunSlotName();
			Out.StartCharacterSlot = Out.Writer->CharacterSlotName();
			Out.RunId = FGuid::NewGuid();
			Out.CharacterId = FGuid::NewGuid();
			Out.Writer->BeginRun(Out.RunId, Out.CharacterId, Out.Mode->DungeonName, Out.Mode->FloorNumber);
		}
		return Out;
	}

	/**
	 * The Cataclysm boss dungeon, put on the board by hand as `Cataclysm.WinningTheRun.` puts it, with one arena per
	 * active Cataclysm, the newest last, as slice S2 records them. Answers its number, or `INDEX_NONE`.
	 */
	int32 PlaceTheBossByHand(UCataclysmEmpireRun& Run)
	{
		if (Run.Clock == nullptr || Run.ActiveCataclysms.IsEmpty())
		{
			return INDEX_NONE;
		}

		FCataclysmDungeon Boss;
		Boss.DungeonId = Run.NextDungeonId;
		Boss.Type = ECataclysmDungeonType::Cataclysm;
		Boss.SubType = ECataclysmDungeonSubType::None;
		Boss.Cataclysm = Run.ActiveCataclysms.Last();
		Boss.CityId = INDEX_NONE;
		Boss.CityTier = ECataclysmCityTier::Pillar;
		Boss.Arenas = Run.ActiveCataclysms;
		Boss.Floors = Boss.Arenas.Num();
		Boss.WalkDays = static_cast<float>(Boss.Floors);
		Boss.ResolveDays = UCataclysmSurgeScheduler::NeverResolveDays;
		Boss.SpawnedDay = Run.Day();

		Run.NextDungeonId = Boss.DungeonId + 1;
		Run.Dungeons.Add(Boss);
		if (!Run.Clock->AddDungeon(Boss.DungeonId, Boss.Floors)
			|| !Run.Clock->SetResolveDays(Boss.DungeonId, Boss.ResolveDays))
		{
			return INDEX_NONE;
		}
		return Boss.DungeonId;
	}

	/**
	 * An ordinary dungeon put on a standing Outpost by hand, three floors, with a hundred days on its timer and no
	 * damage. Answers its number, or `INDEX_NONE`.
	 */
	int32 PlaceAnOrdinaryOneByHand(UCataclysmEmpireRun& Run)
	{
		if (Run.Clock == nullptr || Run.Map == nullptr)
		{
			return INDEX_NONE;
		}
		const FCataclysmCity* Outpost = nullptr;
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen)
			{
				Outpost = &City;
				break;
			}
		}
		if (Outpost == nullptr)
		{
			return INDEX_NONE;
		}

		FCataclysmDungeon Ordinary;
		Ordinary.DungeonId = Run.NextDungeonId;
		Ordinary.Type = ECataclysmDungeonType::Basic;
		Ordinary.SubType = ECataclysmDungeonSubType::None;
		Ordinary.CityId = Outpost->CityId;
		Ordinary.CityTier = Outpost->Tier;
		Ordinary.Floors = 3;
		Ordinary.WalkDays = 3.0f;
		Ordinary.ResolveDays = 100.0f;
		Ordinary.SpawnedDay = Run.Day();

		Run.NextDungeonId = Ordinary.DungeonId + 1;
		Run.Dungeons.Add(Ordinary);
		if (!Run.Clock->AddDungeon(Ordinary.DungeonId, Ordinary.Floors)
			|| !Run.Clock->SetResolveDays(Ordinary.DungeonId, Ordinary.ResolveDays))
		{
			return INDEX_NONE;
		}
		return Ordinary.DungeonId;
	}

	/**
	 * The character at this tier, its run begun as a character's run is begun, on day 1 with the opening wave taken
	 * off the board, and the boss placed by hand. Answers the boss's number, or `INDEX_NONE`.
	 */
	int32 BeginAtTierWithTheBoss(FLossScene& Scene, int32 Tier, int32 RunSeed)
	{
		Scene.State->SetDifficultyTier(Tier);
		UCataclysmEmpireRun* Run = Scene.Instance->BeginACharactersEmpireRun(
			RunSeed, Scene.State->GetCataclysmOrderSeed(), ECataclysmSurgeMode::Static, /* LethalityRung */ 0, Tier);
		if (Run == nullptr || Run->Map == nullptr || Run->Clock == nullptr)
		{
			return INDEX_NONE;
		}
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		return PlaceTheBossByHand(*Run);
	}

	/** Walks into a dungeon, down to this floor, and dies there; then stands up, as the respawn timer does. */
	bool DieOnFloor(FAutomationTestBase& Test, FLossScene& Scene, int32 DungeonId, int32 Floor)
	{
		if (!Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
		{
			return false;
		}
		if (Floor > 1
			&& !Test.TestTrue(FString::Printf(TEXT("set-up: floor %d was reached"), Floor),
							  Scene.Mode->GoToFloor(Floor, Scene.Character)))
		{
			return false;
		}
		UCataclysmSkillEffects::ReduceHealthDirectly(Scene.Character, Scene.Character, 1000000.0f);
		if (!Test.TestTrue(TEXT("set-up: the character died"), UCataclysmSkillEffects::IsDead(Scene.Character)))
		{
			return false;
		}
		Scene.Character->Revive();
		return true;
	}

	/** A list of Cataclysms as their names, comma separated, in order. */
	FString NamesOf(const TArray<ECataclysmType>& Cataclysms)
	{
		TArray<FString> Out;
		for (const ECataclysmType Cataclysm : Cataclysms)
		{
			Out.Add(UCataclysmRoster::NameFor(Cataclysm).ToString());
		}
		return FString::Join(Out, TEXT(", "));
	}

	/**
	 * Sets the playtest switch and puts it back when the scope ends, at the console's own priority, as
	 * `CataclysmDungeonCostsDaysTests.cpp`'s `FScopedDeathSwitch` does.
	 */
	struct FTheSwitchSetTo
	{
		IConsoleVariable* Switch = nullptr;
		int32 Was = 0;

		explicit FTheSwitchSetTo(int32 Value)
			: Switch(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DeathKeepsThePlayerInTheDungeon")))
		{
			if (Switch != nullptr)
			{
				Was = Switch->GetInt();
				Switch->Set(Value, ECVF_SetByConsole);
			}
		}

		~FTheSwitchSetTo()
		{
			if (Switch != nullptr)
			{
				Switch->Set(Was, ECVF_SetByConsole);
			}
		}
	};
}

// ---------------------------------------------------------------------------
// The last arena
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLosingTheRunSameTierTest,
	"Cataclysm.LosingTheRun.ADeathInTheLastArenaBeginsTheNextRunAtTheSameTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character at tier 3 dies in the last of its three arenas: the walk ends, the run is lost on the day it had reached,
 * and a new run begins at once at tier 3, facing the same three Cataclysms in the same order. No boss defeat is
 * recorded and the character's tier does not move. The new run carries the lost-run line's four figures, and the
 * player is sent to the capital with the lost-run line as the notice.
 *
 * CONTROL: the same character in a second world, dying in an ordinary dungeon, keeps its run. Prints "LOST SAME TIER".
 */
bool FCataclysmLosingTheRunSameTierTest::RunTest(const FString& Parameters)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	using namespace CataclysmLosingTheRunTest;

	// CONTROL: A DEATH IN AN ORDINARY DUNGEON KEEPS THE RUN.
	bool bControlKept = false;
	bool bControlLost = true;
	{
		FLossScene Scene = MakeLossScene();
		if (!TestTrue(TEXT("set-up: the control's world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };
		if (!TestTrue(TEXT("set-up: the control's tier 3 run was begun"),
					  BeginAtTierWithTheBoss(Scene, /* Tier */ 3, /* RunSeed */ 23) != INDEX_NONE))
		{
			return false;
		}
		UCataclysmEmpireRun* Before = Scene.Instance->EmpireRun;
		const int32 Ordinary = PlaceAnOrdinaryOneByHand(*Before);
		if (!TestTrue(TEXT("set-up: an ordinary dungeon was placed"), Ordinary != INDEX_NONE)
			|| !DieOnFloor(*this, Scene, Ordinary, /* Floor */ 1))
		{
			return false;
		}
		bControlKept = Scene.Instance->EmpireRun == Before;
		bControlLost = Before->bLost;
	}

	FLossScene Scene = MakeLossScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };

	const int32 BossId = BeginAtTierWithTheBoss(Scene, /* Tier */ 3, /* RunSeed */ 11);
	if (!TestTrue(TEXT("set-up: a tier 3 run was begun with its boss on the board"), BossId != INDEX_NONE))
	{
		return false;
	}
	UCataclysmEmpireRun* LostRun = Scene.Instance->EmpireRun;
	const TArray<ECataclysmType> Faced = LostRun->ActiveCataclysms;
	const int32 DefeatsBefore = Scene.State->GetDefeatedCataclysmBosses().Num();
	if (!DieOnFloor(*this, Scene, BossId, /* Floor */ 3))
	{
		return false;
	}
	const int32 DayItReached = LostRun->LostDay;
	UCataclysmEmpireRun* Next = Scene.Instance->EmpireRun;
	const FString Notice = Scene.Character->DeathCostNoticeAt(static_cast<float>(Scene.World->GetTimeSeconds()));
	const FString Line = UCataclysmEmpireMapLayout::LastRunLostLine(Next);

	AddInfo(FString::Printf(
		TEXT("LOST SAME TIER: control kept %s, lost %s; the lost run %s on day %d; a new run %s at tier %d facing \"%s\" "
			 "(faced \"%s\"); character tier %d, defeats %d then %d; the line's day %d tier %d arena %d of %d; walking %d; "
			 "asked for '%s'; the notice \"%s\""),
		bControlKept ? TEXT("yes") : TEXT("NO"), bControlLost ? TEXT("YES") : TEXT("no"),
		LostRun->bLost ? TEXT("lost") : TEXT("NOT lost"), DayItReached, Next != LostRun ? TEXT("yes") : TEXT("NO"),
		Next ? Next->DifficultyTier : -1, Next ? *NamesOf(Next->ActiveCataclysms) : TEXT(""), *NamesOf(Faced),
		Scene.State->GetDifficultyTier(), DefeatsBefore, Scene.State->GetDefeatedCataclysmBosses().Num(),
		Next ? Next->LastRunLostDay : -1, Next ? Next->LastRunLostTier : -1, Next ? Next->LastRunLostArena : -1,
		Next ? Next->LastRunLostArenas : -1, Scene.Mode->EmpireDungeonId, *Scene.Mode->TravelRequested(), *Notice));

	TestTrue(TEXT("CONTROL: a death in an ordinary dungeon keeps the run"), bControlKept);
	TestFalse(TEXT("CONTROL: and does not lose it"), bControlLost);
	TestTrue(TEXT("the death lost the run"), LostRun->bLost);
	TestEqual(TEXT("the walk ended"), Scene.Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));
	if (!TestTrue(TEXT("a new run began"), Next != nullptr && Next != LostRun))
	{
		return false;
	}
	TestEqual(TEXT("at the same tier"), Next->DifficultyTier, 3);
	TestEqual(TEXT("facing the same Cataclysms, by name and in order"), NamesOf(Next->ActiveCataclysms),
			  NamesOf(Faced));
	TestEqual(TEXT("the character's tier did not move"), Scene.State->GetDifficultyTier(), 3);
	TestEqual(TEXT("no boss defeat was recorded"), Scene.State->GetDefeatedCataclysmBosses().Num(), DefeatsBefore);
	TestFalse(TEXT("the new run is not lost"), Next->bLost);
	TestEqual(TEXT("it carries the lost run's day"), Next->LastRunLostDay, DayItReached);
	TestEqual(TEXT("its tier"), Next->LastRunLostTier, 3);
	TestEqual(TEXT("the arena died in"), Next->LastRunLostArena, 3);
	TestEqual(TEXT("and how many there were"), Next->LastRunLostArenas, 3);
	TestEqual(TEXT("the player goes back to the capital"), Scene.Mode->TravelRequested(),
			  FString(UCataclysmCharacterSelectWidget::CapitalMap));
	TestFalse(TEXT("the lost-run line is not empty"), Line.IsEmpty());
	TestEqual(TEXT("and it is the notice the player stands up to"), Notice, Line);
	return true;
}

// ---------------------------------------------------------------------------
// An earlier arena
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLosingTheRunEarlierArenaTest,
	"Cataclysm.LosingTheRun.ADeathInAnEarlierArenaLosesTheRunToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character at tier 2 dies in the first of its two arenas, which is not the last: the run is lost there too, and the
 * next begins at tier 2 with the line naming arena 1 of 2. The design: "A death in any arena of the Cataclysm dungeon
 * ... ends the run as failed". Prints "LOST EARLIER ARENA".
 */
bool FCataclysmLosingTheRunEarlierArenaTest::RunTest(const FString& Parameters)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	using namespace CataclysmLosingTheRunTest;

	FLossScene Scene = MakeLossScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };

	const int32 BossId = BeginAtTierWithTheBoss(Scene, /* Tier */ 2, /* RunSeed */ 17);
	if (!TestTrue(TEXT("set-up: a tier 2 run was begun with its boss on the board"), BossId != INDEX_NONE))
	{
		return false;
	}
	UCataclysmEmpireRun* LostRun = Scene.Instance->EmpireRun;
	if (!DieOnFloor(*this, Scene, BossId, /* Floor */ 1))
	{
		return false;
	}
	UCataclysmEmpireRun* Next = Scene.Instance->EmpireRun;

	AddInfo(FString::Printf(TEXT("LOST EARLIER ARENA: the run %s; a new run %s at tier %d; arena %d of %d"),
							LostRun->bLost ? TEXT("lost") : TEXT("NOT lost"), Next != LostRun ? TEXT("yes") : TEXT("NO"),
							Next ? Next->DifficultyTier : -1, Next ? Next->LastRunLostArena : -1,
							Next ? Next->LastRunLostArenas : -1));

	TestTrue(TEXT("the death in an earlier arena lost the run"), LostRun->bLost);
	if (!TestTrue(TEXT("a new run began"), Next != nullptr && Next != LostRun))
	{
		return false;
	}
	TestEqual(TEXT("at the same tier"), Next->DifficultyTier, 2);
	TestEqual(TEXT("naming arena 1"), Next->LastRunLostArena, 1);
	TestEqual(TEXT("of 2"), Next->LastRunLostArenas, 2);
	return true;
}

// ---------------------------------------------------------------------------
// What is held outside the run
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLosingTheRunKeptTest,
	"Cataclysm.LosingTheRun.WhatIsHeldOutsideTheRunIsKept",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The design, Ending a Run: "What is kept is everything held outside the run". A character at level 9 with 77
 * experience, a ring in its bag, 5 lifetime kills and 5 kills this run, which has cleared one ordinary dungeon (banking
 * its empire upgrade points) and holds 1,234 gold, dies in the last arena: its level, experience, bag, lifetime kills,
 * bank and gold are what they were, and its run kills are 0 (the coordinating session's rulings R4 and R6 of
 * 2026-12-04). CONTROL: the clear banked something and the gold was held, so both figures could have moved. Prints
 * "LOST KEPT".
 */
bool FCataclysmLosingTheRunKeptTest::RunTest(const FString& Parameters)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	using namespace CataclysmLosingTheRunTest;

	FLossScene Scene = MakeLossScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };

	const int32 BossId = BeginAtTierWithTheBoss(Scene, /* Tier */ 1, /* RunSeed */ 29);
	if (!TestTrue(TEXT("set-up: a tier 1 run was begun with its boss on the board"), BossId != INDEX_NONE))
	{
		return false;
	}
	UCataclysmEmpireRun* LostRun = Scene.Instance->EmpireRun;

	// AN ORDINARY CLEAR FIRST, WHICH BANKS ITS EMPIRE UPGRADE POINTS IN THE ACCOUNT, as the last floor's stairs do.
	const int32 Ordinary = PlaceAnOrdinaryOneByHand(*LostRun);
	if (!TestTrue(TEXT("set-up: an ordinary dungeon was placed"), Ordinary != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: and entered"), Scene.Mode->EnterEmpireDungeon(Ordinary))
		|| !TestTrue(TEXT("set-up: and cleared"), Scene.Mode->ClearEmpireDungeon()))
	{
		return false;
	}
	bool bIntoTheCharacter = false;
	if (!TestTrue(TEXT("set-up: gold was added"), UCataclysmGameInstance::AddGoldFor(Scene.World, 1234, bIntoTheCharacter)))
	{
		return false;
	}

	Scene.State->SetLevelAndExperience(9, 77);
	FCataclysmItem Ring;
	Ring.Base = FName(TEXT("Ring_Band"));
	Ring.GearLevel = 3;
	UCataclysmInventoryComponent* Inventory = Scene.Character->GetInventory();
	if (!TestNotNull(TEXT("set-up: the character has a bag"), Inventory))
	{
		return false;
	}
	Inventory->AddItem(Ring);
	Scene.State->SetLifetimeKills(5);
	Scene.State->RestoreRunKills(5);

	const UCataclysmAccountSave* AccountBefore = Scene.Instance->AccountFor(Scene.Partition);
	const double BankBefore = AccountBefore ? AccountBefore->EmpireUpgradePoints : -1.0;
	int64 GoldBefore = -1;
	UCataclysmGameInstance::GoldHeldBy(Scene.World, GoldBefore);
	const int32 ItemsBefore = Inventory->NumItems();
	const int32 LevelBefore = Scene.State->GetCharacterLevel();
	const int64 ExperienceBefore = Scene.State->GetExperienceIntoLevel();

	if (!DieOnFloor(*this, Scene, BossId, /* Floor */ 1))
	{
		return false;
	}

	const UCataclysmAccountSave* AccountAfter = Scene.Instance->AccountFor(Scene.Partition);
	const double BankAfter = AccountAfter ? AccountAfter->EmpireUpgradePoints : -1.0;
	int64 GoldAfter = -1;
	UCataclysmGameInstance::GoldHeldBy(Scene.World, GoldAfter);

	AddInfo(FString::Printf(
		TEXT("LOST KEPT: the run %s; level %d with %lld experience; items %d then %d; lifetime kills %d, run kills %d; "
			 "bank %g then %g; gold %lld then %lld"),
		LostRun->bLost ? TEXT("lost") : TEXT("NOT lost"), Scene.State->GetCharacterLevel(), Scene.State->GetExperienceIntoLevel(),
		ItemsBefore, Inventory->NumItems(), Scene.State->GetLifetimeKills(), Scene.State->GetRunKills(), BankBefore,
		BankAfter, GoldBefore, GoldAfter));

	TestTrue(TEXT("set-up: the run was lost"), LostRun->bLost && Scene.Instance->EmpireRun != LostRun);
	TestTrue(TEXT("CONTROL: the clear banked something"), BankBefore > 0.0);
	TestTrue(TEXT("CONTROL: and gold was held"), GoldBefore >= 1234);
	TestEqual(TEXT("set-up: the level was set"), LevelBefore, 9);
	TestEqual(TEXT("the level is kept"), Scene.State->GetCharacterLevel(), LevelBefore);
	TestEqual(TEXT("and the experience"), Scene.State->GetExperienceIntoLevel(), ExperienceBefore);
	TestEqual(TEXT("the bag is kept"), Inventory->NumItems(), ItemsBefore);
	TestEqual(TEXT("the lifetime kills are kept"), Scene.State->GetLifetimeKills(), 5);
	TestEqual(TEXT("this run's kills start again"), Scene.State->GetRunKills(), 0);
	TestTrue(TEXT("the empire upgrade points banked are kept"), BankAfter == BankBefore);
	TestEqual(TEXT("and the gold"), GoldAfter, GoldBefore);
	return true;
}

// ---------------------------------------------------------------------------
// The playtest switch
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLosingTheRunSwitchTest,
	"Cataclysm.LosingTheRun.ThePlaytestSwitchStillKeepsThePlayerInside",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With `Cataclysm.DeathKeepsThePlayerInTheDungeon` at 1, a death in an arena loses nothing: the run is the same object
 * and is not lost, the walk is still bound, and nothing travels. The coordinating session's ruling R5 of 2026-12-04, so
 * the owner can practise the boss. The switch is put back as it was. Prints "LOST SWITCH".
 */
bool FCataclysmLosingTheRunSwitchTest::RunTest(const FString& Parameters)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	using namespace CataclysmLosingTheRunTest;

	const FTheSwitchSetTo SwitchedOn(1);
	if (!TestNotNull(TEXT("set-up: the playtest switch exists"), SwitchedOn.Switch))
	{
		return false;
	}

	FLossScene Scene = MakeLossScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };

	const int32 BossId = BeginAtTierWithTheBoss(Scene, /* Tier */ 2, /* RunSeed */ 31);
	if (!TestTrue(TEXT("set-up: a tier 2 run was begun with its boss on the board"), BossId != INDEX_NONE))
	{
		return false;
	}
	UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun;
	if (!DieOnFloor(*this, Scene, BossId, /* Floor */ 2))
	{
		return false;
	}

	AddInfo(FString::Printf(TEXT("LOST SWITCH: the same run %s, %s; walking %d (the boss %d); asked for '%s'; standing %s"),
							Scene.Instance->EmpireRun == Run ? TEXT("yes") : TEXT("NO"),
							Run->bLost ? TEXT("LOST") : TEXT("not lost"), Scene.Mode->EmpireDungeonId, BossId,
							*Scene.Mode->TravelRequested(),
							UCataclysmSkillEffects::IsDead(Scene.Character) ? TEXT("NO") : TEXT("yes")));

	TestEqual(TEXT("the switch was on"), SwitchedOn.Switch->GetInt(), 1);
	TestTrue(TEXT("the run is the same"), Scene.Instance->EmpireRun == Run);
	TestFalse(TEXT("and not lost"), Run->bLost);
	TestEqual(TEXT("the walk is still bound"), Scene.Mode->EmpireDungeonId, BossId);
	TestEqual(TEXT("nothing travels"), Scene.Mode->TravelRequested(), FString());
	TestFalse(TEXT("the character stood up"), UCataclysmSkillEffects::IsDead(Scene.Character));
	return true;
}

// ---------------------------------------------------------------------------
// The next run's map, its record, and a restore
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLosingTheRunLineTest,
	"Cataclysm.LosingTheRun.TheNextRunsMapSaysTheLastRunWasLost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * After a loss at tier 2 in arena 2 of 2, the next run's map line reads, written out here: "Run lost on day D at tier
 * 2: died in arena 2 of 2 of the Cataclysm dungeon. This run replays tier 2 against A and B." (the day and the two names
 * read from the game). The run record on disk after the death's writes is the NEW run's -- the coordinating session's
 * ruling R3 of 2026-12-04, no save trigger of its own: tier 2, on the new run's day, walking nothing, carrying the
 * four figures. The record, written to JSON and restored, gives the same line; and the same JSON with all six fields on the
 * loss taken out, as a file written before they existed, restores with no line (no version raised).
 *
 * CONTROL: a run begun fresh has no line. Prints "LOST LINE".
 */
bool FCataclysmLosingTheRunLineTest::RunTest(const FString& Parameters)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	using namespace CataclysmLosingTheRunTest;

	FLossScene Scene = MakeLossScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };

	const int32 BossId = BeginAtTierWithTheBoss(Scene, /* Tier */ 2, /* RunSeed */ 37);
	if (!TestTrue(TEXT("set-up: a tier 2 run was begun with its boss on the board"), BossId != INDEX_NONE))
	{
		return false;
	}
	UCataclysmEmpireRun* LostRun = Scene.Instance->EmpireRun;
	const FString FreshLine = UCataclysmEmpireMapLayout::LastRunLostLine(LostRun);
	if (!DieOnFloor(*this, Scene, BossId, /* Floor */ 2))
	{
		return false;
	}
	UCataclysmEmpireRun* Next = Scene.Instance->EmpireRun;
	if (!TestTrue(TEXT("set-up: the run was lost and a new one begun"),
				  LostRun->bLost && Next != nullptr && Next != LostRun && Next->ActiveCataclysms.Num() == 2))
	{
		return false;
	}

	// THE WORDS, WRITTEN OUT; only the day and the names are read from the game.
	const FString Expected = FString::Printf(
		TEXT("Run lost on day %d at tier 2: died in arena 2 of 2 of the Cataclysm dungeon. This run replays tier 2 "
			 "against %s and %s."),
		LostRun->LostDay, *UCataclysmRoster::NameFor(Next->ActiveCataclysms[0]).ToString(),
		*UCataclysmRoster::NameFor(Next->ActiveCataclysms[1]).ToString());
	const FString Line = UCataclysmEmpireMapLayout::LastRunLostLine(Next);

	// THE RECORD ON DISK, after the death's writes and the trip's.
	WaitForTheSlot(Scene.RunSlot());
	const UCataclysmRunSave* OnDisk = ReadTheSlot<UCataclysmRunSave>(Scene.RunSlot());

	// AND A RESTORE: gathered as the writer gathers, to JSON and back, into a new run.
	UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>();
	Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
	FString Why;
	FCataclysmSaveGather::RunClockFrom(*Next, *Record);
	FCataclysmSaveGather::CitiesFrom(*Next, *Record);
	FCataclysmSaveGather::SurgeScheduleFrom(*Next, *Record);
	FCataclysmSaveGather::ProgressFrom(*Next, *Record);
	FCataclysmSaveGather::IdentityFrom(*Next, *Record);
	FString Json;
	if (!TestTrue(TEXT("set-up: the new run was written to JSON"),
				  FCataclysmSaveGather::DungeonsFrom(*Next, *Record, Why) && FCataclysmSaveStorage::ToJson(Record, Json, Why)))
	{
		return false;
	}
	const auto Restore = [&Why](const FString& Text) -> UCataclysmEmpireRun*
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		const UCataclysmRunSave* Back = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Why));
		UCataclysmEmpireRun* Restored = NewObject<UCataclysmEmpireRun>();
		return Back != nullptr && FCataclysmSaveApply::RunInto(*Back, *Restored, Why) ? Restored : nullptr;
	};
	const UCataclysmEmpireRun* Restored = Restore(Json);

	// THE SAME JSON WITH ALL SIX FIELDS ON THE LOSS TAKEN OUT, as a file written before they existed.
	int32 Removed = 0;
	FString OlderJson;
	TSharedPtr<FJsonObject> Object;
	if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) && Object.IsValid())
	{
		// Collected first, then removed: a map is not changed while it is walked. The key type of `Values` is not
		// `FString` in this engine, so `GetKeys` into a `TArray<FString>` does not compile; the pair converts, as in
		// `Cataclysm.SaveLoad`'s minion-list test.
		TArray<FString> Keys;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Object->Values)
		{
			if (Field.Key.Contains(TEXT("LastRunLost"), ESearchCase::IgnoreCase)) // `bLastRunLostToTheDouble` as well.
			{
				Keys.Add(Field.Key);
			}
		}
		for (const FString& Key : Keys)
		{
			Object->RemoveField(Key);
			++Removed;
		}
		FJsonSerializer::Serialize(Object.ToSharedRef(),
								   TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&OlderJson));
	}
	const UCataclysmEmpireRun* RestoredOlder = Restore(OlderJson);

	AddInfo(FString::Printf(
		TEXT("LOST LINE: fresh \"%s\"; the line \"%s\"; on disk tier %d day %d (the new run's %d) walking %d, figures %d "
			 "%d %d %d; restored \"%s\"; %d figures taken out, restored \"%s\""),
		*FreshLine, *Line, OnDisk ? OnDisk->DifficultyTier : -1, OnDisk ? OnDisk->Day : -1, Next->Day(),
		OnDisk ? OnDisk->CurrentDungeonId : -2, OnDisk ? OnDisk->LastRunLostDay : -1,
		OnDisk ? OnDisk->LastRunLostTier : -1, OnDisk ? OnDisk->LastRunLostArena : -1,
		OnDisk ? OnDisk->LastRunLostArenas : -1, Restored ? *UCataclysmEmpireMapLayout::LastRunLostLine(Restored) : TEXT("NONE"),
		Removed, RestoredOlder ? *UCataclysmEmpireMapLayout::LastRunLostLine(RestoredOlder) : TEXT("NONE")));

	TestEqual(TEXT("CONTROL: a run begun fresh has no lost-run line"), FreshLine, FString());
	TestEqual(TEXT("the next run's map says the last run was lost, in these words"), Line, Expected);
	if (TestNotNull(TEXT("the run record was written"), OnDisk))
	{
		TestEqual(TEXT("the record on disk is the new run's: at tier 2"), OnDisk->DifficultyTier, 2);
		TestEqual(TEXT("on the new run's day"), OnDisk->Day, Next->Day());
		TestEqual(TEXT("walking nothing"), OnDisk->CurrentDungeonId, static_cast<int32>(INDEX_NONE));
		TestEqual(TEXT("carrying the lost run's day"), OnDisk->LastRunLostDay, LostRun->LostDay);
		TestEqual(TEXT("its tier"), OnDisk->LastRunLostTier, 2);
		TestEqual(TEXT("the arena"), OnDisk->LastRunLostArena, 2);
		TestEqual(TEXT("and the arenas"), OnDisk->LastRunLostArenas, 2);
	}
	if (TestNotNull(TEXT("the record restored"), Restored))
	{
		TestEqual(TEXT("and gives the same line"), UCataclysmEmpireMapLayout::LastRunLostLine(Restored), Line);
	}
	TestEqual(TEXT("all six fields on the loss were in the JSON"), Removed, 6);
	if (TestNotNull(TEXT("a record without them restored"), RestoredOlder))
	{
		TestEqual(TEXT("and has no line"), UCataclysmEmpireMapLayout::LastRunLostLine(RestoredOlder), FString());
	}
	return true;
}

// ---------------------------------------------------------------------------
// The run after a loss faces the lost run's Cataclysms, whatever the built list says by then. 2026-12-05.
// ---------------------------------------------------------------------------

namespace CataclysmLosingTheRunTest
{
	/**
	 * A tier 2 run begun while `BeginWith` is the built list, lost in its first arena while `LoseWith` is. Answers the
	 * lost run's list in `Faced`, the next run's in `Next`, and today's draw at tier 2, under `LoseWith`, in `Today`.
	 */
	bool BeginAndLose(FAutomationTestBase& Test, FLossScene& Scene, const TArray<ECataclysmType>& BeginWith,
					  const TArray<ECataclysmType>& LoseWith, TArray<ECataclysmType>& Faced, TArray<ECataclysmType>& Next,
					  TArray<ECataclysmType>& Today)
	{
		int32 BossId = INDEX_NONE;
		{
			const FCataclysmBuiltCataclysmsForTests Then(BeginWith);
			BossId = BeginAtTierWithTheBoss(Scene, /* Tier */ 2, /* RunSeed */ 17);
		}
		if (!Test.TestTrue(TEXT("set-up: a tier 2 run was begun with its boss on the board"), BossId != INDEX_NONE))
		{
			return false;
		}
		UCataclysmEmpireRun* LostRun = Scene.Instance->EmpireRun;
		Faced = LostRun->ActiveCataclysms;

		const FCataclysmBuiltCataclysmsForTests Now(LoseWith);
		Today = UCataclysmRoster::ActiveFor(Scene.State->GetCataclysmOrderSeed(), 2);
		if (!DieOnFloor(Test, Scene, BossId, /* Floor */ 1)
			|| !Test.TestTrue(TEXT("set-up: the run was lost"), LostRun->bLost)
			|| !Test.TestTrue(TEXT("set-up: a new run began"),
							  Scene.Instance->EmpireRun != nullptr && Scene.Instance->EmpireRun != LostRun))
		{
			return false;
		}
		Next = Scene.Instance->EmpireRun->ActiveCataclysms;
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLosingTheRunKeepsTheLostListTest,
	"Cataclysm.LosingTheRun.TheRunAfterALossFacesTheLostRunsCataclysmsWhateverTodaysDrawSays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S CASE FOR A LOSS. A tier 2 run is begun while War is not built, so it faces Demonic and Death; War is
 * built again, and the run is lost. Today's draw at tier 2 begins with War. The next run faces the lost run's two, in
 * their order. The design: "The same tier means the same Cataclysms, by name and not only by count." Until 2026-12-05
 * the next run drew afresh and faced War. Prints "LOSS KEPT".
 */
bool FCataclysmLosingTheRunKeepsTheLostListTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmLosingTheRunTest;

	const int32 OrderSeed = CataclysmTestRun::ASeedWhoseDrawPutWarInFront();
	if (!TestTrue(TEXT("set-up: a seed whose draw put War in front when War came back"), OrderSeed != 0))
	{
		return false;
	}

	FLossScene Scene = MakeLossScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };
	Scene.State->SetCataclysmOrderSeed(OrderSeed);

	TArray<ECataclysmType> Faced;
	TArray<ECataclysmType> Next;
	TArray<ECataclysmType> Today;
	const bool bLost = BeginAndLose(*this, Scene, CataclysmTestRun::BuiltOn20261126(), CataclysmTestRun::BuiltWithWar(),
									Faced, Next, Today);

	AddInfo(FString::Printf(TEXT("LOSS KEPT: seed %d; the lost run faced %s; today's draw at tier 2 is %s; the next run "
								 "faces %s"),
							OrderSeed, *NamesOf(Faced), *NamesOf(Today), *NamesOf(Next)));
	if (!bLost)
	{
		return false;
	}

	TestNotEqual(TEXT("set-up: today's draw differs from what the run faced"), NamesOf(Today), NamesOf(Faced));
	TestEqual(TEXT("the next run faces the lost run's Cataclysms, by name and in order"), NamesOf(Next),
			  NamesOf(Faced));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLosingTheRunKeepsAnUnchangedDrawTest,
	"Cataclysm.LosingTheRun.TheRunAfterALossWhoseDrawIsUnchangedFacesTodaysDraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL for the test above: the same seed, with War built from before the run begins to after it is lost, so the lost
 * run's list and today's draw agree. The next run faces that list, as drawing afresh did before 2026-12-05. Prints
 * "LOSS UNCHANGED".
 */
bool FCataclysmLosingTheRunKeepsAnUnchangedDrawTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmLosingTheRunTest;

	const int32 OrderSeed = CataclysmTestRun::ASeedWhoseDrawPutWarInFront();
	if (!TestTrue(TEXT("set-up: a seed whose draw put War in front when War came back"), OrderSeed != 0))
	{
		return false;
	}

	FLossScene Scene = MakeLossScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ON_SCOPE_EXIT { Scene.ForgetTheSlots(); };
	Scene.State->SetCataclysmOrderSeed(OrderSeed);

	TArray<ECataclysmType> Faced;
	TArray<ECataclysmType> Next;
	TArray<ECataclysmType> Today;
	const bool bLost = BeginAndLose(*this, Scene, CataclysmTestRun::BuiltWithWar(), CataclysmTestRun::BuiltWithWar(),
									Faced, Next, Today);

	AddInfo(FString::Printf(TEXT("LOSS UNCHANGED: seed %d; the lost run faced %s; today's draw at tier 2 is %s; the "
								 "next run faces %s"),
							OrderSeed, *NamesOf(Faced), *NamesOf(Today), *NamesOf(Next)));
	if (!bLost)
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: the lost run faced today's draw"), NamesOf(Faced), NamesOf(Today));
	TestEqual(TEXT("the next run faces it too"), NamesOf(Next), NamesOf(Today));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
