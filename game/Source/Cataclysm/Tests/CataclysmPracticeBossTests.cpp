// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Components/CapsuleComponent.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Items/CataclysmDroppedItem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Misc/StringOutputDevice.h"
#include "Player/CataclysmCapitalGameMode.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmDurableFile.h"
#include "Save/CataclysmKeptCampaign.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveLoad.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

/**
 * A practice fight against one Cataclysm's boss, `Cataclysm.PracticeBoss <Cataclysm> <tier>`: the campaign is written
 * first and kept (`UCataclysmKeptCampaign`), nothing of the fight is saved, and whichever way the fight is left, the
 * next level saves again. One test for each way out: the boss dies, the player dies, the console stops it, the front end
 * continues a character or makes a new one, and another run is begun or a load asked for during the fight.
 *
 * TWO LEVELS SHARE ONE GAME INSTANCE HERE, one after the other, as in play. An automation test cannot travel, so each test
 * ends the fight's world, collects it as the engine's level change does, and opens the next one by hand on what the game
 * instance then holds. WHAT THIS CANNOT SAY: that `OpenLevel` is called and arrives. That is for a run of the game.
 *
 * THE GAME HAS NO WAY FROM A LEVEL TO THE MAIN MENU TODAY: the pause screen offers Resume, the interface's size and Quit
 * to Desktop. The front end is reached at the program's start, by a refused load, or from the console. So the two front
 * end tests end the fight's level with nothing given back and then hand over what Continue and New hand over.
 */
namespace CataclysmPracticeBossTest
{
	/** What a slot holds on disk, or nothing. */
	TArray<uint8> PracticeBytesOf(const FString& Slot)
	{
		TArray<uint8> Bytes;
		if (UGameplayStatics::DoesSaveGameExist(Slot, UCataclysmSaveWriter::UserIndex))
		{
			UGameplayStatics::LoadDataFromSlot(Bytes, Slot, UCataclysmSaveWriter::UserIndex);
		}
		return Bytes;
	}

