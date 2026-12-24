// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDamageConversion.h"
#include "AbilitySystem/CataclysmDelayedDamage.h"
#include "AbilitySystem/CataclysmDoublesDamage.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmConsumptionDoubleCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerBuild.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dungeon/CataclysmDoubleWarning.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWearing.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmKeptCampaign.h"
#include "Save/CataclysmSaveLoad.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * A player killed by their corrupted double is consumed: the run is lost and the same tier begins again. Issue #2693;
 * `docs/Cataclysm_GDD_v2.md`, "What crossing it does". `Cataclysm.DoubleEndsTheRun.` IS A NEW GROUP and selects these and
 * nothing else.
 *
 * WHAT THESE COVER: the loss, what is taken off the character and what it keeps, and the words on the next run's map;
 * every way the double's damage can take the last of a player's health, and the deaths beside it that are not the
 * double's; the three warnings and when each is said; and a save made between the kill and the character standing up.
 *
 * THE DOUBLE IS THE ONE THE GAME MODE RAISES, and the damage goes through the functions its skills and minions use. No
 * test here makes it think or cast: `Cataclysm.ConsumptionDouble.` has its build and its brain.
 *
 * THESE TESTS TOUCH THE DISK, as `Cataclysm.LosingTheRun.`'s do, in slots named by identifiers made for the test and
 * deleted on every way out.
 */
namespace CataclysmDoubleEndsTheRunTest
{
	using Effects = UCataclysmDungeonModifierEffects;
	using Vital = UCataclysmVitalAttributeSet;

	static constexpr int32 SaveUserIndex = UCataclysmSaveWriter::UserIndex;

	/** More than any player here has health, energy shield and mitigation together. */
	static constexpr float MoreThanItHas = 100000000.0f;

	void WaitForTheWrites(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
	}

	void DeleteTheSlot(const FString& SlotName)
	{
		if (SlotName.IsEmpty())
		{
			return;
		}
		WaitForTheWrites(SlotName);
		if (UGameplayStatics::DoesSaveGameExist(SlotName, SaveUserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(SlotName, SaveUserIndex);
		}
	}

	template <typename TRecord>
	TRecord* ReadTheSlot(const FString& SlotName)
	{
		WaitForTheWrites(SlotName);
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
		FString Message;
		return Cast<TRecord>(FCataclysmSaveStorage::ReadFromSlot(SlotName, SaveUserIndex, TRecord::StaticClass(),
																 GetTransientPackage(), Result, Message));
	}

	/** A world with a game instance, a possessed character, a save writer and a dungeon game mode, all torn down with it. */
	struct FDoubleRunScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* Abilities = nullptr;
		UCataclysmSaveWriter* Writer = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		FCataclysmCharacterPartition Partition;
		FString StartRunSlot;
		FString StartCharacterSlot;
		FGuid RunId;
		FGuid CharacterId;

		FDoubleRunScene()
		{
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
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
				State->SetIdentity(TEXT("Meets Its Double"), Partition);
				State->SetCataclysmOrderSeed(24681357);
				Abilities = Cast<UCataclysmAbilitySystemComponent>(Character->GetAbilitySystemComponent());
			}
			Writer = UCataclysmSaveWriter::In(World);
			Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
			if (Mode)
			{
				Mode->StartPlay();
				Mode->ImpRarityStep = 0;
				Mode->DungeonModifiers = {};
			}
			if (Writer && Mode)
			{
				StartRunSlot = Writer->RunSlotName();
				StartCharacterSlot = Writer->CharacterSlotName();
				RunId = FGuid::NewGuid();
				CharacterId = FGuid::NewGuid();
				Writer->BeginRun(RunId, CharacterId, Mode->DungeonName, Mode->FloorNumber);
			}
		}

		~FDoubleRunScene()
		{
			if (World)
			{
				DeleteTheSlot(RunSlot());
				DeleteTheSlot(CharacterSlot());
				DeleteTheSlot(StartRunSlot);
				DeleteTheSlot(StartCharacterSlot);
				DeleteTheSlot(UCataclysmGameInstance::AccountSlotFor(Partition));
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FDoubleRunScene(const FDoubleRunScene&) = delete;
		FDoubleRunScene& operator=(const FDoubleRunScene&) = delete;

		bool IsUsable() const
		{
			return World && Instance && State && Character && Character->GetEquipment() && Abilities && Writer && Mode;
		}

		FString RunSlot() const { return UCataclysmSavePartition::RunSlotName(RunId); }
		FString CharacterSlot() const { return UCataclysmSavePartition::CharacterSlotName(CharacterId); }

		float Health() const { return Abilities->GetNumericAttribute(Vital::GetHealthAttribute()); }
		void SetHealth(float Value) const { Abilities->SetNumericAttributeBase(Vital::GetHealthAttribute(), Value); }

		FString WarningNow() const
		{
			return Character->DoubleWarningAt(static_cast<float>(World->GetTimeSeconds()));
		}
	};

	void Beat(ACataclysmDungeonGameMode* Mode, int32 Times)
	{
		for (int32 Index = 0; Index < Times; ++Index)
		{
			Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
		}
	}

	int32 BeatsFor(float Seconds)
	{
		return FMath::CeilToInt(Seconds / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}

	/** The mark, as a crossing leaves it: a helm of `Residue` worn, the character marked and its build captured. */
	void Mark(FDoubleRunScene& Scene, float Residue = 1000.0f)
	{
		FCataclysmItem Helm;
		Helm.Base = FName(TEXT("Head_Helm"));
		Helm.Residue = Residue;
		FCataclysmItem First;
		FCataclysmItem Second;
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		Scene.Character->GetEquipment()->Equip(Helm, First, Second, Went);
		Scene.State->MarkByConsumption();
		Scene.State->SetConsumptionBuild(FCataclysmPlayerBuild::Of(*Scene.Character));
	}

	/** A floor entered with its own creatures cleared, and the double brought by waiting for it. Null when it did not come. */
	ACataclysmConsumptionDoubleCharacter* TheDoubleOnFloor(FDoubleRunScene& Scene, int32 Floor)
	{
		if (Scene.Mode->FloorNumber != Floor && !Scene.Mode->GoToFloor(Floor))
		{
			return nullptr;
		}
		Scene.Mode->ClearFloorEnemies();
		Beat(Scene.Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
		return Scene.Mode->ConsumptionDoubleOnTheFloor();
	}

	/** A blow on which nothing is rolled that could stop it. */
	bool Strike(AActor* Attacker, AActor* Target, float Damage)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeRetaliatedAgainst = true;
		return UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Target, Damage, Delivery);
	}

	/** Block pinned at a roll that never blocks, for as long as it is in scope. */
	struct FNeverBlocks
	{
		IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.BlockRoll"));
		float Was = Roll ? Roll->GetFloat() : -1.0f;

		FNeverBlocks()
		{
			if (Roll)
			{
				Roll->Set(100.0f, ECVF_SetByConsole);
			}
		}

		~FNeverBlocks()
		{
			if (Roll)
			{
				Roll->Set(Was, ECVF_SetByConsole);
			}
		}
	};

	/** A creature of the monsters' side, away from the player. */
	ACataclysmEnemyCharacter* AnotherCreature(UWorld* World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), FVector(3000.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		}
		return Made;
	}