	template <typename TRecord>
	const TRecord* PracticeRecordOf(const FString& Slot)
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
		FString Message;
		return Cast<TRecord>(FCataclysmSaveStorage::ReadFromSlot(Slot, UCataclysmSaveWriter::UserIndex,
																 TRecord::StaticClass(), GetTransientPackage(), Result,
																 Message));
	}

	/** Waits, up to twenty seconds, for a slot to exist with no write to it in flight. */
	bool PracticeSlotIsWritten(const FString& Slot)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FPlatformTime::Seconds() < GiveUpAt)
		{
			if (UGameplayStatics::DoesSaveGameExist(Slot, UCataclysmSaveWriter::UserIndex)
				&& !FCataclysmSaveStorage::HasAWriteInFlight(Slot))
			{
				return true;
			}
			FPlatformProcess::Sleep(0.01f);
		}
		return false;
	}

	/** A level of the game: its world, its player and its game mode. It ends with this object, or at `End`. */
	struct FPracticeLevel
	{
		FPracticeLevel() = default;
		~FPracticeLevel() { End(); }
		FPracticeLevel(const FPracticeLevel&) = delete;
		FPracticeLevel& operator=(const FPracticeLevel&) = delete;

		/**
		 * Opens the dungeon level, or the capital, on `Instance`: the player stands, then the game mode starts, which
		 * begins saving and loads or begins whatever the game instance carries there.
		 *
		 * @param bAsTheWorldsOwn  the game mode is the world's authority one, which a console command asks for
		 */
		bool Open(FAutomationTestBase& Test, UCataclysmGameInstance& Instance, bool bWithFloors,
				  bool bAsTheWorldsOwn = false)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				Test.AddError(TEXT("set-up: no world could be made for a level"));
				return false;
			}
			World->SetGameInstance(&Instance);
			if (bAsTheWorldsOwn)
			{
				FURL Url;
				Url.AddOption(TEXT("game=/Script/Cataclysm.CataclysmDungeonGameMode"));
				World->SetGameMode(Url);
			}
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Writer = UCataclysmSaveWriter::In(World);
			if (!State || !Controller || !Character || !Writer)
			{
				Test.AddError(TEXT("set-up: no player or no save writer could be made in a level"));
				return false;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);

			if (bWithFloors)
			{
				Floors = bAsTheWorldsOwn ? World->GetAuthGameMode<ACataclysmDungeonGameMode>()
										 : World->SpawnActor<ACataclysmDungeonGameMode>();
				Mode = Floors;
			}
			else
			{
				Mode = World->SpawnActor<ACataclysmCapitalGameMode>();
			}
			if (!Mode)
			{
				Test.AddError(TEXT("set-up: no game mode could be made in a level"));
				return false;
			}
			if (Floors)
			{
				Floors->EnemyScale = 0.0f; // The boss and nothing else on a floor.
				Floors->StartPlay();
			}
			else
			{
				Mode->BeginSavingThisRun();
				Mode->LoadThePendingCharacter();
			}
			return true;
		}

		void End()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
				World = nullptr;
				State = nullptr;
				Character = nullptr;
				Writer = nullptr;
				Mode = nullptr;
				Floors = nullptr;
				CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
			}
		}

		UWorld* World = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmSaveWriter* Writer = nullptr;
		ACataclysmGameMode* Mode = nullptr;

		/** The same game mode when it is the dungeon level's, and null in the capital. */
		ACataclysmDungeonGameMode* Floors = nullptr;
	};

	/** What a player would notice missing: the character, its gold, and where its run stands. */
	FString PracticeHeld(const FPracticeLevel& Level, const UCataclysmGameInstance& Instance)
	{
		const UCataclysmEmpireRun* Run = Instance.EmpireRun.Get();
		const UAbilitySystemComponent* Abilities = Level.Character->GetAbilitySystemComponent();
		int64 Gold = -1;
		UCataclysmGameInstance::GoldHeldBy(Level.World, Gold);
		return FString::Printf(TEXT("level %d with %lld experience, health %.0f, %lld gold; day %d, tier %d, %d dungeon(s) "
									"standing, walking dungeon %d on floor %d"),
							   Level.State->GetCharacterLevel(), Level.State->GetExperienceIntoLevel(),
							   Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
										 : -1.0f,
							   Gold, Run ? Run->Day() : -1, Run ? Run->DifficultyTier : -1, Run ? Run->Dungeons.Num() : -1,
							   Level.Floors ? Level.Floors->EmpireDungeonId : INDEX_NONE,
							   Level.Floors && Level.Floors->EmpireDungeonId != INDEX_NONE ? Level.Floors->FloorNumber : 0);
	}

	/** A character's campaign, as it stood when the fight began. */
	struct FPracticeCampaign
	{
		FGuid CharacterId;
		int32 DungeonId = INDEX_NONE;
		FString Held;

		/** The gold its walk had picked up. */
		int64 WalksGold = 0;

		/** Its run's, its character's and its account's slots, and what they held once the fight had begun. */
		TArray<FString> Slots;
		TArray<TArray<uint8>> Bytes;

		void ReadTheSlots()
		{
			Bytes.Reset();
			for (const FString& Slot : Slots)
			{
				Bytes.Add(PracticeBytesOf(Slot));
			}
		}
	};

	/**
	 * A character of level 9 with 77 experience, 37 health and 500 gold, one day into a run with one dungeon standing. In
	 * the dungeon level it is on floor 3 of that dungeon's 20.
	 */
	bool BeginTheCampaign(FAutomationTestBase& Test, FPracticeLevel& Level, UCataclysmGameInstance& Instance,
						  FPracticeCampaign& Out)
	{
		const FGuid RunId = FGuid::NewGuid();
		Out.CharacterId = FGuid::NewGuid();
		Level.Writer->BeginRun(RunId, Out.CharacterId, Level.Mode->RunFloorName(), Level.Mode->RunFloorNumber());
		Level.State->SetCataclysmOrderSeed(975318642);
		Level.State->SetLevelAndExperience(9, 77);

		const CataclysmTestRun::FBuiltAsWritten Built;
		UCataclysmEmpireRun* Run = Instance.BeginEmpireRun(1, ECataclysmSurgeMode::Static, 0);
		if (!Test.TestTrue(TEXT("set-up: an empire run was begun"), Run && Run->Map && Run->Clock))
		{
			return false;
		}
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		const FCataclysmCity* Outpost = Run->Map->Cities.FindByPredicate(
			[](const FCataclysmCity& City) { return City.Tier == ECataclysmCityTier::Outpost && !City.bFallen; });
		if (!Test.TestNotNull(TEXT("set-up: the map has an Outpost"), Outpost))
		{
			return false;
		}
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run->NextDungeonId;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.CityId = Outpost->CityId;
		Dungeon.CityTier = Outpost->Tier;
		Dungeon.Floors = 20;
		Dungeon.ResolveDays = 100.0f;
		Dungeon.SpawnedDay = Run->Day();
		Run->NextDungeonId = Dungeon.DungeonId + 1;
		Run->Dungeons.Add(Dungeon);
		Out.DungeonId = Dungeon.DungeonId;
		if (!Test.TestTrue(TEXT("set-up: a dungeon stands on it"),
						   Run->Clock->AddDungeon(Dungeon.DungeonId, Dungeon.Floors)
							   && Run->Clock->SetResolveDays(Dungeon.DungeonId, 100.0f)))
		{
			return false;
		}
		if (Level.Floors
			&& !Test.TestTrue(TEXT("set-up: the character walks it and stands on floor 3"),
							  Level.Floors->EnterEmpireDungeon(Dungeon.DungeonId) && Level.Floors->GoToFloor(3)))
		{
			return false;
		}
		if (UAbilitySystemComponent* Abilities = Level.Character->GetAbilitySystemComponent())
		{
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 37.0f);
		}

		FCataclysmCharacterPartition Partition;
		bool bIntoTheCharacter = false;
		if (!Test.TestTrue(TEXT("set-up: it has 500 gold"),
						   UCataclysmGameInstance::PlayingPartition(Level.World, Partition)
							   && UCataclysmGameInstance::AddGoldFor(Level.World, 500, bIntoTheCharacter)))
		{
			return false;
		}
		Out.Slots = {UCataclysmSavePartition::RunSlotName(RunId), UCataclysmSavePartition::CharacterSlotName(Out.CharacterId),
					 UCataclysmGameInstance::AccountSlotFor(Partition)};
		Level.Writer->NoteTrigger(ECataclysmSaveTrigger::AccountChanged);
		Out.Held = PracticeHeld(Level, Instance);
		return Test.TestTrue(TEXT("set-up: the account's record is on disk"), PracticeSlotIsWritten(Out.Slots[2]));
	}

	/**
	 * The Void's boss fought at tier 1 from floor 3 of a campaign's dungeon, with 1,000 gold and 21 levels gained in the
	 * fight, which nothing may keep.
	 */
	bool BeginAFightFromAWalk(FAutomationTestBase& Test, FPracticeLevel& Level, UCataclysmGameInstance& Instance,
							  FPracticeCampaign& Campaign)
	{
		if (!Level.Open(Test, Instance, /*bWithFloors=*/true) || !BeginTheCampaign(Test, Level, Instance, Campaign))
		{
			return false;
		}
		Instance.GoldPickedUpThisWalk = Campaign.WalksGold = 250;
		if (!Test.TestEqual(TEXT("set-up: the fight began"), Level.Mode->BeginPracticeFight(ECataclysmType::Void, 1),
							FString())
			|| !Test.TestNotNull(TEXT("set-up: the boss stands"), Level.Floors->CataclysmBossNow()))
		{
			return false;
		}
		Campaign.ReadTheSlots();
		Level.Floors->WakeTheCataclysmBoss(TEXT("the test's set-up"));
		bool bIntoTheCharacter = false;
		UCataclysmGameInstance::AddGoldFor(Level.World, 1000, bIntoTheCharacter);
		Instance.GoldPickedUpThisWalk += 1000;
		Level.State->SetLevelAndExperience(30, 0);
		return Test.TestTrue(TEXT("set-up: the fight's level and gold are held while it lasts"),
							 PracticeHeld(Level, Instance).StartsWith(TEXT("level 30"))
								 && PracticeHeld(Level, Instance).Contains(TEXT("1500 gold")));
	}

	/** A level with a run that faces the Void and its boss's dungeon entered, no campaign kept. INDEX_NONE if it was not. */
	int32 EnterTheVoidsArena(FAutomationTestBase& Test, FPracticeLevel& Level, UCataclysmGameInstance& Instance)
	{
		if (!Level.Open(Test, Instance, /*bWithFloors=*/true))
		{
			return INDEX_NONE;
		}
		UCataclysmEmpireRun* Run = Instance.BeginAPracticeRun(ECataclysmType::Void, 1);
		const int32 DungeonId = Run ? Run->OpenTheBossForPractice(ECataclysmType::Void) : INDEX_NONE;
		return Test.TestTrue(TEXT("set-up: the Void's boss's dungeon was entered"),
							 DungeonId != INDEX_NONE && Level.Floors->EnterEmpireDungeon(DungeonId))
				&& Test.TestFalse(TEXT("set-up: no campaign is kept"), UCataclysmKeptCampaign::IsKeptIn(Level.World))
			? DungeonId
			: INDEX_NONE;
	}

	/** The campaign's run, character and account records are byte for byte what they were as the fight began. */
	void CheckTheSlotsAreUntouched(FAutomationTestBase& Test, const FPracticeCampaign& Campaign)
	{
		const TCHAR* const Names[] = {TEXT("run"), TEXT("character"), TEXT("account")};
		for (int32 Index = 0; Index < Campaign.Slots.Num(); ++Index)
		{
			Test.TestTrue(FString::Printf(TEXT("**the %s record on disk is what it was as the fight began**"), Names[Index]),
						  Campaign.Bytes[Index].Num() > 0 && PracticeBytesOf(Campaign.Slots[Index]) == Campaign.Bytes[Index]);
		}
	}

	/** The fight ended by giving the campaign back: the level it was in is asked for, with its character to load there. */
	void CheckItIsGivenBack(FAutomationTestBase& Test, const FPracticeLevel& Level, const UCataclysmGameInstance& Instance,
							const FPracticeCampaign& Campaign, const TCHAR* Map)
	{
		const UCataclysmKeptCampaign* Kept = UCataclysmKeptCampaign::In(Level.World);
		Test.TestEqual(TEXT("**the level the campaign was in is asked for**"), Kept ? Kept->LevelAskedFor() : FString(),
					   FString(Map));
		Test.TestTrue(TEXT("**with its character to load there**"), Instance.PendingCharacterId == Campaign.CharacterId);
		Test.TestEqual(TEXT("**and no other trip is asked for**"), Level.Mode->TravelRequested(), FString());
	}

	/** The fight's level ends, and nothing that was played in it is left on the game instance. */
	void EndTheFightsLevel(FAutomationTestBase& Test, FPracticeLevel& Level, const UCataclysmGameInstance& Instance)
	{
		Level.End();
		Test.TestNull(TEXT("**the fight's run goes with its level**"), Instance.EmpireRun.Get());
		Test.TestNull(TEXT("**and the account record with its gold**"), Instance.HeldAccount.Get());
		Test.TestTrue(TEXT("**and its account of days away**"), Instance.PlayLoopAwayAccount.IsEmpty());
	}

	/** Saving is on: a level gained now is in the character's record on disk at once. */
	void CheckSavingIsOn(FAutomationTestBase& Test, FPracticeLevel& Level)
	{
		Test.TestTrue(TEXT("**this level saves**"), Level.Writer->IsWriting());
		Test.TestFalse(TEXT("**and keeps no campaign aside**"), UCataclysmKeptCampaign::IsKeptIn(Level.World));
		const int32 Gained = Level.State->GetCharacterLevel() + 1;
		Level.State->SetLevelAndExperience(Gained, 0);
		// THE TRIGGER THAT WRITES BOTH RECORDS BEFORE IT RETURNS, so the disk can be read at once.
		Level.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		const UCataclysmCharacterSave* Record =
			PracticeRecordOf<UCataclysmCharacterSave>(Level.Writer->CharacterSlotName());
		Test.TestEqual(TEXT("**a level gained now is on disk at once**"), Record ? Record->Level : -1, Gained);
	}

	/** The next level opens on what the game instance holds: the campaign as it was, and saved again. */
	void CheckTheCampaignIsBack(FAutomationTestBase& Test, UCataclysmGameInstance& Instance,
								const FPracticeCampaign& Campaign, bool bWithFloors)
	{
		Test.TestEqual(TEXT("**its walk's gold is counted without the fight's**"), Instance.GoldPickedUpThisWalk,
					   Campaign.WalksGold);
		FPracticeLevel Next;
		if (!Next.Open(Test, Instance, bWithFloors))
		{
			return;
		}
		Test.TestTrue(TEXT("**the next level loads the campaign's character**"),
					  Next.Writer->HoldsTheCharacter() == Campaign.CharacterId);
		Test.TestEqual(TEXT("**with everything as it was before the fight**"), PracticeHeld(Next, Instance), Campaign.Held);
		Test.AddInfo(FString::Printf(TEXT("PRACTICE OVER: %s"), *PracticeHeld(Next, Instance)));
		CheckSavingIsOn(Test, Next);
	}

	/** One blow kills it: its drawn modifiers taken off, nothing to evade, block or shield with, and one health. */
	void ReadyThePracticeBossToDie(ACataclysmEnemyCharacter& Boss)
	{
		Boss.ModifierRows.Reset();
		Boss.ApplyStartingAttributes();
		if (UAbilitySystemComponent* Abilities = Boss.GetAbilitySystemComponent())
		{
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
		}
	}
}

// ---------------------------------------------------------------------------
// What a practice fight is
// ---------------------------------------------------------------------------

/**
 * A fight begun on floor 3 of a campaign's dungeon: both records are on disk with the walk and its floor, the level then
 * writes nothing more, and the player is in a new run on day 0 that faces only the Void, in the Nexus's room with its five
 * seals, with the Void Nexus in the middle at the Cataclysm Boss rung, its hits worth something. Prints "PRACTICE BEGUN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeFromAWalkTest,
	"Cataclysm.VoidNexus.APracticeFightFromAWalkWritesTheCampaignAndStandsTheNexusInItsRoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeFromAWalkTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!BeginAFightFromAWalk(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	const UCataclysmRunSave* Run = PracticeRecordOf<UCataclysmRunSave>(Campaign.Slots[0]);
	const UCataclysmCharacterSave* Character = PracticeRecordOf<UCataclysmCharacterSave>(Campaign.Slots[1]);
	if (!TestNotNull(TEXT("**the campaign's run was written**"), Run)
		|| !TestNotNull(TEXT("**and its character**"), Character))
	{
		return false;
	}
	TestEqual(TEXT("**the run in the dungeon it was walking**"), Run->CurrentDungeonId, Campaign.DungeonId);
	TestEqual(TEXT("**on floor 3**"), Run->Floor.Floor, 3);
	TestEqual(TEXT("**and the character at level 9**"), Character->Level, 9);

	TestFalse(TEXT("**the level saves no more**"), Level.Writer->IsWriting());
	TestFalse(TEXT("**a death in it writes nothing**"), Level.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied));
	TestFalse(TEXT("**nor does a change of the account**"),
			  Level.Writer->NoteTrigger(ECataclysmSaveTrigger::AccountChanged));
	CheckTheSlotsAreUntouched(*this, Campaign);

	const UCataclysmEmpireRun* Fought = Instance->EmpireRun.Get();
	TestTrue(TEXT("**the run fought faces only the Void**"),
			 Fought && Fought->ActiveCataclysms == TArray<ECataclysmType>({ECataclysmType::Void}));
	TestEqual(TEXT("on day 0"), Fought ? Fought->Day() : -1, 0);
	const ACataclysmDungeonFloor* Room = Level.Floors->CurrentFloor;
	TestTrue(TEXT("**the floor is the Nexus's room**"), Room && Room->IsNexusRoom());
	TestEqual(TEXT("with its five seals"), Room ? Room->Seals().Num() : -1, 5);
	const ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
	TestTrue(TEXT("**the boss is the Void Nexus**"), Boss && Boss->IsA<ACataclysmVoidNexusCharacter>());
	TestEqual(TEXT("**at the Cataclysm Boss rung**"), Boss ? Boss->RarityStep : -1,
			  ACataclysmDungeonGameMode::CataclysmBossRung);
	const double OffTheMiddle =
		Boss && Room ? FVector::Dist2D(Boss->GetActorLocation(), Room->GetActorLocation()) : -1.0;
	TestEqual(TEXT("**in the middle of the room**"), OffTheMiddle, 0.0, 1.0);
	// A CREATURE'S ATTACK DAMAGE IS 0 UNTIL IT IS GIVEN ONE, and a boss without it hits for nothing with no error to say so.
	const float ItsHit = UCataclysmSkillEffects::WeaponDamageOf(Boss ? Boss->GetAbilitySystemComponent() : nullptr);
	TestTrue(FString::Printf(TEXT("**and an ordinary hit of its is worth something (%.1f)**"), ItsHit), ItsHit > 1.0f);
	AddInfo(FString::Printf(TEXT("PRACTICE BEGUN: the campaign written in dungeon %d on floor %d at level %d; the boss is %s "
								 "at rung %d, %.2f cm off the middle, its ordinary hit worth %.1f; while it lasts: %s"),
							Run->CurrentDungeonId, Run->Floor.Floor, Character->Level, *GetNameSafe(Boss),
							Boss ? Boss->RarityStep : -1, OffTheMiddle, ItsHit, *PracticeHeld(Level, *Instance)));
	return true;
}

/** The Void's boss's dungeon entered with no campaign kept, as a campaign that faces the Void enters it, has the Nexus too. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCampaignHasTheNexusTest,
	"Cataclysm.VoidNexus.ACampaignsVoidArenaIsTheNexusRoomWithTheNexus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCampaignHasTheNexusTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	if (EnterTheVoidsArena(*this, Level, *Instance) == INDEX_NONE)
	{
		return false;
	}
	const ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
	TestTrue(TEXT("**the arena is the Nexus's room**"),
			 Level.Floors->CurrentFloor && Level.Floors->CurrentFloor->IsNexusRoom());
	TestTrue(TEXT("**and its boss is the Void Nexus**"),
			 Boss && Boss->GetClass() == ACataclysmVoidNexusCharacter::StaticClass());
	return true;
}

/**
 * A fight saved 70 seconds in, two seals dark, goes on after a load as it was: the Nexus is back, the same two are dark at
 * once, its clock waits for the player's first action and then stands at 70, and the next two Devours put out one seal
 * each and light the one that was longest dark. A save made before that first action keeps the same. After its death a load
 * has the steps out drawn and every seal lit. And a fight saved in a Devour goes back to before its warning. Prints
 * "NEXUS SAVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusSavedTest,
	"Cataclysm.VoidNexusCampaign.ASavedFightGoesOnWithItsClockAndItsDarkSeals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusSavedTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;
	using FFigures = FCataclysmVoidNexusFight;

	TestEqual(TEXT("**a fight not begun is saved as such**"), FFigures::ResumeAt(-1.0f), -1.0f);
	TestEqual(TEXT("**between two Devours it goes on where it was**"), FFigures::ResumeAt(70.0f), 70.0f);
	TestEqual(TEXT("**and in a rest**"), FFigures::ResumeAt(91.0f), 91.0f);
	TestEqual(TEXT("**in a warning it goes back to before it**"), FFigures::ResumeAt(84.0f), 81.4f, 0.01f);
	TestEqual(TEXT("**and in a drag**"), FFigures::ResumeAt(89.0f), 81.4f, 0.01f);

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	const int32 DungeonId = EnterTheVoidsArena(*this, Level, *Instance);
	if (DungeonId == INDEX_NONE)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Level.Floors;
	const auto LitNow = [&Level]()
	{
		FString Lit;
		for (const ACataclysmNexusSeal* Seal : ACataclysmNexusSeal::AllIn(Level.World))
		{
			Lit += Seal->IsLit() ? FString::FromInt(Seal->Which()) : FString();
		}
		return Lit;
	};
	// ITS BRAIN TAKEN AWAY, so nothing it chooses kills the player in the minutes this passes.
	const auto NexusNow = [Mode]()
	{
		ACataclysmVoidNexusCharacter* Boss = Cast<ACataclysmVoidNexusCharacter>(Mode->CataclysmBossNow());
		if (Boss)
		{
			Boss->DetachFromControllerPendingDestroy();
		}
		return Boss;
	};
	const auto PassOnSeal = [&Level](ACataclysmVoidNexusCharacter* Boss, int32 Which, float Seconds)
	{
		Level.Character->SetActorLocation(
			ACataclysmNexusSeal::AllIn(Level.World)[Which]->GetActorLocation()
			+ FVector(0.0, 0.0, Level.Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
		CataclysmTestWorld::RunClock(Level.World, Seconds - Boss->FightSeconds(), 0.25f);
		Boss->Tick(0.05f);
	};
	const auto SaveAndLoad = [this, Mode, &Level, DungeonId](FCataclysmSavedFloorRuleState& OutRules)
	{
		OutRules = Mode->FloorRuleStateNow();
		const FCataclysmSavedFloor Floor =
			FCataclysmSaveGather::FloorFrom(*Level.World, FName(TEXT("NexusSaved")), /*Floor=*/1, FGuid::NewGuid());
		if (!TestTrue(TEXT("set-up: the arena was entered again"), Mode->EnterEmpireDungeon(DungeonId)))
		{
			return;
		}
		const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Mode, Floor);
		for (const TPair<ACataclysmEnemyCharacter*, int32>& Back : Restored.Spawned)
		{
			Mode->RestoreCreatureRoles(*Back.Key, Floor.Creatures[Back.Value]);
		}
		Mode->RestoreFloorRuleState(OutRules);
	};

	ACataclysmVoidNexusCharacter* Boss = NexusNow();
	if (!TestNotNull(TEXT("set-up: the Nexus stands"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("**a fight not begun saves none**"), Mode->FloorRuleStateNow().VoidNexusFightSeconds < 0.0f);
	Mode->WakeTheCataclysmBoss(TEXT("the test: the player acts"));
	Boss->Tick(0.05f);
	PassOnSeal(Boss, 2, 31.0f);
	PassOnSeal(Boss, 4, 61.0f);
	PassOnSeal(Boss, 4, 70.0f);
	TestEqual(TEXT("set-up: two seals are dark"), LitNow(), FString(TEXT("013")));

	FCataclysmSavedFloorRuleState Saved;
	SaveAndLoad(Saved);
	TestEqual(TEXT("**the save holds the fight's seconds**"), Saved.VoidNexusFightSeconds, 70.0f, 0.3f);
	TestTrue(TEXT("**and the dark seals, the longest dark first**"), Saved.VoidNexusDarkSeals == TArray<int32>({2, 4}));
	Boss = NexusNow();
	if (!TestNotNull(TEXT("**a load puts the Void Nexus back**"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("**which waits for the player**"), Mode->IsTheCataclysmBossWaiting() && Boss->FightSeconds() < 0.0f);
	TestEqual(TEXT("**with the same two seals dark**"), LitNow(), FString(TEXT("013")));
	TestTrue(TEXT("**and the steps out away**"), Mode->Stairs && Mode->Stairs->IsHidden());
	const FCataclysmSavedFloorRuleState Again = Mode->FloorRuleStateNow();
	TestTrue(TEXT("**saved again before the player acts, it is the same fight**"),
			 FMath::IsNearlyEqual(Again.VoidNexusFightSeconds, Saved.VoidNexusFightSeconds)
				 && Again.VoidNexusDarkSeals == Saved.VoidNexusDarkSeals);

	Mode->WakeTheCataclysmBoss(TEXT("the test: the player acts after the load"));
	Boss->Tick(0.05f);
	const float GoesOnAt = Boss->FightSeconds();
	TestEqual(TEXT("**at the first action its clock goes on from there**"), GoesOnAt, Saved.VoidNexusFightSeconds, 0.1f);
	TestEqual(TEXT("**with two Devours behind it**"), Boss->DevoursLanded, 2);
	TestFalse(TEXT("**and no Erase to make up for**"), Boss->IsEraseDue());
	PassOnSeal(Boss, 0, 91.0f);
	TestEqual(TEXT("**the third puts a third seal out**"), LitNow(), FString(TEXT("13")));
	PassOnSeal(Boss, 1, 121.0f);
	TestEqual(TEXT("**the fourth lights the one longest dark**"), LitNow(), FString(TEXT("23")));

	ReadyThePracticeBossToDie(*Boss);
	UCataclysmSkillEffects::ApplyHit(Level.Character, Boss, 100000.0f);
	TestTrue(TEXT("set-up: the boss was killed"), UCataclysmSkillEffects::IsDead(Boss));
	FCataclysmSavedFloorRuleState AfterItsDeath;
	SaveAndLoad(AfterItsDeath);
	TestTrue(TEXT("**after its death no fight is saved**"), AfterItsDeath.VoidNexusFightSeconds < 0.0f);
	TestNull(TEXT("**nor is it back after a load**"), Mode->CataclysmBossNow());
	TestTrue(TEXT("**the steps out are drawn**"), Mode->Stairs && !Mode->Stairs->IsHidden());
	TestEqual(TEXT("**and every seal is lit**"), LitNow(), FString(TEXT("01234")));
	AddInfo(FString::Printf(TEXT("NEXUS SAVED: at %.2f s, %d dark; it went on from %.2f s"), Saved.VoidNexusFightSeconds,
							Saved.VoidNexusDarkSeals.Num(), GoesOnAt));
	return true;
}

/**
 * It dies on the way out, which takes the player on contact, so no loot is left within the steps' reach: neither what it
 * drops itself, nor the hoard, nor what lay there before. All of it is on the floor. Prints "NEXUS LOOT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusLootTest,
	"Cataclysm.VoidNexusCampaign.NoLootIsLeftOnTheStepsOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusLootTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	if (EnterTheVoidsArena(*this, Level, *Instance) == INDEX_NONE
		|| !TestNotNull(TEXT("set-up: the way out is placed"), Level.Floors->Stairs.Get()))
	{
		return false;
	}
	const FVector Middle = Level.Floors->Stairs->GetActorLocation();
	ACataclysmDroppedItem* Before = Level.World->SpawnActor<ACataclysmDroppedItem>(Middle, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: something lies there"), Before) || !TestNotNull(TEXT("set-up: the boss"), Boss))
	{
		return false;
	}
	ReadyThePracticeBossToDie(*Boss);
	UCataclysmSkillEffects::ApplyHit(Level.Character, Boss, 100000.0f);
	TestTrue(TEXT("set-up: the boss was killed"), UCataclysmSkillEffects::IsDead(Boss));

	int32 Drops = 0;
	int32 WithinReach = 0;
	int32 OffTheFloor = 0;
	double Nearest = 1.0e6;
	for (TActorIterator<ACataclysmDroppedItem> It(Level.World); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		++Drops;
		Nearest = FMath::Min(Nearest, FVector::Dist2D(At, Middle));
		WithinReach += FVector::Dist2D(At, Middle) <= ACataclysmDungeonGameMode::StairwellDropClearanceCm ? 1 : 0;
		OffTheFloor +=
			Level.Floors->CurrentFloor->GetPlan().IsFloor(Level.Floors->CurrentFloor->CellOfWorld(At)) ? 0 : 1;
	}
	TestTrue(TEXT("set-up: it dropped something"), Drops > 1);
	TestEqual(TEXT("**nothing lies within the steps' reach**"), WithinReach, 0);
	TestEqual(TEXT("**and everything on the floor**"), OffTheFloor, 0);
	AddInfo(FString::Printf(TEXT("NEXUS LOOT: %d drops, the nearest %.0f cm from the steps' middle"), Drops, Nearest));
	return true;
}

/**
 * All eight Cataclysms, at tiers 1 to 8 in turn, one after another in one level: each fight's run is at its tier and faces
 * its Cataclysm alone, the boss belongs to it, and is the class that Cataclysm's boss is, which is the Void Nexus for the
 * Void. The campaign kept at the first is the one given back after the last. Prints "PRACTICE ROSTER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeEveryBossTest,
	"Cataclysm.VoidNexus.EveryCataclysmsBossCanBeFoughtAtItsTierOneAfterAnother",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeEveryBossTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!Level.Open(*this, *Instance, /*bWithFloors=*/true) || !BeginTheCampaign(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	int32 Tier = 0;
	FString Said;
	for (const ECataclysmType Cataclysm : UCataclysmRoster::All())
	{
		++Tier;
		const FString Name = UCataclysmRoster::NameFor(Cataclysm).ToString();
		const FString Refusal = Level.Mode->BeginPracticeFight(Cataclysm, Tier);
		TestEqual(FString::Printf(TEXT("**%s at tier %d begins**"), *Name, Tier), Refusal, FString());
		if (Tier == 1)
		{
			Campaign.ReadTheSlots();
		}

		const UCataclysmEmpireRun* Run = Instance->EmpireRun.Get();
		TestTrue(FString::Printf(TEXT("**%s: the run faces it alone**"), *Name),
				 Run && Run->ActiveCataclysms == TArray<ECataclysmType>({Cataclysm}));
		// THE RUN'S TIER, AND WHAT THE GAME MODE TAKES FROM IT. In play the run's beginning hands it over, through the world
		// context a game instance made by hand in a test does not have.
		Level.Mode->TakeTheRunsTier();
		TestEqual(FString::Printf(TEXT("**%s: the run is at tier %d**"), *Name, Tier), Run ? Run->DifficultyTier : -1, Tier);
		TestEqual(FString::Printf(TEXT("%s: and the level is fought at it"), *Name), Level.Mode->DifficultyTier, Tier);

		const ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
		const UClass* Wanted = ACataclysmDungeonGameMode::CataclysmBossClassFor(Cataclysm).Get();
		TestTrue(FString::Printf(TEXT("**%s: its boss stands, a %s**"), *Name, *GetNameSafe(Wanted)),
				 Boss && Boss->GetClass() == Wanted);
		TestTrue(FString::Printf(TEXT("%s: and belongs to it"), *Name),
				 Level.Floors->CataclysmTheBossBelongsTo() == Cataclysm);
		Said += FString::Printf(TEXT("; %s at tier %d: %s in %s"), *Name, Tier, *GetNameSafe(Boss),
								CataclysmFloorLayoutName(Level.Floors->FloorBrief.Layout));
	}
	TestEqual(TEXT("set-up: eight Cataclysms"), Tier, 8);
	AddInfo(FString::Printf(TEXT("PRACTICE ROSTER%s"), *Said));

	CheckTheSlotsAreUntouched(*this, Campaign);
	TestTrue(TEXT("**the campaign is given back after the last**"),
			 UCataclysmKeptCampaign::In(Level.World)->GiveBack());
	CheckItIsGivenBack(*this, Level, *Instance, Campaign, UCataclysmCharacterSelectWidget::DungeonMap);
	return true;
}

/**
 * A campaign whose run record cannot be written is not left: the fight is refused, the character, its run and its walk are
 * as they were, and the level goes on saving. The write fails because a folder stands where the record's new bytes go.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeRefusedTest,
	"Cataclysm.VoidNexus.AFightIsRefusedWhenTheCampaignCannotBeSaved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!Level.Open(*this, *Instance, /*bWithFloors=*/true) || !BeginTheCampaign(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	const UCataclysmEmpireRun* Run = Instance->EmpireRun.Get();

	// WRITTEN AT ONCE FIRST, so no earlier write to the slot is still on its way when the folder is made.
	Level.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	const FString InTheWay = FCataclysmDurableFile::WritingPathOf(FPaths::ProjectSavedDir() / TEXT("SaveGames")
																  / (Campaign.Slots[0] + TEXT(".sav")));
	if (!TestTrue(TEXT("set-up: a folder stands where the run record's new bytes go"),
				  IFileManager::Get().MakeDirectory(*InTheWay, /*Tree=*/true)))
	{
		return false;
	}
	AddExpectedMessagePlain(TEXT("record could not be written to"), ELogVerbosity::Error,
							EAutomationExpectedMessageFlags::Contains, 1);
	AddExpectedMessagePlain(TEXT("The character could not be handed over to another level: the run record was not written."),
							ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);
	const FString Refusal = Level.Mode->BeginPracticeFight(ECataclysmType::Void, 1);
	IFileManager::Get().DeleteDirectory(*InTheWay, /*RequireExists=*/false, /*Tree=*/true);

	TestEqual(TEXT("**the fight is refused, and says why**"), Refusal,
			  FString(TEXT("The character and its run could not be saved, so the fight did not begin. The log says why.")));
	TestTrue(TEXT("**the run is the one that was being played**"), Run && Instance->EmpireRun.Get() == Run);
	TestEqual(TEXT("**and everything is as it was**"), PracticeHeld(Level, *Instance), Campaign.Held);
	CheckSavingIsOn(*this, Level);
	return true;
}

/**
 * Asked for in the capital, which has no floors: the character is saved and the dungeon level asked for, where the fight
 * begins as the level starts, at its tier; and its end loads the character again in the capital, as it was.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeFromTheCapitalTest,
	"Cataclysm.VoidNexus.APracticeFightFromTheCapitalBeginsInTheDungeonLevelAndEndsInTheCapital",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeFromTheCapitalTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeCampaign Campaign;
	{
		FPracticeLevel Capital;
		if (!Capital.Open(*this, *Instance, /*bWithFloors=*/false)
			|| !BeginTheCampaign(*this, Capital, *Instance, Campaign))
		{
			return false;
		}
		TestEqual(TEXT("**the capital does not refuse**"), Capital.Mode->BeginPracticeFight(ECataclysmType::Void, 3),
				  FString());
		TestEqual(TEXT("**and asks for the dungeon level**"), Capital.Mode->TravelRequested(),
				  FString(UCataclysmCharacterSelectWidget::DungeonMap));
	}

	FPracticeLevel Level;
	if (!Level.Open(*this, *Instance, /*bWithFloors=*/true))
	{
		return false;
	}
	Campaign.ReadTheSlots();
	const UCataclysmEmpireRun* Run = Instance->EmpireRun.Get();
	const ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
	TestTrue(TEXT("**the campaign is kept there**"), UCataclysmKeptCampaign::IsKeptIn(Level.World));
	TestTrue(TEXT("**the fight has begun with the Void Nexus**"), Boss && Boss->IsA<ACataclysmVoidNexusCharacter>());
	TestEqual(TEXT("**at the tier asked for**"), Run ? Run->DifficultyTier : -1, 3);
	TestEqual(TEXT("and is asked for no second time"), Instance->PendingPracticeTier, 0);

	TestTrue(TEXT("**the campaign is given back**"), UCataclysmKeptCampaign::In(Level.World)->GiveBack());
	CheckItIsGivenBack(*this, Level, *Instance, Campaign, UCataclysmCharacterSelectWidget::CapitalMap);
	CheckTheSlotsAreUntouched(*this, Campaign);
	EndTheFightsLevel(*this, Level, *Instance);
	CheckTheCampaignIsBack(*this, *Instance, Campaign, /*bWithFloors=*/false);
	return true;
}