	/**
	 * A tier 2 run on day 1 with one dungeon on its board, twelve floors on a standing Outpost, or the Cataclysm boss
	 * dungeon with an arena per active Cataclysm. Answers its number, or `INDEX_NONE`.
	 */
	int32 BeginARunWithOneDungeon(FDoubleRunScene& Scene, bool bTheBoss)
	{
		Scene.State->SetDifficultyTier(2);
		UCataclysmEmpireRun* Run = Scene.Instance->BeginACharactersEmpireRun(
			31, Scene.State->GetCataclysmOrderSeed(), ECataclysmSurgeMode::Static, /* LethalityRung */ 0, 2);
		if (Run == nullptr || Run->Map == nullptr || Run->Clock == nullptr || Run->ActiveCataclysms.IsEmpty())
		{
			return INDEX_NONE;
		}
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();

		FCataclysmDungeon Placed;
		Placed.DungeonId = Run->NextDungeonId;
		Placed.SubType = ECataclysmDungeonSubType::None;
		Placed.SpawnedDay = Run->Day();
		if (bTheBoss)
		{
			Placed.Type = ECataclysmDungeonType::Cataclysm;
			Placed.Cataclysm = Run->ActiveCataclysms.Last();
			Placed.CityId = INDEX_NONE;
			Placed.CityTier = ECataclysmCityTier::Pillar;
			Placed.Arenas = Run->ActiveCataclysms;
			Placed.Floors = Placed.Arenas.Num();
			Placed.ResolveDays = UCataclysmSurgeScheduler::NeverResolveDays;
		}
		else
		{
			const FCataclysmCity* Outpost = Run->Map->Cities.FindByPredicate([](const FCataclysmCity& City)
				{ return City.Tier == ECataclysmCityTier::Outpost && !City.bFallen; });
			if (Outpost == nullptr)
			{
				return INDEX_NONE;
			}
			Placed.Type = ECataclysmDungeonType::Basic;
			Placed.CityId = Outpost->CityId;
			Placed.CityTier = Outpost->Tier;
			Placed.Floors = 12;
			Placed.ResolveDays = 100.0f;
		}
		Placed.WalkDays = static_cast<float>(Placed.Floors);
		Run->NextDungeonId = Placed.DungeonId + 1;
		Run->Dungeons.Add(Placed);
		return Run->Clock->AddDungeon(Placed.DungeonId, Placed.Floors)
				&& Run->Clock->SetResolveDays(Placed.DungeonId, Placed.ResolveDays)
			? Placed.DungeonId
			: INDEX_NONE;
	}
}

#define CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// The loss
// ---------------------------------------------------------------------------

/**
 * On floor 3 of an ordinary dungeon, first another creature kills the marked player while the double stands, in a scene
 * of its own: the run goes on and the mark stays. Then the double does: the run is lost, a new one begins at the same
 * tier, its map says who killed the player and where, the mark and the captured build are off, and the worn residue and
 * the level are kept. The character record on disk is unmarked. AND THE MAP SAYS THE RESIDUE IS STILL PAST THE
 * THRESHOLD, for as long as it is and the character is unmarked. Prints "CONSUMED".
 */
CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(FCataclysmDoubleKillLosesTheRunTest,
	"Cataclysm.DoubleEndsTheRun.AKillByTheDoubleLosesTheRunAndTheSameTierBeginsAgain")
{
	using namespace CataclysmDoubleEndsTheRunTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FNeverBlocks NeverBlocks;

	for (const bool bByTheDouble : {false, true})
	{
		const TCHAR* Case = bByTheDouble ? TEXT("the double's kill") : TEXT("CONTROL, another creature's kill");
		FDoubleRunScene Scene;
		if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
		{
			return false;
		}
		const int32 Dungeon = BeginARunWithOneDungeon(Scene, /*bTheBoss=*/false);
		UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun;
		if (!TestTrue(TEXT("set-up: a tier 2 run with one dungeon"), Dungeon != INDEX_NONE))
		{
			return false;
		}
		const FString DungeonsName = Run->NameOfDungeon(Dungeon);
		Mark(Scene, 3000.0f); // Past tier 2's threshold of 2400.
		ACataclysmConsumptionDoubleCharacter* Double = nullptr;
		if (!TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(Dungeon))
			|| !TestNotNull(TEXT("set-up: the double came on floor 3"), Double = TheDoubleOnFloor(Scene, 3)))
		{
			return false;
		}
		const float ResidueBefore = Scene.Character->GetEquipment()->WornResidue();
		const int32 LevelBefore = Scene.State->GetCharacterLevel();
		Strike(bByTheDouble ? static_cast<AActor*>(Double) : AnotherCreature(Scene.World), Scene.Character, MoreThanItHas);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s killed the player"), Case),
					  UCataclysmSkillEffects::IsDead(Scene.Character)))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("%s: whose kill it is"), Case), Scene.Mode->ThePlayerWasKilledByTheDouble(),
				  bByTheDouble);
		Scene.Character->Revive();

		const UCataclysmEmpireRun* Next = Scene.Instance->EmpireRun;
		const FString Line = UCataclysmEmpireMapLayout::LastRunLostLine(Next);
		const FString Notice = Scene.Character->DeathCostNoticeAt(static_cast<float>(Scene.World->GetTimeSeconds()));
		const UCataclysmCharacterSave* Record = ReadTheSlot<UCataclysmCharacterSave>(Scene.CharacterSlot());
		AddInfo(FString::Printf(TEXT("CONSUMED: %s: the run %s, a new one %s at tier %d; marked %s, build %s; residue %.0f "
									 "then %.0f; record marked %s; line \"%s\"; notice \"%s\""),
								Case, Run->bLost ? TEXT("lost") : TEXT("kept"), Next != Run ? TEXT("yes") : TEXT("no"),
								Next ? Next->DifficultyTier : -1,
								Scene.State->IsMarkedByConsumption() ? TEXT("yes") : TEXT("no"),
								Scene.State->HoldsConsumptionBuild() ? TEXT("held") : TEXT("none"), ResidueBefore,
								Scene.Character->GetEquipment()->WornResidue(),
								!Record ? TEXT("NOT READ") : Record->bMarkedByConsumption ? TEXT("yes") : TEXT("no"),
								*Line, *Notice));

		TestEqual(FString::Printf(TEXT("%s: the run is lost only by the double"), Case), Run->bLost, bByTheDouble);
		TestEqual(FString::Printf(TEXT("%s: and only then a new one begins"), Case), Next != Run, bByTheDouble);
		TestEqual(FString::Printf(TEXT("%s: the walk ended"), Case), Scene.Mode->EmpireDungeonId,
				  static_cast<int32>(INDEX_NONE));
		TestEqual(FString::Printf(TEXT("%s: the mark"), Case), Scene.State->IsMarkedByConsumption(), !bByTheDouble);
		TestTrue(FString::Printf(TEXT("%s: the worn residue is kept"), Case),
				 ResidueBefore > 0.0f && Scene.Character->GetEquipment()->WornResidue() == ResidueBefore);
		if (TestNotNull(FString::Printf(TEXT("%s: the character record reads"), Case), Record))
		{
			TestEqual(FString::Printf(TEXT("%s: the mark on disk"), Case), Record->bMarkedByConsumption, !bByTheDouble);
		}
		if (!bByTheDouble || !Next)
		{
			continue;
		}
		TestFalse(TEXT("the captured build is off with the mark"), Scene.State->HoldsConsumptionBuild());
		TestEqual(TEXT("the new run is at the same tier"), Next->DifficultyTier, 2);
		TestEqual(TEXT("the character keeps its level"), Scene.State->GetCharacterLevel(), LevelBefore);
		TestTrue(TEXT("the new run's map says who killed the player and where"),
				 Line.Contains(FString::Printf(TEXT("at tier 2: killed by your corrupted double on floor 3 of 12 of %s. This "
													"run replays tier 2 against "), *DungeonsName)));
		TestEqual(TEXT("and the player stands up to the same words"), Notice, Line);
		TestFalse(TEXT("the kill is answered for once"), Scene.Mode->ThePlayerWasKilledByTheDouble());

		const auto StillPast = [&]()
			{ return UCataclysmEmpireMapLayout::StillPastTheThresholdLineIn(Scene.World, Next); };
		TestEqual(TEXT("the map says the residue is still past the threshold"), StillPast(),
				  FString(TEXT("Your Worn Residue is still past the Consumption Threshold. The next item or craft that "
							   "raises it brings the double back.")));
		Scene.State->MarkByConsumption();
		TestEqual(TEXT("and no longer once the character is marked again"), StillPast(), FString());
		Scene.State->ClearConsumptionMark();
		TestFalse(TEXT("CONTROL: unmarked it says so again"), StillPast().IsEmpty());
		Mark(Scene, 1000.0f);
		Scene.State->ClearConsumptionMark();
		TestEqual(TEXT("nor once the residue is under it"), StillPast(), FString());
	}
	return true;
}

/**
 * In the second arena of the Cataclysm boss dungeon, where any death loses the run, a kill by the double is said to be
 * the double's and the arena is named; the same death by another creature keeps the words it had. Prints "ARENA LINE".
 */
CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(FCataclysmDoubleKillInAnArenaTest,
	"Cataclysm.DoubleEndsTheRun.InAnArenaOfTheCataclysmDungeonTheLineSaysTheDoubleKilledThePlayer")
{
	using namespace CataclysmDoubleEndsTheRunTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FNeverBlocks NeverBlocks;

	for (const bool bByTheDouble : {false, true})
	{
		FDoubleRunScene Scene;
		if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
		{
			return false;
		}
		const int32 Boss = BeginARunWithOneDungeon(Scene, /*bTheBoss=*/true);
		Mark(Scene);
		ACataclysmConsumptionDoubleCharacter* Double = nullptr;
		if (!TestTrue(TEXT("set-up: the boss dungeon was entered"),
					  Boss != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Boss))
			|| !TestNotNull(TEXT("set-up: the double came in arena 2"), Double = TheDoubleOnFloor(Scene, 2)))
		{
			return false;
		}
		Strike(bByTheDouble ? static_cast<AActor*>(Double) : AnotherCreature(Scene.World), Scene.Character, MoreThanItHas);
		if (!TestTrue(TEXT("set-up: the player died"), UCataclysmSkillEffects::IsDead(Scene.Character)))
		{
			return false;
		}
		Scene.Character->Revive();
		const FString Line = UCataclysmEmpireMapLayout::LastRunLostLine(Scene.Instance->EmpireRun);
		AddInfo(FString::Printf(TEXT("ARENA LINE: %s"), *Line));
		TestTrue(TEXT("the line names the arena, and the double only when it was the double"),
				 Line.Contains(bByTheDouble
								   ? TEXT("at tier 2: killed by your corrupted double in arena 2 of 2 of the Cataclysm dungeon. "
										  "This run replays tier 2 against ")
								   : TEXT("at tier 2: died in arena 2 of 2 of the Cataclysm dungeon. This run replays tier 2 "
										  "against ")));
	}
	return true;
}