/**
 * The way out has the cell the Nexus stands on, so its steps are away while it stands: not drawn, and the floor under its
 * middle, where its wedges, rings and shots begin, is the room's own. Once it is dead they are drawn, and where a player
 * stands against its body nothing is solid, so nobody is lifted or held. AND SO UNDER THE OTHER THREE BOSSES since
 * 2026-12-23, fought next in the same level: they begin on the same cell, and an attack begun before one had walked off the
 * steps was marked 60 cm up. CONTROL: the same steps, made solid, are 60 cm high in the middle. AND A PLAYER WHO STANDS IN
 * THE MIDDLE AS THE BOSS DIES IS NOT TAKEN OUT until they have stepped off and on again, and no drop is left in reach: with
 * the steps not drawn during the fight, nothing told the player where they stood. Prints "BOSS STEPS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusStepsTest,
	"Cataclysm.VoidNexusFight.TheStepsOutStandInTheMiddleOnlyOnceItIsDead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusStepsTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!BeginAFightFromAWalk(*this, Level, *Instance, Campaign)
		|| !TestNotNull(TEXT("set-up: the way out is placed"), Level.Floors->Stairs.Get()))
	{
		return false;
	}
	const ACataclysmDungeonStairs* Steps = Level.Floors->Stairs;
	const UCapsuleComponent* Player = Level.Character->GetCapsuleComponent();
	ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
	const float Touching = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() + Player->GetScaledCapsuleRadius();

	// HOW FAR ABOVE THE ROOM'S FLOOR A BLOW FROM THE MIDDLE BEGINS, in cm.
	const auto Rise = [&Level, Steps]()
	{
		const FVector Middle = Steps->GetActorLocation();
		float Surface = 0.0f;
		return CataclysmEffectPlacement::FloorSurfaceUnder(Level.World, Middle, Surface)
			? Surface - static_cast<float>(Middle.Z)
			: -1000.0f;
	};
	// WHETHER ANYTHING SOLID IS IN THE BODY OF A PLAYER WHO STANDS AGAINST THE NEXUS'S, 2 cm above the floor as they stand.
	const auto IsSolidThere = [&Level, Steps, Player, Touching]()
	{
		const FVector There = Steps->GetActorLocation()
			+ FVector(-Touching, 0.0, Player->GetScaledCapsuleHalfHeight() + 2.0);
		return Level.World->OverlapAnyTestByObjectType(
			There, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), Player->GetCollisionShape());
	};

	// THE PLAYER IN THE MIDDLE AS THE BOSS DIES: the next look leaves them, the next arrival takes them, and no drop is in
	// reach. `ArriveAt` is what a look calls, and it is not made here, since it would end the fight's level.
	const auto CheckNobodyIsTakenFromTheLoot = [this, &Level, Steps](const FString& Named)
	{
		ACataclysmDungeonStairs* Way = Level.Floors->Stairs;
		int32 Lying = 0;
		int32 InReach = 0;
		for (TActorIterator<ACataclysmDroppedItem> It(Level.World); It; ++It)
		{
			++Lying;
			InReach += Way->IsWithinReach(It->GetActorLocation()) ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("set-up: %s dropped something"), *Named), Lying > 0);
		TestEqual(FString::Printf(TEXT("**none of what %s dropped is within the way out's reach**"), *Named), InReach, 0);
		TestTrue(FString::Printf(TEXT("set-up: the player stands on the way out as %s dies"), *Named),
				 Way->IsWithinReach(Level.Character->GetActorLocation()));
		TestTrue(FString::Printf(TEXT("**the way out waits for the player to step off, %s**"), *Named),
				 Way->WaitsForThePlayerToLeave());
		TestFalse(FString::Printf(TEXT("**and a look does not take them, %s**"), *Named), Way->LookForThePlayer());
		TestTrue(TEXT("and it still waits"), Way->WaitsForThePlayerToLeave());
		const FVector Middle = Steps->GetActorLocation();
		Level.Character->SetActorLocation(Middle + FVector(ACataclysmDungeonStairs::ReachCm + 100.0f, 0.0f, 100.0f));
		TestFalse(TEXT("a look finds them off it"), Way->LookForThePlayer());
		TestFalse(FString::Printf(TEXT("**and from then on it takes them, %s**"), *Named), Way->WaitsForThePlayerToLeave());
	};
	const auto StandInTheMiddle = [&Level, Steps]
	{
		Level.Character->SetActorLocation(Steps->GetActorLocation() + FVector(150.0f, 0.0f, 100.0f), /*bSweep=*/false,
										  nullptr, ETeleportType::TeleportPhysics);
	};

	TestTrue(TEXT("set-up: it stands on the way out"),
			 FVector::Dist2D(Boss->GetActorLocation(), Steps->GetActorLocation()) < 1.0);
	const float RiseWhileItStands = Rise();
	TestTrue(TEXT("**while it stands the steps are not drawn**"), Steps->IsHidden());
	TestEqual(TEXT("**and the floor under its middle is the room's own**"), RiseWhileItStands, 0.0f, 1.0f);

	ReadyThePracticeBossToDie(*Boss);
	StandInTheMiddle();
	UCataclysmSkillEffects::ApplyHit(Level.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the boss was killed"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	CheckNobodyIsTakenFromTheLoot(TEXT("the Void Nexus"));
	TestFalse(TEXT("**once it is dead they are drawn**"), Steps->IsHidden());
	TestFalse(TEXT("**and nothing solid is in the body of a player who stood against it**"), IsSolidThere());
	TestTrue(TEXT("**and they wait for the player**"), Steps->IsWatching());

	// SAVED ON THE WAY OUT AND LOADED: the floor's rules come back while the player stands elsewhere, and the player's own
	// place last, as a load does it. The first look after it takes nobody.
	TestFalse(TEXT("CONTROL: before the load the way out waits for nobody to step off"), Steps->WaitsForThePlayerToLeave());
	Level.Floors->RestoreFloorRuleState(Level.Floors->FloorRuleStateNow());
	StandInTheMiddle();
	CheckNobodyIsTakenFromTheLoot(TEXT("the Void Nexus, dead before the save,"));

	for (const ECataclysmType Next : {ECataclysmType::War, ECataclysmType::Death, ECataclysmType::Demonic})
	{
		const FString Named = UEnum::GetValueAsString(Next);
		if (!TestEqual(FString::Printf(TEXT("set-up: the boss of %s is fought next"), *Named),
					   Level.Mode->BeginPracticeFight(Next, 1), FString())
			|| !TestTrue(TEXT("set-up: with the same steps"), Level.Floors->Stairs.Get() == Steps))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Another = Level.Floors->CataclysmBossNow();
		if (!TestNotNull(FString::Printf(TEXT("set-up: the boss of %s stands"), *Named), Another))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("**under the boss of %s they are not drawn**"), *Named), Steps->IsHidden());
		const float RiseUnderIt = Rise();
		TestEqual(FString::Printf(TEXT("**and its attacks are marked on the room's own floor, %s**"), *Named), RiseUnderIt,
				  0.0f, 1.0f);
		AddInfo(FString::Printf(TEXT("BOSS STEPS: under the boss of %s the floor is %.1f cm above the room's"), *Named,
								RiseUnderIt));
		ReadyThePracticeBossToDie(*Another);
		StandInTheMiddle();
		UCataclysmSkillEffects::ApplyHit(Level.Character, Another, 100000.0f);
		TestTrue(TEXT("set-up: it was killed"), UCataclysmSkillEffects::IsDead(Another));
		CheckNobodyIsTakenFromTheLoot(FString::Printf(TEXT("the boss of %s"), *Named));
		TestFalse(FString::Printf(TEXT("**once the boss of %s is dead they are drawn**"), *Named), Steps->IsHidden());
	}
	// THE CONTROL: the measurement does find the steps' top where they are solid.
	Level.Floors->Stairs->SetActorEnableCollision(true);
	const float RiseOfSolidSteps = Rise();
	TestEqual(TEXT("CONTROL: solid steps are 60 cm high in the middle"), RiseOfSolidSteps,
			  ACataclysmDungeonStairs::TierCount * ACataclysmDungeonStairs::TierRiseCm, 1.0f);
	TestTrue(TEXT("CONTROL: and are solid at the player's place"), IsSolidThere());
	AddInfo(FString::Printf(TEXT("BOSS STEPS: under the Nexus %.1f cm; made solid %.1f cm; a player against the Nexus stands "
								 "%.0f cm from the middle"),
							RiseWhileItStands, RiseOfSolidSteps, Touching));
	return true;
}

// ---------------------------------------------------------------------------
// The ways out of a practice fight
// ---------------------------------------------------------------------------

/** The boss dies and its stairs are taken: a won run, which here gives the campaign back instead of beginning the next. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeBossDiesTest,
	"Cataclysm.VoidNexus.SavingIsOnAgainAfterTheBossDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeBossDiesTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!BeginAFightFromAWalk(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
	TestFalse(TEXT("set-up: the boss seals the stairs"), Level.Floors->StairsSealedBy().IsEmpty());
	ReadyThePracticeBossToDie(*Boss);
	UCataclysmSkillEffects::ApplyHit(Level.Character, Boss, 100000.0f);
	if (!TestTrue(TEXT("set-up: the boss was killed"), UCataclysmSkillEffects::IsDead(Boss))
		|| !TestTrue(TEXT("set-up: and seals nothing"), Level.Floors->StairsSealedBy().IsEmpty()))
	{
		return false;
	}
	Level.Floors->HandleStairsTaken();

	CheckItIsGivenBack(*this, Level, *Instance, Campaign, UCataclysmCharacterSelectWidget::DungeonMap);
	CheckTheSlotsAreUntouched(*this, Campaign);
	EndTheFightsLevel(*this, Level, *Instance);
	CheckTheCampaignIsBack(*this, *Instance, Campaign, /*bWithFloors=*/true);
	return true;
}