// ---------------------------------------------------------------------------
// Whose kill it is
// ---------------------------------------------------------------------------

/**
 * One character, marked, killed again and again in a dungeon with no run bound, where nothing is lost and each death is
 * stood up from: each way the double's damage can take the last of the health is the double's kill, and the deaths beside
 * them are not. Each case is a floor of its own, with a double of its own. Prints "WHOSE KILL" with a line for each.
 */
CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(FCataclysmDoubleKillWaysTest,
	"Cataclysm.DoubleEndsTheRun.EveryWayItsDamageTakesTheLastHealthIsItsKillAndNoOtherDeathIs")
{
	using namespace CataclysmDoubleEndsTheRunTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FNeverBlocks NeverBlocks;

	FDoubleRunScene Scene;
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		return false;
	}
	Mark(Scene);
	UWorld* World = Scene.World;
	ACataclysmPlayerCharacter* Player = Scene.Character;
	int32 Floor = 1;
	FString Lines;

	/** One death: `Kill` is given the double and must leave the player dead. The mark is put back for the next case. */
	const auto Case = [&](const TCHAR* Name, bool bItsKill, TFunctionRef<void(ACataclysmConsumptionDoubleCharacter*)> Kill)
	{
		++Floor;
		ACataclysmConsumptionDoubleCharacter* Double = TheDoubleOnFloor(Scene, Floor);
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s: the double came"), Name), Double))
		{
			return;
		}
		Kill(Double);
		const bool bDied = UCataclysmSkillEffects::IsDead(Player);
		const bool bItsKillNow = Scene.Mode->ThePlayerWasKilledByTheDouble();
		Lines += FString::Printf(TEXT("%s: died %s, the double's %s; "), Name, bDied ? TEXT("yes") : TEXT("NO"),
								 bItsKillNow ? TEXT("yes") : TEXT("no"));
		if (TestTrue(FString::Printf(TEXT("set-up: %s: the player died"), Name), bDied))
		{
			TestEqual(FString::Printf(TEXT("%s: whether it is the double's kill"), Name), bItsKillNow, bItsKill);
		}
		Player->Revive();
		Scene.Abilities->SetStatInputs({});
		Scene.State->MarkByConsumption();
	};
	// A BURN AND NOT A BLEED: a bleed's figure depends on whether its target moves, and a burn's does not.
	const auto Lay = [&](AActor* By, float DamagePerTick)
	{
		UCataclysmSkillEffects::ApplyDamageOverTime(By, Player, DamagePerTick, 5.0f, UCataclysmSkillEffects::BurnTag(),
													/*bScalesWithInstigator=*/false);
	};

	Case(TEXT("its blow"), true, [&](ACataclysmConsumptionDoubleCharacter* Double)
		{ Strike(Double, Player, MoreThanItHas); });

	Case(TEXT("a direct loss in its name, as an execute makes"), true, [&](ACataclysmConsumptionDoubleCharacter* Double)
		{ UCataclysmSkillEffects::ReduceHealthDirectly(Double, Player, MoreThanItHas); });

	Case(TEXT("the blow of a creature it commands"), true, [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			ACataclysmEnemyCharacter* Follower = AnotherCreature(World);
			Follower->SetOwner(Double);
			Strike(Follower, Player, MoreThanItHas);
		});

	Case(TEXT("its burning, on the next floor, where it is gone"), true, [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			const TWeakObjectPtr<ACataclysmConsumptionDoubleCharacter> Was = Double;
			Lay(Double, MoreThanItHas);
			Scene.Mode->GoToFloor(++Floor);
			Scene.Mode->ClearFloorEnemies();
			TestFalse(TEXT("set-up: the double went with its floor"), Was.IsValid());
			CataclysmTestWorld::RunClock(World, 1.5f);
		});

	Case(TEXT("its blow turned into the player's own bleeding"), true, [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			using Resource = UCataclysmClassResourceAttributeSet;
			const float Whole = Scene.Abilities->GetNumericAttribute(Vital::GetMaxHealthAttribute());
			Scene.Abilities->SetNumericAttributeBase(Resource::GetDamageToBleedingOnLowHealthAttribute(), 1.0f);
			Scene.Abilities->SetNumericAttributeBase(Resource::GetDamageToBleedingWindowAttribute(),
													 UCataclysmDamageConversion::BaseWindowSeconds);
			Scene.SetHealth(Whole * 0.4f);
			TestTrue(TEXT("set-up: The Breaking Point's window is open"), Scene.Abilities->IsConvertingDamageToBleeding());
			for (int32 Blow = 0; Blow < 5; ++Blow)
			{
				Strike(Double, Player, MoreThanItHas);
			}
			TestFalse(TEXT("set-up: the blows were turned into bleeding"), UCataclysmSkillEffects::IsDead(Player));
			// ONLY UNTIL IT DIES, within the bleeding's five seconds: a player left lying stands up again by the same clock.
			for (int32 Quarter = 0; Quarter < 22 && !UCataclysmSkillEffects::IsDead(Player); ++Quarter)
			{
				CataclysmTestWorld::RunClock(World, 0.25f);
			}
			Scene.Abilities->SetNumericAttributeBase(Resource::GetDamageToBleedingOnLowHealthAttribute(), 0.0f);
		});

	Case(TEXT("the part of its blow a row holds back"), true, [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			TMap<FName, FCataclysmStatInputs> Row;
			const auto Add = [&Row](const TCHAR* Stat, float Value)
			{
				FCataclysmStatModifier Flat;
				Flat.Bucket = ECataclysmStatBucket::Flat;
				Flat.Source = ECataclysmModifierSource::Enchantment;
				Flat.Value = Value;
				Row.FindOrAdd(FName(Stat)).Modifiers = {Flat};
			};
			Add(UCataclysmDelayedDamage::SharePercentStat, 50.0f);
			Add(UCataclysmDelayedDamage::SecondsStat, 4.0f);
			Scene.Abilities->SetStatInputs(MoveTemp(Row));
			Strike(Double, Player, 50.0f);
			TestTrue(TEXT("set-up: some of the blow is held back"), Scene.Abilities->DelayedDamageOwed() > 0.0f);
			TestFalse(TEXT("set-up: and the blow did not kill"), UCataclysmSkillEffects::IsDead(Player));
			Scene.SetHealth(0.5f);
			World->TimeSeconds += 4.5;
			UCataclysmDelayedDamage::DrainStep(Player);
		});

	/** The double takes some health, and `Seconds` later the character's own cost takes the rest. */
	const auto OwnCostAfter = [&](ACataclysmConsumptionDoubleCharacter* Double, float Seconds)
	{
		const float Before = Scene.Health();
		Strike(Double, Player, 20.0f);
		TestTrue(TEXT("set-up: the double's blow took health"), Scene.Health() < Before);
		TestFalse(TEXT("set-up: and did not kill"), UCataclysmSkillEffects::IsDead(Player));
		World->TimeSeconds += Seconds;
		Scene.SetHealth(0.0f);
	};
	Case(TEXT("the player's own debt, four seconds after its blow"), true,
		 [&](ACataclysmConsumptionDoubleCharacter* Double) { OwnCostAfter(Double, 4.0f); });
	Case(TEXT("the player's own debt, six seconds after its blow"), false,
		 [&](ACataclysmConsumptionDoubleCharacter* Double) { OwnCostAfter(Double, 6.0f); });

	Case(TEXT("another creature's blow a moment after the double's"), false,
		 [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			Strike(Double, Player, 20.0f);
			Strike(AnotherCreature(World), Player, MoreThanItHas);
		});

	Case(TEXT("a floor rule's drain a moment after the double's blow"), false,
		 [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			// IN THE PLAYER'S OWN NAME, as Forced March, Mortal Decay, Suffering Aura and Leech Spores take it.
			Strike(Double, Player, 20.0f);
			UCataclysmSkillEffects::ReduceHealthDirectly(Player, Player, MoreThanItHas);
		});

	/** The double takes some health, `Dealer`'s killing blow is reprieved, and three seconds later the sentence falls due. */
	const auto Sentenced = [&](ACataclysmConsumptionDoubleCharacter* Double, AActor* Dealer)
	{
		using System = UCataclysmAbilitySystemComponent;
		TMap<FName, FCataclysmStatInputs> Row;
		struct FFigure { const TCHAR* Stat; float Value; };
		const FFigure Figures[] = {{System::LethalHitReprieveEverySecondsStat, 10.0f},
								   {System::LethalHitReprieveSecondsStat, 3.0f},
								   {System::LethalHitReprieveKillRarityStat, 4.0f}};
		for (const FFigure& Figure : Figures)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::Enchantment;
			Flat.Value = Figure.Value;
			Row.FindOrAdd(FName(Figure.Stat)).Modifiers = {Flat};
		}
		Scene.Abilities->SetStatInputs(MoveTemp(Row));
		Strike(Double, Player, 20.0f);
		Strike(Dealer, Player, MoreThanItHas);
		TestFalse(TEXT("set-up: the killing blow was reprieved"), UCataclysmSkillEffects::IsDead(Player));
		World->TimeSeconds += 3.1;
		TestTrue(TEXT("set-up: the sentence was carried out"), Scene.Abilities->CarryOutDueDeathSentence());
	};
	Case(TEXT("the death sentence for its blow"), true,
		 [&](ACataclysmConsumptionDoubleCharacter* Double) { Sentenced(Double, Double); });
	Case(TEXT("the death sentence for another creature's blow"), false,
		 [&](ACataclysmConsumptionDoubleCharacter* Double) { Sentenced(Double, AnotherCreature(World)); });

	Case(TEXT("another creature's burning"), false, [&](ACataclysmConsumptionDoubleCharacter*)
		{
			Lay(AnotherCreature(World), MoreThanItHas);
			CataclysmTestWorld::RunClock(World, 1.5f);
		});

	Case(TEXT("the burning of a double the player has killed"), false, [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			Lay(Double, MoreThanItHas);
			UCataclysmSkillEffects::ReduceHealthDirectly(Player, Double, MoreThanItHas);
			TestTrue(TEXT("set-up: the double died"), UCataclysmSkillEffects::IsDead(Double));
			TestFalse(TEXT("set-up: which took the mark off"), Scene.State->IsMarkedByConsumption());
			CataclysmTestWorld::RunClock(World, 1.5f);
		});

	Case(TEXT("its blow, when it dies itself before the player stands up"), true,
		 [&](ACataclysmConsumptionDoubleCharacter* Double)
		{
			Strike(Double, Player, MoreThanItHas);
			UCataclysmSkillEffects::ReduceHealthDirectly(Player, Double, MoreThanItHas);
			TestTrue(TEXT("set-up: the double died too"), UCataclysmSkillEffects::IsDead(Double));
		});

	AddInfo(TEXT("WHOSE KILL: ") + Lines);
	return true;
}