/** The player dies and stands up again: a lost run, which here gives the campaign back, its run not lost. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticePlayerDiesTest,
	"Cataclysm.VoidNexus.SavingIsOnAgainAfterThePlayerDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticePlayerDiesTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!BeginAFightFromAWalk(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	UCataclysmSkillEffects::ReduceHealthDirectly(Level.Character, Level.Character, 1000000.0f);
	if (!TestTrue(TEXT("set-up: the player died"), UCataclysmSkillEffects::IsDead(Level.Character)))
	{
		return false;
	}
	CheckTheSlotsAreUntouched(*this, Campaign);
	Level.Character->Revive();
	TestEqual(TEXT("**the screen says that the fight is over, and not that a run was lost**"),
			  Level.Character->DeathCostNoticeAt(Level.Character->DeathCostNoticePostedAtSeconds()),
			  FString(TEXT("The practice fight is over. Nothing of it is kept.")));

	CheckItIsGivenBack(*this, Level, *Instance, Campaign, UCataclysmCharacterSelectWidget::DungeonMap);
	CheckTheSlotsAreUntouched(*this, Campaign);
	EndTheFightsLevel(*this, Level, *Instance);
	CheckTheCampaignIsBack(*this, *Instance, Campaign, /*bWithFloors=*/true);
	return true;
}

/** The fight's level is left for the front end with nothing given back, and its Continue takes the same character. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeContinueTest,
	"Cataclysm.VoidNexus.SavingIsOnAgainAfterTheFrontEndContinuesACharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeContinueTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!BeginAFightFromAWalk(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	EndTheFightsLevel(*this, Level, *Instance);
	CheckTheSlotsAreUntouched(*this, Campaign);
	TestFalse(TEXT("CONTROL: nothing was given back"), Instance->PendingCharacterId.IsValid());

	Instance->PendingCharacterId = Campaign.CharacterId; // What `UCataclysmCharacterSelectWidget::ContinueAt` hands over.
	CheckTheCampaignIsBack(*this, *Instance, Campaign, /*bWithFloors=*/true);
	return true;
}

/** The fight's level is left for the front end with nothing given back, and its New makes another character. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeNewCharacterTest,
	"Cataclysm.VoidNexus.SavingIsOnAgainAfterTheFrontEndMakesANewCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeNewCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!BeginAFightFromAWalk(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	EndTheFightsLevel(*this, Level, *Instance);

	// WHAT THE NEW CHARACTER SCREEN HANDS OVER.
	FCataclysmPendingCreation& Creation = Instance->PendingCreation;
	Creation.Name = TEXT("Made After A Fight");
	Creation.WeaponType = FName(TEXT("Greatsword"));
	Creation.DamageType = FName(TEXT("War"));
	Creation.bPending = true;
	FPracticeLevel Capital;
	if (!Capital.Open(*this, *Instance, /*bWithFloors=*/false))
	{
		return false;
	}
	TestFalse(TEXT("set-up: the character was made"), Instance->PendingCreation.bPending);
	TestTrue(TEXT("**it is another character than the campaign's**"),
			 Capital.Writer->HoldsTheCharacter().IsValid()
				 && Capital.Writer->HoldsTheCharacter() != Campaign.CharacterId);
	TestEqual(TEXT("**at level 1, not the fight's 30**"), Capital.State->GetCharacterLevel(), 1);
	int64 Gold = -1;
	TestTrue(TEXT("set-up: its gold can be read"), UCataclysmGameInstance::GoldHeldBy(Capital.World, Gold));
	TestEqual(TEXT("**with the 500 gold its lethality mode's characters share, and none of the fight's 1,000**"),
			  static_cast<int32>(Gold), 500);
	CheckSavingIsOn(*this, Capital);
	CheckTheSlotsAreUntouched(*this, Campaign);
	return true;
}