// ---------------------------------------------------------------------------
// The warnings
// ---------------------------------------------------------------------------

/**
 * On the first floor hunted the player is warned as it is entered, ten seconds before the double comes and as it comes,
 * and on the next floor the same, thirty seconds in; each notice is gone after its six seconds. CONTROL: a floor entered
 * unmarked warns of nothing. The floor panel says what a kill by it costs. Prints "WARNED".
 */
CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(FCataclysmDoubleWarningsTest,
	"Cataclysm.DoubleEndsTheRun.ThePlayerIsWarnedAsTheFloorIsEnteredTenSecondsBeforeAndAsItComes")
{
	using namespace CataclysmDoubleEndsTheRunTest;
	using Words = FCataclysmDoubleWarning;

	TestEqual(TEXT("the first notice"), Words::HuntsThisFloor(),
			  FString(TEXT("Your corrupted double hunts this floor. If it kills you, the run is lost.")));
	TestEqual(TEXT("the second"), Words::ArrivesIn(10.0f),
			  FString(TEXT("Your corrupted double arrives in 10 seconds. If it kills you, the run is lost.")));
	TestEqual(TEXT("the second, a load a second before it comes"), Words::ArrivesIn(0.8f),
			  FString(TEXT("Your corrupted double arrives in 1 second. If it kills you, the run is lost.")));
	TestEqual(TEXT("the third"), Words::IsOnThisFloor(),
			  FString(TEXT("Your corrupted double is on this floor. If it kills you, the run is lost.")));
	TestEqual(TEXT("a load with seven seconds left says so at once"), Words::ForAStep(7.5f, 7.0f, /*bFirstStep=*/true),
			  Words::ArrivesIn(7.0f));
	TestEqual(TEXT("and says it once"), Words::ForAStep(7.0f, 6.5f, /*bFirstStep=*/false), FString());

	FDoubleRunScene Scene;
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Beat(Mode, BeatsFor(70.0f));
	TestEqual(TEXT("CONTROL: a floor entered unmarked warns of nothing"), Scene.WarningNow(), FString());

	Mark(Scene);
	FString Said;
	/** A hunted floor from its first beat to the double's arrival `ArrivesAt` seconds in. */
	const auto AFloor = [&](int32 Floor, float ArrivesAt)
	{
		if (!TestTrue(FString::Printf(TEXT("set-up: floor %d was reached"), Floor), Mode->GoToFloor(Floor)))
		{
			return;
		}
		Mode->ClearFloorEnemies();
		Beat(Mode, 1);
		const FString First = Scene.WarningNow();
		Scene.World->TimeSeconds += Words::Seconds + 0.5;
		const FString After = Scene.WarningNow();
		Beat(Mode, BeatsFor(ArrivesAt - Words::SecondsBefore) - 2);
		const FString ABeatBefore = Scene.WarningNow();
		Beat(Mode, 1);
		const FString Second = Scene.WarningNow();
		Scene.World->TimeSeconds += Words::Seconds + 0.5;
		Beat(Mode, BeatsFor(Words::SecondsBefore) - 1);
		const FString BeforeItComes = Scene.WarningNow();
		const bool bNotYet = Mode->ConsumptionDoubleOnTheFloor() == nullptr;
		Beat(Mode, 1);
		const FString Third = Scene.WarningNow();
		Scene.World->TimeSeconds += Words::Seconds + 0.5;
		Said += FString::Printf(TEXT("floor %d: '%s', '%s', '%s'; "), Floor, *First, *Second, *Third);

		TestEqual(FString::Printf(TEXT("floor %d: warned as it is entered"), Floor), First, Words::HuntsThisFloor());
		TestEqual(FString::Printf(TEXT("floor %d: and it goes after its seconds"), Floor), After, FString());
		TestEqual(FString::Printf(TEXT("floor %d: nothing a beat before ten seconds are left"), Floor), ABeatBefore,
				  FString());
		TestEqual(FString::Printf(TEXT("floor %d: warned with ten seconds left"), Floor), Second, Words::ArrivesIn(10.0f));
		TestTrue(FString::Printf(TEXT("floor %d: nothing more until it comes"), Floor), bNotYet && BeforeItComes.IsEmpty());
		TestNotNull(FString::Printf(TEXT("floor %d: it came"), Floor), Mode->ConsumptionDoubleOnTheFloor());
		TestEqual(FString::Printf(TEXT("floor %d: and is warned of as it comes"), Floor), Third, Words::IsOnThisFloor());
	};
	AFloor(2, Effects::CorruptedStalkerFirstFloorSeconds);
	AFloor(3, Effects::CorruptedStalkerFollowSeconds);
	Beat(Mode, BeatsFor(20.0f));
	TestEqual(TEXT("and while it stands nothing is said again"), Scene.WarningNow(), FString());
	AddInfo(TEXT("WARNED: ") + Said);
	return true;
}