/**
 * Another run begun in memory during the fight, as `Cataclysm.EmpireBegin` begins one, and a load asked for: the first is
 * not saved, the second is refused, and the fight's end still gives the campaign back.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeAnotherRunTest,
	"Cataclysm.VoidNexus.SavingIsOnAgainAfterAnotherRunIsBegunOrALoadAskedForDuringTheFight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeAnotherRunTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!BeginAFightFromAWalk(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	const UCataclysmEmpireRun* Fought = Instance->EmpireRun.Get();
	const FCataclysmLoadReport Report =
		FCataclysmSaveLoad::CharacterAndRun(*Level.World, *Level.Character, Campaign.CharacterId);
	TestTrue(TEXT("**a load asked for during the fight is refused**"), Report.Outcome == ECataclysmLoadOutcome::Refused);
	TestTrue(TEXT("**and changes nothing**"),
			 Instance->EmpireRun.Get() == Fought && Level.State->GetCharacterLevel() == 30);

	const CataclysmTestRun::FBuiltAsWritten Built;
	const UCataclysmEmpireRun* Another = Instance->BeginEmpireRun(5, ECataclysmSurgeMode::Static, 0);
	TestTrue(TEXT("set-up: another run was begun"), Another && Another != Fought);
	TestTrue(TEXT("**the campaign is still kept**"), UCataclysmKeptCampaign::IsKeptIn(Level.World));
	TestFalse(TEXT("**and the other run is not saved**"),
			  Level.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied));

	TestTrue(TEXT("**the campaign is given back**"), UCataclysmKeptCampaign::In(Level.World)->GiveBack());
	CheckItIsGivenBack(*this, Level, *Instance, Campaign, UCataclysmCharacterSelectWidget::DungeonMap);
	CheckTheSlotsAreUntouched(*this, Campaign);
	EndTheFightsLevel(*this, Level, *Instance);
	CheckTheCampaignIsBack(*this, *Instance, Campaign, /*bWithFloors=*/true);
	return true;
}

/**
 * `Cataclysm.PracticeBoss` itself: it names what it needs when it is given no Cataclysm, no tier, a tier that does not
 * exist or a Cataclysm that does not; `end` with no fight says so; and it begins the fight it is asked for, in any case of
 * letters, which `end` then stops with the campaign given back. Prints "PRACTICE COMMAND".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPracticeCommandTest,
	"Cataclysm.VoidNexus.SavingIsOnAgainAfterTheConsoleStopsTheFightItBegan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPracticeCommandTest::RunTest(const FString&)
{
	using namespace CataclysmPracticeBossTest;

	const TStrongObjectPtr<UCataclysmGameInstance> Instance(NewObject<UCataclysmGameInstance>());
	FPracticeLevel Level;
	FPracticeCampaign Campaign;
	if (!Level.Open(*this, *Instance, /*bWithFloors=*/true, /*bAsTheWorldsOwn=*/true)
		|| !BeginTheCampaign(*this, Level, *Instance, Campaign))
	{
		return false;
	}
	const auto Say = [&Level](const TCHAR* Command) -> FString
	{
		FStringOutputDevice Output;
		IConsoleManager::Get().ProcessUserConsoleInput(Command, Output, Level.World);
		const FString& Text = Output;
		return Text;
	};
	for (const TCHAR* Command : {TEXT("Cataclysm.PracticeBoss"), TEXT("Cataclysm.PracticeBoss Void"),
								 TEXT("Cataclysm.PracticeBoss Void 0"), TEXT("Cataclysm.PracticeBoss Void 9"),
								 TEXT("Cataclysm.PracticeBoss Nothing 1")})
	{
		TestTrue(FString::Printf(TEXT("**'%s' says what it needs**"), Command),
				 Say(Command).Contains(TEXT("Name a Cataclysm and a difficulty tier from 1 to 8")));
	}
	TestTrue(TEXT("**'end' with no fight says so**"),
			 Say(TEXT("Cataclysm.PracticeBoss end")).Contains(TEXT("No practice fight is under way.")));
	IConsoleVariable* TierSet = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DifficultyTier"));
	if (TestNotNull(TEXT("set-up: the developer's tier variable"), TierSet))
	{
		TierSet->Set(3, ECVF_SetByConsole);
		TestTrue(TEXT("**a tier set by hand that would decide the fight's is named**"),
				 Say(TEXT("Cataclysm.PracticeBoss Void 1")).Contains(TEXT("Cataclysm.DifficultyTier is set to 3")));
		TierSet->Set(0, ECVF_SetByConsole);
	}
	TestEqual(TEXT("**none of them changed anything**"), PracticeHeld(Level, *Instance), Campaign.Held);
	TestTrue(TEXT("and the level still saves"), Level.Writer->IsWriting());

	const FString Begun = Say(TEXT("Cataclysm.PracticeBoss void 2"));
	Campaign.ReadTheSlots();
	const ACataclysmEnemyCharacter* Boss = Level.Floors->CataclysmBossNow();
	TestTrue(TEXT("**it begins the fight asked for**"), Begun.Contains(TEXT("The Void Cataclysm's boss at tier 2.")));
	TestTrue(TEXT("**with the Void Nexus**"), Boss && Boss->IsA<ACataclysmVoidNexusCharacter>());
	TestEqual(TEXT("**at its tier**"), Instance->EmpireRun ? Instance->EmpireRun->DifficultyTier : -1, 2);
	const FString Ended = Say(TEXT("Cataclysm.PracticeBoss end"));
	TestTrue(TEXT("**and 'end' stops it**"), Ended.Contains(TEXT("The practice fight is over.")));
	AddInfo(FString::Printf(TEXT("PRACTICE COMMAND: begun \"%s\"; ended \"%s\""), *Begun, *Ended));

	CheckItIsGivenBack(*this, Level, *Instance, Campaign, UCataclysmCharacterSelectWidget::DungeonMap);
	CheckTheSlotsAreUntouched(*this, Campaign);
	EndTheFightsLevel(*this, Level, *Instance);
	CheckTheCampaignIsBack(*this, *Instance, Campaign, /*bWithFloors=*/true);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