/**
 * IN A PRACTICE FIGHT THE DOUBLE'S TEXTS PROMISE NO LOST RUN, because one is not lost there, and no cleared mark, because
 * nothing of the fight is kept. One scene, two hunted floors: floor 2 as a campaign's, THE CONTROL, whose three notices and
 * two panel lines name both; then the campaign is kept, as `Cataclysm.PracticeBoss` keeps it, and floor 3's name neither
 * and still say when it comes and that it is there. Found by reading the joined branch of 2026-12-21. Prints "PRACTICE
 * DOUBLE".
 */
CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(FCataclysmPracticeDoubleTextsTest,
	"Cataclysm.PracticeDouble.ItsWarningsAndTheFloorPanelPromiseNoLostRunInAPracticeFight")
{
	using namespace CataclysmDoubleEndsTheRunTest;
	using Words = FCataclysmDoubleWarning;

	FDoubleRunScene Scene;
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	const auto PanelLine = [Mode]
	{
		return Mode->LiveCountsForTheFloor().FindRef(FName(UCataclysmFloorModifierPanelLayout::ConsumptionDoubleKey));
	};
	/** The three notices and the panel's two lines on a hunted floor, in the order they are read. */
	const auto TextsOf = [&](int32 Floor, float ArrivesAt)
	{
		TArray<FString> Read;
		if (!TestTrue(FString::Printf(TEXT("set-up: floor %d was reached"), Floor), Mode->GoToFloor(Floor)))
		{
			return Read;
		}
		Mode->ClearFloorEnemies();
		Beat(Mode, 1);
		Read.Add(Scene.WarningNow());
		Read.Add(PanelLine());
		Beat(Mode, BeatsFor(ArrivesAt - Words::SecondsBefore) - 1);
		Read.Add(Scene.WarningNow());
		Beat(Mode, BeatsFor(Words::SecondsBefore));
		TestNotNull(FString::Printf(TEXT("set-up: on floor %d the double came"), Floor), Mode->ConsumptionDoubleOnTheFloor());
		Read.Add(Scene.WarningNow());
		Read.Add(PanelLine());
		AddInfo(FString::Printf(TEXT("PRACTICE DOUBLE, floor %d: '%s'"), Floor, *FString::Join(Read, TEXT("', '"))));
		return Read;
	};
	const auto Compare = [this](const TCHAR* Where, const TArray<FString>& Read, const TArray<FString>& Expected)
	{
		if (TestEqual(FString::Printf(TEXT("%s: texts read"), Where), Read.Num(), Expected.Num()))
		{
			for (int32 Index = 0; Index < Read.Num(); ++Index)
			{
				TestEqual(FString::Printf(TEXT("%s, text %d"), Where, Index + 1), Read[Index], Expected[Index]);
			}
		}
	};

	Mark(Scene);
	Compare(TEXT("CONTROL, a campaign's floor"), TextsOf(2, Effects::CorruptedStalkerFirstFloorSeconds), {
		Words::HuntsThisFloor(),
		TEXT("it comes 60 seconds into the floor; if it kills you, the run is lost"),
		Words::ArrivesIn(10.0f),
		Words::IsOnThisFloor(),
		TEXT("it is on this floor; if it kills you, the run is lost; killing it clears the mark and your worn residue")});

	UCataclysmKeptCampaign* Kept = UCataclysmKeptCampaign::In(Scene.World);
	UCataclysmEquipmentComponent* Worn = Scene.Character->GetEquipment();
	TestFalse(TEXT("CONTROL: in a campaign the question before the Consumption Threshold is told of no practice fight"),
			  UCataclysmWearing::CrossingOf(Worn, nullptr).bPracticeFight);
	if (!TestTrue(TEXT("set-up: the campaign is kept, as a practice fight keeps it"), Kept && Kept->Keep()))
	{
		return false;
	}
	TestTrue(TEXT("IN A PRACTICE FIGHT IT IS TOLD"), UCataclysmWearing::CrossingOf(Worn, nullptr).bPracticeFight);
	Compare(TEXT("A PRACTICE FIGHT"), TextsOf(3, Effects::CorruptedStalkerFollowSeconds), {
		TEXT("Your corrupted double hunts this floor."),
		TEXT("it comes 30 seconds into the floor"),
		TEXT("Your corrupted double arrives in 10 seconds."),
		TEXT("Your corrupted double is on this floor."),
		TEXT("it is on this floor")});
	return true;
}

// ---------------------------------------------------------------------------
// A save made between the kill and the new run
// ---------------------------------------------------------------------------

/**
 * The double kills the player on floor 3 and the game is quit before the character stands up. The record written with the
 * death says whose kill it was; a load puts the character back dead, and standing up loses the run there. The new run's
 * record carries the double and the dungeon's name. CONTROL: the same save made with another creature's kill keeps the
 * run. Prints "QUIT WHILE DEAD".
 */
CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(FCataclysmDoubleKillQuitTest,
	"Cataclysm.DoubleEndsTheRun.AQuitBetweenTheKillAndStandingUpStillLosesTheRunWhenLoaded")
{
	using namespace CataclysmDoubleEndsTheRunTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FNeverBlocks NeverBlocks;

	for (const bool bByTheDouble : {false, true})
	{
		const TCHAR* Case = bByTheDouble ? TEXT("the double's kill") : TEXT("CONTROL, another creature's kill");
		FDoubleRunScene Saved;
		if (!TestTrue(TEXT("set-up: the saving world was built"), Saved.IsUsable()))
		{
			return false;
		}
		const int32 Dungeon = BeginARunWithOneDungeon(Saved, /*bTheBoss=*/false);
		Mark(Saved);
		ACataclysmConsumptionDoubleCharacter* Double = nullptr;
		if (!TestTrue(TEXT("set-up: the dungeon was entered"),
					  Dungeon != INDEX_NONE && Saved.Mode->EnterEmpireDungeon(Dungeon))
			|| !TestNotNull(TEXT("set-up: the double came on floor 3"), Double = TheDoubleOnFloor(Saved, 3)))
		{
			return false;
		}
		Strike(bByTheDouble ? static_cast<AActor*>(Double) : AnotherCreature(Saved.World), Saved.Character, MoreThanItHas);
		const UCataclysmRunSave* AtTheDeath = ReadTheSlot<UCataclysmRunSave>(Saved.RunSlot());
		if (!TestTrue(TEXT("set-up: the player died"), UCataclysmSkillEffects::IsDead(Saved.Character))
			|| !TestNotNull(TEXT("set-up: the death wrote the run record"), AtTheDeath))
		{
			return false;
		}
		const bool bRecordSays = AtTheDeath->Walk.bKilledByTheConsumptionDouble;

		FDoubleRunScene Loading;
		if (!TestTrue(TEXT("set-up: the loading world was built"), Loading.IsUsable()))
		{
			return false;
		}
		const FCataclysmLoadReport Report =
			FCataclysmSaveLoad::CharacterAndRun(*Loading.World, *Loading.Character, Saved.CharacterId);
		const bool bDead = UCataclysmSkillEffects::IsDead(Loading.Character);
		UCataclysmEmpireRun* Loaded = Loading.Instance->EmpireRun;
		if (!TestTrue(FString::Printf(TEXT("set-up: %s: loaded dead (%s)"), Case, *Report.Why),
					  Report.Outcome == ECataclysmLoadOutcome::Loaded && bDead && Loaded != nullptr))
		{
			return false;
		}
		Loading.Character->Revive();
		const UCataclysmEmpireRun* Next = Loading.Instance->EmpireRun;
		const UCataclysmRunSave* After = ReadTheSlot<UCataclysmRunSave>(Saved.RunSlot());
		AddInfo(FString::Printf(TEXT("QUIT WHILE DEAD: %s: the record says the double %s; the loaded run %s, a new one %s; "
									 "marked %s; the record after: the double %s, in '%s'"),
								Case, bRecordSays ? TEXT("yes") : TEXT("no"), Loaded->bLost ? TEXT("lost") : TEXT("kept"),
								Next != Loaded ? TEXT("yes") : TEXT("no"),
								Loading.State->IsMarkedByConsumption() ? TEXT("yes") : TEXT("no"),
								After && After->bLastRunLostToTheDouble ? TEXT("yes") : TEXT("no"),
								After ? *After->LastRunLostDungeon : TEXT("NOT READ")));

		TestEqual(FString::Printf(TEXT("%s: the death's record says whose it was"), Case), bRecordSays, bByTheDouble);
		TestEqual(FString::Printf(TEXT("%s: standing up loses the run only for the double's"), Case), Loaded->bLost,
				  bByTheDouble);
		TestEqual(FString::Printf(TEXT("%s: and begins a new one only then"), Case), Next != Loaded, bByTheDouble);
		TestEqual(FString::Printf(TEXT("%s: the mark"), Case), Loading.State->IsMarkedByConsumption(), !bByTheDouble);
		if (TestNotNull(FString::Printf(TEXT("%s: the run record reads"), Case), After))
		{
			TestEqual(FString::Printf(TEXT("%s: the record after says whether the double ended the last run"), Case),
					  After->bLastRunLostToTheDouble, bByTheDouble);
			TestEqual(FString::Printf(TEXT("%s: and names its dungeon only then"), Case),
					  After->LastRunLostDungeon.IsEmpty(), !bByTheDouble);
			TestFalse(FString::Printf(TEXT("%s: and holds no death still to stand up from"), Case),
					  After->Walk.bKilledByTheConsumptionDouble);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Past the threshold with no mark
// ---------------------------------------------------------------------------

/**
 * A character whose double killed it stands past the threshold with no mark. A ring with residue asks the question, and a
 * yes marks it and captures its build; a second such ring then asks nothing, being CONTROL: a marked character. With the
 * mark off again, a ring of no residue and a helm of less than the one worn ask nothing and mark nothing. And the
 * arithmetic the equip and the forge share, for each side of it. Prints "PAST UNMARKED".
 */
CATACLYSM_DOUBLE_ENDS_THE_RUN_TEST(FCataclysmPastTheThresholdUnmarkedTest,
	"Cataclysm.DoubleEndsTheRun.ACharacterPastTheThresholdWithNoMarkIsAskedAtTheNextResidueItAdds")
{
	using namespace CataclysmDoubleEndsTheRunTest;

	const auto Asks = [](float Now, float After, bool bUnmarked)
	{
		FCataclysmThresholdCrossing Crossing;
		Crossing.Now = Now;
		Crossing.After = After;
		Crossing.Threshold = 1950.0f;
		Crossing.bUnmarked = bUnmarked;
		return Crossing.Crosses();
	};
	TestTrue(TEXT("CONTROL: from below to past it asks, marked or not"), Asks(1000.0f, 2000.0f, true)
		&& Asks(1000.0f, 2000.0f, false));
	TestFalse(TEXT("CONTROL: staying below it asks nothing"), Asks(1000.0f, 1900.0f, true));
	TestTrue(TEXT("past it with no mark, more residue asks"), Asks(2000.0f, 2100.0f, true));
	TestFalse(TEXT("past it with the mark, more residue asks nothing"), Asks(2000.0f, 2100.0f, false));
	TestFalse(TEXT("the same residue asks nothing"), Asks(2000.0f, 2000.0f, true));
	TestFalse(TEXT("less of it asks nothing"), Asks(2100.0f, 2000.0f, true));

	FDoubleRunScene Scene;
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable() && Scene.Character->GetInventory()))
	{
		return false;
	}
	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();
	UCataclysmEquipmentComponent* Worn = Scene.Character->GetEquipment();
	const auto Carry = [&](const TCHAR* Base, float Residue)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.Residue = Residue;
		return Bag->AddItem(Item);
	};
	const auto Wear = [&](int32 Slot)
	{
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		return UCataclysmWearing::WearFromCarried(Bag, Worn, Slot, Went);
	};
	const auto WentOn = [](ECataclysmWearResult Result)
	{
		return Result == ECataclysmWearResult::Worn || Result == ECataclysmWearResult::Swapped;
	};
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	if (!TestTrue(TEXT("set-up: a helm of 3000 is worn with a yes"),
				  WentOn(Scene.Character->WearPastTheThreshold(Carry(TEXT("Head_Helm"), 3000.0f), nullptr, Went)))
		|| !TestTrue(TEXT("set-up: which marked the character"), Scene.State->IsMarkedByConsumption()))
	{
		return false;
	}

	// CONSUMED: the mark and the build off, the residue kept, as the loss leaves it.
	Scene.State->ClearConsumptionMark();
	const int32 FirstRing = Carry(TEXT("Ring_Band"), 100.0f);
	const ECataclysmWearResult Asked = Wear(FirstRing);
	TestEqual(TEXT("a ring with residue asks the question"), static_cast<int32>(Asked),
			  static_cast<int32>(ECataclysmWearResult::WouldCrossConsumptionThreshold));
	const bool bYes = WentOn(Scene.Character->WearPastTheThreshold(FirstRing, nullptr, Went));
	TestTrue(TEXT("a yes puts it on"), bYes);
	TestTrue(TEXT("and marks the character again"), Scene.State->IsMarkedByConsumption());
	TestTrue(TEXT("with its build captured"), Scene.State->HoldsConsumptionBuild());
	const ECataclysmWearResult WhileMarked = Wear(Carry(TEXT("Ring_Band"), 100.0f));
	TestTrue(TEXT("CONTROL: marked, the next ring asks nothing"), WentOn(WhileMarked));

	Scene.State->ClearConsumptionMark();
	const float Before = Worn->WornResidue();
	const ECataclysmWearResult NoResidue = Wear(Carry(TEXT("Boots_Sabatons"), 0.0f));
	const ECataclysmWearResult Less = Wear(Carry(TEXT("Head_Helm"), 2900.0f));
	AddInfo(FString::Printf(TEXT("PAST UNMARKED: asked %d, a yes put it on %s, while marked %d; boots of no residue %d, a "
								 "lighter helm %d; residue %.0f then %.0f; marked %s"),
							static_cast<int32>(Asked), bYes ? TEXT("yes") : TEXT("NO"), static_cast<int32>(WhileMarked),
							static_cast<int32>(NoResidue), static_cast<int32>(Less), Before, Worn->WornResidue(),
							Scene.State->IsMarkedByConsumption() ? TEXT("YES") : TEXT("no")));
	TestTrue(TEXT("boots of no residue go on unasked"), WentOn(NoResidue));
	TestTrue(TEXT("and so does a helm of less"), WentOn(Less));
	TestEqual(TEXT("set-up: a hundred less is worn"), Worn->WornResidue(), Before - 100.0f, 0.01f);
	TestFalse(TEXT("and neither marked the character"), Scene.State->IsMarkedByConsumption());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
