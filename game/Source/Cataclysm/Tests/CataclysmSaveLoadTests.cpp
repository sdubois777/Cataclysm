// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "JsonObjectConverter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmRetaliation.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmWraithCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmExperience.h"
#include "Character/CataclysmPassivePoints.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Items/CataclysmMerchant.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmHarvestedSoul.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Dungeon/CataclysmFloorObstacle.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmRuleModel.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmDungeonModifier.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
// For `CapitalMap`, the level a walk's end travels to. Issue #2733 slice 3.
#include "Interface/CataclysmCharacterSelectWidget.h"
// For the map's lines and the Walk press the travel tests read. Issue #2733 slice 3.
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmWalkFromTheScreen.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmCapitalGameMode.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveLoad.h"
// For the run record's version 6 migration, and its fixtures. Issue #2733 slice 3.
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmDurableFile.h"
#include "Save/CataclysmSaveStorage.h"
#include "PlatformFeatures.h"
#include "SaveGameSystem.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmPlacedShapes.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"
#include "Tests/CataclysmTestRun.h"

/**
 * A character and its run, written by one world and loaded by another. Issue #753, the start-up step, ruled
 * 2026-10-30. `FCataclysmSaveLoad` is what is tested; `Cataclysm.LoadCharacter` is one line around it.
 *
 * THESE TESTS TOUCH THE DISK. Every slot they use is named by an identifier generated for the test, and deleted again
 * on every path out, after any write still in flight has finished (issue #2495).
 */
namespace CataclysmSaveLoadTest
{
	static constexpr int32 UserIndex = UCataclysmSaveWriter::UserIndex;

	/** The name the save gives the character, which nothing in play writes and the next write must keep. */
	const TCHAR* SavedName = TEXT("Load test character");

	/** Waits, briefly, for a slot to exist with no write to it in flight. The writer tests' `WaitForSlot`. */
	bool WaitForSlot(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FPlatformTime::Seconds() < GiveUpAt)
		{
			if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex)
				&& !FCataclysmSaveStorage::HasAWriteInFlight(SlotName))
			{
				return true;
			}
			FPlatformProcess::Sleep(0.01f);
		}
		return false;
	}

	/** Deletes a slot once nothing is writing it. */
	void Delete(const FString& SlotName)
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
		if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);
		}
	}

	/** A world with a game instance, a possessed player, and a save writer writing a run of its own. */
	struct FLoadScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmSaveWriter* Writer = nullptr;

		bool IsUsable() const
		{
			return World && Instance && State && Character && Character->GetAbilitySystemComponent() && Writer;
		}
	};

	/**
	 * The scene, as the game makes it at Play: the game mode begins a run with two identifiers of its own on the
	 * sandbox's floor 1 (`ACataclysmGameMode::BeginSavingThisRun`), which a load then replaces.
	 */
	FLoadScene MakeScene()
	{
		FLoadScene Out;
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
		}

		Out.Writer = UCataclysmSaveWriter::In(Out.World);
		if (Out.Writer)
		{
			Out.Writer->BeginRun(FGuid::NewGuid(), FGuid::NewGuid(), FName(TEXT("Sandbox")), 1);
		}
		return Out;
	}

	void SetHealth(ACataclysmPlayerCharacter& Character, float Health)
	{
		if (UAbilitySystemComponent* AbilitySystem = Character.GetAbilitySystemComponent())
		{
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
	}

	float HealthOf(const ACataclysmPlayerCharacter& Character)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(&Character);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	/** Every value the test saves, as the scene now holds it. */
	FString Held(const FLoadScene& Scene)
	{
		const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
		float Defence = 0.0f;
		if (Run && Run->Map)
		{
			for (const FCataclysmCity& City : Run->Map->Cities)
			{
				Defence += City.Defence;
			}
		}
		const FVector At = Scene.Character->GetActorLocation();
		return FString::Printf(TEXT("level %d exp %lld lifetime kills %d run kills %d health %.1f at %.0f %.0f %.0f "
									"| day %d defence %.1f"),
							   Scene.State->GetCharacterLevel(), Scene.State->GetExperienceIntoLevel(),
							   Scene.State->GetLifetimeKills(), Scene.State->GetRunKills(), HealthOf(*Scene.Character),
							   At.X, At.Y, At.Z, Run ? Run->Day() : -1, Defence);
	}

	/** What a saved world left behind: its identifiers, and the values it held. */
	struct FSaved
	{
		FGuid RunId;
		FGuid CharacterId;
		FString Held;

		FString RunSlot() const { return UCataclysmSavePartition::RunSlotName(RunId); }
		FString CharacterSlot() const { return UCataclysmSavePartition::CharacterSlotName(CharacterId); }
		void Forget() const
		{
			Delete(RunSlot());
			Delete(CharacterSlot());
		}
	};

	/** Reads a record out of a slot, or null. */
	template <typename TRecord>
	TRecord* Read(const FString& SlotName)
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
		FString Message;
		return Cast<TRecord>(FCataclysmSaveStorage::ReadFromSlot(SlotName, UserIndex, TRecord::StaticClass(),
																	GetTransientPackage(), Result, Message));
	}

	/**
	 * Plays a character in a world of its own and saves it, through the writer, with the death trigger, which writes
	 * both records before it returns. Then gives the saved character record a name, which nothing in play writes.
	 *
	 * @param bDies  kill the character instead, so `HandleDeath` writes it at no health.
	 */
	bool SaveACharacter(FAutomationTestBase& Test, bool bDies, FSaved& Out)
	{
		FLoadScene Scene = MakeScene();
		if (!Test.TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Out.RunId = FGuid::NewGuid();
		Out.CharacterId = FGuid::NewGuid();
		Scene.Writer->BeginRun(Out.RunId, Out.CharacterId, FName(TEXT("Sandbox")), 1);

		if (!bDies)
		{
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
			UCataclysmEmpireRun* Run = Scene.Instance->BeginEmpireRun(7);
			if (!Test.TestNotNull(TEXT("set-up: an empire run was begun"), Run))
			{
				return false;
			}
			Run->AdvanceDays(12);
		}

		Scene.State->SetLevelAndExperience(9, 77);
		Scene.State->SetLifetimeKills(40);
		Scene.State->NoteKill();
		Scene.State->NoteKill();
		Scene.State->NoteKill();
		Scene.Character->SetActorLocation(FVector(250.0f, -125.0f, 90.0f));
		SetHealth(*Scene.Character, 37.0f);

		if (bDies)
		{
			UCataclysmSkillEffects::ReduceHealthDirectly(Scene.Character, Scene.Character, 1000000.0f);
			if (!Test.TestTrue(TEXT("set-up: the character died, which wrote the save"),
							   UCataclysmSkillEffects::IsDead(Scene.Character)))
			{
				return false;
			}
		}
		else
		{
			Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		}
		Out.Held = Held(Scene);

		UCataclysmCharacterSave* Saved = Read<UCataclysmCharacterSave>(Out.CharacterSlot());
		if (!Test.TestNotNull(TEXT("set-up: the character record was written"), Saved)
			|| !Test.TestNotNull(TEXT("set-up: the run record was written"), Read<UCataclysmRunSave>(Out.RunSlot())))
		{
			return false;
		}
		Saved->CharacterName = SavedName;
		FString Error;
		return Test.TestTrue(TEXT("set-up: the named character record was written back"),
							 FCataclysmSaveStorage::WriteToSlot(Saved, Out.CharacterSlot(), UserIndex, Error));
	}

	/** Reads the character record, changes it, and writes it back. */
	bool RewriteCharacter(FAutomationTestBase& Test, const FSaved& Saved, TFunctionRef<void(UCataclysmCharacterSave&)> Change)
	{
		UCataclysmCharacterSave* Record = Read<UCataclysmCharacterSave>(Saved.CharacterSlot());
		if (!Test.TestNotNull(TEXT("set-up: the character record reads"), Record))
		{
			return false;
		}
		Change(*Record);
		FString Error;
		return Test.TestTrue(TEXT("set-up: the changed character record was written"),
							 FCataclysmSaveStorage::WriteToSlot(Record, Saved.CharacterSlot(), UserIndex, Error));
	}

	/** Writes raw text to a slot. */
	bool WriteText(FAutomationTestBase& Test, const FString& SlotName, const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
		return Test.TestTrue(TEXT("set-up: the text was written to its slot"),
							 UGameplayStatics::SaveDataToSlot(Bytes, SlotName, UserIndex));
	}

	/** The first Outpost of the map that has not fallen, or `INDEX_NONE`. */
	int32 AnOutpostOf(const UCataclysmEmpireRun& Run)
	{
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen)
			{
				return City.CityId;
			}
		}
		return INDEX_NONE;
	}

	/** Puts one ordinary dungeon on a city by hand, with its timer: `CataclysmDungeonCostsDaysTests.cpp`'s way. */
	int32 PlaceByHand(UCataclysmEmpireRun& Run, int32 CityId)
	{
		const FCataclysmCity* City = Run.Map->Find(CityId);
		if (City == nullptr || Run.Clock == nullptr)
		{
			return INDEX_NONE;
		}

		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.CityId = CityId;
		Dungeon.CityTier = City->Tier;
		Dungeon.Floors = 20;
		Dungeon.ResolveDays = 100.0f;
		Dungeon.SpawnedDay = Run.Day();

		Run.NextDungeonId = Dungeon.DungeonId + 1;
		Run.Dungeons.Add(Dungeon);
		if (!Run.Clock->AddDungeon(Dungeon.DungeonId, Dungeon.Floors)
			|| !Run.Clock->SetResolveDays(Dungeon.DungeonId, 100.0f))
		{
			return INDEX_NONE;
		}
		return Dungeon.DungeonId;
	}
}

// ---------------------------------------------------------------------------
// The round trip
// ---------------------------------------------------------------------------

/**
 * A character and its run come back from their slots into another world, and the writing goes on into the same slots.
 *
 * THE CONTROL is the loading world before the load: it must differ from what was saved in every value compared, or a
 * load that did nothing would match. THE NAME is what the writer's adoption of the loaded record is for: nothing in
 * play writes it, so a writer starting from a fresh record would write it as empty at its next write.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRoundTripTest,
	"Cataclysm.SaveLoad.ACharacterAndItsRunComeBackFromTheirSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRoundTripTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FString Before = Held(Scene);
	TestTrue(TEXT("CONTROL: before the load the loading world holds other values"), Before != Saved.Held);

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																			 Saved.CharacterId);
	const FString After = Held(Scene);
	const bool bSameSlots = Scene.Writer->RunSlotName() == Saved.RunSlot()
		&& Scene.Writer->CharacterSlotName() == Saved.CharacterSlot();

	// THE NEXT WRITE, with the trigger that writes both records before it returns.
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	const UCataclysmCharacterSave* Written = Read<UCataclysmCharacterSave>(Saved.CharacterSlot());
	const bool bNameKept = Written && Written->CharacterName == SavedName;
	const bool bRunKept = Written && Written->CurrentRunId == Saved.RunId;

	AddInfo(FString::Printf(TEXT("LOAD ROUND TRIP: %s (%s); held values %s; %s; name %s; run id %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							After == Saved.Held ? TEXT("match") : TEXT("DIFFER"),
							bSameSlots ? TEXT("the same slots") : TEXT("OTHER slots"),
							bNameKept ? TEXT("kept") : TEXT("LOST"), bRunKept ? TEXT("kept") : TEXT("LOST")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("every value saved came back"), After, Saved.Held);
	TestTrue(TEXT("the writer goes on into the slots the load came from"), bSameSlots);
	TestTrue(TEXT("the next write keeps the name, which nothing in play writes"), bNameKept);
	TestTrue(TEXT("and still names the run"), bRunKept);
	return true;
}

/**
 * A character's name and partition, set as the creator will set them, are written by the save, come back with a load, and
 * are written again by the next save. Until this nothing in play wrote either, so every record held an empty name and the
 * default mode, and the character select screen would have had nothing to list. Issue #753, select-screen step 1, ruled
 * 2026-10-31. Prints "LOAD IDENTITY".
 *
 * THE CONTROL is the loading character before the load: it has no name or partition set.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadIdentityTest,
	"Cataclysm.SaveLoad.ACharactersNameAndModeComeBackFromALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadIdentityTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FString Name = TEXT("Vesper of the Ash");
	FCataclysmCharacterPartition Chosen;
	Chosen.Lethality = ECataclysmLethality::Hardcore;
	Chosen.Population = ECataclysmPopulation::Online;
	Chosen.bSoloSelfFound = true;
	auto Same = [&Chosen](const FCataclysmCharacterPartition& One)
	{
		return One.Lethality == Chosen.Lethality && One.Population == Chosen.Population
			&& One.bSoloSelfFound == Chosen.bSoloSelfFound;
	};
	auto Text = [](const FCataclysmCharacterPartition& One)
	{
		return FString::Printf(TEXT("lethality %d, population %d, %s"), static_cast<int32>(One.Lethality),
							   static_cast<int32>(One.Population), One.bSoloSelfFound ? TEXT("Solo Self-Found") : TEXT("shared"));
	};

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString WrittenName;
	FCataclysmCharacterPartition WrittenPartition;
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(TEXT("Sandbox")), 1);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
		if (!TestNotNull(TEXT("set-up: an empire run was begun"), Scene.Instance->BeginEmpireRun(7)))
		{
			return false;
		}

		// AS THE CREATOR WILL SET THEM, and the save written with the trigger that writes both records before it returns.
		Scene.State->SetIdentity(Name, Chosen);
		Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		const UCataclysmCharacterSave* Written = Read<UCataclysmCharacterSave>(Saved.CharacterSlot());
		if (!TestNotNull(TEXT("set-up: the character record was written"), Written))
		{
			return false;
		}
		WrittenName = Written->CharacterName;
		WrittenPartition = Written->Partition;
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const bool bHadBefore = Scene.State->HasIdentity();
	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																			 Saved.CharacterId);
	const FString NameAfter = Scene.State->GetCharacterName();
	const FCataclysmCharacterPartition PartitionAfter = Scene.State->GetPartition();

	// THE NEXT WRITE, from the loaded character.
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	const UCataclysmCharacterSave* Rewritten = Read<UCataclysmCharacterSave>(Saved.CharacterSlot());
	const bool bRewritten = Rewritten && Rewritten->CharacterName == Name && Same(Rewritten->Partition);

	AddInfo(FString::Printf(TEXT("LOAD IDENTITY: written '%s' (%s); %s (%s); %s before the load, '%s' (%s) after it; the "
								 "next write %s"),
							*WrittenName, *Text(WrittenPartition), FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bHadBefore ? TEXT("SET") : TEXT("none set"), *NameAfter, *Text(PartitionAfter),
							bRewritten ? TEXT("keeps both") : TEXT("DOES NOT KEEP BOTH")));

	TestEqual(TEXT("the save wrote the name"), WrittenName, Name);
	TestTrue(TEXT("the save wrote the partition"), Same(WrittenPartition));
	TestFalse(TEXT("CONTROL: the loading character had none set before the load"), bHadBefore);
	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the load put the name back"), NameAfter, Name);
	TestTrue(TEXT("the load put the partition back"), Same(PartitionAfter));
	TestTrue(TEXT("and the next write keeps both"), bRewritten);
	return true;
}

// ---------------------------------------------------------------------------
// A run that cannot be read
// ---------------------------------------------------------------------------

/**
 * A run that cannot be read begins a new one and says so; a run written by a newer build, or saved inside an empire
 * dungeon, refuses the whole load and changes nothing. #753's acceptance criteria, and the rulings of 2026-10-30.
 *
 * "CHANGES NOTHING" IS MEASURED on the character's level and on which run the game holds, against a run begun before
 * each refused load. A NEW RUN IS MEASURED by the character coming back and the game holding a run on day 0.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadUnreadableRunTest,
	"Cataclysm.SaveLoad.ARunThatCannotBeReadStartsANewOneAndSaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadUnreadableRunTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	const FGuid EmptyRun = FGuid::NewGuid();
	const FGuid TextRun = FGuid::NewGuid();
	const FGuid NewerRun = FGuid::NewGuid();
	ON_SCOPE_EXIT
	{
		Saved.Forget();
		Delete(UCataclysmSavePartition::RunSlotName(TextRun));
		Delete(UCataclysmSavePartition::RunSlotName(NewerRun));
	};
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}

	TArray<FString> Lines;

	/** One load into a fresh world. Answers the outcome, and whether the character and the game's run are unchanged. */
	auto LoadOnce = [this, &Lines](const TCHAR* Case, const FGuid& CharacterId, ECataclysmLoadOutcome Expected,
										   const TCHAR* Says)
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(FString::Printf(TEXT("%s: set-up: the loading world was built"), Case), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten3; // Issue #2928: the Cataclysms this run faces are named.
		const UCataclysmEmpireRun* RunBefore = Scene.Instance->BeginEmpireRun(5);
		const int32 LevelBefore = Scene.State->GetCharacterLevel();

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																				 CharacterId);
		Lines.Add(FString::Printf(TEXT("%s: %s (%s)"), Case, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why));

		TestEqual(FString::Printf(TEXT("%s: the outcome"), Case), static_cast<int32>(Report.Outcome),
				  static_cast<int32>(Expected));
		TestTrue(FString::Printf(TEXT("%s: the report says '%s'"), Case, Says), Report.Why.Contains(Says));

		if (Expected == ECataclysmLoadOutcome::Refused)
		{
			TestEqual(FString::Printf(TEXT("%s: the character is unchanged"), Case),
					  Scene.State->GetCharacterLevel(), LevelBefore);
			TestTrue(FString::Printf(TEXT("%s: the game holds the run it held"), Case),
					 Scene.Instance->EmpireRun.Get() == RunBefore);
		}
		else
		{
			TestEqual(FString::Printf(TEXT("%s: the character came back"), Case), Scene.State->GetCharacterLevel(), 9);
			const UCataclysmEmpireRun* Now = Scene.Instance->EmpireRun.Get();
			TestTrue(FString::Printf(TEXT("%s: the game holds a new run on day 0"), Case),
					 Now != nullptr && Now != RunBefore && Now->Day() == 0);
		}
	};

	LoadOnce(TEXT("no character record"), FGuid::NewGuid(), ECataclysmLoadOutcome::Refused, TEXT("could not be read"));

	if (RewriteCharacter(*this, Saved, [](UCataclysmCharacterSave& Record) { Record.CurrentRunId.Invalidate(); }))
	{
		LoadOnce(TEXT("no run named"), Saved.CharacterId, ECataclysmLoadOutcome::LoadedWithANewRun,
				 TEXT("names no run"));
	}

	if (RewriteCharacter(*this, Saved, [&EmptyRun](UCataclysmCharacterSave& Record) { Record.CurrentRunId = EmptyRun; }))
	{
		LoadOnce(TEXT("an empty run slot"), Saved.CharacterId, ECataclysmLoadOutcome::LoadedWithANewRun,
				 TEXT("there is no run record"));
	}

	if (WriteText(*this, UCataclysmSavePartition::RunSlotName(TextRun), TEXT("this is not a save"))
		&& RewriteCharacter(*this, Saved, [&TextRun](UCataclysmCharacterSave& Record) { Record.CurrentRunId = TextRun; }))
	{
		LoadOnce(TEXT("a run slot that is not JSON"), Saved.CharacterId, ECataclysmLoadOutcome::LoadedWithANewRun,
				 TEXT("could not be read"));
	}

	if (WriteText(*this, UCataclysmSavePartition::RunSlotName(NewerRun),
				  FString::Printf(TEXT("{\"SchemaVersion\": 99, \"RunId\": \"%s\"}"),
								  *NewerRun.ToString(EGuidFormats::Digits)))
		&& RewriteCharacter(*this, Saved, [&NewerRun](UCataclysmCharacterSave& Record) { Record.CurrentRunId = NewerRun; }))
	{
		LoadOnce(TEXT("a run written by a newer build"), Saved.CharacterId, ECataclysmLoadOutcome::Refused,
				 TEXT("newer build"));
	}

	// INSIDE AN EMPIRE DUNGEON: the real run record, with the dungeon it was saved in set.
	UCataclysmRunSave* Inside = Read<UCataclysmRunSave>(Saved.RunSlot());
	FString Error;
	if (TestNotNull(TEXT("set-up: the run record reads"), Inside))
	{
		Inside->CurrentDungeonId = 3;
		if (TestTrue(TEXT("set-up: the run record was written inside a dungeon"),
					 FCataclysmSaveStorage::WriteToSlot(Inside, Saved.RunSlot(), UserIndex, Error))
			&& RewriteCharacter(*this, Saved, [&Saved](UCataclysmCharacterSave& Record) { Record.CurrentRunId = Saved.RunId; }))
		{
			LoadOnce(TEXT("a run saved inside an empire dungeon"), Saved.CharacterId, ECataclysmLoadOutcome::Refused,
					 TEXT("inside empire dungeon 3"));
		}
	}

	AddInfo(FString::Printf(TEXT("LOAD REFUSALS: %s"), *FString::Join(Lines, TEXT("; "))));
	return true;
}

// ---------------------------------------------------------------------------
// A character saved dead
// ---------------------------------------------------------------------------

/**
 * A character saved where it fell is loaded dead, and the death runs again from the load: ruled 2026-10-29, "Restore
 * it as saved, where it fell, so the death path runs on load".
 *
 * THE DEATH IS THE GAME'S OWN, NOT THE LOADER'S. Writing no health reaches `PostAttributeBaseChange`, which calls
 * `HandleDeath`; the death's own write then goes to the loaded slots. Standing back up raises the write that says the
 * death was paid for. THE CONTROL is the loading character before the load, alive.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDeadTest,
	"Cataclysm.SaveLoad.ACharacterSavedDeadIsLoadedDead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDeadTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveACharacter(*this, /*bDies=*/true, Saved))
	{
		return false;
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	TestFalse(TEXT("CONTROL: before the load the character is alive"), UCataclysmSkillEffects::IsDead(Scene.Character));

	// THE SLOTS THE LOADING WORLD BEGAN WITH, which nothing may write. Until 2026-10-30 the death the load ran was
	// written there, before the writer was told the loaded run. Deleted on the way out either way.
	const FString BeganRunSlot = Scene.Writer->RunSlotName();
	const FString BeganCharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT
	{
		Delete(BeganRunSlot);
		Delete(BeganCharacterSlot);
	};

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																			 Saved.CharacterId);
	const bool bDeadAfterTheLoad = UCataclysmSkillEffects::IsDead(Scene.Character);
	const ECataclysmSaveTrigger AfterTheLoad = Scene.Writer->LastTrigger();
	const int32 Synchronous = Scene.Writer->SynchronousWrites();
	const bool bSameSlots = Scene.Writer->RunSlotName() == Saved.RunSlot();
	const bool bNothingWhereTheWorldBegan = !UGameplayStatics::DoesSaveGameExist(BeganRunSlot, UserIndex)
		&& !UGameplayStatics::DoesSaveGameExist(BeganCharacterSlot, UserIndex);

	Scene.Character->Revive();
	const bool bStandingAfterRevive = !UCataclysmSkillEffects::IsDead(Scene.Character);
	const ECataclysmSaveTrigger AfterRevive = Scene.Writer->LastTrigger();
	WaitForSlot(Saved.RunSlot());

	AddInfo(FString::Printf(TEXT("LOAD DEAD: %s (%s); %s after the load, last trigger '%s', %d synchronous writes, "
								 "%s in the slots the world began with; %s after standing up, last trigger '%s'"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bDeadAfterTheLoad ? TEXT("dead") : TEXT("ALIVE"),
							UCataclysmSaveTriggers::NameOf(AfterTheLoad), Synchronous,
							bNothingWhereTheWorldBegan ? TEXT("nothing") : TEXT("A WRITE"),
							bStandingAfterRevive ? TEXT("standing") : TEXT("STILL DEAD"),
							UCataclysmSaveTriggers::NameOf(AfterRevive)));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the character is dead after the load"), bDeadAfterTheLoad);
	TestEqual(TEXT("its death raised the death's own write"),
			  static_cast<int32>(AfterTheLoad), static_cast<int32>(ECataclysmSaveTrigger::CharacterDied));
	TestTrue(TEXT("which was written before the load returned"), Synchronous > 0);
	TestTrue(TEXT("the writer now names the slots the load came from"), bSameSlots);
	TestTrue(TEXT("and nothing was written to the slots the loading world began with"), bNothingWhereTheWorldBegan);
	TestTrue(TEXT("it stands back up"), bStandingAfterRevive);
	TestEqual(TEXT("and standing up raised the write that says the death was paid for"),
			  static_cast<int32>(AfterRevive), static_cast<int32>(ECataclysmSaveTrigger::DeathProcessed));
	return true;
}

// ---------------------------------------------------------------------------
// Processing a death writes the save
// ---------------------------------------------------------------------------

/**
 * After a death in an empire dungeon is paid for, the run record on disk holds it paid: the days charged and the
 * character standing. Without this write the record held the unpaid death until the clock wrote, and a crash in that
 * gap would charge it twice on load. Ruled 2026-10-30.
 *
 * THE KILL AND THE STANDING UP ARE IN ONE FRAME HERE, because a test world is never ticked, which also covers a
 * processing write in a frame another write already took: the run record is otherwise written at most once a frame.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDeathProcessedTest,
	"Cataclysm.SaveLoad.ProcessingADeathWritesTheSaveAfterThePenalty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDeathProcessedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE RUN, ON THE GAME INSTANCE, so the dungeon and the writer both find it. Nothing standing on it, as the death
	// tests' scene has it.
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten4; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* Run = Scene.Instance->BeginEmpireRun(1, ECataclysmSurgeMode::Static, 0);
	if (!TestTrue(TEXT("set-up: a run was begun"), Run && Run->Map && Run->Clock))
	{
		return false;
	}
	Run->AdvanceDay();
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();

	ACataclysmDungeonGameMode* Mode = Scene.World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
	{
		return false;
	}
	Mode->StartPlay();

	// THE TEST'S OWN SLOTS BEFORE THE DUNGEON IS ENTERED, so the floor change entering it raises writes into slots
	// this test deletes rather than into the ones `StartPlay` named.
	FSaved Ids;
	Ids.RunId = FGuid::NewGuid();
	Ids.CharacterId = FGuid::NewGuid();
	ON_SCOPE_EXIT { Ids.Forget(); };
	Scene.Writer->BeginRun(Ids.RunId, Ids.CharacterId, Scene.Writer->HoldsTheDungeon(), Scene.Writer->HoldsTheFloor());

	const int32 DungeonId = PlaceByHand(*Run, AnOutpostOf(*Run));
	if (!TestTrue(TEXT("set-up: a dungeon was placed on an Outpost"), DungeonId != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(DungeonId)))
	{
		return false;
	}
	Mode->ClearFloorEnemies();
	Mode->PlaceAtEntrance(Scene.Character);

	const int32 DayInside = Run->Day() + Run->DaysOwed();
	UCataclysmSkillEffects::ReduceHealthDirectly(Scene.Character, Scene.Character, 1000000.0f);
	if (!TestTrue(TEXT("set-up: the character died"), UCataclysmSkillEffects::IsDead(Scene.Character)))
	{
		return false;
	}
	Scene.Character->Revive();
	if (!TestFalse(TEXT("set-up: the character stood back up"), UCataclysmSkillEffects::IsDead(Scene.Character)))
	{
		return false;
	}
	const ECataclysmSaveTrigger Last = Scene.Writer->LastTrigger();

	if (!TestTrue(TEXT("set-up: the run record reached the disk"), WaitForSlot(Ids.RunSlot())))
	{
		return false;
	}
	const UCataclysmRunSave* Written = Read<UCataclysmRunSave>(Ids.RunSlot());
	if (!TestNotNull(TEXT("set-up: the run record reads"), Written))
	{
		return false;
	}
	float WrittenHealth = -1.0f;
	for (const FCataclysmSavedCharacterPlacement& Placement : Written->Floor.Characters)
	{
		if (Placement.CharacterId == Ids.CharacterId)
		{
			WrittenHealth = Placement.Health;
		}
	}

	AddInfo(FString::Printf(TEXT("DEATH PROCESSED: entered on day %d, the death charged %d days, the record holds day "
								 "%d and health %.0f; the last trigger was '%s'"),
							DayInside, Run->DeathDayCost(), Written->Day, WrittenHealth,
							UCataclysmSaveTriggers::NameOf(Last)));

	// THE PAID DEATH IS WRITTEN AND THEN THE CHARACTER GOES BACK TO THE CAPITAL, since issue #2733 slice 3: the
	// death ends the walk, so the hand-over is the last write. Until then this asserted the paid death's write was the
	// last trigger; changed by the coordinating session's ruling of 2026-11-18, as the dungeon-death load test was.
	TestEqual(TEXT("the hand-over to the capital was the last write, after the one that says the death was paid for"),
			  static_cast<int32>(Last), static_cast<int32>(ECataclysmSaveTrigger::LeavingTheLevel));
	TestEqual(TEXT("and the character travels to the capital"), Mode->TravelRequested(),
			  FString(UCataclysmCharacterSelectWidget::CapitalMap));
	TestEqual(TEXT("the record holds the day after the death's days"), Written->Day, DayInside + Run->DeathDayCost());
	TestTrue(TEXT("and the character standing"), WrittenHealth > 0.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Inside an empire dungeon
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** A loading or saving world with a dungeon game mode that has begun play, as `L_Dungeon` has. */
	struct FDungeonScene
	{
		FLoadScene Base;
		ACataclysmDungeonGameMode* Mode = nullptr;

		bool IsUsable() const { return Base.IsUsable() && Mode; }
	};

	FDungeonScene MakeDungeonScene()
	{
		FDungeonScene Out;
		Out.Base = MakeScene();
		if (Out.Base.World)
		{
			Out.Mode = Out.Base.World->SpawnActor<ACataclysmDungeonGameMode>();
			if (Out.Mode)
			{
				Out.Mode->StartPlay();
			}
		}
		return Out;
	}

	/** What a world saved inside a dungeon left behind, beside its identifiers. */
	struct FSavedInADungeon : FSaved
	{
		int32 DungeonId = INDEX_NONE;
		int32 Floor = 0;
		int32 PlanSeed = 0;
		int32 CreaturesSaved = 0;
		float HurtHealth = -1.0f;
		int32 Day = 0;
		float PartialDay = 0.0f;
		int32 DaysOwed = 0;

		/** The floor's standing creatures no rule raised, and how many dealt the sender's damage type, when saved. */
		int32 StandingWhenSaved = 0;
		int32 StandingOfTheSender = 0;
	};

	float HealthOfActor(const AActor& Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(&Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	/** The character's place, health and potions, which the placement holds. */
	FString PlacementHeld(const FLoadScene& Scene)
	{
		const UCataclysmAbilitySystemComponent* Holder = Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Scene.Character));
		const FVector At = Scene.Character->GetActorLocation();
		return FString::Printf(TEXT("health %.1f at %.0f %.0f %.0f potions %.0f %.0f %.0f %.0f drunk %d"),
							   HealthOf(*Scene.Character), At.X, At.Y, At.Z,
							   Holder ? Holder->GetPotionCharges(0) : -1.0f, Holder ? Holder->GetPotionCharges(1) : -1.0f,
							   Holder ? Holder->GetPotionCharges(2) : -1.0f, Holder ? Holder->GetPotionCharges(3) : -1.0f,
							   Holder ? Holder->GetPotionsDrunk() : -1);
	}

	/** The creatures of the dungeon's list that no rule raised, standing. */
	TArray<ACataclysmEnemyCharacter*> UnruledStanding(const ACataclysmDungeonGameMode& Mode)
	{
		TArray<ACataclysmEnemyCharacter*> Out;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy) && !Enemy->bRaisedByARule && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				Out.Add(Enemy.Get());
			}
		}
		return Out;
	}

	/**
	 * Walks a dungeon placed by hand down to a floor, in a world of its own, and saves there through the writer: with
	 * the death trigger, which writes both records before it returns, or by killing the character, which writes it at
	 * no health. One creature is hurt, the potions are spent below full, and the character is moved and hurt first.
	 *
	 * @param bWithTheGuide  the dungeon carries Demonic Guide, whose guide is a creature the floor's rule raises
	 * @param Sender         which Cataclysm sent the dungeon; nobody unless told, as `PlaceByHand` leaves it. Slice B3.
	 * @param BeforeTheSave  run on the saving world just before the save is written, or nothing. False stops the save.
	 */
	bool SaveInADungeon(FAutomationTestBase& Test, bool bDies, bool bWithTheGuide, int32 Floor, FSavedInADungeon& Out,
						ECataclysmType Sender = ECataclysmType::None,
						TFunction<bool(FDungeonScene&)> BeforeTheSave = nullptr)
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// THE TEST'S OWN SLOTS BEFORE THE DUNGEON IS ENTERED, so the floor changes write where this test deletes.
		Out.RunId = FGuid::NewGuid();
		Out.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Out.RunId, Out.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);

		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten5; // Issue #2928: the Cataclysms this run faces are named.
		UCataclysmEmpireRun* Run = Scene.Base.Instance->BeginEmpireRun(1, ECataclysmSurgeMode::Static, 0);
		if (!Test.TestTrue(TEXT("set-up: an empire run was begun"), Run && Run->Map && Run->Clock))
		{
			return false;
		}
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();

		Out.DungeonId = PlaceByHand(*Run, AnOutpostOf(*Run));
		if (!Test.TestTrue(TEXT("set-up: a dungeon was placed on an Outpost"), Out.DungeonId != INDEX_NONE))
		{
			return false;
		}
		if (bWithTheGuide)
		{
			for (FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				if (Dungeon.DungeonId == Out.DungeonId)
				{
					Dungeon.Modifiers = {FName(UCataclysmDungeonModifierEffects::DemonicGuideKey)};
				}
			}
		}
		// AND WHO SENT IT, which every creature it places takes. Slice B3, 2026-11-25.
		for (FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			if (Dungeon.DungeonId == Out.DungeonId)
			{
				Dungeon.Cataclysm = Sender;
			}
		}
		if (!Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(Out.DungeonId))
			|| !Test.TestTrue(TEXT("set-up: the walk reached the floor"), Scene.Mode->GoToFloor(Floor))
			|| !Test.TestNotNull(TEXT("set-up: the floor was built"), Scene.Mode->CurrentFloor.Get()))
		{
			return false;
		}
		if (bWithTheGuide
			&& !Test.TestNotNull(TEXT("set-up: the guide stands on the floor"), Scene.Mode->DemonicGuideOnTheFloor()))
		{
			return false;
		}
		Out.Floor = Floor;
		Out.PlanSeed = Scene.Mode->CurrentFloor->GetPlan().Seed;

		const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
		if (!Test.TestTrue(TEXT("set-up: the floor has a creature to hurt"), Standing.Num() > 0))
		{
			return false;
		}
		Out.StandingWhenSaved = Standing.Num();
		const FName SendersType = FCataclysmDungeonFloorRules::CreatureDamageTypeFor(Sender);
		for (const ACataclysmEnemyCharacter* Creature : Standing)
		{
			Out.StandingOfTheSender += (!SendersType.IsNone() && Creature->DamageType == SendersType) ? 1 : 0;
		}
		if (UAbilitySystemComponent* Hurt = UCataclysmTargeting::AbilitySystemOf(Standing[0]))
		{
			Hurt->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 41.0f);
		}
		Out.HurtHealth = HealthOfActor(*Standing[0]);

		if (UCataclysmAbilitySystemComponent* Holder = Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Scene.Base.Character)))
		{
			Holder->SetPotionCharges(0, 25.0f);
			Holder->SetPotionCharges(1, 15.0f);
			Holder->SetPotionCharges(2, 5.0f);
			Holder->SetPotionCharges(3, 0.0f);
			Holder->SetPotionsDrunk(2);
		}
		Scene.Base.Character->SetActorLocation(Scene.Base.Character->GetActorLocation() + FVector(120.0f, 60.0f, 0.0f));
		SetHealth(*Scene.Base.Character, 37.0f);
		Out.Held = PlacementHeld(Scene.Base);

		if (BeforeTheSave && !BeforeTheSave(Scene))
		{
			return false;
		}

		if (bDies)
		{
			UCataclysmSkillEffects::ReduceHealthDirectly(Scene.Base.Character, Scene.Base.Character, 1000000.0f);
			if (!Test.TestTrue(TEXT("set-up: the character died, which wrote the save"),
							   UCataclysmSkillEffects::IsDead(Scene.Base.Character)))
			{
				return false;
			}
		}
		else
		{
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		}

		WaitForSlot(Out.RunSlot());
		const UCataclysmRunSave* Written = Read<UCataclysmRunSave>(Out.RunSlot());
		if (!Test.TestNotNull(TEXT("set-up: the run record was written"), Written)
			|| !Test.TestEqual(TEXT("set-up: the run record says it was saved inside the dungeon"),
							   Written->CurrentDungeonId, Out.DungeonId))
		{
			return false;
		}
		Out.CreaturesSaved = Written->Floor.Creatures.Num();
		Out.Day = Written->Day;
		Out.PartialDay = Written->PartialDay;
		Out.DaysOwed = Written->DaysOwed;
		return Test.TestNotNull(TEXT("set-up: the character record was written"),
								Read<UCataclysmCharacterSave>(Out.CharacterSlot()));
	}
}

/**
 * A character saved on a dungeon's third floor comes back on that floor of that dungeon: entered again, with the same
 * layout, its creatures back with their health, the guide the floor's rule raises still standing, its potions as
 * saved, and no day charged by the load. Issue #753, the dungeon step, ruled 2026-10-30.
 *
 * THE CONTROL is the loading dungeon before the load, walking nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDungeonTest,
	"Cataclysm.SaveLoad.ACharacterSavedInADungeonComesBackOnItsFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDungeonTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/true, /*Floor=*/3, Saved))
	{
		return false;
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	TestEqual(TEXT("CONTROL: before the load the dungeon is walking nothing"), Scene.Mode->EmpireDungeonId,
			  static_cast<int32>(INDEX_NONE));

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);

	const UCataclysmEmpireRun* Run = Scene.Base.Instance->EmpireRun.Get();
	const int32 Seed = Scene.Mode->CurrentFloor ? Scene.Mode->CurrentFloor->GetPlan().Seed : 0;
	const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
	bool bHurtOneBack = false;
	for (const ACataclysmEnemyCharacter* Creature : Standing)
	{
		bHurtOneBack |= FMath::IsNearlyEqual(HealthOfActor(*Creature), Saved.HurtHealth, 0.5f);
	}
	const bool bGuideStanding = IsValid(Scene.Mode->DemonicGuideOnTheFloor());
	const int32 Day = Run ? Run->Day() : -1;
	const float PartialDay = Run && Run->Clock ? Run->Clock->PartialDay : -1.0f;
	const int32 DaysOwed = Run ? Run->DaysOwed() : -1;
	const FString Held = PlacementHeld(Scene.Base);

	AddInfo(FString::Printf(TEXT("LOAD DUNGEON: %s (%s); dungeon %d floor %d (saved %d floor %d); seed %s; %d of %d "
								 "creatures standing, the hurt one %s; the guide %s; day %d part %.3f owed %d (saved %d "
								 "%.3f %d); placement %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Scene.Mode->EmpireDungeonId,
							Scene.Mode->FloorNumber, Saved.DungeonId, Saved.Floor,
							Seed == Saved.PlanSeed ? TEXT("the same") : TEXT("DIFFERS"), Standing.Num(),
							Saved.CreaturesSaved, bHurtOneBack ? TEXT("back") : TEXT("NOT BACK"),
							bGuideStanding ? TEXT("standing") : TEXT("GONE"), Day, PartialDay, DaysOwed, Saved.Day,
							Saved.PartialDay, Saved.DaysOwed, Held == Saved.Held ? TEXT("matches") : TEXT("DIFFERS")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the dungeon it was saved in is the one being walked"), Scene.Mode->EmpireDungeonId, Saved.DungeonId);
	TestEqual(TEXT("on the floor it was saved on"), Scene.Mode->FloorNumber, Saved.Floor);
	TestEqual(TEXT("built from the same seed"), Seed, Saved.PlanSeed);
	TestEqual(TEXT("every creature saved is standing on the floor and in its list"), Standing.Num(),
			  Saved.CreaturesSaved);
	TestTrue(TEXT("the hurt one with the health it had"), bHurtOneBack);
	TestTrue(TEXT("the creature the floor's rule raised is still standing"), bGuideStanding);
	TestEqual(TEXT("no day was charged by the load"), Day, Saved.Day);
	TestEqual(TEXT("no part of a day"), PartialDay, Saved.PartialDay, 0.0001f);
	TestEqual(TEXT("and the walk owes the days it owed"), DaysOwed, Saved.DaysOwed);
	TestEqual(TEXT("the character's place, health and potions came back"), Held, Saved.Held);
	return true;
}

/**
 * A run saved while its player and a creature stood where the floor is rock comes back with both on walkable ground. That is
 * what an older save holds when the generator has carved its floor otherwise since, as Caverns floors on 2026-12-22. Whoever
 * stood on walkable ground stays where they stood.
 *
 * THE CONTROL is the place in the saved record, which is in the loaded floor's rock.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadOutOfTheRockTest,
	"Cataclysm.LoadedIntoRock.WhoeverWasSavedWhereTheFloorIsRockComesBackOnWalkableGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadOutOfTheRockTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FVector InRock = FVector::ZeroVector;
	const bool bWritten = SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved,
		ECataclysmType::None, [this, &InRock](FDungeonScene& Scene)
		{
			// THE MIDDLE OF THE FIRST ROCK CELL WITH ROCK ALL ROUND IT, so nothing of a body there is over the floor.
			const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
			const FCataclysmFloorPlan& Plan = Floor.GetPlan();
			FIntPoint Rock(-1, -1);
			for (int32 Index = 0; Index < Plan.Cells.Num() && Rock.X < 0; ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				if (Cell.X > 0 && Cell.Y > 0 && Cell.X < Plan.Width - 1 && Cell.Y < Plan.Height - 1 && !Plan.IsFloor(Cell)
					&& Plan.OrthogonalNeighbours(Cell) == 0)
				{
					Rock = Cell;
				}
			}
			const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
			if (!TestTrue(TEXT("set-up: the floor has rock, and two creatures"), Rock.X > 0 && Standing.Num() >= 2))
			{
				return false;
			}
			InRock = Floor.WorldOfCell(Rock);
			Standing[0]->SetActorLocation(FVector(InRock.X, InRock.Y, Standing[0]->GetActorLocation().Z)); // The hurt one.
			Scene.Base.Character->SetActorLocation(
				FVector(InRock.X, InRock.Y, Scene.Base.Character->GetActorLocation().Z));
			return true;
		});
	const UCataclysmRunSave* Record = bWritten ? Read<UCataclysmRunSave>(Saved.RunSlot()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the run was saved"), Record))
	{
		return false;
	}
	TArray<FVector> StoodOnTheFloor;
	for (const FCataclysmSavedCreature& Creature : Record->Floor.Creatures)
	{
		if (FVector::Dist2D(Creature.Location, InRock) > 1.0)
		{
			StoodOnTheFloor.Add(Creature.Location);
		}
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character, Saved.CharacterId);
	const ACataclysmDungeonFloor* Floor = Scene.Mode->CurrentFloor;
	if (!TestTrue(TEXT("set-up: the saved floor was built again"), Floor && Scene.Mode->FloorNumber == 2))
	{
		return false;
	}
	const FCataclysmFloorPlan& Plan = Floor->GetPlan();
	TestFalse(TEXT("CONTROL: where the two were saved is rock"), Plan.IsFloor(Floor->CellOfWorld(InRock)));

	const FVector Player = Scene.Base.Character->GetActorLocation();
	TestTrue(FString::Printf(TEXT("**the player stands on walkable ground (%.0f cm from where they were saved)**"),
							 FVector::Dist2D(Player, InRock)),
			 Plan.IsFloor(Floor->CellOfWorld(Player)));

	int32 InTheRock = 0;
	int32 Hurt = 0;
	int32 WhereTheyStood = 0;
	const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
	for (const ACataclysmEnemyCharacter* Creature : Standing)
	{
		const FVector At = Creature->GetActorLocation();
		InTheRock += Plan.IsFloor(Floor->CellOfWorld(At)) ? 0 : 1;
		Hurt += FMath::IsNearlyEqual(HealthOfActor(*Creature), Saved.HurtHealth, 0.5f) ? 1 : 0;
		WhereTheyStood += StoodOnTheFloor.ContainsByPredicate(
			[&At](const FVector& Place) { return FVector::Dist2D(Place, At) < 1.0; }) ? 1 : 0;
	}
	TestTrue(TEXT("the creature saved in rock came back"), Hurt >= 1);
	TestEqual(TEXT("**no creature stands in rock**"), InTheRock, 0);
	TestEqual(TEXT("and every other creature stands where it was saved"), WhereTheyStood, StoodOnTheFloor.Num());
	return true;
}

namespace CataclysmSaveLoadTest
{
	/**
	 * Makes the dungeon being walked a Cataclysm boss dungeon with these arenas, on the saving world just before the
	 * save is written, so the run record holds it as one. The walk to the floor was a Basic dungeon's, which has
	 * creatures to save. Slice S3.
	 */
	TFunction<bool(FDungeonScene&)> MakeItABossDungeon(const TArray<ECataclysmType>& Arenas)
	{
		return [Arenas](FDungeonScene& Scene)
		{
			UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Scene.Base.World);
			if (Run == nullptr)
			{
				return false;
			}
			for (FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				if (Dungeon.DungeonId == Scene.Mode->EmpireDungeonId)
				{
					Dungeon.Type = ECataclysmDungeonType::Cataclysm;
					Dungeon.Arenas = Arenas;
					return true;
				}
			}
			return false;
		};
	}
}

/**
 * A character saved on a floor of a Cataclysm boss dungeon deeper than its arenas comes back at the first arena, with
 * none of the saved floor's creatures and the arena's boss standing; and so does one saved on any floor of a boss
 * dungeon that had no arenas when it was saved, which was walked as its floors. Slice S3 of
 * `docs/Proposal_Cataclysm_Boss_Room.md`, 2026-12-04; the coordinating session's answer Q3: "arena 1, with the saved
 * floor's contents dropped", and its answer 3, which made it any floor of a walk saved before the arenas. Prints
 * "ARENA LOAD".
 *
 * ONE ARENA AND A SAVE ON FLOOR 2. AND A SAVE ON FLOOR 1 OF A BOSS DUNGEON WITH NO ARENAS, which the load gives the
 * run's. THE CONTROL: a save on floor 2 of a dungeon with two arenas, written in an arena, comes back on floor 2 and does
 * not start again.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDeeperThanTheArenasTest,
	"Cataclysm.SaveLoad.ACharacterSavedDeeperThanABossDungeonsArenasComesBackAtTheFirstArena",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDeeperThanTheArenasTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	// CONTROL: TWO ARENAS, AND FLOOR 2 IS WITHIN THEM.
	bool bControlStartedAgain = true;
	int32 ControlFloor = -1;
	ECataclysmLoadOutcome ControlOutcome = ECataclysmLoadOutcome::Refused;
	{
		FSavedInADungeon Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved, ECataclysmType::None,
							MakeItABossDungeon({ECataclysmType::Death, ECataclysmType::Demonic})))
		{
			return false;
		}
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the control's loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																				 Saved.CharacterId);
		bControlStartedAgain = Report.bStartedAtTheFirstArena;
		ControlFloor = Scene.Mode->FloorNumber;
		ControlOutcome = Report.Outcome;
	}

	// A BOSS DUNGEON WITH NO ARENAS WHEN SAVED, ON FLOOR 1, which the arena count does not exceed.
	bool bOldShapeStartedAgain = false;
	int32 OldShapeFloor = -1;
	int32 OldShapeRestored = -1;
	int32 OldShapeArenas = -1;
	bool bOldShapeBoss = false;
	ECataclysmLoadOutcome OldShapeOutcome = ECataclysmLoadOutcome::Refused;
	{
		FSavedInADungeon Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/1, Saved, ECataclysmType::None,
							MakeItABossDungeon({})))
		{
			return false;
		}
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the old shape's loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																				 Saved.CharacterId);
		bOldShapeStartedAgain = Report.bStartedAtTheFirstArena;
		OldShapeFloor = Scene.Mode->FloorNumber;
		OldShapeRestored = Report.CreaturesRestored;
		OldShapeArenas = Scene.Mode->EmpireDungeonFloors();
		bOldShapeBoss = Scene.Mode->CataclysmBossNow() != nullptr;
		OldShapeOutcome = Report.Outcome;
	}

	// ONE ARENA, AND FLOOR 2 IS DEEPER.
	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved, ECataclysmType::None,
						MakeItABossDungeon({ECataclysmType::Demonic})))
	{
		return false;
	}
	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const ACataclysmEnemyCharacter* Boss = Scene.Mode->CataclysmBossNow();
	int32 Standing = 0;
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->FloorEnemies)
	{
		Standing += IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) ? 1 : 0;
	}

	AddInfo(FString::Printf(TEXT("ARENA LOAD: no arenas when saved, on floor 1: %s, floor %d of %d, started again %s, "
								 "%d restored, boss %s"),
							FCataclysmSaveLoad::Describe(OldShapeOutcome), OldShapeFloor, OldShapeArenas,
							bOldShapeStartedAgain ? TEXT("yes") : TEXT("NO"), OldShapeRestored,
							bOldShapeBoss ? TEXT("standing") : TEXT("NONE")));
	AddInfo(FString::Printf(TEXT("ARENA LOAD: control (2 arenas, saved on floor 2) %s, floor %d, started again %s; "
								 "1 arena, saved on floor 2 with %d creatures: %s (%s), dungeon %d floor %d, started "
								 "again %s, arena %s, boss %s (%d), %d standing, %d restored, put where saved %s"),
							FCataclysmSaveLoad::Describe(ControlOutcome), ControlFloor,
							bControlStartedAgain ? TEXT("YES") : TEXT("no"), Saved.CreaturesSaved,
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Scene.Mode->EmpireDungeonId,
							Scene.Mode->FloorNumber, Report.bStartedAtTheFirstArena ? TEXT("yes") : TEXT("NO"),
							Scene.Mode->FloorBrief.bArena ? TEXT("yes") : TEXT("NO"),
							Boss ? TEXT("standing") : TEXT("NONE"),
							static_cast<int32>(Scene.Mode->CataclysmTheBossBelongsTo()), Standing,
							Report.CreaturesRestored, Report.bPutWhereSaved ? TEXT("YES") : TEXT("no")));

	TestEqual(TEXT("CONTROL: the save within the arenas loaded"), static_cast<int32>(ControlOutcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestFalse(TEXT("CONTROL: and did not start again at the first arena"), bControlStartedAgain);
	TestEqual(TEXT("CONTROL: it came back on the floor it was saved on"), ControlFloor, 2);

	TestEqual(TEXT("a walk saved with no arenas loaded"), static_cast<int32>(OldShapeOutcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("set-up: the load gave its boss dungeon arenas"), OldShapeArenas > 0);
	TestTrue(TEXT("**a walk saved with no arenas started again at the first arena, though floor 1 is within them**"),
			 bOldShapeStartedAgain);
	TestEqual(TEXT("on floor 1"), OldShapeFloor, 1);
	TestEqual(TEXT("with none of the saved floor's creatures"), OldShapeRestored, 0);
	TestTrue(TEXT("and the arena's boss standing"), bOldShapeBoss);

	TestTrue(TEXT("set-up: the saved floor had creatures"), Saved.CreaturesSaved > 0);
	TestEqual(TEXT("the load put the character and its run back"), static_cast<int32>(Report.Outcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("it resumed the walk"), Report.bResumedAWalk);
	TestEqual(TEXT("in the dungeon it was saved in"), Scene.Mode->EmpireDungeonId, Saved.DungeonId);
	TestTrue(TEXT("**the load says it started again at the first arena**"), Report.bStartedAtTheFirstArena);
	TestEqual(TEXT("**on floor 1**"), Scene.Mode->FloorNumber, 1);
	TestTrue(TEXT("which is an arena"), Scene.Mode->FloorBrief.bArena);
	TestNotNull(TEXT("**the arena's boss stands**"), Boss);
	TestEqual(TEXT("and it is the arena's Cataclysm's"), static_cast<int32>(Scene.Mode->CataclysmTheBossBelongsTo()),
			  static_cast<int32>(ECataclysmType::Demonic));
	TestEqual(TEXT("**and nothing else stands: the saved floor's creatures were dropped**"), Standing, 1);
	TestEqual(TEXT("no creature was restored"), Report.CreaturesRestored, 0);
	TestFalse(TEXT("the character was not put where it stood on the saved floor"), Report.bPutWhereSaved);
	return true;
}

/**
 * A character saved on floor 11 of 20 of a Quest dungeon of War, as every run saved before 2027-01-01 holds one, comes back on floor 5 of
 * the siege's eight, among its weapons: none of the saved floor's creatures, and its items at the entrance. Prints "SIEGE LOAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadOldSiegeTest,
	"Cataclysm.SaveLoad.AWalkSavedInAQuestDungeonOfWarOfTwentyFloorsGoesOnInTheSiege",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadOldSiegeTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/11, Saved, ECataclysmType::None, [](FDungeonScene& Scene)
		{
			UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Scene.Base.World);
			FCataclysmDungeon* Dungeon = Run == nullptr ? nullptr : Run->Dungeons.FindByPredicate(
				[&Scene](const FCataclysmDungeon& One) { return One.DungeonId == Scene.Mode->EmpireDungeonId; });
			if (Dungeon == nullptr || !Run->Clock->SetFloors(Dungeon->DungeonId, 20))
			{
				return false;
			}
			Dungeon->Type = ECataclysmDungeonType::Quest;
			Dungeon->SubType = ECataclysmDungeonSubType::Siege;
			Dungeon->Cataclysm = ECataclysmType::War;
			Dungeon->Place = ECataclysmDungeonPlace::Carved;
			Dungeon->Floors = 20;
			FCataclysmSavedGroundItem Pile;
			Pile.Gold = 77;
			Pile.Location = Scene.Base.Character->GetActorLocation();
			return FCataclysmSaveApply::GroundItemInto(*Scene.Base.World, Pile) != nullptr;
		}))
	{
		return false;
	}
	FDungeonScene Scene = MakeDungeonScene();
	ON_SCOPE_EXIT
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		return false;
	}
	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character, Saved.CharacterId);
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Scene.Base.World);
	const FCataclysmDungeon* Dungeon = Run ? Run->FindDungeon(Saved.DungeonId) : nullptr;
	if (!TestNotNull(TEXT("the siege is on the loaded map"), Dungeon))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("SIEGE LOAD: %s (%s), floor %d of %d, %d restored, %d weapons"), FCataclysmSaveLoad::Describe(Report.Outcome),
							*Report.Why, Scene.Mode->FloorNumber, Dungeon->Floors, Report.CreaturesRestored, Scene.Mode->SiegeWeaponsNow().Num()));
	TestTrue(TEXT("set-up: the saved floor had creatures"), Saved.CreaturesSaved > 0);
	TestTrue(TEXT("the walk was resumed"), Report.bResumedAWalk);
	TestEqual(TEXT("**the siege has eight floors**"), Dungeon->Floors, 8);
	TestTrue(TEXT("on the battlefield"), Dungeon->Place == ECataclysmDungeonPlace::WarField);
	TestTrue(TEXT("**the load says it is another floor**"), Report.bStartedOnASiegesNewFloor && Report.OnAnotherFloor());
	TestEqual(TEXT("**floor 5**"), Scene.Mode->FloorNumber, 5);
	TestEqual(TEXT("with its four weapons"), Scene.Mode->SiegeWeaponsNow().Num(), 4);
	TestEqual(TEXT("and none of the saved creatures"), Report.CreaturesRestored, 0);
	TestFalse(TEXT("and the character is not put where it stood"), Report.bPutWhereSaved);
	int32 PilesAtTheEntrance = 0;
	for (TActorIterator<ACataclysmDroppedItem> It(Scene.Base.World); It; ++It)
	{
		PilesAtTheEntrance += It->Gold == 77 && Scene.Mode->CurrentFloor
			&& FVector::Dist2D(It->GetActorLocation(), Scene.Mode->CurrentFloor->EntranceWorld()) < 1000.0f ? 1 : 0;
	}
	TestEqual(TEXT("**the gold pile lies at the entrance**"), PilesAtTheEntrance, 1);
	return true;
}

/**
 * A character saved on floor 11 of a Hollow of 20 floors, as every run saved before 2026-12-23 holds one, comes back on
 * floor 3 of its four: none of the saved floor's creatures, the items that lay there at the entrance, and the next write
 * holds the new floor. THE CONTROL: a Hollow of four floors saved on floor 2 comes back on floor 2 where it was saved.
 * Prints "HOLLOW LOAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadOldHollowTest,
	"Cataclysm.SaveLoad.AWalkSavedInAHollowOfTwentyFloorsGoesOnAtTheMatchingFloorOfFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadOldHollowTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	auto MakeItAHollow = [](int32 Floors, int32 MadeWith) -> TFunction<bool(FDungeonScene&)>
	{
		return [Floors, MadeWith](FDungeonScene& Scene)
		{
			UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Scene.Base.World);
			FCataclysmDungeon* Dungeon = Run == nullptr ? nullptr : Run->Dungeons.FindByPredicate(
				[&Scene](const FCataclysmDungeon& One) { return One.DungeonId == Scene.Mode->EmpireDungeonId; });
			if (Dungeon == nullptr || !Run->Clock->SetFloors(Dungeon->DungeonId, Floors))
			{
				return false;
			}
			Dungeon->Type = ECataclysmDungeonType::Quest;
			Dungeon->SubType = ECataclysmDungeonSubType::Hollow;
			Dungeon->Cataclysm = ECataclysmType::Void;
			Dungeon->Floors = Floors;
			Dungeon->HollowFrom = MadeWith;
			// AND A GOLD PILE OF 77 ON THE FLOOR, which the load must find again.
			FCataclysmSavedGroundItem Pile;
			Pile.Gold = 77;
			Pile.Location = Scene.Base.Character->GetActorLocation();
			return FCataclysmSaveApply::GroundItemInto(*Scene.Base.World, Pile) != nullptr;
		};
	};

	for (const bool bOld : { false, true })
	{
		FSavedInADungeon Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/bOld ? 11 : 2, Saved,
							ECataclysmType::None, bOld ? MakeItAHollow(20, 26) : MakeItAHollow(4, 0)))
		{
			return false;
		}
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																				 Saved.CharacterId);
		const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Scene.Base.World);
		const FCataclysmDungeon* Dungeon = Run ? Run->FindDungeon(Saved.DungeonId) : nullptr;
		if (!TestNotNull(TEXT("the Hollow is on the loaded map"), Dungeon))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("HOLLOW LOAD: %s: %s (%s), floor %d of %d, %d restored, on another "
									 "floor %s, put where saved %s"),
								bOld ? TEXT("saved on floor 11 of 20") : TEXT("control, saved on floor 2 of 4"),
								FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Scene.Mode->FloorNumber,
								Dungeon->Floors, Report.CreaturesRestored,
								Report.bStartedOnAHollowsNewFloor ? TEXT("yes") : TEXT("no"),
								Report.bPutWhereSaved ? TEXT("yes") : TEXT("no")));
		TestTrue(TEXT("set-up: the saved floor had creatures"), Saved.CreaturesSaved > 0);
		TestTrue(TEXT("the walk was resumed"), Report.bResumedAWalk);
		TestEqual(TEXT("the Hollow has four floors"), Dungeon->Floors, 4);
		if (bOld)
		{
			TestTrue(TEXT("**the load says it is another floor**"), Report.bStartedOnAHollowsNewFloor);
			TestEqual(TEXT("**floor 3**"), Scene.Mode->FloorNumber, 3);
			TestEqual(TEXT("and none of the saved creatures"), Report.CreaturesRestored, 0);
			TestFalse(TEXT("and the character is not put where it stood"), Report.bPutWhereSaved);
			int32 PilesAtTheEntrance = 0;
			for (TActorIterator<ACataclysmDroppedItem> It(Scene.Base.World); It; ++It)
			{
				PilesAtTheEntrance += It->Gold == 77 && Scene.Mode->CurrentFloor
					&& FVector::Dist2D(It->GetActorLocation(), Scene.Mode->CurrentFloor->EntranceWorld()) < 1000.0f ? 1 : 0;
			}
			TestEqual(TEXT("**the gold pile lies at the entrance**"), PilesAtTheEntrance, 1);
		}
		else
		{
			TestFalse(TEXT("CONTROL: it is the saved floor"), Report.bStartedOnAHollowsNewFloor);
			TestEqual(TEXT("CONTROL: floor 2"), Scene.Mode->FloorNumber, 2);
			TestEqual(TEXT("CONTROL: with its creatures"), Report.CreaturesRestored, Saved.CreaturesSaved);
			TestTrue(TEXT("CONTROL: and the character where it stood"), Report.bPutWhereSaved);
		}
	}
	return true;
}

namespace CataclysmSaveLoadTest
{
	/**
	 * Puts the game's own controller on the scene's character, in place of the plain one `MakeScene` gives it, and the
	 * engine's own game mode into the world, which the engine's pause asks (`CataclysmPauseTests.cpp` says why a test
	 * world needs one). The dungeon game mode stays a spawned actor, as `MakeDungeonScene` leaves it. Issue #2970.
	 */
	ACataclysmPlayerController* GiveTheGamesController(FLoadScene& Scene)
	{
		FURL WithTheEnginesGameMode;
		WithTheEnginesGameMode.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
		Scene.World->SetGameMode(WithTheEnginesGameMode);

		ACataclysmPlayerController* Controller = Scene.World->SpawnActor<ACataclysmPlayerController>();
		if (!Controller)
		{
			return nullptr;
		}
		Controller->SetActorTickEnabled(false);
		Controller->SetPlayerState(Scene.State);
		Controller->Possess(Scene.Character); // Takes the character from the plain controller.
		return Controller;
	}
}

/**
 * A walk resumed from a save is paused until the player's first press, and a load outside a dungeon is not. Issue #2970.
 * The project owner, 2026-11-27: "Maybe just make them load in paused?" Prints "RESUME HELD".
 *
 * THE CONTROLS: the load outside a dungeon, with the same controller, resumes no walk and holds nothing; and before the dungeon
 * load the world runs. THE PRESS is a click, sent where the game viewport delivers one; after it the world runs.
 * `Cataclysm.ResumeHold.TheHoldPausesTheWorldUntilAPressAndTheWorldRunsAfterIt` shows a held world's clocks stand still.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadResumeHeldTest,
	"Cataclysm.SaveLoad.AWalkResumedFromASaveIsPausedUntilTheFirstPress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadResumeHeldTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	// CONTROL: A LOAD OUTSIDE A DUNGEON, with the game's controller.
	bool bOutsideResumed = true;
	bool bOutsideHeld = true;
	bool bOutsidePaused = true;
	{
		FSaved SavedOutside;
		ON_SCOPE_EXIT { SavedOutside.Forget(); };
		if (!SaveACharacter(*this, /*bDies=*/false, SavedOutside))
		{
			return false;
		}
		FLoadScene Outside = MakeScene();
		ACataclysmPlayerController* OutsideController = Outside.IsUsable() ? GiveTheGamesController(Outside) : nullptr;
		if (!TestTrue(TEXT("set-up: the loading world outside a dungeon was built, with the game's controller"),
					  Outside.IsUsable() && OutsideController && Outside.World->GetAuthGameMode()))
		{
			if (Outside.World)
			{
				Outside.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Outside.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Outside.World, *Outside.Character,
																				 SavedOutside.CharacterId);
		TestEqual(TEXT("set-up: the load outside a dungeon put the character back"), static_cast<int32>(Report.Outcome),
				  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		bOutsideResumed = Report.bResumedAWalk;
		bOutsideHeld = Report.bHeldUntilFirstInput || OutsideController->IsHeldUntilFirstInput();
		bOutsidePaused = Outside.World->IsPaused();
	}

	// THE WALK SAVED INSIDE A DUNGEON.
	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved))
	{
		return false;
	}
	FDungeonScene Scene = MakeDungeonScene();
	ACataclysmPlayerController* Controller = Scene.IsUsable() ? GiveTheGamesController(Scene.Base) : nullptr;
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built, with the game's controller"),
				  Scene.IsUsable() && Controller && Scene.Base.World->GetAuthGameMode()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UWorld* World = Scene.Base.World;

	const bool bRanBefore = !World->IsPaused();
	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const bool bHeld = Controller->IsHeldUntilFirstInput();
	const bool bPaused = World->IsPaused();

	const bool bClickTaken =
		Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1.0f));
	const bool bHeldAfter = Controller->IsHeldUntilFirstInput();
	const bool bPausedAfter = World->IsPaused();

	AddInfo(FString::Printf(TEXT("RESUME HELD: load outside a dungeon resumed a walk %s, held %s, paused %s; dungeon load %s (%s), "
								 "floor %d (saved %d); ran before %s; resumed a walk %s, held %s (report %s), paused %s; "
								 "click taken %s, held after %s, paused after %s"),
							bOutsideResumed ? TEXT("YES") : TEXT("no"), bOutsideHeld ? TEXT("YES") : TEXT("no"),
							bOutsidePaused ? TEXT("YES") : TEXT("no"), FCataclysmSaveLoad::Describe(Report.Outcome),
							*Report.Why, Scene.Mode->FloorNumber, Saved.Floor, bRanBefore ? TEXT("yes") : TEXT("NO"),
							Report.bResumedAWalk ? TEXT("yes") : TEXT("NO"), bHeld ? TEXT("yes") : TEXT("NO"),
							Report.bHeldUntilFirstInput ? TEXT("yes") : TEXT("NO"), bPaused ? TEXT("yes") : TEXT("NO"),
							bClickTaken ? TEXT("yes") : TEXT("NO"), bHeldAfter ? TEXT("YES") : TEXT("no"),
							bPausedAfter ? TEXT("YES") : TEXT("no")));

	TestFalse(TEXT("CONTROL: a load outside a dungeon resumes no walk"), bOutsideResumed);
	TestFalse(TEXT("CONTROL: and holds nothing"), bOutsideHeld);
	TestFalse(TEXT("CONTROL: and leaves the world running"), bOutsidePaused);
	TestTrue(TEXT("CONTROL: the dungeon world ran before its load"), bRanBefore);
	TestEqual(TEXT("the dungeon load put the character and its run back"), static_cast<int32>(Report.Outcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("on the floor it was saved on"), Scene.Mode->FloorNumber, Saved.Floor);
	TestTrue(TEXT("the load says it resumed a walk"), Report.bResumedAWalk);
	TestTrue(TEXT("and that it held it"), Report.bHeldUntilFirstInput);
	TestTrue(TEXT("the controller holds the walk until a press"), bHeld);
	TestTrue(TEXT("and the world is paused"), bPaused);
	TestTrue(TEXT("the click is taken"), bClickTaken);
	TestFalse(TEXT("and ends the hold"), bHeldAfter);
	TestFalse(TEXT("and the world runs"), bPausedAfter);
	return true;
}

/**
 * A creature saved on a floor of a dungeon Death sent comes back dealing Death. Slice B3 of the Death and War plan,
 * 2026-11-25: every creature belongs to the Cataclysm that sent its dungeon, and the creature's record holds no damage
 * type. The load binds the saved dungeon again before it puts the creatures back, and the dungeon's sender is saved, so
 * `FCataclysmSaveApply::DungeonFloorInto` gives each creature it puts back that sender's type
 * (`ACataclysmDungeonGameMode::GiveTheDungeonsCataclysm`). No record took a version step for it.
 *
 * THE CONTROLS: in the saving world every standing creature dealt Death, so the save had Death creatures to keep; the
 * creatures standing after the load are the ones put back -- as many as were saved, the hurt one among them with the
 * health it had -- and not the fresh floor the dungeon built before the load replaced its creatures; and each was
 * spawned anew by the load, from its class, which is Demonic until the dungeon gives it Death.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSendersCreaturesTest,
	"Cataclysm.SaveLoad.ACreatureSavedInADeathDungeonComesBackDealingDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadSendersCreaturesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved, ECataclysmType::Death))
	{
		return false;
	}
	if (!TestTrue(TEXT("CONTROL: the saving floor's creatures stood"), Saved.StandingWhenSaved > 0)
		|| !TestEqual(TEXT("CONTROL: and every one of them dealt Death when it was saved"), Saved.StandingOfTheSender,
					  Saved.StandingWhenSaved))
	{
		return false;
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	if (!TestEqual(TEXT("set-up: the load put the character and its run back"),
				   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded)))
	{
		return false;
	}

	const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
	const FName DeathType(TEXT("Death"));
	int32 OfDeath = 0;
	bool bHurtOneBack = false;
	for (const ACataclysmEnemyCharacter* Creature : Standing)
	{
		OfDeath += Creature->DamageType == DeathType ? 1 : 0;
		bHurtOneBack |= FMath::IsNearlyEqual(HealthOfActor(*Creature), Saved.HurtHealth, 0.5f);
	}
	AddInfo(FString::Printf(TEXT("LOAD SENDER: %d of %d creatures standing after the load deal Death (%d saved, %d of "
								 "them Death's when saved); the hurt one %s; the dungeon is sent by %s"),
							OfDeath, Standing.Num(), Saved.CreaturesSaved, Saved.StandingOfTheSender,
							bHurtOneBack ? TEXT("back") : TEXT("NOT BACK"),
							*UCataclysmRoster::NameFor(Scene.Mode->DungeonCataclysm).ToString()));

	TestEqual(TEXT("the dungeon walked again is still Death's"), static_cast<int32>(Scene.Mode->DungeonCataclysm),
			  static_cast<int32>(ECataclysmType::Death));
	TestEqual(TEXT("CONTROL: every creature saved is standing, put back by the load"), Standing.Num(),
			  Saved.CreaturesSaved);
	TestTrue(TEXT("CONTROL: the hurt one among them with the health it had"), bHurtOneBack);
	TestEqual(TEXT("and every creature put back deals Death"), OfDeath, Standing.Num());
	return true;
}

/**
 * A character that died inside a dungeon and is loaded there pays the death's days when it stands back up, which is
 * the reason a load enters the dungeon again. Issue #753, the dungeon step.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDungeonDeathTest,
	"Cataclysm.SaveLoad.ADeathInADungeonIsPaidForAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDungeonDeathTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/true, /*bWithTheGuide=*/false, /*Floor=*/2, Saved))
	{
		return false;
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	TestFalse(TEXT("CONTROL: before the load the character is alive"),
			  UCataclysmSkillEffects::IsDead(Scene.Base.Character));

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const bool bDeadAfterTheLoad = UCataclysmSkillEffects::IsDead(Scene.Base.Character);
	const UCataclysmEmpireRun* Run = Scene.Base.Instance->EmpireRun.Get();
	const int32 Cost = Run ? Run->DeathDayCost() : -1;

	Scene.Base.Character->Revive();
	const int32 DayAfter = Run ? Run->Day() : -1;
	const bool bResolved = Run && Run->FindDungeon(Saved.DungeonId) == nullptr;
	const ECataclysmSaveTrigger Last = Scene.Base.Writer->LastTrigger();
	WaitForSlot(Saved.RunSlot());

	AddInfo(FString::Printf(TEXT("LOAD DUNGEON DEATH: %s (%s); %s after the load; saved on day %d owing %d, the death "
								 "costs %d, day %d after standing up; walking %d; the dungeon %s; last trigger '%s'"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bDeadAfterTheLoad ? TEXT("dead") : TEXT("ALIVE"), Saved.Day, Saved.DaysOwed, Cost,
							DayAfter, Scene.Mode->EmpireDungeonId,
							bResolved ? TEXT("resolved and left the map") : TEXT("is STILL ON THE MAP"),
							UCataclysmSaveTriggers::NameOf(Last)));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the character is dead after the load"), bDeadAfterTheLoad);
	TestEqual(TEXT("standing up ran the walk's days and charged the death's"), DayAfter,
			  Saved.Day + Saved.DaysOwed + Cost);
	TestTrue(TEXT("the ordinary dungeon resolved on the death"), bResolved);
	TestEqual(TEXT("and the walk ended"), Scene.Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));

	// THE PAID DEATH IS WRITTEN AND THEN THE CHARACTER GOES BACK TO THE CAPITAL, since issue #2733 slice 3: the
	// hand-over is the last write. Until then this asserted the paid death's write was the last trigger; changed by
	// the coordinating session's ruling of 2026-11-17.
	TestEqual(TEXT("and the hand-over to the capital was the last write"), static_cast<int32>(Last),
			  static_cast<int32>(ECataclysmSaveTrigger::LeavingTheLevel));
	TestEqual(TEXT("and the character travels to the capital"), Scene.Mode->TravelRequested(),
			  FString(UCataclysmCharacterSelectWidget::CapitalMap));
	return true;
}

/**
 * A character saved dead in arena 2 of 2 of a Cataclysm boss dungeon -- the death's own write, made before it stood up
 * -- is loaded dead, and standing up loses the run there as it would have before the quit: the walk ends, a new run
 * begins at the saved run's tier carrying arena 2 of 2, and the character goes to the capital. The record on disk
 * afterwards is the new run's (the coordinating session's ruling R3 of 2026-12-04: no save trigger of its own). Issue
 * #3034. `Cataclysm.SaveLoad.ADeathInADungeonIsPaidForAfterALoad`, above, is the ordinary dungeon's. Prints "LOAD
 * ARENA DEATH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadArenaDeathTest,
	"Cataclysm.SaveLoad.ASaveMadeDeadInAnArenaLosesTheRunWhenLoaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadArenaDeathTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/true, /*bWithTheGuide=*/false, /*Floor=*/2, Saved, ECataclysmType::None,
						MakeItABossDungeon({ECataclysmType::Death, ECataclysmType::Demonic})))
	{
		return false;
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const bool bDeadAfterTheLoad = UCataclysmSkillEffects::IsDead(Scene.Base.Character);
	UCataclysmEmpireRun* Loaded = Scene.Base.Instance->EmpireRun.Get();
	const int32 Tier = Loaded ? Loaded->DifficultyTier : -1;
	const int32 WalkingAfterTheLoad = Scene.Mode->EmpireDungeonId;
	const int32 FloorAfterTheLoad = Scene.Mode->FloorNumber;

	Scene.Base.Character->Revive();
	const UCataclysmEmpireRun* Next = Scene.Base.Instance->EmpireRun.Get();
	WaitForSlot(Saved.RunSlot());
	const UCataclysmRunSave* Record = Read<UCataclysmRunSave>(Saved.RunSlot());

	AddInfo(FString::Printf(TEXT("LOAD ARENA DEATH: %s (%s); %s after the load, walking %d on floor %d; the loaded run %s, "
								 "a new one %s at tier %d (was %d), arena %d of %d; walking %d; asked for '%s'; the "
								 "record day %d (the new run's %d) walking %d, lost-run arena %d of %d"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bDeadAfterTheLoad ? TEXT("dead") : TEXT("ALIVE"), WalkingAfterTheLoad, FloorAfterTheLoad,
							Loaded && Loaded->bLost ? TEXT("lost") : TEXT("NOT lost"),
							Next != Loaded ? TEXT("yes") : TEXT("NO"), Next ? Next->DifficultyTier : -1, Tier,
							Next ? Next->LastRunLostArena : -1, Next ? Next->LastRunLostArenas : -1,
							Scene.Mode->EmpireDungeonId, *Scene.Mode->TravelRequested(), Record ? Record->Day : -1,
							Next ? Next->Day() : -1, Record ? Record->CurrentDungeonId : -2,
							Record ? Record->LastRunLostArena : -1, Record ? Record->LastRunLostArenas : -1));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the character is dead after the load"), bDeadAfterTheLoad);
	TestEqual(TEXT("in the boss dungeon"), WalkingAfterTheLoad, Saved.DungeonId);
	TestEqual(TEXT("on arena 2"), FloorAfterTheLoad, 2);
	if (!TestNotNull(TEXT("set-up: the load gave the game a run"), Loaded))
	{
		return false;
	}
	TestTrue(TEXT("standing up lost the loaded run"), Loaded->bLost);
	if (!TestTrue(TEXT("and began a new one"), Next != nullptr && Next != Loaded))
	{
		return false;
	}
	TestEqual(TEXT("at the saved run's tier"), Next->DifficultyTier, Tier);
	TestEqual(TEXT("carrying arena 2"), Next->LastRunLostArena, 2);
	TestEqual(TEXT("of 2"), Next->LastRunLostArenas, 2);
	TestEqual(TEXT("the walk ended"), Scene.Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and the character travels to the capital"), Scene.Mode->TravelRequested(),
			  FString(UCataclysmCharacterSelectWidget::CapitalMap));
	if (TestNotNull(TEXT("the run record was written"), Record))
	{
		TestEqual(TEXT("it is the new run's: walking nothing"), Record->CurrentDungeonId, static_cast<int32>(INDEX_NONE));
		TestEqual(TEXT("on the new run's day"), Record->Day, Next->Day());
		TestEqual(TEXT("carrying arena 2"), Record->LastRunLostArena, 2);
		TestEqual(TEXT("of 2"), Record->LastRunLostArenas, 2);
	}
	return true;
}

/**
 * A run saved inside a dungeon that cannot be entered again here is refused, and nothing changes: no dungeon in the
 * level, a walk already under way, a dungeon the record does not hold, a floor the dungeon does not have.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDungeonRefusedTest,
	"Cataclysm.SaveLoad.ARunSavedInADungeonIsRefusedWhereItCannotBeResumed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDungeonRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved))
	{
		return false;
	}

	TArray<FString> Lines;

	/** One refused load: the report says why, and the character, the game's run and the walk are unchanged. */
	auto RefusedOnce = [this, &Saved, &Lines](const TCHAR* Case, bool bWithADungeon, bool bAlreadyWalking,
											  const TCHAR* Says)
	{
		FDungeonScene Scene;
		if (bWithADungeon)
		{
			Scene = MakeDungeonScene();
		}
		else
		{
			Scene.Base = MakeScene();
		}
		if (!TestTrue(FString::Printf(TEXT("%s: set-up: the loading world was built"), Case),
					  Scene.Base.IsUsable() && (!bWithADungeon || Scene.Mode)))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten6; // Issue #2928: the Cataclysms this run faces are named.
		UCataclysmEmpireRun* RunBefore = Scene.Base.Instance->BeginEmpireRun(5);
		int32 WalkingBefore = INDEX_NONE;
		if (bAlreadyWalking && RunBefore && Scene.Mode)
		{
			RunBefore->Dungeons.Empty();
			if (RunBefore->Clock)
			{
				RunBefore->Clock->Timers.Empty();
			}
			const int32 Walking = PlaceByHand(*RunBefore, AnOutpostOf(*RunBefore));
			if (!TestTrue(FString::Printf(TEXT("%s: set-up: the loading dungeon is walking one of its own"), Case),
						  Walking != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(Walking)))
			{
				return;
			}
			WalkingBefore = Walking;
		}
		const int32 LevelBefore = Scene.Base.State->GetCharacterLevel();

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		Lines.Add(FString::Printf(TEXT("%s: %s (%s)"), Case, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why));

		TestEqual(FString::Printf(TEXT("%s: refused"), Case), static_cast<int32>(Report.Outcome),
				  static_cast<int32>(ECataclysmLoadOutcome::Refused));
		TestTrue(FString::Printf(TEXT("%s: the report says '%s'"), Case, Says), Report.Why.Contains(Says));
		TestEqual(FString::Printf(TEXT("%s: the character is unchanged"), Case), Scene.Base.State->GetCharacterLevel(),
				  LevelBefore);
		TestTrue(FString::Printf(TEXT("%s: the game holds the run it held"), Case),
				 Scene.Base.Instance->EmpireRun.Get() == RunBefore);
		if (Scene.Mode)
		{
			TestEqual(FString::Printf(TEXT("%s: the walk is unchanged"), Case), Scene.Mode->EmpireDungeonId,
					  WalkingBefore);
		}
	};

	RefusedOnce(TEXT("no dungeon in the level"), /*bWithADungeon=*/false, false, TEXT("has no dungeon to enter it in"));
	RefusedOnce(TEXT("a walk under way"), /*bWithADungeon=*/true, /*bAlreadyWalking=*/true, TEXT("leave it first"));

	FString Error;
	UCataclysmRunSave* Record = Read<UCataclysmRunSave>(Saved.RunSlot());
	if (TestNotNull(TEXT("set-up: the run record reads"), Record))
	{
		Record->CurrentDungeonId = 999;
		if (TestTrue(TEXT("set-up: the run record names a dungeon its map does not hold"),
					 FCataclysmSaveStorage::WriteToSlot(Record, Saved.RunSlot(), UserIndex, Error)))
		{
			RefusedOnce(TEXT("a dungeon not on the record's map"), true, false, TEXT("holds no such dungeon"));
		}
		Record->CurrentDungeonId = Saved.DungeonId;
		Record->Floor.Floor = 99;
		if (TestTrue(TEXT("set-up: the run record names a floor the dungeon does not have"),
					 FCataclysmSaveStorage::WriteToSlot(Record, Saved.RunSlot(), UserIndex, Error)))
		{
			RefusedOnce(TEXT("a floor the dungeon does not have"), true, false, TEXT("that dungeon has 20 floors"));
		}
	}

	AddInfo(FString::Printf(TEXT("LOAD DUNGEON REFUSALS: %s"), *FString::Join(Lines, TEXT("; "))));
	return true;
}

// ---------------------------------------------------------------------------
// What a dungeon's rules built up across its floors
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** Every field of a walk, on one line, so two walks compare as one string. */
	FString WalkLine(const FCataclysmSavedWalk& Walk)
	{
		auto Join = [](const TArray<int32>& Counts)
		{
			FString Out;
			for (const int32 Count : Counts)
			{
				Out += FString::Printf(TEXT("%d,"), Count);
			}
			return Out;
		};
		return FString::Printf(
			TEXT("march %d pact %d %d [%s] %d debt %d price %d infernal %d rift %d sewage %d pestilent %d wasting %d "
				 "starvation %d %d chaos [%s] void %.2f %.2f %.2f %.2f trick %d %d echo %d %d wild %d %s souls %d"),
			Walk.MarchOfProgressCommandersKilled, Walk.PactBuffNow, Walk.PactBuffNext, *Join(Walk.PactCurseCounts),
			Walk.PactsTaken, Walk.BloodDebtPaid, Walk.BloodPriceStacks, Walk.InfernalBeaconStacks,
			Walk.AbyssalRiftSuccesses, Walk.RawSewageStacks, Walk.PestilentBeaconsLeftStanding,
			Walk.WastingSicknessStacks, Walk.StarvationCurseMovementStacks, Walk.StarvationCurseHealthStacks,
			*Join(Walk.ChaosTouchedStacks), Walk.NothingIsForgottenHealth, Walk.NothingIsForgottenDamage,
			Walk.NothingIsForgottenHealthGiven, Walk.NothingIsForgottenDamageGiven, Walk.TrickOrTreatPickups,
			Walk.TrickOrTreatRaised, Walk.EchoChamberCopiesMade, Walk.EchoChamberHitsOnThePlayer,
			Walk.WildMagicTriggered, *Walk.WildMagicLast.ToString(), Walk.SoulHarvestGiven);
	}

	/** A walk with every field set, each to a value no other field holds. */
	FCataclysmSavedWalk EveryFieldSet()
	{
		FCataclysmSavedWalk Walk;
		Walk.MarchOfProgressCommandersKilled = 4;
		Walk.PactBuffNow = 1;
		Walk.PactBuffNext = 2;
		Walk.PactCurseCounts = {1, 0, 2, 0, 3};
		Walk.PactsTaken = 6;
		Walk.BloodDebtPaid = 7;
		Walk.BloodPriceStacks = 8;
		Walk.InfernalBeaconStacks = 9;
		Walk.AbyssalRiftSuccesses = 10;
		Walk.RawSewageStacks = 11;
		Walk.PestilentBeaconsLeftStanding = 12;
		Walk.WastingSicknessStacks = 13;
		Walk.StarvationCurseMovementStacks = 1;
		Walk.StarvationCurseHealthStacks = 2;
		Walk.ChaosTouchedStacks = {1, 0, 0, 2, 0, 0, 0, 1};
		Walk.NothingIsForgottenHealth = 14.5f;
		Walk.NothingIsForgottenDamage = 15.25f;
		Walk.NothingIsForgottenHealthGiven = 16.0f;
		Walk.NothingIsForgottenDamageGiven = 17.0f;
		Walk.TrickOrTreatPickups = 18;
		Walk.TrickOrTreatRaised = 19;
		Walk.EchoChamberCopiesMade = 20;
		Walk.EchoChamberHitsOnThePlayer = 21;
		Walk.WildMagicTriggered = 22;
		Walk.WildMagicLast = FName(TEXT("Load_test_skill"));
		Walk.SoulHarvestGiven = 23;
		return Walk;
	}

	/** A dungeon placed by hand on a run of a world's own game instance, carrying the given modifiers. */
	int32 PlaceADungeonCarrying(FAutomationTestBase& Test, const FDungeonScene& Scene, const TArray<FName>& Modifiers)
	{
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten7; // Issue #2928: the Cataclysms this run faces are named.
		UCataclysmEmpireRun* Run = Scene.Base.Instance->BeginEmpireRun(1, ECataclysmSurgeMode::Static, 0);
		if (!Test.TestTrue(TEXT("set-up: an empire run was begun"), Run && Run->Map && Run->Clock))
		{
			return INDEX_NONE;
		}
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		const int32 DungeonId = PlaceByHand(*Run, AnOutpostOf(*Run));
		for (FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			if (Dungeon.DungeonId == DungeonId)
			{
				Dungeon.Modifiers = Modifiers;
			}
		}
		return DungeonId;
	}

	/** The player's walking speed and maximum health, which the Starvation Curse lowers. */
	FString StarvedFigures(const ACataclysmPlayerCharacter& Character)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(&Character);
		const UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
		return FString::Printf(TEXT("speed %.1f max health %.1f"), Movement ? Movement->MaxWalkSpeed : -1.0f,
							   AbilitySystem ? AbilitySystem->GetNumericAttribute(
												   UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
											 : -1.0f);
	}
}

/**
 * Every counter a dungeon's rules build up across its floors comes back with the run. Issue #753, Group 1, ruled
 * 2026-10-30: quitting buys "a breather and not a reset". THE CONTROL is the loading dungeon's walk before the load,
 * which holds none of them.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadWalkTest,
	"Cataclysm.SaveLoad.ADungeonWalksCountersComeBackFromALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadWalkTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FCataclysmSavedWalk Set = EveryFieldSet();
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		if (!TestTrue(TEXT("set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}
		Scene.Mode->RestoreWalkState(Set);
		if (!TestEqual(TEXT("set-up: the walk holds every field set"), WalkLine(Scene.Mode->WalkStateNow()),
					   WalkLine(Set)))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const bool bNothingBefore = WalkLine(Scene.Mode->WalkStateNow()) != WalkLine(Set);

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const FString After = WalkLine(Scene.Mode->WalkStateNow());

	AddInfo(FString::Printf(TEXT("LOAD WALK: %s (%s); %s; saved '%s'; loaded '%s'"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							After == WalkLine(Set) ? TEXT("every counter matches") : TEXT("the counters DIFFER"),
							*WalkLine(Set), *After));

	TestTrue(TEXT("CONTROL: before the load the dungeon's walk held other counters"), bNothingBefore);
	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("every counter of the walk came back"), After, WalkLine(Set));
	return true;
}

/**
 * A floor's start adds `StacksAFloor` Starvation curses, two since 2027-01-01; a load enters the saved floor again, and must not add the saved floor's
 * stacks a second time. And the stacks reach the player. Issue #753, Group 1, ruled 2026-10-30.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadFloorStartOnceTest,
	"Cataclysm.SaveLoad.AFloorStartIsNotCountedTwiceByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadFloorStartOnceTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	int32 StacksSaved = -1;
	FString FiguresSaved;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(
			*this, Scene, {FName(UCataclysmDungeonModifierEffects::StarvationCurseKey)});
		if (!TestTrue(TEXT("set-up: a dungeon carrying the Starvation Curse was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}
		const FCataclysmSavedWalk Walk = Scene.Mode->WalkStateNow();
		StacksSaved = Walk.StarvationCurseMovementStacks + Walk.StarvationCurseHealthStacks;
		if (!TestEqual(TEXT("set-up: two floor starts gave two Starvation stacks each"), StacksSaved,
					   2 * UCataclysmDungeonModifierEffects::StacksAFloor))
		{
			return false;
		}
		FiguresSaved = StarvedFigures(*Scene.Base.Character);
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const FCataclysmSavedWalk Walk = Scene.Mode->WalkStateNow();
	const int32 StacksAfter = Walk.StarvationCurseMovementStacks + Walk.StarvationCurseHealthStacks;
	const FString FiguresAfter = StarvedFigures(*Scene.Base.Character);

	AddInfo(FString::Printf(TEXT("LOAD STARVATION: %s (%s); %d stacks saved, %d after the load; the player saved at "
								 "%s, loaded at %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, StacksSaved, StacksAfter,
							*FiguresSaved, *FiguresAfter));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the saved floor's start was not counted a second time"), StacksAfter, StacksSaved);
	TestEqual(TEXT("and the stacks reach the player as they did"), FiguresAfter, FiguresSaved);
	return true;
}

/**
 * A thrall comes back under the player's command, as it was: the same commander and side, the Second Self, the Fervour
 * it holds back, and its maximum and current health, and the player's own Fervour. Issue #753, Group 2, ruled
 * 2026-10-30.
 *
 * REWRITTEN IN PLACE FROM GROUP 1'S `APlayersThrallIsNotSavedAsACreature`, by ruling R1: that assertion recorded the
 * interim state D3 (a) gave (the thrall skipped) before D3 (b) kept it. THE CONTROL is kept: the ordinary creature
 * beside the thrall comes back an ordinary enemy. A thrall hurt below full shows a load that took it again, which
 * heals to full.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadThrallTest,
	"Cataclysm.SaveLoad.APlayersThrallComesBackUnderThePlayersCommand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadThrallTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Resource = UCataclysmClassResourceAttributeSet;

	auto Brute = [](const FVector& At)
	{
		FCataclysmSavedCreature Saved;
		Saved.ArchetypeRow = FName(TEXT("Brute"));
		Saved.Location = At;
		Saved.Health = 100.0f;
		Saved.MaxHealth = 100.0f;
		return Saved;
	};
	auto Figures = [](const ACataclysmEnemyCharacter& Creature)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Creature);
		return FString::Printf(TEXT("max %.1f health %.1f"),
							   Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f,
							   Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f);
	};
	auto Fervour = [](const ACataclysmPlayerCharacter& Player)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Player);
		return Abilities ? Abilities->GetNumericAttribute(Resource::GetClassResourceAttribute()) : -1.0f;
	};
	auto RoomForFervour = [](ACataclysmPlayerCharacter& Player)
	{
		if (UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Player))
		{
			Abilities->SetNumericAttributeBase(Resource::GetMaxClassResourceAttribute(), 100.0f);
		}
	};

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString FiguresSaved;
	float ReserveSaved = -1.0f;
	float FervourSaved = -1.0f;
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(TEXT("Sandbox")), 1);

		ACataclysmEnemyCharacter* Taken = FCataclysmSaveApply::CreatureInto(*Scene.World, Brute(FVector(500.0f, 0.0f, 100.0f)));
		ACataclysmEnemyCharacter* Wild = FCataclysmSaveApply::CreatureInto(*Scene.World, Brute(FVector(-500.0f, 0.0f, 100.0f)));
		if (!TestNotNull(TEXT("set-up: the first Brute stands"), Taken)
			|| !TestNotNull(TEXT("set-up: the second Brute stands"), Wild)
			|| !TestTrue(TEXT("set-up: the player took the first"), UCataclysmCommand::Subjugate(Scene.Character, Taken)))
		{
			return false;
		}
		// AS THE SKILL LEAVES IT: 30 Fervour held back, and the Second Self. Then hurt below full.
		Taken->ReservedFervour = 30.0f;
		Taken->bIsSecondSelf = true;
		if (UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(Taken))
		{
			Abilities->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealthAttribute(),
				Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * 0.6f);
		}
		RoomForFervour(*Scene.Character);
		if (UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(Scene.Character))
		{
			Abilities->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), 20.0f);
		}
		FiguresSaved = Figures(*Taken);
		ReserveSaved = UCataclysmCommand::ReservedFervourOf(Scene.Character);
		FervourSaved = Fervour(*Scene.Character);
		if (!TestEqual(TEXT("set-up: the thrall holds 30 Fervour back"), ReserveSaved, 30.0f)
			|| !TestEqual(TEXT("set-up: the player holds 20 Fervour"), FervourSaved, 20.0f))
		{
			return false;
		}
		Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForFervour(*Scene.Character);

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																			 Saved.CharacterId);
	ACataclysmEnemyCharacter* Thrall = nullptr;
	ACataclysmEnemyCharacter* Other = nullptr;
	for (TActorIterator<ACataclysmEnemyCharacter> It(Scene.World); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		if (FVector::Dist2D(It->GetActorLocation(), FVector(500.0f, 0.0f, 0.0f)) < 1.0f)
		{
			Thrall = *It;
		}
		else if (FVector::Dist2D(It->GetActorLocation(), FVector(-500.0f, 0.0f, 0.0f)) < 1.0f)
		{
			Other = *It;
		}
	}
	if (!TestNotNull(TEXT("the thrall stands after the load"), Thrall)
		|| !TestNotNull(TEXT("and the creature beside it"), Other))
	{
		return false;
	}
	const bool bCommanded = UCataclysmCommand::CommanderOf(Thrall) == Scene.Character;
	const bool bOnThePlayersSide = Thrall->GetGenericTeamId() == UCataclysmTeams::TeamOf(Scene.Character);
	const FString FiguresAfter = Figures(*Thrall);
	const float ReserveAfter = UCataclysmCommand::ReservedFervourOf(Scene.Character);
	const float FervourAfter = Fervour(*Scene.Character);
	const bool bOtherIsAnEnemy = UCataclysmCommand::CommanderOf(Other) == nullptr
		&& UCataclysmTargeting::IsHostileTo(Other, Scene.Character);

	AddInfo(FString::Printf(TEXT("THRALL LOAD: %s (%s); the thrall %s, %s, %s; saved %s, loaded %s; reserve %.0f saved, "
								 "%.0f loaded; Fervour %.0f saved, %.0f loaded; the other %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bCommanded ? TEXT("commanded by the player") : TEXT("NOT COMMANDED"),
							bOnThePlayersSide ? TEXT("on the player's side") : TEXT("ON ANOTHER SIDE"),
							Thrall->bIsSecondSelf ? TEXT("the Second Self") : TEXT("NOT THE SECOND SELF"),
							*FiguresSaved, *FiguresAfter, ReserveSaved, ReserveAfter, FervourSaved, FervourAfter,
							bOtherIsAnEnemy ? TEXT("an enemy") : TEXT("NOT AN ENEMY")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the thrall is commanded by the player"), bCommanded);
	TestTrue(TEXT("and on the player's side"), bOnThePlayersSide);
	TestTrue(TEXT("and still the Second Self"), Thrall->bIsSecondSelf);
	TestEqual(TEXT("with the maximum and the health it had, not healed"), FiguresAfter, FiguresSaved);
	TestEqual(TEXT("holding back the Fervour it held"), ReserveAfter, ReserveSaved);
	TestEqual(TEXT("and the player has the Fervour it had"), FervourAfter, FervourSaved);
	TestTrue(TEXT("CONTROL: the creature beside it is an ordinary enemy"), bOtherIsAnEnemy);
	return true;
}

/**
 * A thrall keeps the skill that took it and that skill's level factor through a save and a load. Issue #2840: until
 * it, `TakenBySkillRow` came back None and `TakenLevelFactorOnCreatures` 1, so a loaded thrall's blows credited no
 * skill, lost the level factor, and its reserve never fell when the skill levelled. The thrall is taken as the test
 * above takes it, then given the two fields as `UCataclysmSummonSkill::Possess` gives them at the take: Subjugate's row
 * and its level factor at level 10, 0.9642 to the ninth written out, 0.72028 (not read back from the code under test).
 * CONTROL: the creature beside it, never taken, comes back with no skill and a factor of 1. Prints "THRALL SKILL LOAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallSaveRoundTripTest,
	"Cataclysm.ThrallSave.AThrallKeepsTheSkillThatTookItAndItsLevelFactorThroughASaveAndALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmThrallSaveRoundTripTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	const FName TakingRow(TEXT("Demonic_Staff_Ultimate"));
	constexpr float LevelTenFactor = 0.72028f;

	auto Brute = [](const FVector& At)
	{
		FCataclysmSavedCreature Saved;
		Saved.ArchetypeRow = FName(TEXT("Brute"));
		Saved.Location = At;
		Saved.Health = 100.0f;
		Saved.MaxHealth = 100.0f;
		return Saved;
	};

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(TEXT("Sandbox")), 1);

		ACataclysmEnemyCharacter* Taken = FCataclysmSaveApply::CreatureInto(*Scene.World, Brute(FVector(500.0f, 0.0f, 100.0f)));
		ACataclysmEnemyCharacter* Wild = FCataclysmSaveApply::CreatureInto(*Scene.World, Brute(FVector(-500.0f, 0.0f, 100.0f)));
		if (!TestNotNull(TEXT("set-up: the first Brute stands"), Taken)
			|| !TestNotNull(TEXT("set-up: the second Brute stands"), Wild)
			|| !TestTrue(TEXT("set-up: the player took the first"), UCataclysmCommand::Subjugate(Scene.Character, Taken)))
		{
			return false;
		}
		// AS THE SKILL LEAVES IT AT LEVEL 10: its row, and its level factor read once at the take.
		Taken->TakenBySkillRow = TakingRow;
		Taken->TakenLevelFactorOnCreatures = LevelTenFactor;
		Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																			 Saved.CharacterId);
	ACataclysmEnemyCharacter* Thrall = nullptr;
	ACataclysmEnemyCharacter* Other = nullptr;
	for (TActorIterator<ACataclysmEnemyCharacter> It(Scene.World); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		if (FVector::Dist2D(It->GetActorLocation(), FVector(500.0f, 0.0f, 0.0f)) < 1.0f)
		{
			Thrall = *It;
		}
		else if (FVector::Dist2D(It->GetActorLocation(), FVector(-500.0f, 0.0f, 0.0f)) < 1.0f)
		{
			Other = *It;
		}
	}
	if (!TestNotNull(TEXT("the thrall stands after the load"), Thrall)
		|| !TestNotNull(TEXT("and the creature beside it"), Other))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("THRALL SKILL LOAD: %s (%s); the thrall %s, row %s, factor %.5f; the other row %s, factor %.5f"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							UCataclysmCommand::CommanderOf(Thrall) == Scene.Character ? TEXT("commanded") : TEXT("NOT COMMANDED"),
							*Thrall->TakenBySkillRow.ToString(), Thrall->TakenLevelFactorOnCreatures,
							*Other->TakenBySkillRow.ToString(), Other->TakenLevelFactorOnCreatures));

	TestEqual(TEXT("set-up: the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("set-up: the thrall is commanded by the player"), UCataclysmCommand::CommanderOf(Thrall) == Scene.Character);
	TestEqual(TEXT("**the thrall still names Subjugate as the skill that took it**"), Thrall->TakenBySkillRow, TakingRow);
	TestEqual(TEXT("**and still carries its level factor at the take**"), Thrall->TakenLevelFactorOnCreatures,
			  LevelTenFactor, 1.0e-5f);
	TestTrue(TEXT("CONTROL: the creature beside it names no skill"), Other->TakenBySkillRow.IsNone());
	TestEqual(TEXT("CONTROL: and carries a factor of 1"), Other->TakenLevelFactorOnCreatures, 1.0f);
	return true;
}

/**
 * THE IMPS A TAKEN GATEKEEPER CALLED COME BACK ON THE PLAYER'S SIDE. Until 2026-12-21 a save named only the creatures the
 * player commands itself, so a load put these Imps back as the player's enemies, on the list that holds the stairs shut.
 *
 * Two Gatekeepers are taken on a dungeon's second floor and each calls its Imps; then the second dies. After a save, and
 * a load in another world, every Imp is on the player's side, is not one of the floor's enemies and pays nothing. The
 * living Gatekeeper's belong to it again and count toward the most it may have alive, so its next two calls bring it to
 * that number and no further. The dead one's belong to nobody, as before the save. One Imp is hurt first, and comes back
 * as hurt as it was.
 *
 * THE CONTROL: the floor's own creatures come back on its list, as many as stood there. Prints "THRALL FOLLOWERS LOAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallFollowerSaveTest,
	"Cataclysm.ThrallFollowerSave.ATakenGatekeepersImpsComeBackOnThePlayersSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmThrallFollowerSaveTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;
	constexpr float HurtTo = 7.0f;
	constexpr int32 ACall = Gatekeeper_t::CallTheDamnedCount;
	constexpr int32 MostAlive = Gatekeeper_t::CallTheDamnedMaxAlive;
	const auto Call = [](Gatekeeper_t& One)
	{
		One.UseEnemyAbility(Gatekeeper_t::CallTheDamnedAbility, nullptr, One.GetActorLocation());
	};

	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	const bool bSaved = SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved,
									   ECataclysmType::None, [&](FDungeonScene& Scene)
	{
		const auto Take = [&Scene](float AlongCm) -> Gatekeeper_t*
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Gatekeeper_t* One = Scene.Base.World->SpawnActor<Gatekeeper_t>(
				Gatekeeper_t::StaticClass(), Scene.Base.Character->GetActorLocation() + FVector(AlongCm, 0.0f, 0.0f),
				FRotator::ZeroRotator, Spawn);
			return One && UCataclysmCommand::Subjugate(Scene.Base.Character, One) ? One : nullptr;
		};
		Gatekeeper_t* Lives = Take(300.0f);
		Gatekeeper_t* Dies = Take(-300.0f);
		if (!TestNotNull(TEXT("set-up: the player took a Gatekeeper"), Lives)
			|| !TestNotNull(TEXT("set-up: and another"), Dies))
		{
			return false;
		}
		Call(*Lives);
		Call(*Dies);
		if (!TestEqual(TEXT("set-up: the first called its Imps"), Lives->ImpsStillAlive(), ACall)
			|| !TestEqual(TEXT("set-up: and the second"), Dies->ImpsStillAlive(), ACall))
		{
			return false;
		}
		ACataclysmImpCharacter* Hurt = Lives->CalledImps[0].Get();
		if (UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Hurt))
		{
			Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), HurtTo);
		}
		UCataclysmSkillEffects::ReduceHealthDirectly(Dies, Dies, 1.0e9f);
		return TestEqual(TEXT("set-up: one Imp of the first was hurt"), Hurt ? HealthOfActor(*Hurt) : -1.0f, HurtTo, 0.01f)
			&& TestTrue(TEXT("set-up: the second Gatekeeper died"), UCataclysmSkillEffects::IsDead(Dies))
			&& TestFalse(TEXT("set-up: and the first did not"), UCataclysmSkillEffects::IsDead(Lives));
	});
	if (!bSaved
		|| !TestEqual(TEXT("set-up: the save holds the floor's creatures, the living Gatekeeper and every Imp"),
					  Saved.CreaturesSaved, Saved.StandingWhenSaved + 1 + 2 * ACall))
	{
		return false;
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);

	Gatekeeper_t* Loaded = nullptr;
	int32 Taken = 0;
	for (TActorIterator<Gatekeeper_t> It(Scene.Base.World); It; ++It)
	{
		if (IsValid(*It) && UCataclysmCommand::CommanderOf(*It) == Scene.Base.Character)
		{
			Loaded = *It;
			++Taken;
		}
	}
	if (!TestEqual(TEXT("set-up: the load put the character and its run back"),
				   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded))
		|| !TestEqual(TEXT("set-up: and the one living Gatekeeper, the player's"), Taken, 1) || Loaded == nullptr)
	{
		return false;
	}

	/** The world's Imps on the player's side: of the loaded Gatekeeper, of nobody, and what each is to the floor. */
	struct FImps
	{
		int32 OfTheGatekeeper = 0;
		int32 OfNobody = 0;
		int32 Hostile = 0;
		int32 OnTheFloorsList = 0;
		int32 Paying = 0;
		int32 AsHurt = 0;
	};
	const auto Count = [&Scene, Loaded, HurtTo]()
	{
		FImps Out;
		for (TActorIterator<ACataclysmImpCharacter> It(Scene.Base.World); It; ++It)
		{
			ACataclysmImpCharacter* Imp = *It;
			if (!IsValid(Imp) || UCataclysmTeams::TeamOf(Imp) != UCataclysmTeams::TeamOf(Scene.Base.Character))
			{
				continue;
			}
			const AActor* Commander = UCataclysmCommand::CommanderOf(Imp);
			Out.OfTheGatekeeper += Commander == Loaded ? 1 : 0;
			Out.OfNobody += Commander == nullptr ? 1 : 0;
			Out.Hostile += UCataclysmTargeting::IsHostileTo(Imp, Scene.Base.Character) ? 1 : 0;
			Out.OnTheFloorsList += Scene.Mode->FloorEnemies.Contains(Imp) ? 1 : 0;
			Out.Paying += Imp->PaysForItsDeath() ? 1 : 0;
			Out.AsHurt += FMath::IsNearlyEqual(HealthOfActor(*Imp), HurtTo, 0.01f) ? 1 : 0;
		}
		return Out;
	};
	const FImps Back = Count();
	const int32 FloorsOwn = UnruledStanding(*Scene.Mode).Num();
	Call(*Loaded);
	const int32 AfterOne = Count().OfTheGatekeeper;
	Call(*Loaded);
	const int32 AfterTwo = Count().OfTheGatekeeper;

	AddInfo(FString::Printf(TEXT("THRALL FOLLOWERS LOAD: %s (%s); on the player's side %d Imps of its Gatekeeper and %d of "
								 "nobody, %d hostile, %d on the floor's list, %d paying, %d as hurt as it was; the floor's "
								 "own %d of %d; %d after one more call, %d after two"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Back.OfTheGatekeeper, Back.OfNobody,
							Back.Hostile, Back.OnTheFloorsList, Back.Paying, Back.AsHurt, FloorsOwn,
							Saved.StandingWhenSaved, AfterOne, AfterTwo));

	TestEqual(TEXT("**the living Gatekeeper's Imps are on the player's side and its own**"), Back.OfTheGatekeeper, ACall);
	TestEqual(TEXT("**the dead one's are on the player's side and nobody's**"), Back.OfNobody, ACall);
	TestEqual(TEXT("none is hostile to the player"), Back.Hostile, 0);
	TestEqual(TEXT("none is on the list that holds the stairs shut"), Back.OnTheFloorsList, 0);
	TestEqual(TEXT("and none pays for its death"), Back.Paying, 0);
	TestEqual(TEXT("the hurt one came back as hurt as it was"), Back.AsHurt, 1);
	TestEqual(TEXT("CONTROL: the floor's own creatures, and no more, are on its list"), FloorsOwn,
			  Saved.StandingWhenSaved);
	TestEqual(TEXT("its next call adds up to the most alive, those that came back counted"), AfterOne, MostAlive);
	TestEqual(TEXT("and one more adds none"), AfterTwo, MostAlive);
	return true;
}

// ---------------------------------------------------------------------------
// The walk's state held for creatures
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** Group 2's walk fields, on one line. */
	FString CreatureWalkLine(const FCataclysmSavedWalk& Walk)
	{
		auto Echoes = [](const TArray<FCataclysmSavedEcho>& List)
		{
			FString Out;
			for (const FCataclysmSavedEcho& One : List)
			{
				Out += FString::Printf(TEXT("%s/%d/%d,"), *One.Kind.ToString(), One.Rung, One.Attack);
			}
			return Out;
		};
		FString Potions;
		for (const float Charges : Walk.CorruptedStalkerPotionCharges)
		{
			Potions += FString::Printf(TEXT("%.0f,"), Charges);
		}
		return FString::Printf(TEXT("stalker %s %s %.2f [%s] echoes this [%s] last [%s] walked %.1f"),
							   Walk.bCorruptedStalkerHasHunted ? TEXT("hunted") : TEXT("not-hunted"),
							   Walk.bCorruptedStalkerSlain ? TEXT("slain") : TEXT("standing"),
							   Walk.CorruptedStalkerHealthShare, *Potions, *Echoes(Walk.EchoesThisFloor),
							   *Echoes(Walk.EchoesFromLastFloor), Walk.MetresWalkedSinceCleanse);
	}

	FCataclysmSavedEcho AnEcho(ECataclysmDungeonCreature Kind, int32 Rung, int32 Attack)
	{
		FCataclysmSavedEcho Echo;
		Echo.Kind = FName(CataclysmDungeonCreatureName(Kind));
		Echo.Rung = Rung;
		Echo.Attack = Attack;
		return Echo;
	}

	/** Every Group 1 counter set, and Group 2's fields set to values no other holds. */
	FCataclysmSavedWalk EveryCreatureFieldSet()
	{
		FCataclysmSavedWalk Walk = EveryFieldSet();
		Walk.bCorruptedStalkerHasHunted = true;
		Walk.bCorruptedStalkerSlain = false;
		Walk.CorruptedStalkerHealthShare = 0.65f;
		Walk.CorruptedStalkerPotionCharges = {25.0f, 15.0f, 5.0f, 0.0f};
		Walk.EchoesThisFloor = {AnEcho(ECataclysmDungeonCreature::Brute, 2, 1),
								AnEcho(ECataclysmDungeonCreature::Imp, 0, -2)};
		Walk.EchoesFromLastFloor = {AnEcho(ECataclysmDungeonCreature::Hellhound, 1, 0)};
		Walk.MetresWalkedSinceCleanse = 37.5f;
		return Walk;
	}

	/** A creature's maximum health and attack damage. */
	FString CreatureFigures(const ACataclysmEnemyCharacter& Creature)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Creature);
		return FString::Printf(TEXT("max %.1f damage %.1f"),
							   Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f,
							   Abilities ? Abilities->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute()) : -1.0f);
	}
}

/**
 * The walk's state held for creatures that needs no creature identity comes back with the run: the Corrupted
 * Stalker's hunt, Echoes of the Past's two lists, and Nihil's Embrace's metres walked since the last cleanse. Issue
 * #753, Group 2. THE CONTROL is the loading dungeon's walk before the load.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadWalkCreaturesTest,
	"Cataclysm.SaveLoad.AWalksCreatureStateComesBackFromALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadWalkCreaturesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FCataclysmSavedWalk Set = EveryCreatureFieldSet();
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		if (!TestTrue(TEXT("set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}
		Scene.Mode->RestoreWalkState(Set);
		if (!TestEqual(TEXT("set-up: the walk holds every creature field set"),
					   CreatureWalkLine(Scene.Mode->WalkStateNow()), CreatureWalkLine(Set)))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const bool bOtherBefore = CreatureWalkLine(Scene.Mode->WalkStateNow()) != CreatureWalkLine(Set);
	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const FString After = CreatureWalkLine(Scene.Mode->WalkStateNow());

	AddInfo(FString::Printf(TEXT("LOAD WALK CREATURES: %s (%s); %s; saved '%s'; loaded '%s'"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							After == CreatureWalkLine(Set) ? TEXT("every field matches") : TEXT("the fields DIFFER"),
							*CreatureWalkLine(Set), *After));

	TestTrue(TEXT("CONTROL: before the load the dungeon's walk held other values"), bOtherBefore);
	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the walk's state held for creatures came back"), After, CreatureWalkLine(Set));
	return true;
}

/**
 * A creature holding Soul Harvest's souls, and the boss Nothing Is Forgotten fed, come back as what they were: the
 * souls held and their figures, and the void's boss with its figures, its health not given twice. Issue #753, Group 2.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadCreatureRolesTest,
	"Cataclysm.SaveLoad.ACreaturesHeldSoulsAndTheFedBossComeBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadCreatureRolesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString HolderSaved;
	FString BossSaved;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		if (!TestTrue(TEXT("set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
		{
			return false;
		}
		const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
		if (!TestTrue(TEXT("set-up: the floor has two creatures"), Standing.Num() >= 2))
		{
			return false;
		}

		// THE VOID'S FIGURES FIRST, through the walk, then the two roles through the restore's own call, which is
		// how a rule's state is put on a creature from outside the rule.
		FCataclysmSavedWalk Walk = Scene.Mode->WalkStateNow();
		Walk.NothingIsForgottenHealth = 400.0f;
		Walk.NothingIsForgottenDamage = 50.0f;
		Walk.NothingIsForgottenHealthGiven = 400.0f;
		Walk.NothingIsForgottenDamageGiven = 12.0f;
		Scene.Mode->RestoreWalkState(Walk);
		FCataclysmSavedCreature Holder;
		Holder.SoulHarvestSouls = 3;
		Scene.Mode->RestoreCreatureRoles(*Standing[0], Holder);
		FCataclysmSavedCreature Boss;
		Boss.bFedByNothingIsForgotten = true;
		Scene.Mode->RestoreCreatureRoles(*Standing[1], Boss);

		HolderSaved = FString::Printf(TEXT("%s at %.0f %.0f"), *CreatureFigures(*Standing[0]),
									  Standing[0]->GetActorLocation().X, Standing[0]->GetActorLocation().Y);
		BossSaved = FString::Printf(TEXT("%s at %.0f %.0f"), *CreatureFigures(*Standing[1]),
									Standing[1]->GetActorLocation().X, Standing[1]->GetActorLocation().Y);
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	FString HolderAfter = TEXT("(no creature holds souls)");
	FString BossAfter = TEXT("(no boss)");
	int32 SoulsAfter = 0;
	for (ACataclysmEnemyCharacter* Creature : UnruledStanding(*Scene.Mode))
	{
		int32 Souls = 0;
		float HealthAdded = 0.0f;
		Scene.Mode->SoulHarvestHeldBy(Creature, Souls, HealthAdded);
		if (Souls > 0)
		{
			SoulsAfter = Souls;
			HolderAfter = FString::Printf(TEXT("%s at %.0f %.0f"), *CreatureFigures(*Creature),
										  Creature->GetActorLocation().X, Creature->GetActorLocation().Y);
		}
		if (Scene.Mode->IsTheVoidsBoss(Creature))
		{
			BossAfter = FString::Printf(TEXT("%s at %.0f %.0f"), *CreatureFigures(*Creature),
										Creature->GetActorLocation().X, Creature->GetActorLocation().Y);
		}
	}

	AddInfo(FString::Printf(TEXT("LOAD SOULS: %s (%s); %d souls held after the load; the holder saved %s, loaded %s; "
								 "the boss saved %s, loaded %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, SoulsAfter, *HolderSaved,
							*HolderAfter, *BossSaved, *BossAfter));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the creature still holds its 3 souls"), SoulsAfter, 3);
	TestEqual(TEXT("with the figures they gave it"), HolderAfter, HolderSaved);
	TestEqual(TEXT("and the void's boss is the void's boss, its health not given twice"), BossAfter, BossSaved);
	return true;
}

/**
 * A Soul Harvest soul still floating when the game saves comes back given to the creature it was bound for: a new world
 * loaded from the save holds that creature with one soul and the figures the soul's arrival gave it in the saving world.
 * Issue #1671, ruled 2026-11-17: the save counts a floating soul as arrived (`SoulHarvestHeldBy`), and the soul itself
 * is not saved.
 *
 * THE LOAD ORDER IS WHAT THIS GUARDS AS WELL. `RestoreCreatureRoles` takes the record's health added off the loaded
 * maximum and treats the attack damage and the all-resistance as holding no soul's share, which is right only because
 * `FCataclysmSaveApply::CreatureInto` rebuilds both from the creature's own figures (`SetAttackDamage` with the saved
 * starting damage, the archetype's resistance) and writes the saved maximum, which holds the souls' health. A share
 * counted twice or lost on either side would make the loaded figures differ from the arrived ones.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadFloatingSoulTest,
	"Cataclysm.SaveLoad.ASoulStillFloatingAtASaveComesBackGivenToItsDemon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadFloatingSoulTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	// MAXIMUM, HEALTH, ATTACK DAMAGE AND ALL-RESISTANCE: the four figures a soul moves.
	auto SoulFigures = [](const ACataclysmEnemyCharacter& Creature)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Creature);
		if (!Abilities)
		{
			return FString(TEXT("(no ability system)"));
		}
		return FString::Printf(
			TEXT("max %.1f health %.1f damage %.1f resistance %.1f at %.0f %.0f"),
			Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()),
			Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()),
			Abilities->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute()),
			Abilities->GetNumericAttribute(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute()),
			Creature.GetActorLocation().X, Creature.GetActorLocation().Y);
	};

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString OwnFigures;
	FString ArrivedFigures;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		if (!TestTrue(TEXT("set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
		{
			return false;
		}
		const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
		if (!TestTrue(TEXT("set-up: the floor has a creature"), Standing.Num() >= 1)
			|| !TestTrue(TEXT("set-up: and a soul may feed it, a hostile Demonic creature"),
						 Scene.Mode->SoulHarvestMayFeed(Standing[0])))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Demon = Standing[0];
		OwnFigures = SoulFigures(*Demon);

		// A SOUL RELEASED THREE METRES FROM IT, as a death there releases one, and not yet moved.
		ACataclysmHarvestedSoul* Soul = ACataclysmHarvestedSoul::Release(
			Scene.Mode, Demon->GetActorLocation() + FVector(300.0f, 0.0f, 0.0f), Demon);
		if (!TestNotNull(TEXT("set-up: a soul was released toward it"), Soul)
			|| !TestEqual(TEXT("set-up: and it floats toward it"), Scene.Mode->SoulHarvestSoulsFloatingToward(Demon), 1)
			|| !TestEqual(TEXT("set-up: and the creature holds no soul yet"), Scene.Mode->SoulHarvestSoulsOn(Demon), 0))
		{
			return false;
		}

		// THE SAVE, WITH THE SOUL STILL FLOATING: the death trigger writes both records before it returns.
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());

		// AND THEN, IN THE SAVING WORLD, THE SOUL ARRIVES: what the load must give back.
		int32 Steps = 0;
		while (Soul->Step(0.05f) && Steps < 200)
		{
			++Steps;
		}
		if (!TestTrue(TEXT("set-up: the soul arrived in the saving world"),
					  Soul->HowItEnded() == ECataclysmHarvestedSoulEnd::Arrived)
			|| !TestEqual(TEXT("set-up: and the creature holds it"), Scene.Mode->SoulHarvestSoulsOn(Demon), 1))
		{
			return false;
		}
		ArrivedFigures = SoulFigures(*Demon);
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	int32 Holders = 0;
	int32 SoulsAfter = 0;
	FString LoadedFigures = TEXT("(no creature holds a soul)");
	for (ACataclysmEnemyCharacter* Creature : UnruledStanding(*Scene.Mode))
	{
		if (Scene.Mode->SoulHarvestSoulsOn(Creature) > 0)
		{
			++Holders;
			SoulsAfter = Scene.Mode->SoulHarvestSoulsOn(Creature);
			LoadedFigures = SoulFigures(*Creature);
		}
	}
	TArray<ACataclysmHarvestedSoul*> Floating;
	ACataclysmHarvestedSoul::FloatingIn(Scene.Base.World, nullptr, Floating);

	AddInfo(FString::Printf(TEXT("FLOATING SOUL: %s (%s); own %s; arrived %s; loaded %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, *OwnFigures, *ArrivedFigures,
							*LoadedFigures));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestNotEqual(TEXT("CONTROL: the soul's arrival moved the creature's figures"), ArrivedFigures, OwnFigures);
	TestEqual(TEXT("one creature holds a soul after the load"), Holders, 1);
	TestEqual(TEXT("and it holds the one soul that was floating"), SoulsAfter, 1);
	TestEqual(TEXT("with the figures its arrival gave"), LoadedFigures, ArrivedFigures);
	TestEqual(TEXT("and no soul floats in the loaded world: the soul itself is not saved"), Floating.Num(), 0);
	TestEqual(TEXT("the walk counts the soul as given"), Scene.Mode->SoulHarvestSoulsGiven(), 1);
	return true;
}

// ---------------------------------------------------------------------------
// A restored creature's attack damage
// ---------------------------------------------------------------------------

/**
 * A creature put back from a save is the creature it was: its attack damage, its armour, the starting health its
 * maximum is rebuilt from, and on a dungeon floor the damage multiplier its placement gave it; and an illusion is not
 * saved as a creature at all. Issue #753, Group 2, ruled 2026-10-30. THE FAULTS IT GUARDS, all since #751: nothing saved
 * the damage, the armour or the starting health and the restore set none of them, and an illusion came back real.
 *
 * THE STARTING HEALTH IS CHECKED THROUGH A REBUILD: after the save and after the load, the same
 * `SetCommanderHealthMultiplier(1.5)` call rebuilds each creature's maximum from its starting health, which is what
 * taking a restored creature with `Subjugate` does in play.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadCreatureDamageTest,
	"Cataclysm.SaveLoad.ARestoredCreatureHitsAsHardAsItDid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadCreatureDamageTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	auto Figure = [](const ACataclysmEnemyCharacter& Creature, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Creature);
		return Abilities ? Abilities->GetNumericAttribute(Attribute) : -1.0f;
	};
	auto Line = [&Figure](ACataclysmEnemyCharacter& Creature)
	{
		const float Damage = Figure(Creature, UCataclysmCombatAttributeSet::GetAttackDamageAttribute());
		const float Armour = Figure(Creature, UCataclysmCombatAttributeSet::GetArmorAttribute());
		Creature.SetCommanderHealthMultiplier(1.5f);
		const float Rebuilt = Figure(Creature, UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		return FString::Printf(TEXT("damage %.1f armour %.1f rebuilt max %.1f"), Damage, Armour, Rebuilt);
	};
	auto CreatureAt = [](UWorld* World, const FVector& At) -> ACataclysmEnemyCharacter*
	{
		for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
		{
			if (IsValid(*It) && FVector::Dist2D(It->GetActorLocation(), At) < 1.0f)
			{
				return *It;
			}
		}
		return nullptr;
	};

	// IN A LEVEL WORLD: a Brute given its own damage, armour and starting health, beside an illusion.
	FString LevelSaved = TEXT("(not saved)");
	FString LevelLoaded = TEXT("(not loaded)");
	bool bIllusionSaved = true;
	bool bBesideItSaved = false;
	const FVector LevelAt(700.0f, 300.0f, 100.0f);
	const FVector IllusionAt(-700.0f, 300.0f, 100.0f);
	{
		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		{
			FLoadScene Scene = MakeScene();
			if (!TestTrue(TEXT("level: set-up: the saving world was built"), Scene.IsUsable()))
			{
				if (Scene.World)
				{
					Scene.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(TEXT("Sandbox")), 1);
			auto Brute = [](const FVector& At)
			{
				FCataclysmSavedCreature Record;
				Record.ArchetypeRow = FName(TEXT("Brute"));
				Record.Location = At;
				Record.Health = 100.0f;
				Record.MaxHealth = 100.0f;
				return Record;
			};
			ACataclysmEnemyCharacter* Creature = FCataclysmSaveApply::CreatureInto(*Scene.World, Brute(LevelAt));
			ACataclysmEnemyCharacter* Illusion = FCataclysmSaveApply::CreatureInto(*Scene.World, Brute(IllusionAt));
			if (!TestNotNull(TEXT("level: set-up: the Brute stands"), Creature)
				|| !TestNotNull(TEXT("level: set-up: the illusion stands"), Illusion))
			{
				return false;
			}
			Creature->SetHealth(250.0f);
			Creature->SetArmour(55.0f);
			Creature->SetAttackDamage(37.5f);
			Illusion->SetIsAnIllusion(true);
			Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
			if (const UCataclysmRunSave* Written = Read<UCataclysmRunSave>(Saved.RunSlot()))
			{
				bIllusionSaved = false;
				for (const FCataclysmSavedCreature& Record : Written->Floor.Creatures)
				{
					bIllusionSaved |= FVector::Dist2D(Record.Location, IllusionAt) < 1.0f;
					bBesideItSaved |= FVector::Dist2D(Record.Location, LevelAt) < 1.0f;
				}
			}
			LevelSaved = Line(*Creature);
		}
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("level: set-up: the loading world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character, Saved.CharacterId);
		if (ACataclysmEnemyCharacter* Back = CreatureAt(Scene.World, LevelAt))
		{
			LevelLoaded = Line(*Back);
		}
	}

	// ON A DUNGEON FLOOR: a creature the dungeon placed with its kind's figures, given a placed damage multiplier.
	FString DungeonSaved = TEXT("(not saved)");
	FString DungeonLoaded = TEXT("(not loaded)");
	{
		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		FVector DungeonAt = FVector::ZeroVector;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!TestTrue(TEXT("dungeon: set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
			if (!TestTrue(TEXT("dungeon: set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
				|| !TestTrue(TEXT("dungeon: set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
			{
				return false;
			}
			const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
			if (!TestTrue(TEXT("dungeon: set-up: the floor has a creature"), Standing.Num() > 0))
			{
				return false;
			}
			Standing[0]->SetPlacedDamageMultiplier(0.6f);
			DungeonAt = Standing[0]->GetActorLocation();
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
			DungeonSaved = Line(*Standing[0]);
		}
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("dungeon: set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character, Saved.CharacterId);
		if (ACataclysmEnemyCharacter* Back = CreatureAt(Scene.Base.World, DungeonAt))
		{
			DungeonLoaded = Line(*Back);
		}
	}

	AddInfo(FString::Printf(TEXT("LOAD DAMAGE: in a level, saved %s, loaded %s; on a dungeon floor, saved %s, loaded "
								 "%s; the illusion %s, the creature beside it %s"),
							*LevelSaved, *LevelLoaded, *DungeonSaved, *DungeonLoaded,
							bIllusionSaved ? TEXT("SAVED") : TEXT("not saved"),
							bBesideItSaved ? TEXT("saved") : TEXT("NOT SAVED")));

	TestEqual(TEXT("in a level world the restored creature is the creature it was"), LevelLoaded, LevelSaved);
	TestEqual(TEXT("and on a dungeon floor"), DungeonLoaded, DungeonSaved);
	TestFalse(TEXT("an illusion is not saved as a creature"), bIllusionSaved);
	TestTrue(TEXT("CONTROL: the creature beside it is"), bBesideItSaved);
	return true;
}

namespace CataclysmSaveLoadTest
{
	/** Each rule's placed cells, named, in the order the rule placed them. */
	using FRuleCells = TArray<TPair<FString, TArray<FIntPoint>>>;

	/** The cells some actors stand on, in the order given, leaving out any not standing. */
	template <typename TActor>
	TArray<FIntPoint> CellsOfActors(const ACataclysmDungeonGameMode& Mode, const TArray<TActor*>& Actors)
	{
		TArray<FIntPoint> Cells;
		for (const TActor* Actor : Actors)
		{
			if (IsValid(Actor) && Mode.CurrentFloor)
			{
				Cells.Add(Mode.CurrentFloor->CellOfWorld(Actor->GetActorLocation()));
			}
		}
		return Cells;
	}

	TArray<FIntPoint> CellsOfPoints(const ACataclysmDungeonGameMode& Mode, const TArray<FVector>& Points)
	{
		TArray<FIntPoint> Cells;
		for (const FVector& Point : Points)
		{
			if (Mode.CurrentFloor)
			{
				Cells.Add(Mode.CurrentFloor->CellOfWorld(Point));
			}
		}
		return Cells;
	}

	TArray<FIntPoint> GateCellsOf(const ACataclysmDungeonGameMode& Mode, const TCHAR* RowKey)
	{
		TArray<FIntPoint> Cells;
		for (const FCataclysmFloorShortcut& Shortcut : Mode.GatedShortcutsOf(FName(RowKey)))
		{
			Cells.Append(Shortcut.Gate);
		}
		return Cells;
	}

	/** Every cell a standing pillar or pit covers, sorted: the world's order is not the placement's. */
	TArray<FIntPoint> ObstacleCells(UWorld& World)
	{
		TArray<FIntPoint> Cells;
		for (TActorIterator<ACataclysmFloorObstacle> It(&World); It; ++It)
		{
			if (IsValid(*It))
			{
				Cells.Append(It->CoveredCells());
			}
		}
		Cells.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		return Cells;
	}

	FString CellsText(const TArray<FIntPoint>& Cells)
	{
		FString Text;
		for (const FIntPoint& Cell : Cells)
		{
			Text += FString::Printf(TEXT("(%d,%d)"), Cell.X, Cell.Y);
		}
		return Text;
	}

	/**
	 * THE FIRST FLOOR'S RULES: the objects a choice is made at, and the rules that close cells -- the statues, the
	 * chasms, the Soul Chains gates and the section barriers. Issue #753, Group 3a.
	 */
	TArray<FName> ChoiceAndCellRules()
	{
		using Effects = UCataclysmDungeonModifierEffects;
		return {FName(Effects::ForcedTithesKey), FName(Effects::PactOfTemptationKey),
				FName(Effects::SanctionedPassageKey), FName(Effects::BattlefieldRelicsKey),
				FName(Effects::PandorasBoxKey), FName(Effects::CarrionFeastKey), FName(Effects::InfernalBeaconsKey),
				FName(Effects::WarBannerKey), FName(Effects::GrimTotemsKey), FName(Effects::RealityRiftsKey),
				FName(Effects::LuxuryHoardersKey), FName(Effects::AngelicWardensKey), FName(Effects::ThoseInTheDarkKey),
				FName(Effects::LightforgedWallsKey), FName(Effects::SoulChainsKey)};
	}

	/** THE SECOND FLOOR'S RULES: the creatures and the cells a rule places, and Warzone's points and gates. */
	TArray<FName> CreatureAndZoneRules()
	{
		using Effects = UCataclysmDungeonModifierEffects;
		return {FName(Effects::EternalChorusKey), FName(Effects::NecroticBloomKey), FName(Effects::GoldenSpiresKey),
				FName(Effects::PestilentEmpowermentKey), FName(Effects::PortalUnleashingKey),
				FName(Effects::QuarantineBreachKey), FName(Effects::InfectionBloomKey), FName(Effects::AbyssalRiftsKey),
				FName(Effects::InfestedVeinsKey), FName(Effects::ObsidianSarcophagiKey),
				FName(Effects::WarzoneControlPointsKey)};
	}

	/**
	 * What the given floor's rules placed, read through the game mode's public lists. The Locust shelters, Raw Sewage's
	 * rivers and the Void Parasite's light are drawn as zones on the first beat from cells no public list gives, so they
	 * are not here; each is rebuilt fresh, as ruled.
	 */
	FRuleCells RuleCellsNow(const ACataclysmDungeonGameMode& Mode, bool bChoiceAndCellRules)
	{
		using Effects = UCataclysmDungeonModifierEffects;
		FRuleCells Rules;
		const auto One = [&Mode](ACataclysmFloorObject* Object)
		{
			return CellsOfActors(Mode, TArray<ACataclysmFloorObject*>{Object});
		};
		const auto OneCreature = [&Mode](ACataclysmEnemyCharacter* Creature)
		{
			return CellsOfActors(Mode, TArray<ACataclysmEnemyCharacter*>{Creature});
		};
		if (bChoiceAndCellRules)
		{
			Rules.Emplace(TEXT("tithe altar"), One(Mode.TitheAltarNow()));
			Rules.Emplace(TEXT("pact altar"), One(Mode.PactAltarNow()));
			Rules.Emplace(TEXT("divine gate"), One(Mode.DivineGateNow()));
			Rules.Emplace(TEXT("relics"), CellsOfActors(Mode, Mode.BattlefieldRelicsNow()));
			Rules.Emplace(TEXT("boxes"), CellsOfActors(Mode, Mode.PandorasBoxesNow()));
			Rules.Emplace(TEXT("purification altar"), One(Mode.PurificationAltarNow()));
			Rules.Emplace(TEXT("infernal beacons"), CellsOfActors(Mode, Mode.InfernalBeaconsNow()));
			Rules.Emplace(TEXT("war banner"), One(Mode.WarBannerNow()));
			Rules.Emplace(TEXT("totems"), CellsOfActors(Mode, Mode.GrimTotemsNow()));
			Rules.Emplace(TEXT("reality rifts"), Mode.RealityRiftCellsNow());
			Rules.Emplace(TEXT("hoards"), CellsOfPoints(Mode, Mode.LuxuryHoardsNow()));
			Rules.Emplace(TEXT("statues"), Mode.AngelicStatueCellsStanding());
			Rules.Emplace(TEXT("chasms"), Mode.ThoseInTheDarkChasmCellsNow());
			Rules.Emplace(TEXT("soul chains gates"), GateCellsOf(Mode, Effects::SoulChainsKey));
			Rules.Emplace(TEXT("closed barriers"), Mode.ClosedSectionBarrierCells());
		}
		else
		{
			Rules.Emplace(TEXT("chorus sources"), CellsOfActors(Mode, Mode.EternalChorusSourcesNow()));
			Rules.Emplace(TEXT("bloom flowers"), CellsOfActors(Mode, Mode.NecroticBloomFlowersNow()));
			Rules.Emplace(TEXT("spires"), CellsOfActors(Mode, Mode.GoldenSpiresStanding()));
			Rules.Emplace(TEXT("plague beacons"), CellsOfActors(Mode, Mode.PlagueBeaconsStanding()));
			Rules.Emplace(TEXT("portals"), CellsOfActors(Mode, Mode.VoidPortalsNow()));
			Rules.Emplace(TEXT("quarantine"), OneCreature(Mode.QuarantineNow()));
			Rules.Emplace(TEXT("infection bloom"), OneCreature(Mode.InfectionBloomNow()));
			Rules.Emplace(TEXT("abyssal rifts"), CellsOfActors(Mode, Mode.AbyssalRiftsNow()));
			Rules.Emplace(TEXT("veins"), CellsOfActors(Mode, Mode.InfestedVeinsStanding()));
			Rules.Emplace(TEXT("sarcophagi"), CellsOfActors(Mode, Mode.SarcophagiNow()));
			Rules.Emplace(TEXT("warzone points"), Mode.WarzonePointCellsNow());
			Rules.Emplace(TEXT("warzone gates"), GateCellsOf(Mode, Effects::WarzoneControlPointsKey));
		}
		return Rules;
	}

	/** A dungeon placed by hand as `PlaceADungeonCarrying` places one, of the given sub-type. */
	int32 PlaceADungeonOfSubType(FAutomationTestBase& Test, const FDungeonScene& Scene, const TArray<FName>& Modifiers,
								 ECataclysmDungeonSubType SubType)
	{
		const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, Modifiers);
		if (UCataclysmEmpireRun* Run = Scene.Base.Instance->GetOrBeginEmpireRun())
		{
			for (FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				if (Dungeon.DungeonId == DungeonId)
				{
					Dungeon.SubType = SubType;
				}
			}
		}
		return DungeonId;
	}

	/**
	 * One floor carrying the given rules, saved on floor 2 and loaded into a fresh world: every rule's cells and every
	 * pillar's, before and after. Then the CONTROL, a build of the same floor on another seed. Issue #753, Group 3a.
	 */
	void RoundTripTheRulesOfOneFloor(FAutomationTestBase& Test, const TCHAR* Which, const TArray<FName>& Modifiers,
									 bool bChoiceAndCellRules, bool bToAFloorWithAClosedBarrier)
	{
		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		int32 Floor = 2;
		FRuleCells Before;
		TArray<FIntPoint> PillarsBefore;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, Modifiers);
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying the rules was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
			{
				return;
			}
			// FLOOR 2, OR FOR THE BARRIERS THE FIRST FLOOR FROM 2 WITH A CLOSED SECTION BARRIER, so the barriers' list is
			// not compared empty with empty. Not the last of the dungeon's twenty, which places no altar and no chasm.
			bool bReached = Scene.Mode->GoToFloor(Floor);
			while (bReached && bToAFloorWithAClosedBarrier && Scene.Mode->ClosedSectionBarrierCells().IsEmpty()
				   && Floor < 19)
			{
				bReached = Scene.Mode->GoToFloor(++Floor);
			}
			if (!Test.TestTrue(FString::Printf(TEXT("set-up: the walk reached floor %d"), Floor), bReached)
				|| (bToAFloorWithAClosedBarrier
					&& !Test.TestTrue(TEXT("set-up: a floor from 2 to 19 has a closed section barrier"),
									  !Scene.Mode->ClosedSectionBarrierCells().IsEmpty())))
			{
				return;
			}
			Before = RuleCellsNow(*Scene.Mode, bChoiceAndCellRules);
			PillarsBefore = ObstacleCells(*Scene.Base.World);
			for (const TPair<FString, TArray<FIntPoint>>& Rule : Before)
			{
				Test.TestTrue(FString::Printf(TEXT("set-up: %s placed at least one, so equal is not empty and empty"),
											  *Rule.Key),
							  Rule.Value.Num() > 0);
			}
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		const FRuleCells After = RuleCellsNow(*Scene.Mode, bChoiceAndCellRules);
		const TArray<FIntPoint> PillarsAfter = ObstacleCells(*Scene.Base.World);

		FString Counts;
		for (int32 Index = 0; Index < Before.Num(); ++Index)
		{
			const int32 Loaded = After.IsValidIndex(Index) ? After[Index].Value.Num() : -1;
			const bool bSame = After.IsValidIndex(Index) && CellsText(After[Index].Value) == CellsText(Before[Index].Value);
			Counts += FString::Printf(TEXT("%s %d/%d%s; "), *Before[Index].Key, Before[Index].Value.Num(), Loaded,
									  bSame ? TEXT("") : TEXT(" DIFFER"));
		}
		Test.AddInfo(FString::Printf(TEXT("LOAD REBUILD %s on floor %d: %s (%s); %spillar cells %d/%d%s"), Which, Floor,
									 FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, *Counts,
									 PillarsBefore.Num(), PillarsAfter.Num(),
									 CellsText(PillarsAfter) == CellsText(PillarsBefore) ? TEXT("") : TEXT(" DIFFER")));

		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestEqual(TEXT("set-up: the same rules were read after the load"), After.Num(), Before.Num());
		for (int32 Index = 0; Index < Before.Num() && Index < After.Num(); ++Index)
		{
			Test.TestEqual(FString::Printf(TEXT("%s: the same cells in the same order"), *Before[Index].Key),
						   CellsText(After[Index].Value), CellsText(Before[Index].Value));
		}
		Test.TestEqual(TEXT("and every pillar and pit stands where it stood"), CellsText(PillarsAfter),
					   CellsText(PillarsBefore));

		// THE CONTROL: the same floor built on another seed places at least one rule's objects elsewhere, so the lists
		// above are the seed's and not the same for any floor.
		Scene.Mode->DungeonSeed += 7919;
		bool bAnotherSeedDiffers = false;
		if (Scene.Mode->GoToFloor(Floor))
		{
			const FRuleCells Other = RuleCellsNow(*Scene.Mode, bChoiceAndCellRules);
			for (int32 Index = 0; Index < Before.Num() && Index < Other.Num(); ++Index)
			{
				bAnotherSeedDiffers |= CellsText(Other[Index].Value) != CellsText(Before[Index].Value);
			}
		}
		Test.TestTrue(TEXT("CONTROL: another seed places at least one rule's objects elsewhere"), bAnotherSeedDiffers);
	}
}

/**
 * A rebuilt floor places every rule's objects, and the pillars and pits, on the cells and in the order it placed them
 * before the save, which is what a save keyed by rule and placement index rests on. Issue #753, Group 3a, ruled
 * 2026-10-30. Two floors, the rules shared between them. Each prints "LOAD REBUILD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRebuildOrderTest,
	"Cataclysm.SaveLoad.AFloorsRuleObjectsAreRebuiltInTheSameOrderByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRebuildOrderTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	RoundTripTheRulesOfOneFloor(*this, TEXT("choices and cells"), ChoiceAndCellRules(), /*bChoiceAndCellRules=*/true,
								/*bToAFloorWithAClosedBarrier=*/true);
	RoundTripTheRulesOfOneFloor(*this, TEXT("creatures and zones"), CreatureAndZoneRules(),
								/*bChoiceAndCellRules=*/false, /*bToAFloorWithAClosedBarrier=*/false);
	return true;
}

/**
 * A Horde arena saved on its third wave comes back as that arena with its objects. The load builds a floor at
 * `StartPlay` first, and the same-arena flag alone kept that floor's geometry and placed none of the arena's objects.
 * Issue #753, Group 3a. Prints "LOAD HORDE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadHordeArenaTest,
	"Cataclysm.SaveLoad.AHordeArenaLoadedPastItsFirstWaveIsTheArenaWithItsObjects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadHordeArenaTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	const TArray<FName> ArenaRules = {FName(Effects::EternalChorusKey), FName(Effects::NecroticBloomKey),
									  FName(Effects::GoldenSpiresKey), FName(Effects::PortalUnleashingKey)};
	const auto ArenaText = [](const ACataclysmDungeonGameMode& Mode)
	{
		const FCataclysmFloorPlan& Plan = Mode.CurrentFloor->GetPlan();
		return FString::Printf(TEXT("%d x %d entrance %s"), Plan.Width, Plan.Height, *Plan.Entrance.ToString());
	};
	const auto ObjectsText = [](const ACataclysmDungeonGameMode& Mode)
	{
		return FString::Printf(TEXT("chorus %s bloom %s spires %s portals %s"),
							   *CellsText(CellsOfActors(Mode, Mode.EternalChorusSourcesNow())),
							   *CellsText(CellsOfActors(Mode, Mode.NecroticBloomFlowersNow())),
							   *CellsText(CellsOfActors(Mode, Mode.GoldenSpiresStanding())),
							   *CellsText(CellsOfActors(Mode, Mode.VoidPortalsNow())));
	};

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString ArenaSaved;
	FString ObjectsSaved;
	int32 EachSaved = 0;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonOfSubType(*this, Scene, ArenaRules, ECataclysmDungeonSubType::Horde);
		if (!TestTrue(TEXT("set-up: a Horde dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the second wave walked in"), Scene.Mode->GoToFloor(2))
			|| !TestTrue(TEXT("set-up: and the third"), Scene.Mode->GoToFloor(3))
			|| !TestTrue(TEXT("set-up: it is a wave in the same arena"), Scene.Mode->FloorBrief.bSameArenaAsLastFloor))
		{
			return false;
		}
		ArenaSaved = ArenaText(*Scene.Mode);
		ObjectsSaved = ObjectsText(*Scene.Mode);
		EachSaved = FMath::Min(FMath::Min(Scene.Mode->EternalChorusSourcesNow().Num(),
										  Scene.Mode->NecroticBloomFlowersNow().Num()),
							   FMath::Min(Scene.Mode->GoldenSpiresStanding().Num(), Scene.Mode->VoidPortalsNow().Num()));
		if (!TestTrue(TEXT("set-up: each of the four rules placed an object in the arena"), EachSaved > 0))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE START'S FLOOR IS ANOTHER SHAPE, so keeping it cannot pass for the arena.
	const FString ArenaAtTheStart = ArenaText(*Scene.Mode);
	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const FString ArenaLoaded = ArenaText(*Scene.Mode);
	const FString ObjectsLoaded = ObjectsText(*Scene.Mode);

	AddInfo(FString::Printf(TEXT("LOAD HORDE: %s (%s); the start's floor %s; saved on wave 3 the arena %s, loaded %s; "
								 "saved %s; loaded %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, *ArenaAtTheStart, *ArenaSaved,
							*ArenaLoaded, *ObjectsSaved, *ObjectsLoaded));

	TestNotEqual(TEXT("set-up: the floor the start built is not the arena's shape"), ArenaAtTheStart, ArenaSaved);
	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the arena is the one saved"), ArenaLoaded, ArenaSaved);
	TestEqual(TEXT("and its objects stand where they stood"), ObjectsLoaded, ObjectsSaved);
	return true;
}

namespace CataclysmSaveLoadTest
{
	/** What a Horde dungeon's last wave looked like when saved, and after it was loaded and given time to arrive. */
	struct FLastHordeWaveLoaded
	{
		bool bSetUp = false;
		FCataclysmLoadReport Report;
		int32 DungeonId = INDEX_NONE;
		int32 Floors = 0;
		int32 DungeonIdLoaded = INDEX_NONE;
		int32 FloorLoaded = 0;
		/** Living creatures not of the last wave when saved: an earlier wave's, which a load must not take away. */
		int32 OthersSaved = 0;
		int32 OthersLoaded = 0;
		int32 WaveArrivingAtTheLoad = 0;
		int32 WaveStandingAtTheLoad = 0;
		/** The last wave standing and still to arrive, after the load and 32 ticks. */
		int32 WaveStanding = 0;
		int32 WaveArriving = 0;
		bool bStairwellSaved = false;
		bool bStairwellLoaded = false;
	};

	/** Living creatures that are not in the current wave, so neither the wave a load sends in nor its stairwell. */
	int32 LivingOutsideTheWave(UWorld& World, const ACataclysmDungeonGameMode& Mode)
	{
		int32 Out = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			if (IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) && !Mode.CurrentWave.Contains(*It))
			{
				++Out;
			}
		}
		return Out;
	}

	bool HordeStairwellStands(const ACataclysmDungeonGameMode& Mode)
	{
		return IsValid(Mode.Stairs) && Mode.Stairs->IsWatching();
	}

	/**
	 * A Horde dungeon entered and taken to its last wave, the wave killed as it arrives until the stairwell opens when
	 * `bClearIt` and left standing when not, saved, then loaded into a fresh world and ticked 32 times killing nothing.
	 * Issue #3205.
	 */
	FLastHordeWaveLoaded SaveAndLoadTheLastHordeWave(FAutomationTestBase& Test, bool bClearIt)
	{
		FLastHordeWaveLoaded Out;
		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return Out;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			Out.DungeonId = PlaceADungeonOfSubType(Test, Scene, {}, ECataclysmDungeonSubType::Horde);
			const UCataclysmEmpireRun* Run = Scene.Base.Instance->GetOrBeginEmpireRun();
			const FCataclysmDungeon* Dungeon = Run ? Run->FindDungeon(Out.DungeonId) : nullptr;
			Out.Floors = Dungeon ? Dungeon->Floors : 0;
			// A THIN WAVE, as the dungeon mode's Horde tests use, so it is quick to kill.
			Scene.Mode->EnemyScale = 0.1f;
			// STRAIGHT TO THE LAST WAVE: `GoToFloor` puts the rest of wave 1 down at once when called directly, and
			// those creatures stay, as an earlier wave's survivors do. They are what `OthersSaved` counts.
			if (!Test.TestTrue(TEXT("set-up: a Horde dungeon was placed"), Out.DungeonId != INDEX_NONE && Out.Floors > 1)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(Out.DungeonId))
				|| !Test.TestTrue(TEXT("set-up: its last wave walked in"), Scene.Mode->GoToFloor(Out.Floors))
				|| !Test.TestTrue(TEXT("set-up: it is the last wave"), Scene.Mode->IsOnTheLastFloor()))
			{
				return Out;
			}

			if (bClearIt)
			{
				// KILLED AS IT ARRIVES, until the stairwell opens. The bound is far above what any wave takes.
				for (int32 Step = 0; Step < 2000 && !HordeStairwellStands(*Scene.Mode); ++Step)
				{
					for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->CurrentWave)
					{
						if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy.Get()))
						{
							if (UAbilitySystemComponent* Abilities = Enemy->GetAbilitySystemComponent())
							{
								Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
																   0.0f);
							}
						}
					}
					++GFrameCounter;
					Scene.Mode->Tick(ACataclysmDungeonGameMode::WaveGroupMinGapSeconds);
				}
				if (!Test.TestTrue(TEXT("set-up: the last wave was cleared and the stairwell opened"),
								   HordeStairwellStands(*Scene.Mode)))
				{
					return Out;
				}
			}
			Out.bStairwellSaved = HordeStairwellStands(*Scene.Mode);
			Out.OthersSaved = LivingOutsideTheWave(*Scene.Base.World, *Scene.Mode);
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return Out;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// THE SAME SCALE AS THE SAVING WORLD, before the load: the load rebuilds the floor's wave at the scale it finds,
		// and a save part way in keeps how many of that wave had been tried. In play both are the same setting. Issue
		// #3213.
		Scene.Mode->EnemyScale = 0.1f;
		Out.Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character, Saved.CharacterId);
		Out.DungeonIdLoaded = Scene.Mode->EmpireDungeonId;
		Out.FloorLoaded = Scene.Mode->FloorNumber;
		Out.OthersLoaded = LivingOutsideTheWave(*Scene.Base.World, *Scene.Mode);
		Out.WaveArrivingAtTheLoad = Scene.Mode->CreaturesStillArriving();
		Out.WaveStandingAtTheLoad = Scene.Mode->WaveStillAlive();

		// AND TIME TO ARRIVE, killing nothing: a wave that is coming comes in this.
		for (int32 Step = 0; Step < 32; ++Step)
		{
			++GFrameCounter;
			Scene.Mode->Tick(ACataclysmDungeonGameMode::WaveGroupMaxGapSeconds);
		}
		Out.WaveArriving = Scene.Mode->CreaturesStillArriving();
		Out.WaveStanding = Scene.Mode->WaveStillAlive();
		Out.bStairwellLoaded = HordeStairwellStands(*Scene.Mode);
		Out.bSetUp = true;
		return Out;
	}

	FString DescribeTheLastHordeWave(const TCHAR* Which, const FLastHordeWaveLoaded& Loaded)
	{
		return FString::Printf(TEXT("%s: %s (%s); dungeon %d floor %d of %d; saved with %d other creatures living and a "
									"stairwell %s; loaded with %d other creatures living; at the load the wave had %d "
									"standing and %d to arrive; after 32 ticks %d standing and %d to arrive; a "
									"stairwell %s"),
							   Which, FCataclysmSaveLoad::Describe(Loaded.Report.Outcome), *Loaded.Report.Why,
							   Loaded.DungeonIdLoaded, Loaded.FloorLoaded, Loaded.Floors, Loaded.OthersSaved,
							   Loaded.bStairwellSaved ? TEXT("standing") : TEXT("not standing"), Loaded.OthersLoaded,
							   Loaded.WaveStandingAtTheLoad, Loaded.WaveArrivingAtTheLoad, Loaded.WaveStanding,
							   Loaded.WaveArriving, Loaded.bStairwellLoaded ? TEXT("stands") : TEXT("DOES NOT STAND"));
	}
}

/**
 * A Horde arena saved after its last wave was cleared, with the stairwell out standing, loads as a cleared arena with
 * its stairwell: the last wave does not walk in again, and the creatures living when it was saved still live. Issue
 * #3205, which made a cleared arena a place the player stays in and so a place a save can be taken. Prints "LOAD
 * CLEARED ARENA".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadClearedHordeArenaTest,
	"Cataclysm.SaveLoad.AHordeArenaSavedAfterItsLastWaveLoadsClearedWithItsStairwell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadClearedHordeArenaTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FLastHordeWaveLoaded Loaded = SaveAndLoadTheLastHordeWave(*this, /*bClearIt=*/true);
	if (!Loaded.bSetUp)
	{
		return false;
	}
	AddInfo(DescribeTheLastHordeWave(TEXT("LOAD CLEARED ARENA"), Loaded));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Loaded.Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("in the dungeon it was saved in"), Loaded.DungeonIdLoaded, Loaded.DungeonId);
	TestEqual(TEXT("on its last wave"), Loaded.FloorLoaded, Loaded.Floors);
	TestEqual(TEXT("the cleared last wave does not walk in again"), Loaded.WaveStanding + Loaded.WaveArriving, 0);
	TestTrue(TEXT("and the stairwell out stands"), Loaded.bStairwellLoaded);
	TestEqual(TEXT("and every other creature living when saved lives after the load"), Loaded.OthersLoaded,
			  Loaded.OthersSaved);
	return true;
}

/**
 * THE CONTROL: a Horde arena saved on its last wave BEFORE that wave was cleared loads with the wave coming in and no
 * stairwell, so the saved field that says "cleared" is what makes the difference. Issue #3205. Prints "LOAD UNCLEARED
 * ARENA".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadUnclearedHordeArenaTest,
	"Cataclysm.SaveLoad.AHordeArenaSavedBeforeItsLastWaveIsClearedLoadsWithThatWaveComing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadUnclearedHordeArenaTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FLastHordeWaveLoaded Loaded = SaveAndLoadTheLastHordeWave(*this, /*bClearIt=*/false);
	if (!Loaded.bSetUp)
	{
		return false;
	}
	AddInfo(DescribeTheLastHordeWave(TEXT("LOAD UNCLEARED ARENA"), Loaded));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Loaded.Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestFalse(TEXT("set-up: no stairwell stood when it was saved"), Loaded.bStairwellSaved);
	TestEqual(TEXT("on its last wave"), Loaded.FloorLoaded, Loaded.Floors);
	TestTrue(TEXT("the uncleared last wave comes in"), Loaded.WaveStanding + Loaded.WaveArriving > 0);
	TestFalse(TEXT("and no stairwell stands"), Loaded.bStairwellLoaded);
	return true;
}

namespace CataclysmSaveLoadTest
{
	/** How far a Horde wave a test saves part way in should have got. Issue #3213. */
	enum class EHordeWaveSavedAt : uint8
	{
		/** About half of it arrived, one of those killed, the rest still to arrive. */
		PartWayIn,
		/** All of it arrived, one killed: the boundary, since a wave in play has always begun arriving. */
		AllArrived,
	};

	/** What a Horde wave looked like when saved part way in, at the load, and after the load and 32 ticks. */
	struct FHordeWavePartWayIn
	{
		bool bSetUp = false;
		FCataclysmLoadReport Report;
		int32 Floors = 0;
		int32 FloorSaved = 0;
		int32 FloorLoaded = 0;
		/** The wave as the population pass decided it, in the saving world and in the loading world's rebuild. */
		TArray<FCataclysmEnemyPlacement> WaveSaved;
		TArray<FCataclysmEnemyPlacement> WaveRebuilt;
		/** In the saving world, just before the save. */
		int32 OthersSaved = 0;
		int32 StandingSaved = 0;
		int32 ArrivingSaved = 0;
		int32 TakenSaved = 0;
		int32 SpawnedSaved = 0;
		int32 GroupsSaved = 0;
		/** In the loading world, straight after the load. */
		int32 OthersLoaded = 0;
		int32 StandingLoaded = 0;
		int32 ArrivingLoaded = 0;
		int32 TakenLoaded = 0;
		int32 SpawnedLoaded = 0;
		int32 GroupsLoaded = 0;
		int32 RebuildTried = INDEX_NONE;
		int32 RebuildQueued = INDEX_NONE;
		/** After the load and 32 ticks, killing nothing. */
		int32 OthersAfter = 0;
		int32 StandingAfter = 0;
		int32 ArrivingAfter = 0;
		int32 SpawnedAfter = 0;
		/** The next-wave rule, read after the load once all of the wave has arrived (`bJudgeTheNextWave`). */
		bool bJudged = false;
		int32 RestoredStanding = 0;
		int32 SpawnedWhenJudged = 0;
		bool bNextWaveWithOnlyTheRestoredStanding = false;
		bool bNextWaveWithNoneStanding = false;
	};

	void KillForTheTest(ACataclysmEnemyCharacter& Enemy)
	{
		if (UAbilitySystemComponent* Abilities = Enemy.GetAbilitySystemComponent())
		{
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		}
	}

	bool SameWave(const TArray<FCataclysmEnemyPlacement>& A, const TArray<FCataclysmEnemyPlacement>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			if (A[Index].Cell != B[Index].Cell || A[Index].Creature != B[Index].Creature || A[Index].Pack != B[Index].Pack)
			{
				return false;
			}
		}
		return true;
	}

	/**
	 * A Horde dungeon entered and taken to floor `FloorWanted` (the last when INDEX_NONE), its wave let arrive as far as
	 * `SavedAt` says with one of its creatures killed, saved, then loaded into a fresh world WITH THE SAME ENEMY SCALE
	 * set before the load, and ticked 32 times killing nothing. Issue #3213. With `bJudgeTheNextWave`, the loading world
	 * then lets the rest of the wave arrive, kills every creature of it but the ones restored from the save and reads the
	 * next-wave rule, then kills those and reads it again.
	 */
	FHordeWavePartWayIn SaveAndLoadAHordeWavePartWayIn(FAutomationTestBase& Test, int32 FloorWanted,
													   EHordeWaveSavedAt SavedAt, bool bJudgeTheNextWave)
	{
		FHordeWavePartWayIn Out;
		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return Out;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonOfSubType(Test, Scene, {}, ECataclysmDungeonSubType::Horde);
			const UCataclysmEmpireRun* Run = Scene.Base.Instance->GetOrBeginEmpireRun();
			const FCataclysmDungeon* Dungeon = Run ? Run->FindDungeon(DungeonId) : nullptr;
			Out.Floors = Dungeon ? Dungeon->Floors : 0;
			Out.FloorSaved = FloorWanted == INDEX_NONE ? Out.Floors : FloorWanted;
			// A THIN WAVE, as the dungeon mode's Horde tests use, so it is quick to arrive.
			Scene.Mode->EnemyScale = 0.1f;
			if (!Test.TestTrue(TEXT("set-up: a Horde dungeon was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: it has the floor the test saves on, and it is not the first"),
								  Out.FloorSaved > 1 && Out.FloorSaved <= Out.Floors)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
				|| !Test.TestTrue(TEXT("set-up: its wave began walking in"), Scene.Mode->GoToFloor(Out.FloorSaved)))
			{
				return Out;
			}
			Out.WaveSaved = Scene.Mode->WaveAsPopulatedNow();
			const int32 WaveSize = Out.WaveSaved.Num();
			if (!Test.TestTrue(TEXT("set-up: the wave has creatures to arrive"), WaveSize > 2))
			{
				return Out;
			}

			// AS FAR AS ASKED: about half arrived, or all of it.
			const int32 LeaveArriving = SavedAt == EHordeWaveSavedAt::PartWayIn ? WaveSize / 2 : 0;
			for (int32 Step = 0; Step < 400 && Scene.Mode->CreaturesStillArriving() > LeaveArriving; ++Step)
			{
				++GFrameCounter;
				Scene.Mode->Tick(ACataclysmDungeonGameMode::WaveGroupMaxGapSeconds);
			}

			// ONE OF THE ARRIVED KILLED, so what is restored is the wave as it stood and not as it arrived.
			ACataclysmEnemyCharacter* Killed = nullptr;
			for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->CurrentWave)
			{
				if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy.Get()))
				{
					Killed = Enemy.Get();
					break;
				}
			}
			if (!Test.TestNotNull(TEXT("set-up: a creature of the wave stands to be killed"), Killed))
			{
				return Out;
			}
			KillForTheTest(*Killed);
			++GFrameCounter;
			Scene.Mode->Tick(0.0f);

			Out.OthersSaved = LivingOutsideTheWave(*Scene.Base.World, *Scene.Mode);
			Out.StandingSaved = Scene.Mode->WaveStillAlive();
			Out.ArrivingSaved = Scene.Mode->CreaturesStillArriving();
			Out.TakenSaved = Scene.Mode->WavePlacementsTaken();
			Out.SpawnedSaved = Scene.Mode->WaveSpawned;
			Out.GroupsSaved = Scene.Mode->WaveGroupsReleased();
			const bool bAsAsked = SavedAt == EHordeWaveSavedAt::PartWayIn
									  ? Out.ArrivingSaved > 0 && Out.TakenSaved > 0
									  : Out.ArrivingSaved == 0;
			if (!Test.TestTrue(TEXT("set-up: the killed creature is dead"), UCataclysmSkillEffects::IsDead(Killed))
				|| !Test.TestTrue(TEXT("set-up: the wave got as far as the test asks before the save"), bAsAsked)
				|| !Test.TestTrue(TEXT("set-up: some of the wave stands at the save"), Out.StandingSaved > 0))
			{
				return Out;
			}
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return Out;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		// THE SAME SCALE AS THE SAVING WORLD, before the load: the load rebuilds the floor's wave at the scale it finds,
		// and in play both are the same setting.
		Scene.Mode->EnemyScale = 0.1f;
		Out.Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character, Saved.CharacterId);
		Out.FloorLoaded = Scene.Mode->FloorNumber;
		Out.WaveRebuilt = Scene.Mode->WaveAsPopulatedNow();
		Out.OthersLoaded = LivingOutsideTheWave(*Scene.Base.World, *Scene.Mode);
		Out.StandingLoaded = Scene.Mode->WaveStillAlive();
		Out.ArrivingLoaded = Scene.Mode->CreaturesStillArriving();
		Out.TakenLoaded = Scene.Mode->WavePlacementsTaken();
		Out.SpawnedLoaded = Scene.Mode->WaveSpawned;
		Out.GroupsLoaded = Scene.Mode->WaveGroupsReleased();
		Out.RebuildTried = Scene.Mode->WaveTriedByTheRebuildAtTheLoad;
		Out.RebuildQueued = Scene.Mode->WaveQueuedByTheRebuildAtTheLoad;

		TSet<ACataclysmEnemyCharacter*> Restored;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->CurrentWave)
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy.Get()))
			{
				Restored.Add(Enemy.Get());
			}
		}

		// AND TIME TO ARRIVE, killing nothing: what is still coming comes in this.
		for (int32 Step = 0; Step < 32; ++Step)
		{
			++GFrameCounter;
			Scene.Mode->Tick(ACataclysmDungeonGameMode::WaveGroupMaxGapSeconds);
		}
		Out.OthersAfter = LivingOutsideTheWave(*Scene.Base.World, *Scene.Mode);
		Out.StandingAfter = Scene.Mode->WaveStillAlive();
		Out.ArrivingAfter = Scene.Mode->CreaturesStillArriving();
		Out.SpawnedAfter = Scene.Mode->WaveSpawned;

		// AND, TO JUDGE THE NEXT WAVE, THE REST OF THIS ONE: the rule reads a wave only once all of it has arrived. The
		// bound is far above what a wave at this scale takes.
		for (int32 Step = 0; bJudgeTheNextWave && Step < 400 && Scene.Mode->CreaturesStillArriving() > 0; ++Step)
		{
			++GFrameCounter;
			Scene.Mode->Tick(ACataclysmDungeonGameMode::WaveGroupMaxGapSeconds);
		}
		if (bJudgeTheNextWave && Scene.Mode->CreaturesStillArriving() == 0)
		{
			// EVERY CREATURE OF THE WAVE BUT THE RESTORED ONES KILLED, then the rule read; then those killed too.
			Out.RestoredStanding = Restored.Num();
			for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->CurrentWave)
			{
				if (IsValid(Enemy) && !Restored.Contains(Enemy.Get()))
				{
					KillForTheTest(*Enemy);
				}
			}
			++GFrameCounter;
			Scene.Mode->Tick(0.0f);
			Out.SpawnedWhenJudged = Scene.Mode->WaveSpawned;
			// A FLOOR CHANGE COUNTS AS THE NEXT WAVE COMING: the tick above brings it in when the rule says so, and on
			// the new floor the rule reads false again.
			Out.bNextWaveWithOnlyTheRestoredStanding =
				Scene.Mode->ShouldTheNextWaveArrive() || Scene.Mode->FloorNumber > Out.FloorSaved;
			for (ACataclysmEnemyCharacter* Enemy : Restored)
			{
				if (IsValid(Enemy))
				{
					KillForTheTest(*Enemy);
				}
			}
			++GFrameCounter;
			Scene.Mode->Tick(0.0f);
			Out.bNextWaveWithNoneStanding = Scene.Mode->ShouldTheNextWaveArrive() || Scene.Mode->FloorNumber > Out.FloorSaved;
			Out.bJudged = true;
		}
		Out.bSetUp = true;
		return Out;
	}

	FString DescribeTheHordeWavePartWayIn(const TCHAR* Which, const FHordeWavePartWayIn& Loaded)
	{
		return FString::Printf(
			TEXT("%s: %s (%s); floor %d of %d saved, %d loaded; the wave has %d placements, the rebuild's the same: %s. "
				 "SAVED: %d others living, wave %d standing, %d arriving, %d tried, %d arrived, %d groups. "
				 "THE REBUILD at the load had tried %d and queued %d. "
				 "LOADED: %d others living, wave %d standing, %d arriving, %d tried, %d arrived, %d groups. "
				 "AFTER 32 TICKS: %d others living, wave %d standing, %d arriving, %d arrived. "
				 "NEXT WAVE judged %s: %d restored standing of %d arrived, next wave %s; none standing, next wave %s"),
			Which, FCataclysmSaveLoad::Describe(Loaded.Report.Outcome), *Loaded.Report.Why, Loaded.FloorSaved,
			Loaded.Floors, Loaded.FloorLoaded, Loaded.WaveSaved.Num(),
			SameWave(Loaded.WaveSaved, Loaded.WaveRebuilt) ? TEXT("yes") : TEXT("NO"), Loaded.OthersSaved,
			Loaded.StandingSaved, Loaded.ArrivingSaved, Loaded.TakenSaved, Loaded.SpawnedSaved, Loaded.GroupsSaved,
			Loaded.RebuildTried, Loaded.RebuildQueued, Loaded.OthersLoaded, Loaded.StandingLoaded, Loaded.ArrivingLoaded,
			Loaded.TakenLoaded, Loaded.SpawnedLoaded, Loaded.GroupsLoaded, Loaded.OthersAfter, Loaded.StandingAfter,
			Loaded.ArrivingAfter, Loaded.SpawnedAfter, Loaded.bJudged ? TEXT("yes") : TEXT("no"),
			Loaded.RestoredStanding, Loaded.SpawnedWhenJudged,
			Loaded.bNextWaveWithOnlyTheRestoredStanding ? TEXT("arrives") : TEXT("waits"),
			Loaded.bNextWaveWithNoneStanding ? TEXT("arrives") : TEXT("waits"));
	}

	/**
	 * What every part-way-in load must show: the rebuild decided the same wave, and the load put the wave back where it
	 * was, with only what had not arrived still to come. Returns false when the rebuild decided another wave, which the
	 * trim rests on, so the caller stops there.
	 */
	bool TheWaveCameBackWhereItWas(FAutomationTestBase& Test, const FHordeWavePartWayIn& Loaded)
	{
		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Loaded.Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestEqual(TEXT("on the floor it was saved on"), Loaded.FloorLoaded, Loaded.FloorSaved);
		if (!Test.TestTrue(TEXT("THE REBUILD DECIDED THE SAME WAVE, every placement in the same order, which the trim "
								"rests on"),
						   SameWave(Loaded.WaveSaved, Loaded.WaveRebuilt)))
		{
			return false;
		}
		Test.TestEqual(TEXT("the wave's creatures standing at the save stand in the wave after the load"),
					   Loaded.StandingLoaded, Loaded.StandingSaved);
		Test.TestEqual(TEXT("and no other creature stands outside the wave than stood outside it at the save"),
					   Loaded.OthersLoaded, Loaded.OthersSaved);
		Test.TestEqual(TEXT("only what had not arrived at the save is still to arrive"), Loaded.ArrivingLoaded,
					   Loaded.ArrivingSaved);
		Test.TestEqual(TEXT("the wave has tried as many placements as at the save"), Loaded.TakenLoaded,
					   Loaded.TakenSaved);
		Test.TestEqual(TEXT("and counts as many arrived, the next-wave rule's denominator"), Loaded.SpawnedLoaded,
					   Loaded.SpawnedSaved);
		Test.TestEqual(TEXT("and as many groups released"), Loaded.GroupsLoaded, Loaded.GroupsSaved);
		Test.TestTrue(TEXT("after 32 ticks no more of the wave has arrived than its placements allow: the wave does not "
						   "come twice"),
					  Loaded.SpawnedAfter <= Loaded.WaveSaved.Num());
		Test.TestEqual(TEXT("and every one that arrived after the load stands in the wave, on top of the restored"),
					   Loaded.StandingAfter, Loaded.StandingLoaded + (Loaded.SpawnedAfter - Loaded.SpawnedLoaded));
		Test.TestEqual(TEXT("and the creatures outside the wave are still the same number"), Loaded.OthersAfter,
					   Loaded.OthersSaved);
		return true;
	}
}

/**
 * A Horde wave that is not the last, saved with about half of it arrived and one of those killed, loads part way in:
 * the arrived creatures back in the wave, only the rest of it still to walk in, and the wave's count and groups where
 * they were. Issue #3213: until then the load queued the whole wave again on top of the restored creatures. Prints
 * "LOAD MIDDLE WAVE PART WAY IN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadMiddleHordeWavePartWayInTest,
	"Cataclysm.SaveLoad.AHordeWaveSavedPartWayInLoadsPartWayIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadMiddleHordeWavePartWayInTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FHordeWavePartWayIn Loaded =
		SaveAndLoadAHordeWavePartWayIn(*this, /*FloorWanted=*/2, EHordeWaveSavedAt::PartWayIn,
									   /*bJudgeTheNextWave=*/false);
	if (!Loaded.bSetUp)
	{
		return false;
	}
	AddInfo(DescribeTheHordeWavePartWayIn(TEXT("LOAD MIDDLE WAVE PART WAY IN"), Loaded));
	if (!TheWaveCameBackWhereItWas(*this, Loaded))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it is not the last wave"), Loaded.FloorSaved < Loaded.Floors);
	TestEqual(TEXT("and the rest of the wave walks in"), Loaded.ArrivingAfter, 0);
	return true;
}

/**
 * The same on the last wave, saved before it was cleared: its arrived creatures come back in it and only the rest of
 * it walks in, not the whole last wave again. Issue #3213; #3211's control measured 45 walking in on top of the
 * restored ones. Prints "LOAD LAST WAVE PART WAY IN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadLastHordeWavePartWayInTest,
	"Cataclysm.SaveLoad.AHordeLastWaveSavedPartWayInLoadsPartWayIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadLastHordeWavePartWayInTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FHordeWavePartWayIn Loaded = SaveAndLoadAHordeWavePartWayIn(
		*this, /*FloorWanted=*/INDEX_NONE, EHordeWaveSavedAt::PartWayIn, /*bJudgeTheNextWave=*/false);
	if (!Loaded.bSetUp)
	{
		return false;
	}
	AddInfo(DescribeTheHordeWavePartWayIn(TEXT("LOAD LAST WAVE PART WAY IN"), Loaded));
	if (!TheWaveCameBackWhereItWas(*this, Loaded))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it is the last wave"), Loaded.FloorSaved, Loaded.Floors);
	TestEqual(TEXT("and the rest of the wave walks in"), Loaded.ArrivingAfter, 0);
	return true;
}

/**
 * THE BOUNDARY: a Horde wave saved with all of it arrived loads with nothing still to walk in, rather than the whole
 * wave queued again. A wave saved before any of it arrived cannot happen in play, because the call that begins a wave
 * puts its first creatures down, so this end is the one a test can reach. Issue #3213. Prints "LOAD WAVE ALL ARRIVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadHordeWaveAllArrivedTest,
	"Cataclysm.SaveLoad.AHordeWaveSavedWithAllOfItArrivedLoadsWithNoneToCome",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadHordeWaveAllArrivedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FHordeWavePartWayIn Loaded = SaveAndLoadAHordeWavePartWayIn(
		*this, /*FloorWanted=*/2, EHordeWaveSavedAt::AllArrived, /*bJudgeTheNextWave=*/false);
	if (!Loaded.bSetUp)
	{
		return false;
	}
	AddInfo(DescribeTheHordeWavePartWayIn(TEXT("LOAD WAVE ALL ARRIVED"), Loaded));
	if (!TheWaveCameBackWhereItWas(*this, Loaded))
	{
		return false;
	}
	TestEqual(TEXT("nothing is still to arrive at the load"), Loaded.ArrivingLoaded, 0);
	TestEqual(TEXT("and nothing arrives in the 32 ticks after it"), Loaded.SpawnedAfter, Loaded.SpawnedLoaded);
	return true;
}

/**
 * The next-wave rule after a load counts the restored creatures as the wave's: with only those standing, above a tenth
 * of what the wave arrived with, the next wave waits; with none standing it comes. Issue #3213: until then the restored
 * creatures stood outside the wave, and the next wave came with them still standing. Prints "LOAD NEXT WAVE RULE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadHordeNextWaveRuleTest,
	"Cataclysm.SaveLoad.AfterAHordeWaveLoadsItsRestoredCreaturesHoldBackTheNextWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadHordeNextWaveRuleTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FHordeWavePartWayIn Loaded = SaveAndLoadAHordeWavePartWayIn(
		*this, /*FloorWanted=*/2, EHordeWaveSavedAt::PartWayIn, /*bJudgeTheNextWave=*/true);
	if (!Loaded.bSetUp)
	{
		return false;
	}
	AddInfo(DescribeTheHordeWavePartWayIn(TEXT("LOAD NEXT WAVE RULE"), Loaded));
	// WHAT THE RULE IS JUDGED WITH: the creatures in the wave just after the load are the ones that stood in it at the
	// save, so "the restored creatures" below are those and not some others the load put in the wave.
	TestEqual(TEXT("the creatures standing in the wave just after the load are as many as stood in it at the save"),
			  Loaded.StandingLoaded, Loaded.StandingSaved);
	if (!TestTrue(TEXT("set-up: it is not the last wave, so a next wave exists"), Loaded.FloorSaved < Loaded.Floors)
		|| !TestTrue(TEXT("set-up: all of the wave arrived after the load, so the rule judges it"), Loaded.bJudged)
		|| !TestTrue(TEXT("set-up: the restored creatures are more than a tenth of what the wave arrived with"),
					 Loaded.RestoredStanding * 10 > Loaded.SpawnedWhenJudged))
	{
		return false;
	}
	TestFalse(TEXT("with only the restored creatures standing, the next wave waits"),
			  Loaded.bNextWaveWithOnlyTheRestoredStanding);
	TestTrue(TEXT("and with none standing it comes"), Loaded.bNextWaveWithNoneStanding);
	return true;
}

/**
 * A restored creature sees as far as it did and keeps the row of its modifiers the floor gave it. Placement sets both
 * and nothing set either again. Issue #753, Group 3a. THE SIGHT IS SET BY HAND to thirty, the Horde figure, because a
 * Horde floor's reality needs a wave past the first; the reality row comes from Unstable Dimensions on floor 2. Prints
 * "LOAD SIGHT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSightAndRealityTest,
	"Cataclysm.SaveLoad.ARestoredCreatureKeepsItsSightAndTheFloorsReality",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadSightAndRealityTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const auto CreaturesText = [](const ACataclysmDungeonGameMode& Mode)
	{
		TArray<FString> Each;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Creature : Mode.FloorEnemies)
		{
			if (IsValid(Creature))
			{
				Each.Add(FString::Printf(TEXT("[%.1f %s]"), Creature->SightRadiusMultiplier,
										 *Creature->FloorRealityRow.ToString()));
			}
		}
		Each.Sort();
		return FString::Join(Each, TEXT(""));
	};

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString CreaturesSaved;
	int32 WithAReality = 0;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(
			*this, Scene, {FName(FCataclysmDungeonFloorRules::UnstableDimensionsKey)});
		if (!TestTrue(TEXT("set-up: a dungeon carrying Unstable Dimensions was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Creature : Scene.Mode->FloorEnemies)
		{
			if (IsValid(Creature))
			{
				Creature->SightRadiusMultiplier = 30.0f;
				WithAReality += Creature->FloorRealityRow.IsNone() ? 0 : 1;
			}
		}
		CreaturesSaved = CreaturesText(*Scene.Mode);
		if (!TestTrue(TEXT("set-up: a creature carries the floor's reality"), WithAReality > 0))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const FString CreaturesLoaded = CreaturesText(*Scene.Mode);

	AddInfo(FString::Printf(TEXT("LOAD SIGHT: %s (%s); %d of the saved carry a reality; the sight and reality of each, "
								 "saved %s, loaded %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, WithAReality,
							*CreaturesSaved.Left(300), *CreaturesLoaded.Left(300)));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("each restored creature sees as far as it did and keeps the floor's row"), CreaturesLoaded,
			  CreaturesSaved);
	return true;
}

/**
 * The floor's objects do not depend on what stood when they were placed: the player on the first statue's cell, a
 * thrall on the first chasm's and a second flight of stairs on the second statue's give the same statues and chasms,
 * in the same order. Walking down and loading leave different things standing, and every later index of a rule moved
 * with one refused cell. Ruled 2026-10-30. Issue #753, Group 3a. Prints "PLACED AROUND".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadPlacedAroundTest,
	"Cataclysm.SaveLoad.AFloorsObjectsDoNotDependOnWhatStoodBeforeThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadPlacedAroundTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 DungeonId = PlaceADungeonCarrying(
		*this, Scene, {FName(Effects::AngelicWardensKey), FName(Effects::ThoseInTheDarkKey)});
	if (!TestTrue(TEXT("set-up: a dungeon carrying statues and chasms was placed"), DungeonId != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
		|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2)))
	{
		return false;
	}
	const TArray<FIntPoint> Statues = Scene.Mode->AngelicStatueCellsStanding();
	const TArray<FIntPoint> Chasms = Scene.Mode->ThoseInTheDarkChasmCellsNow();
	if (!TestTrue(TEXT("set-up: two statues were placed"), Statues.Num() >= 2)
		|| !TestTrue(TEXT("set-up: a chasm was placed"), Chasms.Num() >= 1))
	{
		return false;
	}

	// WHAT STANDS ON THE CELLS THE RULES CHOSE, BEFORE THE SAME FLOOR IS BUILT AGAIN.
	const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
	const FVector Up(0.0f, 0.0f, 100.0f);
	Scene.Base.Character->SetActorLocation(Floor.WorldOfCell(Statues[0]) + Up);
	FCataclysmSavedCreature ThrallRecord;
	ThrallRecord.ArchetypeRow = FName(TEXT("Brute"));
	ThrallRecord.Location = Floor.WorldOfCell(Chasms[0]) + Up;
	ThrallRecord.Health = 100.0f;
	ThrallRecord.MaxHealth = 100.0f;
	ACataclysmEnemyCharacter* Thrall = FCataclysmSaveApply::CreatureInto(*Scene.Base.World, ThrallRecord);
	ACataclysmDungeonStairs* SecondStairs = Scene.Base.World->SpawnActor<ACataclysmDungeonStairs>(
		ACataclysmDungeonStairs::StaticClass(), Floor.WorldOfCell(Statues[1]), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: the thrall stands"), Thrall)
		|| !TestTrue(TEXT("set-up: the player took it"), UCataclysmCommand::Subjugate(Scene.Base.Character, Thrall))
		|| !TestNotNull(TEXT("set-up: the second stairs stand"), SecondStairs))
	{
		return false;
	}

	// THE CONTROL: the player stands on the first statue's cell as the floor is built again.
	const bool bThePlayerHeldItsCell = Floor.CellOfWorld(Scene.Base.Character->GetActorLocation()) == Statues[0];

	const bool bBuiltAgain = Scene.Mode->GoToFloor(2);
	const int32 LeftHeldOut = Scene.Mode->ActorsHeldOutOfPlacementNow();
	const TArray<FIntPoint> StatuesAgain = Scene.Mode->AngelicStatueCellsStanding();
	const TArray<FIntPoint> ChasmsAgain = Scene.Mode->ThoseInTheDarkChasmCellsNow();

	AddInfo(FString::Printf(TEXT("PLACED AROUND: statues %s, again %s; chasms %s, again %s; the player stood on the "
								 "first statue's cell %s; %d actors still held out after the floor was populated"),
							*CellsText(Statues), *CellsText(StatuesAgain), *CellsText(Chasms), *CellsText(ChasmsAgain),
							bThePlayerHeldItsCell ? TEXT("yes") : TEXT("NO"), LeftHeldOut));

	TestTrue(TEXT("CONTROL: the player stood on the first statue's cell"), bThePlayerHeldItsCell);
	TestTrue(TEXT("the same floor was built again"), bBuiltAgain);
	TestEqual(TEXT("the same statues in the same order"), CellsText(StatuesAgain), CellsText(Statues));
	TestEqual(TEXT("the same chasms in the same order"), CellsText(ChasmsAgain), CellsText(Chasms));
	TestEqual(TEXT("nothing is held out of the cells once the floor is populated"), LeftHeldOut, 0);

	// THE SECOND CASE: THE LAST FLOOR'S PACK SITES. `PopulateFloor` sets them after the objects are placed, so while the
	// statues are placed they are the last floor's, and a statue that avoided one stood elsewhere after a walk than
	// after a load (window w106). A floor from 3 to 19 is walked until two or more of its creatures share a pack middle
	// on one of the statues' cells -- a pack site, a creature's own cell being held by no other -- and floor 2 is built
	// again from it. Ruled 2026-10-30.
	int32 PackSiteFloor = INDEX_NONE;
	FIntPoint OnTheStatue(-1, -1);
	for (int32 Next = 3; Next <= 19 && PackSiteFloor == INDEX_NONE; ++Next)
	{
		if (!Scene.Mode->GoToFloor(Next))
		{
			break;
		}
		TMap<FIntPoint, int32> Middles;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Creature : Scene.Mode->FloorEnemies)
		{
			if (IsValid(Creature) && Creature->PackMiddleCell != FIntPoint(-1, -1))
			{
				++Middles.FindOrAdd(Creature->PackMiddleCell);
			}
		}
		for (const FIntPoint& Statue : Statues)
		{
			if (Middles.FindRef(Statue) >= 2)
			{
				PackSiteFloor = Next;
				OnTheStatue = Statue;
				break;
			}
		}
	}
	if (!TestTrue(TEXT("set-up: a floor from 3 to 19 left a pack site on one of the statues' cells"),
				  PackSiteFloor != INDEX_NONE))
	{
		return false;
	}
	const bool bBuiltAfterIt = Scene.Mode->GoToFloor(2);
	const TArray<FIntPoint> StatuesAfterIt = Scene.Mode->AngelicStatueCellsStanding();

	AddInfo(FString::Printf(TEXT("PLACED AFTER: floor %d left a pack site on the statue's cell (%d,%d); statues %s, "
								 "built again after it %s"),
							PackSiteFloor, OnTheStatue.X, OnTheStatue.Y, *CellsText(Statues),
							*CellsText(StatuesAfterIt)));

	TestTrue(TEXT("floor 2 was built again after it"), bBuiltAfterIt);
	TestEqual(TEXT("after a floor whose pack site was a statue's cell, the same statues in the same order"),
			  CellsText(StatuesAfterIt), CellsText(Statues));
	return true;
}

namespace CataclysmSaveLoadTest
{
	/** Every floor object standing, as "rule#placement index", sorted: the world's order is not the placement's. */
	FString StandingFloorObjects(UWorld& World)
	{
		TArray<FString> Each;
		for (TActorIterator<ACataclysmFloorObject> It(&World); It; ++It)
		{
			if (IsValid(*It))
			{
				Each.Add(FString::Printf(TEXT("%s#%d"), *It->RuleKey.ToString(), It->PlacementIndex));
			}
		}
		Each.Sort();
		return FString::Join(Each, TEXT(" "));
	}

	/** The uses the game mode holds for the save, in the order made, as "rule#index:choice". */
	FString UsedFloorObjectsLine(const ACataclysmDungeonGameMode& Mode)
	{
		TArray<FString> Each;
		for (const FCataclysmSavedUsedObject& One : Mode.UsedFloorObjectsNow())
		{
			Each.Add(FString::Printf(TEXT("%s#%d:%s"), *One.Rule.ToString(), One.Index, *One.Choice.ToString()));
		}
		return FString::Join(Each, TEXT(" "));
	}

	int32 DropsLying(UWorld& World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmDroppedItem> It(&World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	}

	/** The game mode's beat, as `Tick` gives it once `SecondsBetweenWaveChecks` have passed. */
	void BeatOnce(ACataclysmDungeonGameMode& Mode)
	{
		Mode.Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}

	/** The player stood on a cell of the floor, at the height they stand at. */
	void StandOnCell(ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, FIntPoint Cell)
	{
		const FVector At = Mode.CurrentFloor->WorldOfCell(Cell);
		Player.SetActorLocation(FVector(At.X, At.Y, Player.GetActorLocation().Z));
	}

	/**
	 * THE PACT OFFER A FLOOR DRAWS FIRST, before it is drawn again for matching the last floor's: the shuffle
	 * `ACataclysmDungeonGameMode::PlaceThePactAltar` makes on the floor's own stream, its first three, sorted. The test's
	 * oracle for whether a floor's offer was drawn again.
	 */
	TArray<int32> FirstPactShuffle(int32 PlanSeed, int32 Floor)
	{
		using Effects = UCataclysmDungeonModifierEffects;
		FRandomStream Offers(FCataclysmFloorGenerator::SeedForFloor(
			FCataclysmFloorGenerator::SeedForFloor(PlanSeed, Effects::PactOfTemptationOfferSalt), Floor));
		TArray<int32> Pacts = {Effects::PactWrath, Effects::PactHaste, Effects::PactBulwark, Effects::PactGreed,
							   Effects::PactBlood};
		for (int32 Index = Pacts.Num() - 1; Index > 0; --Index)
		{
			Pacts.Swap(Index, Offers.RandRange(0, Index));
		}
		TArray<int32> Offer(Pacts.GetData(), Effects::PactsOffered);
		Offer.Sort();
		return Offer;
	}

	/** `Cataclysm.DungeonSeed` pinned for as long as this stands, and put back after; empire dungeons read it too. */
	struct FPinnedDungeonSeed
	{
		FPinnedDungeonSeed()
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
			if (Variable)
			{
				Previous = Variable->GetString();
			}
		}
		~FPinnedDungeonSeed()
		{
			if (Variable)
			{
				Variable->Set(*Previous, ECVF_SetByConsole);
			}
		}
		void Pin(int32 Seed)
		{
			if (Variable)
			{
				Variable->Set(*FString::FromInt(Seed), ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		FString Previous;
	};

	FString PactsText(const TArray<int32>& Pacts)
	{
		TArray<FString> Each;
		for (const int32 Pact : Pacts)
		{
			Each.Add(FString::FromInt(Pact));
		}
		return FString::Join(Each, TEXT(","));
	}
}

/**
 * The floor objects a player used come back used after a load, by rule and placement index, and nothing they paid or
 * charged is paid or charged again: the tithe refused, the pact taken, the gate's channel begun, a relic, a box, the
 * altar, a beacon, the banner and both totems -- the first and then the one placed second, by then first in its list --
 * and the rifts' gift and chamber reward. Issue #753, Group 3b, ruled 2026-10-30. On the first floor from 2 with a
 * hidden chamber. Prints "LOAD USED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadUsedChoicesTest,
	"Cataclysm.SaveLoad.AFloorsUsedChoicesComeBackUsedAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadUsedChoicesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	const TArray<FName> Rules = {FName(Effects::ForcedTithesKey), FName(Effects::PactOfTemptationKey),
								 FName(Effects::SanctionedPassageKey), FName(Effects::BattlefieldRelicsKey),
								 FName(Effects::PandorasBoxKey), FName(Effects::CarrionFeastKey),
								 FName(Effects::InfernalBeaconsKey), FName(Effects::WarBannerKey),
								 FName(Effects::GrimTotemsKey), FName(Effects::RealityRiftsKey)};
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	int32 Floor = 2;
	FString StandingSaved;
	FString UsedSaved;
	int32 DropsSaved = -1;
	int32 StacksSaved = -1;
	int32 PactsSaved = -1;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, Rules);
		if (!TestTrue(TEXT("set-up: a dungeon carrying the ten rules was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
		{
			return false;
		}
		ACataclysmDungeonGameMode& Mode = *Scene.Mode;
		ACataclysmPlayerCharacter& Player = *Scene.Base.Character;
		bool bReached = Mode.GoToFloor(Floor);
		while (bReached && !Mode.RealityChamberStands() && Floor < 19)
		{
			bReached = Mode.GoToFloor(++Floor);
		}
		if (!TestTrue(FString::Printf(TEXT("set-up: the walk reached floor %d"), Floor), bReached)
			|| !TestTrue(TEXT("set-up: a floor from 2 to 19 has a hidden chamber"), Mode.RealityChamberStands()))
		{
			return false;
		}

		// THE RIFTS' GIFT AND THE CHAMBER'S REWARD, taken as their steps take them: the rifts drawn on a beat, the
		// player stood on the gift and then on the chamber's rift, a beat each, and stood back at the entrance.
		BeatOnce(Mode);
		StandOnCell(Mode, Player, Mode.RealityRiftCellsNow()[2 * Effects::RealityRiftPairs]);
		BeatOnce(Mode);
		StandOnCell(Mode, Player, Mode.RealityChamberRiftCellNow());
		BeatOnce(Mode);
		const FVector Entrance = Mode.CurrentFloor->EntranceWorld();
		Player.SetActorLocation(FVector(Entrance.X, Entrance.Y, Player.GetActorLocation().Z));
		if (!TestTrue(TEXT("set-up: the gift was taken"), Mode.RealityGiftTaken())
			|| !TestTrue(TEXT("set-up: the chamber paid its reward"), Mode.RealityChamberRewardGiven()))
		{
			return false;
		}

		// EACH OBJECT USED AS A PLAYER USES IT, through the choice panel's own call.
		const auto Choose = [this, &Mode](ACataclysmFloorObject* Object, FName Key, const TCHAR* What)
		{
			return TestTrue(FString::Printf(TEXT("set-up: %s acted"), What),
							Object != nullptr && Mode.ChooseAtFloorObject(Object, Key));
		};
		const auto First = [](const TArray<ACataclysmFloorObject*>& Objects)
		{
			return Objects.IsEmpty() ? nullptr : Objects[0];
		};
		const TArray<int32> Offer = Mode.PactsOfferedNow();
		bool bAll = Choose(Mode.TitheAltarNow(), FName(Effects::ForcedTithesRefuse), TEXT("refusing the tithe"));
		bAll &= Choose(Mode.PactAltarNow(), Offer.IsEmpty() ? NAME_None : FName(Effects::PactName(Offer[0])),
					   TEXT("taking a pact"));
		bAll &= Choose(Mode.DivineGateNow(), FName(Effects::SanctionedPassageChannel), TEXT("beginning the channel"));
		bAll &= Choose(First(Mode.BattlefieldRelicsNow()), FName(Effects::BattlefieldRelicsActivate),
					   TEXT("a relic"));
		bAll &= Choose(First(Mode.PandorasBoxesNow()), FName(Effects::PandorasBoxOpen), TEXT("a box"));
		bAll &= Choose(Mode.PurificationAltarNow(), FName(Effects::CarrionFeastConsecrate), TEXT("the altar"));
		bAll &= Choose(First(Mode.InfernalBeaconsNow()), FName(Effects::InfernalBeaconsActivate), TEXT("a beacon"));
		bAll &= Choose(Mode.WarBannerNow(), FName(Effects::WarBannerPlant), TEXT("the banner"));
		bAll &= Choose(First(Mode.GrimTotemsNow()), FName(Effects::GrimTotemsEmbrace), TEXT("the first totem"));
		bAll &= Choose(First(Mode.GrimTotemsNow()), FName(Effects::GrimTotemsCleanse),
					   TEXT("the totem placed second, first in its list by then"));
		if (!bAll || !TestEqual(TEXT("set-up: ten uses are recorded"), Mode.UsedFloorObjectsNow().Num(), 10))
		{
			return false;
		}
		StandingSaved = StandingFloorObjects(*Scene.Base.World);
		UsedSaved = UsedFloorObjectsLine(Mode);
		DropsSaved = DropsLying(*Scene.Base.World);
		StacksSaved = Mode.InfernalBeaconStacksNow();
		PactsSaved = Mode.WalkStateNow().PactsTaken;
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const ACataclysmDungeonGameMode& Mode = *Scene.Mode;
	const FString StandingLoaded = StandingFloorObjects(*Scene.Base.World);
	const FString UsedLoaded = UsedFloorObjectsLine(Mode);
	const int32 DropsLoaded = DropsLying(*Scene.Base.World);

	AddInfo(FString::Printf(TEXT("LOAD USED on floor %d: %s (%s); standing saved '%s', loaded '%s'; used saved '%s', "
								 "loaded '%s'; drops %d/%d; beacon stacks %d/%d; pacts taken %d/%d; gift %s, chamber %s, "
								 "altar %s, banner %s, channel %s"),
							Floor, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, *StandingSaved,
							*StandingLoaded, *UsedSaved, *UsedLoaded, DropsSaved, DropsLoaded, StacksSaved,
							Mode.InfernalBeaconStacksNow(), PactsSaved, Mode.WalkStateNow().PactsTaken,
							Mode.RealityGiftTaken() ? TEXT("taken") : TEXT("NOT TAKEN"),
							Mode.RealityChamberRewardGiven() ? TEXT("paid") : TEXT("NOT PAID"),
							Mode.AltarIsConsecrated() ? TEXT("consecrated") : TEXT("NOT CONSECRATED"),
							Mode.WarBannerIsPlanted() ? TEXT("planted") : TEXT("NOT PLANTED"),
							Mode.DivineGateChannelBegun() ? TEXT("begun again") : TEXT("NOT BEGUN")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the same floor objects stand, by rule and placement index"), StandingLoaded, StandingSaved);
	TestEqual(TEXT("and the uses are held again for the next save"), UsedLoaded, UsedSaved);
	TestEqual(TEXT("no drop was paid again"), DropsLoaded, DropsSaved);
	TestEqual(TEXT("no beacon stack was added again"), Mode.InfernalBeaconStacksNow(), StacksSaved);
	TestEqual(TEXT("no pact was taken again"), Mode.WalkStateNow().PactsTaken, PactsSaved);
	TestTrue(TEXT("the gift stays taken"), Mode.RealityGiftTaken());
	TestTrue(TEXT("the chamber's reward stays paid"), Mode.RealityChamberRewardGiven());
	TestTrue(TEXT("the altar stays consecrated"), Mode.AltarIsConsecrated());
	TestTrue(TEXT("the banner stays planted"), Mode.WarBannerIsPlanted());
	TestTrue(TEXT("the gate's channel, begun and not finished, begins again"), Mode.DivineGateChannelBegun());
	return true;
}

/**
 * A pact altar after a load offers the pacts it offered, on a floor whose offer was drawn again because its first draw
 * matched the last floor's; and the next floor's draw avoids it as the walk's did. Issue #753, Group 3b. Prints "LOAD
 * PACT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadPactOfferTest,
	"Cataclysm.SaveLoad.ALoadedPactAltarOffersThePactsItOffered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace CataclysmSaveLoadTest
{
	/** The pact test's body, which pins `Cataclysm.DungeonSeed` in a guard that puts it back on every way out. */
	bool ThePactOfferRoundTrip(FAutomationTestBase& Test)
	{
		using namespace CataclysmSaveLoadTest;
		using Effects = UCataclysmDungeonModifierEffects;

		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		// THE SLOTS THE WALK GOES ON IN after the save, deleted as the save's are.
		FSaved WalkedOn;
		WalkedOn.RunId = FGuid::NewGuid();
		WalkedOn.CharacterId = FGuid::NewGuid();
		ON_SCOPE_EXIT { WalkedOn.Forget(); };
		// THE DUNGEON'S SEED PINNED FOR THE WHOLE TEST, THE LOAD INCLUDED, so the floor found is the floor loaded.
		FPinnedDungeonSeed PinnedSeed;
		if (!Test.TestNotNull(TEXT("set-up: the dungeon's seed can be pinned"), PinnedSeed.Variable))
		{
			return false;
		}
		int32 Seed = INDEX_NONE;
		int32 Agreed = 0;
		int32 Disagreed = 0;
		int32 Floor = INDEX_NONE;
		TArray<int32> OfferSaved;
		TArray<int32> FirstDraw;
		TArray<int32> NextFloorsOffer;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, {FName(Effects::PactOfTemptationKey)});
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying the Pact of Temptation was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
			{
				return false;
			}
			ACataclysmDungeonGameMode& Mode = *Scene.Mode;

			// THE FIRST FLOOR WHOSE FIRST DRAW MATCHED THE LAST FLOOR'S OFFER, so its offer was drawn again: a load drawing
			// it with no last offer would offer the first draw instead. Floors 2 to 18 on dungeon seeds 1 to 12 in turn, one
			// floor in ten or so being drawn again. AND THE ORACLE CHECKED on every other floor: its first draw is what it
			// offered.
			TArray<int32> LastOffer = Mode.PactsOfferedNow();
			for (int32 Pinned = 1; Pinned <= 12 && Floor == INDEX_NONE; ++Pinned)
			{
				PinnedSeed.Pin(Pinned);
				for (int32 Next = 2; Next <= 18 && Floor == INDEX_NONE; ++Next)
				{
					if (!Mode.GoToFloor(Next))
					{
						break;
					}
					const TArray<int32> First = FirstPactShuffle(Mode.CurrentFloor->GetPlan().Seed, Next);
					if (First == LastOffer)
					{
						Floor = Next;
						Seed = Pinned;
						FirstDraw = First;
					}
					else if (First == Mode.PactsOfferedNow())
					{
						++Agreed;
					}
					else
					{
						++Disagreed;
					}
					LastOffer = Mode.PactsOfferedNow();
				}
			}
			if (!Test.TestEqual(TEXT("set-up: the oracle's first draw is what every floor not drawn again offered"), Disagreed, 0)
				|| !Test.TestTrue(TEXT("set-up: a floor on seeds 1 to 12 drew its offer again"), Floor != INDEX_NONE))
			{
				return false;
			}
			OfferSaved = Mode.PactsOfferedNow();
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());

			// AND WHAT THE WALK'S NEXT FLOOR OFFERS, after the save is written, IN SLOTS OF ITS OWN. A change of floor
			// writes even when another write took the run record this frame, since issue #2733 slice 3 (ruled
			// 2026-11-18), so going on in the save's own slots would write the next floor over the save this test
			// loads. The writer keeps the dungeon and the floor it holds, so the next floor is still a change of floor.
			Scene.Base.Writer->BeginRun(WalkedOn.RunId, WalkedOn.CharacterId, Scene.Base.Writer->HoldsTheDungeon(),
										Scene.Base.Writer->HoldsTheFloor());
			if (!Test.TestTrue(TEXT("set-up: the walk went on to the next floor"), Mode.GoToFloor(Floor + 1)))
			{
				return false;
			}
			NextFloorsOffer = Mode.PactsOfferedNow();
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																				 Saved.CharacterId);
		const TArray<int32> OfferLoaded = Scene.Mode->PactsOfferedNow();
		const bool bNextReached = Scene.Mode->GoToFloor(Floor + 1);
		const TArray<int32> NextLoaded = Scene.Mode->PactsOfferedNow();

		Test.AddInfo(FString::Printf(TEXT("LOAD PACT on seed %d floor %d (the oracle agreed on %d floors, disagreed on %d): %s (%s); "
									 "first draw %s; offered %s, after the load %s; the next floor offered %s, after the load %s"),
								Seed, Floor, Agreed, Disagreed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
								*PactsText(FirstDraw),
								*PactsText(OfferSaved), *PactsText(OfferLoaded), *PactsText(NextFloorsOffer),
								*PactsText(NextLoaded)));

		Test.TestNotEqual(TEXT("CONTROL: the floor's first draw is not what it offered"), PactsText(FirstDraw),
					 PactsText(OfferSaved));
		Test.TestEqual(TEXT("the load put the character and its run back"),
				  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestEqual(TEXT("the altar offers the pacts it offered"), PactsText(OfferLoaded), PactsText(OfferSaved));
		Test.TestTrue(TEXT("the next floor was reached"), bNextReached);
		Test.TestEqual(TEXT("and the next floor offers what the walk's did"), PactsText(NextLoaded), PactsText(NextFloorsOffer));
		return true;
	}
}

bool FCataclysmSaveLoadPactOfferTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	// THE DUNGEON'S SEED AS IT WAS, read before the body pins it and compared after the body's guard has put it back,
	// so a later test never runs on a pinned seed. Asked by the coordinating session, 2026-10-30.
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
	const FString SeedBefore = SeedVariable ? SeedVariable->GetString() : FString();
	const bool bRan = ThePactOfferRoundTrip(*this);
	TestEqual(TEXT("the dungeon's seed is put back as it was"), SeedVariable ? SeedVariable->GetString() : FString(),
			  SeedBefore);
	return bRan;
}

/**
 * A tithe left unpaid on the last floor is still owed after a load taken before the beat that brings the angels, and
 * the angels come on the beat after it. Issue #753, Group 3b. Prints "LOAD TITHE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadTitheOwedTest,
	"Cataclysm.SaveLoad.ATitheLeftUnpaidIsStillOwedAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadTitheOwedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {FName(Effects::ForcedTithesKey)});
		if (!TestTrue(TEXT("set-up: a dungeon carrying Forced Tithes was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestNotNull(TEXT("set-up: floor 1 has its altar"), Scene.Mode->TitheAltarNow())
			|| !TestTrue(TEXT("set-up: the walk left it unpaid for floor 2"), Scene.Mode->GoToFloor(2))
			|| !TestTrue(TEXT("set-up: the angels are owed"), Scene.Mode->TitheAngelsAreOwed())
			|| !TestEqual(TEXT("set-up: and none has come yet"), Scene.Mode->TitheAngelsStanding().Num(), 0))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const bool bOwed = Scene.Mode->TitheAngelsAreOwed();
	BeatOnce(*Scene.Mode);
	const int32 Came = Scene.Mode->TitheAngelsStanding().Num();

	AddInfo(FString::Printf(TEXT("LOAD TITHE: %s (%s); owed after the load %s; %d angel(s) came on the beat"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bOwed ? TEXT("yes") : TEXT("NO"), Came));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the angels are still owed"), bOwed);
	TestEqual(TEXT("and they come on the next beat"), Came, Effects::ForcedTithesAngelCount);
	return true;
}

/**
 * A Divine Gate whose channel finished stays open after a load, the stairs unsealed; the rebuilt floor places the gate
 * again and the load takes it away without a channel. Issue #753, Group 3b. Prints "LOAD GATE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadGateOpenedTest,
	"Cataclysm.SaveLoad.ADivineGateOpenedStaysOpenAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadGateOpenedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {FName(Effects::SanctionedPassageKey)});
		if (!TestTrue(TEXT("set-up: a dungeon carrying Sanctioned Passage was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}
		ACataclysmDungeonGameMode& Mode = *Scene.Mode;
		ACataclysmFloorObject* Gate = Mode.DivineGateNow();
		if (!TestNotNull(TEXT("set-up: the floor has its gate"), Gate)
			|| !TestTrue(TEXT("set-up: and it seals the stairs"), Mode.SanctionedPassageSealsTheStairs()))
		{
			return false;
		}
		// THE CHANNEL TO ITS END, the player at the gate and no creature on the floor to come for them.
		Mode.ClearFloorEnemies();
		const FVector At = Gate->GetActorLocation();
		Scene.Base.Character->SetActorLocation(FVector(At.X, At.Y, Scene.Base.Character->GetActorLocation().Z));
		if (!TestTrue(TEXT("set-up: the channel began"),
					  Mode.ChooseAtFloorObject(Gate, FName(Effects::SanctionedPassageChannel))))
		{
			return false;
		}
		const int32 Beats = FMath::CeilToInt(Effects::SanctionedPassageChannelSeconds
											  / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks) + 1;
		for (int32 Index = 0; Index < Beats && Mode.DivineGateNow(); ++Index)
		{
			BeatOnce(Mode);
		}
		if (!TestNull(TEXT("set-up: the channel finished and the gate is gone"), Mode.DivineGateNow())
			|| !TestFalse(TEXT("set-up: and the stairs are unsealed"), Mode.SanctionedPassageSealsTheStairs()))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const bool bGateGone = Scene.Mode->DivineGateNow() == nullptr;
	const bool bSealed = Scene.Mode->SanctionedPassageSealsTheStairs();

	AddInfo(FString::Printf(TEXT("LOAD GATE: %s (%s); the gate %s after the load; the stairs %s; channel %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bGateGone ? TEXT("gone") : TEXT("STANDS"), bSealed ? TEXT("SEALED") : TEXT("unsealed"),
							Scene.Mode->DivineGateChannelBegun() ? TEXT("BEGUN") : TEXT("not begun")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the gate is gone"), bGateGone);
	TestFalse(TEXT("and the stairs are unsealed"), bSealed);
	TestFalse(TEXT("and no channel runs"), Scene.Mode->DivineGateChannelBegun());
	return true;
}

namespace CataclysmSaveLoadTest
{
	/**
	 * A creature killed by one blow from the player, as the floor rules' tests kill one: its sacrificial bond taken off,
	 * its health, shield and evasion set so the blow is the kill, and the blow through the game's own hit, so its death
	 * notice reaches the floor's rules. Copied from `CataclysmDungeonModifierEffectsTests.cpp`'s `KillIt`.
	 */
	bool KillOnTheFloor(FAutomationTestBase& Test, ACataclysmPlayerCharacter& Player, ACataclysmEnemyCharacter* Victim,
						const TCHAR* What)
	{
		if (!Test.TestNotNull(FString::Printf(TEXT("set-up: %s stands"), What), Victim))
		{
			return false;
		}
		Victim->ModifierRows.Remove(FName(UCataclysmEnemyModifiers::SacrificialBondRow));
		if (UAbilitySystemComponent* Abilities = Victim->GetAbilitySystemComponent())
		{
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100.0f);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		}
		// A TEST'S KILL DOES NOTHING TO THE KILLER: the hit carries the game's own no-retaliation mark, which Thorns of
		// Glass's retaliation and a reflected melee hit both read and answer nothing to. Without it a 100000 hit on a
		// creature carrying Thorns of Glass dealt half of it back and killed the test player, and its placement was not
		// saved (window w114, 2026-10-31). The mark and not the creature's Retaliation attribute at nought, because the
		// amount is read through the stat pipeline with the attribute only as its fallback. Issue #753, Group 3d-2.
		FCataclysmHitDelivery NoRetaliation;
		NoRetaliation.bCannotBeRetaliatedAgainst = true;
		UCataclysmSkillEffects::ApplyHit(&Player, Victim, 100000.0f, FGameplayTagContainer(), NoRetaliation);
		return Test.TestTrue(FString::Printf(TEXT("set-up: %s died"), What), UCataclysmSkillEffects::IsDead(Victim));
	}

	/** The living creatures the floor's rules did not raise: what a save keeps and a load puts back. */
	int32 OrdinaryCreaturesStanding(UWorld& World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			Count += IsValid(*It) && !It->bRaisedByARule && !UCataclysmSkillEffects::IsDead(*It) ? 1 : 0;
		}
		return Count;
	}

	/** The test body of the rule creatures' round trip; its seed pin is put back by its guard. */
	bool TheRuleCreaturesRoundTrip(FAutomationTestBase& Test)
	{
		using Effects = UCataclysmDungeonModifierEffects;

		const TArray<FName> Rules = {FName(Effects::QuarantineBreachKey), FName(Effects::InfectionBloomKey),
									 FName(Effects::AbyssalRiftsKey), FName(Effects::InfestedVeinsKey),
									 FName(Effects::PestilentEmpowermentKey), FName(Effects::ObsidianSarcophagiKey),
									 FName(Effects::AngelicWardensKey)};
		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		FPinnedDungeonSeed PinnedSeed;
		if (!Test.TestNotNull(TEXT("set-up: the dungeon's seed can be pinned"), PinnedSeed.Variable))
		{
			return false;
		}
		int32 Seed = INDEX_NONE;
		int32 PatchesSaved = -1;
		float BurnSaved = -1.0f;
		int32 VeinsStandingSaved = -1;
		int32 VeinsDestroyedSaved = -1;
		int32 DeathsBeforeSaved = 0;
		int32 BeaconsStandingSaved = -1;
		int32 SuccessesSaved = -1;
		int32 RiftsStandingSaved = -1;
		FString StatuesSaved;
		FIntPoint WokenCell(-1, -1);
		int32 CreaturesSaved = -1;
		int32 DropsSaved = -1;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, Rules);
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying the seven rules was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
			{
				return false;
			}
			ACataclysmDungeonGameMode& Mode = *Scene.Mode;
			ACataclysmPlayerCharacter& Player = *Scene.Base.Character;

			// FLOOR 2 ON THE FIRST PINNED SEED WHOSE FLOOR HOLDS EVERY RULE'S CREATURE, statues placing fewer on some.
			for (int32 Pinned = 1; Pinned <= 20 && Seed == INDEX_NONE; ++Pinned)
			{
				PinnedSeed.Pin(Pinned);
				if (Mode.GoToFloor(2) && Mode.QuarantineNow() && Mode.InfectionBloomNow() && !Mode.AbyssalRiftsNow().IsEmpty()
					&& !Mode.InfestedVeinsStanding().IsEmpty() && !Mode.PlagueBeaconsStanding().IsEmpty()
					&& !Mode.SarcophagiNow().IsEmpty() && !Mode.AngelicStatueCellsStanding().IsEmpty())
				{
					Seed = Pinned;
				}
			}
			if (!Test.TestTrue(TEXT("set-up: a seed from 1 to 20 places every rule's creature on floor 2"),
							   Seed != INDEX_NONE))
			{
				return false;
			}

			// EACH EVENT THROUGH THE GAME'S OWN CALLS.
			bool bAll = KillOnTheFloor(Test, Player, Mode.QuarantineNow(), TEXT("the containment"));
			const TArray<ACataclysmEnemyCharacter*> Released = Mode.QuarantineReleasedStanding();
			bAll = bAll && KillOnTheFloor(Test, Player, Released.IsEmpty() ? nullptr : Released[0],
										  TEXT("a released creature"));
			bAll = bAll && KillOnTheFloor(Test, Player, Mode.InfectionBloomNow(), TEXT("the bloom"));
			bAll = bAll && KillOnTheFloor(Test, Player, Mode.InfestedVeinsStanding()[0], TEXT("a vein"));
			bAll = bAll && KillOnTheFloor(Test, Player, Mode.PlagueBeaconsStanding()[0], TEXT("a beacon"));
			ACataclysmEnemyCharacter* Coffin = Mode.SarcophagiNow()[0];
			// COUNTED FROM WHAT IT HELD BEFORE: since issue #2996 a death within 20 m counts, so a kill above may have
			// counted for this coffin already.
			DeathsBeforeSaved = Mode.SarcophagusDeathsBeside(Coffin);
			for (int32 Death = 0; bAll && Death < 2; ++Death)
			{
				FCataclysmSavedCreature Record;
				Record.ArchetypeRow = FName(TEXT("Brute"));
				Record.Location = Coffin->GetActorLocation() + FVector(300.0f, 100.0f * Death, 0.0f);
				Record.Health = 100.0f;
				Record.MaxHealth = 100.0f;
				ACataclysmEnemyCharacter* Beside = FCataclysmSaveApply::CreatureInto(*Scene.Base.World, Record);
				if (Beside)
				{
					Beside->bDiesUnpaid = false;
					Mode.FloorEnemies.Add(Beside);
				}
				bAll = KillOnTheFloor(Test, Player, Beside, TEXT("a creature beside the first coffin"));
			}
			WokenCell = Mode.AngelicStatueCellsStanding()[0];
			bAll = bAll && Test.TestEqual(TEXT("set-up: a divine law broken at a statue woke one"),
										  Mode.NoteDivineLawViolated(Mode.CurrentFloor->WorldOfCell(WokenCell)), 1);
			// A RIFT KILLED AS THE PLAYER KILLS ONE (#2864), a success; the beat also counts the vein destroyed.
			bAll = bAll && KillOnTheFloor(Test, Player, Mode.AbyssalRiftsNow()[0], TEXT("a rift"));
			BeatOnce(Mode);
			if (!bAll
				|| !Test.TestEqual(TEXT("set-up: the rift killed is one success"), Mode.AbyssalRiftSuccessesHeld(), 1)
				|| !Test.TestEqual(TEXT("set-up: one vein counted destroyed"), Mode.InfestedVeinsDestroyedHere(), 1)
				|| !Test.TestEqual(TEXT("set-up: two paid deaths beside the first coffin"),
								   Mode.SarcophagusDeathsBeside(Coffin), DeathsBeforeSaved + 2)
				|| !Test.TestEqual(TEXT("set-up: one patch burns"), Mode.QuarantinePatchesNow().Num(), 1))
			{
				return false;
			}
			PatchesSaved = Mode.QuarantinePatchesNow().Num();
			BurnSaved = Mode.QuarantinePatchesNow()[0]->DamagePerTick;
			VeinsStandingSaved = Mode.InfestedVeinsStanding().Num();
			VeinsDestroyedSaved = Mode.InfestedVeinsDestroyedHere();
			BeaconsStandingSaved = Mode.PlagueBeaconsStanding().Num();
			SuccessesSaved = Mode.AbyssalRiftSuccessesHeld();
			RiftsStandingSaved = Mode.AbyssalRiftsNow().Num();
			StatuesSaved = CellsText(Mode.AngelicStatueCellsStanding());
			CreaturesSaved = OrdinaryCreaturesStanding(*Scene.Base.World);
			DropsSaved = DropsLying(*Scene.Base.World);
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		ACataclysmDungeonGameMode& Mode = *Scene.Mode;
		// ONE BEAT FIRST, so a vein counted destroyed again, guardians brought or a gate opened would show.
		BeatOnce(Mode);
		const TArray<ACataclysmGroundZone*> Patches = Mode.QuarantinePatchesNow();
		const float BurnLoaded = Patches.IsEmpty() ? -1.0f : Patches[0]->DamagePerTick;
		TArray<FIntPoint> Pillars;
		for (TActorIterator<ACataclysmFloorObstacle> It(Scene.Base.World); It; ++It)
		{
			if (IsValid(*It))
			{
				Pillars.Append(It->CoveredCells());
			}
		}
		const TArray<ACataclysmEnemyCharacter*> Coffins = Mode.SarcophagiNow();
		const int32 DeathsLoaded = Coffins.IsEmpty() ? -1 : Mode.SarcophagusDeathsBeside(Coffins[0]);
		const bool bLordLoaded = !Coffins.IsEmpty() && Mode.SarcophagusLordCame(Coffins[0]);

		Test.AddInfo(FString::Printf(
			TEXT("LOAD RULE CREATURES on seed %d: %s (%s); containment %s, patches %d/%d burn %.2f/%.2f; bloom %s; rifts "
				 "standing %d/%d, successes %d/%d; veins standing %d/%d destroyed %d/%d guardians %s; beacons standing %d/%d; "
				 "coffin deaths 2/%d lord %s; statues %s/%s, woken cell pillared %s; creatures %d/%d; drops %d/%d"),
			Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
			Mode.QuarantineNow() ? TEXT("STANDS") : TEXT("broken"), PatchesSaved, Patches.Num(), BurnSaved, BurnLoaded,
			Mode.InfectionBloomNow() ? TEXT("STANDS") : TEXT("destroyed"),
			RiftsStandingSaved, Mode.AbyssalRiftsNow().Num(), SuccessesSaved, Mode.AbyssalRiftSuccessesHeld(),
			VeinsStandingSaved, Mode.InfestedVeinsStanding().Num(), VeinsDestroyedSaved,
			Mode.InfestedVeinsDestroyedHere(), Mode.InfestedVeinsGuardiansCame() ? TEXT("CAME") : TEXT("none"),
			BeaconsStandingSaved, Mode.PlagueBeaconsStanding().Num(), DeathsLoaded, bLordLoaded ? TEXT("CAME") : TEXT("none"),
			*StatuesSaved, *CellsText(Mode.AngelicStatueCellsStanding()),
			Pillars.Contains(WokenCell) ? TEXT("YES") : TEXT("no"), CreaturesSaved,
			OrdinaryCreaturesStanding(*Scene.Base.World), DropsSaved, DropsLying(*Scene.Base.World)));

		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestNull(TEXT("the containment stays broken"), Mode.QuarantineNow());
		Test.TestEqual(TEXT("its patch burns again"), Patches.Num(), PatchesSaved);
		Test.TestEqual(TEXT("at the burn it was charged at"), BurnLoaded, BurnSaved, 0.001f);
		Test.TestNull(TEXT("the bloom stays destroyed"), Mode.InfectionBloomNow());
		Test.TestEqual(TEXT("the rift killed stays killed: the rifts standing are as saved"), Mode.AbyssalRiftsNow().Num(),
					   RiftsStandingSaved);
		Test.TestEqual(TEXT("and its success is not counted again"), Mode.AbyssalRiftSuccessesHeld(), SuccessesSaved);
		Test.TestEqual(TEXT("the veins standing are as saved"), Mode.InfestedVeinsStanding().Num(), VeinsStandingSaved);
		Test.TestEqual(TEXT("the vein destroyed is counted once, after a beat"), Mode.InfestedVeinsDestroyedHere(),
					   VeinsDestroyedSaved);
		Test.TestFalse(TEXT("and no guardians came"), Mode.InfestedVeinsGuardiansCame());
		Test.TestEqual(TEXT("the beacons standing are as saved"), Mode.PlagueBeaconsStanding().Num(),
					   BeaconsStandingSaved);
		Test.TestEqual(TEXT("the first coffin holds its two deaths"), DeathsLoaded, DeathsBeforeSaved + 2);
		Test.TestFalse(TEXT("and no lord came"), bLordLoaded);
		Test.TestEqual(TEXT("the statues standing are as saved"), CellsText(Mode.AngelicStatueCellsStanding()),
					   StatuesSaved);
		Test.TestFalse(TEXT("and the woken statue's cell holds no pillar"), Pillars.Contains(WokenCell));
		Test.TestEqual(TEXT("nothing was released, raised or brought again"), OrdinaryCreaturesStanding(*Scene.Base.World),
					   CreaturesSaved);
		Test.TestEqual(TEXT("and nothing was paid again"), DropsLying(*Scene.Base.World), DropsSaved);
		return true;
	}

	/** The test body of the Soul Chains round trip; its seed pin is put back by its guard. */
	bool TheSoulChainsRoundTrip(FAutomationTestBase& Test)
	{
		using Effects = UCataclysmDungeonModifierEffects;
		const FName Row(Effects::SoulChainsKey);

		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		FPinnedDungeonSeed PinnedSeed;
		if (!Test.TestNotNull(TEXT("set-up: the dungeon's seed can be pinned"), PinnedSeed.Variable))
		{
			return false;
		}
		int32 Seed = INDEX_NONE;
		int32 DropsSaved = -1;
		int32 RollsSaved = -1;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, {Row});
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying Soul Chains was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
			{
				return false;
			}
			ACataclysmDungeonGameMode& Mode = *Scene.Mode;

			// A HALLS FLOOR WITH TWO GATES, EACH WITH TWO BEARERS, on the first pinned seed that gives one.
			for (int32 Pinned = 1; Pinned <= 20 && Seed == INDEX_NONE; ++Pinned)
			{
				PinnedSeed.Pin(Pinned);
				if (Mode.GoToFloor(2) && Mode.GatedShortcutsOf(Row).Num() == 2
					&& Mode.SoulChainBearersNow(0).Num() == 2 && Mode.SoulChainBearersNow(1).Num() == 2)
				{
					Seed = Pinned;
				}
			}
			if (!Test.TestTrue(TEXT("set-up: a seed from 1 to 20 gives two gates of two bearers"), Seed != INDEX_NONE))
			{
				return false;
			}
			bool bAll = true;
			for (ACataclysmEnemyCharacter* Bearer : Mode.SoulChainBearersNow(0))
			{
				bAll = bAll && KillOnTheFloor(Test, *Scene.Base.Character, Bearer, TEXT("a bearer of the first gate"));
			}
			BeatOnce(Mode);
			if (!bAll || !Test.TestTrue(TEXT("set-up: the first gate opened"), Mode.GatedShortcutIsOpen(Row, 0))
				|| !Test.TestFalse(TEXT("set-up: the second stays closed"), Mode.GatedShortcutIsOpen(Row, 1)))
			{
				return false;
			}
			RollsSaved = Mode.SoulChainsRewardRollsMade();
			DropsSaved = DropsLying(*Scene.Base.World);
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		ACataclysmDungeonGameMode& Mode = *Scene.Mode;
		BeatOnce(Mode);
		const bool bFirstOpen = Mode.GatedShortcutIsOpen(Row, 0);
		const bool bSecondOpen = Mode.GatedShortcutIsOpen(Row, 1);
		const int32 Bearers = Mode.SoulChainBearersNow(1).Num();
		const int32 Drops = DropsLying(*Scene.Base.World);
		const int32 RollsAfter = Mode.SoulChainsRewardRollsMade();

		Test.AddInfo(FString::Printf(TEXT("LOAD SOUL CHAINS on seed %d: %s (%s); after a beat the first gate %s, the "
										  "second %s with %d bearer(s); rolls before the save %d, after the load %d; "
										  "drops %d/%d"),
									 Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
									 bFirstOpen ? TEXT("open") : TEXT("CLOSED"), bSecondOpen ? TEXT("OPEN") : TEXT("closed"),
									 Bearers, RollsSaved, RollsAfter, DropsSaved, Drops));

		Test.TestEqual(TEXT("CONTROL: the first gate paid once before the save"), RollsSaved, 1);
		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestTrue(TEXT("the gate opened before the save stays open"), bFirstOpen);
		Test.TestFalse(TEXT("the closed gate stays closed after a beat"), bSecondOpen);
		Test.TestEqual(TEXT("with its two bearers"), Bearers, 2);
		Test.TestEqual(TEXT("and no gate rolled its reward again"), RollsAfter, 0);
		Test.TestEqual(TEXT("nor dropped anything"), Drops, DropsSaved);
		return true;
	}
}

/**
 * The floor's rule creatures and their counters come back after a load as they were, and nothing their deaths paid or
 * charged is paid or charged again: the containment broken and its patch at the burn charged, the bloom destroyed, a
 * rift killed staying killed with its success counted once (#2864), a vein destroyed and counted once, a beacon destroyed, a coffin's two deaths, a
 * statue woken. One beat runs after the load first. Issue #753, Group 3c-1, ruled 2026-10-30. Prints "LOAD RULE
 * CREATURES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRuleCreaturesTest,
	"Cataclysm.SaveLoad.ARulesCreaturesAndCountersComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRuleCreaturesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
	const FString SeedBefore = SeedVariable ? SeedVariable->GetString() : FString();
	const bool bRan = TheRuleCreaturesRoundTrip(*this);
	TestEqual(TEXT("the dungeon's seed is put back as it was"), SeedVariable ? SeedVariable->GetString() : FString(),
			  SeedBefore);
	return bRan;
}

/**
 * An Ascendant's Heavenly Core destroyed stays destroyed after a load, the stairs unsealed. Issue #753, Group 3c-1.
 * Prints "LOAD CORE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadCoreTest,
	"Cataclysm.SaveLoad.AHeavenlyCoreDestroyedStaysDestroyedAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadCoreTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	const int32 Floors = 3;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		// AN ASCENDANT, AS THE CORE'S OWN TEST MAKES ONE: a Celestial quest of three floors.
		if (UCataclysmEmpireRun* Run = Scene.Base.Instance->GetOrBeginEmpireRun())
		{
			for (FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				if (Dungeon.DungeonId == DungeonId)
				{
					Dungeon.Floors = Floors;
					Dungeon.Type = ECataclysmDungeonType::Quest;
					Dungeon.SubType = ECataclysmDungeonSubType::Ascendant;
					Dungeon.Cataclysm = ECataclysmType::Celestial;
				}
			}
		}
		if (!TestTrue(TEXT("set-up: an Ascendant was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: its last floor was reached"), Scene.Mode->GoToFloor(Floors))
			|| !TestTrue(TEXT("set-up: the core seals the stairs"), Scene.Mode->HeavenlyCoreSealsTheStairs())
			|| !KillOnTheFloor(*this, *Scene.Base.Character, Scene.Mode->HeavenlyCoreNow(), TEXT("the core"))
			|| !TestFalse(TEXT("set-up: and no longer seals them"), Scene.Mode->HeavenlyCoreSealsTheStairs()))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const bool bCoreGone = Scene.Mode->HeavenlyCoreNow() == nullptr;
	const bool bSealed = Scene.Mode->HeavenlyCoreSealsTheStairs();

	AddInfo(FString::Printf(TEXT("LOAD CORE: %s (%s); the core %s after the load; the stairs %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
							bCoreGone ? TEXT("gone") : TEXT("STANDS"), bSealed ? TEXT("SEALED") : TEXT("unsealed")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the core stays destroyed"), bCoreGone);
	TestFalse(TEXT("and the stairs stay unsealed"), bSealed);
	return true;
}

/**
 * A Rift's altar felled stays fallen after a load, and the stairs it sealed stay open. Issue #51 slice B1, run record
 * version 19. A Rift four floors deep, as the owner made one: a Quest dungeon Demonic sent, Elite as every Rift was
 * until issue #3028, so this is also a Rift from before it, which stays as it was saved; its floor 1's one
 * altar is felled and the run saved. THE LOAD REBUILDS THE FLOOR, WHICH PLACES THE ALTAR AGAIN, and the saved rule state
 * fells it again: CONTROL, the rebuilt floor did place one, so its absence is the save's doing and not a floor that
 * placed none. Prints "LOAD RIFT ALTAR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRiftAltarTest,
	"Cataclysm.SaveLoad.ARiftsFallenAltarStaysFallenAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRiftAltarTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	const FName AltarSeal(ACataclysmDungeonGameMode::RiftAltarsSealKey);
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		// A RIFT, FOUR FLOORS DEEP: a Quest dungeon Demonic sent, Elite as its Quest dungeons were until issue #3028.
		if (UCataclysmEmpireRun* Run = Scene.Base.Instance->GetOrBeginEmpireRun())
		{
			for (FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				if (Dungeon.DungeonId == DungeonId)
				{
					Dungeon.Floors = 4;
					Dungeon.Type = ECataclysmDungeonType::Quest;
					Dungeon.SubType = ECataclysmDungeonSubType::Elite;
					Dungeon.Cataclysm = ECataclysmType::Demonic;
				}
			}
		}
		if (!TestTrue(TEXT("set-up: a Rift was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the Rift was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: it is a Rift"), Scene.Mode->IsARift())
			|| !TestEqual(TEXT("set-up: its floor 1 placed one altar"), Scene.Mode->RiftAltarsPlacedHere(), 1)
			|| !TestTrue(TEXT("set-up: the altar seals the stairs"), Scene.Mode->StairsSealedBy().Contains(AltarSeal))
			|| !KillOnTheFloor(*this, *Scene.Base.Character, Scene.Mode->RiftAltarsStandingNow()[0], TEXT("the altar"))
			|| !TestFalse(TEXT("set-up: and no longer seals them"), Scene.Mode->StairsSealedBy().Contains(AltarSeal)))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const bool bRift = Scene.Mode->IsARift();
	const int32 Placed = Scene.Mode->RiftAltarsPlacedHere();
	const int32 Standing = Scene.Mode->RiftAltarsStandingNow().Num();
	const bool bSealed = Scene.Mode->StairsSealedBy().Contains(AltarSeal);

	AddInfo(FString::Printf(TEXT("LOAD RIFT ALTAR: %s (%s); a Rift %s, floor %d, %d altar(s) placed, %d standing; the "
								 "stairs %s"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, bRift ? TEXT("yes") : TEXT("NO"),
							Scene.Mode->FloorNumber, Placed, Standing, bSealed ? TEXT("SEALED") : TEXT("unsealed")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("the loaded walk is the Rift"), bRift);
	TestEqual(TEXT("CONTROL: the rebuilt floor placed its altar again"), Placed, 1);
	TestEqual(TEXT("and the saved state felled it again"), Standing, 0);
	TestFalse(TEXT("so the stairs stay unsealed"), bSealed);
	return true;
}

/**
 * A Soul Chains gate neither opens nor pays on a load: a gate opened before the save stays open without paying again,
 * and a closed gate keeps its bearers, which the load re-links instead of choosing. Until this a load destroyed the
 * rebuilt floor's bearers and every closed gate opened and paid on the next beat. Issue #753, Group 3c-1, ruled
 * 2026-10-30. Prints "LOAD SOUL CHAINS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSoulChainsTest,
	"Cataclysm.SaveLoad.ASoulChainsGateNeitherOpensNorPaysOnALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadSoulChainsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
	const FString SeedBefore = SeedVariable ? SeedVariable->GetString() : FString();
	const bool bRan = TheSoulChainsRoundTrip(*this);
	TestEqual(TEXT("the dungeon's seed is put back as it was"), SeedVariable ? SeedVariable->GetString() : FString(),
			  SeedBefore);
	return bRan;
}

namespace CataclysmSaveLoadTest
{
	/** A console variable held at a value for as long as this stands, and put back after. */
	struct FPinnedConsoleValue
	{
		FPinnedConsoleValue(const TCHAR* Name, const TCHAR* Value)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(Name);
			if (Variable)
			{
				Previous = Variable->GetString();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FPinnedConsoleValue()
		{
			if (Variable)
			{
				Variable->Set(*Previous, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		FString Previous;
	};

	/** What the one dungeon rule on a stat of the player's is worth, in percent or points, or 0 when none is there. */
	float PlayersDungeonRuleOn(ACataclysmPlayerCharacter& Player, const TCHAR* Stat)
	{
		const UCataclysmAbilitySystemComponent* Abilities =
			Cast<UCataclysmAbilitySystemComponent>(Player.GetAbilitySystemComponent());
		const FCataclysmStatInputs* Inputs = Abilities ? Abilities->GetStatInputs(FName(Stat)) : nullptr;
		if (!Inputs)
		{
			return 0.0f;
		}
		for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
		{
			if (Modifier.Source == ECataclysmModifierSource::DungeonRule)
			{
				return Modifier.Value;
			}
		}
		return 0.0f;
	}

	/** How many beats a stretch of seconds takes, rounded up. */
	int32 BeatsOver(float Seconds)
	{
		return FMath::CeilToInt(Seconds / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}

	/** The player stood at the floor's entrance. */
	void StandAtTheEntrance(ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player)
	{
		const FVector At = Mode.CurrentFloor->EntranceWorld();
		Player.SetActorLocation(FVector(At.X, At.Y, Player.GetActorLocation().Z));
	}

	/** The Labrynth's gates as a row of 1 for open and 0 for closed, by index. */
	FString LabrynthGatesText(const ACataclysmDungeonGameMode& Mode)
	{
		const FName Row(UCataclysmDungeonModifierEffects::LabrynthKey);
		FString Text;
		for (int32 Index = 0; Index < Mode.GatedShortcutsOf(Row).Num(); ++Index)
		{
			Text += Mode.GatedShortcutIsOpen(Row, Index) ? TEXT("1") : TEXT("0");
		}
		return Text;
	}

	/**
	 * THE NEXT `Count` SWAPS THE LABRYNTH MAKES, as the open gates after each, beating until they have happened or
	 * twice their time and two swaps more has passed. A swap the placement rule refuses changes nothing and is not one
	 * of them.
	 */
	TArray<FString> TheNextSwaps(ACataclysmDungeonGameMode& Mode, int32 Count)
	{
		TArray<FString> Swaps;
		FString Last = LabrynthGatesText(Mode);
		const int32 Most = (2 * Count + 2) * BeatsOver(UCataclysmDungeonModifierEffects::LabrynthSecondsBetweenSwaps);
		for (int32 Beat = 0; Beat < Most && Swaps.Num() < Count; ++Beat)
		{
			BeatOnce(Mode);
			const FString Now = LabrynthGatesText(Mode);
			if (Now != Last)
			{
				Swaps.Add(Now);
				Last = Now;
			}
		}
		return Swaps;
	}

	/** The test body of the Warzone hold's round trip; its seed pin is put back by its guard. */
	bool TheWarzoneRoundTrip(FAutomationTestBase& Test)
	{
		using Effects = UCataclysmDungeonModifierEffects;
		const FName Row(Effects::WarzoneControlPointsKey);

		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		FPinnedDungeonSeed PinnedSeed;
		if (!Test.TestNotNull(TEXT("set-up: the dungeon's seed can be pinned"), PinnedSeed.Variable))
		{
			return false;
		}
		int32 Seed = INDEX_NONE;
		float HeldSaved = -1.0f;
		int32 AlliesSaved = -1;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, {Row});
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying Warzone Control Points was placed"),
							   DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
			{
				return false;
			}
			ACataclysmDungeonGameMode& Mode = *Scene.Mode;
			ACataclysmPlayerCharacter& Player = *Scene.Base.Character;

			// A FLOOR OF TWO POINTS OR MORE WHOSE FIRST HAS A SHORTCUT, AND NONE WITHIN REACH OF THE ENTRANCE, on the
			// first pinned seed that gives one.
			for (int32 Pinned = 1; Pinned <= 20 && Seed == INDEX_NONE; ++Pinned)
			{
				PinnedSeed.Pin(Pinned);
				if (!Mode.GoToFloor(2) || Mode.WarzonePointCellsNow().Num() < 2
					|| Mode.GatedShortcutLeadsTo(Row, 0).IsEmpty())
				{
					continue;
				}
				bool bClear = true;
				for (const FIntPoint& Cell : Mode.WarzonePointCellsNow())
				{
					bClear = bClear && FVector::Dist2D(Mode.CurrentFloor->WorldOfCell(Cell),
													   Mode.CurrentFloor->EntranceWorld())
						> 2.0f * Effects::WarzoneControlPointRadiusCm;
				}
				Seed = bClear ? Pinned : INDEX_NONE;
			}
			if (!Test.TestTrue(TEXT("set-up: a seed from 1 to 20 gives two points, the first with a shortcut"),
							   Seed != INDEX_NONE))
			{
				return false;
			}

			// POINT 0 CAPTURED, THEN TEN SECONDS IN POINT 1, THEN THE ENTRANCE.
			StandOnCell(Mode, Player, Mode.WarzonePointCellsNow()[0]);
			for (int32 Beat = 0; Beat < BeatsOver(Effects::WarzoneCaptureSeconds); ++Beat)
			{
				BeatOnce(Mode);
			}
			if (!Test.TestEqual(TEXT("set-up: point 0 held"), Mode.WarzonePointsHeld(), 1)
				|| !Test.TestTrue(TEXT("set-up: and its shortcut open"), Mode.GatedShortcutIsOpen(Row, 0)))
			{
				return false;
			}
			StandOnCell(Mode, Player, Mode.WarzonePointCellsNow()[1]);
			for (int32 Beat = 0; Beat < BeatsOver(10.0f); ++Beat)
			{
				BeatOnce(Mode);
			}
			StandAtTheEntrance(Mode, Player);
			BeatOnce(Mode);
			HeldSaved = Mode.WarzoneSecondsHeldNow().IsValidIndex(1) ? Mode.WarzoneSecondsHeldNow()[1] : -1.0f;
			AlliesSaved = Mode.WarzoneAlliesStanding().Num();
			if (!Test.TestEqual(TEXT("set-up: ten seconds in point 1"), HeldSaved, 10.0f, 0.001f))
			{
				return false;
			}
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		ACataclysmDungeonGameMode& Mode = *Scene.Mode;
		ACataclysmPlayerCharacter& Player = *Scene.Base.Character;
		StandAtTheEntrance(Mode, Player);
		BeatOnce(Mode);
		const int32 Held = Mode.WarzonePointsHeld();
		const bool bShortcutOpen = Mode.GatedShortcutIsOpen(Row, 0);
		const float HeldAfter =
			Mode.WarzoneSecondsHeldNow().IsValidIndex(1) ? Mode.WarzoneSecondsHeldNow()[1] : -1.0f;
		const float Damage = PlayersDungeonRuleOn(Player, TEXT("attack_damage"));
		const int32 Allies = Mode.WarzoneAlliesStanding().Num();

		Test.AddInfo(FString::Printf(TEXT("LOAD WARZONE on seed %d: %s (%s); after a beat %d point(s) held, point 0's "
										  "shortcut %s, point 1 at %.2f/%.2f s, attack damage rule %.2f, allies %d "
										  "(%d before the save)"),
									 Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Held,
									 bShortcutOpen ? TEXT("open") : TEXT("CLOSED"), HeldAfter, HeldSaved, Damage, Allies,
									 AlliesSaved));

		Test.TestTrue(TEXT("CONTROL: the capture brought allied soldiers before the save"), AlliesSaved > 0);
		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestEqual(TEXT("the captured point stays held"), Held, 1);
		Test.TestTrue(TEXT("and its shortcut open"), bShortcutOpen);
		Test.TestEqual(TEXT("the seconds stood at point 1 come back"), HeldAfter, HeldSaved, 0.001f);
		Test.TestEqual(TEXT("the point's strength is on the player once"), Damage,
					   Effects::WarzoneDamageMorePercentPerPoint, 0.001f);
		// RULED 2026-10-31: "and no allied soldiers came with the load" (Allies == 0) recorded the interim, while the allies
		// standing at a save were 3d's; since 3d-3b they are saved as records (Q5 of 3d) and stand again. That a load
		// brings none of its own, not calling `BringWarzoneAllies`, is "and no more".
		Test.TestEqual(TEXT("the allies standing at the save stand again, and no more"), Allies, AlliesSaved);
		return true;
	}

	/** The test body of the Labrynth's round trip; its seed pin is put back by its guard. */
	bool TheLabrynthRoundTrip(FAutomationTestBase& Test)
	{
		using Effects = UCataclysmDungeonModifierEffects;
		const FName Row(Effects::LabrynthKey);
		const int32 Swaps = 8;

		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		FPinnedDungeonSeed PinnedSeed;
		if (!Test.TestNotNull(TEXT("set-up: the dungeon's seed can be pinned"), PinnedSeed.Variable))
		{
			return false;
		}
		int32 Seed = INDEX_NONE;
		int32 Gates = 0;
		FString GatesSaved;
		TArray<FString> Unloaded;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, {Row});
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying The Labrynth was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
			{
				return false;
			}
			ACataclysmDungeonGameMode& Mode = *Scene.Mode;
			ACataclysmPlayerCharacter& Player = *Scene.Base.Character;

			// FOUR GATES, ON THE FIRST PINNED SEED THAT GIVES THEM; THREE IF NONE DOES (Q4), and the count is printed.
			for (const int32 Wanted : {4, 3})
			{
				for (int32 Pinned = 1; Pinned <= 20 && Seed == INDEX_NONE; ++Pinned)
				{
					PinnedSeed.Pin(Pinned);
					if (Mode.GoToFloor(2) && Mode.GatedShortcutsOf(Row).Num() == Wanted)
					{
						Seed = Pinned;
						Gates = Wanted;
					}
				}
			}
			if (!Test.TestTrue(TEXT("set-up: a seed from 1 to 20 gives four or three Labrynth gates"), Seed != INDEX_NONE))
			{
				return false;
			}

			// NO CREATURE HOLDS A CELL AND THE PLAYER STANDS AT THE ENTRANCE, so a close the placement rule refuses is
			// refused in both runs alike. One swap, then seven seconds into the next twenty.
			Mode.ClearFloorEnemies();
			StandAtTheEntrance(Mode, Player);
			if (!Test.TestEqual(TEXT("set-up: a first swap"), TheNextSwaps(Mode, 1).Num(), 1))
			{
				return false;
			}
			for (int32 Beat = 0; Beat < BeatsOver(7.0f); ++Beat)
			{
				BeatOnce(Mode);
			}
			GatesSaved = LabrynthGatesText(Mode);
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());

			// THE SWAPS THE SAME GAME MAKES WITHOUT A LOAD.
			Unloaded = TheNextSwaps(Mode, Swaps);
		}
		if (!Test.TestEqual(TEXT("set-up: eight swaps without a load"), Unloaded.Num(), Swaps))
		{
			return false;
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		ACataclysmDungeonGameMode& Mode = *Scene.Mode;
		StandAtTheEntrance(Mode, *Scene.Base.Character);
		const FString GatesLoaded = LabrynthGatesText(Mode);
		const TArray<FString> Loaded = TheNextSwaps(Mode, Swaps);

		Test.AddInfo(FString::Printf(TEXT("LOAD LABRYNTH on seed %d, %d gates: %s (%s); gates %s/%s; swaps without a "
										  "load %s, after it %s"),
									 Seed, Gates, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
									 *GatesLoaded, *GatesSaved, *FString::Join(Unloaded, TEXT(" ")),
									 *FString::Join(Loaded, TEXT(" "))));

		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestEqual(TEXT("the gates come back open and closed as saved"), GatesLoaded, GatesSaved);
		Test.TestEqual(TEXT("and the next eight swaps are the ones made without a load"),
					   FString::Join(Loaded, TEXT(" ")), FString::Join(Unloaded, TEXT(" ")));
		return true;
	}

	/** The test body of the Void Parasite's round trip; its seed pin and roll pin are put back by their guards. */
	bool TheVoidParasiteRoundTrip(FAutomationTestBase& Test)
	{
		using Effects = UCataclysmDungeonModifierEffects;
		const FName Row(Effects::VoidParasiteKey);

		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		FPinnedDungeonSeed PinnedSeed;
		FPinnedConsoleValue Rises(TEXT("Cataclysm.VoidParasiteRoll"), TEXT("0"));
		if (!Test.TestNotNull(TEXT("set-up: the dungeon's seed can be pinned"), PinnedSeed.Variable)
			|| !Test.TestNotNull(TEXT("set-up: the voidling roll can be pinned"), Rises.Variable))
		{
			return false;
		}
		PinnedSeed.Pin(1);
		int32 StacksSaved = -1;
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = PlaceADungeonCarrying(Test, Scene, {Row});
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying Void Parasite was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
				|| !Test.TestTrue(TEXT("set-up: floor 2 was reached"), Scene.Mode->GoToFloor(2)))
			{
				return false;
			}
			ACataclysmDungeonGameMode& Mode = *Scene.Mode;
			ACataclysmPlayerCharacter& Player = *Scene.Base.Character;
			StandAtTheEntrance(Mode, Player);
			BeatOnce(Mode);
			const ACataclysmGroundZone* Light = Mode.VoidParasiteLightNow();
			if (!Test.TestNotNull(TEXT("set-up: the light is drawn"), Light))
			{
				return false;
			}

			// TWO OF THE FLOOR'S OWN CREATURES OUT OF THE LIGHT KILLED BY THE PLAYER, EACH LEAVING A VOIDLING, AND THE
			// PLAYER WALKED TO EACH, which attaches it.
			TArray<ACataclysmEnemyCharacter*> Victims;
			for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
			{
				if (Victims.Num() < 2 && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy)
					&& Enemy->PaysForItsDeath() && !Light->Covers(Enemy->GetActorLocation()))
				{
					Victims.Add(Enemy.Get());
				}
			}
			if (!Test.TestEqual(TEXT("set-up: two creatures out of the light"), Victims.Num(), 2))
			{
				return false;
			}
			for (ACataclysmEnemyCharacter* Victim : Victims)
			{
				const FIntPoint Cell = Mode.CurrentFloor->CellOfWorld(Victim->GetActorLocation());
				if (!KillOnTheFloor(Test, Player, Victim, TEXT("a creature out of the light")))
				{
					return false;
				}
				StandOnCell(Mode, Player, Cell);
				BeatOnce(Mode);
			}
			StandAtTheEntrance(Mode, Player);
			BeatOnce(Mode);
			StacksSaved = Mode.VoidParasiteStacksHeld();
			if (!Test.TestEqual(TEXT("set-up: two voidlings attached"), StacksSaved, 2))
			{
				return false;
			}
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		ACataclysmDungeonGameMode& Mode = *Scene.Mode;
		ACataclysmPlayerCharacter& Player = *Scene.Base.Character;
		StandAtTheEntrance(Mode, Player);
		BeatOnce(Mode);
		const int32 Stacks = Mode.VoidParasiteStacksHeld();
		const float Loss = -PlayersDungeonRuleOn(Player, TEXT("attack_damage"));

		Test.AddInfo(FString::Printf(TEXT("LOAD VOID PARASITE: %s (%s); after a beat %d/%d attached, %.2f%% off attack "
										  "damage"),
									 FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Stacks, StacksSaved,
									 Loss));

		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		Test.TestEqual(TEXT("the voidlings attached come back"), Stacks, 2);
		Test.TestEqual(TEXT("and their loss is on the player once"), Loss,
					   Effects::VoidParasiteLessPercent(2), 0.001f);
		return true;
	}
}

/**
 * Warzone Control Points' hold comes back after a load: a captured point stays held with its shortcut open and its
 * strength on the player once, and the seconds stood at a point not yet held come back. The load brings no allied
 * soldiers of its own; those standing at the save stand again, since 3d-3b. The wave clock is a timer and restarts (D1).
 * Issue #753, Group 3c-2, ruled 2026-10-30. Prints "LOAD WARZONE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadWarzoneTest,
	"Cataclysm.SaveLoad.AWarzoneHoldComesBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadWarzoneTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
	const FString SeedBefore = SeedVariable ? SeedVariable->GetString() : FString();
	const bool bRan = TheWarzoneRoundTrip(*this);
	TestEqual(TEXT("the dungeon's seed is put back as it was"), SeedVariable ? SeedVariable->GetString() : FString(),
			  SeedBefore);
	return bRan;
}

/**
 * The Labrynth's gates come back open and closed as saved, and the swaps after the load are the swaps the same game
 * makes without it, in the same order: the stream they are drawn on is saved (Q2). The seconds to the next swap are a
 * timer and restart (D1), so the swaps are compared in order and not by when they come. Issue #753, Group 3c-2. Prints
 * "LOAD LABRYNTH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadLabrynthTest,
	"Cataclysm.SaveLoad.TheLabrynthSwapsTheSameAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadLabrynthTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
	const FString SeedBefore = SeedVariable ? SeedVariable->GetString() : FString();
	const bool bRan = TheLabrynthRoundTrip(*this);
	TestEqual(TEXT("the dungeon's seed is put back as it was"), SeedVariable ? SeedVariable->GetString() : FString(),
			  SeedBefore);
	return bRan;
}

/**
 * The voidlings the Void Parasite attached come back after a load, their loss on the player once. Those standing at the
 * save are put back too, since 3d-3b. Issue #753, Group 3c-2. Prints "LOAD VOID PARASITE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadVoidParasiteTest,
	"Cataclysm.SaveLoad.VoidParasiteStacksComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadVoidParasiteTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
	IConsoleVariable* RollVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.VoidParasiteRoll"));
	const FString SeedBefore = SeedVariable ? SeedVariable->GetString() : FString();
	const FString RollBefore = RollVariable ? RollVariable->GetString() : FString();
	const bool bRan = TheVoidParasiteRoundTrip(*this);
	TestEqual(TEXT("the dungeon's seed is put back as it was"), SeedVariable ? SeedVariable->GetString() : FString(),
			  SeedBefore);
	TestEqual(TEXT("and the voidling roll"), RollVariable ? RollVariable->GetString() : FString(), RollBefore);
	return bRan;
}

namespace CataclysmSaveLoadTest
{
	/**
	 * ONE SAVE AND ONE LOAD OF A DUNGEON CARRYING `Rows`, the dungeon's seed pinned for the round trip and put back by its
	 * guard. `Before` is given the entered dungeon on its first floor and leaves it as it is to be saved, answering false
	 * when its set-up failed; the save is then written and the world destroyed. `After` is given the loaded world. Issue
	 * #753, Group 3d-1. `SubType`, when not `None`, is the placed dungeon's sub-type, so a Horde arena can be saved in
	 * (issue #3242); left `None`, the dungeon is placed as before.
	 */
	template <typename FBefore, typename FAfter>
	bool ARoundTripOfRows(FAutomationTestBase& Test, const TArray<FName>& Rows, FBefore&& Before, FAfter&& After,
						  ECataclysmDungeonSubType SubType = ECataclysmDungeonSubType::None)
	{
		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		FPinnedDungeonSeed PinnedSeed;
		if (!Test.TestNotNull(TEXT("set-up: the dungeon's seed can be pinned"), PinnedSeed.Variable))
		{
			return false;
		}
		PinnedSeed.Pin(1);
		{
			FDungeonScene Scene = MakeDungeonScene();
			if (!Test.TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
			{
				if (Scene.Base.World)
				{
					Scene.Base.World->DestroyWorld(false);
				}
				return false;
			}
			ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

			Saved.RunId = FGuid::NewGuid();
			Saved.CharacterId = FGuid::NewGuid();
			Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName,
										Scene.Mode->FloorNumber);
			const int32 DungeonId = SubType == ECataclysmDungeonSubType::None
										? PlaceADungeonCarrying(Test, Scene, Rows)
										: PlaceADungeonOfSubType(Test, Scene, Rows, SubType);
			if (!Test.TestTrue(TEXT("set-up: a dungeon carrying the rows was placed"), DungeonId != INDEX_NONE)
				|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
				|| !Before(*Scene.Mode, *Scene.Base.Character, *Scene.Base.World, PinnedSeed))
			{
				return false;
			}
			Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
			WaitForSlot(Saved.RunSlot());
		}

		FDungeonScene Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World,
																				 *Scene.Base.Character,
																				 Saved.CharacterId);
		Test.TestEqual(TEXT("the load put the character and its run back"),
					   static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
		After(*Scene.Mode, *Scene.Base.Character, *Scene.Base.World, Report);
		return true;
	}

	/** The seed put back as it was around a round trip, and the test's answer. */
	template <typename FBody>
	bool WithTheSeedPutBack(FAutomationTestBase& Test, FBody&& Body)
	{
		IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DungeonSeed"));
		const FString SeedBefore = SeedVariable ? SeedVariable->GetString() : FString();
		const bool bRan = Body();
		Test.TestEqual(TEXT("the dungeon's seed is put back as it was"),
					   SeedVariable ? SeedVariable->GetString() : FString(), SeedBefore);
		return bRan;
	}

	/**
	 * ECHOES OF THE PAST STANDING: two of floor 1's creatures killed by the player, floor 2 reached, the player stood at
	 * its entrance and the floor's first beat run, so both echoes stand across the floor, fifteen metres or more from
	 * the player and so beyond every creature's notice. Answers false when the set-up failed. Issue #2740.
	 */
	bool EchoesStanding(FAutomationTestBase& Test, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player)
	{
		TArray<ACataclysmEnemyCharacter*> Victims;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (Victims.Num() < 2 && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->PaysForItsDeath()
				&& !Enemy->bRaisedByARule && !Enemy->bCannotBeHurt)
			{
				Victims.Add(Enemy.Get());
			}
		}
		bool bAll = Test.TestEqual(TEXT("set-up: two of floor 1's creatures to kill"), Victims.Num(), 2);
		for (ACataclysmEnemyCharacter* Victim : Victims)
		{
			bAll = bAll && KillOnTheFloor(Test, Player, Victim, TEXT("a creature of floor 1"));
		}
		if (!bAll || !Test.TestTrue(TEXT("set-up: floor 2 was reached"), Mode.GoToFloor(2))
			|| !Test.TestEqual(TEXT("set-up: two of the last floor's dead are coming"), Mode.EchoesComingThisFloor(), 2))
		{
			return false;
		}
		StandAtTheEntrance(Mode, Player);
		BeatOnce(Mode);
		return Test.TestEqual(TEXT("set-up: both echoes stand"), Mode.EchoesStandingNow().Num(), 2);
	}

	/**
	 * The first `HowMany` echoes standing are stood half a metre from the player, within every creature's reach, where
	 * their walk in would bring them -- no brain runs in a test -- and one beat run, so each of them notices the player
	 * and strikes once. Answers how many of the floor's echoes are spent after it. Issue #2740.
	 */
	int32 BringTheEchoesIn(ACataclysmDungeonGameMode& Mode, const ACataclysmPlayerCharacter& Player, int32 HowMany)
	{
		const TArray<ACataclysmEnemyCharacter*> Echoes = Mode.EchoesStandingNow();
		const FVector Feet = Player.GetActorLocation();
		for (int32 Which = 0; Which < HowMany && Which < Echoes.Num(); ++Which)
		{
			const float Angle = PI * static_cast<float>(Which);
			Echoes[Which]->SetActorLocation(FVector(Feet.X + 50.0f * FMath::Cos(Angle), Feet.Y + 50.0f * FMath::Sin(Angle),
													Echoes[Which]->GetActorLocation().Z));
		}
		BeatOnce(Mode);
		return Mode.EchoesSpentThisFloor();
	}

	/** The most echoes standing at once over `Seconds` of the floor's beat, and the stage reached. */
	int32 MostEchoesOver(ACataclysmDungeonGameMode& Mode, float Seconds)
	{
		int32 Most = Mode.EchoesStandingNow().Num();
		for (int32 Beat = 0; Beat < BeatsOver(Seconds); ++Beat)
		{
			BeatOnce(Mode);
			Most = FMath::Max(Most, Mode.EchoesStandingNow().Num());
		}
		return Most;
	}

	/** The living creatures in the world the Plaguebearer rule has marked. */
	int32 MarkedPlaguebearersStanding(UWorld& World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			Count += IsValid(*It) && It->bIsPlaguebearer && !UCataclysmSkillEffects::IsDead(*It) ? 1 : 0;
		}
		return Count;
	}

	/** The first pinned seed from 1 to 20 whose floor 2 has a Plaguebearer; INDEX_NONE when none does. */
	int32 AFloorWithAPlaguebearer(ACataclysmDungeonGameMode& Mode, FPinnedDungeonSeed& PinnedSeed)
	{
		for (int32 Pinned = 1; Pinned <= 20; ++Pinned)
		{
			PinnedSeed.Pin(Pinned);
			if (Mode.GoToFloor(2) && Mode.PlaguebearerOnTheFloor())
			{
				return Pinned;
			}
		}
		return INDEX_NONE;
	}

	/** A drop at `At`, of a piece of gear, as Famished Beasts' own tests place one. */
	ACataclysmDroppedItem* AGearDropAt(UWorld& World, const FVector& At)
	{
		ACataclysmDroppedItem* Drop = World.SpawnActor<ACataclysmDroppedItem>(At, FRotator::ZeroRotator);
		if (Drop)
		{
			Drop->Item.Base = FName(TEXT("Greataxe"));
		}
		return Drop;
	}

	/** A creature's maximum health. */
	float MaximumHealthOf(const ACataclysmEnemyCharacter& Creature)
	{
		const UAbilitySystemComponent* Abilities = Creature.GetAbilitySystemComponent();
		return Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	}
}

/**
 * Echoes that struck before the save are not raised again by the load, so their strike is not taken twice. Until issue
 * #753 the load's floor change set their stage back and they rose and struck again. Group 3d-1, ruled 2026-10-30 (Q1);
 * per echo since issue #2740 (R7), whose save leaves each spent echo out of the walk's list. Saved while both stand a
 * beat after striking, before they vanish. Prints "LOAD ECHOES STRUCK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadEchoesStruckTest,
	"Cataclysm.SaveLoad.EchoesThatStruckBeforeASaveDoNotStrikeAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadEchoesStruckTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 StruckSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::EchoesOfThePastKey)},
			[this, &StruckSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
								 FPinnedDungeonSeed&)
			{
				if (!EchoesStanding(*this, Mode, Player))
				{
					return false;
				}
				StruckSaved = BringTheEchoesIn(Mode, Player, 2);
				return TestEqual(TEXT("set-up: both echoes have struck"), StruckSaved, 2)
					&& TestEqual(TEXT("set-up: and both still stand"), Mode.EchoesStandingNow().Num(), 2);
			},
			[this, &StruckSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
								 const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				const int32 Coming = Mode.EchoesComingThisFloor();
				const int32 Most = MostEchoesOver(Mode, 10.0f);
				const int32 Stage = Mode.EchoesStageNow();
				AddInfo(FString::Printf(TEXT("LOAD ECHOES STRUCK: %s (%s); saved with %d of 2 struck; after the load %d of "
											 "the last floor's dead to come, at most %d echo(es) standing over 10 s, "
											 "stage %d"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, StruckSaved, Coming, Most,
										Stage));
				TestEqual(TEXT("no echo that struck is left to come after the load"), Coming, 0);
				TestEqual(TEXT("no echo is raised again after the load"), Most, 0);
				TestEqual(TEXT("and the echoes are gone"), Stage, ACataclysmDungeonGameMode::EchoesGone);
			});
	});
}

/**
 * A HORDE DUNGEON SAVED WITH BLOOD BOND AND SUPPLY LINES CAN BE FINISHED ONCE LOADED: neither is carried any more, by the
 * dungeon or by the wave stood in, no wagon stands there, and no enemy is bound. A Horde that stood before 2026-12-30 may
 * have drawn them; the owner, 2026-12-27: "Blood Bond can't spawn in horde dungeons, or at least shouldn't be counted in
 * order to finish the dungeon". CONTROL: the row beside them, which works in an arena, is still carried.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadHordeRowsTest,
	"Cataclysm.SaveLoad.AHordeDungeonSavedWithBloodBondAndSupplyLinesLoadsWithoutThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadHordeRowsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		const FName Bond(Effects::BloodBondKey);
		const FName Wagon(Effects::SupplyLinesKey);
		const FName Works(Effects::StarvationCurseKey);
		return ARoundTripOfRows(*this, {Bond, Wagon, Works},
			[this, Bond, Wagon](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld&, FPinnedDungeonSeed&)
			{
				return TestTrue(TEXT("set-up: the dungeon is saved carrying both"),
								Mode.DungeonModifiers.Contains(Bond) && Mode.DungeonModifiers.Contains(Wagon))
					&& TestTrue(TEXT("set-up: in a wave"), Mode.FloorBrief.bWaveWalksIn);
			},
			[this, Bond, Wagon, Works](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld&,
									   const FCataclysmLoadReport&)
			{
				TestTrue(TEXT("set-up: it is a wave again"), Mode.FloorBrief.bWaveWalksIn);
				TestFalse(TEXT("**the dungeon no longer carries Blood Bond**"), Mode.DungeonModifiers.Contains(Bond));
				TestFalse(TEXT("**nor Supply Lines**"), Mode.DungeonModifiers.Contains(Wagon));
				TestFalse(TEXT("**and the wave does neither**"),
						  Mode.FloorBrief.Modifiers.Contains(Bond) || Mode.FloorBrief.Modifiers.Contains(Wagon));
				TestTrue(TEXT("no wagon stands there"), Mode.SupplyWagonNow() == nullptr);
				TestTrue(TEXT("CONTROL: the row that works in an arena is still carried"),
						 Mode.DungeonModifiers.Contains(Works) && Mode.FloorBrief.Modifiers.Contains(Works));
				int32 Bound = 0;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					Bound += IsValid(Enemy) && Enemy->bBloodBonded ? 1 : 0;
				}
				TestEqual(TEXT("no enemy is bound"), Bound, 0);
			},
			ECataclysmDungeonSubType::Horde);
	});
}

/**
 * Echoes standing and not yet struck at the save rise again after the load, and each still strikes once it comes within
 * its reach: the strike still owed is kept, its clock restarted (D1). Issue #753, Group 3d-1, ruled 2026-10-30 (Q1);
 * per echo since issue #2740. Prints "LOAD ECHOES PENDING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadEchoesPendingTest,
	"Cataclysm.SaveLoad.EchoesThatHadNotStruckAtASaveStillStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadEchoesPendingTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARoundTripOfRows(*this, {FName(Effects::EchoesOfThePastKey)},
			[this](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
			{
				return EchoesStanding(*this, Mode, Player)
					&& TestEqual(TEXT("set-up: none has struck"), Mode.EchoesSpentThisFloor(), 0);
			},
			[this](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
				   const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				const int32 Most = MostEchoesOver(Mode, 10.0f);
				const int32 Struck = BringTheEchoesIn(Mode, Player, 2);
				MostEchoesOver(Mode, Effects::EchoesVanishAfterSeconds); // The second after the strike, in which they go.
				const int32 Stage = Mode.EchoesStageNow();
				AddInfo(FString::Printf(TEXT("LOAD ECHOES PENDING: %s (%s); saved with none struck; after the load at most "
											 "%d echo(es) standing over 10 s, %d struck when brought in, stage %d"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Most, Struck, Stage));
				TestEqual(TEXT("both echoes rise again after the load"), Most, 2);
				TestEqual(TEXT("and each strikes when it comes within its reach"), Struck, 2);
				TestEqual(TEXT("and they go a second later"), Stage, ACataclysmDungeonGameMode::EchoesGone);
			});
	});
}

/**
 * One echo struck before the save and the other had not: after the load only the one still owed rises again, and it
 * strikes once it comes within its reach. Each echo on its own clock, so the save keeps each apart. Issue #2740, R7.
 * Prints "LOAD ECHOES ONE STRUCK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadEchoesOneStruckTest,
	"Cataclysm.SaveLoad.AnEchoThatStruckBeforeASaveStaysGoneAndOneThatHadNotRisesAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadEchoesOneStruckTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARoundTripOfRows(*this, {FName(Effects::EchoesOfThePastKey)},
			[this](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
			{
				return EchoesStanding(*this, Mode, Player)
					&& TestEqual(TEXT("set-up: one echo has struck"), BringTheEchoesIn(Mode, Player, 1), 1)
					&& TestEqual(TEXT("set-up: and both still stand"), Mode.EchoesStandingNow().Num(), 2);
			},
			[this](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
				   const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				const int32 Coming = Mode.EchoesComingThisFloor();
				const int32 Most = MostEchoesOver(Mode, 10.0f);
				const int32 Struck = BringTheEchoesIn(Mode, Player, 1);
				AddInfo(FString::Printf(TEXT("LOAD ECHOES ONE STRUCK: %s (%s); saved with 1 of 2 struck; after the load %d "
											 "of the last floor's dead to come, at most %d echo(es) standing over 10 s, "
											 "%d struck when brought in"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Coming, Most, Struck));
				TestEqual(TEXT("only the echo that had not struck is left to come"), Coming, 1);
				TestEqual(TEXT("and only it rises again"), Most, 1);
				TestEqual(TEXT("and it strikes when it comes within its reach"), Struck, 1);
			});
	});
}

/**
 * Lightforged Walls' barriers after a load: a barrier opened before the save is open, and one whose section still holds
 * creatures stays closed. Until this every barrier opened on the first beat, the restored creatures having no section.
 * Issue #753, Group 3d-1. Prints "LOAD SECTIONS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSectionsTest,
	"Cataclysm.SaveLoad.ASectionBarrierStaysClosedAfterALoadWhileItsCreaturesStand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadSectionsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 StandingSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::LightforgedWallsKey)},
			[this, &Seed, &StandingSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										  FPinnedDungeonSeed& PinnedSeed)
			{
				// TWO BARRIERS OR MORE, SECTIONS 0 AND 1 EACH HOLDING CREATURES, on the first pinned seed that gives them.
				for (int32 Pinned = 1; Pinned <= 20 && Seed == INDEX_NONE; ++Pinned)
				{
					PinnedSeed.Pin(Pinned);
					if (Mode.GoToFloor(2) && Mode.FloorSectionsNow().Boundaries.Num() >= 2 && Mode.StandingInSection(0) > 0
						&& Mode.StandingInSection(1) > 0)
					{
						Seed = Pinned;
					}
				}
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives two barriers and two held sections"),
							  Seed != INDEX_NONE))
				{
					return false;
				}
				// SECTION 0'S CREATURES SLAIN, which opens its barrier on the beat.
				TArray<ACataclysmEnemyCharacter*> InSectionZero;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (IsValid(Enemy) && Enemy->FloorSection == 0 && !UCataclysmSkillEffects::IsDead(Enemy)
						&& !Enemy->bRaisedByARule && !Enemy->bCannotBeHurt)
					{
						InSectionZero.Add(Enemy.Get());
					}
				}
				bool bAll = true;
				for (ACataclysmEnemyCharacter* Victim : InSectionZero)
				{
					bAll = bAll && KillOnTheFloor(*this, Player, Victim, TEXT("a creature of section 0"));
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				StandingSaved = Mode.StandingInSection(1);
				return bAll && TestEqual(TEXT("set-up: section 0 is empty"), Mode.StandingInSection(0), 0)
					&& TestFalse(TEXT("set-up: and its barrier open"), Mode.SectionBarrierIsClosed(0))
					&& TestTrue(TEXT("set-up: barrier 1 is closed"), Mode.SectionBarrierIsClosed(1));
			},
			[this, &Seed, &StandingSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										  const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const bool bZeroClosed = Mode.SectionBarrierIsClosed(0);
				const bool bOneClosed = Mode.SectionBarrierIsClosed(1);
				const int32 Standing = Mode.StandingInSection(1);
				AddInfo(FString::Printf(TEXT("LOAD SECTIONS on seed %d: %s (%s); after a beat barrier 0 %s, barrier 1 %s, "
											 "section 1 holds %d/%d"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										bZeroClosed ? TEXT("CLOSED") : TEXT("open"), bOneClosed ? TEXT("closed") : TEXT("OPEN"),
										Standing, StandingSaved));
				TestFalse(TEXT("the barrier opened before the save is open"), bZeroClosed);
				TestTrue(TEXT("barrier 1 stays closed"), bOneClosed);
				TestEqual(TEXT("its section still holds its creatures"), Standing, StandingSaved);
			});
	});
}

/**
 * The Plaguebearer after a load: the saved bearer is the rule's bearer again and its stacks come back, every other
 * creature carrying them. Until this its stacks cleared on the first beat, as at its death, and it came back an ordinary
 * hostile creature. Issue #753, Group 3d-1, ruled 2026-10-30 (Q2). Prints "LOAD PLAGUEBEARER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadPlaguebearerTest,
	"Cataclysm.SaveLoad.ThePlaguebearerAndItsStacksComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadPlaguebearerTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 StacksSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::PlaguebearerKey)},
			[this, &Seed, &StacksSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										FPinnedDungeonSeed& PinnedSeed)
			{
				Seed = AFloorWithAPlaguebearer(Mode, PinnedSeed);
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a Plaguebearer"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				for (int32 Beat = 0; Beat < BeatsOver(3.0f * Effects::PlaguebearerSecondsBetweenStacks); ++Beat)
				{
					BeatOnce(Mode);
				}
				StacksSaved = Mode.PlaguebearerStacksNow();
				return TestEqual(TEXT("set-up: three stacks"), StacksSaved, 3);
			},
			[this, &Seed, &StacksSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
										const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				ACataclysmEnemyCharacter* Bearer = Mode.PlaguebearerOnTheFloor();
				const int32 Stacks = Mode.PlaguebearerStacksNow();
				float Carried = 0.0f;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (IsValid(Enemy) && Enemy.Get() != Bearer && !UCataclysmSkillEffects::IsDead(Enemy))
					{
						Carried = Enemy->DamageMultiplierFrom(ACataclysmEnemyCharacter::PlaguebearerDamageSource);
						break;
					}
				}
				const int32 Marked = MarkedPlaguebearersStanding(World);
				AddInfo(FString::Printf(TEXT("LOAD PLAGUEBEARER on seed %d: %s (%s); after a beat the bearer %s, %d marked "
											 "standing, stacks %d/%d, %s, another creature's multiplier %.3f"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										Bearer ? TEXT("is back") : TEXT("is NONE"), Marked, Stacks, StacksSaved,
										Mode.PlaguebearerHasFallen() ? TEXT("FALLEN") : TEXT("not fallen"), Carried));
				TestNotNull(TEXT("the saved bearer is the rule's bearer again"), Bearer);
				TestEqual(TEXT("one creature standing marked as the bearer"), Marked, 1);
				TestEqual(TEXT("its stacks come back"), Stacks, StacksSaved);
				TestFalse(TEXT("and it has not fallen"), Mode.PlaguebearerHasFallen());
				TestEqual(TEXT("another creature carries the stacks"), Carried,
						  Effects::PlaguebearerMultiplier(StacksSaved), 0.0001f);
			});
	});
}

/**
 * A Plaguebearer killed before the save stays fallen after the load, and the load's first beat pays or counts nothing of
 * its death again: no drop is added and no creature comes. Issue #753, Group 3d-1, ruled 2026-10-30 (Q2). Prints "LOAD
 * PLAGUEBEARER FALLEN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadPlaguebearerFallenTest,
	"Cataclysm.SaveLoad.APlaguebearerKilledBeforeASaveStaysFallenAndPaysNothingAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadPlaguebearerFallenTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 DropsSaved = -1;
		int32 CreaturesSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::PlaguebearerKey)},
			[this, &Seed, &DropsSaved, &CreaturesSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player,
														UWorld& World, FPinnedDungeonSeed& PinnedSeed)
			{
				Seed = AFloorWithAPlaguebearer(Mode, PinnedSeed);
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a Plaguebearer"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				for (int32 Beat = 0; Beat < BeatsOver(3.0f * Effects::PlaguebearerSecondsBetweenStacks); ++Beat)
				{
					BeatOnce(Mode);
				}
				if (!KillOnTheFloor(*this, Player, Mode.PlaguebearerOnTheFloor(), TEXT("the Plaguebearer")))
				{
					return false;
				}
				BeatOnce(Mode);
				DropsSaved = DropsLying(World);
				CreaturesSaved = OrdinaryCreaturesStanding(World);
				return TestTrue(TEXT("set-up: it has fallen"), Mode.PlaguebearerHasFallen())
					&& TestEqual(TEXT("set-up: and its stacks are cleared"), Mode.PlaguebearerStacksNow(), 0);
			},
			[this, &Seed, &DropsSaved, &CreaturesSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player,
														UWorld& World, const FCataclysmLoadReport& Report)
			{
				const bool bFallenAtTheLoad = Mode.PlaguebearerHasFallen();
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const int32 Drops = DropsLying(World);
				const int32 Creatures = OrdinaryCreaturesStanding(World);
				AddInfo(FString::Printf(TEXT("LOAD PLAGUEBEARER FALLEN on seed %d: %s (%s); fallen at the load %s, after a "
											 "beat %s, stacks %d, %d marked standing; drops %d/%d, creatures %d/%d"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										bFallenAtTheLoad ? TEXT("yes") : TEXT("NO"),
										Mode.PlaguebearerHasFallen() ? TEXT("yes") : TEXT("NO"), Mode.PlaguebearerStacksNow(),
										MarkedPlaguebearersStanding(World), DropsSaved, Drops, CreaturesSaved, Creatures));
				TestTrue(TEXT("it is fallen straight after the load, before any beat"), bFallenAtTheLoad);
				TestTrue(TEXT("and after a beat"), Mode.PlaguebearerHasFallen());
				TestEqual(TEXT("its stacks stay cleared"), Mode.PlaguebearerStacksNow(), 0);
				TestEqual(TEXT("no creature stands marked as the bearer"), MarkedPlaguebearersStanding(World), 0);
				TestEqual(TEXT("its death paid no drop again"), Drops, DropsSaved);
				TestEqual(TEXT("and brought no creature"), Creatures, CreaturesSaved);
			});
	});
}

/**
 * Quarantine Breach's released creatures are its released creatures again after a load, so a death spreads a patch.
 * Until this they came back as ordinary creatures and their deaths spread nothing. Issue #753, Group 3d-1. Prints "LOAD
 * QUARANTINE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadQuarantineReleasedTest,
	"Cataclysm.SaveLoad.AReleasedCreatureStillSpreadsTheInfectionAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadQuarantineReleasedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 ReleasedSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::QuarantineBreachKey)},
			[this, &Seed, &ReleasedSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										  FPinnedDungeonSeed& PinnedSeed)
			{
				for (int32 Pinned = 1; Pinned <= 20 && Seed == INDEX_NONE; ++Pinned)
				{
					PinnedSeed.Pin(Pinned);
					if (Mode.GoToFloor(2) && Mode.QuarantineNow())
					{
						Seed = Pinned;
					}
				}
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a containment"), Seed != INDEX_NONE)
					|| !KillOnTheFloor(*this, Player, Mode.QuarantineNow(), TEXT("the containment")))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				ReleasedSaved = Mode.QuarantineReleasedStanding().Num();
				return TestTrue(TEXT("set-up: creatures were released"), ReleasedSaved > 0)
					&& TestEqual(TEXT("set-up: and no patch burns"), Mode.QuarantinePatchesNow().Num(), 0);
			},
			[this, &Seed, &ReleasedSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										  const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const TArray<ACataclysmEnemyCharacter*> Released = Mode.QuarantineReleasedStanding();
				int32 Patches = -1;
				if (!Released.IsEmpty() && KillOnTheFloor(*this, Player, Released[0], TEXT("a released creature")))
				{
					Patches = Mode.QuarantinePatchesNow().Num();
				}
				AddInfo(FString::Printf(TEXT("LOAD QUARANTINE on seed %d: %s (%s); released standing %d/%d; patches after "
											 "one released death %d"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Released.Num(),
										ReleasedSaved, Patches));
				TestEqual(TEXT("the released creatures come back as released"), Released.Num(), ReleasedSaved);
				if (!Released.IsEmpty())
				{
					TestEqual(TEXT("and a released creature's death spreads a patch"), Patches, 1);
				}
			});
	});
}

/**
 * Famished Beasts after a load: an eater keeps its drops eaten and its damage bonus, the floor its count, and a drop eaten
 * after the load replaces the health share already in the saved maximum instead of going on top of it (#2181). Issue #753,
 * Group 3d-1. Prints "LOAD FAMISHED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadFamishedTest,
	"Cataclysm.SaveLoad.AFamishedEaterKeepsItsDropsAndShareAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadFamishedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		float MaximumSaved = -1.0f;
		return ARoundTripOfRows(*this, {FName(Effects::FamishedBeastsKey)},
			[this, &MaximumSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
								  FPinnedDungeonSeed&)
			{
				if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode.GoToFloor(2)))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				// AN EATER WITH NO OTHER CREATURE WITHIN TWICE THE EATING REACH, so the drops under it are its own.
				ACataclysmEnemyCharacter* Eater = nullptr;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (Eater || !IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || !Enemy->bSeeksDropsForTheFloorRule)
					{
						continue;
					}
					bool bAlone = true;
					for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
					{
						bAlone = bAlone && (*It == Enemy.Get()
											|| FVector::Dist2D(It->GetActorLocation(), Enemy->GetActorLocation())
												> 2.0f * Effects::FamishedBeastsEatWithinCm);
					}
					Eater = bAlone ? Enemy.Get() : nullptr;
				}
				if (!TestNotNull(TEXT("set-up: a creature that eats, alone"), Eater))
				{
					return false;
				}
				for (int32 Drop = 0; Drop < 2; ++Drop)
				{
					AGearDropAt(World, Eater->GetActorLocation());
					BeatOnce(Mode);
				}
				MaximumSaved = MaximumHealthOf(*Eater);
				return TestEqual(TEXT("set-up: it ate two"), Eater->DropsEaten, 2)
					&& TestEqual(TEXT("set-up: the floor counts two"), Mode.FamishedBeastsDropsEatenNow(), 2);
			},
			[this, &MaximumSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
								  const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const int32 CountAfter = Mode.FamishedBeastsDropsEatenNow();
				// THE EATER IS THE CREATURE STANDING WHERE IT STOOD, its record having put it there.
				ACataclysmEnemyCharacter* Eater = nullptr;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy)
						&& FMath::IsNearlyEqual(MaximumHealthOf(*Enemy), MaximumSaved, 0.01f)
						&& (!Eater || Enemy->DropsEaten > Eater->DropsEaten))
					{
						Eater = Enemy.Get();
					}
				}
				if (!TestNotNull(TEXT("set-up: the eater stands after the load"), Eater))
				{
					return;
				}
				const int32 EatenAfterLoad = Eater->DropsEaten;
				const float DamageAfterLoad =
					Eater->DamageMultiplierFrom(ACataclysmEnemyCharacter::FamishedBeastsDamageSource);
				AGearDropAt(World, Eater->GetActorLocation());
				BeatOnce(Mode);
				const float MaximumAfterAnother = MaximumHealthOf(*Eater);
				const float Expected = MaximumSaved / Effects::FamishedBeastsMultiplier(2) * Effects::FamishedBeastsMultiplier(3);
				AddInfo(FString::Printf(TEXT("LOAD FAMISHED: %s (%s); after a beat the eater %d eaten, damage %.3f, the floor "
											 "%d; after another drop %d eaten, damage %.3f, maximum %.2f (saved %.2f, "
											 "expected %.2f)"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, EatenAfterLoad,
										DamageAfterLoad, CountAfter, Eater->DropsEaten,
										Eater->DamageMultiplierFrom(ACataclysmEnemyCharacter::FamishedBeastsDamageSource),
										MaximumAfterAnother, MaximumSaved, Expected));
				TestEqual(TEXT("it ate two before the save"), EatenAfterLoad, 2);
				TestEqual(TEXT("and keeps its damage bonus"), DamageAfterLoad, Effects::FamishedBeastsMultiplier(2), 0.0001f);
				TestEqual(TEXT("the floor still counts two"), CountAfter, 2);
				TestEqual(TEXT("three after another"), Eater->DropsEaten, 3);
				TestEqual(TEXT("its damage after another"),
						  Eater->DamageMultiplierFrom(ACataclysmEnemyCharacter::FamishedBeastsDamageSource),
						  Effects::FamishedBeastsMultiplier(3), 0.0001f);
				TestEqual(TEXT("its maximum after another replaces the share, not adds to it"), MaximumAfterAnother, Expected,
						  0.5f);
			});
	});
}

/**
 * A VENGEFUL WRAITH COMES BACK FROM A LOAD A WRAITH, AND A CREATURE DEAD RISING RAISED BESIDE IT DOES NOT. Issue #2725.
 * One of floor 1's creatures is killed by the player on a dungeon carrying both rows, both rolls pinned to rise, so the
 * one kill raises a wraith and a Dead Rising creature; the save is written and loaded into a new world. The wraith is
 * found after the load by its saved sight, thirty times its kind's, which the load puts back whatever its role: it is
 * in the rule's list again and marked a wraith, takes a tenth of every hit, holds its 20% increased damage as its own
 * part, and still pays nothing. THE CONTROL is the Dead Rising creature: it comes back risen and paying nothing, as the
 * wraith does, with none of the wraith's figures and outside the list, so the load tells the two apart by the saved
 * field and not by `bRisenFromTheDead`, which both carry. Prints "LOAD VENGEFUL WRAITH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadVengefulWraithTest,
	"Cataclysm.SaveLoad.AVengefulWraithComesBackAWraithAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadVengefulWraithTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FPinnedConsoleValue WraithRises(TEXT("Cataclysm.VengefulWraithRoll"), TEXT("0"));
	FPinnedConsoleValue DeadRise(TEXT("Cataclysm.DeadRisingRoll"), TEXT("0"));
	if (!TestNotNull(TEXT("set-up: the wraith roll can be pinned"), WraithRises.Variable)
		|| !TestNotNull(TEXT("set-up: the Dead Rising roll can be pinned"), DeadRise.Variable))
	{
		return false;
	}

	// A CREATURE'S MULTIPLICATIVE DAMAGE REDUCTION, the attribute the wraith's 90 is written on.
	const auto ReductionOf = [](const ACataclysmEnemyCharacter& Creature)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Creature);
		return Abilities
			? Abilities->GetNumericAttribute(UCataclysmCombatAttributeSet::GetDamageReductionMoreAttribute())
			: -1.0f;
	};

	return WithTheSeedPutBack(*this, [this, &ReductionOf]()
	{
		return ARoundTripOfRows(*this, {FName(Effects::VengefulWraithsKey), FName(Effects::DeadRisingKey)},
			[this, &ReductionOf](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
								 FPinnedDungeonSeed&)
			{
				ACataclysmEnemyCharacter* Victim = nullptr;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (!Victim && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->PaysForItsDeath()
						&& !Enemy->bRaisedByARule && !Enemy->bCannotBeHurt)
					{
						Victim = Enemy.Get();
					}
				}
				if (!KillOnTheFloor(*this, Player, Victim, TEXT("a creature of floor 1")))
				{
					return false;
				}
				const TArray<ACataclysmEnemyCharacter*> Wraiths = Mode.VengefulWraithsStandingNow();
				int32 DeadRisen = 0;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					DeadRisen += IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->bRisenFromTheDead
						&& !Enemy->bIsVengefulWraith ? 1 : 0;
				}
				return TestEqual(TEXT("set-up: the kill raised one wraith"), Wraiths.Num(), 1)
					&& TestEqual(TEXT("set-up: with the row's reduction"), ReductionOf(*Wraiths[0]),
								 Effects::VengefulWraithsDamageReductionMore, 0.01f)
					&& TestEqual(TEXT("set-up: and one Dead Rising creature"), DeadRisen, 1);
			},
			[this, &ReductionOf](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld& World,
								 const FCataclysmLoadReport& Report)
			{
				// THE TWO RISEN CREATURES, told apart by the sight the load puts back for any creature.
				ACataclysmEnemyCharacter* Wraith = nullptr;
				ACataclysmEnemyCharacter* Risen = nullptr;
				int32 RisenCount = 0;
				for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
				{
					if (!IsValid(*It) || UCataclysmSkillEffects::IsDead(*It) || !It->bRisenFromTheDead)
					{
						continue;
					}
					++RisenCount;
					if (FMath::IsNearlyEqual(It->SightRadiusMultiplier, Effects::VengefulWraithsSightMultiplier))
					{
						Wraith = *It;
					}
					else
					{
						Risen = *It;
					}
				}
				const TArray<ACataclysmEnemyCharacter*> Wraiths = Mode.VengefulWraithsStandingNow();
				AddInfo(FString::Printf(TEXT("LOAD VENGEFUL WRAITH: %s (%s); %d risen; %d in the list; the wraith %s, "
											 "reduction %.1f, increase %.1f%%; the Dead Rising creature %s, reduction %.1f, "
											 "increase %.1f%%"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, RisenCount, Wraiths.Num(),
										Wraith && Wraith->bIsVengefulWraith ? TEXT("marked") : TEXT("NOT MARKED"),
										Wraith ? ReductionOf(*Wraith) : -1.0f,
										Wraith ? Wraith->RuleDamagePartFrom(ACataclysmEnemyCharacter::VengefulWraithsDamageSource)
													 .IncreasedPercent
											   : -1.0f,
										Risen && Risen->bIsVengefulWraith ? TEXT("MARKED") : TEXT("unmarked"),
										Risen ? ReductionOf(*Risen) : -1.0f,
										Risen ? Risen->RuleDamagePartFrom(ACataclysmEnemyCharacter::VengefulWraithsDamageSource)
													.IncreasedPercent
											  : -1.0f));
				if (!TestEqual(TEXT("set-up: both risen creatures came back"), RisenCount, 2)
					|| !TestNotNull(TEXT("set-up: the one that sees across the floor"), Wraith)
					|| !TestNotNull(TEXT("set-up: and the one that does not"), Risen))
				{
					return;
				}
				TestTrue(TEXT("the wraith is in the rule's list again"), Wraiths.Contains(Wraith));
				TestTrue(TEXT("and marked a wraith"), Wraith->bIsVengefulWraith);
				TestEqual(TEXT("it takes a tenth of every hit"), ReductionOf(*Wraith),
						  Effects::VengefulWraithsDamageReductionMore, 0.01f);
				TestEqual(TEXT("its 20% increased damage is its own part"),
						  Wraith->RuleDamagePartFrom(ACataclysmEnemyCharacter::VengefulWraithsDamageSource).IncreasedPercent,
						  Effects::VengefulWraithsIncreasePercent, 0.01f);
				TestFalse(TEXT("and it still pays nothing"), Wraith->PaysForItsDeath());
				TestFalse(TEXT("CONTROL: the Dead Rising creature is not in the list"), Wraiths.Contains(Risen));
				TestFalse(TEXT("CONTROL: nor marked a wraith"), Risen->bIsVengefulWraith);
				TestEqual(TEXT("CONTROL: it takes every hit in full"), ReductionOf(*Risen), 0.0f, 0.01f);
				TestEqual(TEXT("CONTROL: with no wraith's increase"),
						  Risen->RuleDamagePartFrom(ACataclysmEnemyCharacter::VengefulWraithsDamageSource).IncreasedPercent,
						  0.0f, 0.01f);
				TestFalse(TEXT("CONTROL: and it pays nothing, as a risen creature"), Risen->PaysForItsDeath());
			});
	});
}

namespace CataclysmSaveLoadTest
{
	/** The living creatures in `World` marked a Demon Prince. Issue #3071. */
	int32 DemonPrincesStanding(UWorld& World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			Count += IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) && It->bIsADemonPrince ? 1 : 0;
		}
		return Count;
	}

	/**
	 * The living creature nearest `Where`, within a metre, that `Matches` accepts, or null: how the tests below find a
	 * creature after a load by where it was saved, without asking the mark under test. Issue #3071.
	 */
	template <typename FMatches>
	ACataclysmEnemyCharacter* StandingNear(UWorld& World, const FVector& Where, FMatches&& Matches)
	{
		ACataclysmEnemyCharacter* Nearest = nullptr;
		float NearestCm = 100.0f;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			const float Cm = IsValid(*It) ? FVector::Dist2D(It->GetActorLocation(), Where) : TNumericLimits<float>::Max();
			if (Cm <= NearestCm && !UCataclysmSkillEffects::IsDead(*It) && Matches(**It))
			{
				Nearest = *It;
				NearestCm = Cm;
			}
		}
		return Nearest;
	}
}

/**
 * A DEMON PRINCE COMES BACK FROM A LOAD A PRINCE, AND ITS DEATH STILL BRINGS NONE. Issue #3071. One of floor 1's
 * creatures is killed by the player on a dungeon carrying Demon Prince, the roll pinned to rise, so a prince stands; the
 * save is written and loaded into a new world. The prince is found after the load by where it stood and its rung, not
 * by its mark: it is marked a prince, "Demon Prince" stands under its bar, and the player's kill of it, the roll still
 * pinned to rise, brings no prince (ruled 2026-12-02, issue #3027). THE CONTROL is the kill of an ordinary creature
 * after it, which brings one, so the roll rises in the loaded world and the prince's refusal is its mark's doing. Until
 * #3071 the load lost the mark: no name, and the prince's death brought another. Prints "LOAD DEMON PRINCE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDemonPrinceTest,
	"Cataclysm.SaveLoad.ADemonPrinceComesBackNamedAndItsDeathStillBringsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDemonPrinceTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FPinnedConsoleValue PrinceRises(TEXT("Cataclysm.DemonPrinceRoll"), TEXT("0"));
	if (!TestNotNull(TEXT("set-up: the prince roll can be pinned"), PrinceRises.Variable))
	{
		return false;
	}

	FVector PrinceAt = FVector::ZeroVector;
	return WithTheSeedPutBack(*this, [this, &PrinceAt]()
	{
		return ARoundTripOfRows(*this, {FName(Effects::DemonPrinceKey)},
			[this, &PrinceAt](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
							  FPinnedDungeonSeed&)
			{
				ACataclysmEnemyCharacter* Victim = nullptr;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (!Victim && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->PaysForItsDeath()
						&& !Enemy->bRaisedByARule && !Enemy->bCannotBeHurt)
					{
						Victim = Enemy.Get();
					}
				}
				if (!KillOnTheFloor(*this, Player, Victim, TEXT("a creature of floor 1")))
				{
					return false;
				}
				ACataclysmEnemyCharacter* Prince = nullptr;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->bIsADemonPrince)
					{
						Prince = Enemy.Get();
					}
				}
				if (!TestEqual(TEXT("set-up: the kill brought one prince"), DemonPrincesStanding(World), 1)
					|| !TestNotNull(TEXT("set-up: on the floor's list"), Prince))
				{
					return false;
				}
				PrinceAt = Prince->GetActorLocation();
				return TestEqual(TEXT("set-up: at the prince's rung"), Prince->RarityStep, Effects::DemonPrinceRung);
			},
			[this, &PrinceAt](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
							  const FCataclysmLoadReport& Report)
			{
				ACataclysmEnemyCharacter* Prince = StandingNear(World, PrinceAt, [](const ACataclysmEnemyCharacter& One)
				{
					return One.RarityStep == Effects::DemonPrinceRung;
				});
				const int32 PrincesLoaded = DemonPrincesStanding(World);
				const FString Line = Prince ? UCataclysmCombatOverlay::StatusLineFor(Prince) : FString(TEXT("(none)"));
				if (!TestNotNull(TEXT("set-up: a creature at the prince's rung stands where the prince stood"), Prince))
				{
					return;
				}
				const bool bPrinceMarked = Prince->bIsADemonPrince;
				const int32 StandingBefore = Mode.LivingFloorEnemies();
				const bool bKilled = KillOnTheFloor(*this, Player, Prince, TEXT("the loaded prince"));
				const int32 PrincesAfterItsDeath = DemonPrincesStanding(World);
				const int32 StandingAfter = Mode.LivingFloorEnemies();

				// THE CONTROL: an ordinary creature's death, the roll still pinned to rise.
				ACataclysmEnemyCharacter* Ordinary = nullptr;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (!Ordinary && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->PaysForItsDeath()
						&& !Enemy->bRaisedByARule && !Enemy->bCannotBeHurt && !Enemy->bIsADemonPrince)
					{
						Ordinary = Enemy.Get();
					}
				}
				const bool bControlKilled = KillOnTheFloor(*this, Player, Ordinary, TEXT("an ordinary creature"));
				const int32 PrincesAfterTheControl = DemonPrincesStanding(World);

				AddInfo(FString::Printf(TEXT("LOAD DEMON PRINCE: %s (%s); the prince %s, line \"%s\"; %d marked after the "
											 "load; its death: %d marked, %d standing (%d before); an ordinary death: %d "
											 "marked"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										bPrinceMarked ? TEXT("marked") : TEXT("NOT MARKED"), *Line, PrincesLoaded,
										PrincesAfterItsDeath, StandingAfter, StandingBefore, PrincesAfterTheControl));
				TestTrue(TEXT("the loaded prince is marked a prince"), bPrinceMarked);
				TestTrue(TEXT("\"Demon Prince\" stands under its bar"), Line.Contains(TEXT("Demon Prince")));
				TestEqual(TEXT("it is the one prince standing"), PrincesLoaded, 1);
				if (bKilled)
				{
					TestEqual(TEXT("its death brought no prince"), PrincesAfterItsDeath, 0);
					TestEqual(TEXT("and nothing rose in its place"), StandingAfter, StandingBefore - 1);
				}
				if (bControlKilled)
				{
					TestEqual(TEXT("CONTROL: an ordinary creature's death after the load brought one"),
							  PrincesAfterTheControl, 1);
				}
			});
	});
}

/**
 * A VAMPIRE LORD COMES BACK FROM A LOAD A LORD, AND ITS DEATH BRINGS A PRINCE AS AN UNLOADED LORD'S DOES. Issue #3071,
 * and the coordinating session's addition of 2026-12-03. A dungeon carries Obsidian Sarcophagi and Demon Prince; floor 2
 * on the first pinned seed with two coffins; creatures killed beside each coffin until both lords have come, the prince
 * roll pinned not to rise. Then, pinned to rise, the first lord is killed WITHOUT A LOAD: one prince. The save is written
 * with the second lord and that prince standing, and loaded into a new world. The lord is found by where it stood and
 * its sight, thirty times its kind's, not by its mark: it is marked a lord and not a prince, "Vampire Lord" stands under
 * its bar, and the player's kill of it brings exactly one prince, as the first lord's did. The prince saved beside it
 * comes back marked, so it is the one marked prince before the lord's death. Prints "LOAD VAMPIRE LORD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadVampireLordTest,
	"Cataclysm.SaveLoad.AVampireLordComesBackNamedAndItsDeathBringsAPrinceAsBeforeTheLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadVampireLordTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FPinnedConsoleValue PrinceRoll(TEXT("Cataclysm.DemonPrinceRoll"), TEXT("99"));
	if (!TestNotNull(TEXT("set-up: the prince roll can be pinned"), PrinceRoll.Variable))
	{
		return false;
	}

	FVector LordAt = FVector::ZeroVector;
	int32 PrincesFromTheFirstLord = -1;
	return WithTheSeedPutBack(*this, [this, &PrinceRoll, &LordAt, &PrincesFromTheFirstLord]()
	{
		return ARoundTripOfRows(*this, {FName(Effects::ObsidianSarcophagiKey), FName(Effects::DemonPrinceKey)},
			[this, &PrinceRoll, &LordAt, &PrincesFromTheFirstLord](ACataclysmDungeonGameMode& Mode,
																   ACataclysmPlayerCharacter& Player, UWorld& World,
																   FPinnedDungeonSeed& PinnedSeed)
			{
				// FLOOR 2 ON THE FIRST PINNED SEED WHOSE FLOOR HOLDS TWO COFFINS, as the rule creatures' round trip finds one.
				int32 Seed = INDEX_NONE;
				for (int32 Pinned = 1; Pinned <= 20 && Seed == INDEX_NONE; ++Pinned)
				{
					PinnedSeed.Pin(Pinned);
					if (Mode.GoToFloor(2) && Mode.SarcophagiNow().Num() >= 2)
					{
						Seed = Pinned;
					}
				}
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 places two coffins on floor 2"), Seed != INDEX_NONE))
				{
					return false;
				}

				// EACH COFFIN'S LORD, by creatures of the floor killed beside it until it comes.
				const TArray<ACataclysmEnemyCharacter*> Coffins = Mode.SarcophagiNow();
				for (int32 Which = 0; Which < 2; ++Which)
				{
					for (int32 Death = 0; Death < 2 * Effects::ObsidianSarcophagiDeathsForTheLord
										  && !Mode.SarcophagusLordCame(Coffins[Which]); ++Death)
					{
						FCataclysmSavedCreature Record;
						Record.ArchetypeRow = FName(TEXT("Brute"));
						Record.Location = Coffins[Which]->GetActorLocation() + FVector(300.0f, 50.0f * Death, 0.0f);
						Record.Health = 100.0f;
						Record.MaxHealth = 100.0f;
						ACataclysmEnemyCharacter* Beside = FCataclysmSaveApply::CreatureInto(World, Record);
						if (Beside)
						{
							Beside->bDiesUnpaid = false;
							Mode.FloorEnemies.Add(Beside);
						}
						if (!KillOnTheFloor(*this, Player, Beside, TEXT("a creature beside a coffin")))
						{
							return false;
						}
					}
				}
				TArray<ACataclysmEnemyCharacter*> Lords;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->bIsAVampireLord)
					{
						Lords.Add(Enemy.Get());
					}
				}
				if (!TestEqual(TEXT("set-up: both coffins' lords came"), Lords.Num(), 2)
					|| !TestEqual(TEXT("set-up: and no prince, the roll pinned not to rise"), DemonPrincesStanding(World), 0))
				{
					return false;
				}

				// THE FIRST LORD'S DEATH WITHOUT A LOAD, the roll now pinned to rise.
				PrinceRoll.Variable->Set(TEXT("0"), ECVF_SetByConsole);
				if (!KillOnTheFloor(*this, Player, Lords[0], TEXT("the first lord")))
				{
					return false;
				}
				PrincesFromTheFirstLord = DemonPrincesStanding(World);
				LordAt = Lords[1]->GetActorLocation();
				return TestEqual(TEXT("set-up: the first lord's death, without a load, brought one prince"),
								 PrincesFromTheFirstLord, 1);
			},
			[this, &LordAt, &PrincesFromTheFirstLord](ACataclysmDungeonGameMode&, ACataclysmPlayerCharacter& Player,
													  UWorld& World, const FCataclysmLoadReport& Report)
			{
				ACataclysmEnemyCharacter* Lord = StandingNear(World, LordAt, [](const ACataclysmEnemyCharacter& One)
				{
					return FMath::IsNearlyEqual(One.SightRadiusMultiplier, Effects::VengefulWraithsSightMultiplier);
				});
				const int32 PrincesLoaded = DemonPrincesStanding(World);
				const FString Line = Lord ? UCataclysmCombatOverlay::StatusLineFor(Lord) : FString(TEXT("(none)"));
				if (!TestNotNull(TEXT("set-up: a creature seeing across the floor stands where the lord stood"), Lord))
				{
					return;
				}
				const bool bLordMarked = Lord->bIsAVampireLord;
				const bool bLordAPrince = Lord->bIsADemonPrince;
				const bool bKilled = KillOnTheFloor(*this, Player, Lord, TEXT("the loaded lord"));
				const int32 PrincesAfter = DemonPrincesStanding(World);

				AddInfo(FString::Printf(TEXT("LOAD VAMPIRE LORD: %s (%s); the lord %s%s, line \"%s\"; %d marked prince(s) "
											 "after the load; its death: %d (the first lord's, unloaded: %d)"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										bLordMarked ? TEXT("marked") : TEXT("NOT MARKED"),
										bLordAPrince ? TEXT(", MARKED A PRINCE") : TEXT(""), *Line, PrincesLoaded,
										PrincesAfter, PrincesFromTheFirstLord));
				TestTrue(TEXT("the loaded lord is marked a lord"), bLordMarked);
				TestFalse(TEXT("and not a prince"), bLordAPrince);
				TestTrue(TEXT("\"Vampire Lord\" stands under its bar"), Line.Contains(TEXT("Vampire Lord")));
				TestEqual(TEXT("the prince saved beside it came back marked, the one prince standing"), PrincesLoaded, 1);
				if (bKilled)
				{
					TestEqual(TEXT("its death brought one prince, as the first lord's did without a load"),
							  PrincesAfter - PrincesLoaded, PrincesFromTheFirstLord);
				}
			});
	});
}

/**
 * A creature that ate two drops and holds three souls, saved, restored, then raised a rung by Volatile Evolution, carries
 * each health share exactly once: its maximum is the new rung's own maximum, rebuilt from the starting maximum it was
 * saved with, times Famished Beasts' multiplier for two drops, plus Soul Harvest's health for three souls on that. Issue
 * #2181, the round trip it asks for. THE FAULTS IT GUARDS: a restored creature rebuilt from a starting maximum the save
 * did not keep, and a share lost or put on twice when a rung change after a load writes the stat block over. Prints
 * "LOAD RUNG SHARES".
 *
 * THE SOULS ARE PUT ON THROUGH THE RESTORE'S OWN CALL, as `ACreaturesHeldSoulsAndTheFedBossComeBack` puts them, which
 * is what a soul given in play does: a holding made with nothing added, and the figures applied. AFTER the drops are
 * eaten, so Soul Harvest's share is reckoned on the maximum that already holds Famished Beasts', the order the rung
 * change puts them back in.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRungSharesTest,
	"Cataclysm.SaveLoad.ARestoredEatersSharesAreCarriedOnceThroughARungChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRungSharesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	constexpr int32 DropsToEat = 2;
	constexpr int32 SoulsToHold = 3;
	// A HUNDREDTH OF A POINT, because a floor 2 creature's maximum is about ten points: a tolerance of half a point
	// would let a share wrong by a quarter of a point pass. Float error on figures this size is far below it.
	constexpr float Tolerance = 0.01f;

	// A CREATURE'S OWN MAXIMUM ON ITS RUNG, as `ACataclysmEnemyCharacter::ApplyStartingAttributes` rebuilds it: the
	// starting maximum times the rung's health scaling, its rows' multiplier and its commander's.
	auto OwnMaximum = [](const ACataclysmEnemyCharacter& Creature, float Starting)
	{
		float HealthScale = 1.0f;
		float DamageScale = 1.0f;
		float ArmourScale = 1.0f;
		UCataclysmEnemyRarity::ScalingFromCommon(UCataclysmEnemyRarity::LoadEnemyRarityTable(), Creature.RarityStep,
												 HealthScale, DamageScale, ArmourScale);
		// AND THE TIER-1 HERALD AND LEGENDARY CUT, a test world being tier 1 (2026-12-16): half for rungs 2 and 3.
		// Written out; `Cataclysm.EnemyStrength.` tests the cut.
		const float TierOneCut = (Creature.RarityStep == 2 || Creature.RarityStep == 3) ? 0.5f : 1.0f;
		return Starting * HealthScale * TierOneCut * UCataclysmEnemyModifiers::MaxHealthMultiplier(Creature.ModifierRows)
			* Creature.GetCommanderHealthMultiplier();
	};
	// AND ITS MAXIMUM WITH EACH SHARE ON IT ONCE: Famished Beasts' multiplier on its own, Soul Harvest's health on that.
	auto WithBothShares = [DropsToEat, SoulsToHold](float Own)
	{
		const float WithFamished = Own * UCataclysmDungeonModifierEffects::FamishedBeastsMultiplier(DropsToEat);
		return WithFamished + UCataclysmDungeonModifierEffects::SoulHarvestHealthAdded(WithFamished, SoulsToHold);
	};

	IConsoleVariable* RollVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.VolatileEvolutionRoll"));
	const FString RollBefore = RollVariable ? RollVariable->GetString() : FString();
	const bool bRan = WithTheSeedPutBack(*this, [this, DropsToEat, SoulsToHold, Tolerance, &OwnMaximum, &WithBothShares]()
	{
		// NO CREATURE MUTATES UNTIL THE TEST SAYS SO: a roll of 100 is never under the chance.
		FPinnedConsoleValue NoMutation(TEXT("Cataclysm.VolatileEvolutionRoll"), TEXT("100"));
		if (!TestNotNull(TEXT("set-up: the mutation roll can be pinned"), NoMutation.Variable))
		{
			return false;
		}
		int32 Seed = INDEX_NONE;
		FVector EaterAt = FVector::ZeroVector;
		float StartingSaved = -1.0f;
		float MaximumSaved = -1.0f;
		return ARoundTripOfRows(*this,
			{FName(Effects::FamishedBeastsKey), FName(Effects::SoulHarvestKey), FName(Effects::VolatileEvolutionKey)},
			[this, &Seed, &EaterAt, &StartingSaved, &MaximumSaved, DropsToEat, SoulsToHold, Tolerance, &OwnMaximum,
				 &WithBothShares](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
				FPinnedDungeonSeed& PinnedSeed)
			{
				// AN EATER WITH NO OTHER CREATURE WITHIN TWICE THE EATING REACH, so the drops under it are its own, and
				// UNDER VOLATILE EVOLUTION'S CEILING, so it can rise. The first seed from 1 to 20 whose floor 2 has one.
				ACataclysmEnemyCharacter* Eater = nullptr;
				for (int32 Pinned = 1; Pinned <= 20 && !Eater; ++Pinned)
				{
					PinnedSeed.Pin(Pinned);
					if (!Mode.GoToFloor(2))
					{
						continue;
					}
					StandAtTheEntrance(Mode, Player);
					BeatOnce(Mode);
					for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
					{
						if (Eater || !IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy)
							|| !Enemy->bSeeksDropsForTheFloorRule || Enemy->bHoldsAPlayerBuild
							|| Enemy->RarityStep >= Effects::VolatileEvolutionHighestRung)
						{
							continue;
						}
						bool bAlone = true;
						for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
						{
							bAlone = bAlone && (*It == Enemy.Get()
												|| FVector::Dist2D(It->GetActorLocation(), Enemy->GetActorLocation())
													> 2.0f * Effects::FamishedBeastsEatWithinCm);
						}
						Eater = bAlone ? Enemy.Get() : nullptr;
					}
					Seed = Eater ? Pinned : INDEX_NONE;
				}
				if (!TestNotNull(TEXT("set-up: a seed from 1 to 20 gives a creature that eats, alone, under the ceiling"),
								 Eater))
				{
					return false;
				}
				for (int32 Drop = 0; Drop < DropsToEat; ++Drop)
				{
					AGearDropAt(World, Eater->GetActorLocation());
					BeatOnce(Mode);
				}
				FCataclysmSavedCreature Holder;
				Holder.SoulHarvestSouls = SoulsToHold;
				Mode.RestoreCreatureRoles(*Eater, Holder);
				int32 Souls = 0;
				float SoulHealth = 0.0f;
				Mode.SoulHarvestHeldBy(Eater, Souls, SoulHealth);
				EaterAt = Eater->GetActorLocation();
				StartingSaved = Eater->GetStartingMaxHealth();
				MaximumSaved = MaximumHealthOf(*Eater);
				// THE SAME COMPOSITION ALREADY HOLDS ON ITS FIRST RUNG, so the figure the rise is held to describes this
				// creature and a failure after the load is the round trip's.
				return TestEqual(TEXT("set-up: it ate two"), Eater->DropsEaten, DropsToEat)
					&& TestEqual(TEXT("set-up: it holds three souls"), Souls, SoulsToHold)
					&& TestTrue(TEXT("set-up: it has a starting maximum to be rebuilt from"), StartingSaved > 0.0f)
					&& TestEqual(TEXT("set-up: before the save its maximum is its own with each share on it once"),
								 MaximumSaved, WithBothShares(OwnMaximum(*Eater, StartingSaved)), Tolerance);
			},
			[this, &Seed, &EaterAt, &StartingSaved, &MaximumSaved, DropsToEat, SoulsToHold, Tolerance, &OwnMaximum](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
				const FCataclysmLoadReport& Report)
			{
				using Vitals = UCataclysmVitalAttributeSet;

				// THE EATER IS THE CREATURE STANDING WHERE IT STOOD, its record having put it there; found by place and
				// not by its drops, so a load that lost them is measured rather than refused as a set-up.
				ACataclysmEnemyCharacter* Eater = nullptr;
				for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
				{
					if (IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It)
						&& FVector::Dist2D(It->GetActorLocation(), EaterAt) < 1.0f)
					{
						Eater = *It;
					}
				}
				UAbilitySystemComponent* Abilities = Eater ? UCataclysmTargeting::AbilitySystemOf(Eater) : nullptr;
				if (!TestNotNull(TEXT("set-up: the eater stands where it stood after the load"), Eater)
					|| !TestNotNull(TEXT("set-up: and has an ability system"), Abilities))
				{
					return;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const int32 RungBefore = Eater->RarityStep;
				const float MaximumAfterLoad = MaximumHealthOf(*Eater);

				// WOUNDED UNDER THE THRESHOLD, THEN ONE BEAT WITH THE ROLL PINNED TO RISE.
				Abilities->SetNumericAttributeBase(Vitals::GetHealthAttribute(), 0.5f * MaximumAfterLoad);
				{
					FPinnedConsoleValue Mutates(TEXT("Cataclysm.VolatileEvolutionRoll"), TEXT("0"));
					BeatOnce(Mode);
				}

				// WHAT THE NEW RUNG'S OWN MAXIMUM IS, from the starting maximum and the rows the creature carries AFTER the
				// rise, because a rung-up draws the new rung's modifiers and, since the owner's ruling of 2026-12-17,
				// rebuilds the starting maximum for the new rung's score (`RaiseAtItsNewRungsStrength`). Until then this
				// read the starting maximum the save held, which the rise left as it was.
				const float Own = OwnMaximum(*Eater, Eater->GetStartingMaxHealth());
				const float WithFamished = Own * Effects::FamishedBeastsMultiplier(DropsToEat);
				const float Expected = WithFamished + Effects::SoulHarvestHealthAdded(WithFamished, SoulsToHold);
				const float Maximum = MaximumHealthOf(*Eater);

				// EACH SHARE AS THE RULE THAT ADDED IT RECORDS IT.
				int32 Souls = 0;
				float SoulShare = 0.0f;
				Mode.SoulHarvestHeldBy(Eater, Souls, SoulShare);
				FCataclysmSavedCreature Roles;
				Mode.CreatureRolesInto(*Eater, Roles);
				const float FamishedShare = Roles.FamishedHealthAdded;

				// A SHARE CARRIED TWICE, for the control: Famished Beasts' multiplier applied twice, and Soul Harvest's
				// health added twice.
				const float FamishedTwice = WithFamished * Effects::FamishedBeastsMultiplier(DropsToEat);
				const float WithFamishedTwice =
					FamishedTwice + Effects::SoulHarvestHealthAdded(FamishedTwice, SoulsToHold);
				const float WithSoulsTwice = WithFamished + 2.0f * Effects::SoulHarvestHealthAdded(WithFamished, SoulsToHold);

				AddInfo(FString::Printf(TEXT("LOAD RUNG SHARES on seed %d: %s (%s); rung %d to %d; starting maximum saved "
											 "%.2f, now %.2f; maximum saved %.2f, after the load %.2f, after the rise %.2f "
											 "(own %.2f, expected %.2f; Famished twice %.2f, souls twice %.2f); %d eaten, "
											 "%d souls; Famished's share %.2f, Soul Harvest's %.2f; health %.2f"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, RungBefore,
										Eater->RarityStep, StartingSaved, Eater->GetStartingMaxHealth(), MaximumSaved,
										MaximumAfterLoad, Maximum, Own, Expected, WithFamishedTwice, WithSoulsTwice,
										Eater->DropsEaten, Souls, FamishedShare, SoulShare,
										Abilities->GetNumericAttribute(Vitals::GetHealthAttribute())));

				TestEqual(TEXT("after the load and a beat its maximum is the one saved"), MaximumAfterLoad, MaximumSaved,
						  Tolerance);
				TestEqual(TEXT("one beat raised it one rung"), Eater->RarityStep,
						  RungBefore + Effects::VolatileEvolutionRungsGained);
				TestEqual(TEXT("it has still eaten two"), Eater->DropsEaten, DropsToEat);
				TestEqual(TEXT("and still holds three souls"), Souls, SoulsToHold);
				TestEqual(TEXT("its maximum is the new rung's own, Famished Beasts' share on it once, Soul Harvest's on "
							   "that once"),
						  Maximum, Expected, Tolerance);
				TestEqual(TEXT("Famished Beasts records its share once"), FamishedShare,
						  Own * (Effects::FamishedBeastsMultiplier(DropsToEat) - 1.0f), Tolerance);
				TestEqual(TEXT("Soul Harvest records its share once"), SoulShare,
						  Effects::SoulHarvestHealthAdded(WithFamished, SoulsToHold), Tolerance);
				TestEqual(TEXT("CONTROL: the maximum less both recorded shares is the new rung's own maximum"),
						  Maximum - FamishedShare - SoulShare, Own, Tolerance);
				TestTrue(FString::Printf(TEXT("CONTROL: a share carried twice reads %.2f or %.2f, which the tolerance "
											  "tells apart from %.2f"),
										 WithFamishedTwice, WithSoulsTwice, Expected),
						 FMath::Abs(WithFamishedTwice - Expected) > 1.0f && FMath::Abs(WithSoulsTwice - Expected) > 1.0f);
			});
	});
	TestEqual(TEXT("and the mutation roll is put back"), RollVariable ? RollVariable->GetString() : FString(), RollBefore);
	return bRan;
}

namespace CataclysmSaveLoadTest
{
	/** The player alive, which a save needs to write where it stands (a dead player's placement is not gathered). */
	bool ThePlayerIsAlive(FAutomationTestBase& Test, ACataclysmPlayerCharacter& Player)
	{
		return Test.TestFalse(TEXT("set-up: the player is alive at the save"), UCataclysmSkillEffects::IsDead(&Player));
	}

	/** The beat run `Seconds` long. */
	void RunTheBeatFor(ACataclysmDungeonGameMode& Mode, float Seconds)
	{
		for (int32 Beat = 0; Beat < BeatsOver(Seconds); ++Beat)
		{
			BeatOnce(Mode);
		}
	}

	/** The first pinned seed from 1 to 20 whose floor 2 answers `Wanted`; INDEX_NONE when none does. */
	template <typename FWanted>
	int32 AFloorTwoWhere(ACataclysmDungeonGameMode& Mode, FPinnedDungeonSeed& PinnedSeed, FWanted&& Wanted)
	{
		for (int32 Pinned = 1; Pinned <= 20; ++Pinned)
		{
			PinnedSeed.Pin(Pinned);
			if (Mode.GoToFloor(2) && Wanted())
			{
				return Pinned;
			}
		}
		return INDEX_NONE;
	}

	/**
	 * Whether a Morale Break leader carries Horde Leader, whose death rallies its group instead of panicking it
	 * (`MoraleBreakAHordeLeaderRalliesItsGroupInstead`).
	 *
	 * WHICH CREATURE DRAWS IT IS NOT FIXED BY THE PINNED SEED: `ACataclysmEnemyCharacter::DrawModifiersForRarity` seeds
	 * each creature's stream from its object's `GetUniqueID()` and the world's clock, so tests that run before change it.
	 * Window w128C measured group 116's leader panicking its group when its test ran alone and rallying it when step 5's
	 * tests ran first. So a test that needs a panic chooses a leader for which this is false. Ruled 2026-11-01.
	 */
	bool RalliesInstead(const ACataclysmEnemyCharacter* Leader)
	{
		return Leader && Leader->ModifierRows.Contains(FName(UCataclysmEnemyModifiers::HordeLeaderRow));
	}

	/** The living creatures of a Morale Break group. */
	TArray<ACataclysmEnemyCharacter*> TheGroupOf(const ACataclysmDungeonGameMode& Mode, int32 Group)
	{
		TArray<ACataclysmEnemyCharacter*> Members;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->PackGroup == Group)
			{
				Members.Add(Enemy.Get());
			}
		}
		return Members;
	}

	/** The floor's living creatures Grim Totems' cleanse has weakened. */
	int32 WeakenedByACleanse(const ACataclysmDungeonGameMode& Mode)
	{
		int32 Count = 0;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			Count += IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy)
				&& Enemy->DamageMultiplierFrom(ACataclysmEnemyCharacter::GrimTotemsDamageSource) < 1.0f - KINDA_SMALL_NUMBER
				? 1 : 0;
		}
		return Count;
	}
}

/**
 * Morale Break's leaders are their groups' leaders again after a load, and nobody panics until one falls. Until this every
 * leader read dead on the first beat and nobody panicked. Issue #753, Group 3d-2, ruled 2026-10-31. Prints "LOAD MORALE
 * LEADERS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadMoraleLeadersTest,
	"Cataclysm.SaveLoad.MoraleBreaksLeadersStillLeadAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadMoraleLeadersTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 LeadersSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::MoraleBreakKey)},
			[this, &Seed, &LeadersSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										 FPinnedDungeonSeed& PinnedSeed)
			{
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode]() { return !Mode.MoraleLeadersNow().IsEmpty(); });
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a leader"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				LeadersSaved = Mode.MoraleLeadersNow().Num();
				return ThePlayerIsAlive(*this, Player);
			},
			[this, &Seed, &LeadersSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										 const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const TArray<ACataclysmEnemyCharacter*> Leaders = Mode.MoraleLeadersNow();
				const int32 PanickedBefore = Mode.MoraleBreakPanickedNow();
				// A LEADER WHOSE DEATH PANICS ITS GROUP: not a Horde Leader, which rallies instead (`RalliesInstead`).
				ACataclysmEnemyCharacter* Killed = nullptr;
				for (ACataclysmEnemyCharacter* Candidate : Leaders)
				{
					if (!Killed && !RalliesInstead(Candidate)) // A Morale Break test's: a leader that panics its group.
					{
						Killed = Candidate;
					}
				}
				int32 PanickedAfter = -1;
				if (Killed && KillOnTheFloor(*this, Player, Killed, TEXT("a leader after the load")))
				{
					BeatOnce(Mode);
					PanickedAfter = Mode.MoraleBreakPanickedNow();
				}
				AddInfo(FString::Printf(TEXT("LOAD MORALE LEADERS on seed %d: %s (%s); after a beat %d/%d leaders, %d "
											 "panicked; a leader killed, %d panicked"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Leaders.Num(),
										LeadersSaved, PanickedBefore, PanickedAfter));
				TestEqual(TEXT("the leaders stand as leaders after the load"), Leaders.Num(), LeadersSaved);
				TestEqual(TEXT("and nobody panics"), PanickedBefore, 0);
				if (TestNotNull(TEXT("set-up: a leader that is not a Horde Leader stands after the load"), Killed))
				{
					TestTrue(TEXT("a leader killed after the load panics its group"), PanickedAfter > 0);
				}
			});
	});
}

/**
 * Creatures that escaped Morale Break before a save are still away after the load, the floor not cleared while they are,
 * and they come back with their reinforcements; the time away restarts (Q3, D1). Until this they were forgotten. Issue
 * #753, Group 3d-2. Prints "LOAD MORALE ESCAPED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadMoraleEscapedTest,
	"Cataclysm.SaveLoad.CreaturesThatEscapedMoraleBreakStillComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadMoraleEscapedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 EscapedSaved = -1;
		int32 CreaturesSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::MoraleBreakKey)},
			[this, &Seed, &EscapedSaved, &CreaturesSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player,
														  UWorld& World, FPinnedDungeonSeed& PinnedSeed)
			{
				// A LEADER WHOSE WHOLE GROUP STANDS FARTHER FROM THE ENTRANCE THAN AN ESCAPE NEEDS, so they escape where
				// they stand, nothing in a test world moving them.
				ACataclysmEnemyCharacter* Leader = nullptr;
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode, &Leader]()
				{
					const FVector Entrance = Mode.CurrentFloor->EntranceWorld();
					for (ACataclysmEnemyCharacter* Candidate : Mode.MoraleLeadersNow())
					{
						bool bFar = true;
						for (const ACataclysmEnemyCharacter* Member : TheGroupOf(Mode, Candidate->PackGroup))
						{
							bFar = bFar && FVector::Dist2D(Member->GetActorLocation(), Entrance)
								> Effects::MoraleBreakEscapeBeyondCm + 100.0f;
						}
						if (bFar && TheGroupOf(Mode, Candidate->PackGroup).Num() >= 2
							&& !RalliesInstead(Candidate)) // A Morale Break test's: a far group whose leader panics it.
						{
							Leader = Candidate;
							return true;
						}
					}
					return false;
				});
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a group far from the entrance, led by no Horde Leader"),
							  Seed != INDEX_NONE)
					|| !KillOnTheFloor(*this, Player, Leader, TEXT("the group's leader")))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				RunTheBeatFor(Mode, Effects::MoraleBreakFleeSeconds + 1.0f);
				EscapedSaved = Mode.MoraleBreakEscapedNow();
				CreaturesSaved = OrdinaryCreaturesStanding(World);
				return TestTrue(TEXT("set-up: creatures escaped"), EscapedSaved > 0) && ThePlayerIsAlive(*this, Player);
			},
			[this, &Seed, &EscapedSaved, &CreaturesSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player,
														  UWorld& World, const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const int32 AwayAfterTheLoad = Mode.MoraleBreakEscapedNow();
				RunTheBeatFor(Mode, Effects::MoraleBreakReturnSeconds + 1.0f);
				const int32 AwayAfterTheReturn = Mode.MoraleBreakEscapedNow();
				const int32 Creatures = OrdinaryCreaturesStanding(World);
				const int32 Expected = CreaturesSaved + EscapedSaved * (1 + Effects::MoraleBreakReinforcementsPerEscapee);
				AddInfo(FString::Printf(TEXT("LOAD MORALE ESCAPED on seed %d: %s (%s); away after the load %d/%d, after %.0f s "
											 "%d; creatures standing %d (saved %d, expected %d)"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, AwayAfterTheLoad,
										EscapedSaved, Effects::MoraleBreakReturnSeconds + 1.0f, AwayAfterTheReturn, Creatures,
										CreaturesSaved, Expected));
				TestEqual(TEXT("the escaped are still away after the load"), AwayAfterTheLoad, EscapedSaved);
				TestEqual(TEXT("and come back"), AwayAfterTheReturn, 0);
				TestEqual(TEXT("with their reinforcements"), Creatures, Expected);
			});
	});
}

/**
 * A Plague Harbinger and its trail after a load: the patches it laid burn again at the burn charged (QA), and its death
 * cleanses them. Until this its trail was gone and its death did nothing. Issue #753, Group 3d-2. Prints "LOAD
 * HARBINGERS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadHarbingersTest,
	"Cataclysm.SaveLoad.APlagueHarbingersTrailComesBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadHarbingersTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 AliveSaved = -1;
		int32 PatchesSaved = -1;
		int32 MovedPatchesSaved = -1;
		FVector MovedAt = FVector::ZeroVector;
		return ARoundTripOfRows(*this, {FName(Effects::PlagueHarbingersKey)},
			[this, &Seed, &AliveSaved, &PatchesSaved, &MovedPatchesSaved, &MovedAt](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed& PinnedSeed)
			{
				// TWO HARBINGERS OR MORE, so a death cleanses one trail and leaves the others' patches standing.
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode]() { return Mode.PlagueHarbingersAlive().Num() >= 2; });
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives two Harbingers or more"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				// ONE HARBINGER MOVED BY HAND, A PATCH'S DISTANCE AND MORE AT A TIME, a beat after each move.
				ACataclysmEnemyCharacter* Moved = Mode.PlagueHarbingersAlive()[0];
				for (int32 Step = 0; Step < 2; ++Step)
				{
					Moved->SetActorLocation(Moved->GetActorLocation()
											+ FVector(Effects::PlagueHarbingersPatchEveryCm + 50.0f, 0.0f, 0.0f));
					BeatOnce(Mode);
				}
				MovedAt = Moved->GetActorLocation();
				AliveSaved = Mode.PlagueHarbingersAlive().Num();
				PatchesSaved = Mode.PlagueHarbingerTrailPatches();
				MovedPatchesSaved = Mode.PlagueHarbingerTrailPatches(Moved);
				return TestTrue(TEXT("set-up: the moved Harbinger laid two patches or more"), MovedPatchesSaved >= 2)
					&& TestTrue(TEXT("set-up: two Harbingers or more stand"), AliveSaved >= 2)
					&& TestTrue(TEXT("set-up: and the others laid patches of their own"), PatchesSaved > MovedPatchesSaved)
					&& ThePlayerIsAlive(*this, Player);
			},
			[this, &Seed, &AliveSaved, &PatchesSaved, &MovedPatchesSaved, &MovedAt](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const TArray<ACataclysmEnemyCharacter*> Alive = Mode.PlagueHarbingersAlive();
				const int32 Patches = Mode.PlagueHarbingerTrailPatches();
				// THE MOVED ONE IS THE HARBINGER NEAREST WHERE IT WAS SAVED.
				ACataclysmEnemyCharacter* Moved = nullptr;
				for (ACataclysmEnemyCharacter* One : Alive)
				{
					if (!Moved || FVector::Dist2D(One->GetActorLocation(), MovedAt)
									  < FVector::Dist2D(Moved->GetActorLocation(), MovedAt))
					{
						Moved = One;
					}
				}
				const int32 MovedPatches = Moved ? Mode.PlagueHarbingerTrailPatches(Moved) : -1;
				int32 PatchesAfterItsDeath = -1;
				if (Moved && KillOnTheFloor(*this, Player, Moved, TEXT("the moved Harbinger after the load")))
				{
					PatchesAfterItsDeath = Mode.PlagueHarbingerTrailPatches();
				}
				AddInfo(FString::Printf(TEXT("LOAD HARBINGERS on seed %d: %s (%s); after a beat %d/%d alive, %d/%d patches, "
											 "the moved one's %d/%d; after its death %d"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Alive.Num(),
										AliveSaved, Patches, PatchesSaved, MovedPatches, MovedPatchesSaved,
										PatchesAfterItsDeath));
				TestEqual(TEXT("the Harbingers are Harbingers after the load"), Alive.Num(), AliveSaved);
				TestEqual(TEXT("their patches burn again"), Patches, PatchesSaved);
				TestEqual(TEXT("the moved one's trail is its own"), MovedPatches, MovedPatchesSaved);
				TestEqual(TEXT("and its death cleanses it"), PatchesAfterItsDeath, PatchesSaved - MovedPatchesSaved);
			});
	});
}

/**
 * Grim Totems' cleanse after a load: the creatures it weakened are weakened still, for as long as they live. Until this
 * they dealt full damage again while the totem stayed used. Issue #753, Group 3d-2. Prints "LOAD GRIM CLEANSE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadGrimCleanseTest,
	"Cataclysm.SaveLoad.CreaturesAGrimTotemWeakenedStayWeakenedAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadGrimCleanseTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 WeakenedSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::GrimTotemsKey)},
			[this, &Seed, &WeakenedSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										  FPinnedDungeonSeed& PinnedSeed)
			{
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode]() { return !Mode.GrimTotemsNow().IsEmpty(); });
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a totem"), Seed != INDEX_NONE)
					|| !TestTrue(TEXT("set-up: the totem was cleansed"),
								 Mode.ChooseAtFloorObject(Mode.GrimTotemsNow()[0], FName(Effects::GrimTotemsCleanse))))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				WeakenedSaved = WeakenedByACleanse(Mode);
				return TestTrue(TEXT("set-up: creatures were weakened"), WeakenedSaved > 0) && ThePlayerIsAlive(*this, Player);
			},
			[this, &Seed, &WeakenedSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
										  const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const int32 Weakened = WeakenedByACleanse(Mode);
				float Multiplier = 1.0f;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
					{
						Multiplier = FMath::Min(Multiplier,
												Enemy->DamageMultiplierFrom(ACataclysmEnemyCharacter::GrimTotemsDamageSource));
					}
				}
				AddInfo(FString::Printf(TEXT("LOAD GRIM CLEANSE on seed %d: %s (%s); after a beat %d/%d weakened, at %.3f"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Weakened, WeakenedSaved,
										Multiplier));
				TestEqual(TEXT("the creatures weakened stay weakened"), Weakened, WeakenedSaved);
				TestEqual(TEXT("at the cleanse's multiplier"), Multiplier,
						  1.0f - Effects::GrimTotemsCleanseDamageLessPercent / 100.0f, 0.0001f);
			});
	});
}

/**
 * A player saved standing on the Reality chamber's end, carried there and not yet stepped off, is not carried out on the
 * load's first beat, and the chamber pays nothing again. Until this the rift was armed by every load. Issue #753, Group
 * 3d-2, ruled 2026-10-30 (Q4). Prints "LOAD REALITY CHAMBER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRealityChamberTest,
	"Cataclysm.SaveLoad.APlayerSavedOnTheChambersEndIsNotCarriedOutByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRealityChamberTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		return ARoundTripOfRows(*this, {FName(Effects::RealityRiftsKey)},
			[this, &Seed](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
						  FPinnedDungeonSeed& PinnedSeed)
			{
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode]() { return Mode.RealityChamberStands(); });
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a chamber"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				StandOnCell(Mode, Player, Mode.RealityChamberRiftCellNow());
				BeatOnce(Mode);
				return TestTrue(TEXT("set-up: carried into the chamber"), Mode.PlayerIsInTheRealityChamber())
					&& TestEqual(TEXT("set-up: and paid once"), Mode.RealityChamberRewardRollsMade(), 1)
					&& ThePlayerIsAlive(*this, Player);
			},
			[this, &Seed](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld&,
						  const FCataclysmLoadReport& Report)
			{
				const bool bPlaced = Report.Why.Contains(TEXT("placed where it was saved"));
				const bool bInAtTheLoad = Mode.PlayerIsInTheRealityChamber();
				BeatOnce(Mode);
				const bool bInAfterABeat = Mode.PlayerIsInTheRealityChamber();
				AddInfo(FString::Printf(TEXT("LOAD REALITY CHAMBER on seed %d: %s (%s); in the chamber at the load %s, after "
											 "a beat %s; rolls %d"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										bInAtTheLoad ? TEXT("yes") : TEXT("NO"), bInAfterABeat ? TEXT("yes") : TEXT("NO"),
										Mode.RealityChamberRewardRollsMade()));
				if (!TestTrue(TEXT("set-up: the load placed the player where it was saved"), bPlaced)
					|| !TestTrue(TEXT("set-up: inside the chamber at the load"), bInAtTheLoad))
				{
					return;
				}
				TestTrue(TEXT("still in the chamber after a beat"), bInAfterABeat);
				TestEqual(TEXT("and the chamber paid nothing again"), Mode.RealityChamberRewardRollsMade(), 1);
			});
	});
}

/**
 * Carrion Feast's count of carcasses eaten on the floor comes back after a load, so the feeders after it are as strong as
 * they would have been. Its carcasses and feeders come back too, since 3d-3b. Issue #753, Group 3d-2, ruled 2026-10-31
 * (#2181). Prints
 * "LOAD CARRION".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadCarrionTest,
	"Cataclysm.SaveLoad.CarrionFeastsCountComesBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadCarrionTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 StacksSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::CarrionFeastKey)},
			[this, &StacksSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
								 FPinnedDungeonSeed&)
			{
				if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode.GoToFloor(2)))
				{
					return false;
				}
				ACataclysmEnemyCharacter* Victim = nullptr;
				for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
				{
					if (!Victim && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && !Enemy->bRaisedByARule
						&& !Enemy->bCannotBeHurt)
					{
						Victim = Enemy.Get();
					}
				}
				if (!KillOnTheFloor(*this, Player, Victim, TEXT("a creature to leave a carcass")))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				RunTheBeatFor(Mode, Effects::CarrionFeastEatenAfterSeconds + 1.0f);
				StacksSaved = Mode.CarrionFeastStacksNow();
				return TestEqual(TEXT("set-up: one carcass eaten"), StacksSaved, 1) && ThePlayerIsAlive(*this, Player);
			},
			[this, &StacksSaved](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&,
								 const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const int32 Stacks = Mode.CarrionFeastStacksNow();
				AddInfo(FString::Printf(TEXT("LOAD CARRION: %s (%s); after a beat %d/%d carcass(es) eaten"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Stacks, StacksSaved));
				TestEqual(TEXT("the carcasses eaten come back"), Stacks, StacksSaved);
			});
	});
}

/**
 * A test's kill does nothing to the player who makes it: a creature given Thorns of Glass, by the path the modifier takes
 * at spawn, is killed by `KillOnTheFloor` and the player's health is as it was. The guard for the helper's no-retaliation
 * mark: without it the creature strikes back -- with half the hit until issue #2749, with its own attack damage from
 * (B2) and a fifth of it since 2026-12-30 -- and half the hit killed the test player in window w114. Issue #753, Group 3d-2, ruled 2026-10-31. Prints
 * "TEST KILL REFLECTS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadTestKillReflectsNothingTest,
	"Cataclysm.SaveLoad.ATestKillReflectsNothingOntoThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadTestKillReflectsNothingTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
	if (!TestTrue(TEXT("set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId)))
	{
		return false;
	}
	ACataclysmPlayerCharacter& Player = *Scene.Base.Character;

	// ONE OF THE FLOOR'S CREATURES GIVEN THORNS OF GLASS, ITS ATTRIBUTES WRITTEN AGAIN AS AT SPAWN.
	ACataclysmEnemyCharacter* Thorned = nullptr;
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->FloorEnemies)
	{
		if (!Thorned && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && !Enemy->bRaisedByARule
			&& !Enemy->bCannotBeHurt)
		{
			Thorned = Enemy.Get();
		}
	}
	if (!TestNotNull(TEXT("set-up: a creature to give the thorns"), Thorned))
	{
		return false;
	}
	Thorned->ModifierRows.AddUnique(FName(UCataclysmEnemyModifiers::ThornsOfGlassRow));
	Thorned->ApplyModifierAttributes();
	// IT STRIKES BACK FOR A SHARE OF ITS OWN ATTACK DAMAGE since issue #2749 (B2), and gives no retaliation: what it
	// would deal back is that share, whatever the hit.
	const float WouldReflect = UCataclysmRetaliation::StrikeBackDamagePercent / 100.0f
		* Thorned->GetAbilitySystemComponent()->GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetAttackDamageAttribute());
	if (!TestTrue(FString::Printf(TEXT("set-up: it would strike back for a fifth of its own attack damage (%.1f)"), WouldReflect),
				  Thorned->StrikesBackWhenHit() && WouldReflect > 0.0f))
	{
		return false;
	}

	const UAbilitySystemComponent* Abilities = Player.GetAbilitySystemComponent();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const float Before = Abilities ? Abilities->GetNumericAttribute(Health) : -1.0f;
	if (!KillOnTheFloor(*this, Player, Thorned, TEXT("the creature with the thorns")))
	{
		return false;
	}
	const float After = Abilities ? Abilities->GetNumericAttribute(Health) : -1.0f;
	AddInfo(FString::Printf(TEXT("TEST KILL REFLECTS: it would strike back for %.1f; the player's health %.1f "
								 "before the kill, %.1f after, %s"),
							WouldReflect, Before, After,
							UCataclysmSkillEffects::IsDead(&Player) ? TEXT("DEAD") : TEXT("alive")));
	TestEqual(TEXT("the player's health is as it was"), After, Before, 0.01f);
	TestFalse(TEXT("and the player is alive"), UCataclysmSkillEffects::IsDead(&Player));
	return true;
}

// ---------------------------------------------------------------------------
// Where a resume stands the character
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/**
	 * How far from where its record says it stood a continued character may be found. Nothing moves it in between, so
	 * this is slack for the arithmetic only; the place it stood is many times this from the floor's entrance (the
	 * test's CONTROL). Issue #2858.
	 */
	static constexpr float ResumePlaceToleranceCm = 10.0f;

	/**
	 * The first floor cell, in the plan's own order, at least `Cells` cells from both the entrance and the exit on one
	 * axis or the other, or (-1, -1): somewhere a floor's start never stands the character, and not on the stairs.
	 */
	FIntPoint ResumePlaceCellAwayFromBothEnds(const FCataclysmFloorPlan& Plan, int32 Cells)
	{
		for (int32 Y = 0; Y < Plan.Height; ++Y)
		{
			for (int32 X = 0; X < Plan.Width; ++X)
			{
				const FIntPoint Cell(X, Y);
				const int32 FromEntrance = FMath::Max(FMath::Abs(X - Plan.Entrance.X), FMath::Abs(Y - Plan.Entrance.Y));
				const int32 FromExit = FMath::Max(FMath::Abs(X - Plan.Exit.X), FMath::Abs(Y - Plan.Exit.Y));
				if (Plan.IsFloor(Cell) && FromEntrance >= Cells && FromExit >= Cells)
				{
					return Cell;
				}
			}
		}
		return FIntPoint(-1, -1);
	}
}

/**
 * Continue on a character saved inside a dungeon, away from the floor's entrance, stands it where it was saved -- through
 * the dungeon level's own start, as a launched game runs it: the pawn standing before play begins, the character
 * pending, and `StartPlay` loading it in its parent's. Until issue #2858 the level's start stood the character at the
 * floor's entrance a moment after the load put it back, while the load's own line said "placed where it was saved", and
 * every test of a resume called the load directly, after `StartPlay`, so none saw it.
 *
 * SAVED AS PLAY SAVES IT: floor 2 of a walk, two of its creatures killed, the character moved to a floor cell three
 * cells or more from both ends of the floor, and the clock's write, which logs the place it holds. AFTER THE LOAD the
 * character is within `ResumePlaceToleranceCm` of where the record says it stood, and still after one beat of the floor;
 * the creatures standing are the ones saved, the two killed still dead; and the level's start says it left the
 * character there. THE CONTROL is the distance from where it stood to the floor's entrance, over a hundred times the
 * tolerance, so a character stood at the entrance fails. Prints "RESUME PLACE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadResumePlaceTest,
	"Cataclysm.SaveLoad.ACharacterContinuedInsideADungeonStandsWhereItWasSaved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadResumePlaceTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	/** The `LogCataclysm` lines that say where a save put the character and where the load left it. */
	struct FResumePlaceLines : public FOutputDevice
	{
		FResumePlaceLines() { if (GLog) { GLog->AddOutputDevice(this); } }
		virtual ~FResumePlaceLines() override { if (GLog) { GLog->RemoveOutputDevice(this); } }
		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm"))
				&& (Line.Contains(TEXT("The run record was written for the clock"))
					|| Line.Contains(TEXT("stays where its save put it"))))
			{
				Lines.Add(Line);
			}
		}
		// FLUSHED BEFORE IT IS READ: a line written off the game thread waits in the log until then. Issue #1522.
		TArray<FString> Said()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
		TArray<FString> Lines;
	};

	// 1. PLAYED AND SAVED.
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	int32 DungeonId = INDEX_NONE;
	int32 StandingBeforeTheKills = -1;
	int32 CreaturesSaved = -1;
	FVector MovedTo = FVector::ZeroVector;
	FVector SavedAt = FVector(-1.0e6f, -1.0e6f, -1.0e6f);
	TArray<FString> ClockLines;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		if (!TestTrue(TEXT("set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2))
			|| !TestNotNull(TEXT("set-up: the floor was built"), Scene.Mode->CurrentFloor.Get()))
		{
			return false;
		}
		ACataclysmPlayerCharacter& Player = *Scene.Base.Character;

		// BOTH RECORDS ON DISK FIRST, as the trip from the capital leaves them: the clock writes the run record only.
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);

		const TArray<ACataclysmEnemyCharacter*> Standing = UnruledStanding(*Scene.Mode);
		StandingBeforeTheKills = Standing.Num();
		TArray<ACataclysmEnemyCharacter*> Victims;
		for (ACataclysmEnemyCharacter* One : Standing)
		{
			if (Victims.Num() < 2 && !One->bCannotBeHurt)
			{
				Victims.Add(One);
			}
		}
		if (!TestTrue(TEXT("set-up: the floor has three creatures or more, two of which can be hurt"),
					  Standing.Num() >= 3 && Victims.Num() == 2)
			|| !KillOnTheFloor(*this, Player, Victims[0], TEXT("the first creature killed"))
			|| !KillOnTheFloor(*this, Player, Victims[1], TEXT("the second creature killed")))
		{
			return false;
		}

		const FIntPoint Away = ResumePlaceCellAwayFromBothEnds(Scene.Mode->CurrentFloor->GetPlan(), 3);
		if (!TestTrue(TEXT("set-up: floor 2 has a cell three cells from both its ends"), Away != FIntPoint(-1, -1)))
		{
			return false;
		}
		StandOnCell(*Scene.Mode, Player, Away);
		MovedTo = Player.GetActorLocation();

		// THE CLOCK'S WRITE, IN A FRAME OF ITS OWN: the run record is written at most once a frame, and a test runs in
		// one frame unless it moves the counter, as `CataclysmTestWorld::RunClock` does.
		const int32 WritesBefore = Scene.Base.Writer->WritesStarted();
		FResumePlaceLines Lines;
		++GFrameCounter;
		Scene.Base.Writer->Tick(UCataclysmSaveTriggers::SecondsBetweenClockWrites + 0.5f);
		ClockLines = Lines.Said();
		if (!TestTrue(TEXT("set-up: the clock wrote"), Scene.Base.Writer->WritesStarted() > WritesBefore)
			|| !TestTrue(TEXT("set-up: the run record reached the disk"), WaitForSlot(Saved.RunSlot())))
		{
			return false;
		}
		const UCataclysmRunSave* Written = Read<UCataclysmRunSave>(Saved.RunSlot());
		if (!TestNotNull(TEXT("set-up: the run record reads"), Written))
		{
			return false;
		}
		for (const FCataclysmSavedCharacterPlacement& Placement : Written->Floor.Characters)
		{
			if (Placement.CharacterId == Saved.CharacterId)
			{
				SavedAt = Placement.Location;
			}
		}
		CreaturesSaved = Written->Floor.Creatures.Num();
		TestEqual(TEXT("the clock's record holds the floor without the two killed"), CreaturesSaved,
				  StandingBeforeTheKills - 2);
		if (!TestTrue(TEXT("set-up: the clock's record holds the character where it was moved"),
					  FVector::Dist(SavedAt, MovedTo) < ResumePlaceToleranceCm))
		{
			return false;
		}
	}

	// 2. CONTINUED, AS A LAUNCHED GAME RUNS IT: the pawn standing before play begins, the character pending, and the
	// dungeon level's own `StartPlay`, whose parent loads it.
	FDungeonScene Scene;
	Scene.Base = MakeScene();
	if (Scene.Base.World)
	{
		Scene.Mode = Scene.Base.World->SpawnActor<ACataclysmDungeonGameMode>();
	}
	if (!TestTrue(TEXT("set-up: the continuing dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter& Player = *Scene.Base.Character;

	Scene.Base.Instance->PendingCharacterId = Saved.CharacterId;
	FResumePlaceLines StartLines;
	Scene.Mode->StartPlay();
	const TArray<FString> LeftLines = StartLines.Said();

	const bool bStillPending = Scene.Base.Instance->PendingCharacterId.IsValid();
	const bool bLeftThere = Scene.Mode->PendingLoadPutTheCharacterWhereSaved();
	const float SavedFromEntrance =
		Scene.Mode->CurrentFloor ? FVector::Dist2D(SavedAt, Scene.Mode->CurrentFloor->EntranceWorld()) : -1.0f;
	const float FromSaved = FVector::Dist(Player.GetActorLocation(), SavedAt);
	const int32 StandingAfter = UnruledStanding(*Scene.Mode).Num();

	// AND ONE BEAT OF THE FLOOR, which is what runs next in play.
	BeatOnce(*Scene.Mode);
	const float FromSavedAfterABeat = FVector::Dist(Player.GetActorLocation(), SavedAt);

	AddInfo(FString::Printf(TEXT("RESUME PLACE: saved at %.0f %.0f %.0f, %.0f cm from the entrance; after the level's start "
								 "%.1f cm from it, after a beat %.1f cm; walking dungeon %d floor %d (saved %d floor 2); "
								 "creatures %d standing before the kills, %d saved, %d after the load; left there %s; "
								 "clock lines [%s]; start lines [%s]"),
							SavedAt.X, SavedAt.Y, SavedAt.Z, SavedFromEntrance, FromSaved, FromSavedAfterABeat,
							Scene.Mode->EmpireDungeonId, Scene.Mode->FloorNumber, DungeonId, StandingBeforeTheKills,
							CreaturesSaved, StandingAfter, bLeftThere ? TEXT("yes") : TEXT("NO"),
							*FString::Join(ClockLines, TEXT(" | ")), *FString::Join(LeftLines, TEXT(" | "))));

	TestFalse(TEXT("the pending character was loaded"), bStillPending);
	TestEqual(TEXT("the dungeon it was saved in is walked again"), Scene.Mode->EmpireDungeonId, DungeonId);
	TestEqual(TEXT("on the floor it was saved on"), Scene.Mode->FloorNumber, 2);
	TestTrue(TEXT("CONTROL: where it stood is over a hundred times the tolerance from the floor's entrance"),
			 SavedFromEntrance > 100.0f * ResumePlaceToleranceCm);
	TestTrue(TEXT("the character stands where it was saved after the level's start"), FromSaved < ResumePlaceToleranceCm);
	TestTrue(TEXT("and still after a beat of the floor"), FromSavedAfterABeat < ResumePlaceToleranceCm);
	TestEqual(TEXT("the creatures standing are the ones saved, the two killed still dead"), StandingAfter, CreaturesSaved);
	TestTrue(TEXT("the load told the level's start it put the character where it was saved"), bLeftThere);
	TestEqual(TEXT("the level's start says once that it left the character there"), LeftLines.Num(), 1);
	if (TestEqual(TEXT("the clock's write said once what place it holds"), ClockLines.Num(), 1))
	{
		TestTrue(TEXT("naming the floor"), ClockLines[0].Contains(TEXT("on floor 2 of")));
	}
	return true;
}

// ---------------------------------------------------------------------------
// A level's first floor starts for the player once
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** The share of maximum health the worn floor-start cap lowers health to, or -1 when none is worn. */
	float ResumeCapShareWorn(const UCataclysmAbilitySystemComponent& Abilities)
	{
		for (const FCataclysmPoolAction& Action : Abilities.GetPoolActions())
		{
			if (Action.bHealthCap)
			{
				return Action.Percent;
			}
		}
		return -1.0f;
	}

	/**
	 * Wears "You start every dungeon floor at 30%-50% of your maximum HP" on a helm, as the floor-start cap tests in
	 * `CataclysmDungeonModifierEffectsTests.cpp` wear it, and returns the share it rolled, or -1. Issue #2858.
	 */
	float ResumeCapWearTheFloorStartCap(FAutomationTestBase& Test, ACataclysmPlayerCharacter& Character)
	{
		UCataclysmEquipmentComponent* Equipment = Character.GetEquipment();
		UCataclysmAbilitySystemComponent* Abilities =
			Cast<UCataclysmAbilitySystemComponent>(Character.GetAbilitySystemComponent());
		if (!Test.TestNotNull(TEXT("set-up: the player's equipment"), Equipment)
			|| !Test.TestNotNull(TEXT("set-up: the player's ability system"), Abilities))
		{
			return -1.0f;
		}
		FCataclysmItem Helm;
		Helm.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(TEXT("Positive_Your_HP_regeneration_continues_at_50_effectiven"));
		Rolled.Negative = FName(TEXT("Negative_You_start_every_dungeon_floor_at_30_50_of_your"));
		Helm.Enchantments.Add(Rolled);
		Helm.EnchantmentCount = 1;
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
		Equipment->Equip(Helm, Removed, AlsoRemoved, Slot);
		Equipment->RefreshAttributes(Abilities);
		return ResumeCapShareWorn(*Abilities);
	}
}

/**
 * A dungeon level's first floor starts for the player once: `floor_start` reaches it one time, not two. The pawn stands
 * before the level's `StartPlay`, as login leaves it in a launched game (the engine spawns the player before play
 * begins), and nothing is pending. Until issue #2858 `StartPlay` repeated the floor's start for the player after its
 * `GoToFloor` had already reached the pawn: the entrance, the Corrupted Double's note, the floor's rules and
 * `floor_start`, so "You start every dungeon floor at 30%-50% of your maximum HP" capped twice. Ruled a defect by the
 * coordinating session on 2026-11-24. THE CONTROL is that the floor's start did reach the player: it stands at the
 * floor's entrance. Prints "FIRST FLOOR START".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelFirstFloorStartsOnceTest,
	"Cataclysm.Travel.ADungeonLevelsFirstFloorStartReachesThePlayerOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelFirstFloorStartsOnceTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FLoadScene Scene = MakeScene();
	ACataclysmDungeonGameMode* Mode = Scene.World ? Scene.World->SpawnActor<ACataclysmDungeonGameMode>() : nullptr;
	if (!TestTrue(TEXT("set-up: the dungeon level's world was built, its pawn standing"), Scene.IsUsable() && Mode))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmAbilitySystemComponent* Abilities =
		Cast<UCataclysmAbilitySystemComponent>(Scene.Character->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Abilities))
	{
		return false;
	}

	int32 FloorStarts = 0;
	const FDelegateHandle Listening = Abilities->OnActionEvent.AddLambda([&FloorStarts](FName Event)
	{
		FloorStarts += Event == FName(TEXT("floor_start")) ? 1 : 0;
	});
	ON_SCOPE_EXIT { Abilities->OnActionEvent.Remove(Listening); };

	Mode->StartPlay();

	const float FromEntrance = Mode->CurrentFloor
		? FVector::Dist2D(Scene.Character->GetActorLocation(), Mode->CurrentFloor->EntranceWorld())
		: -1.0f;
	AddInfo(FString::Printf(TEXT("FIRST FLOOR START: floor %d started for the player %d time(s); it stands %.1f cm from "
								 "the floor's entrance"),
							Mode->FloorNumber, FloorStarts, FromEntrance));

	TestEqual(TEXT("the first floor's start reaches the player once, not twice"), FloorStarts, 1);
	TestTrue(TEXT("CONTROL: and it did reach the player, who stands at the floor's entrance"),
			 FromEntrance >= 0.0f && FromEntrance < ResumePlaceToleranceCm);
	return true;
}

/**
 * A character continued inside a dungeon wearing "You start every dungeon floor at 30%-50% of your maximum HP" keeps the
 * health it was saved with. The resumed floor's own start reaches it during the load, before its place and health are
 * put back; until issue #2858 the dungeon level's `StartPlay` then raised `floor_start` again, after the health was put
 * back, and the cap lowered it to 30%-50% of its maximum. Ruled a defect by the coordinating session on 2026-11-24: "On a
 * resume ... the floor_start event must not fire again after the saved health is put back".
 *
 * SAVED on floor 2 wearing the cap on a helm, at 80% of its maximum health; CONTINUED through the dungeon level's own
 * `StartPlay`, the pawn standing first. It keeps that health, and still after a beat, and no `floor_start` reaches it after
 * the load put it back. THE CONTROLS: the loaded character wears the cap; its saved health is above any share the cap
 * lowers to; and the resumed floor's start did reach it, during the load. Prints "RESUME CAP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadResumeCapTest,
	"Cataclysm.SaveLoad.AResumedCharacterWearingTheFloorStartCapKeepsItsSavedHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadResumeCapTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	// 1. SAVED ON FLOOR 2, WEARING THE CAP, ABOVE ITS SHARE.
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	float ShareSaved = -1.0f;
	float MaximumSaved = -1.0f;
	float SavedHealth = -1.0f;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {});
		ShareSaved = ResumeCapWearTheFloorStartCap(*this, *Scene.Base.Character);
		if (!TestTrue(TEXT("set-up: a dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(FString::Printf(TEXT("set-up: the helm gave a cap between 30 and 50: %.2f"), ShareSaved),
						 ShareSaved >= 30.0f && ShareSaved <= 50.0f)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}

		UAbilitySystemComponent* Abilities = Scene.Base.Character->GetAbilitySystemComponent();
		MaximumSaved = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.8f * MaximumSaved);
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
		const UCataclysmRunSave* Written = Read<UCataclysmRunSave>(Saved.RunSlot());
		if (!TestNotNull(TEXT("set-up: the run record reads"), Written))
		{
			return false;
		}
		for (const FCataclysmSavedCharacterPlacement& Placement : Written->Floor.Characters)
		{
			if (Placement.CharacterId == Saved.CharacterId)
			{
				SavedHealth = Placement.Health;
			}
		}
		if (!TestEqual(TEXT("set-up: the record holds the health it was given"), SavedHealth, 0.8f * MaximumSaved, 0.5f))
		{
			return false;
		}
	}

	// 2. CONTINUED, AS A LAUNCHED GAME RUNS IT, with every floor start heard and whether the load had put it back yet.
	FDungeonScene Scene;
	Scene.Base = MakeScene();
	if (Scene.Base.World)
	{
		Scene.Mode = Scene.Base.World->SpawnActor<ACataclysmDungeonGameMode>();
	}
	if (!TestTrue(TEXT("set-up: the continuing dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmAbilitySystemComponent* Abilities =
		Cast<UCataclysmAbilitySystemComponent>(Scene.Base.Character->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Abilities))
	{
		return false;
	}

	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	int32 FloorStarts = 0;
	int32 FloorStartsAfterThePutBack = 0;
	const FDelegateHandle Listening = Abilities->OnActionEvent.AddLambda(
		[&FloorStarts, &FloorStartsAfterThePutBack, Mode](FName Event)
		{
			if (Event == FName(TEXT("floor_start")))
			{
				++FloorStarts;
				FloorStartsAfterThePutBack += Mode->PendingLoadPutTheCharacterWhereSaved() ? 1 : 0;
			}
		});
	ON_SCOPE_EXIT { Abilities->OnActionEvent.Remove(Listening); };

	Scene.Base.Instance->PendingCharacterId = Saved.CharacterId;
	Mode->StartPlay();

	const bool bPutBack = Mode->PendingLoadPutTheCharacterWhereSaved();
	const float ShareWorn = ResumeCapShareWorn(*Abilities);
	const float Maximum = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Health = HealthOf(*Scene.Base.Character);
	BeatOnce(*Mode);
	const float HealthAfterABeat = HealthOf(*Scene.Base.Character);

	AddInfo(FString::Printf(TEXT("RESUME CAP: saved at %.1f of %.1f wearing a %.2f%% cap; after the level's start %.1f of "
								 "%.1f, a beat later %.1f; the cap worn %.2f%%; %d floor start(s), %d after the load put "
								 "the character back; put back %s"),
							SavedHealth, MaximumSaved, ShareSaved, Health, Maximum, HealthAfterABeat, ShareWorn,
							FloorStarts, FloorStartsAfterThePutBack, bPutBack ? TEXT("yes") : TEXT("NO")));

	TestTrue(TEXT("set-up: the load put the character where it was saved"), bPutBack);
	TestTrue(TEXT("CONTROL: the loaded character wears the floor-start cap"), ShareWorn >= 30.0f && ShareWorn <= 50.0f);
	TestTrue(TEXT("CONTROL: its saved health is above any share the cap lowers to"), SavedHealth > 0.5f * Maximum + 1.0f);
	TestTrue(TEXT("CONTROL: the resumed floor's start reached it during the load"), FloorStarts >= 1);
	TestEqual(TEXT("no floor start reaches it after the load put it back"), FloorStartsAfterThePutBack, 0);
	TestEqual(TEXT("it keeps the health it was saved with"), Health, SavedHealth, 0.5f);
	TestEqual(TEXT("and still after a beat of the floor"), HealthAfterABeat, SavedHealth, 0.5f);
	return true;
}

namespace CataclysmSaveLoadTest
{
	/** A creature's health as a share of its maximum. */
	float HealthShareOf(const ACataclysmEnemyCharacter& Creature)
	{
		const UAbilitySystemComponent* Abilities = Creature.GetAbilitySystemComponent();
		if (!Abilities)
		{
			return -1.0f;
		}
		const float Maximum = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		return Maximum > 0.0f ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) / Maximum
							  : -1.0f;
	}

	/** Every creature here taken to half its health, as a fight would leave it. */
	void ToHalfHealth(const TArray<ACataclysmEnemyCharacter*>& Creatures)
	{
		for (ACataclysmEnemyCharacter* Creature : Creatures)
		{
			if (UAbilitySystemComponent* Abilities = Creature ? Creature->GetAbilitySystemComponent() : nullptr)
			{
				Abilities->SetNumericAttributeBase(
					UCataclysmVitalAttributeSet::GetHealthAttribute(),
					0.5f * Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
			}
		}
	}

	/**
	 * WHAT A RAISED CREATURE'S ROUND TRIP ASSERTS, the same for each kind: as many standing in its rule's list as saved, each
	 * at half its health and carrying the rule's mark, the floor's own standing count as saved, and not one of the floor's
	 * own, which is what the stairs' seal reads. Prints one line, `Label` first. `ExpectedShare` is the share of its health
	 * each was saved at: a half, or all of it for a creature the game holds at its maximum, the Reaper (window w120, 3d-4b).
	 */
	void TheRaisedCameBack(FAutomationTestBase& Test, const TCHAR* Label, int32 Seed, const FCataclysmLoadReport& Report,
						   ACataclysmDungeonGameMode& Mode, const TArray<ACataclysmEnemyCharacter*>& Standing,
						   int32 StandingSaved, int32 LivingSaved, TFunctionRef<bool(const ACataclysmEnemyCharacter&)> Marked,
						   float ExpectedShare = 0.5f)
	{
		const bool bHeldAtFull = FMath::IsNearlyEqual(ExpectedShare, 1.0f);
		int32 AtHalf = 0;
		int32 WithMark = 0;
		int32 FloorsOwn = 0;
		for (ACataclysmEnemyCharacter* One : Standing)
		{
			AtHalf += FMath::IsNearlyEqual(HealthShareOf(*One), ExpectedShare, 0.01f) ? 1 : 0;
			WithMark += Marked(*One) && One->bRaisedByARule ? 1 : 0;
			FloorsOwn += Mode.IsOneOfTheFloorsOwnStanding(One) ? 1 : 0;
		}
		const int32 Living = Mode.LivingFloorEnemies();
		Test.AddInfo(FString::Printf(TEXT("%s on seed %d: %s (%s); after a beat %d/%d standing, %d at %s health, %d marked, %d "
										  "counted as the floor's own; the floor's own standing %d/%d"),
									 Label, Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Standing.Num(),
									 StandingSaved, AtHalf, bHeldAtFull ? TEXT("full") : TEXT("half"), WithMark, FloorsOwn,
									 Living, LivingSaved));
		Test.TestEqual(TEXT("as many stand in the rule's list as were saved"), Standing.Num(), StandingSaved);
		Test.TestEqual(bHeldAtFull ? TEXT("each at its full health, at which it is held")
								   : TEXT("each at the health it was saved at, not full"),
					   AtHalf, Standing.Num());
		Test.TestEqual(TEXT("each carrying the rule's mark"), WithMark, Standing.Num());
		Test.TestEqual(TEXT("none counted as the floor's own, which the stairs' seal reads"), FloorsOwn, 0);
		Test.TestEqual(TEXT("and the floor's own standing as saved, which the clear reads"), Living, LivingSaved);
	}

	/**
	 * ONE ROUND TRIP OF A RAISED KIND: the first pinned seed whose floor 2 lets `Raise` bring some, which is run there; a
	 * beat, which brings any of the rule's creatures owed for the floor; THEN every one standing in the rule's list taken
	 * to half health, and the counts taken, with no beat before the save. Window w116 stopped on the other order: the
	 * beat after the halving brought a tithe's owed angels at full health. Saved, loaded, a beat. `Standing` reads the
	 * rule's list; `AlsoAfter`, when given, asserts more after the load, with the number standing at the save.
	 */
	bool ARaisedRoundTrip(FAutomationTestBase& Test, FName Row, const TCHAR* Label,
						  TFunctionRef<bool(ACataclysmDungeonGameMode&)> Raise,
						  TFunctionRef<TArray<ACataclysmEnemyCharacter*>(const ACataclysmDungeonGameMode&)> Standing,
						  TFunctionRef<bool(const ACataclysmEnemyCharacter&)> Marked,
						  TFunction<void(ACataclysmDungeonGameMode&, int32)> AlsoAfter = nullptr, float ExpectedShare = 0.5f)
	{
		int32 Seed = INDEX_NONE;
		int32 StandingSaved = -1;
		int32 LivingSaved = -1;
		return ARoundTripOfRows(Test, {Row},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed& PinnedSeed)
			{
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&]() { return Raise(Mode) && !Standing(Mode).IsEmpty(); });
				if (!Test.TestTrue(TEXT("set-up: a seed from 1 to 20 raises some"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				ToHalfHealth(Standing(Mode));
				StandingSaved = Standing(Mode).Num();
				LivingSaved = Mode.LivingFloorEnemies();
				return Test.TestTrue(TEXT("set-up: some stand"), StandingSaved > 0) && ThePlayerIsAlive(Test, Player);
			},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				TheRaisedCameBack(Test, Label, Seed, Report, Mode, Standing(Mode), StandingSaved, LivingSaved, Marked,
								  ExpectedShare);
				if (AlsoAfter)
				{
					AlsoAfter(Mode, StandingSaved);
				}
			});
	}

	/** The floor's first object of a rule, chosen. */
	bool ChooseAtTheFirst(ACataclysmDungeonGameMode& Mode, const TArray<ACataclysmFloorObject*>& Objects, const TCHAR* Choice)
	{
		return !Objects.IsEmpty() && Mode.ChooseAtFloorObject(Objects[0], FName(Choice));
	}
}

/**
 * A refused tithe's angels standing at a save stand after the load, at the health they had, the tithe's again, and counted
 * by the stairs and the clear as before. Until this a load removed them. Issue #753, Group 3d-3a, ruled 2026-10-31. Prints
 * "LOAD TITHE ANGELS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadTitheAngelsTest,
	"Cataclysm.SaveLoad.ATithesAngelsStillStandAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadTitheAngelsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::ForcedTithesKey), TEXT("LOAD TITHE ANGELS"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				ACataclysmFloorObject* Altar = Mode.TitheAltarNow();
				return Altar && Mode.ChooseAtFloorObject(Altar, FName(Effects::ForcedTithesRefuse));
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.TitheAngelsStanding(); },
			[](const ACataclysmEnemyCharacter& One) { return One.bIsATitheAngel; },
			// AND THE TITHE OWED IS NOT BROUGHT A SECOND TIME: 3b saved it as owed or not, and this is the first test to
			// read it across a load. Brought again, more would stand than were saved.
			[this](ACataclysmDungeonGameMode& Mode, int32 StandingSaved)
			{
				TestFalse(TEXT("no tithe is owed after the load"), Mode.TitheAngelsAreOwed());
				TestEqual(TEXT("and no angel more stands than at the save"), Mode.TitheAngelsStanding().Num(),
						  StandingSaved);
			});
	});
}

/**
 * An activated relic's spirits standing at a save stand after the load, the relic's again. Issue #753, Group 3d-3a.
 * Prints "LOAD RELIC SPIRITS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRelicSpiritsTest,
	"Cataclysm.SaveLoad.ARelicsSpiritsStillStandAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRelicSpiritsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::BattlefieldRelicsKey), TEXT("LOAD RELIC SPIRITS"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				return ChooseAtTheFirst(Mode, Mode.BattlefieldRelicsNow(), Effects::BattlefieldRelicsActivate);
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.RelicSpiritsStanding(); },
			[](const ACataclysmEnemyCharacter& One) { return One.bIsARelicSpirit; });
	});
}

/**
 * An embraced totem's Elites standing at a save stand after the load, the totems' again. Issue #753, Group 3d-3a. Prints
 * "LOAD TOTEM ELITES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadTotemElitesTest,
	"Cataclysm.SaveLoad.AnEmbracedTotemsElitesStillStandAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadTotemElitesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::GrimTotemsKey), TEXT("LOAD TOTEM ELITES"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				return ChooseAtTheFirst(Mode, Mode.GrimTotemsNow(), Effects::GrimTotemsEmbrace);
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.GrimTotemElitesStanding(); },
			// THE TOTEMS' ELITES CARRY NO MARK OF THEIR OWN: the rule's list is the mark, and the raised mark with it.
			[](const ACataclysmEnemyCharacter&) { return true; });
	});
}

/**
 * A planted banner's assailants standing at a save stand after the load, the banner's again. Issue #753, Group 3d-3a.
 * Prints "LOAD BANNER ASSAILANTS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadBannerAssailantsTest,
	"Cataclysm.SaveLoad.ABannersAssailantsStillStandAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadBannerAssailantsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::WarBannerKey), TEXT("LOAD BANNER ASSAILANTS"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				ACataclysmFloorObject* Banner = Mode.WarBannerNow();
				return Banner && Mode.ChooseAtFloorObject(Banner, FName(Effects::WarBannerPlant));
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.BannerAssailantsStanding(); },
			[](const ACataclysmEnemyCharacter& One) { return One.bIsABannerAssailant; });
	});
}

/**
 * A Pandora's Box's standing wave at a save stands after the load, the box's again, and when it is killed the next wave
 * comes, the count of waves come kept (Q5 of 3d). Issue #753, Group 3d-3a. Prints "LOAD CHAOS SPAWN" and "LOAD PANDORA
 * WAVES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadChaosSpawnTest,
	"Cataclysm.SaveLoad.APandorasBoxsWavesGoOnAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadChaosSpawnTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 StandingSaved = -1;
		int32 LivingSaved = -1;
		int32 CameSaved = -1;
		return ARoundTripOfRows(*this, {FName(Effects::PandorasBoxKey)},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed& PinnedSeed)
			{
				// A BOX THAT LETS OUT ITS WAVES, its outcome being seeded: the first pinned seed whose floor 2's first box does.
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode]()
				{
					return ChooseAtTheFirst(Mode, Mode.PandorasBoxesNow(), Effects::PandorasBoxOpen)
						&& !Mode.ChaosSpawnStanding().IsEmpty();
				});
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 gives a box that lets out its waves"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				ToHalfHealth(Mode.ChaosSpawnStanding());
				StandingSaved = Mode.ChaosSpawnStanding().Num();
				LivingSaved = Mode.LivingFloorEnemies();
				CameSaved = Mode.PandorasBoxWavesCameNow();
				return TestEqual(TEXT("set-up: the first wave has come"), CameSaved, 1)
					&& TestEqual(TEXT("set-up: and stands whole"), StandingSaved, Effects::PandorasBoxWaveSize)
					&& ThePlayerIsAlive(*this, Player);
			},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				const TArray<ACataclysmEnemyCharacter*> Standing = Mode.ChaosSpawnStanding();
				TheRaisedCameBack(*this, TEXT("LOAD CHAOS SPAWN"), Seed, Report, Mode, Standing, StandingSaved, LivingSaved,
								  [](const ACataclysmEnemyCharacter& One) { return One.bIsAChaosSpawn; });
				const int32 CameAfterTheLoad = Mode.PandorasBoxWavesCameNow();
				bool bAll = true;
				for (ACataclysmEnemyCharacter* One : Standing)
				{
					bAll = bAll && KillOnTheFloor(*this, Player, One, TEXT("a chaos spawn after the load"));
				}
				BeatOnce(Mode);
				const int32 CameAfterTheKills = Mode.PandorasBoxWavesCameNow();
				const int32 Next = Mode.ChaosSpawnStanding().Num();
				AddInfo(FString::Printf(TEXT("LOAD PANDORA WAVES on seed %d: waves come %d at the save, %d after the load, %d "
											 "once the standing wave was killed, %d of the next standing"),
										Seed, CameSaved, CameAfterTheLoad, CameAfterTheKills, Next));
				TestEqual(TEXT("the waves come are as saved"), CameAfterTheLoad, CameSaved);
				if (bAll)
				{
					TestEqual(TEXT("and the next wave comes when the standing one is killed"), CameAfterTheKills, CameSaved + 1);
					TestTrue(TEXT("and stands"), Next > 0);
				}
			});
	});
}

namespace CataclysmSaveLoadTest
{
	/** The player of the game mode's world. */
	ACataclysmPlayerCharacter* ThePlayerOf(const ACataclysmDungeonGameMode& Mode)
	{
		const UWorld* World = Mode.GetWorld();
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		return Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
	}

	/** One of the floor's own creatures that pays for its death, at least `AwayCm` from the entrance, or null. */
	ACataclysmEnemyCharacter* AFloorCreatureAwayFromTheEntrance(const ACataclysmDungeonGameMode& Mode, float AwayCm)
	{
		const FVector Entrance = Mode.CurrentFloor->EntranceWorld();
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->PaysForItsDeath()
				&& !Enemy->bRaisedByARule && !Enemy->bCannotBeHurt
				&& FVector::Dist2D(Enemy->GetActorLocation(), Entrance) >= AwayCm)
			{
				return Enemy.Get();
			}
		}
		return nullptr;
	}
}

/**
 * A woken statue's warden standing at a save stands after the load, its statue's again. Until this a load removed it.
 * Issue #753, Group 3d-3b, ruled 2026-10-31. Prints "LOAD WARDENS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadWardensTest,
	"Cataclysm.SaveLoad.AWokenStatuesWardenStillStandsAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadWardensTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::AngelicWardensKey), TEXT("LOAD WARDENS"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				const TArray<FIntPoint> Statues = Mode.AngelicStatueCellsStanding();
				return !Statues.IsEmpty() && Mode.NoteDivineLawViolated(Mode.CurrentFloor->WorldOfCell(Statues[0])) == 1;
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.AngelicWardensNow(); },
			// A WARDEN CARRIES NO MARK OF ITS OWN: its statue's link is its mark, and the raised mark with it.
			[](const ACataclysmEnemyCharacter&) { return true; });
	});
}

/**
 * Warzone's attackers standing at a save stand after the load, the point's again, paying nothing as they did. Issue #753,
 * Group 3d-3b. Prints "LOAD WARZONE ATTACKERS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadWarzoneAttackersTest,
	"Cataclysm.SaveLoad.WarzonesAttackersStillStandAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadWarzoneAttackersTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::WarzoneControlPointsKey), TEXT("LOAD WARZONE ATTACKERS"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				// A WAVE COMES ON THE FIRST BEAT IN A POINT NOT HELD, the wave clock starting full.
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				if (!Player || Mode.WarzonePointCellsNow().IsEmpty())
				{
					return false;
				}
				StandOnCell(Mode, *Player, Mode.WarzonePointCellsNow()[0]);
				for (int32 Beat = 0; Beat < 4 && Mode.WarzoneAttackersStanding().IsEmpty(); ++Beat)
				{
					BeatOnce(Mode);
				}
				return true;
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.WarzoneAttackersStanding(); },
			[](const ACataclysmEnemyCharacter& One) { return One.bDiesUnpaid; });
	});
}

/**
 * Warzone's allied soldiers standing at a save stand after the load, the player's and the point's again, and not on the
 * floor's list. Until this a load removed them: a reward lost. Issue #753, Group 3d-3b. Prints "LOAD WARZONE ALLIES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadWarzoneAlliesTest,
	"Cataclysm.SaveLoad.WarzonesAlliesStillStandAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadWarzoneAlliesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::WarzoneControlPointsKey), TEXT("LOAD WARZONE ALLIES"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				// A POINT CAPTURED BY STANDING IN IT, which brings its allies.
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				if (!Player || Mode.WarzonePointCellsNow().IsEmpty())
				{
					return false;
				}
				StandOnCell(Mode, *Player, Mode.WarzonePointCellsNow()[0]);
				for (int32 Beat = 0; Beat < BeatsOver(Effects::WarzoneCaptureSeconds) + 1 && Mode.WarzonePointsHeld() == 0;
					 ++Beat)
				{
					BeatOnce(Mode);
				}
				return Mode.WarzonePointsHeld() == 1;
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.WarzoneAlliesStanding(); },
			[](const ACataclysmEnemyCharacter& One)
			{
				return One.bDiesUnpaid
					&& Cast<ACataclysmPlayerCharacter>(UCataclysmCommand::CommanderOf(&One)) != nullptr;
			},
			[this](ACataclysmDungeonGameMode& Mode, int32)
			{
				int32 OnTheList = 0;
				for (ACataclysmEnemyCharacter* Ally : Mode.WarzoneAlliesStanding())
				{
					OnTheList += Mode.FloorEnemies.Contains(Ally) ? 1 : 0;
				}
				TestEqual(TEXT("no ally is on the floor's list"), OnTheList, 0);
			});
	});
}

/**
 * A voidling standing at a save, not yet attached, stands after the load where it stood, the rule's again, paying nothing
 * and not on the floor's list. Until this a load removed it: a stack the player escaped. Issue #753, Group 3d-3b. Prints
 * "LOAD VOIDLINGS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadVoidlingsTest,
	"Cataclysm.SaveLoad.AVoidlingStillStandsAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadVoidlingsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	IConsoleVariable* RollVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.VoidParasiteRoll"));
	const FString RollBefore = RollVariable ? RollVariable->GetString() : FString();
	const bool bRan = WithTheSeedPutBack(*this, [this]()
	{
		FPinnedConsoleValue Rises(TEXT("Cataclysm.VoidParasiteRoll"), TEXT("0"));
		return ARaisedRoundTrip(*this, FName(Effects::VoidParasiteKey), TEXT("LOAD VOIDLINGS"),
			[this](ACataclysmDungeonGameMode& Mode)
			{
				// A CREATURE FAR FROM THE ENTRANCE KILLED BY THE PLAYER, its voidling too far to attach once the player
				// stands there.
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				ACataclysmEnemyCharacter* Victim = AFloorCreatureAwayFromTheEntrance(Mode, 1000.0f);
				return Player && Victim && KillOnTheFloor(*this, *Player, Victim, TEXT("a creature to leave a voidling"));
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.VoidlingsNow(); },
			[](const ACataclysmEnemyCharacter& One)
			{
				return One.IsA<ACataclysmVoidlingCharacter>() && One.bDiesUnpaid;
			},
			[this](ACataclysmDungeonGameMode& Mode, int32)
			{
				int32 OnTheList = 0;
				for (ACataclysmEnemyCharacter* Voidling : Mode.VoidlingsNow())
				{
					OnTheList += Mode.FloorEnemies.Contains(Voidling) ? 1 : 0;
				}
				TestEqual(TEXT("no voidling is on the floor's list"), OnTheList, 0);
				TestEqual(TEXT("and none attached"), Mode.VoidParasiteStacksHeld(), 0);
			});
	});
	TestEqual(TEXT("and the voidling roll is put back"), RollVariable ? RollVariable->GetString() : FString(), RollBefore);
	return bRan;
}

/**
 * Carrion Feast after a load: a feeder standing at the save stands again, its own maximum kept, strengthened by the
 * carcasses eaten; a carcass lying at the save lies again and, eaten, counts and brings a feeder. Until this both were
 * gone. Issue #753, Group 3d-3b, ruled 2026-10-31 (QA). Prints "LOAD FEEDERS" and "LOAD CARCASSES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadFeedersTest,
	"Cataclysm.SaveLoad.CarrionFeastsFeedersAndCarcassesComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadFeedersTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 CarcassesSaved = -1;
		int32 StacksSaved = -1;
		return ARaisedRoundTrip(*this, FName(Effects::CarrionFeastKey), TEXT("LOAD FEEDERS"),
			[this, &CarcassesSaved, &StacksSaved](ACataclysmDungeonGameMode& Mode)
			{
				// ONE CARCASS EATEN, WHICH BRINGS A FEEDER, AND A SECOND LYING.
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				ACataclysmEnemyCharacter* First = AFloorCreatureAwayFromTheEntrance(Mode, 0.0f);
				if (!Player || !First || !KillOnTheFloor(*this, *Player, First, TEXT("a creature to leave a carcass")))
				{
					return false;
				}
				for (int32 Beat = 0; Beat < BeatsOver(Effects::CarrionFeastEatenAfterSeconds + 1.0f); ++Beat)
				{
					BeatOnce(Mode);
				}
				ACataclysmEnemyCharacter* Second = AFloorCreatureAwayFromTheEntrance(Mode, 0.0f);
				if (!Second || !KillOnTheFloor(*this, *Player, Second, TEXT("a creature to leave a second carcass")))
				{
					return false;
				}
				CarcassesSaved = Mode.CarrionCarcassesNow().Num();
				StacksSaved = Mode.CarrionFeastStacksNow();
				return CarcassesSaved == 1 && StacksSaved == 1;
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.CarrionFeedersNow(); },
			[](const ACataclysmEnemyCharacter& One) { return One.bIsACarrionFeeder; },
			[this, &CarcassesSaved, &StacksSaved](ACataclysmDungeonGameMode& Mode, int32 FeedersSaved)
			{
				const int32 CarcassesAfterTheLoad = Mode.CarrionCarcassesNow().Num();
				float FeederDamage = 0.0f;
				if (!Mode.CarrionFeedersNow().IsEmpty())
				{
					FeederDamage = Mode.CarrionFeedersNow()[0]->DamageMultiplierFrom(ACataclysmEnemyCharacter::CarrionFeastDamageSource);
				}
				for (int32 Beat = 0; Beat < BeatsOver(Effects::CarrionFeastEatenAfterSeconds + 1.0f); ++Beat)
				{
					BeatOnce(Mode);
				}
				AddInfo(FString::Printf(TEXT("LOAD CARCASSES: %d/%d lying after the load, the feeders' damage %.3f; once it was "
											 "eaten, %d eaten (saved %d), %d feeder(s) (saved %d)"),
										CarcassesAfterTheLoad, CarcassesSaved, FeederDamage, Mode.CarrionFeastStacksNow(),
										StacksSaved, Mode.CarrionFeedersNow().Num(), FeedersSaved));
				TestEqual(TEXT("the carcass lying at the save lies again"), CarcassesAfterTheLoad, CarcassesSaved);
				TestEqual(TEXT("the feeders are strengthened by the carcasses eaten"), FeederDamage,
						  Effects::CarrionFeastMultiplier(StacksSaved), 0.0001f);
				TestEqual(TEXT("and, eaten, it counts"), Mode.CarrionFeastStacksNow(), StacksSaved + 1);
				TestEqual(TEXT("and brings a feeder"), Mode.CarrionFeedersNow().Num(), FeedersSaved + 1);
			});
	});
}

namespace CataclysmSaveLoadTest
{
	/** Plague Convergence's creatures standing, read through the rule's own question. */
	TArray<ACataclysmEnemyCharacter*> ConvergenceStanding(const ACataclysmDungeonGameMode& Mode)
	{
		TArray<ACataclysmEnemyCharacter*> Standing;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && Mode.IsAPlagueConvergenceCreature(Enemy.Get()))
			{
				Standing.Add(Enemy.Get());
			}
		}
		return Standing;
	}
}

/**
 * Plague Convergence after a load: its creatures standing stand again, the disease stacks the player carried are carried
 * still (a cost built up), and, begun, its waves come on their cadence and not after the floor's wait again (Q1). Until
 * this the creatures went, the stacks went to nought, and nothing came for 120 s. Issue #753, Group 3d-4a, ruled
 * 2026-10-31. Prints "LOAD CONVERGENCE" and "LOAD CONVERGENCE STACKS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadConvergenceTest,
	"Cataclysm.SaveLoad.APlagueConvergenceGoesOnAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadConvergenceTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 StacksSaved = -1;
		return ARaisedRoundTrip(*this, FName(Effects::PlagueConvergenceKey), TEXT("LOAD CONVERGENCE"),
			[&StacksSaved](ACataclysmDungeonGameMode& Mode)
			{
				// THE CONVERGENCE BEGUN AND ITS FIRST WAVE COME, then two of its blows landed on the player, which stack.
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				if (!Player)
				{
					return false;
				}
				StandAtTheEntrance(Mode, *Player);
				for (int32 Beat = 0; Beat < BeatsOver(Effects::PlagueConvergenceBeginsAfterSeconds + 1.0f); ++Beat)
				{
					BeatOnce(Mode);
				}
				const TArray<ACataclysmEnemyCharacter*> Come = ConvergenceStanding(Mode);
				if (Come.IsEmpty())
				{
					return false;
				}
				if (UAbilitySystemComponent* Abilities = Player->GetAbilitySystemComponent())
				{
					Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				}
				UCataclysmSkillEffects::ApplyHit(Come[0], Player, 1.0f);
				UCataclysmSkillEffects::ApplyHit(Come[0], Player, 1.0f);
				StacksSaved = Mode.PlagueConvergenceDiseaseStacks();
				// AND THE FIRST WAVE CAME WHOLE, so a fresh wave after the load is the same size.
				return StacksSaved > 0 && Come.Num() == Effects::PlagueConvergenceCreaturesPerWave;
			},
			[](const ACataclysmDungeonGameMode& Mode) { return ConvergenceStanding(Mode); },
			[](const ACataclysmEnemyCharacter& One) { return One.bDiesUnpaid; },
			[this, &StacksSaved](ACataclysmDungeonGameMode& Mode, int32 StandingSaved)
			{
				const int32 Stacks = Mode.PlagueConvergenceDiseaseStacks();
				for (int32 Beat = 0; Beat < BeatsOver(Effects::PlagueConvergenceSecondsBetweenWaves + 1.0f); ++Beat)
				{
					BeatOnce(Mode);
				}
				const int32 StandingAfterAWave = ConvergenceStanding(Mode).Num();
				AddInfo(FString::Printf(TEXT("LOAD CONVERGENCE STACKS: %d/%d stacks after the load; %d standing at the save, "
											 "%d after %.0f s"),
										Stacks, StacksSaved, StandingSaved, StandingAfterAWave,
										Effects::PlagueConvergenceSecondsBetweenWaves + 1.0f));
				TestEqual(TEXT("the disease stacks are carried still"), Stacks, StacksSaved);
				TestTrue(TEXT("and, begun, a wave comes on its cadence"), StandingAfterAWave > StandingSaved);
			});
	});
}

/**
 * A standing Infection Bloom after a load: its waves standing stand again, not on the floor's list, and the bloom keeps its
 * spread and the health it had left (Q3 a). Until this the waves went, and the bloom stood at full health with one patch.
 * Issue #753, Group 3d-4a. Prints "LOAD BLOOM WAVES" and "LOAD BLOOM".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadBloomWavesTest,
	"Cataclysm.SaveLoad.AnInfectionBloomsWavesAndSpreadComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadBloomWavesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 PatchesSaved = -1;
		return ARaisedRoundTrip(*this, FName(Effects::InfectionBloomKey), TEXT("LOAD BLOOM WAVES"),
			[&PatchesSaved](ACataclysmDungeonGameMode& Mode)
			{
				// A WAVE SENT AND THE SPREAD GROWN, then the bloom taken to half its health.
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				ACataclysmEnemyCharacter* Bloom = Mode.InfectionBloomNow();
				if (!Player || !Bloom)
				{
					return false;
				}
				StandAtTheEntrance(Mode, *Player);
				for (int32 Beat = 0; Beat < BeatsOver(Effects::InfectionBloomSecondsBetweenWaves + 1.0f); ++Beat)
				{
					BeatOnce(Mode);
				}
				ToHalfHealth({Bloom});
				PatchesSaved = Mode.InfectionBloomPatchesNow().Num();
				return PatchesSaved > 1;
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.InfectionBloomWaveCreaturesStanding(); },
			[](const ACataclysmEnemyCharacter& One) { return One.bDiesUnpaid; },
			[this, &PatchesSaved](ACataclysmDungeonGameMode& Mode, int32)
			{
				int32 OnTheList = 0;
				for (ACataclysmEnemyCharacter* Wave : Mode.InfectionBloomWaveCreaturesStanding())
				{
					OnTheList += Mode.FloorEnemies.Contains(Wave) ? 1 : 0;
				}
				const ACataclysmEnemyCharacter* Bloom = Mode.InfectionBloomNow();
				const float Share = Bloom ? HealthShareOf(*Bloom) : -1.0f;
				const int32 Patches = Mode.InfectionBloomPatchesNow().Num();
				AddInfo(FString::Printf(TEXT("LOAD BLOOM: the bloom at %.2f of its health, %d/%d patches, %d wave creature(s) "
											 "on the floor's list"),
										Share, Patches, PatchesSaved, OnTheList));
				TestEqual(TEXT("no wave is on the floor's list"), OnTheList, 0);
				TestEqual(TEXT("the bloom keeps the health it had left"), Share, 0.5f, 0.01f);
				TestEqual(TEXT("and its spread"), Patches, PatchesSaved);
			});
	});
}

/**
 * A trick's pair standing at a save stands after the load, paying as it did. Until this a pickup, a quit and a reload kept
 * the treat and escaped the trick. Issue #753, Group 3d-4a. Prints "LOAD TRICK OR TREAT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadTrickOrTreatTest,
	"Cataclysm.SaveLoad.ATricksPairStillStandsAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadTrickOrTreatTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	IConsoleVariable* RollVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.TrickOrTreatRoll"));
	const FString RollBefore = RollVariable ? RollVariable->GetString() : FString();
	const bool bRan = WithTheSeedPutBack(*this, [this]()
	{
		FPinnedConsoleValue ATrick(TEXT("Cataclysm.TrickOrTreatRoll"), TEXT("10"));
		return ARaisedRoundTrip(*this, FName(Effects::TrickOrTreatKey), TEXT("LOAD TRICK OR TREAT"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				// A DROP TAKEN BY HAND ON A TRICK, which raises the pair.
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				ACataclysmDroppedItem* Drop = Player ? AGearDropAt(*Mode.GetWorld(), Player->GetActorLocation()) : nullptr;
				return Drop && UCataclysmDropPickup::TakeInto(Player->GetInventory(), Drop, /*bByHand=*/true);
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.TrickOrTreatPairStanding(); },
			[](const ACataclysmEnemyCharacter& One) { return One.PaysForItsDeath(); });
	});
	TestEqual(TEXT("and the trick's roll is put back"), RollVariable ? RollVariable->GetString() : FString(), RollBefore);
	return bRan;
}

/**
 * An Unstable Portal's Warden standing at a save stands after the load, at its mini-boss rung, paying as it did. Until this
 * a load removed it, its fight escaped and its reward lost. Issue #753, Group 3d-4a. Prints "LOAD PORTAL WARDEN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadPortalWardenTest,
	"Cataclysm.SaveLoad.AnUnstablePortalsWardenStillStandsAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadPortalWardenTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	IConsoleVariable* RollVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.UnstablePortalRoll"));
	const FString RollBefore = RollVariable ? RollVariable->GetString() : FString();
	const bool bRan = WithTheSeedPutBack(*this, [this]()
	{
		FPinnedConsoleValue AWarden(TEXT("Cataclysm.UnstablePortalRoll"), TEXT("90"));
		return ARaisedRoundTrip(*this, FName(Effects::UnstablePortalKey), TEXT("LOAD PORTAL WARDEN"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				// THE STAIRS REACHED ON A ROLL THAT RAISES THE WARDEN, as the rule's own test reaches them.
				ACataclysmDungeonStairs* Stairs = Mode.Stairs.Get();
				return Stairs && Stairs->ArriveAt(Stairs->GetActorLocation());
			},
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.UnstablePortalWardensStanding(); },
			[](const ACataclysmEnemyCharacter& One)
			{
				return One.PaysForItsDeath() && One.RarityStep == UCataclysmDungeonModifierEffects::UnstablePortalMiniBossRung;
			});
	});
	TestEqual(TEXT("and the portal's roll is put back"), RollVariable ? RollVariable->GetString() : FString(), RollBefore);
	return bRan;
}

/**
 * A drop a raised creature left keeps that mark across a load, so Trick or Treat rolls nothing for it after the load
 * either, and an ordinary drop stays unmarked (Q3 b). Until this a load cleared the mark. Issue #753, Group 3d-4a. Prints
 * "LOAD RAISED DROP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadRaisedDropTest,
	"Cataclysm.SaveLoad.ARaisedCreaturesDropKeepsItsMarkAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadRaisedDropTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	return WithTheSeedPutBack(*this, [this]()
	{
		FVector MarkedAt = FVector::ZeroVector;
		FVector PlainAt = FVector::ZeroVector;
		return ARoundTripOfRows(*this, {},
			[this, &MarkedAt, &PlainAt](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
										FPinnedDungeonSeed&)
			{
				StandAtTheEntrance(Mode, Player);
				BeatOnce(Mode);
				MarkedAt = Player.GetActorLocation() + FVector(200.0f, 0.0f, 0.0f);
				PlainAt = Player.GetActorLocation() + FVector(-200.0f, 0.0f, 0.0f);
				ACataclysmDroppedItem* Marked = AGearDropAt(World, MarkedAt);
				ACataclysmDroppedItem* Plain = AGearDropAt(World, PlainAt);
				if (!TestNotNull(TEXT("set-up: a marked drop"), Marked) || !TestNotNull(TEXT("set-up: a plain drop"), Plain))
				{
					return false;
				}
				Marked->bDroppedByARaisedCreature = true;
				MarkedAt = Marked->GetActorLocation();
				PlainAt = Plain->GetActorLocation();
				return ThePlayerIsAlive(*this, Player);
			},
			[this, &MarkedAt, &PlainAt](ACataclysmDungeonGameMode&, ACataclysmPlayerCharacter&, UWorld& World,
										const FCataclysmLoadReport& Report)
			{
				const ACataclysmDroppedItem* Marked = nullptr;
				const ACataclysmDroppedItem* Plain = nullptr;
				for (TActorIterator<ACataclysmDroppedItem> It(&World); It; ++It)
				{
					if (FVector::Dist2D(It->GetActorLocation(), MarkedAt) < 1.0f)
					{
						Marked = *It;
					}
					if (FVector::Dist2D(It->GetActorLocation(), PlainAt) < 1.0f)
					{
						Plain = *It;
					}
				}
				AddInfo(FString::Printf(TEXT("LOAD RAISED DROP: %s (%s); the marked drop %s, the plain drop %s"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										!Marked ? TEXT("MISSING") : Marked->bDroppedByARaisedCreature ? TEXT("marked")
																										: TEXT("UNMARKED"),
										!Plain ? TEXT("MISSING") : Plain->bDroppedByARaisedCreature ? TEXT("MARKED")
																									 : TEXT("unmarked")));
				if (!TestNotNull(TEXT("set-up: the marked drop came back"), Marked)
					|| !TestNotNull(TEXT("set-up: the plain drop came back"), Plain))
				{
					return;
				}
				TestTrue(TEXT("the raised creature's drop keeps its mark"), Marked->bDroppedByARaisedCreature);
				TestFalse(TEXT("and the plain drop is not marked"), Plain->bDroppedByARaisedCreature);
			});
	});
}

namespace CataclysmSaveLoadTest
{
	/** The Corrupted Stalker's build on one line: its entry, and each worn piece's base and rolled affixes. */
	FString StalkerBuildLine(const ACataclysmCorruptedStalkerCharacter& Stalker)
	{
		FString Out = Stalker.EntryName();
		for (const FCataclysmItem& Piece : Stalker.WornPieces())
		{
			Out += FString::Printf(TEXT(" | %s"), *Piece.Base.ToString());
			for (const FCataclysmRolledAffix& Affix : Piece.Affixes)
			{
				Out += FString::Printf(TEXT(" %s/%d/%.4f"), *Affix.Affix.ToString(), Affix.Tier, Affix.Roll);
			}
		}
		return Out;
	}

	/** Portal Unleashing's creatures standing, portal by portal, in the portals' order. */
	TArray<int32> PortalCreaturesByPortal(const ACataclysmDungeonGameMode& Mode)
	{
		TArray<int32> Counts;
		for (const ACataclysmEnemyCharacter* Portal : Mode.VoidPortalsNow())
		{
			Counts.Add(Mode.AbominationsOf(Portal).Num());
		}
		return Counts;
	}

	FString CountsText(const TArray<int32>& Counts)
	{
		FString Out;
		for (const int32 Count : Counts)
		{
			Out += FString::Printf(TEXT("%s%d"), Out.IsEmpty() ? TEXT("") : TEXT(","), Count);
		}
		return Out;
	}
}

/**
 * The Reaper standing at a save stands after the load, at its full health, at which the game holds it, still unable to be
 * hurt, and the floor's Reaper, so the beat does not raise a second. Until this a load removed it and the floor's clock raised a new one ten
 * seconds later at the entrance. Issue #753, Group 3d-4b, ruled 2026-10-31. Prints "LOAD REAPER" and "LOAD REAPER HIT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadReaperTest,
	"Cataclysm.SaveLoad.TheReaperStillStandsAndCannotBeHurtAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadReaperTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARaisedRoundTrip(*this, FName(Effects::TheReaperKey), TEXT("LOAD REAPER"),
			[](ACataclysmDungeonGameMode& Mode)
			{
				RunTheBeatFor(Mode, Effects::TheReaperDelaySeconds + 1.0f);
				return Mode.TheReaperOnTheFloor() != nullptr;
			},
			[](const ACataclysmDungeonGameMode& Mode)
			{
				TArray<ACataclysmEnemyCharacter*> Standing;
				ACataclysmEnemyCharacter* Reaper = Mode.TheReaperOnTheFloor();
				if (IsValid(Reaper) && !UCataclysmSkillEffects::IsDead(Reaper))
				{
					Standing.Add(Reaper);
				}
				return Standing;
			},
			// ITS RUNG, AND NOT ITS BEING UNABLE TO BE HURT, which the hit below reads. AND ITS FORM SINCE 2026-11-26: a
			// Wraith that is the Reaper, whose slow walk and missing dash a load must put back
			// (`ACataclysmWraithCharacter::BecomeTheReaper`).
			[](const ACataclysmEnemyCharacter& One)
			{
				const ACataclysmWraithCharacter* AsWraith = Cast<const ACataclysmWraithCharacter>(&One);
				return One.RarityStep == Effects::TheReaperRung && AsWraith && AsWraith->bIsTheReaper;
			},
			[this](ACataclysmDungeonGameMode& Mode, int32)
			{
				// A HIT FROM THE PLAYER, with nothing to evade it or shield from it, and nothing answered back.
				ACataclysmEnemyCharacter* Reaper = Mode.TheReaperOnTheFloor();
				ACataclysmPlayerCharacter* Player = ThePlayerOf(Mode);
				UAbilitySystemComponent* Abilities = Reaper ? Reaper->GetAbilitySystemComponent() : nullptr;
				float Before = -1.0f;
				float After = -1.0f;
				if (Abilities && Player)
				{
					Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
					Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
					Before = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
					FCataclysmHitDelivery NoRetaliation;
					NoRetaliation.bCannotBeRetaliatedAgainst = true;
					UCataclysmSkillEffects::ApplyHit(Player, Reaper, 100.0f, FGameplayTagContainer(), NoRetaliation);
					After = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
				}

				// AND THE FLOOR'S CLOCK RUN PAST THE REAPER'S ARRIVAL AGAIN.
				RunTheBeatFor(Mode, Effects::TheReaperDelaySeconds + 1.0f);
				const bool bTheSame = Reaper && Mode.TheReaperOnTheFloor() == Reaper;
				AddInfo(FString::Printf(TEXT("LOAD REAPER HIT: its health %.1f before a hit of 100 and %.1f after; after %.0f s "
											 "more %s"),
										Before, After, Effects::TheReaperDelaySeconds + 1.0f,
										bTheSame ? TEXT("the same Reaper") : TEXT("ANOTHER REAPER OR NONE")));
				if (!TestTrue(TEXT("set-up: the Reaper and the player stand"), Abilities && Player))
				{
					return;
				}
				TestEqual(TEXT("a hit on the Reaper does no damage"), After, Before);
				TestTrue(TEXT("and no second Reaper comes"), bTheSame);
			},
			// AT ITS FULL HEALTH: the game holds a creature that cannot be hurt at its maximum, so the halving before the
			// save is refused and it is saved at full health (window w120). What proves it cannot be hurt is the hit above.
			1.0f);
	});
}

/**
 * The Corrupted Stalker standing at a save stands after the load at once, where it stood, with the build it wore and the
 * health it had (Q2). Until this a load removed it, and it came again at the entrance thirty seconds later with the
 * health the last beat kept. Its mana and cooldowns restart (D1). Issue #753, Group 3d-4b, ruled 2026-10-31. Prints
 * "LOAD STALKER" and "LOAD STALKER PLACE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadStalkerTest,
	"Cataclysm.SaveLoad.TheCorruptedStalkerStandsWhereItStoodAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadStalkerTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		FVector SavedAt = FVector::ZeroVector;
		FString BuildSaved;
		int32 PiecesSaved = 0;
		return ARaisedRoundTrip(*this, FName(Effects::CorruptedStalkerKey), TEXT("LOAD STALKER"),
			[&SavedAt, &BuildSaved, &PiecesSaved](ACataclysmDungeonGameMode& Mode)
			{
				RunTheBeatFor(Mode, Effects::CorruptedStalkerFirstFloorSeconds + 1.0f);
				const ACataclysmCorruptedStalkerCharacter* Stalker = Mode.CorruptedStalkerOnTheFloor();
				if (!Stalker)
				{
					return false;
				}
				SavedAt = Stalker->GetActorLocation();
				BuildSaved = StalkerBuildLine(*Stalker);
				PiecesSaved = Stalker->WornPieces().Num();
				return true;
			},
			[](const ACataclysmDungeonGameMode& Mode)
			{
				TArray<ACataclysmEnemyCharacter*> Standing;
				ACataclysmCorruptedStalkerCharacter* Stalker = Mode.CorruptedStalkerOnTheFloor();
				if (IsValid(Stalker) && !UCataclysmSkillEffects::IsDead(Stalker))
				{
					Standing.Add(Stalker);
				}
				return Standing;
			},
			[](const ACataclysmEnemyCharacter& One) { return One.IsA<ACataclysmCorruptedStalkerCharacter>(); },
			[this, &SavedAt, &BuildSaved, &PiecesSaved](ACataclysmDungeonGameMode& Mode, int32)
			{
				const ACataclysmCorruptedStalkerCharacter* Stalker = Mode.CorruptedStalkerOnTheFloor();
				const float FromSaved = Stalker ? FVector::Dist(Stalker->GetActorLocation(), SavedAt) : -1.0f;
				const float SavedFromEntrance = FVector::Dist2D(SavedAt, Mode.CurrentFloor->EntranceWorld());
				const FString Build = Stalker ? StalkerBuildLine(*Stalker) : FString(TEXT("NONE"));
				AddInfo(FString::Printf(TEXT("LOAD STALKER PLACE: %.1f cm from where it stood, which was %.0f cm from the "
											 "entrance; %d piece(s) worn at the save; the build %s"),
										FromSaved, SavedFromEntrance, PiecesSaved,
										Build == BuildSaved ? TEXT("the same") : TEXT("DIFFERENT")));
				AddInfo(FString::Printf(TEXT("LOAD STALKER BUILD: saved [%s]; after [%s]"), *BuildSaved, *Build));
				if (!TestNotNull(TEXT("set-up: the Stalker stands after the load"), Stalker))
				{
					return;
				}
				TestTrue(TEXT("CONTROL: it stood away from the entrance, where it would come again"),
						 SavedFromEntrance > 500.0f);
				TestTrue(TEXT("it stands where it stood"), FromSaved >= 0.0f && FromSaved < 1.0f);
				TestTrue(TEXT("CONTROL: it wore pieces at the save"), PiecesSaved > 0);
				TestEqual(TEXT("and wears the build it wore"), Build, BuildSaved);
			});
	});
}

/**
 * A Corrupted Stalker slain before a save stays slain after the load: no floor raises it again in that dungeon. Group 2
 * saves the mark, and until this no test read it across a load -- its round trip sets it false, and the rule's own test
 * `ASlainCorruptedStalkerIsNotRaisedAgainInThatDungeon` has no load. Issue #753, Group 3d-4b. Prints "LOAD STALKER SLAIN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSlainStalkerTest,
	"Cataclysm.SaveLoad.ASlainCorruptedStalkerStaysSlainAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadSlainStalkerTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		return ARoundTripOfRows(*this, {FName(Effects::CorruptedStalkerKey)},
			[this](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed& PinnedSeed)
			{
				const int32 Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode]()
				{
					RunTheBeatFor(Mode, Effects::CorruptedStalkerFirstFloorSeconds + 1.0f);
					return Mode.CorruptedStalkerOnTheFloor() != nullptr;
				});
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 raises the Stalker"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				ACataclysmCorruptedStalkerCharacter* Stalker = Mode.CorruptedStalkerOnTheFloor();
				UCataclysmSkillEffects::ReduceHealthDirectly(&Player, Stalker, 100000000.0f);
				BeatOnce(Mode);
				return TestTrue(TEXT("set-up: it died"), UCataclysmSkillEffects::IsDead(Stalker))
					&& TestTrue(TEXT("set-up: and it is slain in this dungeon"), Mode.CorruptedStalkerSlainInThisDungeon())
					&& ThePlayerIsAlive(*this, Player);
			},
			[this](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				const bool bSlain = Mode.CorruptedStalkerSlainInThisDungeon();
				RunTheBeatFor(Mode, Effects::CorruptedStalkerFollowSeconds + 1.0f);
				const bool bRaised = Mode.CorruptedStalkerOnTheFloor() != nullptr;
				AddInfo(FString::Printf(TEXT("LOAD STALKER SLAIN: %s (%s); %s, and after %.0f s %s"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
										bSlain ? TEXT("slain") : TEXT("NOT SLAIN"), Effects::CorruptedStalkerFollowSeconds + 1.0f,
										bRaised ? TEXT("A STALKER STANDS") : TEXT("none stands")));
				TestTrue(TEXT("the Stalker slain at the save stays slain"), bSlain);
				TestFalse(TEXT("and no floor raises it again"), bRaised);
			});
	});
}

/**
 * Portal Unleashing's creatures standing at a save stand after the load, each back with its own portal, which the rebuild
 * places where the floor's seed puts it: Abominations paying nothing and not on the floor's list. Until this a load removed
 * them and the portals sent new ones ten seconds later. Issue #753, Group 3d-4b, ruled 2026-10-31. Prints "LOAD PORTAL
 * CREATURES" and "LOAD PORTALS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadPortalCreaturesTest,
	"Cataclysm.SaveLoad.APortalsCreaturesStillStandAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadPortalCreaturesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		TArray<int32> ByPortalSaved;
		return ARaisedRoundTrip(*this, FName(Effects::PortalUnleashingKey), TEXT("LOAD PORTAL CREATURES"),
			[&ByPortalSaved](ACataclysmDungeonGameMode& Mode)
			{
				RunTheBeatFor(Mode, Effects::PortalUnleashingSecondsBetween + 1.0f);
				ByPortalSaved = PortalCreaturesByPortal(Mode);
				return true;
			},
			[](const ACataclysmDungeonGameMode& Mode)
			{
				TArray<ACataclysmEnemyCharacter*> Standing;
				for (const ACataclysmEnemyCharacter* Portal : Mode.VoidPortalsNow())
				{
					Standing.Append(Mode.AbominationsOf(Portal));
				}
				return Standing;
			},
			[](const ACataclysmEnemyCharacter& One) { return One.bIsAnAbomination && !One.PaysForItsDeath(); },
			[this, &ByPortalSaved](ACataclysmDungeonGameMode& Mode, int32)
			{
				int32 OnTheList = 0;
				for (const ACataclysmEnemyCharacter* Portal : Mode.VoidPortalsNow())
				{
					for (ACataclysmEnemyCharacter* Sent : Mode.AbominationsOf(Portal))
					{
						OnTheList += Mode.FloorEnemies.Contains(Sent) ? 1 : 0;
					}
				}
				const TArray<int32> ByPortal = PortalCreaturesByPortal(Mode);
				AddInfo(FString::Printf(TEXT("LOAD PORTALS: %d portal(s); their creatures by portal [%s], at the save [%s]; %d "
											 "on the floor's list"),
										Mode.VoidPortalsNow().Num(), *CountsText(ByPortal), *CountsText(ByPortalSaved),
										OnTheList));
				TestEqual(TEXT("each portal's creatures as at the save"), CountsText(ByPortal), CountsText(ByPortalSaved));
				TestEqual(TEXT("none is on the floor's list"), OnTheList, 0);
			});
	});
}

namespace CataclysmSaveLoadTest
{
	/** Abyssal Rifts' hunters standing, rift by rift, in the standing rifts' order. Issue #2864. */
	TArray<int32> HuntersByStandingRift(const ACataclysmDungeonGameMode& Mode)
	{
		TArray<int32> Counts;
		for (const ACataclysmEnemyCharacter* Rift : Mode.AbyssalRiftsNow())
		{
			Counts.Add(Mode.HuntersOf(Rift).Num());
		}
		return Counts;
	}

	/** The largest placed multiplier among the rifts' hunters standing, which their rift's age gave them. #2864. */
	float StrongestRiftHunter(const ACataclysmDungeonGameMode& Mode)
	{
		float Most = 0.0f;
		for (const ACataclysmEnemyCharacter* Hunter : Mode.AbyssalRiftHuntersStanding())
		{
			Most = FMath::Max(Most, Hunter->GetPlacedDamageMultiplier());
		}
		return Most;
	}
}

/**
 * Abyssal Rifts after the owner's redesign (#2864): a floor's rifts and their hunters come back from a load as they were.
 * Twenty seconds into floor 2 every rift has sent its six, the last two a step stronger; then one rift is killed, a
 * success, and another taken to half health. After the load, before any beat: the killed rift stays killed and its
 * success is not counted again, the half-health rift has the health and the twenty seconds it had, and every hunter
 * stands with its rift, as strong as it was sent, paying nothing, off the floor's list and still seeing across the floor.
 * One beat after, its age runs on from the saved twenty seconds. Prints "LOAD RIFTS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadAbyssalRiftsTest,
	"Cataclysm.SaveLoad.AnAbyssalRiftsHealthAgeAndHuntersComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadAbyssalRiftsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	return WithTheSeedPutBack(*this, [this]()
	{
		int32 Seed = INDEX_NONE;
		int32 PlacedSaved = -1;
		int32 StandingSaved = -1;
		float HealthSaved = -1.0f;
		float AgeSaved = -1.0f;
		FString HuntersSaved;
		int32 HuntersStandingSaved = -1;
		float StrongestSaved = -1.0f;
		return ARoundTripOfRows(*this, {FName(Effects::AbyssalRiftsKey)},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed& PinnedSeed)
			{
				Seed = AFloorTwoWhere(Mode, PinnedSeed, [&Mode]() { return Mode.AbyssalRiftsNow().Num() >= 2; });
				if (!TestTrue(TEXT("set-up: a seed from 1 to 20 places two rifts or more on floor 2"), Seed != INDEX_NONE))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				RunTheBeatFor(Mode, 20.0f);
				const TArray<ACataclysmEnemyCharacter*> Rifts = Mode.AbyssalRiftsNow();
				if (!TestTrue(TEXT("set-up: two rifts or more still stand"), Rifts.Num() >= 2))
				{
					return false;
				}
				UCataclysmSkillEffects::ReduceHealthDirectly(&Player, Rifts[0], 1000000000.0f);
				UAbilitySystemComponent* Abilities = Rifts[1]->GetAbilitySystemComponent();
				if (!TestTrue(TEXT("set-up: the first rift died"), UCataclysmSkillEffects::IsDead(Rifts[0]))
					|| !TestNotNull(TEXT("set-up: the second has an ability system"), Abilities))
				{
					return false;
				}
				const float Half =
					0.5f * Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
				Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Half);
				PlacedSaved = Mode.AbyssalRiftsPlaced();
				StandingSaved = Mode.AbyssalRiftsNow().Num();
				HealthSaved = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
				AgeSaved = Mode.AbyssalRiftSecondsAliveOf(Rifts[1]);
				HuntersSaved = CountsText(HuntersByStandingRift(Mode));
				HuntersStandingSaved = Mode.AbyssalRiftHuntersStanding().Num();
				StrongestSaved = StrongestRiftHunter(Mode);
				return TestEqual(TEXT("set-up: the killed rift is one success"), Mode.AbyssalRiftSuccessesHeld(), 1)
					&& TestEqual(TEXT("set-up: one fewer rift stands"), StandingSaved, PlacedSaved - 1)
					&& TestEqual(TEXT("set-up: each rift sent its six"), HuntersStandingSaved,
								 PlacedSaved * Effects::AbyssalRiftsMostHuntersPerRift)
					&& TestEqual(TEXT("set-up: the last two a step stronger"), StrongestSaved,
								 Effects::AbyssalRiftsHunterMultiplierFor(15.0f), 0.0001f)
					&& ThePlayerIsAlive(*this, Player);
			},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, const FCataclysmLoadReport& Report)
			{
				StandAtTheEntrance(Mode, Player);
				const TArray<ACataclysmEnemyCharacter*> Rifts = Mode.AbyssalRiftsNow();
				ACataclysmEnemyCharacter* Halved = Rifts.IsEmpty() ? nullptr : Rifts[0];
				const UAbilitySystemComponent* Abilities = Halved ? Halved->GetAbilitySystemComponent() : nullptr;
				const float Health = Abilities
					? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					: -1.0f;
				const float Age = Mode.AbyssalRiftSecondsAliveOf(Halved);
				const TArray<ACataclysmEnemyCharacter*> Hunters = Mode.AbyssalRiftHuntersStanding();
				int32 Unpaid = 0;
				int32 OnTheList = 0;
				int32 Seeing = 0;
				for (ACataclysmEnemyCharacter* Hunter : Hunters)
				{
					Unpaid += Hunter->PaysForItsDeath() ? 0 : 1;
					OnTheList += Mode.FloorEnemies.Contains(Hunter) ? 1 : 0;
					Seeing += Hunter->SightRadiusMultiplier >= Effects::AbyssalRiftsHunterSightMultiplier ? 1 : 0;
				}
				const FString ByRift = CountsText(HuntersByStandingRift(Mode));
				const float Strongest = StrongestRiftHunter(Mode);
				BeatOnce(Mode);
				const float AgeAfterABeat = Mode.AbyssalRiftSecondsAliveOf(Halved);
				AddInfo(FString::Printf(TEXT("LOAD RIFTS on seed %d: %s (%s); %d of %d placed stand, at the save %d; the "
											 "halved rift %.1f/%.1f health, %.2f/%.2f s, %.2f s after a beat; hunters by "
											 "rift [%s], at the save [%s]; %d/%d standing, %d unpaid, %d on the list, %d "
											 "seeing across; strongest x%.2f/x%.2f; successes %d"),
										Seed, FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Rifts.Num(),
										Mode.AbyssalRiftsPlaced(), StandingSaved, Health, HealthSaved, Age, AgeSaved,
										AgeAfterABeat, *ByRift, *HuntersSaved, Hunters.Num(), HuntersStandingSaved, Unpaid,
										OnTheList, Seeing, Strongest, StrongestSaved, Mode.AbyssalRiftSuccessesHeld()));
				TestEqual(TEXT("the rebuilt floor places as many rifts"), Mode.AbyssalRiftsPlaced(), PlacedSaved);
				TestEqual(TEXT("the killed rift stays killed"), Rifts.Num(), StandingSaved);
				TestEqual(TEXT("and its success is the walk's, counted once"), Mode.AbyssalRiftSuccessesHeld(), 1);
				TestEqual(TEXT("the halved rift has the health it had"), Health, HealthSaved, 0.5f);
				TestEqual(TEXT("and the seconds it had stood"), Age, AgeSaved, 0.001f);
				TestEqual(TEXT("which run on from there"), AgeAfterABeat,
						  AgeSaved + ACataclysmDungeonGameMode::SecondsBetweenWaveChecks, 0.001f);
				TestEqual(TEXT("every hunter stands again"), Hunters.Num(), HuntersStandingSaved);
				TestEqual(TEXT("each with its own rift"), ByRift, HuntersSaved);
				TestEqual(TEXT("as strong as it was sent"), Strongest, StrongestSaved, 0.0001f);
				TestEqual(TEXT("paying nothing"), Unpaid, Hunters.Num());
				TestEqual(TEXT("none on the floor's list"), OnTheList, 0);
				TestEqual(TEXT("and every one still sees across the floor"), Seeing, Hunters.Num());
			});
	});
}

// ---------------------------------------------------------------------------
// The saved characters, as the select screen lists them
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/**
	 * THE FIXTURES' IDENTIFIERS, FIXED AND NOT RANDOM: 5E1EC7ED-0000-4C15-A000-0000000000NN. A real character's is made
	 * by `FGuid::NewGuid`, whose 122 random bits will not come out as these, so no real save is named like a fixture
	 * and the test deletes only what it wrote. Select-screen step 2.
	 */
	FGuid AListFixture(uint32 Number)
	{
		return FGuid(0x5E1EC7ED, 0x00004C15, 0xA0000000, Number);
	}

	/** A character record written straight to its slot. */
	bool WriteACharacter(FAutomationTestBase& Test, const FGuid& Id, const TCHAR* Name, int32 Level,
						 const FCataclysmCharacterPartition& Partition, FName WeaponType, const FGuid& RunId,
						 const TCHAR* LastWritten)
	{
		UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
		Record->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
		Record->CharacterId = Id;
		Record->CharacterName = Name;
		Record->Level = Level;
		Record->Partition = Partition;
		Record->StartingWeaponType = WeaponType;
		Record->CurrentRunId = RunId;
		Record->LastWrittenUtc = LastWritten;
		FString Error;
		return Test.TestTrue(FString::Printf(TEXT("set-up: the record of '%s' was written"), Name),
							 FCataclysmSaveStorage::WriteToSlot(Record, UCataclysmSavePartition::CharacterSlotName(Id),
																UserIndex, Error));
	}

	/** Where `Id`'s row is in the list, or `INDEX_NONE`; and how many rows name it. */
	int32 RowOf(const TArray<FCataclysmCharacterSummary>& Rows, const FGuid& Id, int32& OutCount)
	{
		int32 At = INDEX_NONE;
		OutCount = 0;
		for (int32 Index = 0; Index < Rows.Num(); ++Index)
		{
			if (Rows[Index].CharacterId == Id)
			{
				At = At == INDEX_NONE ? Index : At;
				++OutCount;
			}
		}
		return At;
	}
}

/**
 * The saved characters are listed from their slots, newest first by the record's last write and then the untimed by
 * name, each with what the select screen shows: name, level, lethality, the Solo Self-Found and population flags, the
 * weapon type, and the day of the run it is in, with the floor when the run was saved inside a dungeon. A Solo Self-Found
 * character, which has no account record, is found; an unreadable slot is listed as unreadable. And the save writer
 * stamps the record with the time it writes it. Issue #753, select-screen step 2, ruled 2026-10-31. Prints "LIST".
 *
 * THE SAVEGAMES FOLDER HOLDS OTHER SAVES, so only the fixtures' rows and their order among themselves are asserted, never
 * a count. EVERY SLOT WRITTEN HERE IS DELETED, passed or failed, by `ON_SCOPE_EXIT` with the `Delete` the round trips'
 * `FSaved::Forget` uses, and once before the writing in case an earlier run stopped part way.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadListTest,
	"Cataclysm.SaveLoad.TheSavedCharactersAreListedNewestFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadListTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FGuid Solo = AListFixture(1);
	const FGuid Shared = AListFixture(2);
	const FGuid Older = AListFixture(3);
	const FGuid Unreadable = AListFixture(4);
	const FGuid SoloRun = AListFixture(5);
	const FGuid Written = AListFixture(6);
	const FGuid WrittenRun = AListFixture(7);
	const TArray<FString> Slots = {
		UCataclysmSavePartition::CharacterSlotName(Solo), UCataclysmSavePartition::CharacterSlotName(Shared),
		UCataclysmSavePartition::CharacterSlotName(Older), UCataclysmSavePartition::CharacterSlotName(Unreadable),
		UCataclysmSavePartition::RunSlotName(SoloRun), UCataclysmSavePartition::CharacterSlotName(Written),
		UCataclysmSavePartition::RunSlotName(WrittenRun)};
	auto DeleteAll = [&Slots]()
	{
		for (const FString& Slot : Slots)
		{
			Delete(Slot);
		}
	};
	DeleteAll();
	ON_SCOPE_EXIT { DeleteAll(); };

	// THE FIXTURES. A Solo Self-Found character in a run saved on a dungeon's third floor, the newest; a shared Hardcore
	// online one with no run, older; one written before the time was saved; and a slot of text that is no record.
	FCataclysmCharacterPartition SoloSelfFound;
	SoloSelfFound.bSoloSelfFound = true;
	FCataclysmCharacterPartition HardcoreOnline;
	HardcoreOnline.Lethality = ECataclysmLethality::Hardcore;
	HardcoreOnline.Population = ECataclysmPopulation::Online;
	UCataclysmRunSave* Run = NewObject<UCataclysmRunSave>();
	Run->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
	Run->RunId = SoloRun;
	Run->Day = 9;
	Run->Floor.Dungeon = FName(TEXT("Sandbox"));
	Run->Floor.Floor = 3;
	FString Error;
	if (!WriteACharacter(*this, Solo, TEXT("Fixture Solo"), 12, SoloSelfFound, FName(TEXT("Greatsword")), SoloRun,
						 TEXT("2026-10-31T20:00:00.000Z"))
		|| !TestTrue(TEXT("set-up: the Solo Self-Found character's run was written"),
					 FCataclysmSaveStorage::WriteToSlot(Run, UCataclysmSavePartition::RunSlotName(SoloRun), UserIndex, Error))
		|| !WriteACharacter(*this, Shared, TEXT("Fixture Shared"), 4, HardcoreOnline, FName(TEXT("Staff")), FGuid(),
							TEXT("2026-10-30T08:00:00.000Z"))
		|| !WriteACharacter(*this, Older, TEXT("Fixture Older"), 2, FCataclysmCharacterPartition(), NAME_None, FGuid(),
							TEXT(""))
		|| !WriteText(*this, UCataclysmSavePartition::CharacterSlotName(Unreadable), TEXT("this is not a save record")))
	{
		return false;
	}

	// AND THE WRITER'S STAMP: a character saved through the writer, with the trigger that writes both records.
	FDateTime StampedFrom = FDateTime::UtcNow() - FTimespan::FromSeconds(1.0);
	FString Stamp;
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		Scene.Writer->BeginRun(WrittenRun, Written, FName(TEXT("Sandbox")), 1);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten8; // Issue #2928: the Cataclysms this run faces are named.
		if (!TestNotNull(TEXT("set-up: an empire run was begun"), Scene.Instance->BeginEmpireRun(7)))
		{
			return false;
		}
		Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		const UCataclysmCharacterSave* ByTheWriter = Read<UCataclysmCharacterSave>(UCataclysmSavePartition::CharacterSlotName(Written));
		Stamp = ByTheWriter ? ByTheWriter->LastWrittenUtc : FString(TEXT("NO RECORD"));
	}
	FDateTime Stamped;
	const bool bStampReads = FDateTime::ParseIso8601(*Stamp, Stamped);
	const bool bStampNow = bStampReads && Stamped >= StampedFrom && Stamped <= FDateTime::UtcNow() + FTimespan::FromSeconds(1.0);

	const TArray<FCataclysmCharacterSummary> Rows = FCataclysmSaveLoad::SavedCharacters(UserIndex);
	int32 SoloCount = 0, SharedCount = 0, OlderCount = 0, UnreadableCount = 0, WrittenCount = 0;
	const int32 SoloAt = RowOf(Rows, Solo, SoloCount);
	const int32 SharedAt = RowOf(Rows, Shared, SharedCount);
	const int32 OlderAt = RowOf(Rows, Older, OlderCount);
	const int32 UnreadableAt = RowOf(Rows, Unreadable, UnreadableCount);
	const int32 WrittenAt = RowOf(Rows, Written, WrittenCount);
	auto Line = [&Rows](int32 At)
	{
		if (At == INDEX_NONE)
		{
			return FString(TEXT("MISSING"));
		}
		const FCataclysmCharacterSummary& Row = Rows[At];
		if (!Row.bReadable)
		{
			return FString::Printf(TEXT("#%d unreadable (%s)"), At, *Row.Why);
		}
		return FString::Printf(TEXT("#%d '%s' level %d, lethality %d, population %d, %s, %s, %s, %s"), At, *Row.Name,
							   Row.Level, static_cast<int32>(Row.Partition.Lethality), static_cast<int32>(Row.Partition.Population),
							   Row.Partition.bSoloSelfFound ? TEXT("Solo Self-Found") : TEXT("shared"),
							   Row.WeaponType.IsEmpty() ? TEXT("no weapon type") : *Row.WeaponType,
							   !Row.bInARun ? TEXT("no run")
											: !Row.bRunReadable ? TEXT("a run that cannot be read")
																: *FString::Printf(TEXT("in a run: day %d%s"), Row.Day,
																				   Row.Floor > 0 ? *FString::Printf(TEXT(", floor %d of %s"), Row.Floor, *Row.Dungeon.ToString()) : TEXT("")),
							   Row.bTimed ? *Row.LastWrittenUtc.ToIso8601() : TEXT("untimed"));
	};
	AddInfo(FString::Printf(TEXT("LIST: %d row(s); Solo %s; Shared %s; Older %s; Unreadable %s; the writer's %s, stamped '%s'"),
							Rows.Num(), *Line(SoloAt), *Line(SharedAt), *Line(OlderAt), *Line(UnreadableAt), *Line(WrittenAt),
							*Stamp));

	// FOUND, EACH ONCE.
	TestEqual(TEXT("the Solo Self-Found character is listed once"), SoloCount, 1);
	TestTrue(TEXT("CONTROL: and it has no account record to be found by"),
			 UCataclysmSavePartition::AccountSlotName(SoloSelfFound).IsEmpty());
	TestEqual(TEXT("the shared character is listed once"), SharedCount, 1);
	TestEqual(TEXT("the untimed character is listed once"), OlderCount, 1);
	TestEqual(TEXT("the unreadable slot is listed once, not hidden"), UnreadableCount, 1);
	if (SoloAt == INDEX_NONE || SharedAt == INDEX_NONE || OlderAt == INDEX_NONE || UnreadableAt == INDEX_NONE)
	{
		return false;
	}

	// WHAT EACH ROW SHOWS.
	const FCataclysmCharacterSummary& SoloRow = Rows[SoloAt];
	TestTrue(TEXT("the Solo Self-Found row reads its record"), SoloRow.bReadable);
	TestEqual(TEXT("its name"), SoloRow.Name, FString(TEXT("Fixture Solo")));
	TestEqual(TEXT("its level"), SoloRow.Level, 12);
	TestTrue(TEXT("its Solo Self-Found flag"), SoloRow.Partition.bSoloSelfFound);
	TestEqual(TEXT("its weapon type, chosen at creation with nothing worn"), SoloRow.WeaponType, FString(TEXT("Greatsword")));
	TestTrue(TEXT("its run, read"), SoloRow.bInARun && SoloRow.bRunReadable);
	TestEqual(TEXT("the run's day"), SoloRow.Day, 9);
	TestEqual(TEXT("and the floor it was saved on"), SoloRow.Floor, 3);
	TestEqual(TEXT("of its dungeon"), SoloRow.Dungeon, FName(TEXT("Sandbox")));
	const FCataclysmCharacterSummary& SharedRow = Rows[SharedAt];
	TestEqual(TEXT("the shared row's lethality"), static_cast<int32>(SharedRow.Partition.Lethality),
			  static_cast<int32>(ECataclysmLethality::Hardcore));
	TestEqual(TEXT("and population"), static_cast<int32>(SharedRow.Partition.Population),
			  static_cast<int32>(ECataclysmPopulation::Online));
	TestFalse(TEXT("and it is in no run"), SharedRow.bInARun);
	TestFalse(TEXT("the untimed row has no time"), Rows[OlderAt].bTimed);
	TestFalse(TEXT("the unreadable row says it is unreadable"), Rows[UnreadableAt].bReadable);
	TestFalse(TEXT("and why"), Rows[UnreadableAt].Why.IsEmpty());

	// THE ORDER, AMONG THE FIXTURES.
	TestTrue(TEXT("the newer before the older"), SoloAt < SharedAt);
	TestTrue(TEXT("every timed record before the untimed"), SharedAt < OlderAt && SharedAt < UnreadableAt);

	// AND THE WRITER'S STAMP.
	TestTrue(TEXT("the writer stamps the record with the time it writes it"), bStampNow);
	TestEqual(TEXT("and that character is listed once"), WrittenCount, 1);
	return true;
}

// ---------------------------------------------------------------------------
// The character the select screen chose, loaded when its level begins
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** How many characters the save system lists. */
	int32 CharactersListed()
	{
		return FCataclysmSaveLoad::SavedCharacters(UserIndex).Num();
	}

	/** A game mode in the scene's world, whose arrival load a test calls; `StartPlay` cannot run in a test. */
	ACataclysmGameMode* AGameModeIn(FLoadScene& Scene)
	{
		return Scene.World->SpawnActor<ACataclysmGameMode>();
	}
}

/**
 * The character the select screen chose is loaded when the level it opened begins, after the fresh start, and the fresh
 * run's slots are deleted: so a Continue leaves the number of characters unchanged even when something wrote the fresh
 * slots first, which this forces. ONLY THOSE TWO: the loaded character's own slot and its run's are still there. And the
 * choice is cleared before the load, so the level's next start loads nothing. Issue #753, select-screen step 3a, ruled
 * 2026-10-31. Prints "ARRIVAL LOADED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadArrivalTest,
	"Cataclysm.SaveLoad.ACharacterChosenOnTheSelectScreenIsLoadedWhenItsLevelBegins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadArrivalTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}
	const int32 Before = CharactersListed();

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the arrival's world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE FRESH START, AND A WRITE OF ITS SLOTS BEFORE THE LOAD, which is what a Continue must not leave behind.
	const FString FreshRun = Scene.Writer->RunSlotName();
	const FString FreshCharacter = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	if (!TestTrue(TEXT("set-up: the fresh start's character slot was written"),
				  UGameplayStatics::DoesSaveGameExist(FreshCharacter, UserIndex)))
	{
		return false;
	}

	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}
	Scene.Instance->PendingCharacterId = Saved.CharacterId;
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const ACataclysmGameMode::EPendingLoad Again = Mode->LoadThePendingCharacter();
	const int32 After = CharactersListed();
	const bool bFreshCharacterGone = !UGameplayStatics::DoesSaveGameExist(FreshCharacter, UserIndex);
	const bool bFreshRunGone = !UGameplayStatics::DoesSaveGameExist(FreshRun, UserIndex);
	const bool bOwnKept = UGameplayStatics::DoesSaveGameExist(Saved.CharacterSlot(), UserIndex);
	const bool bOwnRunKept = UGameplayStatics::DoesSaveGameExist(Saved.RunSlot(), UserIndex);

	AddInfo(FString::Printf(TEXT("ARRIVAL LOADED: outcome %d, then %d; characters listed %d before, %d after; the fresh "
								 "character slot %s, the fresh run slot %s; the loaded character's slot %s, its run's %s"),
							static_cast<int32>(Outcome), static_cast<int32>(Again), Before, After,
							bFreshCharacterGone ? TEXT("gone") : TEXT("LEFT"), bFreshRunGone ? TEXT("gone") : TEXT("LEFT"),
							bOwnKept ? TEXT("kept") : TEXT("DELETED"), bOwnRunKept ? TEXT("kept") : TEXT("DELETED")));

	TestEqual(TEXT("the chosen character was loaded"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded));
	TestEqual(TEXT("and the next start loads nothing, the choice cleared before the load"), static_cast<int32>(Again),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::NothingPending));
	TestTrue(TEXT("the fresh character slot is gone"), bFreshCharacterGone);
	TestTrue(TEXT("the fresh run slot is gone"), bFreshRunGone);
	TestEqual(TEXT("a Continue leaves the number of characters unchanged"), After, Before);
	TestTrue(TEXT("the loaded character's own slot still exists"), bOwnKept);
	TestTrue(TEXT("and its run's slot"), bOwnRunKept);
	return true;
}

/**
 * A character the load refuses sends the player back to the select screen with the reason, which the game instance keeps
 * for the screen; the choice is cleared; the fresh run's slots are deleted, the number of characters is unchanged, and
 * the refused character's own slot is still there. The refused character is an unreadable slot at a fixed fixture
 * identifier, 5E1EC7ED-0000-4C15-A000-000000000011, which a real character's random one will not be. Issue #753,
 * select-screen step 3a. Prints "ARRIVAL REFUSED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadArrivalRefusedTest,
	"Cataclysm.SaveLoad.ACharacterTheLoadRefusesSendsThePlayerBackWithWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadArrivalRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FGuid Refused(0x5E1EC7ED, 0x00004C15, 0xA0000000, 0x11);
	const FString RefusedSlot = UCataclysmSavePartition::CharacterSlotName(Refused);
	Delete(RefusedSlot);
	ON_SCOPE_EXIT { Delete(RefusedSlot); };
	if (!WriteText(*this, RefusedSlot, TEXT("this is not a save record")))
	{
		return false;
	}
	const int32 Before = CharactersListed();

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the arrival's world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString FreshRun = Scene.Writer->RunSlotName();
	const FString FreshCharacter = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestTrue(TEXT("set-up: the fresh start's character slot was written"),
				  UGameplayStatics::DoesSaveGameExist(FreshCharacter, UserIndex))
		|| !TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}

	Scene.Instance->PendingCharacterId = Refused;
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const int32 After = CharactersListed();
	const bool bFreshCharacterGone = !UGameplayStatics::DoesSaveGameExist(FreshCharacter, UserIndex);
	const bool bFreshRunGone = !UGameplayStatics::DoesSaveGameExist(FreshRun, UserIndex);
	const bool bRefusedKept = UGameplayStatics::DoesSaveGameExist(RefusedSlot, UserIndex);

	AddInfo(FString::Printf(TEXT("ARRIVAL REFUSED: outcome %d; why '%s'; back to '%s'; pending %s; characters listed %d "
								 "before, %d after; the fresh character slot %s, the fresh run slot %s; the refused "
								 "character's slot %s"),
							static_cast<int32>(Outcome), *Scene.Instance->LastLoadRefusal, *Mode->FrontEndRequested(),
							Scene.Instance->PendingCharacterId.IsValid() ? TEXT("STILL SET") : TEXT("cleared"), Before, After,
							bFreshCharacterGone ? TEXT("gone") : TEXT("LEFT"), bFreshRunGone ? TEXT("gone") : TEXT("LEFT"),
							bRefusedKept ? TEXT("kept") : TEXT("DELETED")));

	TestEqual(TEXT("the load was refused"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Refused));
	TestFalse(TEXT("the refusal's reason is kept for the select screen"), Scene.Instance->LastLoadRefusal.IsEmpty());
	TestEqual(TEXT("and the player is sent back to it"), Mode->FrontEndRequested(),
			  FString(ACataclysmGameMode::FrontEndMap));
	TestFalse(TEXT("the pending choice is cleared"), Scene.Instance->PendingCharacterId.IsValid());
	TestTrue(TEXT("the fresh character slot is gone"), bFreshCharacterGone);
	TestTrue(TEXT("the fresh run slot is gone"), bFreshRunGone);
	TestEqual(TEXT("a Continue leaves the number of characters unchanged"), After, Before);
	TestTrue(TEXT("the refused character's own slot still exists"), bRefusedKept);
	return true;
}

/**
 * A level that begins with no character chosen begins as it always has: the fresh run is left alone, still written to,
 * and nothing is loaded or deleted. Issue #753, select-screen step 3a.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadNothingPendingTest,
	"Cataclysm.SaveLoad.ALevelBegunWithNothingChosenStartsFreshAsBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadNothingPendingTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString FreshRun = Scene.Writer->RunSlotName();
	const FString FreshCharacter = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}

	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	TestEqual(TEXT("nothing chosen, nothing loaded"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::NothingPending));
	TestEqual(TEXT("the fresh run is still the one written to"), Scene.Writer->RunSlotName(), FreshRun);
	TestTrue(TEXT("and its character slot was not deleted"), UGameplayStatics::DoesSaveGameExist(FreshCharacter, UserIndex));
	return true;
}

/**
 * A new character from the new-character screen is made when its level begins: its name and partition, its weapon type
 * and damage type, its empire run at its lethality, and its records written at once (`CharacterCreated`), so it is
 * listed on the select screen. The creation is cleared first, so the level's next start makes nothing. Issue #753,
 * select-screen step 4a, ruled 2026-11-01. Prints "NEW CHARACTER MADE".
 *
 * TWO CASES, BECAUSE GIVING THE CHOSEN WEAPON ALSO WRITES THE RECORD. A creation that gives a weapon moves it through
 * the inventory, which notes `InventoryChanged`, and that writes the character record too; so the first case cannot
 * tell whether `CharacterCreated` wrote. The second chooses the weapon type the character already wears, the starting
 * Greataxe, so `ApplyCreationChoice` changes only the damage type and nothing in the inventory moves: there the new
 * trigger is the only write. Its set-up asserts the inventory's change count did not move, which every place that notes
 * `InventoryChanged` raises. Found by window w126's R6, ruled 2026-11-01.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadNewCharacterTest,
	"Cataclysm.SaveLoad.ANewCharacterIsMadeAndWrittenWhenItsLevelBegins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadNewCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	// THE SECOND CASE, IN A SCENE OF ITS OWN, made and torn down first: nothing in the inventory moves.
	FString HeldType;
	bool bHeldWrittenBefore = true;
	bool bHeldWritten = false;
	int32 InventoryChangesDuring = -1;
	ACataclysmGameMode::EPendingLoad HeldOutcome = ACataclysmGameMode::EPendingLoad::NothingPending;
	{
		FLoadScene Held = MakeScene();
		if (!TestTrue(TEXT("set-up: the second case's world was built"), Held.IsUsable()))
		{
			if (Held.World)
			{
				Held.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Held.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FString HeldRunSlot = Held.Writer->RunSlotName();
		const FString HeldCharacterSlot = Held.Writer->CharacterSlotName();
		ON_SCOPE_EXIT { Delete(HeldRunSlot); Delete(HeldCharacterSlot); };
		ACataclysmGameMode* HeldMode = AGameModeIn(Held);
		const UCataclysmEquipmentComponent* Equipment = Held.Character->GetEquipment();
		const UCataclysmInventoryComponent* Inventory = Held.Character->GetInventory();
		HeldType = Equipment ? Equipment->EquippedWeaponType() : FString();
		if (!TestNotNull(TEXT("set-up: the second case's game mode"), HeldMode)
			|| !TestNotNull(TEXT("set-up: and its inventory"), Inventory)
			|| !TestFalse(TEXT("set-up: the character already wears a weapon, whose type is chosen"), HeldType.IsEmpty()))
		{
			return false;
		}

		FCataclysmPendingCreation& HeldCreation = Held.Instance->PendingCreation;
		HeldCreation.bPending = true;
		HeldCreation.Name = TEXT("Ivo Thorn");
		HeldCreation.Partition.Lethality = ECataclysmLethality::Standard;
		HeldCreation.WeaponType = FName(*HeldType);
		HeldCreation.DamageType = FName(TEXT("War"));
		bHeldWrittenBefore = UGameplayStatics::DoesSaveGameExist(HeldCharacterSlot, UserIndex);

		const int32 ChangesBefore = Inventory->ChangeCount();
		HeldOutcome = HeldMode->LoadThePendingCharacter();
		InventoryChangesDuring = Inventory->ChangeCount() - ChangesBefore;
		const double HeldGiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(HeldCharacterSlot) && FPlatformTime::Seconds() < HeldGiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		bHeldWritten = UGameplayStatics::DoesSaveGameExist(HeldCharacterSlot, UserIndex);
	}
	AddInfo(FString::Printf(TEXT("NEW CHARACTER MADE, NOTHING MOVED: outcome %d; chose the worn %s; the inventory changed %d "
								 "time(s); the record %s before, %s after"),
							static_cast<int32>(HeldOutcome), *HeldType, InventoryChangesDuring,
							bHeldWrittenBefore ? TEXT("EXISTED") : TEXT("absent"), bHeldWritten ? TEXT("written") : TEXT("ABSENT")));
	TestEqual(TEXT("the second case's character was made"), static_cast<int32>(HeldOutcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created));
	TestEqual(TEXT("set-up: nothing in its inventory moved, so no InventoryChanged was noted"), InventoryChangesDuring, 0);
	TestFalse(TEXT("CONTROL: nothing had written the second case's record before"), bHeldWrittenBefore);
	TestTrue(TEXT("with nothing moved, its record was written at once, by the new trigger alone"), bHeldWritten);

	// THE FIRST CASE: a weapon of another type given.
	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}

	FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
	Creation.bPending = true;
	Creation.Name = TEXT("Vesper Ash");
	Creation.Partition.Lethality = ECataclysmLethality::Hardcore;
	Creation.Partition.bSoloSelfFound = true;
	Creation.WeaponType = FName(TEXT("Greatsword"));
	Creation.DamageType = FName(TEXT("War"));
	const bool bWrittenBefore = UGameplayStatics::DoesSaveGameExist(CharacterSlot, UserIndex);

	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const ACataclysmGameMode::EPendingLoad Again = Mode->LoadThePendingCharacter();

	// THE WRITE IS ASYNCHRONOUS, so waited for, as `Delete` waits.
	const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
	while (FCataclysmSaveStorage::HasAWriteInFlight(CharacterSlot) && FPlatformTime::Seconds() < GiveUpAt)
	{
		FPlatformProcess::Sleep(0.01f);
	}
	const UCataclysmCharacterSave* Record = UGameplayStatics::DoesSaveGameExist(CharacterSlot, UserIndex)
		? Read<UCataclysmCharacterSave>(CharacterSlot) : nullptr;
	int32 Listed = 0;
	FString ListedName;
	for (const FCataclysmCharacterSummary& Row : FCataclysmSaveLoad::SavedCharacters(UserIndex))
	{
		if (Row.SlotName == CharacterSlot)
		{
			++Listed;
			ListedName = Row.Name;
		}
	}
	const int32 DeathDays = Scene.Instance->EmpireRun ? Scene.Instance->EmpireRun->DeathDayCost() : -1;

	AddInfo(FString::Printf(TEXT("NEW CHARACTER MADE: outcome %d, then %d; '%s' (lethality %d, %s), %s and %s; a death "
								 "costs %d days; the record %s before, %s after ('%s', lethality %d, %s, weapon %s); listed "
								 "%d time(s) as '%s'"),
							static_cast<int32>(Outcome), static_cast<int32>(Again), *Scene.State->GetCharacterName(),
							static_cast<int32>(Scene.State->GetPartition().Lethality),
							Scene.State->GetPartition().bSoloSelfFound ? TEXT("Solo Self-Found") : TEXT("shared"),
							*Scene.State->GetChosenWeaponType().ToString(), *Scene.State->GetChosenDamageType().ToString(),
							DeathDays, bWrittenBefore ? TEXT("EXISTED") : TEXT("absent"), Record ? TEXT("written") : TEXT("ABSENT"),
							Record ? *Record->CharacterName : TEXT(""), Record ? static_cast<int32>(Record->Partition.Lethality) : -1,
							Record && Record->Partition.bSoloSelfFound ? TEXT("Solo Self-Found") : TEXT("shared"),
							Record ? *Record->StartingWeaponType.ToString() : TEXT(""), Listed, *ListedName));

	TestEqual(TEXT("the new character was made"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created));
	TestEqual(TEXT("and the next start makes nothing, the creation cleared first"), static_cast<int32>(Again),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::NothingPending));
	TestEqual(TEXT("it has its name"), Scene.State->GetCharacterName(), FString(TEXT("Vesper Ash")));
	TestEqual(TEXT("and its lethality"), static_cast<int32>(Scene.State->GetPartition().Lethality),
			  static_cast<int32>(ECataclysmLethality::Hardcore));
	TestTrue(TEXT("and its Solo Self-Found flag"), Scene.State->GetPartition().bSoloSelfFound);
	TestEqual(TEXT("and its weapon type"), Scene.State->GetChosenWeaponType(), FName(TEXT("Greatsword")));
	TestEqual(TEXT("its run is at its lethality: a death costs Hardcore's 10 days"), DeathDays, 10);
	TestFalse(TEXT("CONTROL: nothing had written its record before"), bWrittenBefore);
	if (!TestNotNull(TEXT("its record was written at once"), Record))
	{
		return true;
	}
	TestEqual(TEXT("with its name"), Record->CharacterName, FString(TEXT("Vesper Ash")));
	TestEqual(TEXT("and its lethality"), static_cast<int32>(Record->Partition.Lethality),
			  static_cast<int32>(ECataclysmLethality::Hardcore));
	TestEqual(TEXT("and its weapon type"), Record->StartingWeaponType, FName(TEXT("Greatsword")));
	TestEqual(TEXT("and the select screen lists it once"), Listed, 1);
	TestEqual(TEXT("by its name"), ListedName, FString(TEXT("Vesper Ash")));
	return true;
}

/**
 * A NEW CHARACTER CARRIES NO GREATAXE IT DID NOT CHOOSE. The project owner, 2026-12-03, on the packaged build of
 * development b829b420b: "I've noticed every character I start gets a greataxe still. Regardless of what I picked at
 * the start." The pawn wears the starting Greataxe from `BeginPlay` (`ACataclysmPlayerCharacter::GiveStartingWeapon`),
 * and the creation (`ACataclysmPlayerCharacter::ApplyCreationChoice`) put it in the bag when it gave the chosen weapon,
 * so the new character's record carried it as well. The owner's packaged log of that day shows it: the creation left
 * "hand 1 empty, hand 2 Weapon_Dagger", and the owner later wore the Greataxe from the bag. Prints "NEW CHARACTER'S
 * WEAPONS".
 *
 * CONTROL: a character that chose the Greataxe wears it, so the creation changes nothing it carries, before this
 * change and after it.
 */
namespace CataclysmSaveLoadTest
{
	/** What a character made from the screen wears and carries, read live and from the record written at once. */
	struct FNewCharactersWeapons
	{
		int32 Outcome = -1;
		FString Worn;
		int32 AxesWorn = -1;
		int32 AxesCarried = -1;
		int32 AxesRecorded = -1;
		bool bRecordRead = false;
	};

	int32 GreataxesIn(const TArray<FCataclysmCarriedSlot>& Slots)
	{
		int32 Axes = 0;
		for (const FCataclysmCarriedSlot& Slot : Slots)
		{
			Axes += Slot.Item.Base == FName(TEXT("Weapon_Greataxe")) ? 1 : 0;
		}
		return Axes;
	}

	FNewCharactersWeapons MakeANewCharacterChoosing(FAutomationTestBase& Test, FName WeaponType, FName DamageType)
	{
		FNewCharactersWeapons Out;
		FLoadScene Scene = MakeScene();
		if (!Test.TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return Out;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FString RunSlot = Scene.Writer->RunSlotName();
		const FString CharacterSlot = Scene.Writer->CharacterSlotName();
		ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };
		ACataclysmGameMode* Mode = AGameModeIn(Scene);
		UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();
		UCataclysmInventoryComponent* Inventory = Scene.Character->GetInventory();
		if (!Test.TestNotNull(TEXT("set-up: a game mode"), Mode) || !Equipment || !Inventory)
		{
			return Out;
		}
		// THE STATE THE OWNER BEGAN IN: the starting Greataxe worn from `BeginPlay`, and none carried.
		Test.TestEqual(TEXT("set-up: the pawn wears the starting Greataxe before the creation"),
					   Equipment->EquippedWeaponType(), FString(TEXT("Greataxe")));
		Test.TestEqual(TEXT("set-up: and carries no Greataxe"), GreataxesIn(Inventory->GetSlots()), 0);

		FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
		Creation.bPending = true;
		Creation.Name = TEXT("Gizmo Ash");
		Creation.WeaponType = WeaponType;
		Creation.DamageType = DamageType;
		Out.Outcome = static_cast<int32>(Mode->LoadThePendingCharacter());

		// THE WRITE IS ASYNCHRONOUS, so waited for, as `Delete` waits.
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(CharacterSlot) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		const UCataclysmCharacterSave* Record = UGameplayStatics::DoesSaveGameExist(CharacterSlot, UserIndex)
			? Read<UCataclysmCharacterSave>(CharacterSlot) : nullptr;
		Out.Worn = Equipment->EquippedWeaponType();
		Out.AxesWorn = 0;
		for (const ECataclysmGearSlot Hand : {ECataclysmGearSlot::Weapon1, ECataclysmGearSlot::Weapon2})
		{
			const FCataclysmItem* InHand = Equipment->EquippedAt(Hand);
			Out.AxesWorn += InHand && InHand->Base == FName(TEXT("Weapon_Greataxe")) ? 1 : 0;
		}
		Out.AxesCarried = GreataxesIn(Inventory->GetSlots());
		Out.bRecordRead = Record != nullptr;
		Out.AxesRecorded = Record ? GreataxesIn(Record->CarriedSlots) : -1;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadNewCharacterCarriesNoAxeTest,
	"Cataclysm.SaveLoad.ANewCharacterCarriesNoGreataxeItDidNotChoose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadNewCharacterCarriesNoAxeTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FNewCharactersWeapons Dagger = MakeANewCharacterChoosing(*this, FName(TEXT("Dagger")), FName(TEXT("War")));
	const FNewCharactersWeapons Axe = MakeANewCharacterChoosing(*this, FName(TEXT("Greataxe")), FName(TEXT("Demonic")));
	AddInfo(FString::Printf(TEXT("NEW CHARACTER'S WEAPONS: a Dagger chosen: outcome %d, wears %s, Greataxes worn %d, "
								 "carried %d, in its record %d (record %s); CONTROL, a Greataxe chosen: outcome %d, "
								 "wears %s, worn %d, carried %d, in its record %d (record %s)"),
							Dagger.Outcome, *Dagger.Worn, Dagger.AxesWorn, Dagger.AxesCarried, Dagger.AxesRecorded,
							Dagger.bRecordRead ? TEXT("read") : TEXT("ABSENT"), Axe.Outcome, *Axe.Worn, Axe.AxesWorn,
							Axe.AxesCarried, Axe.AxesRecorded, Axe.bRecordRead ? TEXT("read") : TEXT("ABSENT")));

	const int32 Created = static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created);
	TestEqual(TEXT("a character choosing the Dagger is made"), Dagger.Outcome, Created);
	TestEqual(TEXT("and wears the Dagger"), Dagger.Worn, FString(TEXT("Dagger")));
	TestEqual(TEXT("and wears no Greataxe in either hand"), Dagger.AxesWorn, 0);
	TestEqual(TEXT("and carries no Greataxe it did not choose"), Dagger.AxesCarried, 0);
	TestTrue(TEXT("its record was written at once"), Dagger.bRecordRead);
	TestEqual(TEXT("and its record carries no Greataxe either"), Dagger.AxesRecorded, 0);

	TestEqual(TEXT("CONTROL: a character choosing the Greataxe is made"), Axe.Outcome, Created);
	TestEqual(TEXT("CONTROL: and wears it"), Axe.Worn, FString(TEXT("Greataxe")));
	TestEqual(TEXT("CONTROL: one Greataxe, in a hand"), Axe.AxesWorn, 1);
	TestEqual(TEXT("CONTROL: and carries no second one"), Axe.AxesCarried, 0);
	TestEqual(TEXT("CONTROL: nor does its record"), Axe.AxesRecorded, 0);
	return true;
}

// ---------------------------------------------------------------------------
// A new character's level, and a continued character's pools. Issue #2744.
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** A character's level and its three pools, as they stand. */
	struct FLevelAndPools
	{
		int32 Level = 0;
		int64 Experience = -1;
		float Health = -1.0f;
		float MaxHealth = -1.0f;
		float Mana = -1.0f;
		float MaxMana = -1.0f;
		float Shield = -1.0f;
		float MaxShield = -1.0f;

		static FLevelAndPools Of(const ACataclysmPlayerState& State, const ACataclysmPlayerCharacter& Character)
		{
			FLevelAndPools Out;
			Out.Level = State.GetCharacterLevel();
			Out.Experience = State.GetExperienceIntoLevel();
			if (const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Character))
			{
				Out.Health = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
				Out.MaxHealth = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
				Out.Mana = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
				Out.MaxMana = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute());
				Out.Shield = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
				Out.MaxShield =
					Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
			}
			return Out;
		}

		FString Describe() const
		{
			return FString::Printf(TEXT("level %d (%lld in), health %.1f of %.1f, mana %.1f of %.1f, shield %.1f of %.1f"),
								   Level, Experience, Health, MaxHealth, Mana, MaxMana, Shield, MaxShield);
		}
	};
}

/**
 * A new character starts at level 1 with no experience: its level is settled there, its record holds level 1 and 0,
 * and its health, mana and shield are full at level 1's maxima, not above them, although the pawn the level possessed
 * stood at `Cataclysm.PlayerLevel`'s level with its pools filled there. It has 1 passive point and 1 attribute point,
 * the design's arithmetic (`UCataclysmPassivePoints::FromLevel(1)`). Issue #2744, the owner's ruling of 2026-11-18,
 * "Level 1 + experience bar"; the points ruled the same day. Prints "NEW CHARACTER LEVEL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadNewCharacterLevelTest,
	"Cataclysm.SaveLoad.ANewCharacterStartsAtLevelOneWithNoExperienceAndItsPoolsFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadNewCharacterLevelTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}

	const FLevelAndPools Before = FLevelAndPools::Of(*Scene.State, *Scene.Character);
	const bool bSettledBefore = Scene.State->HasSettledLevel();

	FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
	Creation.bPending = true;
	Creation.Name = TEXT("Starts At One");
	Creation.WeaponType = FName(TEXT("Greatsword"));
	Creation.DamageType = FName(TEXT("War"));
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();

	const FLevelAndPools After = FLevelAndPools::Of(*Scene.State, *Scene.Character);
	const UCataclysmCharacterSave* Record = WaitForSlot(CharacterSlot) ? Read<UCataclysmCharacterSave>(CharacterSlot)
																		 : nullptr;

	AddInfo(FString::Printf(TEXT("NEW CHARACTER LEVEL: outcome %d; before, %s, %s; after, %s, %s; %d passive points, %d "
								 "attribute points; the record %s at level %d with %lld experience"),
							static_cast<int32>(Outcome), *Before.Describe(), bSettledBefore ? TEXT("SETTLED") : TEXT("not settled"),
							*After.Describe(), Scene.State->HasSettledLevel() ? TEXT("settled") : TEXT("NOT SETTLED"),
							Scene.State->PassivePointsAvailable(), Scene.State->AttributePointsAvailable(),
							Record ? TEXT("read") : TEXT("NOT READ"), Record ? Record->Level : -1,
							Record ? Record->Experience : -1));

	TestEqual(TEXT("set-up: the new character was made"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created));
	TestTrue(TEXT("CONTROL: before it was made, the pawn stood at the console variable's level, unsettled"),
			 !bSettledBefore && Before.Level == UCataclysmPlayerClassStats::ChosenLevel());
	TestTrue(TEXT("CONTROL: that level is above 1, so this test can tell the two apart"), Before.Level > 1);
	TestTrue(TEXT("CONTROL: level 1's maximum mana is below that level's, so mana left above it would show"),
			 After.MaxMana < Before.MaxMana);

	TestEqual(TEXT("the new character is level 1"), After.Level, UCataclysmExperience::FirstLevel);
	TestEqual(TEXT("with no experience"), After.Experience, static_cast<int64>(0));
	TestTrue(TEXT("and its level is settled, so the console variable no longer decides it"),
			 Scene.State->HasSettledLevel());
	TestEqual(TEXT("health is full"), After.Health, After.MaxHealth);
	TestEqual(TEXT("MANA IS FULL AND NOT ABOVE ITS MAXIMUM, which possession at the higher level left it"), After.Mana,
			  After.MaxMana);
	TestEqual(TEXT("the shield is full"), After.Shield, After.MaxShield);
	TestEqual(TEXT("1 passive point, the design's arithmetic"), Scene.State->PassivePointsAvailable(),
			  UCataclysmPassivePoints::FromLevel(1));
	TestEqual(TEXT("which is 1"), UCataclysmPassivePoints::FromLevel(1), 1);
	TestEqual(TEXT("and 1 attribute point"), Scene.State->AttributePointsAvailable(), 1);
	if (TestNotNull(TEXT("its record was written"), Record))
	{
		TestEqual(TEXT("the record holds level 1"), Record->Level, 1);
		TestEqual(TEXT("and no experience"), Record->Experience, static_cast<int64>(0));
	}
	return true;
}

/**
 * A character continued below `Cataclysm.PlayerLevel`'s level arrives with its pools inside its maxima. The pawn was
 * possessed, and its pools filled, at the console variable's level before the load. Issue #2744, ruled by the
 * coordinating session on 2026-11-18. Prints "CONTINUED POOLS". Two cases, from one saved level 9 character, saved at
 * 37 health with the mana possession gave it:
 *
 *   PUT BACK: its run record holds its pools (a placement), so they are put back -- 37 health, not filled -- and the
 *   mana, more than level 9's maximum, is held at that maximum by the write.
 *   NONE SAVED: a record that names no run holds no pools, so they are filled at level 9. Until #2744 its mana stayed
 *   at the higher level's maximum, above level 9's.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadContinuedPoolsTest,
	"Cataclysm.SaveLoad.AContinuedCharacterBelowTheStartingLevelArrivesWithItsPoolsInsideItsMaxima",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadContinuedPoolsTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}

	TArray<FString> Lines;

	/** One load into a fresh world: the outcome, and the pools before and after it. */
	auto LoadOnce = [this, &Saved, &Lines](const TCHAR* Case, ECataclysmLoadOutcome& OutOutcome, FLevelAndPools& OutBefore,
										   FLevelAndPools& OutAfter)
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(FString::Printf(TEXT("%s: set-up: the loading world was built"), Case), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		OutBefore = FLevelAndPools::Of(*Scene.State, *Scene.Character);
		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																				 Saved.CharacterId);
		// A NEW RUN'S SLOT, when the load began one, goes with the world: nothing here may leave a save behind.
		const FString LoadedRunSlot = Scene.Writer->RunSlotName();
		ON_SCOPE_EXIT
		{
			if (LoadedRunSlot != Saved.RunSlot())
			{
				Delete(LoadedRunSlot);
			}
		};
		OutOutcome = Report.Outcome;
		OutAfter = FLevelAndPools::Of(*Scene.State, *Scene.Character);
		Lines.Add(FString::Printf(TEXT("%s: %s (%s); before, %s; after, %s"), Case,
								  FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, *OutBefore.Describe(),
								  *OutAfter.Describe()));
		return true;
	};

	ECataclysmLoadOutcome PutBackOutcome = ECataclysmLoadOutcome::Refused;
	FLevelAndPools PutBackBefore;
	FLevelAndPools PutBack;
	const bool bPutBack = LoadOnce(TEXT("put back"), PutBackOutcome, PutBackBefore, PutBack);

	ECataclysmLoadOutcome FilledOutcome = ECataclysmLoadOutcome::Refused;
	FLevelAndPools FilledBefore;
	FLevelAndPools Filled;
	const bool bFilled = RewriteCharacter(*this, Saved, [](UCataclysmCharacterSave& Record)
						   { Record.CurrentRunId.Invalidate(); })
		&& LoadOnce(TEXT("none saved"), FilledOutcome, FilledBefore, Filled);

	AddInfo(FString::Printf(TEXT("CONTINUED POOLS: %s"), *FString::Join(Lines, TEXT(" | "))));
	if (!TestTrue(TEXT("set-up: both loads ran"), bPutBack && bFilled))
	{
		return false;
	}

	TestEqual(TEXT("put back: set-up: loaded with its run"), static_cast<int32>(PutBackOutcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("put back: set-up: at level 9"), PutBack.Level, 9);
	TestTrue(TEXT("put back: CONTROL: level 9's maximum mana is below the possessing level's"),
			 PutBack.MaxMana < PutBackBefore.MaxMana);
	TestEqual(TEXT("put back: the saved health is put back, not filled"), PutBack.Health, 37.0f);
	TestTrue(TEXT("put back: mana is inside its maximum"), PutBack.Mana <= PutBack.MaxMana);
	TestTrue(TEXT("put back: the shield is inside its maximum"), PutBack.Shield <= PutBack.MaxShield);

	TestEqual(TEXT("none saved: set-up: loaded with a new run"), static_cast<int32>(FilledOutcome),
			  static_cast<int32>(ECataclysmLoadOutcome::LoadedWithANewRun));
	TestEqual(TEXT("none saved: set-up: at level 9"), Filled.Level, 9);
	TestTrue(TEXT("none saved: CONTROL: level 9's maximum mana is below the possessing level's"),
			 Filled.MaxMana < FilledBefore.MaxMana);
	TestEqual(TEXT("none saved: health is full"), Filled.Health, Filled.MaxHealth);
	TestEqual(TEXT("none saved: MANA IS FULL AND NOT ABOVE ITS MAXIMUM"), Filled.Mana, Filled.MaxMana);
	TestEqual(TEXT("none saved: the shield is full"), Filled.Shield, Filled.MaxShield);
	return true;
}

// ---------------------------------------------------------------------------
// Deleting a character, select-screen step 5
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** Every save name the save system holds now, as `FCataclysmSaveLoad::DeleteCharacter` lists them. */
	TArray<FString> EverySaveName()
	{
		TArray<FString> Names;
		if (ISaveGameSystem* System = IPlatformFeaturesModule::Get().GetSaveGameSystem())
		{
			System->GetSaveGameNames(Names, UserIndex);
		}
		return Names;
	}

	/** A row as the list gives it, for `SlotsToDelete`, which reads only these fields. */
	FCataclysmCharacterSummary ADeleteRow(const FGuid& Id, bool bReadable, const FGuid& RunId)
	{
		FCataclysmCharacterSummary Row;
		Row.SlotName = UCataclysmSavePartition::CharacterSlotName(Id);
		Row.CharacterId = Id;
		Row.bReadable = bReadable;
		Row.RunId = RunId;
		Row.bInARun = RunId.IsValid();
		return Row;
	}
}

/**
 * Exactly which slots deleting a character removes, from a list of names, without touching a file: its character slot;
 * its run's slot, unless another row names the same run; and the migration backups of those two, the whole slot name, the
 * infix and digits only, so a near miss such as `..._BackupOfVersion2x` stays. An unreadable record gives its character
 * slot only, its backups kept (Q2); a slot not on disk gives nothing. Issue #753, select-screen step 5, ruled 2026-11-01.
 * Prints "DELETE SLOTS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSlotsToDeleteTest,
	"Cataclysm.SaveLoad.ADeleteNamesExactlyTheSlotsItRemoves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadSlotsToDeleteTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FGuid A = AListFixture(0x21);
	const FGuid RunA = AListFixture(0x22);
	const FGuid B = AListFixture(0x23);
	const FGuid RunB = AListFixture(0x24);
	const FGuid Missing = AListFixture(0x25);
	const FString CA = UCataclysmSavePartition::CharacterSlotName(A);
	const FString RA = UCataclysmSavePartition::RunSlotName(RunA);
	const FString CB = UCataclysmSavePartition::CharacterSlotName(B);
	const FString RB = UCataclysmSavePartition::RunSlotName(RunB);
	const FString Infix = FCataclysmSaveStorage::BackupInfix;
	const TArray<FString> Names = {CA, RA, CA + Infix + TEXT("3"), CA + Infix + TEXT("2x"), RA + Infix + TEXT("1"),
								   CB, RB, CB + Infix + TEXT("1"), TEXT("Account_Fixture"), TEXT("Unrelated_Fixture")};

	const FCataclysmCharacterSummary RowA = ADeleteRow(A, true, RunA);
	const FCataclysmCharacterSummary RowB = ADeleteRow(B, true, FGuid());
	const FCataclysmCharacterSummary RowAShared = ADeleteRow(B, true, RunA);
	const FString Ordinary = FString::Join(FCataclysmSaveLoad::SlotsToDelete(RowA, Names, {RowB}), TEXT(" | "));
	const FString NoRun = FString::Join(FCataclysmSaveLoad::SlotsToDelete(RowB, Names, {RowA}), TEXT(" | "));
	const FString Shared = FString::Join(FCataclysmSaveLoad::SlotsToDelete(RowA, Names, {RowAShared}), TEXT(" | "));
	const FString Unreadable = FString::Join(FCataclysmSaveLoad::SlotsToDelete(ADeleteRow(A, false, FGuid()), Names, {}),
											 TEXT(" | "));
	const FString NotOnDisk = FString::Join(FCataclysmSaveLoad::SlotsToDelete(ADeleteRow(Missing, true, FGuid()), Names, {}),
											TEXT(" | "));
	AddInfo(FString::Printf(TEXT("DELETE SLOTS: ordinary [%s]; no run [%s]; a run another names [%s]; unreadable [%s]; "
								 "not on disk [%s]"),
							*Ordinary, *NoRun, *Shared, *Unreadable, *NotOnDisk));

	TestEqual(TEXT("a character in a run: its slot, its run's, and both slots' backups, the near miss kept"), Ordinary,
			  FString::Join(TArray<FString>{CA, RA, CA + Infix + TEXT("3"), RA + Infix + TEXT("1")}, TEXT(" | ")));
	TestEqual(TEXT("a character in no run: its slot and its backup"), NoRun,
			  FString::Join(TArray<FString>{CB, CB + Infix + TEXT("1")}, TEXT(" | ")));
	TestEqual(TEXT("a run another character names stays, with its backup"), Shared,
			  FString::Join(TArray<FString>{CA, CA + Infix + TEXT("3")}, TEXT(" | ")));
	TestEqual(TEXT("an unreadable record: its slot only, its backups kept"), Unreadable, CA);
	TestEqual(TEXT("a slot not on disk: nothing"), NotOnDisk, FString());
	return true;
}

/**
 * Deleting a character removes exactly the slots `SlotsToDelete` names, ON DISK, and nothing else: two characters, each
 * with a run and a backup, a near-miss backup name, and two unrelated slots; every save name is taken before and after,
 * and the difference is exactly the four predicted. The row is read by the select screen's listing, so the run it names is
 * the listing's. Control: the prediction is not empty. Every slot written is deleted on exit. Issue #753, select-screen
 * step 5, ruled 2026-11-01. Prints "DELETE ON DISK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDeleteOnDiskTest,
	"Cataclysm.SaveLoad.ADeleteRemovesItsCharactersSlotsAndNothingElse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDeleteOnDiskTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FGuid A = AListFixture(0x26);
	const FGuid RunA = AListFixture(0x27);
	const FGuid B = AListFixture(0x28);
	const FGuid RunB = AListFixture(0x29);
	const FString Infix = FCataclysmSaveStorage::BackupInfix;
	const FString CA = UCataclysmSavePartition::CharacterSlotName(A);
	const FString RA = UCataclysmSavePartition::RunSlotName(RunA);
	const FString CB = UCataclysmSavePartition::CharacterSlotName(B);
	const FString RB = UCataclysmSavePartition::RunSlotName(RunB);
	const FString AccountFixture = TEXT("Account_DeleteFixture_5E1EC7ED");
	const FString UnrelatedFixture = TEXT("DeleteFixture_5E1EC7ED_Unrelated");
	const TArray<FString> Slots = {CA, RA, CA + Infix + TEXT("3"), CA + Infix + TEXT("2x"), RA + Infix + TEXT("1"),
								   CB, RB, CB + Infix + TEXT("1"), AccountFixture, UnrelatedFixture};
	auto DeleteAll = [&Slots]()
	{
		for (const FString& Slot : Slots)
		{
			Delete(Slot);
		}
	};
	DeleteAll();
	ON_SCOPE_EXIT { DeleteAll(); };

	FCataclysmCharacterPartition SoloSelfFound;
	SoloSelfFound.bSoloSelfFound = true;
	FString Error;
	auto WriteARun = [this, &Error](const FGuid& RunId)
	{
		UCataclysmRunSave* Run = NewObject<UCataclysmRunSave>();
		Run->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
		Run->RunId = RunId;
		Run->Day = 4;
		return TestTrue(TEXT("set-up: a run was written"),
						FCataclysmSaveStorage::WriteToSlot(Run, UCataclysmSavePartition::RunSlotName(RunId), UserIndex, Error));
	};
	if (!WriteACharacter(*this, A, TEXT("Fixture Deleted"), 7, SoloSelfFound, FName(TEXT("Sword")), RunA,
						 TEXT("2026-11-01T10:00:00.000Z"))
		|| !WriteARun(RunA) || !WriteText(*this, CA + Infix + TEXT("3"), TEXT("a backup"))
		|| !WriteText(*this, CA + Infix + TEXT("2x"), TEXT("a near miss")) || !WriteText(*this, RA + Infix + TEXT("1"), TEXT("a backup"))
		|| !WriteACharacter(*this, B, TEXT("Fixture Kept"), 3, FCataclysmCharacterPartition(), FName(TEXT("Staff")), RunB,
							TEXT("2026-11-01T09:00:00.000Z"))
		|| !WriteARun(RunB) || !WriteText(*this, CB + Infix + TEXT("1"), TEXT("a backup"))
		|| !WriteText(*this, AccountFixture, TEXT("not deleted")) || !WriteText(*this, UnrelatedFixture, TEXT("not deleted")))
	{
		return false;
	}

	// WHERE THE SAVES ARE, printed and checked: this project's own Saved/SaveGames, the engine's generic save system's
	// folder (`FGenericSaveGameSystem::GetSaveGamePath`), and not a folder another checkout or a game shares (ruled).
	const FString SaveFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames"));
	const FString ProjectFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	const bool bFixtureThere = IFileManager::Get().FileSize(*((SaveFolder / CA) + TEXT(".sav"))) > 0;
	AddInfo(FString::Printf(TEXT("DELETE ON DISK: the saves are in %s; the project is %s; the fixture's file %s there"),
							*SaveFolder, *ProjectFolder, bFixtureThere ? TEXT("is") : TEXT("IS NOT")));
	if (!TestTrue(TEXT("set-up: the saves are in this project's own folder, the fixture's file among them"),
				  SaveFolder.StartsWith(ProjectFolder) && bFixtureThere))
	{
		return false;
	}

	const TArray<FCataclysmCharacterSummary> Rows = FCataclysmSaveLoad::SavedCharacters(UserIndex);
	int32 Count = 0;
	const int32 At = RowOf(Rows, A, Count);
	if (!TestTrue(TEXT("set-up: the character to delete is listed once"), At != INDEX_NONE && Count == 1))
	{
		return false;
	}
	TArray<FCataclysmCharacterSummary> Others = Rows;
	Others.RemoveAt(At);
	const TArray<FString> Before = EverySaveName();
	const TArray<FString> Predicted = FCataclysmSaveLoad::SlotsToDelete(Rows[At], Before, Others);
	TArray<FString> Deleted;
	FString Why;
	const bool bDeleted = FCataclysmSaveLoad::DeleteCharacter(Rows[At], Others, UserIndex, nullptr, Deleted, Why);
	const TArray<FString> After = EverySaveName();

	// WHAT SHOULD GO, WRITTEN OUT BY HAND, so "nothing else" is not measured against the function being tested.
	TArray<FString> Expected = {CA, RA, CA + Infix + TEXT("3"), RA + Infix + TEXT("1")};
	Expected.Sort();
	TArray<FString> Gone;
	TArray<FString> LostOthers;
	for (const FString& Name : Before)
	{
		if (!After.Contains(Name))
		{
			Gone.Add(Name);
			if (!Expected.Contains(Name))
			{
				LostOthers.Add(Name);
			}
		}
	}
	Gone.Sort();
	TArray<FString> PredictedSorted = Predicted;
	PredictedSorted.Sort();
	AddInfo(FString::Printf(TEXT("DELETE ON DISK: %s (%s); %d names before, %d after; gone [%s]; gone and not expected [%s]; "
								 "the near miss %s, the other character %s"),
							bDeleted ? TEXT("deleted") : TEXT("REFUSED"), *Why, Before.Num(), After.Num(),
							*FString::Join(Gone, TEXT(" | ")), *FString::Join(LostOthers, TEXT(" | ")),
							After.Contains(CA + Infix + TEXT("2x")) ? TEXT("kept") : TEXT("GONE"),
							After.Contains(CB) && After.Contains(RB) ? TEXT("kept") : TEXT("GONE")));

	TestFalse(TEXT("CONTROL: the prediction is not empty"), Predicted.IsEmpty());
	TestTrue(TEXT("the character was deleted"), bDeleted);
	TestEqual(TEXT("the prediction is its slot, its run's and the two backups"),
			  FString::Join(PredictedSorted, TEXT(" | ")), FString::Join(Expected, TEXT(" | ")));
	TestEqual(TEXT("exactly those slots are gone"), FString::Join(Gone, TEXT(" | ")), FString::Join(Expected, TEXT(" | ")));
	TestTrue(TEXT("and nothing else: no other save is gone"), LostOthers.IsEmpty());
	TestEqual(TEXT("the delete reports what it removed"), Deleted.Num(), Predicted.Num());
	return true;
}

/**
 * A character is deleted only outside a run: in a world whose save writer is writing, the delete is refused and its slot
 * stays; the same delete with no such world removes it. Issue #753, select-screen step 5, ruled 2026-11-01. Prints
 * "DELETE IN A RUN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDeleteInARunTest,
	"Cataclysm.SaveLoad.ADeleteIsRefusedWhileARunIsBeingSaved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDeleteInARunTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FGuid Id = AListFixture(0x2A);
	const FString Slot = UCataclysmSavePartition::CharacterSlotName(Id);
	Delete(Slot);
	ON_SCOPE_EXIT { Delete(Slot); };
	if (!WriteACharacter(*this, Id, TEXT("Fixture In A Run"), 2, FCataclysmCharacterPartition(), NAME_None, FGuid(),
						 TEXT("2026-11-01T08:00:00.000Z")))
	{
		return false;
	}
	FCataclysmCharacterSummary Row = ADeleteRow(Id, true, FGuid());

	bool bInARun = true;
	TArray<FString> DeletedInARun;
	FString WhyInARun;
	bool bWriting = false;
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FString SceneRun = Scene.Writer->RunSlotName();
		const FString SceneCharacter = Scene.Writer->CharacterSlotName();
		ON_SCOPE_EXIT { Delete(SceneRun); Delete(SceneCharacter); };
		bWriting = Scene.Writer->IsWriting();
		bInARun = FCataclysmSaveLoad::DeleteCharacter(Row, {}, UserIndex, Scene.World, DeletedInARun, WhyInARun);
	}
	const bool bStayed = UGameplayStatics::DoesSaveGameExist(Slot, UserIndex);
	TArray<FString> DeletedOutside;
	FString WhyOutside;
	const bool bOutside = FCataclysmSaveLoad::DeleteCharacter(Row, {}, UserIndex, nullptr, DeletedOutside, WhyOutside);
	const bool bGone = !UGameplayStatics::DoesSaveGameExist(Slot, UserIndex);
	AddInfo(FString::Printf(TEXT("DELETE IN A RUN: the writer %s; in the run %s (%s), the slot %s; outside %s, the slot %s"),
							bWriting ? TEXT("writing") : TEXT("NOT WRITING"), bInARun ? TEXT("DELETED") : TEXT("refused"),
							*WhyInARun, bStayed ? TEXT("stayed") : TEXT("WENT"), bOutside ? TEXT("deleted") : TEXT("REFUSED"),
							bGone ? TEXT("gone") : TEXT("STAYED")));

	TestTrue(TEXT("set-up: the world's writer is writing a run"), bWriting);
	TestFalse(TEXT("a delete while a run is being saved is refused"), bInARun);
	TestTrue(TEXT("and deletes nothing"), DeletedInARun.IsEmpty() && bStayed);
	TestTrue(TEXT("CONTROL: the same delete outside a run removes it"), bOutside && bGone);
	return true;
}

// ---------------------------------------------------------------------------
// The character's difficulty tier, issue #1472
// ---------------------------------------------------------------------------

/**
 * A character's difficulty tier is written by the save, comes back with a load, and a level the character is continued
 * into is fought at its run's tier: the game mode, made fresh for the level, takes the tier of the run the game instance
 * holds, as the arrival's load leaves it. Issue #1472, ruled 2026-11-01. Prints "TIER SAVED".
 *
 * THE CONTROLS: the loading character is at tier 1 before the load, and the fresh game mode is at its default, 1, before
 * the arrival, so a 3 after either was put there.
 *
 * THE TIER IS READ WITH `DifficultyTierFor(Mode)`, NOT `DifficultyTierIn`. A world built by an automation test has no
 * authority game mode and cannot be given one (`CataclysmDifficultyTierTests.cpp` says why), so `DifficultyTierIn` finds
 * no mode here and answers 1 whatever the mode holds: window w131 measured exactly that, "DifficultyTierIn 1" beside a
 * mode at 3. The world lookup is the one line no automation test reaches, here as there.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadTierTest,
	"Cataclysm.SaveLoad.ACharactersTierComesBackAndItsLevelIsFoughtAtIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadTierTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	int32 Written = -1;
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(TEXT("Sandbox")), 1);
		Scene.State->SetDifficultyTier(3);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten9; // Issue #2928: the Cataclysms this run faces are named.
		if (!TestNotNull(TEXT("set-up: an empire run was begun at tier 3"),
						 Scene.Instance->BeginEmpireRun(7, ECataclysmSurgeMode::Static, 0, 3)))
		{
			return false;
		}
		Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		const UCataclysmCharacterSave* Record = Read<UCataclysmCharacterSave>(Saved.CharacterSlot());
		if (!TestNotNull(TEXT("set-up: the character record was written"), Record))
		{
			return false;
		}
		Written = Record->DifficultyTier;
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode for the level"), Mode))
	{
		return false;
	}

	// THE ARRIVAL, as Continue on the select screen leads to it: the character pending, its level beginning.
	const int32 TierBefore = Scene.State->GetDifficultyTier();
	const int32 ModeBefore = Mode->DifficultyTier;
	Scene.Instance->PendingCharacterId = Saved.CharacterId;
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const int32 TierAfter = Scene.State->GetDifficultyTier();
	const int32 RunTier = Scene.Instance->EmpireRun ? Scene.Instance->EmpireRun->DifficultyTier : -1;
	const int32 ModeAfter = Mode->DifficultyTier;
	const int32 TierRead = ACataclysmGameMode::DifficultyTierFor(Mode); // The rule, read from the level's mode.
	AddInfo(FString::Printf(TEXT("TIER SAVED: written %d; the character %d before the load, %d after; outcome %d; the run "
								 "%d; the level's game mode %d before the arrival, %d after; DifficultyTierFor %d"),
							Written, TierBefore, TierAfter, static_cast<int32>(Outcome), RunTier, ModeBefore, ModeAfter,
							TierRead));

	TestEqual(TEXT("the save wrote the character's tier"), Written, 3);
	TestEqual(TEXT("CONTROL: the loading character was at tier 1 before the load"), TierBefore, 1);
	TestEqual(TEXT("set-up: the arrival loaded the character"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded));
	TestEqual(TEXT("the load put the character's tier back"), TierAfter, 3);
	TestEqual(TEXT("and its run's"), RunTier, 3);
	TestEqual(TEXT("CONTROL: the level's game mode was at its default before the arrival"), ModeBefore, 1);
	TestEqual(TEXT("the level is fought at the run's tier"), ModeAfter, 3);
	TestEqual(TEXT("and the tier rule reads it from that game mode"), TierRead, 3);
	return true;
}

/**
 * A new character's run begins at the character's tier, and its level is fought at it; a won run raises the tier by one
 * and holds it at the highest; and a death's write leaves it as it was. Issue #1472, ruled 2026-11-01.
 *
 * THE TIER IS SET TO 4 BEFORE THE CREATION, though a new character is made at 1, so that a run begun at the default
 * cannot pass for one begun at the character's. The raise has no caller in play yet (#1324); this is one of its callers.
 * Prints "TIER RUN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadTierRunTest,
	"Cataclysm.SaveLoad.ARunBeginsAtTheCharactersTierAndOnlyAWinRaisesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadTierRunTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}

	Scene.State->SetDifficultyTier(4);
	FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
	Creation.bPending = true;
	Creation.Name = TEXT("Tier Four");
	Creation.WeaponType = FName(TEXT("Greatsword"));
	Creation.DamageType = FName(TEXT("War"));
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const int32 RunTier = Scene.Instance->EmpireRun ? Scene.Instance->EmpireRun->DifficultyTier : -1;
	const int32 ModeTier = Mode->DifficultyTier;

	// A DEATH'S WRITE, and the tier after it.
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	const UCataclysmCharacterSave* Record = Read<UCataclysmCharacterSave>(CharacterSlot);
	const int32 AfterADeath = Scene.State->GetDifficultyTier();
	const int32 WrittenAtADeath = Record ? Record->DifficultyTier : -1;

	// A WON RUN'S RAISE, and at the highest.
	const int32 Raised = Scene.State->RaiseDifficultyTierForAWin();
	Scene.State->SetDifficultyTier(ACataclysmGameMode::HighestDifficultyTier);
	const int32 AtTheTop = Scene.State->RaiseDifficultyTierForAWin();
	AddInfo(FString::Printf(TEXT("TIER RUN: outcome %d; the run %d, the game mode %d; after a death %d, written %d; a win "
								 "raised 4 to %d; at 8 a win gives %d"),
							static_cast<int32>(Outcome), RunTier, ModeTier, AfterADeath, WrittenAtADeath, Raised, AtTheTop));

	TestEqual(TEXT("set-up: the new character was made"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created));
	TestEqual(TEXT("the run is at the character's tier"), RunTier, 4);
	TestEqual(TEXT("and its level is fought at it"), ModeTier, 4);
	TestEqual(TEXT("a death leaves the tier as it was"), AfterADeath, 4);
	TestEqual(TEXT("and its write records it"), WrittenAtADeath, 4);
	TestEqual(TEXT("a won run raises the tier by one"), Raised, 5);
	TestEqual(TEXT("and holds it at the highest"), AtTheTop, ACataclysmGameMode::HighestDifficultyTier);
	return true;
}

// ---------------------------------------------------------------------------
// A character keeps its Cataclysm draw -- issue #1324 slice 6a
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadDrawTest
{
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
}

/**
 * A new character draws its Cataclysm order seed once, when it is made; its run faces the first N of that draw, N its
 * tier; the character record keeps the seed; and a death's write leaves it as it was. `docs/Cataclysm_GDD_v2.md`,
 * Ending a Run: "The order a character adds Cataclysms in is drawn once when the character is created". Issue #1324
 * slice 6a, ruled 2026-11-02.
 *
 * TIER 4, AS `ARunBeginsAtTheCharactersTierAndOnlyAWinRaisesIt` SETS IT, so the run faces four and a list drawn from
 * anything but the character's seed agrees with its draw by chance about once in 60: the two built Cataclysms in one
 * of two orders, then two of six unbuilt ones in order, since the project owner's ruling of 2026-11-26
 * (`UCataclysmRoster::Built`; once in 30 while War was also counted as built, until the owner took it off the list the
 * same day). It was once in 1,680 while all eight were drawn alike. The seed itself is drawn from
 * the clock and is not predicted. Prints "NEW CHARACTER DRAW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadNewCharacterDrawTest,
	"Cataclysm.SaveLoad.ANewCharacterDrawsItsCataclysmSeedOnceAndItsRunFacesThatDraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadNewCharacterDrawTest::RunTest(const FString&)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: this test reads the draw itself, so it holds the named list throughout.
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmSaveLoadDrawTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}

	const bool bSeedBefore = Scene.State->HasCataclysmOrderSeed();
	Scene.State->SetDifficultyTier(4);
	FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
	Creation.bPending = true;
	Creation.Name = TEXT("Draws Once");
	Creation.WeaponType = FName(TEXT("Greatsword"));
	Creation.DamageType = FName(TEXT("War"));
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const bool bSeedAfter = Scene.State->HasCataclysmOrderSeed();
	const int32 Seed = Scene.State->GetCataclysmOrderSeed();
	const FString RunFaces = Scene.Instance->EmpireRun ? NamesOf(Scene.Instance->EmpireRun->ActiveCataclysms) : FString();
	const FString Drawn = NamesOf(UCataclysmRoster::ActiveFor(Seed, 4));

	// A DEATH'S WRITE, and the seed after it.
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	const UCataclysmCharacterSave* Record = Read<UCataclysmCharacterSave>(CharacterSlot);
	const int32 Written = Record ? Record->CataclysmOrderSeed : -1;
	const int32 AfterADeath = Scene.State->GetCataclysmOrderSeed();

	AddInfo(FString::Printf(TEXT("NEW CHARACTER DRAW: outcome %d; a seed before %s, after %s: %d; the run faces [%s], the "
								 "draw at tier 4 [%s]; written %d; after a death %d"),
							static_cast<int32>(Outcome), bSeedBefore ? TEXT("yes") : TEXT("no"),
							bSeedAfter ? TEXT("yes") : TEXT("no"), Seed, *RunFaces, *Drawn, Written, AfterADeath));

	TestEqual(TEXT("set-up: the new character was made"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created));
	TestFalse(TEXT("set-up: a character stood up for a test has drawn no seed"), bSeedBefore);
	TestTrue(TEXT("the new character drew a Cataclysm order seed"), bSeedAfter);
	TestTrue(TEXT("its run faces the first four of its draw, by name and in order"), RunFaces == Drawn);
	TestEqual(TEXT("the character record keeps the seed"), Written, Seed);
	TestEqual(TEXT("a death leaves the seed as it was"), AfterADeath, Seed);
	return true;
}

/**
 * A loaded character whose run cannot be read begins a new run against its own draw -- the first N of the seed its
 * record keeps, N its tier -- and does so again on a second load: the same Cataclysms, by name and in order, though each
 * new run's own seed comes from the clock. "The same tier means the same Cataclysms, by name and not only by count."
 * Issue #1324 slice 6a, ruled 2026-11-02.
 *
 * THE RECORD IS REWRITTEN TO SEED 7 AND TIER 3, naming no run, so the load takes the new-run path
 * (`ARunThatCannotBeReadStartsANewOneAndSaysSo`'s "no run named"). A list drawn from the clock instead agrees with seed
 * 7's by chance about once in 12 on each load, once in 144 on both: since the project owner's ruling of 2026-11-26
 * every tier 3 list is the two built Cataclysms in one of two orders and then one of six unbuilt ones
 * (`UCataclysmRoster::Built`; once in 6 while War was also counted as built, until the owner took it off the list the
 * same day). It was once in 336 while all eight were drawn alike. Prints "LOADED DRAW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadLoadedDrawTest,
	"Cataclysm.SaveLoad.ALoadedCharactersNewRunFacesItsOwnDrawEveryTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadLoadedDrawTest::RunTest(const FString&)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: this test reads the draw itself, so it holds the named list throughout.
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmSaveLoadDrawTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}
	if (!RewriteCharacter(*this, Saved, [](UCataclysmCharacterSave& Record)
		{
			Record.CurrentRunId.Invalidate();
			Record.CataclysmOrderSeed = 7;
			Record.DifficultyTier = 3;
		}))
	{
		return false;
	}

	const FString Drawn = NamesOf(UCataclysmRoster::ActiveFor(7, 3));
	TArray<FString> Faced;
	TArray<FString> Lines;
	for (int32 Load = 1; Load <= 2; ++Load)
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(FString::Printf(TEXT("load %d: set-up: the loading world was built"), Load), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																				 Saved.CharacterId);
		const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
		const FString RunFaces = Run ? NamesOf(Run->ActiveCataclysms) : FString();
		Faced.Add(RunFaces);
		Lines.Add(FString::Printf(TEXT("load %d: %s, tier %d, the character's seed %d, the run faces [%s]"), Load,
								  FCataclysmSaveLoad::Describe(Report.Outcome), Run ? Run->DifficultyTier : -1,
								  Scene.State->GetCataclysmOrderSeed(), *RunFaces));

		TestEqual(FString::Printf(TEXT("load %d: set-up: a new run was begun"), Load), static_cast<int32>(Report.Outcome),
				  static_cast<int32>(ECataclysmLoadOutcome::LoadedWithANewRun));
		TestEqual(FString::Printf(TEXT("load %d: the loaded character holds the seed its record keeps"), Load),
				  Scene.State->GetCataclysmOrderSeed(), 7);
		TestTrue(FString::Printf(TEXT("load %d: the new run faces the character's draw, by name and in order"), Load),
				 RunFaces == Drawn);
	}

	AddInfo(FString::Printf(TEXT("LOADED DRAW: seed 7's draw at tier 3 [%s]; %s"), *Drawn,
							*FString::Join(Lines, TEXT("; "))));

	TestTrue(TEXT("the second load's run faces the same Cataclysms as the first's, by name and in order"),
			 Faced.Num() == 2 && Faced[0] == Faced[1]);
	return true;
}

// ---------------------------------------------------------------------------
// The first surge at run start, issue #2733.
//
// "A Surge is triggered at run start" and "The first Surge, at run start, brings 24 dungeons" (`docs/Cataclysm_GDD_v2.md`,
// the Surge section). Every run the game begins comes through `UCataclysmGameInstance::BeginACharactersEmpireRun`, which
// fires it on day 0 (`UCataclysmEmpireRun::FireOpeningSurge`); a run restored from a save does not, and keeps the dungeons
// it was saved with. THE GROUP IS `Cataclysm.FirstSurge.`, WITH THE TRAILING DOT, all three of its tests here; the empire
// layer's own test of `FireOpeningSurge` is `Cataclysm.EmpireRun.TheOpeningSurgeFiresOnDayZeroOnceWithTheWaveDayOneWould
// HaveBrought`.
// ---------------------------------------------------------------------------

namespace CataclysmFirstSurgeTest
{
	/** How many of a dungeon's modifiers fill its slots: all of them but the Corrupted Stalker, which comes outside. */
	int32 SlotModifiersOf(const FCataclysmDungeon& Dungeon)
	{
		const FName Stalker = UCataclysmDungeonModifierRules::CorruptedStalkerKey();
		int32 Count = 0;
		for (const FName& Key : Dungeon.Modifiers)
		{
			Count += Key != Stalker ? 1 : 0;
		}
		return Count;
	}

	/**
	 * Holds every dungeon standing on the run to what its opening wave lands: an ordinary or Quest dungeon (the only
	 * kinds a wave makes), sent by one of the run's Cataclysms, on a city of the map, a floor or more deep, a timer
	 * rolled and still full, arrived on day 0, and carrying the modifiers its tier and sub-type give
	 * (`UCataclysmDungeonModifierRules::CountFor`), the Corrupted Stalker aside. Answers one line describing them.
	 */
	FString CheckTheOpeningWave(FAutomationTestBase& Test, const UCataclysmEmpireRun& Run, const FString& Which)
	{
		TArray<FString> Parts;
		for (const FCataclysmDungeon& Dungeon : Run.Dungeons)
		{
			const FString Name = FString::Printf(TEXT("%s: dungeon %d"), *Which, Dungeon.DungeonId);
			Test.TestTrue(Name + TEXT(" is an ordinary or a Quest dungeon"),
						  Dungeon.Type == ECataclysmDungeonType::Basic || Dungeon.Type == ECataclysmDungeonType::Quest);
			Test.TestTrue(Name + TEXT(" was sent by one of the run's Cataclysms"),
						  Run.ActiveCataclysms.Contains(Dungeon.Cataclysm));
			Test.TestNotNull(*(Name + TEXT(" stands on a city of the map")), Run.Map->Find(Dungeon.CityId));
			Test.TestTrue(Name + TEXT(" is a floor or more deep"), Dungeon.Floors >= 1);
			Test.TestTrue(Name + TEXT(" rolled a timer"), Dungeon.ResolveDays > 0.0f);
			Test.TestEqual(Name + TEXT("'s timer is still full"), Run.Clock->DaysUntilResolveFor(Dungeon.DungeonId),
						   Dungeon.ResolveDays, 0.0001f);
			Test.TestEqual(Name + TEXT(" arrived on day 0"), Dungeon.SpawnedDay, 0);
			Test.TestEqual(Name + TEXT(" carries its tier's modifiers for its sub-type"), SlotModifiersOf(Dungeon),
						   UCataclysmDungeonModifierRules::CountFor(Run.DifficultyTier, Dungeon.SubType));
			const FString SubType = UCataclysmSurgeScheduler::SubTypeName(Dungeon.SubType);
			Parts.Add(FString::Printf(TEXT("%d %s%s%s %d floors %d modifiers"), Dungeon.DungeonId,
									  *UCataclysmSurgeScheduler::KindName(Dungeon.Type),
									  SubType.IsEmpty() ? TEXT("") : TEXT("/"), *SubType, Dungeon.Floors,
									  Dungeon.Modifiers.Num()));
		}
		return FString::Join(Parts, TEXT("; "));
	}
}

/**
 * Every door into a new run stands its opening wave on day 0: `BeginEmpireRun` (the console commands'),
 * `GetOrBeginEmpireRun` on an instance holding none, and `BeginACharactersEmpireRun` at tier 3, whose dungeons carry three
 * modifiers each (six on a Sacrificial one). A Heretic run's is trunc(12 x 1.25) = 15. Asking the run again fires
 * nothing. CONTROL: the modifier table loaded, so the modifier counts are not met by an empty pool. Prints "DOORS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstSurgeDoorsTest,
	"Cataclysm.FirstSurge.EveryDoorIntoANewRunStandsTheOpeningWaveOnDayZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstSurgeDoorsTest::RunTest(const FString&)
{
	using namespace CataclysmFirstSurgeTest;

	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten10; // Issue #2928: the Cataclysms this run faces are named.
	const UCataclysmEmpireRun* Console = Instance->BeginEmpireRun(/* Seed */ 7, ECataclysmSurgeMode::Static, 0, 1);
	if (!TestNotNull(TEXT("set-up: a console run was begun"), Console)
		|| !TestTrue(TEXT("CONTROL: the modifier table loaded into the run"), Console->ModifierPool.Num() > 0))
	{
		return false;
	}
	const FString ConsoleWave = CheckTheOpeningWave(*this, *Console, TEXT("console"));

	UCataclysmGameInstance* Empty = NewObject<UCataclysmGameInstance>();
	const UCataclysmEmpireRun* Asked = Empty->GetOrBeginEmpireRun();

	UCataclysmGameInstance* ForACharacter = NewObject<UCataclysmGameInstance>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten11; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* Character = ForACharacter->BeginACharactersEmpireRun(/* Seed */ 11, /* CataclysmOrderSeed */ 5,
																			  ECataclysmSurgeMode::Static, 0, /* Tier */ 3);
	if (!TestNotNull(TEXT("set-up: a run was begun on an empty instance"), Asked)
		|| !TestNotNull(TEXT("set-up: a character's run was begun"), Character))
	{
		return false;
	}
	const FString CharacterWave = CheckTheOpeningWave(*this, *Character, TEXT("a character's at tier 3"));

	UCataclysmGameInstance* ForHeretic = NewObject<UCataclysmGameInstance>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten12; // Issue #2928: the Cataclysms this run faces are named.
	const UCataclysmEmpireRun* Heretic = ForHeretic->BeginEmpireRun(/* Seed */ 1, ECataclysmSurgeMode::Accelerating,
																	/* Heretic */ 2, 1);

	const FCataclysmDayReport Again = Character->FireOpeningSurge();

	AddInfo(FString::Printf(TEXT("DOORS: console day %d, %d standing [%s]; an empty instance's day %d, %d standing; a "
								 "character's at tier %d day %d, %d standing [%s]; Heretic %d standing; asked again: "
								 "surged %s, %d standing"),
							Console->Day(), Console->DungeonCount(), *ConsoleWave, Asked->Day(), Asked->DungeonCount(),
							Character->DifficultyTier, Character->Day(), Character->DungeonCount(), *CharacterWave,
							Heretic ? Heretic->DungeonCount() : -1, Again.bSurged ? TEXT("YES") : TEXT("no"),
							Character->DungeonCount()));

	TestEqual(TEXT("the console's run is on day 0"), Console->Day(), 0);
	TestEqual(TEXT("with its opening wave of twenty-four standing"), Console->DungeonCount(), 24);
	TestEqual(TEXT("an empty instance's run is on day 0"), Asked->Day(), 0);
	TestEqual(TEXT("with twenty-four standing"), Asked->DungeonCount(), 24);
	TestEqual(TEXT("a character's run is at tier 3"), Character->DifficultyTier, 3);
	TestEqual(TEXT("on day 0"), Character->Day(), 0);
	TestEqual(TEXT("with twenty-four standing"), Character->DungeonCount(), 24);
	TestEqual(TEXT("one surge has fired in it"), Character->Surges->SurgesFired, 1);
	TestEqual(TEXT("a Heretic run opens with thirty standing"), Heretic ? Heretic->DungeonCount() : -1, 30);
	TestFalse(TEXT("asking the run again fires nothing"), Again.bSurged);
	TestEqual(TEXT("so twenty-four still stand"), Character->DungeonCount(), 24);
	return true;
}

/**
 * A new character, made as the new-character screen's Start makes one (`ACataclysmGameMode::LoadThePendingCharacter`),
 * begins a run that stands its opening wave on day 0, every dungeon as the wave lands it; and the run record written at
 * once (`CharacterCreated`) holds the same twenty-four, on day 0, with one surge fired. Prints "NEW CHARACTER OPENING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstSurgeNewCharacterTest,
	"Cataclysm.FirstSurge.ANewCharactersRunStandsTheOpeningWaveOnDayZeroAndItsRecordHoldsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstSurgeNewCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmFirstSurgeTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}

	FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
	Creation.bPending = true;
	Creation.Name = TEXT("Opens On Day Zero");
	Creation.WeaponType = FName(TEXT("Greatsword"));
	Creation.DamageType = FName(TEXT("War"));
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
	if (!TestEqual(TEXT("set-up: the new character was made"), static_cast<int32>(Outcome),
				   static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created))
		|| !TestNotNull(TEXT("set-up: and its run begun"), Run)
		|| !TestTrue(TEXT("CONTROL: the modifier table loaded into the run"), Run->ModifierPool.Num() > 0))
	{
		return false;
	}
	const FString Wave = CheckTheOpeningWave(*this, *Run, TEXT("the new character's run"));

	// THE RUN RECORD, WRITTEN AT ONCE, ASYNCHRONOUSLY: waited for, then read.
	const bool bWritten = WaitForSlot(RunSlot);
	const UCataclysmRunSave* Record = bWritten ? Read<UCataclysmRunSave>(RunSlot) : nullptr;
	TArray<int32> LiveIds;
	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		LiveIds.Add(Dungeon.DungeonId);
	}
	TArray<int32> RecordIds;
	if (Record)
	{
		for (const FCataclysmDungeon& Dungeon : Record->Dungeons)
		{
			RecordIds.Add(Dungeon.DungeonId);
		}
	}

	AddInfo(FString::Printf(TEXT("NEW CHARACTER OPENING: outcome %d; the run on day %d at tier %d, %d standing, %d fired "
								 "[%s]; the record %s: day %d, %d dungeons, %d fired, next due %.1f"),
							static_cast<int32>(Outcome), Run->Day(), Run->DifficultyTier, Run->DungeonCount(),
							Run->Surges->SurgesFired, *Wave, Record ? TEXT("read") : TEXT("NOT READ"),
							Record ? Record->Day : -1, Record ? Record->Dungeons.Num() : -1,
							Record ? Record->SurgesFired : -1, Record ? Record->NextSurgeDay : -1.0f));

	TestEqual(TEXT("the new character's run is on day 0"), Run->Day(), 0);
	TestEqual(TEXT("with its opening wave of twenty-four standing"), Run->DungeonCount(), 24);
	TestEqual(TEXT("from one surge"), Run->Surges->SurgesFired, 1);
	if (!TestNotNull(TEXT("its run record was written at once"), Record))
	{
		return true;
	}
	TestEqual(TEXT("the record is on day 0"), Record->Day, 0);
	TestEqual(TEXT("holding the twenty-four, by number"), RecordIds, LiveIds);
	TestEqual(TEXT("and one surge fired"), Record->SurgesFired, 1);
	TestEqual(TEXT("with the next due on day 90"), Record->NextSurgeDay, UCataclysmSurgeScheduler::IntervalDays, 0.001f);
	return true;
}

/**
 * A run saved on day 0 -- a new character's, written at its creation -- comes back with a Continue
 * (`PendingCharacterId`, then `LoadThePendingCharacter`) holding the same twenty-four dungeons, on the same cities, as deep,
 * with the same modifiers and timers, on day 0 with one surge fired: the load restores and does not begin, so no second
 * wave lands. Asking the loaded run for its opening surge fires nothing, and neither does its first day. Prints
 * "LOADED OPENING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstSurgeLoadedTest,
	"Cataclysm.FirstSurge.ARunSavedOnDayZeroLoadsWithTheSameDungeonsAndNoSecondSurge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFirstSurgeLoadedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	// THE SAVING WORLD: a new character made, its records written, its run's dungeons kept to compare.
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	// THE SAVING WORLD'S OWN SLOTS, BY NAME, deleted too: the same two as `Saved`'s when the set-up holds, and still
	// deleted when it does not, so a failed set-up leaves no save behind.
	FString SavingRunSlot;
	FString SavingCharacterSlot;
	ON_SCOPE_EXIT { Delete(SavingRunSlot); Delete(SavingCharacterSlot); };
	TArray<FCataclysmDungeon> SavedDungeons;
	TArray<float> SavedTimers;
	{
		FLoadScene Saving = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Saving.IsUsable()))
		{
			if (Saving.World)
			{
				Saving.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Saving.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		SavingRunSlot = Saving.Writer->RunSlotName();
		SavingCharacterSlot = Saving.Writer->CharacterSlotName();
		Saved.CharacterId = Saving.Writer->HoldsTheCharacter();
		ACataclysmGameMode* Mode = AGameModeIn(Saving);
		if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
		{
			return false;
		}
		FCataclysmPendingCreation& Creation = Saving.Instance->PendingCreation;
		Creation.bPending = true;
		Creation.Name = TEXT("Saved On Day Zero");
		Creation.WeaponType = FName(TEXT("Greatsword"));
		Creation.DamageType = FName(TEXT("War"));
		const ACataclysmGameMode::EPendingLoad Made = Mode->LoadThePendingCharacter();
		const UCataclysmEmpireRun* Run = Saving.Instance->EmpireRun.Get();
		if (!TestEqual(TEXT("set-up: the new character was made"), static_cast<int32>(Made),
					   static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created))
			|| !TestNotNull(TEXT("set-up: and its run begun"), Run)
			|| !TestEqual(TEXT("set-up: with twenty-four standing on day 0"), Run->DungeonCount(), 24)
			|| !TestTrue(TEXT("set-up: the character record was written"), WaitForSlot(Saving.Writer->CharacterSlotName()))
			|| !TestTrue(TEXT("set-up: and the run record"), WaitForSlot(Saving.Writer->RunSlotName())))
		{
			return false;
		}
		const UCataclysmCharacterSave* Character = Read<UCataclysmCharacterSave>(Saving.Writer->CharacterSlotName());
		if (!TestNotNull(TEXT("set-up: the character record reads"), Character))
		{
			return false;
		}
		Saved.RunId = Character->CurrentRunId;
		if (!TestEqual(TEXT("set-up: the character record names the run that was written"), Saved.RunSlot(),
					   Saving.Writer->RunSlotName()))
		{
			return false;
		}
		SavedDungeons = Run->Dungeons;
		for (const FCataclysmDungeon& Dungeon : SavedDungeons)
		{
			SavedTimers.Add(Run->Clock->DaysUntilResolveFor(Dungeon.DungeonId));
		}
	}

	// THE LOADING WORLD, AS A CONTINUE LOADS IT.
	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString FreshRun = Scene.Writer->RunSlotName();
	const FString FreshCharacter = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };
	ACataclysmGameMode* Mode = AGameModeIn(Scene);
	if (!TestNotNull(TEXT("set-up: a game mode"), Mode))
	{
		return false;
	}
	Scene.Instance->PendingCharacterId = Saved.CharacterId;
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
	if (!TestEqual(TEXT("set-up: the saved character was loaded"), static_cast<int32>(Outcome),
				   static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded))
		|| !TestNotNull(TEXT("set-up: with a run"), Run))
	{
		return false;
	}
	// WHAT CAME BACK, READ BEFORE ANYTHING IS ASKED OF IT OR ANY DAY PASSES -- the dungeons too, copied whole. UNTIL
	// ISSUE #2733 SLICE 2 THE DUNGEONS WERE READ AFTER THE FIRST DAY BELOW, and a Hollow lost a floor a day
	// (until 2026-12-23), so the test failed whenever the new character's run, seeded from the clock, drew a
	// Hollow into its opening wave: window capital-w1, 2026-11-17, "dungeon 5 as deep: expected 23, was 22".
	const TArray<FCataclysmDungeon> LoadedDungeons = Run->Dungeons;
	const int32 LoadedDay = Run->Day();
	const int32 LoadedStanding = Run->DungeonCount();
	const int32 LoadedFired = Run->Surges->SurgesFired;
	const int32 LoadedNextId = Run->NextDungeonId;
	const float LoadedNextSurge = Run->Surges->NextSurgeDay;
	TArray<float> LoadedTimers;
	for (const FCataclysmDungeon& Dungeon : SavedDungeons)
	{
		LoadedTimers.Add(Run->Clock->DaysUntilResolveFor(Dungeon.DungeonId));
	}
	const FCataclysmDayReport Asked = Run->FireOpeningSurge();
	const int32 AfterAsking = Run->DungeonCount();
	const FCataclysmDayReport FirstDay = Run->AdvanceDay();

	AddInfo(FString::Printf(TEXT("LOADED OPENING: outcome %d; saved %d dungeons; loaded on day %d with %d standing, %d "
								 "fired, next dungeon number %d, next surge due %.1f; asked for the opening surge: surged "
								 "%s, %d standing; day 1 surged %s"),
							static_cast<int32>(Outcome), SavedDungeons.Num(), LoadedDay, LoadedStanding, LoadedFired,
							LoadedNextId, LoadedNextSurge, Asked.bSurged ? TEXT("YES") : TEXT("no"), AfterAsking,
							FirstDay.bSurged ? TEXT("YES") : TEXT("no")));

	TestEqual(TEXT("CONTROL: twenty-four were saved"), SavedDungeons.Num(), 24);
	TestEqual(TEXT("the loaded run is on day 0"), LoadedDay, 0);
	TestEqual(TEXT("its next surge still due on day 90"), LoadedNextSurge, UCataclysmSurgeScheduler::IntervalDays,
			  0.001f);
	TestEqual(TEXT("the loaded run stands the twenty-four it was saved with"), LoadedStanding, 24);
	TestEqual(TEXT("with one surge fired, not two"), LoadedFired, 1);
	TestEqual(TEXT("and the next dungeon number after the twenty-four"), LoadedNextId, 24);
	for (int32 Index = 0; Index < SavedDungeons.Num(); ++Index)
	{
		const FCataclysmDungeon& Was = SavedDungeons[Index];
		const FCataclysmDungeon* Is = LoadedDungeons.FindByPredicate(
			[&Was](const FCataclysmDungeon& Candidate) { return Candidate.DungeonId == Was.DungeonId; });
		const FString Which = FString::Printf(TEXT("dungeon %d"), Was.DungeonId);
		if (!TestNotNull(*(Which + TEXT(" came back")), Is))
		{
			continue;
		}
		TestEqual(Which + TEXT(" on the same city"), Is->CityId, Was.CityId);
		TestTrue(Which + TEXT(" of the same kind and sub-type"), Is->Type == Was.Type && Is->SubType == Was.SubType);
		TestEqual(Which + TEXT(" as deep"), Is->Floors, Was.Floors);
		TestEqual(Which + TEXT(" with the same modifiers"), Is->Modifiers, Was.Modifiers);
		TestEqual(Which + TEXT(" arrived on day 0"), Is->SpawnedDay, 0);
	}
	// THE TIMERS AS SAVED, read on day 0 before anything moved them.
	for (int32 Index = 0; Index < SavedDungeons.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("dungeon %d's timer came back as it was saved"), SavedDungeons[Index].DungeonId),
				  LoadedTimers[Index], SavedTimers[Index], 0.0001f);
	}
	TestFalse(TEXT("asking the loaded run for its opening surge fires nothing"), Asked.bSurged);
	TestEqual(TEXT("so twenty-four still stand"), AfterAsking, 24);
	TestFalse(TEXT("and its first day does not surge"), FirstDay.bSurged);
	return true;
}

// ---------------------------------------------------------------------------
// A creature's attack damage from its parts, through a save and a load into a new world. Issue #2723.
//
// `RestoreCreatureRoles` gives a creature its souls and the void's damage back BEFORE it writes the Famished Beasts and
// Grim Totems multipliers, and until #2723 those writes rebuilt the attack damage from the creature's own figure and
// dropped what the two rules had given. THE GROUP IS `Cataclysm.RuleDamageParts.`, WITH THE TRAILING DOT; its in-play
// tests are at the end of CataclysmDungeonModifierEffectsTests.cpp. The rules' state is put on the creatures in the
// saving world through `RestoreCreatureRoles`, the route `ACreaturesHeldSoulsAndTheFedBossComeBack` takes.
// ---------------------------------------------------------------------------

namespace CataclysmSaveLoadTest
{
	/** A creature's attack damage, read off the attribute. */
	float PartsDamageOf(const ACataclysmEnemyCharacter& Creature)
	{
		const UAbilitySystemComponent* Abilities = Creature.GetAbilitySystemComponent();
		return Abilities ? Abilities->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute()) : -1.0f;
	}

	/** The standing creatures no rule raised that a save records as creatures and whose damage is their own. */
	TArray<ACataclysmEnemyCharacter*> PartsCandidates(const ACataclysmDungeonGameMode& Mode)
	{
		TArray<ACataclysmEnemyCharacter*> Out;
		for (ACataclysmEnemyCharacter* Creature : UnruledStanding(Mode))
		{
			if (!Creature->bHoldsAPlayerBuild && !Creature->IsAnIllusion() && Creature->OwnAttackDamage() > 0.0f)
			{
				Out.Add(Creature);
			}
		}
		return Out;
	}

	/** The living creature standing where `At` is, which a record put back there; null when none does. */
	ACataclysmEnemyCharacter* PartsCreatureAt(UWorld& World, const FVector& At)
	{
		ACataclysmEnemyCharacter* Found = nullptr;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			if (IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) && FVector::Dist2D(It->GetActorLocation(), At) < 1.0f)
			{
				Found = *It;
			}
		}
		return Found;
	}
}

/**
 * Souls and hunger come back from a load at their figure, given in either order: one creature given three souls then
 * made hungry (the order a load writes them in), one made hungry then given three souls. Each is its own figure x the
 * floor's multipliers x 1.3, before the save and after the load. Issue #2723. Prints "LOAD PARTS SOULS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPartsSaveSoulsHungerTest,
	"Cataclysm.RuleDamageParts.SoulsAndHungerComeBackFromALoadAtTheirFigureInEitherOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPartsSaveSoulsHungerTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	// A HUNDREDTH OF A POINT. A creature without its souls' damage is short by 30% of its figure: three souls at 10%
	// each. The figures were tens to hundreds when this was written; since issue #2749 cut tier 1's damage scale from
	// 0.20 to 0.05 these tier 1 creatures' are about 2 to 3, so the shortfall is about 0.7 -- still about seventy
	// times this tolerance.
	constexpr float Tolerance = 0.01f;
	const float Hunger = Effects::FamishedBeastsMultiplier(2);
	const float Souls = 1.0f + Effects::SoulHarvestDamagePercentPerSoul * 3.0f / 100.0f;

	return WithTheSeedPutBack(*this, [this, Tolerance, Hunger, Souls]()
	{
		FVector SoulsFirstAt = FVector::ZeroVector;
		FVector HungerFirstAt = FVector::ZeroVector;
		float SoulsFirstSaved = -1.0f;
		float HungerFirstSaved = -1.0f;
		return ARoundTripOfRows(*this, {},
			[this, &SoulsFirstAt, &HungerFirstAt, &SoulsFirstSaved, &HungerFirstSaved, Tolerance, Souls](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
			{
				const TArray<ACataclysmEnemyCharacter*> Standing = PartsCandidates(Mode);
				if (!TestTrue(TEXT("set-up: the floor has two creatures whose damage is their own"), Standing.Num() >= 2))
				{
					return false;
				}
				ACataclysmEnemyCharacter* SoulsFirst = Standing[0];
				ACataclysmEnemyCharacter* HungerFirst = Standing[1];

				// SOULS, THEN HUNGER: one record, which `RestoreCreatureRoles` writes in that order.
				FCataclysmSavedCreature Both;
				Both.SoulHarvestSouls = 3;
				Both.FamishedDropsEaten = 2;
				Mode.RestoreCreatureRoles(*SoulsFirst, Both);

				// HUNGER, THEN SOULS: two records.
				FCataclysmSavedCreature Hungry;
				Hungry.FamishedDropsEaten = 2;
				Mode.RestoreCreatureRoles(*HungerFirst, Hungry);
				FCataclysmSavedCreature Fed;
				Fed.SoulHarvestSouls = 3;
				Mode.RestoreCreatureRoles(*HungerFirst, Fed);

				SoulsFirstAt = SoulsFirst->GetActorLocation();
				HungerFirstAt = HungerFirst->GetActorLocation();
				SoulsFirstSaved = PartsDamageOf(*SoulsFirst);
				HungerFirstSaved = PartsDamageOf(*HungerFirst);
				// CHECKED HERE AND NOT A GATE, so the load is measured whatever the saving world held.
				TestEqual(TEXT("souls then hunger, before the save: own x the multipliers x the souls"), SoulsFirstSaved,
						  SoulsFirst->OwnAttackDamage() * SoulsFirst->DamageMultiplierProduct() * Souls, Tolerance);
				TestEqual(TEXT("hunger then souls, before the save: the same"), HungerFirstSaved,
						  HungerFirst->OwnAttackDamage() * HungerFirst->DamageMultiplierProduct() * Souls, Tolerance);
				return ThePlayerIsAlive(*this, Player);
			},
			[this, &SoulsFirstAt, &HungerFirstAt, &SoulsFirstSaved, &HungerFirstSaved, Tolerance, Hunger, Souls](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld& World,
				const FCataclysmLoadReport& Report)
			{
				ACataclysmEnemyCharacter* SoulsFirst = PartsCreatureAt(World, SoulsFirstAt);
				ACataclysmEnemyCharacter* HungerFirst = PartsCreatureAt(World, HungerFirstAt);
				if (!TestNotNull(TEXT("set-up: the creature given souls first stands where it stood"), SoulsFirst)
					|| !TestNotNull(TEXT("set-up: and the one made hungry first"), HungerFirst))
				{
					return;
				}

				AddInfo(FString::Printf(TEXT("LOAD PARTS SOULS: %s (%s); souls first saved %.2f, loaded %.2f (own %.2f, "
											 "multipliers %.3f); hunger first saved %.2f, loaded %.2f (own %.2f, "
											 "multipliers %.3f)"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, SoulsFirstSaved,
										PartsDamageOf(*SoulsFirst), SoulsFirst->OwnAttackDamage(),
										SoulsFirst->DamageMultiplierProduct(), HungerFirstSaved,
										PartsDamageOf(*HungerFirst), HungerFirst->OwnAttackDamage(),
										HungerFirst->DamageMultiplierProduct()));

				const TArray<ACataclysmEnemyCharacter*> Both = {SoulsFirst, HungerFirst};
				for (ACataclysmEnemyCharacter* One : Both)
				{
					const TCHAR* Which = One == SoulsFirst ? TEXT("souls first") : TEXT("hunger first");
					int32 SoulsHeld = 0;
					float HealthAdded = 0.0f;
					Mode.SoulHarvestHeldBy(One, SoulsHeld, HealthAdded);
					TestEqual(FString::Printf(TEXT("%s: it still holds three souls"), Which), SoulsHeld, 3);
					TestEqual(FString::Printf(TEXT("%s: and is still hungry"), Which),
							  One->DamageMultiplierFrom(ACataclysmEnemyCharacter::FamishedBeastsDamageSource), Hunger,
							  0.0001f);
					const float Expected = One->OwnAttackDamage() * One->DamageMultiplierProduct() * Souls;
					const float Lost = One->OwnAttackDamage() * One->DamageMultiplierProduct();
					TestEqual(FString::Printf(TEXT("%s: after the load, own x the multipliers x the souls"), Which),
							  PartsDamageOf(*One), Expected, Tolerance);
					// IN MULTIPLES OF THE TOLERANCE, SINCE ISSUE #2749, AND NOT IN RAW DAMAGE. This control exists to
					// show that the figure without the souls would fail the equality above, which compares at
					// `Tolerance`, so its gap belongs in multiples of that tolerance. It was "> 1.0f", a gap in raw
					// damage, which held while tier 1's creatures hit for tens; issue #2749 cut tier 1's damage scale
					// from 0.20 to 0.05, and in window opening-w1 the gaps were 0.67 (2.90 against 2.23) -- about 67
					// times the tolerance, under 1.0. Ruled by the coordinating session on 2026-11-19.
					TestTrue(FString::Printf(TEXT("%s: CONTROL: that and the figure without the souls' damage, %.2f "
												  "against %.2f, are told apart by more than ten times the tolerance"),
											 Which, Expected, Lost),
							 FMath::Abs(Expected - Lost) > 10.0f * Tolerance);
				}
				TestEqual(TEXT("souls first: the figure it was saved with"), PartsDamageOf(*SoulsFirst), SoulsFirstSaved,
						  Tolerance);
				TestEqual(TEXT("hunger first: the figure it was saved with"), PartsDamageOf(*HungerFirst),
						  HungerFirstSaved, Tolerance);
			});
	});
}

/**
 * Souls under a Grim Totem's cleanse, and the boss Nothing Is Forgotten fed made hungry and cleansed, come back from a
 * load at their figure: own x the multipliers x 1.3, and (own + the void's 12) x the multipliers. Issue #2723. Prints
 * "LOAD PARTS VOID".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPartsSaveCleanseVoidTest,
	"Cataclysm.RuleDamageParts.SoulsUnderACleanseAndTheVoidsBossComeBackFromALoadAtTheirFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPartsSaveCleanseVoidTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	constexpr float Tolerance = 0.01f;
	constexpr float VoidGave = 12.0f;
	const float Cleanse = 1.0f - Effects::GrimTotemsCleanseDamageLessPercent / 100.0f;
	const float Souls = 1.0f + Effects::SoulHarvestDamagePercentPerSoul * 3.0f / 100.0f;

	return WithTheSeedPutBack(*this, [this, Tolerance, VoidGave, Cleanse, Souls]()
	{
		FVector CleansedAt = FVector::ZeroVector;
		FVector BossAt = FVector::ZeroVector;
		float CleansedSaved = -1.0f;
		float BossSaved = -1.0f;
		return ARoundTripOfRows(*this, {},
			[this, &CleansedAt, &BossAt, &CleansedSaved, &BossSaved, Tolerance, VoidGave, Cleanse, Souls](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
			{
				const TArray<ACataclysmEnemyCharacter*> Standing = PartsCandidates(Mode);
				if (!TestTrue(TEXT("set-up: the floor has two creatures whose damage is their own"), Standing.Num() >= 2))
				{
					return false;
				}
				ACataclysmEnemyCharacter* Cleansed = Standing[0];
				ACataclysmEnemyCharacter* Boss = Standing[1];

				// THE VOID'S FIGURES THROUGH THE WALK, as `ACreaturesHeldSoulsAndTheFedBossComeBack` puts them there.
				FCataclysmSavedWalk Walk = Mode.WalkStateNow();
				Walk.NothingIsForgottenHealth = 400.0f;
				Walk.NothingIsForgottenDamage = 50.0f;
				Walk.NothingIsForgottenHealthGiven = 400.0f;
				Walk.NothingIsForgottenDamageGiven = VoidGave;
				Mode.RestoreWalkState(Walk);

				FCataclysmSavedCreature SoulsCleansed;
				SoulsCleansed.SoulHarvestSouls = 3;
				SoulsCleansed.GrimTotemsDamageMultiplier = Cleanse;
				Mode.RestoreCreatureRoles(*Cleansed, SoulsCleansed);

				FCataclysmSavedCreature FedBoss;
				FedBoss.bFedByNothingIsForgotten = true;
				FedBoss.FamishedDropsEaten = 2;
				FedBoss.GrimTotemsDamageMultiplier = Cleanse;
				Mode.RestoreCreatureRoles(*Boss, FedBoss);

				CleansedAt = Cleansed->GetActorLocation();
				BossAt = Boss->GetActorLocation();
				CleansedSaved = PartsDamageOf(*Cleansed);
				BossSaved = PartsDamageOf(*Boss);
				// CHECKED HERE AND NOT A GATE, so the load is measured whatever the saving world held.
				TestEqual(TEXT("souls under a cleanse, before the save: own x the multipliers x the souls"), CleansedSaved,
						  Cleansed->OwnAttackDamage() * Cleansed->DamageMultiplierProduct() * Souls, Tolerance);
				TestEqual(TEXT("the void's boss, before the save: (own + the void's) x the multipliers"), BossSaved,
						  (Boss->OwnAttackDamage() + VoidGave) * Boss->DamageMultiplierProduct(), Tolerance);
				return ThePlayerIsAlive(*this, Player);
			},
			[this, &CleansedAt, &BossAt, &CleansedSaved, &BossSaved, Tolerance, VoidGave, Cleanse, Souls](
				ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld& World,
				const FCataclysmLoadReport& Report)
			{
				ACataclysmEnemyCharacter* Cleansed = PartsCreatureAt(World, CleansedAt);
				ACataclysmEnemyCharacter* Boss = PartsCreatureAt(World, BossAt);
				if (!TestNotNull(TEXT("set-up: the cleansed creature stands where it stood"), Cleansed)
					|| !TestNotNull(TEXT("set-up: and the void's boss"), Boss))
				{
					return;
				}

				AddInfo(FString::Printf(TEXT("LOAD PARTS VOID: %s (%s); cleansed saved %.2f, loaded %.2f (own %.2f, "
											 "multipliers %.3f); the boss saved %.2f, loaded %.2f (own %.2f, multipliers "
											 "%.3f)"),
										FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, CleansedSaved,
										PartsDamageOf(*Cleansed), Cleansed->OwnAttackDamage(),
										Cleansed->DamageMultiplierProduct(), BossSaved, PartsDamageOf(*Boss),
										Boss->OwnAttackDamage(), Boss->DamageMultiplierProduct()));

				TestEqual(TEXT("the cleansed creature is still cleansed"),
						  Cleansed->DamageMultiplierFrom(ACataclysmEnemyCharacter::GrimTotemsDamageSource), Cleanse,
						  0.0001f);
				const float CleansedExpected =
					Cleansed->OwnAttackDamage() * Cleansed->DamageMultiplierProduct() * Souls;
				const float CleansedLost = Cleansed->OwnAttackDamage() * Cleansed->DamageMultiplierProduct();
				TestEqual(TEXT("souls under a cleanse, after the load: own x the multipliers x the souls"),
						  PartsDamageOf(*Cleansed), CleansedExpected, Tolerance);
				TestEqual(TEXT("and the figure it was saved with"), PartsDamageOf(*Cleansed), CleansedSaved, Tolerance);
				// IN MULTIPLES OF THE TOLERANCE, SINCE ISSUE #2749, AND NOT IN RAW DAMAGE: the figure without the souls
				// would fail the equality above, which compares at `Tolerance`. It was "> 1.0f", a gap in raw damage;
				// issue #2749 cut tier 1's damage scale from 0.20 to 0.05, and in window opening-w1 the gap was 0.42
				// (1.81 against 1.39) -- about 42 times the tolerance, under 1.0. Ruled by the coordinating session on
				// 2026-11-19. The Void boss's control below is left in raw damage: the Void adds 12 flat, which the
				// damage scale does not touch.
				TestTrue(FString::Printf(TEXT("CONTROL: that and the figure without the souls' damage, %.2f against "
											  "%.2f, are told apart by more than ten times the tolerance"),
										 CleansedExpected, CleansedLost),
						 FMath::Abs(CleansedExpected - CleansedLost) > 10.0f * Tolerance);

				TestTrue(TEXT("the void's boss is the void's boss"), Mode.IsTheVoidsBoss(Boss));
				TestEqual(TEXT("and still cleansed"),
						  Boss->DamageMultiplierFrom(ACataclysmEnemyCharacter::GrimTotemsDamageSource), Cleanse, 0.0001f);
				TestEqual(TEXT("and still hungry"),
						  Boss->DamageMultiplierFrom(ACataclysmEnemyCharacter::FamishedBeastsDamageSource),
						  Effects::FamishedBeastsMultiplier(2), 0.0001f);
				const float BossExpected = (Boss->OwnAttackDamage() + VoidGave) * Boss->DamageMultiplierProduct();
				const float BossLost = Boss->OwnAttackDamage() * Boss->DamageMultiplierProduct();
				TestEqual(TEXT("the void's boss, after the load: (own + the void's) x the multipliers"),
						  PartsDamageOf(*Boss), BossExpected, Tolerance);
				TestEqual(TEXT("and the figure it was saved with"), PartsDamageOf(*Boss), BossSaved, Tolerance);
				TestTrue(FString::Printf(TEXT("CONTROL: that and the figure without the void's damage, %.2f against "
											  "%.2f, are told apart"),
										 BossExpected, BossLost),
						 FMath::Abs(BossExpected - BossLost) > 1.0f);
			});
	});
}

// ---------------------------------------------------------------------------
// The capital, issue #2733 slice 2.
//
// `L_Capital` is the empire map's home: Start and every Continue not saved inside a dungeon go there, its game mode
// (`ACataclysmCapitalGameMode`) loads the chosen character as the sandbox's does, spawns no creatures, records no floor,
// and opens the empire map once the load has settled. A record saved on the sandbox's floor is accepted there without
// that floor (the coordinating session's ruling of 2026-11-17, Q1), and Play with nothing pending begins a run (Q2).
// THE GROUP IS `Cataclysm.Capital.`, WITH THE TRAILING DOT, all seven of its tests here. Whether the map is ON SCREEN
// is not seen here: a test world has no viewport, so the decision is read (`HasOpenedTheEmpireMap`) and the screen is
// the owner's press.
// ---------------------------------------------------------------------------

namespace CataclysmCapitalTest
{
	/**
	 * A capital game mode in the scene, with the save writer begun as the capital begins it: two identifiers of its own,
	 * and the capital's floor, 0. A test world runs no game mode's `StartPlay`, so this is the capital's arrival by hand.
	 */
	ACataclysmCapitalGameMode* ACapitalIn(CataclysmSaveLoadTest::FLoadScene& Scene)
	{
		ACataclysmCapitalGameMode* Mode = Scene.World->SpawnActor<ACataclysmCapitalGameMode>();
		if (Mode)
		{
			Mode->BeginSavingThisRun();
		}
		return Mode;
	}

	/** How many creatures stand alive in a world. */
	int32 CreaturesIn(UWorld& World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			Count += IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) ? 1 : 0;
		}
		return Count;
	}
}

/**
 * The capital spawns none of the sandbox's creatures and records no floor: its writer holds the floor name "Capital"
 * and floor 0, where the sandbox's holds "Sandbox" and 1 (CONTROL). Prints "CAPITAL FLOOR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCapitalFloorTest,
	"Cataclysm.Capital.TheCapitalSpawnsNoCreaturesAndRecordsNoFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCapitalFloorTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmCapitalTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FName SandboxFloor = Scene.Writer->HoldsTheDungeon();
	const int32 SandboxNumber = Scene.Writer->HoldsTheFloor();
	ACataclysmCapitalGameMode* Mode = ACapitalIn(Scene);
	if (!TestNotNull(TEXT("set-up: a capital game mode"), Mode))
	{
		return false;
	}

	AddInfo(FString::Printf(TEXT("CAPITAL FLOOR: the sandbox's writer held floor %d of '%s'; the capital's holds floor %d "
								 "of '%s'; sandbox creatures %s"),
							SandboxNumber, *SandboxFloor.ToString(), Scene.Writer->HoldsTheFloor(),
							*Scene.Writer->HoldsTheDungeon().ToString(),
							Mode->bSpawnsSandboxCreatures ? TEXT("SPAWNED") : TEXT("not spawned")));

	TestFalse(TEXT("the capital spawns none of the sandbox's creatures"), Mode->bSpawnsSandboxCreatures);
	TestFalse(TEXT("nor does its class default"),
			  GetDefault<ACataclysmCapitalGameMode>()->bSpawnsSandboxCreatures);
	TestEqual(TEXT("CONTROL: the sandbox's writer holds floor 1"), SandboxNumber, 1);
	TestEqual(TEXT("CONTROL: of the sandbox"), SandboxFloor, FName(ACataclysmGameMode::SandboxFloorName));
	TestEqual(TEXT("the capital's writer holds floor 0, no floor"), Scene.Writer->HoldsTheFloor(), 0);
	TestEqual(TEXT("named the capital"), Scene.Writer->HoldsTheDungeon(),
			  FName(ACataclysmCapitalGameMode::CapitalFloorName));
	TestTrue(TEXT("and it is writing"), Scene.Writer->IsWriting());
	return true;
}

/**
 * A new character arriving in the capital, as Start sends one: made by the capital's load, its run standing its
 * opening wave on day 0, its run record written with no floor, and the map opened -- once, and not before the load.
 * Prints "CAPITAL NEW CHARACTER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCapitalNewCharacterTest,
	"Cataclysm.Capital.ANewCharacterArrivingInTheCapitalStandsItsRunAndTheMapOpens",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCapitalNewCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmCapitalTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmCapitalGameMode* Mode = ACapitalIn(Scene);
	if (!TestNotNull(TEXT("set-up: a capital game mode"), Mode))
	{
		return false;
	}
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };

	FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
	Creation.bPending = true;
	Creation.Name = TEXT("Arrives In The Capital");
	Creation.WeaponType = FName(TEXT("Greatsword"));
	Creation.DamageType = FName(TEXT("War"));

	const bool bBeforeTheLoad = Mode->OpenTheEmpireMapIfReady();
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const bool bOpened = Mode->OpenTheEmpireMapIfReady();
	const bool bAgain = Mode->OpenTheEmpireMapIfReady();
	const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
	const UCataclysmRunSave* Record = WaitForSlot(RunSlot) ? Read<UCataclysmRunSave>(RunSlot) : nullptr;

	AddInfo(FString::Printf(TEXT("CAPITAL NEW CHARACTER: before the load the map %s; outcome %d; then %s, again %s; the run "
								 "on day %d with %d standing; the record %s, on floor %d of '%s' with %d dungeons"),
							bBeforeTheLoad ? TEXT("OPENED") : TEXT("waited"), static_cast<int32>(Outcome),
							bOpened ? TEXT("opened") : TEXT("NOT OPENED"), bAgain ? TEXT("OPENED AGAIN") : TEXT("not again"),
							Run ? Run->Day() : -1, Run ? Run->DungeonCount() : -1, Record ? TEXT("read") : TEXT("NOT READ"),
							Record ? Record->Floor.Floor : -1, Record ? *Record->Floor.Dungeon.ToString() : TEXT(""),
							Record ? Record->Dungeons.Num() : -1));

	TestFalse(TEXT("CONTROL: the map does not open while a character is still to be made"), bBeforeTheLoad);
	TestEqual(TEXT("the new character was made"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created));
	TestTrue(TEXT("then the map opens"), bOpened);
	TestTrue(TEXT("and the capital says so"), Mode->HasOpenedTheEmpireMap());
	TestFalse(TEXT("once"), bAgain);
	if (!TestNotNull(TEXT("the new character's run stands"), Run))
	{
		return true;
	}
	TestEqual(TEXT("on day 0"), Run->Day(), 0);
	TestEqual(TEXT("with its opening wave of twenty-four"), Run->DungeonCount(), 24);
	if (TestNotNull(TEXT("its run record was written at once"), Record))
	{
		TestEqual(TEXT("on no floor: floor 0"), Record->Floor.Floor, 0);
		TestEqual(TEXT("holding the twenty-four"), Record->Dungeons.Num(), 24);
	}
	return true;
}

/**
 * A character saved in the capital continues there: its record, on floor 0, loads in a capital with no floor to
 * match, its run comes back with its twenty-four dungeons, and the map opens. Prints "CAPITAL CONTINUE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCapitalContinueTest,
	"Cataclysm.Capital.ACharacterSavedInTheCapitalContinuesThereAndTheMapOpens",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCapitalContinueTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmCapitalTest;

	// THE SAVING CAPITAL: a new character made there, its records written on floor 0. Its run slot is also deleted by
	// name, so a set-up that fails before the run's identifier is read leaves no save behind.
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString SavingRunSlot;
	ON_SCOPE_EXIT { Delete(SavingRunSlot); };
	TArray<int32> SavedIds;
	{
		FLoadScene Saving = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Saving.IsUsable()))
		{
			if (Saving.World)
			{
				Saving.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Saving.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmCapitalGameMode* SavingMode = ACapitalIn(Saving);
		if (!TestNotNull(TEXT("set-up: a saving capital"), SavingMode))
		{
			return false;
		}
		Saved.CharacterId = Saving.Writer->HoldsTheCharacter();
		SavingRunSlot = Saving.Writer->RunSlotName();
		FCataclysmPendingCreation& Creation = Saving.Instance->PendingCreation;
		Creation.bPending = true;
		Creation.Name = TEXT("Saved In The Capital");
		Creation.WeaponType = FName(TEXT("Greatsword"));
		Creation.DamageType = FName(TEXT("War"));
		const ACataclysmGameMode::EPendingLoad Made = SavingMode->LoadThePendingCharacter();
		const UCataclysmEmpireRun* SavedRun = Saving.Instance->EmpireRun.Get();
		const UCataclysmCharacterSave* Character = WaitForSlot(Saved.CharacterSlot())
			? Read<UCataclysmCharacterSave>(Saved.CharacterSlot()) : nullptr;
		if (!TestEqual(TEXT("set-up: the character was made"), static_cast<int32>(Made),
					   static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created))
			|| !TestNotNull(TEXT("set-up: with a run"), SavedRun)
			|| !TestNotNull(TEXT("set-up: its character record was written"), Character))
		{
			return false;
		}
		Saved.RunId = Character->CurrentRunId;
		if (!TestEqual(TEXT("set-up: the character record names the run written"), Saved.RunSlot(), SavingRunSlot)
			|| !TestTrue(TEXT("set-up: and the run record was written"), WaitForSlot(Saved.RunSlot())))
		{
			return false;
		}
		for (const FCataclysmDungeon& Dungeon : SavedRun->Dungeons)
		{
			SavedIds.Add(Dungeon.DungeonId);
		}
	}

	// THE LOADING CAPITAL, AS A CONTINUE LOADS IT.
	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmCapitalGameMode* Mode = ACapitalIn(Scene);
	if (!TestNotNull(TEXT("set-up: a loading capital"), Mode))
	{
		return false;
	}
	const FString FreshRun = Scene.Writer->RunSlotName();
	const FString FreshCharacter = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };
	Scene.Instance->PendingCharacterId = Saved.CharacterId;
	const bool bBeforeTheLoad = Mode->OpenTheEmpireMapIfReady();
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const bool bOpened = Mode->OpenTheEmpireMapIfReady();
	const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
	TArray<int32> LoadedIds;
	if (Run)
	{
		for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			LoadedIds.Add(Dungeon.DungeonId);
		}
	}

	AddInfo(FString::Printf(TEXT("CAPITAL CONTINUE: saved %d dungeons; before the load the map %s; outcome %d; then %s; "
								 "the run on day %d with %d standing; the writer on floor %d of '%s'"),
							SavedIds.Num(), bBeforeTheLoad ? TEXT("OPENED") : TEXT("waited"), static_cast<int32>(Outcome),
							bOpened ? TEXT("opened") : TEXT("NOT OPENED"), Run ? Run->Day() : -1,
							Run ? Run->DungeonCount() : -1, Scene.Writer->HoldsTheFloor(),
							*Scene.Writer->HoldsTheDungeon().ToString()));

	TestFalse(TEXT("CONTROL: the map does not open while the chosen character is still to be loaded"), bBeforeTheLoad);
	TestEqual(TEXT("the character saved in the capital was loaded there"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded));
	TestTrue(TEXT("then the map opens"), bOpened);
	TestEqual(TEXT("its run came back with the dungeons it was saved with"), LoadedIds, SavedIds);
	TestEqual(TEXT("CONTROL: twenty-four of them"), SavedIds.Num(), 24);
	TestEqual(TEXT("and the writer goes on on no floor"), Scene.Writer->HoldsTheFloor(), 0);
	return true;
}

/**
 * A character saved on the sandbox's floor -- every character saved before the capital existed -- loads in the
 * capital without that floor: its run comes back, the floor's creature does not, and the load says the floor was
 * dropped (Q1). CONTROL: the same record loaded on the sandbox's floor puts the creature back. Prints "CAPITAL
 * SANDBOX SAVE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCapitalSandboxSaveTest,
	"Cataclysm.Capital.ACharacterSavedInTheSandboxLoadsInTheCapitalWithoutThatFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCapitalSandboxSaveTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmCapitalTest;

	// THE SAVING SANDBOX: a run twelve days in, one creature standing on the floor, both records written.
	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	int32 CreaturesSaved = -1;
	{
		FLoadScene Saving = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Saving.IsUsable()))
		{
			if (Saving.World)
			{
				Saving.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Saving.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Saving.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(ACataclysmGameMode::SandboxFloorName), 1);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten13; // Issue #2928: the Cataclysms this run faces are named.
		UCataclysmEmpireRun* SavingRun = Saving.Instance->BeginEmpireRun(7);
		if (!TestNotNull(TEXT("set-up: an empire run was begun"), SavingRun)
			|| !TestNotNull(TEXT("set-up: a creature stands on the sandbox's floor"),
							Saving.World->SpawnActor<ACataclysmEnemyCharacter>(FVector(400.0f, 0.0f, 100.0f),
																			   FRotator::ZeroRotator)))
		{
			return false;
		}
		SavingRun->AdvanceDays(12);
		Saving.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		const UCataclysmRunSave* Record = Read<UCataclysmRunSave>(Saved.RunSlot());
		if (!TestNotNull(TEXT("set-up: the run record was written"), Record)
			|| !TestEqual(TEXT("set-up: on the sandbox's floor"), Record->Floor.Dungeon,
						  FName(ACataclysmGameMode::SandboxFloorName))
			|| !TestEqual(TEXT("set-up: floor 1"), Record->Floor.Floor, 1))
		{
			return false;
		}
		CreaturesSaved = Record->Floor.Creatures.Num();
	}

	// CONTROL: THE SAME RECORD ON THE SANDBOX'S FLOOR PUTS THE CREATURE BACK.
	FCataclysmLoadReport OnTheSandbox;
	int32 CreaturesOnTheSandbox = -1;
	{
		FLoadScene Sandbox = MakeScene();
		if (!TestTrue(TEXT("set-up: the sandbox's loading world was built"), Sandbox.IsUsable()))
		{
			if (Sandbox.World)
			{
				Sandbox.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Sandbox.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FString SandboxRun = Sandbox.Writer->RunSlotName();
		const FString SandboxCharacter = Sandbox.Writer->CharacterSlotName();
		ON_SCOPE_EXIT { Delete(SandboxRun); Delete(SandboxCharacter); };
		OnTheSandbox = FCataclysmSaveLoad::CharacterAndRun(*Sandbox.World, *Sandbox.Character, Saved.CharacterId);
		CreaturesOnTheSandbox = CreaturesIn(*Sandbox.World);
	}

	// THE CAPITAL.
	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the capital's loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	if (!TestNotNull(TEXT("set-up: a loading capital"), ACapitalIn(Scene)))
	{
		return false;
	}
	const FString FreshRun = Scene.Writer->RunSlotName();
	const FString FreshCharacter = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };
	const FCataclysmLoadReport InTheCapital =
		FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character, Saved.CharacterId);
	const int32 CreaturesInTheCapital = CreaturesIn(*Scene.World);
	const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();

	AddInfo(FString::Printf(TEXT("CAPITAL SANDBOX SAVE: saved %d creatures on the sandbox's floor; on the sandbox: %s, %d "
								 "restored, %d standing; in the capital: %s (%s), %d restored, %d standing, the run on day "
								 "%d, the writer on floor %d of '%s'"),
							CreaturesSaved, FCataclysmSaveLoad::Describe(OnTheSandbox.Outcome),
							OnTheSandbox.CreaturesRestored, CreaturesOnTheSandbox,
							FCataclysmSaveLoad::Describe(InTheCapital.Outcome), *InTheCapital.Why,
							InTheCapital.CreaturesRestored, CreaturesInTheCapital, Run ? Run->Day() : -1,
							Scene.Writer->HoldsTheFloor(), *Scene.Writer->HoldsTheDungeon().ToString()));

	TestTrue(TEXT("CONTROL: the record holds a creature"), CreaturesSaved >= 1);
	TestEqual(TEXT("CONTROL: on the sandbox's floor the record loads"), static_cast<int32>(OnTheSandbox.Outcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestTrue(TEXT("CONTROL: and puts the creature back"),
			 OnTheSandbox.CreaturesRestored >= 1 && CreaturesOnTheSandbox >= 1);
	TestEqual(TEXT("in the capital the record loads"), static_cast<int32>(InTheCapital.Outcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("without the floor's creatures"), InTheCapital.CreaturesRestored, 0);
	TestEqual(TEXT("none standing"), CreaturesInTheCapital, 0);
	TestTrue(TEXT("and it says the floor was dropped"), InTheCapital.Why.Contains(TEXT("dropped")));
	TestEqual(TEXT("its run came back, twelve days in"), Run ? Run->Day() : -1, 12);
	TestEqual(TEXT("and the writer goes on on no floor"), Scene.Writer->HoldsTheFloor(), 0);
	TestEqual(TEXT("in the capital"), Scene.Writer->HoldsTheDungeon(), FName(ACataclysmCapitalGameMode::CapitalFloorName));
	return true;
}

/**
 * A record saved on a dungeon's floor, outside a walk, is still refused in the capital, as every floor mismatch but
 * the sandbox's was before: only the sandbox's floor is dropped (Q1). CONTROL: the record before it is moved, on the
 * sandbox's floor, loads there. Prints "CAPITAL DUNGEON FLOOR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCapitalDungeonFloorTest,
	"Cataclysm.Capital.ARunSavedOnADungeonFloorIsStillRefusedInTheCapital",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCapitalDungeonFloorTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmCapitalTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}

	// ONE LOAD IN A CAPITAL OF ITS OWN, as each load is in a world of its own.
	auto LoadInACapital = [this, &Saved](const TCHAR* Which, FCataclysmLoadReport& Out) -> bool
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(FString::Printf(TEXT("%s: set-up: the capital's loading world was built"), Which), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: a loading capital"), Which), ACapitalIn(Scene)))
		{
			return false;
		}
		const FString FreshRun = Scene.Writer->RunSlotName();
		const FString FreshCharacter = Scene.Writer->CharacterSlotName();
		ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };
		Out = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character, Saved.CharacterId);
		return true;
	};

	FCataclysmLoadReport OnTheSandboxFloor;
	if (!LoadInACapital(TEXT("the sandbox's floor"), OnTheSandboxFloor))
	{
		return false;
	}

	UCataclysmRunSave* Moved = Read<UCataclysmRunSave>(Saved.RunSlot());
	FString Error;
	if (!TestNotNull(TEXT("set-up: the run record reads"), Moved))
	{
		return false;
	}
	Moved->Floor.Dungeon = FName(TEXT("Crypt"));
	Moved->Floor.Floor = 3;
	if (!TestTrue(TEXT("set-up: the run record was written on floor 3 of a dungeon, outside a walk"),
				  Moved->CurrentDungeonId == INDEX_NONE
					  && FCataclysmSaveStorage::WriteToSlot(Moved, Saved.RunSlot(), UserIndex, Error)))
	{
		return false;
	}
	FCataclysmLoadReport OnADungeonFloor;
	if (!LoadInACapital(TEXT("a dungeon's floor"), OnADungeonFloor))
	{
		return false;
	}

	AddInfo(FString::Printf(TEXT("CAPITAL DUNGEON FLOOR: on the sandbox's floor %s; on floor 3 of 'Crypt' %s ('%s')"),
							FCataclysmSaveLoad::Describe(OnTheSandboxFloor.Outcome),
							FCataclysmSaveLoad::Describe(OnADungeonFloor.Outcome), *OnADungeonFloor.Why));

	TestEqual(TEXT("CONTROL: on the sandbox's floor the record loads in the capital"),
			  static_cast<int32>(OnTheSandboxFloor.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("on a dungeon's floor it is refused"), static_cast<int32>(OnADungeonFloor.Outcome),
			  static_cast<int32>(ECataclysmLoadOutcome::Refused));
	TestTrue(TEXT("with the floor it was saved on"), OnADungeonFloor.Why.Contains(TEXT("floor 3 of 'Crypt'")));
	return true;
}

/**
 * Play pressed on the capital with nothing pending starts fresh, as the sandbox does, and the map opens on a run begun
 * then, standing its opening wave on day 0 (Q2). CONTROL: no run stood before. Prints "CAPITAL NOTHING PENDING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCapitalNothingPendingTest,
	"Cataclysm.Capital.PlayOnTheCapitalWithNothingPendingBeginsARunAndOpensTheMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCapitalNothingPendingTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmCapitalTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmCapitalGameMode* Mode = ACapitalIn(Scene);
	if (!TestNotNull(TEXT("set-up: a capital game mode"), Mode))
	{
		return false;
	}
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(RunSlot); Delete(CharacterSlot); };

	const bool bRunBefore = Scene.Instance->EmpireRun != nullptr;
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const bool bOpened = Mode->OpenTheEmpireMapIfReady();
	const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();

	AddInfo(FString::Printf(TEXT("CAPITAL NOTHING PENDING: a run before %s; outcome %d; the map %s; the run on day %d with "
								 "%d standing"),
							bRunBefore ? TEXT("STOOD") : TEXT("none"), static_cast<int32>(Outcome),
							bOpened ? TEXT("opened") : TEXT("NOT OPENED"), Run ? Run->Day() : -1,
							Run ? Run->DungeonCount() : -1));

	TestFalse(TEXT("CONTROL: no run stood before"), bRunBefore);
	TestEqual(TEXT("nothing was pending"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::NothingPending));
	TestTrue(TEXT("the map opens"), bOpened);
	if (TestNotNull(TEXT("on a run begun for it"), Run))
	{
		TestEqual(TEXT("on day 0"), Run->Day(), 0);
		TestEqual(TEXT("standing its opening wave of twenty-four"), Run->DungeonCount(), 24);
	}
	return true;
}

/**
 * A character the load refuses in the capital sends the player back to the front end, as the sandbox's load does,
 * and the map does not open. The refused character is an unreadable slot at a fixed fixture identifier,
 * 5E1EC7ED-0000-4C15-A000-000000000027, which a real character's random one will not be. Prints "CAPITAL REFUSED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCapitalRefusedTest,
	"Cataclysm.Capital.ARefusedLoadInTheCapitalAsksForTheFrontEndAndOpensNoMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCapitalRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmCapitalTest;

	const FGuid Refused(0x5E1EC7ED, 0x00004C15, 0xA0000000, 0x27);
	const FString RefusedSlot = UCataclysmSavePartition::CharacterSlotName(Refused);
	Delete(RefusedSlot);
	ON_SCOPE_EXIT { Delete(RefusedSlot); };
	if (!WriteText(*this, RefusedSlot, TEXT("this is not a save record")))
	{
		return false;
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmCapitalGameMode* Mode = ACapitalIn(Scene);
	if (!TestNotNull(TEXT("set-up: a capital game mode"), Mode))
	{
		return false;
	}
	const FString FreshRun = Scene.Writer->RunSlotName();
	const FString FreshCharacter = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { Delete(FreshRun); Delete(FreshCharacter); };

	Scene.Instance->PendingCharacterId = Refused;
	const ACataclysmGameMode::EPendingLoad Outcome = Mode->LoadThePendingCharacter();
	const bool bOpened = Mode->OpenTheEmpireMapIfReady();

	AddInfo(FString::Printf(TEXT("CAPITAL REFUSED: outcome %d; why '%s'; back to '%s'; the map %s"),
							static_cast<int32>(Outcome), *Scene.Instance->LastLoadRefusal, *Mode->FrontEndRequested(),
							bOpened ? TEXT("OPENED") : TEXT("not opened")));

	TestEqual(TEXT("the load was refused"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Refused));
	TestEqual(TEXT("and the player is sent back to the front end"), Mode->FrontEndRequested(),
			  FString(ACataclysmGameMode::FrontEndMap));
	TestFalse(TEXT("the map does not open"), bOpened);
	TestFalse(TEXT("and the capital says so"), Mode->HasOpenedTheEmpireMap());
	return true;
}

// ---------------------------------------------------------------------------
// Travel between the capital and a dungeon, issue #2733 slice 3.
//
// A TRIP IS A SAVE AND A CONTINUE, ruled by the coordinating session on 2026-11-17: the departing level writes both
// records, synchronously and with no floor, and stops writing (`UCataclysmSaveWriter::HandOver`); the game instance
// carries the character's identifier and, from the capital, the dungeon to walk; the arriving level loads the character
// as a Continue does (`LoadThePendingCharacter`). A record with no floor puts back the health and the potions and not
// the place (Q2). THE GROUP IS `Cataclysm.Travel.`, WITH THE TRAILING DOT.
//
// WHAT NO TEST HERE DOES: open a level. An automation test cannot travel, so `TravelTo` keeps the level asked for
// (`TravelRequested`), and the arriving level is a second test world given the two fields the game instance carries
// across, as the real game instance carries them through `OpenLevel`.
// ---------------------------------------------------------------------------

namespace CataclysmTravelTest
{
	using namespace CataclysmSaveLoadTest;

	/** Everything `FCataclysmSaveGather::CharacterFrom` reads off a character, as the JSON a record of it writes. */
	FString CharacterJsonOf(const ACataclysmPlayerCharacter& Character)
	{
		UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
		FString Json;
		FString Error;
		if (!FCataclysmSaveGather::CharacterFrom(Character, *Record)
			|| !FCataclysmSaveStorage::ToJson(Record, Json, Error))
		{
			return FString();
		}
		return Json;
	}

	/**
	 * A character's JSON from `CharacterJsonOf` without the merchant's stock, its tier and its seed, which a walk's end
	 * rolls anew (crafting slice 5, `UCataclysmMerchant::RestockAfterAWalk`); and that stock's tier and piece count, or
	 * -1 when the JSON does not hold them. Empty when the JSON does not read.
	 */
	FString WithoutTheMerchantsStock(const FString& Json, int32& OutTier, int32& OutPieces)
	{
		OutTier = -1;
		OutPieces = -1;
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Object) || !Object.IsValid())
		{
			return FString();
		}
		Object->TryGetNumberField(TEXT("MerchantStockTier"), OutTier);
		const TArray<TSharedPtr<FJsonValue>>* Stock = nullptr;
		if (Object->TryGetArrayField(TEXT("MerchantStock"), Stock) && Stock != nullptr)
		{
			OutPieces = Stock->Num();
		}
		Object->RemoveField(TEXT("MerchantStock"));
		Object->RemoveField(TEXT("MerchantStockTier"));
		Object->RemoveField(TEXT("MerchantStockSeed"));
		FString Out;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Object.ToSharedRef(), Writer);
		return Out;
	}

	/** The four potion slots' charges and the drinks taken, as one line. */
	FString PotionsOf(const ACataclysmPlayerCharacter& Character)
	{
		const UCataclysmAbilitySystemComponent* Holder =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(&Character));
		if (!Holder)
		{
			return TEXT("no potion holder");
		}
		return FString::Printf(TEXT("%.0f %.0f %.0f %.0f drunk %d"), Holder->GetPotionCharges(0),
							   Holder->GetPotionCharges(1), Holder->GetPotionCharges(2), Holder->GetPotionCharges(3),
							   Holder->GetPotionsDrunk());
	}

	/**
	 * Marks a character so a trip that lost anything shows it: level 9 with 77 experience, a ring in the bag, potions
	 * spent below full (25, 15, 5 and 0, two drunk), 37 health, and a place no other level uses.
	 */
	void MarkTheCharacter(FLoadScene& Scene, const FVector& At)
	{
		Scene.State->SetLevelAndExperience(9, 77);
		FCataclysmItem Ring;
		Ring.Base = FName(TEXT("Ring_Band"));
		Ring.GearLevel = 3;
		if (UCataclysmInventoryComponent* Inventory = Scene.Character->GetInventory())
		{
			Inventory->AddItem(Ring);
		}
		if (UCataclysmAbilitySystemComponent* Holder = Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Scene.Character)))
		{
			Holder->SetPotionCharges(0, 25.0f);
			Holder->SetPotionCharges(1, 15.0f);
			Holder->SetPotionCharges(2, 5.0f);
			Holder->SetPotionCharges(3, 0.0f);
			Holder->SetPotionsDrunk(2);
		}
		Scene.Character->SetActorLocation(At);
		SetHealth(*Scene.Character, 37.0f);
	}

	/** Whether both of a writer's slots are on disk with no write to them still in flight. */
	bool OnDiskNow(const FString& RunSlot, const FString& CharacterSlot)
	{
		return UGameplayStatics::DoesSaveGameExist(RunSlot, UserIndex)
			&& UGameplayStatics::DoesSaveGameExist(CharacterSlot, UserIndex)
			&& !FCataclysmSaveStorage::HasAWriteInFlight(RunSlot)
			&& !FCataclysmSaveStorage::HasAWriteInFlight(CharacterSlot);
	}

	/** What the capital left behind when its Walk was pressed, and what it showed while it did. */
	struct FHandedOver
	{
		FGuid CharacterId;
		FString RunSlot;
		FString CharacterSlot;
		int32 DungeonId = INDEX_NONE;
		FString Json;
		FString Potions;
		float Health = -1.0f;
		FVector PlacedAt = FVector::ZeroVector;
		FString RefusedText;
		bool bRefusedWroteNothing = false;
		FString Refusal;
		bool bOnDiskAtOnce = false;
		FString Travel;
		FGuid PendingId;
		int32 PendingWalk = INDEX_NONE;
		bool bHandedOver = false;
		bool bStillWriting = true;
		bool bWroteAfter = true;
		ECataclysmSaveTrigger Last = ECataclysmSaveTrigger::Clock;

		void Forget() const
		{
			Delete(RunSlot);
			Delete(CharacterSlot);
		}
	};

	/**
	 * A new character made in a capital, as Start makes one, marked, and sent to walk the first dungeon of its opening
	 * wave by the capital's Walk, through `FCataclysmWalkFromTheScreen::Walk` as the screens press it. First a press on
	 * a dungeon not standing, which must be refused and hand nothing over.
	 */
	bool HandOverFromTheCapital(FAutomationTestBase& Test, FHandedOver& Out)
	{
		FLoadScene Scene = MakeScene();
		if (!Test.TestTrue(TEXT("set-up: the capital's world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmCapitalGameMode* Mode = CataclysmCapitalTest::ACapitalIn(Scene);
		if (!Test.TestNotNull(TEXT("set-up: a capital game mode"), Mode))
		{
			return false;
		}
		Out.RunSlot = Scene.Writer->RunSlotName();
		Out.CharacterSlot = Scene.Writer->CharacterSlotName();

		FCataclysmPendingCreation& Creation = Scene.Instance->PendingCreation;
		Creation.bPending = true;
		Creation.Name = TEXT("Travels From The Capital");
		Creation.WeaponType = FName(TEXT("Greatsword"));
		Creation.DamageType = FName(TEXT("War"));
		if (!Test.TestEqual(TEXT("set-up: a new character was made in the capital"),
							static_cast<int32>(Mode->LoadThePendingCharacter()),
							static_cast<int32>(ACataclysmGameMode::EPendingLoad::Created)))
		{
			return false;
		}
		UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
		if (!Test.TestTrue(TEXT("set-up: its run stands its opening wave"), Run && Run->Dungeons.Num() > 0))
		{
			return false;
		}
		Out.DungeonId = Run->Dungeons[0].DungeonId;
		Out.CharacterId = Scene.Writer->HoldsTheCharacter();

		Out.PlacedAt = FVector(1234.0f, 567.0f, 90.0f);
		MarkTheCharacter(Scene, Out.PlacedAt);
		Out.Json = CharacterJsonOf(*Scene.Character);
		Out.Potions = PotionsOf(*Scene.Character);
		Out.Health = HealthOf(*Scene.Character);

		// A DUNGEON NOT STANDING: refused, with nothing written, carried or asked for.
		Out.RefusedText = FCataclysmWalkFromTheScreen::Walk(Run, nullptr, 999999, Mode);
		Out.bRefusedWroteNothing = Scene.Writer->IsWriting() && !Scene.Writer->HasHandedOver()
			&& !Scene.Instance->PendingCharacterId.IsValid() && Mode->TravelRequested().IsEmpty();

		// THE PRESS.
		Out.Refusal = FCataclysmWalkFromTheScreen::Walk(Run, nullptr, Out.DungeonId, Mode);
		Out.bOnDiskAtOnce = OnDiskNow(Out.RunSlot, Out.CharacterSlot);
		Out.Travel = Mode->TravelRequested();
		Out.PendingId = Scene.Instance->PendingCharacterId;
		Out.PendingWalk = Scene.Instance->PendingWalkDungeonId;
		Out.bHandedOver = Scene.Writer->HasHandedOver();
		Out.bStillWriting = Scene.Writer->IsWriting();
		Out.Last = Scene.Writer->LastTrigger();
		Out.bWroteAfter = Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::Clock);
		return Test.TestFalse(TEXT("set-up: the character's record was read before the press"), Out.Json.IsEmpty());
	}

	/** A dungeon world with a run of its own, one ordinary dungeon of 20 floors on an Outpost, walked from floor 1. */
	struct FWalking
	{
		FDungeonScene Scene;
		FGuid RunId;
		FGuid CharacterId;
		int32 DungeonId = INDEX_NONE;
		UCataclysmEmpireRun* Run = nullptr;

		FString RunSlot() const { return UCataclysmSavePartition::RunSlotName(RunId); }
		FString CharacterSlot() const { return UCataclysmSavePartition::CharacterSlotName(CharacterId); }
	};

	bool BeginWalking(FAutomationTestBase& Test, FWalking& Out, bool bTheCataclysmsOwn)
	{
		Out.Scene = MakeDungeonScene();
		if (!Test.TestTrue(TEXT("set-up: the dungeon world was built"), Out.Scene.IsUsable()))
		{
			return false;
		}
		Out.RunId = FGuid::NewGuid();
		Out.CharacterId = FGuid::NewGuid();
		Out.Scene.Base.Writer->BeginRun(Out.RunId, Out.CharacterId, Out.Scene.Mode->DungeonName,
										Out.Scene.Mode->FloorNumber);

		// A CATACLYSM ORDER SEED, DRAWN AS A MADE CHARACTER DRAWS ONE. Without it the character is saved with the seed
		// its identifier gives, and `CharacterJsonOf`'s record, which has no identifier, with another: window
		// travel-w1's first run (2026-11-18) read that as the stairs test's "the character exactly as it left" failing.
		Out.Scene.Base.State->SetCataclysmOrderSeed(975318642);

		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten14; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run = Out.Scene.Base.Instance->BeginEmpireRun(1, ECataclysmSurgeMode::Static, 0);
		if (!Test.TestTrue(TEXT("set-up: an empire run was begun"), Out.Run && Out.Run->Map && Out.Run->Clock))
		{
			return false;
		}
		Out.Run->AdvanceDay();
		Out.Run->Dungeons.Empty();
		Out.Run->Clock->Timers.Empty();
		Out.DungeonId = PlaceByHand(*Out.Run, AnOutpostOf(*Out.Run));
		if (!Test.TestTrue(TEXT("set-up: a dungeon was placed on an Outpost"), Out.DungeonId != INDEX_NONE))
		{
			return false;
		}
		// AN OUTPOST DUNGEON'S DESIGNED HIT, as a surge's dungeon carries (`UCataclysmSurgeScheduler::SpecFor`).
		// `PlaceByHand` leaves both at 0, so its resolve took nothing: window travel-w1's first run (2026-11-18).
		const FCataclysmDungeonSpec Hit = UCataclysmSurgeScheduler::SpecFor(ECataclysmDungeonType::Basic,
																			ECataclysmCityTier::Outpost);
		for (FCataclysmDungeon& Dungeon : Out.Run->Dungeons)
		{
			if (Dungeon.DungeonId == Out.DungeonId)
			{
				Dungeon.DefenceDamage = Hit.DefenceDamage;
				Dungeon.PopulationDamage = Hit.PopulationDamage;
				if (bTheCataclysmsOwn)
				{
					Dungeon.Type = ECataclysmDungeonType::Cataclysm;
				}
			}
		}
		return Test.TestTrue(TEXT("set-up: the dungeon was entered"), Out.Scene.Mode->EnterEmpireDungeon(Out.DungeonId));
	}

	/** The capital a walk's end arrives in: a capital world, given the identifier the game instance carries across. */
	struct FArrived
	{
		ACataclysmGameMode::EPendingLoad Outcome = ACataclysmGameMode::EPendingLoad::NothingPending;
		bool bMapBeforeTheLoad = true;
		bool bMapOpened = false;
		FString Json;
		FString Potions;
		float Health = -1.0f;
		FVector At = FVector::ZeroVector;
		int32 Day = -1;
		int32 Cleared = -1;
		double LastAwarded = -1.0;
		FString LatestEvent;
		FString DeathLine;
		FString ClearLine;
		FString ReturnLine;
		// THE LOST-RUN LINE OF THE RUN LOADED, empty unless the run before it was lost. Issue #3034.
		FString LostLine;
		// THE PLAY LOOP'S ACCOUNT OF THE DAYS AWAY, as the arrival left it on the game instance: empty once the capital
		// has said it. Issue #2733 slice 4.
		FString AwayLeft = TEXT("(not read)");
	};

	/** @param AwayCarried the play loop's account of the days away the game instance carries, given to this world's. */
	bool ArriveInTheCapital(FAutomationTestBase& Test, const FGuid& Carried, FArrived& Out,
							const FString& AwayCarried = FString())
	{
		FLoadScene Scene = MakeScene();
		if (!Test.TestTrue(TEXT("set-up: the arriving capital's world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmCapitalGameMode* Mode = CataclysmCapitalTest::ACapitalIn(Scene);
		if (!Test.TestNotNull(TEXT("set-up: the arriving capital's game mode"), Mode))
		{
			return false;
		}

		Scene.Instance->PendingCharacterId = Carried;
		Scene.Instance->PlayLoopAwayAccount = AwayCarried;
		Out.bMapBeforeTheLoad = Mode->OpenTheEmpireMapIfReady();
		Out.Outcome = Mode->LoadThePendingCharacter();
		Out.bMapOpened = Mode->OpenTheEmpireMapIfReady();
		Out.AwayLeft = Scene.Instance->PlayLoopAwayAccount;
		Out.Json = CharacterJsonOf(*Scene.Character);
		Out.Potions = PotionsOf(*Scene.Character);
		Out.Health = HealthOf(*Scene.Character);
		Out.At = Scene.Character->GetActorLocation();
		const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
		Out.Day = Run ? Run->Day() : -1;
		Out.Cleared = Run ? Run->DungeonsCleared : -1;
		Out.LastAwarded = Run ? Run->LastEmpirePointsAwarded : -1.0;
		Out.LatestEvent = UCataclysmEmpireMapLayout::LatestEventLine(Run);
		Out.DeathLine = UCataclysmEmpireMapLayout::LastDeathLine(Run);
		Out.ClearLine = UCataclysmEmpireMapLayout::LastClearLine(Run);
		Out.ReturnLine = UCataclysmEmpireMapLayout::ReturnLine(Run);
		Out.LostLine = UCataclysmEmpireMapLayout::LastRunLostLine(Run);
		return true;
	}
}

/**
 * The capital's Walk writes both records before it returns, with no floor, carries the character and the dungeon to
 * the dungeon level, and stops the capital's writer. A press on a dungeon not standing is refused and hands nothing
 * over (CONTROL). Prints "TRAVEL WALK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelWalkTest,
	"Cataclysm.Travel.TheCapitalsWalkWritesBothRecordsAndCarriesTheCharacterToTheDungeonLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelWalkTest::RunTest(const FString&)
{
	using namespace CataclysmTravelTest;

	FHandedOver Handed;
	ON_SCOPE_EXIT { Handed.Forget(); };
	if (!HandOverFromTheCapital(*this, Handed))
	{
		return false;
	}
	const UCataclysmRunSave* RunRecord = Read<UCataclysmRunSave>(Handed.RunSlot);
	const UCataclysmCharacterSave* CharacterRecord = Read<UCataclysmCharacterSave>(Handed.CharacterSlot);
	const FCataclysmSavedCharacterPlacement* Placement =
		RunRecord && RunRecord->Floor.Characters.Num() == 1 ? &RunRecord->Floor.Characters[0] : nullptr;
	const bool bPotionsHeld = Placement && Placement->PotionCharges == TArray<float>({25.0f, 15.0f, 5.0f, 0.0f})
		&& Placement->PotionsDrunk == 2;

	AddInfo(FString::Printf(
		TEXT("TRAVEL WALK: refused \"%s\" (wrote nothing: %s); pressed dungeon %d, answer \"%s\"; on disk at once %s; "
			 "asked for '%s'; carried %s, walk %d; handed over %s, still writing %s, last trigger '%s', a clock after "
			 "it wrote %s; the run record on floor %d of '%s', %d creatures, %d drops, %d placements, in dungeon %d, "
			 "day %d, %d dungeons; the placement health %.1f, potions %s; the character record level %d experience "
			 "%lld"),
		*Handed.RefusedText, Handed.bRefusedWroteNothing ? TEXT("yes") : TEXT("NO"), Handed.DungeonId,
		*Handed.Refusal, Handed.bOnDiskAtOnce ? TEXT("yes") : TEXT("NO"), *Handed.Travel,
		Handed.PendingId == Handed.CharacterId ? TEXT("the character") : TEXT("ANOTHER"), Handed.PendingWalk,
		Handed.bHandedOver ? TEXT("yes") : TEXT("NO"), Handed.bStillWriting ? TEXT("YES") : TEXT("no"),
		UCataclysmSaveTriggers::NameOf(Handed.Last), Handed.bWroteAfter ? TEXT("YES") : TEXT("nothing"),
		RunRecord ? RunRecord->Floor.Floor : -1, RunRecord ? *RunRecord->Floor.Dungeon.ToString() : TEXT(""),
		RunRecord ? RunRecord->Floor.Creatures.Num() : -1, RunRecord ? RunRecord->Floor.GroundItems.Num() : -1,
		RunRecord ? RunRecord->Floor.Characters.Num() : -1, RunRecord ? RunRecord->CurrentDungeonId : -2,
		RunRecord ? RunRecord->Day : -1, RunRecord ? RunRecord->Dungeons.Num() : -1,
		Placement ? Placement->Health : -1.0f, bPotionsHeld ? TEXT("as spent") : TEXT("NOT AS SPENT"),
		CharacterRecord ? CharacterRecord->Level : -1, CharacterRecord ? CharacterRecord->Experience : -1));

	TestEqual(TEXT("CONTROL: Walk on a dungeon not standing is refused"), Handed.RefusedText,
			  FString(TEXT("No dungeon 999999 is standing on the map.")));
	TestTrue(TEXT("CONTROL: and hands nothing over"), Handed.bRefusedWroteNothing);
	TestEqual(TEXT("the capital's Walk is not refused"), Handed.Refusal, FString());
	TestEqual(TEXT("it asks for the dungeon level"), Handed.Travel,
			  FString(UCataclysmCharacterSelectWidget::DungeonMap));
	TestEqual(TEXT("carrying the character"), Handed.PendingId, Handed.CharacterId);
	TestEqual(TEXT("and the dungeon to walk"), Handed.PendingWalk, Handed.DungeonId);
	TestTrue(TEXT("both records are on disk when the press returns"), Handed.bOnDiskAtOnce);
	TestEqual(TEXT("written as the character leaving the level"), static_cast<int32>(Handed.Last),
			  static_cast<int32>(ECataclysmSaveTrigger::LeavingTheLevel));
	TestTrue(TEXT("the capital's writer handed the character over"), Handed.bHandedOver);
	TestFalse(TEXT("and stopped writing"), Handed.bStillWriting);
	TestFalse(TEXT("so a trigger after the hand-over writes nothing"), Handed.bWroteAfter);
	if (!TestNotNull(TEXT("the run record was written"), RunRecord)
		|| !TestNotNull(TEXT("the character record was written"), CharacterRecord))
	{
		return true;
	}
	TestEqual(TEXT("with no floor: floor 0"), RunRecord->Floor.Floor, 0);
	TestEqual(TEXT("no creatures"), RunRecord->Floor.Creatures.Num(), 0);
	TestEqual(TEXT("in no dungeon"), RunRecord->CurrentDungeonId, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("its run on day 0 with the opening wave's twenty-four"), RunRecord->Dungeons.Num(), 24);
	if (TestNotNull(TEXT("and the character's one placement"), Placement))
	{
		TestEqual(TEXT("holding its health"), Placement->Health, 37.0f);
		TestTrue(TEXT("and its potions"), bPotionsHeld);
	}
	TestEqual(TEXT("the character record holds its level"), CharacterRecord->Level, 9);
	TestEqual(TEXT("and its experience"), CharacterRecord->Experience, static_cast<int64>(77));
	return true;
}

/**
 * The dungeon level loads the character the capital handed over, exactly -- the whole character record the game holds,
 * its potions and its health -- and not at the capital's place; then enters the pending walk: that dungeon, floor 1,
 * the potions filled as entering fills them (#806), the walk written at once. It waits while the character is still to
 * load (CONTROL), and enters once. Prints "TRAVEL ARRIVE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelArriveTest,
	"Cataclysm.Travel.TheDungeonLevelLoadsTheCharacterExactlyAndEntersThePendingWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelArriveTest::RunTest(const FString&)
{
	using namespace CataclysmTravelTest;

	FHandedOver Handed;
	ON_SCOPE_EXIT { Handed.Forget(); };
	if (!HandOverFromTheCapital(*this, Handed)
		|| !TestTrue(TEXT("set-up: the capital handed the character over"),
					 Handed.Refusal.IsEmpty() && Handed.PendingId.IsValid() && Handed.PendingWalk != INDEX_NONE))
	{
		return false;
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the dungeon level's world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// WHAT THE GAME INSTANCE CARRIES THROUGH `OpenLevel`, given to this world's own.
	Scene.Base.Instance->PendingCharacterId = Handed.PendingId;
	Scene.Base.Instance->PendingWalkDungeonId = Handed.PendingWalk;

	const bool bBeforeTheLoad = Scene.Mode->EnterThePendingWalkIfReady();
	const int32 WalkingBeforeTheLoad = Scene.Mode->EmpireDungeonId;
	const ACataclysmGameMode::EPendingLoad Outcome = Scene.Mode->LoadThePendingCharacter();
	const FString Json = CharacterJsonOf(*Scene.Base.Character);
	const FString Potions = PotionsOf(*Scene.Base.Character);
	const float Health = HealthOf(*Scene.Base.Character);
	const FVector At = Scene.Base.Character->GetActorLocation();
	// THE DUNGEON THIS RUN DREW, AND WHAT ITS FLOOR COSTS, read before entering with the part of a day the clock
	// carries. A new character's run is seeded from the clock (`ACataclysmGameMode::LoadThePendingCharacter`), so the
	// dungeon walked differs from run to run: a Cow Level's walk is doubled by design and owes 2 days a floor, a Horde's
	// first wave none, because two waves are one floor and the second costs the day, and every other dungeon 1 on day 0.
	// Until 2026-11-18 this test asserted 1 and failed whenever the draw put a Cow Level
	// first, about 7 runs in 100: window travel-w1's third run drew one in two broken halves. Issue #2733 slice 3.
	UCataclysmEmpireRun* Loaded = Scene.Base.Instance->EmpireRun.Get();
	const FCataclysmDungeon* Drawn = Loaded ? Loaded->FindDungeon(Handed.DungeonId) : nullptr;
	const float PartDayBefore = Loaded && Loaded->Clock ? Loaded->Clock->PartialDay : -1.0f;
	const int32 FirstFloor = Drawn ? Loaded->WalkDaysForFloor(*Drawn, 1) : -1;
	const FString SubType = Drawn ? UCataclysmSurgeScheduler::SubTypeName(Drawn->SubType) : FString(TEXT("NONE"));

	// AND ENTERING SAYS IT REPLACED THE FREE-PLAY FLOOR `StartPlay` BUILT, WITH ITS CREATURES COUNTED. Issue #2749
	// (B8), ruled by the coordinating session on 2026-11-18: those creatures were logged as spawned and none is met.
	int32 FreePlayStanding = 0;
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->FloorEnemies)
	{
		FreePlayStanding += IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) ? 1 : 0;
	}
	struct FFreePlayReplacedLines : public FOutputDevice
	{
		FFreePlayReplacedLines() { if (GLog) { GLog->AddOutputDevice(this); } }
		virtual ~FFreePlayReplacedLines() override { if (GLog) { GLog->RemoveOutputDevice(this); } }
		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm")) && Line.Contains(TEXT("replaced the free-play floor")))
			{
				Lines.Add(Line);
			}
		}
		// FLUSHED BEFORE IT IS READ: a line written off the game thread waits in the log until then. Issue #1522.
		const TArray<FString>& Said()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
		TArray<FString> Lines;
	};
	FFreePlayReplacedLines Replaced;

	const bool bEntered = Scene.Mode->EnterThePendingWalkIfReady();
	const bool bAgain = Scene.Mode->EnterThePendingWalkIfReady();
	const TArray<FString> ReplacedLines = Replaced.Said();
	AddInfo(FString::Printf(TEXT("TRAVEL ARRIVE FREE-PLAY FLOOR: %d creature(s) standing before entering; said [%s]"),
							FreePlayStanding, *FString::Join(ReplacedLines, TEXT(" | "))));
	TestTrue(TEXT("CONTROL: the free-play floor StartPlay built had creatures standing"), FreePlayStanding > 0);
	if (TestEqual(TEXT("entering says once that it replaced the free-play floor"), ReplacedLines.Num(), 1))
	{
		TestTrue(TEXT("with the count of its creatures"),
				 ReplacedLines[0].Contains(FString::Printf(TEXT("removing its %d creature"), FreePlayStanding)));
	}
	const FString PotionsInside = PotionsOf(*Scene.Base.Character);
	const ECataclysmSaveTrigger Last = Scene.Base.Writer->LastTrigger();
	const UCataclysmEmpireRun* Run = Scene.Base.Instance->EmpireRun.Get();
	WaitForSlot(Handed.RunSlot);
	const UCataclysmRunSave* Record = Read<UCataclysmRunSave>(Handed.RunSlot);

	AddInfo(FString::Printf(
		TEXT("TRAVEL ARRIVE: before the load entered %s, walking %d; outcome %d; the character %s, potions %s (left "
			 "%s), health %.1f (left %.1f), at %.0f %.0f (left at %.0f %.0f); then entered %s, again %s, walking %d "
			 "(chose %d) floor %d, pending walk %d, potions %s, last trigger '%s'; the run day %d owing %d; the dungeon "
			 "drawn '%s', %d days for its first floor, part-day before entering %.2f; the record in dungeon %d on floor %d"),
		bBeforeTheLoad ? TEXT("YES") : TEXT("no"), WalkingBeforeTheLoad, static_cast<int32>(Outcome),
		Json == Handed.Json ? TEXT("the same") : TEXT("DIFFERS"), *Potions, *Handed.Potions, Health, Handed.Health,
		At.X, At.Y, Handed.PlacedAt.X, Handed.PlacedAt.Y, bEntered ? TEXT("yes") : TEXT("NO"),
		bAgain ? TEXT("YES") : TEXT("no"), Scene.Mode->EmpireDungeonId, Handed.DungeonId, Scene.Mode->FloorNumber,
		Scene.Base.Instance->PendingWalkDungeonId, *PotionsInside, UCataclysmSaveTriggers::NameOf(Last),
		Run ? Run->Day() : -1, Run ? Run->DaysOwed() : -1, *SubType, FirstFloor, PartDayBefore,
		Record ? Record->CurrentDungeonId : -2, Record ? Record->Floor.Floor : -1));

	TestFalse(TEXT("CONTROL: the walk is not entered while the character is still to load"), bBeforeTheLoad);
	TestEqual(TEXT("CONTROL: and nothing is walked"), WalkingBeforeTheLoad, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("the character the capital handed over is loaded"), static_cast<int32>(Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded));
	TestEqual(TEXT("exactly: level, experience, gear, the bag, passives, attributes and tier, as its record writes them"),
			  Json, Handed.Json);
	TestEqual(TEXT("with its potions as they were"), Potions, Handed.Potions);
	TestEqual(TEXT("and its health"), Health, Handed.Health);
	TestTrue(TEXT("and not at the capital's place, which means nothing here"),
			 FVector::Dist2D(At, Handed.PlacedAt) > 1.0f);
	// AND THE LEVEL'S START IS TOLD THE LOAD PUT BACK NO PLACE, so it stands the character at the floor's entrance: only a
	// record holding a floor keeps the character where it stood. Issue #2858.
	TestFalse(TEXT("the hand-over's load put back no place, so the level's start stands the character at the entrance"),
			  Scene.Mode->PendingLoadPutTheCharacterWhereSaved());
	TestTrue(TEXT("then the pending walk is entered"), bEntered);
	TestEqual(TEXT("the dungeon the capital's Walk chose"), Scene.Mode->EmpireDungeonId, Handed.DungeonId);
	TestEqual(TEXT("on its floor 1"), Scene.Mode->FloorNumber, 1);
	TestEqual(TEXT("the pending walk is cleared"), Scene.Base.Instance->PendingWalkDungeonId,
			  static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("and it is entered once"), bAgain);
	TestEqual(TEXT("entering filled the potions, as it does since #806"), PotionsInside,
			  FString(TEXT("30 30 30 30 drunk 0")));
	TestEqual(TEXT("the walk was written at once"), static_cast<int32>(Last),
			  static_cast<int32>(ECataclysmSaveTrigger::ChangedFloor));
	if (TestNotNull(TEXT("the run record was read"), Record))
	{
		TestEqual(TEXT("saying the character is in that dungeon"), Record->CurrentDungeonId, Handed.DungeonId);
		TestEqual(TEXT("on floor 1"), Record->Floor.Floor, 1);
	}
	if (TestNotNull(TEXT("the run came with the character"), Run)
		&& TestNotNull(TEXT("set-up: the dungeon drawn is in the run"), Drawn))
	{
		TestEqual(TEXT("still on day 0"), Run->Day(), 0);
		// WHOLE DAYS, WHAT THIS DUNGEON'S FIRST FLOOR COSTS: 1 for most dungeons, 2 for a Cow Level, and none for a Horde's
		// first wave, whose day is its second wave's. The CONTROL keeps the check able to fail: no node shortens a walk here,
		// so by default the first floor of every other dungeon is charged one day or two.
		TestEqual(TEXT("set-up: no part of a day carried before entering"), PartDayBefore, 0.0f);
		TestTrue(TEXT("CONTROL: entering this dungeon costs a day at least, or is a Horde's first wave"),
				 Drawn->SubType == ECataclysmDungeonSubType::Horde ? FirstFloor == 0 : FirstFloor >= 1);
		TestEqual(TEXT("owing the whole days entering this dungeon's floor 1 cost"), Run->DaysOwed(), FirstFloor);
		TestEqual(TEXT("and carrying no part of one"), Run->Clock->PartialDay, 0.0f);
	}
	return true;
}

/**
 * The last floor's stairs clear the dungeon, run the walk's day, and take the character back to the capital: both
 * records written with no floor, the writer stopped, the character carried. The capital then loads it exactly, at its
 * own start, and opens the map on the day the walk reached, the clear counted. Prints "TRAVEL STAIRS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelStairsTest,
	"Cataclysm.Travel.TheLastFloorsStairsClearTheDungeonAndTakeTheCharacterBackToTheCapital",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelStairsTest::RunTest(const FString&)
{
	using namespace CataclysmTravelTest;

	FWalking Walking;
	ON_SCOPE_EXIT
	{
		if (Walking.Scene.Base.World)
		{
			Walking.Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
		Delete(Walking.RunSlot());
		Delete(Walking.CharacterSlot());
	};
	if (!BeginWalking(*this, Walking, /*bTheCataclysmsOwn=*/false))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Walking.Scene.Mode;
	if (!TestTrue(TEXT("set-up: the walk reached the last floor"), Mode->GoToFloor(Mode->EmpireDungeonFloors()))
		|| !TestTrue(TEXT("set-up: and it is the last"), Mode->IsOnTheLastFloor()))
	{
		return false;
	}
	const FVector PlacedAt = Walking.Scene.Base.Character->GetActorLocation() + FVector(300.0f, 200.0f, 0.0f);
	MarkTheCharacter(Walking.Scene.Base, PlacedAt);
	const FString Json = CharacterJsonOf(*Walking.Scene.Base.Character);
	const FString Potions = PotionsOf(*Walking.Scene.Base.Character);
	const int32 DayBefore = Walking.Run->Day();
	const int32 Owed = Walking.Run->DaysOwed();
	const int32 ClearedBefore = Walking.Run->DungeonsCleared;
	// THE MERCHANT RESTOCKS AT A WALK'S END, one tier above the walk's (crafting slice 5): the stock the capital loads.
	const int32 StockTierExpected = UCataclysmMerchant::StockTierAfter(ACataclysmGameMode::DifficultyTierIn(Mode));
	int32 StockTierBefore = -1;
	int32 StockPiecesBefore = -1;
	const FString JsonButTheStock = WithoutTheMerchantsStock(Json, StockTierBefore, StockPiecesBefore);

	const bool bWentDown = Mode->GoDownOneFloor();
	const double Awarded = Walking.Run->LastEmpirePointsAwarded;
	const bool bOnDiskAtOnce = OnDiskNow(Walking.RunSlot(), Walking.CharacterSlot());
	const FString Travel = Mode->TravelRequested();
	const FGuid Carried = Walking.Scene.Base.Instance->PendingCharacterId;
	const UCataclysmRunSave* Record = Read<UCataclysmRunSave>(Walking.RunSlot());

	FArrived Arrived;
	const bool bArrived = ArriveInTheCapital(*this, Carried, Arrived);

	AddInfo(FString::Printf(
		TEXT("TRAVEL STAIRS: dungeon %d of %d floors, day %d owing %d; the stairs went down %s; the dungeon %s, %d "
			 "cleared (was %d), day %d, walking %d; asked for '%s', carried %s, handed over %s, on disk at once %s; the "
			 "record on floor %d with %d creatures, in dungeon %d, day %d; the capital: outcome %d, map before %s then "
			 "%s, day %d, %d cleared, the character %s, potions %s (left %s), health %.1f, at %.0f %.0f (left at %.0f "
			 "%.0f)"),
		Walking.DungeonId, Mode->EmpireDungeonFloors(), DayBefore, Owed, bWentDown ? TEXT("YES") : TEXT("no"),
		Walking.Run->FindDungeon(Walking.DungeonId) ? TEXT("STILL STANDS") : TEXT("is cleared"),
		Walking.Run->DungeonsCleared, ClearedBefore, Walking.Run->Day(), Mode->EmpireDungeonId, *Travel,
		Carried == Walking.CharacterId ? TEXT("the character") : TEXT("ANOTHER"),
		Walking.Scene.Base.Writer->HasHandedOver() ? TEXT("yes") : TEXT("NO"), bOnDiskAtOnce ? TEXT("yes") : TEXT("NO"),
		Record ? Record->Floor.Floor : -1, Record ? Record->Floor.Creatures.Num() : -1,
		Record ? Record->CurrentDungeonId : -2, Record ? Record->Day : -1, static_cast<int32>(Arrived.Outcome),
		Arrived.bMapBeforeTheLoad ? TEXT("OPENED") : TEXT("waited"), Arrived.bMapOpened ? TEXT("opened") : TEXT("NOT"),
		Arrived.Day, Arrived.Cleared, Arrived.Json == Json ? TEXT("the same") : TEXT("DIFFERS"), *Arrived.Potions,
		*Potions, Arrived.Health, Arrived.At.X, Arrived.At.Y, PlacedAt.X, PlacedAt.Y));

	TestFalse(TEXT("the last floor's stairs lead to no further floor"), bWentDown);
	TestNull(TEXT("they clear the dungeon"), Walking.Run->FindDungeon(Walking.DungeonId));
	TestEqual(TEXT("which is counted"), Walking.Run->DungeonsCleared, ClearedBefore + 1);
	TestEqual(TEXT("and the walk's days run"), Walking.Run->Day(), DayBefore + Owed);
	TestEqual(TEXT("the walk is over"), Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and the character is sent to the capital"), Travel,
			  FString(UCataclysmCharacterSelectWidget::CapitalMap));
	TestEqual(TEXT("carried"), Carried, Walking.CharacterId);
	TestTrue(TEXT("its records on disk at once"), bOnDiskAtOnce);
	TestTrue(TEXT("and the dungeon's writer stopped"), Walking.Scene.Base.Writer->HasHandedOver());
	if (TestNotNull(TEXT("the run record was written"), Record))
	{
		TestEqual(TEXT("with no floor"), Record->Floor.Floor, 0);
		TestEqual(TEXT("none of the last floor's creatures"), Record->Floor.Creatures.Num(), 0);
		TestEqual(TEXT("in no dungeon"), Record->CurrentDungeonId, static_cast<int32>(INDEX_NONE));
		TestEqual(TEXT("on the day the walk reached"), Record->Day, DayBefore + Owed);
	}
	if (!bArrived)
	{
		return true;
	}
	TestEqual(TEXT("the capital loads the character"), static_cast<int32>(Arrived.Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded));
	TestFalse(TEXT("CONTROL: the map waits for the load"), Arrived.bMapBeforeTheLoad);
	TestTrue(TEXT("then opens"), Arrived.bMapOpened);
	TestEqual(TEXT("on the day the walk reached"), Arrived.Day, DayBefore + Owed);
	TestEqual(TEXT("with the clear counted"), Arrived.Cleared, ClearedBefore + 1);
	// EXACTLY AS IT LEFT BUT THE MERCHANT'S STOCK, which the walk's end rolled anew (crafting slice 5). Until that slice
	// this compared the whole character; the stock is checked on its own below.
	int32 StockTierArrived = -1;
	int32 StockPiecesArrived = -1;
	const FString ArrivedButTheStock = WithoutTheMerchantsStock(Arrived.Json, StockTierArrived, StockPiecesArrived);
	AddInfo(FString::Printf(TEXT("TRAVEL STAIRS STOCK: before the stairs tier %d with %d pieces; the capital loaded tier "
								 "%d with %d pieces; expected tier %d"),
							StockTierBefore, StockPiecesBefore, StockTierArrived, StockPiecesArrived, StockTierExpected));
	TestFalse(TEXT("set-up: both characters' JSON read"), JsonButTheStock.IsEmpty() || ArrivedButTheStock.IsEmpty());
	TestEqual(TEXT("the character exactly as it left, but the merchant's stock"), ArrivedButTheStock, JsonButTheStock);
	TestEqual(TEXT("CONTROL: before the stairs the character had no stock"), StockTierBefore, 0);
	TestEqual(TEXT("**the walk's end restocked the merchant one tier above the walk's**"), StockTierArrived,
			  StockTierExpected);
	TestEqual(TEXT("**with fourteen pieces, in the record the capital loaded**"), StockPiecesArrived, 14);
	TestEqual(TEXT("its potions as they were: nothing refills them on the way back"), Arrived.Potions, Potions);
	TestEqual(TEXT("its health as it was"), Arrived.Health, 37.0f);
	TestTrue(TEXT("and not at the dungeon's place"), FVector::Dist2D(Arrived.At, PlacedAt) > 1.0f);

	// AND THE MAP SAYS WHAT THE WALK DID, from a run that came back by a load: the defeat's award (Q3), the clear's
	// line, then the days away (Q6).
	AddInfo(FString::Printf(TEXT("TRAVEL STAIRS: the award %.3f, back %.3f; the return line \"%s\""), Awarded,
							Arrived.LastAwarded, *Arrived.ReturnLine));
	TestTrue(TEXT("set-up: the clear awarded empire points"), Awarded > 0.0);
	TestEqual(TEXT("the award came back with the run"), Arrived.LastAwarded, Awarded);
	TestFalse(TEXT("the clear has a line"), Arrived.ClearLine.IsEmpty());
	TestTrue(TEXT("and the map's second line opens with it"), Arrived.ReturnLine.StartsWith(Arrived.ClearLine));
	TestTrue(TEXT("then says what the walk's days did"),
			 Arrived.ReturnLine.Contains(FString::Printf(TEXT("While you were away, from day %d to day %d: "), DayBefore,
														 DayBefore + Owed)));
	return true;
}

/**
 * A death that ends a walk takes the character back to the capital once it has stood up: the walk's days and the
 * death's five run, the record holds it at full health, and the capital's map shows the death's line as the latest
 * thing that happened. Prints "TRAVEL DEATH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelDeathTest,
	"Cataclysm.Travel.ADeathThatEndsAWalkTakesTheCharacterBackToTheCapitalWhole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelDeathTest::RunTest(const FString&)
{
	using namespace CataclysmTravelTest;

	FWalking Walking;
	ON_SCOPE_EXIT
	{
		if (Walking.Scene.Base.World)
		{
			Walking.Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
		Delete(Walking.RunSlot());
		Delete(Walking.CharacterSlot());
	};
	if (!BeginWalking(*this, Walking, /*bTheCataclysmsOwn=*/false))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Walking.Scene.Mode;
	ACataclysmPlayerCharacter* Character = Walking.Scene.Base.Character;
	if (!TestTrue(TEXT("set-up: the walk went down a floor"), Mode->GoDownOneFloor()))
	{
		return false;
	}
	const int32 DayBefore = Walking.Run->Day();
	const int32 Owed = Walking.Run->DaysOwed();
	const int32 Cost = Walking.Run->DeathDayCost();
	const FCataclysmDungeon* Walked = Walking.Run->FindDungeon(Walking.DungeonId);
	const int32 HitCityId = Walked ? Walked->CityId : INDEX_NONE;
	const FCataclysmCity* HitCity = Walking.Run->Map->Find(HitCityId);
	const FString HitCityName = HitCity ? HitCity->Name : FString(TEXT("NO CITY"));
	const float DefenceBefore = HitCity ? HitCity->Defence : -1.0f;
	const float PeopleBefore = HitCity ? HitCity->Population : -1.0f;
	const UAbilitySystemComponent* Vitals = UCataclysmTargeting::AbilitySystemOf(Character);
	const float MaxHealth =
		Vitals ? Vitals->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f;

	UCataclysmSkillEffects::ReduceHealthDirectly(Character, Character, 1000000.0f);
	if (!TestTrue(TEXT("set-up: the character died"), UCataclysmSkillEffects::IsDead(Character)))
	{
		return false;
	}
	const FString TravelWhileDead = Mode->TravelRequested();
	Character->Revive();
	const FString Travel = Mode->TravelRequested();
	const FGuid Carried = Walking.Scene.Base.Instance->PendingCharacterId;
	const UCataclysmRunSave* Record = Read<UCataclysmRunSave>(Walking.RunSlot());
	const FCataclysmSavedCharacterPlacement* Placement =
		Record && Record->Floor.Characters.Num() == 1 ? &Record->Floor.Characters[0] : nullptr;

	// WHAT THE RESOLVE TOOK FROM THE CITY, MEASURED: its figures before the death and now. Nothing else stands on the
	// map to hit it, and a run begun fresh has no upgrade to repair it.
	const FCataclysmCity* HitCityAfter = Walking.Run->Map->Find(HitCityId);
	const FString ExpectedLoss = HitCityAfter
		? FString::Printf(TEXT("%s lost %.0f defence and %.0f people"), *HitCityName,
						  DefenceBefore - HitCityAfter->Defence, PeopleBefore - HitCityAfter->Population)
		: FString(TEXT("NO CITY"));

	FArrived Arrived;
	const bool bArrived = ArriveInTheCapital(*this, Carried, Arrived);

	AddInfo(FString::Printf(
		TEXT("TRAVEL DEATH: day %d owing %d, the death costs %d; asked for '%s' while dead, then '%s'; carried %s; the "
			 "record day %d, floor %d, placement health %.1f of %.1f, the death's days %d; the capital: outcome %d, "
			 "day %d, health %.1f; latest event \"%s\""),
		DayBefore, Owed, Cost, *TravelWhileDead, *Travel,
		Carried == Walking.CharacterId ? TEXT("the character") : TEXT("ANOTHER"), Record ? Record->Day : -1,
		Record ? Record->Floor.Floor : -1, Placement ? Placement->Health : -1.0f, MaxHealth,
		Record ? Record->LastDeathDaysCost : -1, static_cast<int32>(Arrived.Outcome), Arrived.Day, Arrived.Health,
		*Arrived.LatestEvent));

	TestEqual(TEXT("nothing travels while the character lies dead"), TravelWhileDead, FString());
	TestEqual(TEXT("standing up sends it to the capital"), Travel, FString(UCataclysmCharacterSelectWidget::CapitalMap));
	TestEqual(TEXT("carried"), Carried, Walking.CharacterId);
	if (TestNotNull(TEXT("the run record was written"), Record))
	{
		TestEqual(TEXT("with no floor"), Record->Floor.Floor, 0);
		TestEqual(TEXT("after the walk's days and the death's"), Record->Day, DayBefore + Owed + Cost);
		TestEqual(TEXT("keeping what the death cost"), Record->LastDeathDaysCost, Cost);
		if (TestNotNull(TEXT("holding the character's placement"), Placement))
		{
			TestEqual(TEXT("at full health, as it stood up"), Placement->Health, MaxHealth);
		}
	}
	if (!bArrived)
	{
		return true;
	}
	TestEqual(TEXT("the capital loads the character"), static_cast<int32>(Arrived.Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded));
	TestEqual(TEXT("on the day the death's days reached"), Arrived.Day, DayBefore + Owed + Cost);
	TestEqual(TEXT("whole"), Arrived.Health, MaxHealth);
	TestFalse(TEXT("the map has a death line"), Arrived.DeathLine.IsEmpty());
	TestEqual(TEXT("and shows it as the latest thing that happened"), Arrived.LatestEvent, Arrived.DeathLine);

	// AND ITS SECOND LINE SAYS WHAT THE DAYS AWAY DID: the walk's, the death's resolve and the death's own days, with
	// the city the resolve hit, and no clear's line. Issue #2733 slice 3 (Q6).
	AddInfo(FString::Printf(TEXT("TRAVEL DEATH: the resolve hit %s, expected \"%s\"; the return line \"%s\""),
							*HitCityName, *ExpectedLoss, *Arrived.ReturnLine));
	TestTrue(TEXT("the second line is the days away, from the day the walk left to the day the death's days reached"),
			 Arrived.ReturnLine.StartsWith(FString::Printf(TEXT("While you were away, from day %d to day %d: "), DayBefore,
														   DayBefore + Owed + Cost)));
	TestTrue(TEXT("set-up: the resolve took something from the city"),
			 HitCityAfter != nullptr && DefenceBefore - HitCityAfter->Defence > 0.0f);
	TestTrue(TEXT("naming the city the death's resolve hit, and what it lost, in the figures measured"),
			 Arrived.ReturnLine.Contains(ExpectedLoss));
	return true;
}

/**
 * A death in the Cataclysm's own dungeon loses the run (issue #3034, slice S5 of `docs/Proposal_Cataclysm_Boss_Room.md`):
 * the walk ends, a new run begins at the same tier, the character stands up and is sent to the capital, carried, and
 * the record on disk is the new run's -- walking nothing, on its own day, carrying the lost-run line's figures. The
 * capital it arrives in loads the new run and its map has the lost-run line. Until 2026-12-04 this test was
 * `Cataclysm.Travel.ADeathInTheCataclysmsOwnDungeonStandsThePlayerBackUpInside`, which held the opposite: the death ended
 * no walk. The death in an ordinary dungeon, above, is the control. Prints "TRAVEL BOSS DEATH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelBossDeathTest,
	"Cataclysm.Travel.ADeathInTheCataclysmDungeonLosesTheRunAndGoesBackToTheCapital",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelBossDeathTest::RunTest(const FString&)
{
	using namespace CataclysmTravelTest;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a loss reads the character's draw.

	FWalking Walking;
	ON_SCOPE_EXIT
	{
		if (Walking.Scene.Base.World)
		{
			Walking.Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
		Delete(Walking.RunSlot());
		Delete(Walking.CharacterSlot());
	};
	if (!BeginWalking(*this, Walking, /*bTheCataclysmsOwn=*/true))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Walking.Scene.Mode;
	ACataclysmPlayerCharacter* Character = Walking.Scene.Base.Character;

	const int32 Tier = Walking.Run->DifficultyTier;
	UCataclysmSkillEffects::ReduceHealthDirectly(Character, Character, 1000000.0f);
	if (!TestTrue(TEXT("set-up: the character died"), UCataclysmSkillEffects::IsDead(Character)))
	{
		return false;
	}
	Character->Revive();
	const UCataclysmEmpireRun* Next = Walking.Scene.Base.Instance->EmpireRun.Get();
	const FGuid Carried = Walking.Scene.Base.Instance->PendingCharacterId;
	const UCataclysmRunSave* Record = Read<UCataclysmRunSave>(Walking.RunSlot());

	FArrived Arrived;
	const bool bArrived = ArriveInTheCapital(*this, Carried, Arrived);

	AddInfo(FString::Printf(TEXT("TRAVEL BOSS DEATH: stood up %s; walking %d (the dungeon %d); the run %s, a new one %s "
								 "at tier %d (was %d); asked for '%s'; carried %s; the record day %d (the new run's %d) "
								 "walking %d floor %d, lost-run tier %d arena %d of %d; the capital: outcome %d, day %d"),
							UCataclysmSkillEffects::IsDead(Character) ? TEXT("NO") : TEXT("yes"), Mode->EmpireDungeonId,
							Walking.DungeonId, Walking.Run->bLost ? TEXT("lost") : TEXT("NOT lost"),
							Next != Walking.Run ? TEXT("yes") : TEXT("NO"), Next ? Next->DifficultyTier : -1, Tier,
							*Mode->TravelRequested(),
							Carried == Walking.CharacterId ? TEXT("the character") : TEXT("NOT the character"),
							Record ? Record->Day : -1, Next ? Next->Day() : -1, Record ? Record->CurrentDungeonId : -2,
							Record ? Record->Floor.Floor : -1, Record ? Record->LastRunLostTier : -1,
							Record ? Record->LastRunLostArena : -1, Record ? Record->LastRunLostArenas : -1,
							static_cast<int32>(Arrived.Outcome), Arrived.Day));

	TestFalse(TEXT("the character stood back up"), UCataclysmSkillEffects::IsDead(Character));
	TestEqual(TEXT("the walk ended"), Mode->EmpireDungeonId, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("the run was lost"), Walking.Run->bLost);
	if (!TestTrue(TEXT("and a new run began"), Next != nullptr && Next != Walking.Run))
	{
		return false;
	}
	TestEqual(TEXT("at the same tier"), Next->DifficultyTier, Tier);
	TestEqual(TEXT("standing up sends it to the capital"), Mode->TravelRequested(),
			  FString(UCataclysmCharacterSelectWidget::CapitalMap));
	TestEqual(TEXT("carried"), Carried, Walking.CharacterId);
	if (TestNotNull(TEXT("the run record was written"), Record))
	{
		TestEqual(TEXT("it is the new run's: walking nothing"), Record->CurrentDungeonId, static_cast<int32>(INDEX_NONE));
		TestEqual(TEXT("with no floor"), Record->Floor.Floor, 0);
		TestEqual(TEXT("on the new run's day"), Record->Day, Next->Day());
		TestEqual(TEXT("at the same tier"), Record->DifficultyTier, Tier);
		TestEqual(TEXT("carrying the lost run's tier"), Record->LastRunLostTier, Tier);
		TestEqual(TEXT("and the arena died in, the first"), Record->LastRunLostArena, 1);
	}
	if (!bArrived)
	{
		return true;
	}
	TestEqual(TEXT("the capital loads the character"), static_cast<int32>(Arrived.Outcome),
			  static_cast<int32>(ACataclysmGameMode::EPendingLoad::Loaded));
	TestEqual(TEXT("on the new run's day"), Arrived.Day, Next->Day());
	TestFalse(TEXT("the capital's map has a lost-run line"), Arrived.LostLine.IsEmpty());
	TestEqual(TEXT("the line the new run had before the trip"), Arrived.LostLine,
			  UCataclysmEmpireMapLayout::LastRunLostLine(Next));
	return true;
}

/**
 * The empire map's latest-event line shows a death on day 0, which a walk made shorter than its floors allows on the
 * opening wave's day: `LatestEventLine` asks whether there was a death by the days it cost, as `LastDeathLine` does.
 * Until issue #2733 slice 3 it asked `LastDeathDay > 0`. CONTROL: with no death the line is the last hit's, empty here;
 * and a death on day 3 is shown as before. Prints "TRAVEL DAY ZERO".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelDayZeroDeathTest,
	"Cataclysm.Travel.TheMapsLatestEventShowsADeathOnDayZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelDayZeroDeathTest::RunTest(const FString&)
{
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten15; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);
	if (!TestNotNull(TEXT("set-up: the run began"), Run->Map.Get()))
	{
		return false;
	}

	const FString NoDeath = UCataclysmEmpireMapLayout::LatestEventLine(Run);
	Run->NoteDeath(0, TEXT("the dungeon on a city"), 0, 5, TArray<int32>());
	const FString DayZero = UCataclysmEmpireMapLayout::LatestEventLine(Run);
	const FString DayZeroDeath = UCataclysmEmpireMapLayout::LastDeathLine(Run);
	Run->NoteDeath(3, TEXT("the dungeon on a city"), 3, 5, TArray<int32>());
	const FString DayThree = UCataclysmEmpireMapLayout::LatestEventLine(Run);
	const FString DayThreeDeath = UCataclysmEmpireMapLayout::LastDeathLine(Run);

	AddInfo(FString::Printf(TEXT("TRAVEL DAY ZERO: no death \"%s\"; day 0 \"%s\"; day 3 \"%s\""), *NoDeath, *DayZero,
							*DayThree));

	TestEqual(TEXT("CONTROL: with no death and no hit the line is empty"), NoDeath, FString());
	TestFalse(TEXT("set-up: a death on day 0 has a death line"), DayZeroDeath.IsEmpty());
	TestEqual(TEXT("and the map shows it as the latest event"), DayZero, DayZeroDeath);
	TestEqual(TEXT("CONTROL: a death on day 3 is shown as before"), DayThree, DayThreeDeath);
	return true;
}

/**
 * The map's second line says what the last walk's end did: the clear's line and the days away after a clear; the days
 * away alone after a death, whose line is on the first; "nothing was hit" when nothing was; at most three cities named
 * in each part and the rest counted; and "no day passed" for a walk that cost none. CONTROL: a run in which no walk has
 * ended has no such line. The sentences are written out here; only the cities' names are read from the map. Prints
 * "TRAVEL RETURN LINE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelReturnLineTest,
	"Cataclysm.Travel.TheMapsReturnLineSaysWhatTheWalksEndDid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelReturnLineTest::RunTest(const FString&)
{
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten16; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);
	if (!TestNotNull(TEXT("set-up: the run began"), Run->Map.Get())
		|| !TestTrue(TEXT("set-up: the map has five cities to hit"), Run->Map->Cities.Num() >= 5))
	{
		return false;
	}
	const FString NoWalk = UCataclysmEmpireMapLayout::ReturnLine(Run);

	TArray<FString> Names;
	TArray<int32> Ids;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Names.Add(Run->Map->Cities[Index].Name);
		Ids.Add(Run->Map->Cities[Index].CityId);
	}
	auto AHit = [](int32 CityId, float Defence, float People, bool bFelled)
	{
		FCataclysmCityHit Hit;
		Hit.CityId = CityId;
		Hit.DefenceLost = Defence;
		Hit.PopulationLost = People;
		Hit.bFelledTheCity = bFelled;
		return Hit;
	};

	// A CLEAR ON DAY 9 AFTER A WALK OF FOUR DAYS: five cities hit, the first two felled, one surge of six.
	TArray<FCataclysmDayReport> Reports;
	FCataclysmDayReport& Day = Reports.AddDefaulted_GetRef();
	Day.Hits = {AHit(Ids[0], 1000.0f, 2400.0f, true), AHit(Ids[1], 750.0f, 1200.0f, true),
				AHit(Ids[2], 30.0f, 600.0f, false), AHit(Ids[3], 20.0f, 100.0f, false),
				AHit(Ids[4], 10.0f, 50.0f, false)};
	Day.Fallen = {Ids[0], Ids[1]};
	Day.bSurged = true;
	Day.Surges = 1; // As `FireSurge` writes it: the days away count this since issue #2865, a day can hold several.
	Day.SurgeDungeons = 6;
	Run->NoteClear(9, TEXT("the dungeon on a city"), 4);
	Run->NoteDaysAway(5, 9, Reports, /*bEndedInAClear*/ true);
	const FString AfterAClear = UCataclysmEmpireMapLayout::ReturnLine(Run);
	const FString ClearExpected = FString::Printf(
		TEXT("Day 9: you cleared the dungeon on a city. The walk's 4 days ran. While you were away, from day 5 to day 9: "
			 "%s lost 1000 defence and 2400 people, %s lost 750 defence and 1200 people, %s lost 30 defence and 600 "
			 "people, and 2 more cities were hit; %s and %s fell; a surge brought 6 dungeons."),
		*Names[0], *Names[1], *Names[2], *Names[0], *Names[1]);

	// A DEATH'S WALK THAT HIT NOTHING: the days away alone, no clear line.
	Run->NoteDaysAway(9, 20, TArray<FCataclysmDayReport>(), /*bEndedInAClear*/ false);
	const FString AfterADeath = UCataclysmEmpireMapLayout::ReturnLine(Run);

	// A CLEAR OF A WALK THAT COST NO WHOLE DAY.
	Run->NoteClear(20, TEXT("the dungeon on a city"), 0);
	Run->NoteDaysAway(20, 20, TArray<FCataclysmDayReport>(), /*bEndedInAClear*/ true);
	const FString NoDay = UCataclysmEmpireMapLayout::ReturnLine(Run);

	AddInfo(FString::Printf(TEXT("TRAVEL RETURN LINE: no walk \"%s\"; after a clear \"%s\"; after a death \"%s\"; no day "
								 "\"%s\""),
							*NoWalk, *AfterAClear, *AfterADeath, *NoDay));

	TestEqual(TEXT("CONTROL: with no walk ended there is no line"), NoWalk, FString());
	TestEqual(TEXT("after a clear: its line, then the days away, three cities named and two counted"), AfterAClear,
			  ClearExpected);
	TestEqual(TEXT("after a death that hit nothing: the days away alone"), AfterADeath,
			  FString(TEXT("While you were away, from day 9 to day 20: nothing was hit.")));
	TestEqual(TEXT("after a walk that cost no whole day"), NoDay,
			  FString(TEXT("Day 20: you cleared the dungeon on a city. The walk owed no whole day. While you were away "
						   "no day passed.")));
	return true;
}

/**
 * `Run_v23.json` reads into the award, the clear and the days away it states (it read `Run_v6.json` until the run record
 * went to version 7 on 2026-11-18, issue #2742, `Run_v7.json` until it went to version 8 the same day, issue #2749
 * B10, `Run_v8.json` until it went to version 9 on 2026-11-19, issue #2741 slice 3b, and `Run_v9.json` until it went
 * to version 10 the same day, issue #2725, and `Run_v10.json` until it went to version 11 on 2026-11-20, issue #2741
 * slice 5b, and `Run_v11.json` until it went to version 12 the same day, issue #2741 slice 6b, and `Run_v12.json` until it
 * went to version 13 on 2026-11-21, issue #2825, and `Run_v13.json` until it went to version 14 on 2026-11-22, issue #46,
 * and `Run_v14.json` until it went to version 15 the same day, issue #2741 slice 9, and `Run_v15.json` until it went to
 * version 16 the same day, issue #2838, and `Run_v16.json` until it went to version 17 the same day, issue #2840,
 * and `Run_v17.json` until it went to version 18 on 2026-11-24, issue #2848, and `Run_v18.json` until it went to
 * version 19 the same day, issue #51, and `Run_v19.json` until it went to version 20 on 2026-11-25, issue #2864, `Run_v20.json` until it went to version 21 the same day, issue #51 slice B4, `Run_v21.json` until it went to version 22 the same day, issue #51 slice B5, `Run_v22.json` until it went to version 23 on 2026-12-03, issue #3071, and the
 * fourteen hold the same values). Every value but one is not a default, so each is read and not re-defaulted; THE ONE IS `bEndedInAClear`, false, because the run it describes last came back
 * from a death -- on day 103, at 15 days, felling cities 17 and 23, which the summary lists -- and a fixture describes a
 * state play reaches. The test of the return line reads a true one. Prints "TRAVEL FILE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelCommittedFileTest,
	"Cataclysm.Travel.TheCommittedRunFileReadsIntoTheAwardTheClearAndTheDaysAwayItStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelCommittedFileTest::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("Run_v23.json would not load: %s -- %s"), FCataclysmSaveStorage::Describe(Result),
								 *Message));
		return false;
	}
	const FCataclysmDaysAway& Away = Read->LastDaysAway;

	AddInfo(FString::Printf(TEXT("TRAVEL FILE: version %d; award %.2f; clear day %d '%s' walk %d; days away %d to %d by a "
								 "clear %s, %d cities, %d fallen, %d surges bringing %d"),
							Read->SchemaVersion, Read->LastEmpirePointsAwarded, Read->LastClearDay,
							*Read->LastClearDungeonName, Read->LastClearWalkDays, Away.FromDay, Away.ToDay,
							Away.bEndedInAClear ? TEXT("YES") : TEXT("no"), Away.Cities.Num(), Away.Fallen.Num(),
							Away.Surges, Away.SurgeDungeons));

	TestEqual(TEXT("it says it is the current version"), Read->SchemaVersion,
			  UCataclysmRunSave::SchemaVersionNow); // Read from the record since issue #2741 slice 9.
	TestEqual(TEXT("the last award was 2.25 points"), Read->LastEmpirePointsAwarded, 2.25);
	TestEqual(TEXT("the last clear on day 80"), Read->LastClearDay, 80);
	TestEqual(TEXT("of the Horde dungeon on Bulwark (1,2)"), Read->LastClearDungeonName,
			  FString(TEXT("the Horde dungeon on Bulwark (1,2)")));
	TestEqual(TEXT("after a walk of 4 days"), Read->LastClearWalkDays, 4);
	TestEqual(TEXT("the last walk left on day 84"), Away.FromDay, 84);
	TestEqual(TEXT("and came back on day 118"), Away.ToDay, 118);
	TestFalse(TEXT("from a death"), Away.bEndedInAClear);
	if (TestEqual(TEXT("two cities lost something"), Away.Cities.Num(), 2))
	{
		TestEqual(TEXT("city 17 first"), Away.Cities[0].CityId, 17);
		TestEqual(TEXT("which lost 1000 defence"), Away.Cities[0].DefenceLost, 1000.0f);
		TestEqual(TEXT("and 5000 people"), Away.Cities[0].PopulationLost, 5000.0f);
		TestEqual(TEXT("and took 2 Void stacks"), Away.Cities[0].VoidStacksAdded, 2);
		TestEqual(TEXT("then city 23"), Away.Cities[1].CityId, 23);
		TestEqual(TEXT("which lost 750.5 defence"), Away.Cities[1].DefenceLost, 750.5f);
		TestEqual(TEXT("and 2400.25 people"), Away.Cities[1].PopulationLost, 2400.25f);
		TestEqual(TEXT("and took 1 Void stack"), Away.Cities[1].VoidStacksAdded, 1);
	}
	TestTrue(TEXT("cities 17 and 23 fell"), Away.Fallen == TArray<int32>({17, 23}));
	TestEqual(TEXT("one surge"), Away.Surges, 1);
	TestEqual(TEXT("bringing six dungeons"), Away.SurgeDungeons, 6);
	return true;
}

/**
 * A RUN FILE FROM BEFORE 2026-12-30 STILL LOADS: its days away hold no `VoidStacksAdded`, the field added without raising
 * the version, and it reads nought. The committed file with its two lines taken out stands for one.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTravelFileWithoutVoidStacksTest,
	"Cataclysm.Travel.ARunFileWhoseDaysAwayCountNoVoidStacksStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTravelFileWithoutVoidStacksTest::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	int32 Taken = 0;
	for (const TCHAR* Field : {TEXT("\"VoidStacksAdded\": 2"), TEXT("\"VoidStacksAdded\": 1")})
	{
		// WITH THE COMMA OF THE LINE BEFORE IT, whatever ends that line.
		const int32 At = Text.Find(Field, ESearchCase::CaseSensitive);
		const int32 Comma = At == INDEX_NONE ? INDEX_NONE
			: Text.Find(TEXT(","), ESearchCase::CaseSensitive, ESearchDir::FromEnd, At);
		if (Comma != INDEX_NONE)
		{
			Text.RemoveAt(Comma, At + FCString::Strlen(Field) - Comma);
			++Taken;
		}
	}
	if (!TestEqual(TEXT("set-up: both lines are taken out"), Taken, 2)
		|| !TestFalse(TEXT("set-up: none is left"), Text.Contains(TEXT("VoidStacksAdded"))))
	{
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("**the file loads**"), Read))
	{
		AddError(FString::Printf(TEXT("%s -- %s"), FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}
	if (TestEqual(TEXT("with its two cities"), Read->LastDaysAway.Cities.Num(), 2))
	{
		TestEqual(TEXT("which took no stacks"), Read->LastDaysAway.Cities[0].VoidStacksAdded, 0);
		TestEqual(TEXT("neither of them"), Read->LastDaysAway.Cities[1].VoidStacksAdded, 0);
		TestEqual(TEXT("CONTROL: what the file still states is read"), Read->LastDaysAway.Cities[0].DefenceLost, 1000.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------
// The play loop's log, issue #2733 slice 4
// ---------------------------------------------------------------------------

namespace CataclysmPlayLoopTest
{
	/** The PLAY LOOP lines said while it lives, in order, without their prefix. */
	struct FPlayLoopLines : public FOutputDevice
	{
		TArray<FString> Lines;

		FPlayLoopLines()
		{
			if (GLog)
			{
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FPlayLoopLines() override
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm")) && Line.StartsWith(FCataclysmPlayLoopLog::Prefix))
			{
				Lines.Add(Line.RightChop(FCString::Strlen(FCataclysmPlayLoopLog::Prefix)));
			}
		}

		const TArray<FString>& Said()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
	};

	/** Line `Index` of what was said, or a sentence saying there was none, so a short log fails on its words. */
	FString LineAt(const TArray<FString>& Said, int32 Index)
	{
		return Said.IsValidIndex(Index) ? Said[Index] : FString::Printf(TEXT("(no line %d)"), Index);
	}
}

/**
 * A walk to its last floor says each step in order -- the dungeon entered, the floor reached, the clear, the gold the
 * walk picked up -- and the capital, on arrival, says the walk's days away in its line, from the account the dungeon
 * level left on the game instance, and empties it; then one line for each dungeon standing. Prints "PLAY LOOP WALK".
 *
 * THE GOLD LINE IS FOURTH, after the clear, since issue #2742. This test read the capital's line fourth until then, and
 * the gold slice's first window (gold-1-w1, 2026-11-18) failed on it: the slice added the line and not this check.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlayLoopWalkTest,
	"Cataclysm.PlayLoop.AWalkToItsLastFloorIsLoggedStepByStepAndTheCapitalSaysTheDaysAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlayLoopWalkTest::RunTest(const FString&)
{
	using namespace CataclysmTravelTest;
	using namespace CataclysmPlayLoopTest;

	FPlayLoopLines Lines;
	FWalking Walking;
	ON_SCOPE_EXIT
	{
		if (Walking.Scene.Base.World)
		{
			Walking.Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
		Delete(Walking.RunSlot());
		Delete(Walking.CharacterSlot());
	};
	if (!BeginWalking(*this, Walking, /*bTheCataclysmsOwn=*/false))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Walking.Scene.Mode;
	const int32 Floors = Mode->EmpireDungeonFloors();
	const int32 OwedOnEntering = Walking.Run->DaysOwed();
	if (!TestTrue(TEXT("set-up: the walk reached the floor before the last"), Mode->GoToFloor(Floors - 1)))
	{
		return false;
	}
	const bool bDown = Mode->GoDownOneFloor();
	const int32 OwedOnTheLast = Walking.Run->DaysOwed();
	const int32 DayTheWalkLeft = Walking.Run->Day();
	Mode->GoDownOneFloor();
	const double Awarded = Walking.Run->LastEmpirePointsAwarded;
	const FString Away = Walking.Scene.Base.Instance->PlayLoopAwayAccount;
	const FGuid Carried = Walking.Scene.Base.Instance->PendingCharacterId;
	FArrived Arrived;
	const bool bArrived = ArriveInTheCapital(*this, Carried, Arrived, Away);
	const TArray<FString> Said = Lines.Said();

	AddInfo(FString::Printf(TEXT("PLAY LOOP WALK: %d lines: %s"), Said.Num(), *FString::Join(Said, TEXT(" | "))));

	const FString ClearOpening = FString::Printf(TEXT("cleared dungeon %d on day %d: +%s empire points; level "),
												 Walking.DungeonId, DayTheWalkLeft + OwedOnTheLast,
												 *UCataclysmEmpireMapLayout::EmpirePointsText(Awarded));
	const FString AwayOpening = FString::Printf(TEXT("while away, days %d to %d: "), DayTheWalkLeft,
												DayTheWalkLeft + OwedOnTheLast);
	TestTrue(TEXT("set-up: the last floor was reached by the stairs"), bDown);
	TestTrue(TEXT("set-up: the capital loaded the character"), bArrived && Arrived.bMapOpened);
	TestEqual(TEXT("first, the dungeon entered and what entering cost"), LineAt(Said, 0),
			  FCataclysmPlayLoopLog::EnteredLine(Walking.DungeonId, Floors, OwedOnEntering));
	TestEqual(TEXT("then the floor the stairs reached and what the walk owes by then"), LineAt(Said, 1),
			  FCataclysmPlayLoopLog::FloorLine(Walking.DungeonId, Floors, Floors, OwedOnTheLast));
	TestTrue(TEXT("then the clear: its day and its award"), LineAt(Said, 2).StartsWith(ClearOpening));
	TestTrue(TEXT("and back to the capital"), LineAt(Said, 2).EndsWith(TEXT(": back to the capital")));
	// THE BALANCE IS NOT CHECKED, only the gold picked up: the balance is the account record's, read from its slot.
	TestTrue(TEXT("then the walk's gold: none picked up on a walk that killed nothing"),
			 LineAt(Said, 3).StartsWith(FString::Printf(TEXT("dungeon %d's walk picked up 0 gold; "), Walking.DungeonId)));
	TestTrue(TEXT("the dungeon level left an account of the walk's days away"), Away.StartsWith(AwayOpening));
	TestTrue(TEXT("then the capital, on arrival"), LineAt(Said, 4).StartsWith(TEXT("in the capital on day ")));
	TestTrue(TEXT("saying the days away in its line"), !Away.IsEmpty() && LineAt(Said, 4).EndsWith(TEXT("; ") + Away));
	TestEqual(TEXT("and saying them once: the game instance holds them no longer"), Arrived.AwayLeft, FString());
	int32 NotStanding = 0;
	for (int32 Index = 5; Index < Said.Num(); ++Index)
	{
		NotStanding += Said[Index].StartsWith(TEXT("standing: dungeon ")) ? 0 : 1;
	}
	TestEqual(TEXT("then only the dungeons standing, one line each"), NotStanding, 0);
	return true;
}

/**
 * A death that ends a walk says the floor it fell on and the days it cost, and leaves an account of the days away that
 * names the dungeon its resolve took off the map, by the name it had before, and the city that resolve hit. Prints
 * "PLAY LOOP DEATH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlayLoopDeathTest,
	"Cataclysm.PlayLoop.ADeathThatEndsAWalkIsLoggedAndItsResolveIsInTheDaysAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlayLoopDeathTest::RunTest(const FString&)
{
	using namespace CataclysmTravelTest;
	using namespace CataclysmPlayLoopTest;

	FPlayLoopLines Lines;
	FWalking Walking;
	ON_SCOPE_EXIT
	{
		if (Walking.Scene.Base.World)
		{
			Walking.Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
		Delete(Walking.RunSlot());
		Delete(Walking.CharacterSlot());
	};
	if (!BeginWalking(*this, Walking, /*bTheCataclysmsOwn=*/false))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Walking.Scene.Mode;
	ACataclysmPlayerCharacter* Character = Walking.Scene.Base.Character;
	if (!TestTrue(TEXT("set-up: the walk went down a floor"), Mode->GoDownOneFloor()))
	{
		return false;
	}
	const int32 Floors = Mode->EmpireDungeonFloors();
	const int32 DayTheWalkLeft = Walking.Run->Day();
	const int32 Owed = Walking.Run->DaysOwed();
	const int32 Cost = Walking.Run->DeathDayCost();
	const FString NameBefore = Walking.Run->NameOfDungeon(Walking.DungeonId);
	const FCataclysmDungeon* Walked = Walking.Run->FindDungeon(Walking.DungeonId);
	const FCataclysmCity* HitCity = Walked ? Walking.Run->Map->Find(Walked->CityId) : nullptr;
	const FString HitCityName = HitCity ? HitCity->Name : FString(TEXT("NO CITY"));
	UCataclysmSkillEffects::ReduceHealthDirectly(Character, Character, 1000000.0f);
	if (!TestTrue(TEXT("set-up: the character died"), UCataclysmSkillEffects::IsDead(Character)))
	{
		return false;
	}
	Character->Revive();
	const FString Away = Walking.Scene.Base.Instance->PlayLoopAwayAccount;
	const TArray<FString> Said = Lines.Said();
	const FString EnteredOpening = FString::Printf(TEXT("entered dungeon %d, "), Walking.DungeonId);

	AddInfo(FString::Printf(TEXT("PLAY LOOP DEATH: %d lines: %s; the days away: %s"), Said.Num(),
							*FString::Join(Said, TEXT(" | ")), *Away));

	TestTrue(TEXT("first, the dungeon entered"), LineAt(Said, 0).StartsWith(EnteredOpening));
	TestEqual(TEXT("then floor 2"), LineAt(Said, 1), FCataclysmPlayLoopLog::FloorLine(Walking.DungeonId, 2, Floors, Owed));
	TestEqual(TEXT("then the death, on floor 2, and what it cost"), LineAt(Said, 2),
			  FCataclysmPlayLoopLog::DeathLine(Walking.DungeonId, 2, Floors, Cost));
	TestTrue(TEXT("then the walk's gold, after the death as after a clear (#2742)"),
			 LineAt(Said, 3).StartsWith(FString::Printf(TEXT("dungeon %d's walk picked up 0 gold; "), Walking.DungeonId)));
	TestTrue(TEXT("the account covers the walk's days and the death's"),
			 Away.StartsWith(FString::Printf(TEXT("while away, days %d to %d: "), DayTheWalkLeft,
											 DayTheWalkLeft + Owed + Cost)));
	TestTrue(TEXT("naming the dungeon its resolve took off the map, by the name it had"),
			 Away.Contains(FString::Printf(TEXT("dungeons resolved: %d (%s)"), Walking.DungeonId, *NameBefore)));
	TestTrue(TEXT("and the city that resolve hit"), Away.Contains(HitCityName + TEXT(" lost ")));
	return true;
}

/**
 * A dungeon whose saved modifiers name a row the table no longer holds loads, comes back on its floor, and that floor
 * runs, the name doing nothing. 2026-12-03: War's Battlefield Tactics became Siege Lines, and its key, which
 * `tools/generate_datatables.py` builds from the row's name, became `War_Siege_Lines`. A save made before then can hold
 * `War_Battlefield_Tactics` on a dungeon. The coordinating session ruled no save version bump: a key that finds no row
 * does nothing, which is what Battlefield Tactics did. Prints "LOAD OLD KEY".
 *
 * THE CONTROL is the Starvation Curse carried beside it, a row with a rule, whose stacks come back as saved: the floor's
 * rules ran on the loaded floor and only the name with no row did nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadKeyWithNoRowTest,
	"Cataclysm.SaveLoad.ADungeonWhoseSavedModifiersNameARowNoLongerInTheTableLoadsAndItsFloorRuns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadKeyWithNoRowTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	const FName OldKey(TEXT("War_Battlefield_Tactics"));
	const FName Starvation(Effects::StarvationCurseKey);
	TestEqual(TEXT("set-up: the old key is not a row with a rule"), static_cast<int32>(Effects::BuiltStateOf(OldKey)),
			  static_cast<int32>(ECataclysmModifierBuilt::NotBuilt));

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	int32 StacksSaved = -1;
	{
		FDungeonScene Scene = MakeDungeonScene();
		if (!TestTrue(TEXT("set-up: the saving dungeon world was built"), Scene.IsUsable()))
		{
			if (Scene.Base.World)
			{
				Scene.Base.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Base.Writer->BeginRun(Saved.RunId, Saved.CharacterId, Scene.Mode->DungeonName, Scene.Mode->FloorNumber);
		const int32 DungeonId = PlaceADungeonCarrying(*this, Scene, {OldKey, Starvation});
		if (!TestTrue(TEXT("set-up: a dungeon carrying the old key and the Starvation Curse was placed"),
					  DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the dungeon was entered"), Scene.Mode->EnterEmpireDungeon(DungeonId))
			|| !TestTrue(TEXT("set-up: the walk reached floor 2"), Scene.Mode->GoToFloor(2))
			|| !TestTrue(TEXT("set-up: the floor carries the old key"), Scene.Mode->FloorBrief.Modifiers.Contains(OldKey)))
		{
			return false;
		}
		const FCataclysmSavedWalk Walk = Scene.Mode->WalkStateNow();
		StacksSaved = Walk.StarvationCurseMovementStacks + Walk.StarvationCurseHealthStacks;
		if (!TestTrue(TEXT("set-up: the Starvation Curse gave stacks"), StacksSaved > 0))
		{
			return false;
		}
		Scene.Base.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character,
																			 Saved.CharacterId);
	const FCataclysmSavedWalk Walk = Scene.Mode->WalkStateNow();
	const int32 StacksAfter = Walk.StarvationCurseMovementStacks + Walk.StarvationCurseHealthStacks;
	const bool bCarried = Scene.Mode->FloorBrief.Modifiers.Contains(OldKey);
	int32 SiegePillars = 0;
	for (TActorIterator<ACataclysmFloorObstacle> It(Scene.Base.World); It; ++It)
	{
		SiegePillars += (IsValid(*It) && It->RowKey() == FName(Effects::SiegeLinesKey)) ? 1 : 0;
	}

	AddInfo(FString::Printf(TEXT("LOAD OLD KEY: %s (%s); floor %d; the old key %s; %d Siege Lines pillars; %d stacks "
								 "saved, %d after the load"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Scene.Mode->FloorNumber,
							bCarried ? TEXT("carried") : TEXT("NOT CARRIED"), SiegePillars, StacksSaved, StacksAfter));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("on the floor it was saved on"), Scene.Mode->FloorNumber, 2);
	TestTrue(TEXT("the loaded floor still carries the old key"), bCarried);
	TestEqual(TEXT("which raised nothing: no Siege Lines pillar stands"), SiegePillars, 0);
	TestEqual(TEXT("and the floor panel has no line for it"),
			  Scene.Mode->LiveCountsForTheFloor().Contains(OldKey) ? 1 : 0, 0);
	TestEqual(TEXT("CONTROL: the Starvation Curse's stacks came back as saved"), StacksAfter, StacksSaved);

	// AND THE FLOOR RUNS: beaten as play beats it, and left by its stairs' way to the next floor.
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Scene.Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}
	TestTrue(TEXT("the floor ran eight beats and the next floor was reached"), Scene.Mode->GoToFloor(3));
	TestTrue(TEXT("which carries the old key too, doing nothing"), Scene.Mode->FloorBrief.Modifiers.Contains(OldKey));
	return true;
}


// ==========================================================================
// Minions, gadgets and traps come back on a load. The owner's ruling of 2026-12-04, "Keep them (Recommended)": "On a
// load in a dungeon, gadgets and summoned minions come back where they stood, with their health and the Fervour they
// hold, as thralls already do. Quitting then costs you nothing."
// ==========================================================================

namespace CataclysmMinionSaveTest
{
	/** Room in the player's Fervour pool for every reserve these tests hold, and the pool full. */
	void RoomForTheMinionsFervour(ACataclysmPlayerCharacter& Player)
	{
		if (UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Player))
		{
			Abilities->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			Abilities->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
		}
	}

	/** One minion's maximum and health, as text, so two can be compared in one line. */
	FString MinionFigures(const AActor& Minion)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Minion);
		return FString::Printf(
			TEXT("max %.1f health %.1f"),
			Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f,
			Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f);
	}

	/** Its health set to `Share` of its maximum. */
	void HurtMinionTo(ACataclysmMinion& Minion, float Share)
	{
		if (UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Minion))
		{
			Abilities->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealthAttribute(),
				Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Share);
		}
	}

	/** The minion of `TypeName` standing within 1 cm of `Where` on the flat, or null. */
	ACataclysmMinion* MinionOfTypeAt(UWorld& World, const FString& TypeName, const FVector& Where)
	{
		for (TActorIterator<ACataclysmMinion> It(&World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->TypeName == TypeName
				&& FVector::Dist2D(It->GetActorLocation(), Where) < 1.0f)
			{
				return *It;
			}
		}
		return nullptr;
	}

	int32 MinionsStanding(UWorld& World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmMinion> It(&World); It; ++It)
		{
			Count += (IsValid(*It) && !It->IsActorBeingDestroyed()) ? 1 : 0;
		}
		return Count;
	}

	/** What the saving world held, for the loaded one to be compared with. */
	struct FMinionsSaved
	{
		FVector TurretAt = FVector::ZeroVector;
		FVector ImpAt = FVector::ZeroVector;
		FVector TrapAt = FVector::ZeroVector;
		FVector DestroyedAt = FVector::ZeroVector;
		FString TurretFigures;
		FString ImpFigures;
		float Reserve = -1.0f;
		float ImpLifeLeft = -1.0f;
		float TrapLifeLeft = -1.0f;
		float TrapSecondsToArm = -1.0f;
		int32 Written = -1;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsComeBackTest,
	"Cataclysm.SaveLoad.GadgetsMinionsAndTrapsComeBackWithTheirHealthPlaceReserveAndTimeLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Saved inside a dungeon: a Bolt Turret at 60% health holding 5 Fervour, which never expires; an imp at half health
 * holding 7, with 12 of its 30 seconds left; a skill trap holding 3, unarmed with 5 seconds to arm and 20 to live. After
 * the load each stands within 1 cm of where it stood, commanded by the player, with its maximum and health, and the
 * player holds the same Fervour back. The imp has 12 seconds left, not a fresh 30. CONTROL: a second turret, holding 4,
 * destroyed before the save, does not come back and holds nothing. Prints "MINION LOAD".
 */
bool FCataclysmMinionsComeBackTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmMinionSaveTest;

	FMinionsSaved Kept;
	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	const bool bSaved = SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved,
		ECataclysmType::None, [this, &Kept](FDungeonScene& Scene)
	{
		ACataclysmPlayerCharacter& Player = *Scene.Base.Character;
		RoomForTheMinionsFervour(Player);
		const FVector At = Player.GetActorLocation();

		ACataclysmMinion* Turret = ACataclysmMinion::Spawn(&Player, At + FVector(300.0f, 0.0f, 0.0f), 1.0f, false,
														   TEXT("BoltTurret"));
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(&Player, At + FVector(0.0f, 300.0f, 0.0f), 30.0f, false,
														TEXT("Imp"));
		ACataclysmMinion* Trap = ACataclysmMinion::Spawn(&Player, At + FVector(-300.0f, 0.0f, 0.0f), 20.0f, false,
														 FString(ACataclysmMinion::SkillTrapTypeName));
		ACataclysmMinion* Doomed = ACataclysmMinion::Spawn(&Player, At + FVector(0.0f, -300.0f, 0.0f), 1.0f, false,
														   TEXT("BoltTurret"));
		if (!TestNotNull(TEXT("set-up: a turret"), Turret) || !TestNotNull(TEXT("set-up: an imp"), Imp)
			|| !TestNotNull(TEXT("set-up: a skill trap"), Trap) || !TestNotNull(TEXT("set-up: a second turret"), Doomed))
		{
			return false;
		}
		Turret->SetLifeSpan(0.0f);
		Doomed->SetLifeSpan(0.0f);
		HurtMinionTo(*Turret, 0.6f);
		HurtMinionTo(*Imp, 0.5f);
		Imp->SetLifeSpan(12.0f); // 18 of its 30 seconds spent.
		Trap->SkillTrapSlot = ECataclysmAbilitySlot::Special;
		Trap->SetLifeSpan(20.0f);
		Trap->BeginSkillTrapArming(5.0f);
		UCataclysmCommand::HoldReserve(&Player, Turret, 5.0f);
		UCataclysmCommand::HoldReserve(&Player, Imp, 7.0f);
		UCataclysmCommand::HoldReserve(&Player, Trap, 3.0f);
		UCataclysmCommand::HoldReserve(&Player, Doomed, 4.0f);
		TestEqual(TEXT("set-up: four hold 19 Fervour back"), UCataclysmCommand::ReservedFervourOf(&Player), 19.0f, 0.001f);
		Kept.DestroyedAt = Doomed->GetActorLocation();
		Doomed->Destroy();

		Kept.TurretAt = Turret->GetActorLocation();
		Kept.ImpAt = Imp->GetActorLocation();
		Kept.TrapAt = Trap->GetActorLocation();
		Kept.TurretFigures = MinionFigures(*Turret);
		Kept.ImpFigures = MinionFigures(*Imp);
		Kept.Reserve = UCataclysmCommand::ReservedFervourOf(&Player);
		Kept.ImpLifeLeft = Imp->GetLifeSpan();
		Kept.TrapLifeLeft = Trap->GetLifeSpan();
		Kept.TrapSecondsToArm = Trap->SkillTrapArmsAtAgeSeconds - Trap->GetGameTimeSinceCreation();
		return TestEqual(TEXT("set-up: the three left hold 15 back"), Kept.Reserve, 15.0f, 0.001f);
	});
	if (!bSaved)
	{
		return false;
	}
	if (const UCataclysmRunSave* Written = Read<UCataclysmRunSave>(Saved.RunSlot()))
	{
		Kept.Written = Written->Floor.Minions.Num();
	}

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForTheMinionsFervour(*Scene.Base.Character);
	TestEqual(TEXT("CONTROL: before the load nothing is standing"), MinionsStanding(*Scene.Base.World), 0);

	const FCataclysmLoadReport Report =
		FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character, Saved.CharacterId);
	UWorld& World = *Scene.Base.World;
	ACataclysmPlayerCharacter* Player = Scene.Base.Character;
	ACataclysmMinion* Turret = MinionOfTypeAt(World, TEXT("BoltTurret"), Kept.TurretAt);
	ACataclysmMinion* Imp = MinionOfTypeAt(World, TEXT("Imp"), Kept.ImpAt);
	ACataclysmMinion* Trap = MinionOfTypeAt(World, FString(ACataclysmMinion::SkillTrapTypeName), Kept.TrapAt);
	ACataclysmMinion* Doomed = MinionOfTypeAt(World, TEXT("BoltTurret"), Kept.DestroyedAt);
	const float ReserveAfter = UCataclysmCommand::ReservedFervourOf(Player);

	AddInfo(FString::Printf(
		TEXT("MINION LOAD: %s (%s); %d written, %d restored, %d standing; turret %s (saved %s, loaded %s); imp %s "
			 "(saved %s, loaded %s, life %.2f saved %.2f loaded); trap %s (life %.2f saved %.2f loaded, %.2f s to arm "
			 "saved); reserve %.1f saved, %.1f loaded; destroyed turret %s"),
		FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Kept.Written, Report.MinionsRestored,
		MinionsStanding(World), Turret ? TEXT("back") : TEXT("NOT BACK"), *Kept.TurretFigures,
		Turret ? *MinionFigures(*Turret) : TEXT("-"), Imp ? TEXT("back") : TEXT("NOT BACK"), *Kept.ImpFigures,
		Imp ? *MinionFigures(*Imp) : TEXT("-"), Kept.ImpLifeLeft, Imp ? Imp->GetLifeSpan() : -1.0f,
		Trap ? TEXT("back") : TEXT("NOT BACK"), Kept.TrapLifeLeft, Trap ? Trap->GetLifeSpan() : -1.0f,
		Kept.TrapSecondsToArm, Kept.Reserve, ReserveAfter, Doomed ? TEXT("BACK") : TEXT("not back")));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("the save wrote the three standing"), Kept.Written, 3);
	TestEqual(TEXT("and the load put the three back"), Report.MinionsRestored, 3);
	if (!TestNotNull(TEXT("the turret stands where it stood"), Turret)
		|| !TestNotNull(TEXT("the imp stands where it stood"), Imp)
		|| !TestNotNull(TEXT("the trap stands where it stood"), Trap))
	{
		return false;
	}
	for (ACataclysmMinion* Back : {Turret, Imp, Trap})
	{
		TestTrue(FString::Printf(TEXT("%s is commanded by the player"), *Back->TypeName),
				 UCataclysmCommand::CommanderOf(Back) == Player);
		TestTrue(FString::Printf(TEXT("%s is on the player's side"), *Back->TypeName),
				 Back->GetGenericTeamId() == UCataclysmTeams::TeamOf(Player));
	}
	TestEqual(TEXT("the turret has the maximum and health it had"), MinionFigures(*Turret), Kept.TurretFigures);
	TestEqual(TEXT("the imp has the maximum and health it had"), MinionFigures(*Imp), Kept.ImpFigures);
	TestEqual(TEXT("the turret still never expires"), Turret->GetLifeSpan(), 0.0f, 0.001f);
	TestFalse(TEXT("and it does not unfold a second time before it shoots"), Turret->IsStillRising());
	TestEqual(TEXT("the imp has the 12 seconds it had left, not a fresh 30"), Imp->GetLifeSpan(), Kept.ImpLifeLeft, 0.1f);
	TestEqual(TEXT("the trap has the time it had left"), Trap->GetLifeSpan(), Kept.TrapLifeLeft, 0.1f);
	TestEqual(TEXT("the trap is still the Special slot's"), static_cast<int32>(Trap->SkillTrapSlot),
			  static_cast<int32>(ECataclysmAbilitySlot::Special));
	TestFalse(TEXT("the trap is not armed yet"), Trap->bSkillTrapArmed);
	TestEqual(TEXT("and arms when it would have"), Trap->SkillTrapArmsAtAgeSeconds - Trap->GetGameTimeSinceCreation(),
			  Kept.TrapSecondsToArm, 0.1f);
	TestEqual(TEXT("the player holds back the Fervour it held"), ReserveAfter, Kept.Reserve, 0.001f);
	TestNull(TEXT("CONTROL: the turret destroyed before the save did not come back"), Doomed);
	TestEqual(TEXT("CONTROL: and nothing else stands"), MinionsStanding(World), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionsComeBackOutsideADungeonTest,
	"Cataclysm.SaveLoad.AMinionSavedOutsideADungeonComesBackToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The other load path, a floor outside a dungeon (`FCataclysmSaveApply::FloorInto`), as a thrall comes back on both:
 * the coordinating session's judgement of 2026-12-04 on the owner's "as thralls already do". An imp at half health
 * holding 7 Fervour comes back where it stood with both. CONTROL: the loading world has no minion before the load.
 */
bool FCataclysmMinionsComeBackOutsideADungeonTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmMinionSaveTest;

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FVector ImpAt = FVector::ZeroVector;
	FString ImpFigures;
	float Reserve = -1.0f;
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(TEXT("Sandbox")), 1);

		RoomForTheMinionsFervour(*Scene.Character);
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Scene.Character, Scene.Character->GetActorLocation() + FVector(0.0f, 300.0f, 0.0f), 30.0f, false, TEXT("Imp"));
		if (!TestNotNull(TEXT("set-up: an imp"), Imp))
		{
			return false;
		}
		HurtMinionTo(*Imp, 0.5f);
		UCataclysmCommand::HoldReserve(Scene.Character, Imp, 7.0f);
		ImpAt = Imp->GetActorLocation();
		ImpFigures = MinionFigures(*Imp);
		Reserve = UCataclysmCommand::ReservedFervourOf(Scene.Character);
		Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		WaitForSlot(Saved.RunSlot());
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForTheMinionsFervour(*Scene.Character);
	TestEqual(TEXT("CONTROL: before the load nothing is standing"), MinionsStanding(*Scene.World), 0);

	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																			 Saved.CharacterId);
	ACataclysmMinion* Imp = MinionOfTypeAt(*Scene.World, TEXT("Imp"), ImpAt);
	AddInfo(FString::Printf(TEXT("MINION LOAD OUTSIDE: %s (%s); %d restored; imp %s, saved %s, loaded %s; reserve %.1f "
								 "saved, %.1f loaded"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Report.MinionsRestored,
							Imp ? TEXT("back") : TEXT("NOT BACK"), *ImpFigures, Imp ? *MinionFigures(*Imp) : TEXT("-"),
							Reserve, UCataclysmCommand::ReservedFervourOf(Scene.Character)));
	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("one minion was put back"), Report.MinionsRestored, 1);
	if (!TestNotNull(TEXT("the imp stands where it stood"), Imp))
	{
		return false;
	}
	TestTrue(TEXT("commanded by the player"), UCataclysmCommand::CommanderOf(Imp) == Scene.Character);
	TestEqual(TEXT("with the maximum and health it had"), MinionFigures(*Imp), ImpFigures);
	TestEqual(TEXT("and the player holds back the Fervour it held"),
			  UCataclysmCommand::ReservedFervourOf(Scene.Character), Reserve, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRelinkTest,
	"Cataclysm.SaveLoad.ALoadedMinionRejoinsItsHeldSkillAndComesBackWithoutOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `FCataclysmSaveApply::MinionInto` re-links an imp to the summon skill that made it when the player holds that skill:
 * the skill is its `SummonedBy`, and it is in the skill's `Minions`. An imp whose skill the player does not hold comes
 * back all the same, linked to no skill, with its reserve (ruled by the coordinating session, 2026-12-04).
 */
bool FCataclysmMinionRelinkTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmMinionSaveTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForTheMinionsFervour(*Scene.Character);

	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Scene.Character));
	const FGameplayAbilitySpecHandle Handle = System ? System->GiveAbilityInSlot(
		UCataclysmSummonSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Scene.Character)
		: FGameplayAbilitySpecHandle();
	FGameplayAbilitySpec* Spec = System ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmSummonSkill* Skill = Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the player holds a summon skill"), Skill))
	{
		return false;
	}
	Skill->SkillRow = FName(TEXT("Test_Minion_Relink_Summon"));

	FCataclysmSavedMinion Held;
	Held.TypeName = TEXT("Imp");
	Held.Location = Scene.Character->GetActorLocation() + FVector(0.0f, 300.0f, 0.0f);
	Held.MaxHealth = 80.0f;
	Held.Health = 50.0f;
	Held.LifeSecondsLeft = 10.0f;
	Held.ReservedFervour = 6.0f;
	Held.SummoningSkillRow = Skill->SkillRow;

	FCataclysmSavedMinion NotHeld = Held;
	NotHeld.Location = Scene.Character->GetActorLocation() + FVector(0.0f, -300.0f, 0.0f);
	NotHeld.SummoningSkillRow = FName(TEXT("Test_Minion_Relink_A_Skill_Not_Held"));

	ACataclysmMinion* Linked = FCataclysmSaveApply::MinionInto(*Scene.World, Held, *Scene.Character);
	ACataclysmMinion* Unlinked = FCataclysmSaveApply::MinionInto(*Scene.World, NotHeld, *Scene.Character);
	AddInfo(FString::Printf(TEXT("MINION RELINK: held %s, %s, in its list %s; not held %s, %s; reserve %.1f"),
							Linked ? TEXT("back") : TEXT("NOT BACK"),
							Linked && Linked->SummonedBy.Get() == Skill ? TEXT("summoned by the skill") : TEXT("NOT LINKED"),
							Linked && Skill->Minions.Contains(Linked) ? TEXT("yes") : TEXT("NO"),
							Unlinked ? TEXT("back") : TEXT("NOT BACK"),
							Unlinked && !Unlinked->SummonedBy.IsValid() ? TEXT("linked to nothing") : TEXT("LINKED"),
							UCataclysmCommand::ReservedFervourOf(Scene.Character)));
	if (!TestNotNull(TEXT("the imp of the held skill came back"), Linked)
		|| !TestNotNull(TEXT("the imp of a skill not held came back too"), Unlinked))
	{
		return false;
	}
	TestTrue(TEXT("the held skill is the one that summoned it"), Linked->SummonedBy.Get() == Skill);
	TestTrue(TEXT("and it is in the skill's list"), Skill->Minions.Contains(Linked));
	TestEqual(TEXT("with the health it was saved with"), MinionFigures(*Linked), FString(TEXT("max 80.0 health 50.0")));
	TestFalse(TEXT("CONTROL: the other is linked to no skill"), Unlinked->SummonedBy.IsValid());
	TestFalse(TEXT("CONTROL: and is not in the held skill's list"), Skill->Minions.Contains(Unlinked));
	TestEqual(TEXT("both hold their Fervour back"), UCataclysmCommand::ReservedFervourOf(Scene.Character), 12.0f,
			  0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionOlderFileTest,
	"Cataclysm.SaveLoad.AFloorRecordWrittenBeforeMinionsWereSavedReadsBackWithNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * NO VERSION BUMP: a floor record written before minions were saved has no minion list, and reads back as an empty one
 * with everything else it held. The record is converted to the save's JSON as the storage does (fields marked for
 * saving only), the minion list is taken out, and it is read back. CONTROL: the JSON did hold the list before it was
 * taken out, and the same JSON read back with it keeps the minion.
 */
bool FCataclysmMinionOlderFileTest::RunTest(const FString&)
{
	FCataclysmSavedFloor Written;
	Written.Floor = 4;
	Written.Creatures.AddDefaulted();
	Written.Creatures[0].ArchetypeRow = FName(TEXT("Brute"));
	Written.Minions.AddDefaulted();
	Written.Minions[0].TypeName = TEXT("Imp");

	const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	if (!TestTrue(TEXT("set-up: the floor record became JSON"),
				  FJsonObjectConverter::UStructToJsonObject(FCataclysmSavedFloor::StaticStruct(), &Written, Json,
															CPF_SaveGame, 0)))
	{
		return false;
	}

	FCataclysmSavedFloor WithTheList;
	FJsonObjectConverter::JsonObjectToUStruct(Json, FCataclysmSavedFloor::StaticStruct(), &WithTheList, CPF_SaveGame, 0);
	TestEqual(TEXT("CONTROL: read back with the list, the minion is there"), WithTheList.Minions.Num(), 1);

	TArray<FString> MinionKeys;
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Json->Values)
	{
		if (Field.Key.Equals(TEXT("Minions"), ESearchCase::IgnoreCase))
		{
			MinionKeys.Add(Field.Key);
		}
	}
	TestEqual(TEXT("CONTROL: the JSON held one minion list"), MinionKeys.Num(), 1);
	for (const FString& Key : MinionKeys)
	{
		Json->RemoveField(Key);
	}

	FCataclysmSavedFloor Older;
	const bool bRead =
		FJsonObjectConverter::JsonObjectToUStruct(Json, FCataclysmSavedFloor::StaticStruct(), &Older, CPF_SaveGame, 0);
	AddInfo(FString::Printf(TEXT("OLDER FLOOR RECORD: read %s; floor %d; %d creatures; %d minions"),
							bRead ? TEXT("yes") : TEXT("NO"), Older.Floor, Older.Creatures.Num(), Older.Minions.Num()));
	TestTrue(TEXT("the record without the list reads back"), bRead);
	TestEqual(TEXT("with no minions"), Older.Minions.Num(), 0);
	TestEqual(TEXT("and the floor it held"), Older.Floor, 4);
	TestEqual(TEXT("and its creature"), Older.Creatures.Num(), 1);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionArmyMarkLoadTest,
	"Cataclysm.SaveLoad.APermanentDeathMinionComesBackWithItsHealthAndItsArmyMark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Barrow Guard made permanent and marked as a Death summon's (`UCataclysmNecromancerArmy::MakePermanent`, `NoteMadeBy`),
 * hurt to 70%, saved inside a dungeon and loaded: it comes back with the maximum and health it had and its army mark's
 * four fields, and the mark's health rule (`HealthStep`) then changes nothing. RAISED AT 60% OF ITS ROW since 2026-12-21,
 * as Exhume's two Bone Reapers are (`RaiseAtAShareOfItsRow`), and as one of two sharing a reserve: the two shares, its
 * blow and between how many its reserve is shared come back too, and so does the rarity it took from the remains it was
 * raised on (Grave Robber). CONTROL: the same record put back with
 * the mark's `HealthFromRows` at nought, as a mark made fresh holds it, is rewritten by `HealthStep`, its maximum raised
 * by 60% of its whole type health again, the share it was raised at. That is why the mark's fields are saved. Prints
 * "ARMY MARK LOAD".
 */
bool FCataclysmMinionArmyMarkLoadTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmMinionSaveTest;

	FVector GuardAt = FVector::ZeroVector;
	FString GuardFigures;
	bool bSavedRaised = false;
	bool bSavedKeptLive = false;
	float SavedTypeHealth = -1.0f;
	float SavedFromRows = -1.0f;
	float SavedBlow = -1.0f;
	FSavedInADungeon Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	const bool bSaved = SaveInADungeon(*this, /*bDies=*/false, /*bWithTheGuide=*/false, /*Floor=*/2, Saved,
		ECataclysmType::None, [&](FDungeonScene& Scene)
	{
		ACataclysmPlayerCharacter& Player = *Scene.Base.Character;
		RoomForTheMinionsFervour(Player);
		ACataclysmMinion* Guard = ACataclysmMinion::Spawn(&Player, Player.GetActorLocation() + FVector(300.0f, 0.0f, 0.0f),
														  1.0f, false, TEXT("BarrowGuard"));
		if (!TestNotNull(TEXT("set-up: a Barrow Guard"), Guard))
		{
			return false;
		}
		UCataclysmNecromancerArmy::MakePermanent(Guard);
		FGameplayTagContainer DeathTags;
		DeathTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Element.Death"))));
		UCataclysmNecromancerArmy::NoteMadeBy(Guard, DeathTags);
		const UCataclysmArmyMark* Mark = UCataclysmArmyMark::Of(Guard);
		if (!TestNotNull(TEXT("set-up: it carries an army mark"), Mark)
			|| !TestTrue(TEXT("set-up: whose health is kept live"), Mark->bHealthKeptLive)
			|| !TestTrue(TEXT("set-up: and which says it rose from the dead"), Mark->bRaisedFromTheDead))
		{
			return false;
		}
		UCataclysmNecromancerArmy::RaiseAtAShareOfItsRow(Guard, 0.6f, 0.6f);
		UCataclysmArmyMark::On(Guard)->RaisedAtRarityStep = 3;
		SavedBlow = Guard->OwnDamagePerHit;
		if (!TestTrue(TEXT("set-up: raised at a share of its row, which its mark keeps"),
					  Mark->HealthShare == 0.6f && Mark->DamageShare == 0.6f && SavedBlow > 0.0f))
		{
			return false;
		}
		UCataclysmArmyMark::On(Guard)->ReserveSharedBetween = 2.0f;
		HurtMinionTo(*Guard, 0.7f);
		UCataclysmCommand::HoldReserve(&Player, Guard, 10.0f);
		GuardAt = Guard->GetActorLocation();
		GuardFigures = MinionFigures(*Guard);
		bSavedRaised = Mark->bRaisedFromTheDead;
		bSavedKeptLive = Mark->bHealthKeptLive;
		SavedTypeHealth = Mark->TypeHealth;
		SavedFromRows = Mark->HealthFromRows;
		return true;
	});
	if (!bSaved)
	{
		return false;
	}
	const UCataclysmRunSave* Written = Read<UCataclysmRunSave>(Saved.RunSlot());
	if (!TestNotNull(TEXT("set-up: the run record was read back"), Written)
		|| !TestEqual(TEXT("set-up: it holds the one minion"), Written->Floor.Minions.Num(), 1))
	{
		return false;
	}
	FCataclysmSavedMinion FreshMark = Written->Floor.Minions[0];
	FreshMark.HealthFromRows = 0.0f;
	FreshMark.Location = GuardAt + FVector(0.0f, 400.0f, 0.0f);

	FDungeonScene Scene = MakeDungeonScene();
	if (!TestTrue(TEXT("set-up: the loading dungeon world was built"), Scene.IsUsable()))
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForTheMinionsFervour(*Scene.Base.Character);

	const FCataclysmLoadReport Report =
		FCataclysmSaveLoad::CharacterAndRun(*Scene.Base.World, *Scene.Base.Character, Saved.CharacterId);
	ACataclysmMinion* Guard = MinionOfTypeAt(*Scene.Base.World, TEXT("BarrowGuard"), GuardAt);
	const UCataclysmArmyMark* Mark = Guard ? UCataclysmArmyMark::Of(Guard) : nullptr;
	const FString LoadedFigures = Guard ? MinionFigures(*Guard) : FString(TEXT("-"));
	if (Guard)
	{
		UCataclysmNecromancerArmy::HealthStep(Guard);
	}
	const FString AfterTheStep = Guard ? MinionFigures(*Guard) : FString(TEXT("-"));

	ACataclysmMinion* Control = FCataclysmSaveApply::MinionInto(*Scene.Base.World, FreshMark, *Scene.Base.Character);
	const FString ControlLoaded = Control ? MinionFigures(*Control) : FString(TEXT("-"));
	if (Control)
	{
		UCataclysmNecromancerArmy::HealthStep(Control);
	}
	const FString ControlAfterTheStep = Control ? MinionFigures(*Control) : FString(TEXT("-"));

	AddInfo(FString::Printf(
		TEXT("ARMY MARK LOAD: %s (%s); %d restored; guard %s, saved %s, loaded %s, after the step %s; mark %s raised %s "
			 "kept live %s type health %.1f (saved %.1f) from rows %.1f (saved %.1f); CONTROL with from rows 0: loaded %s, "
			 "after the step %s"),
		FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, Report.MinionsRestored,
		Guard ? TEXT("back") : TEXT("NOT BACK"), *GuardFigures, *LoadedFigures, *AfterTheStep,
		Mark ? TEXT("present") : TEXT("ABSENT"), Mark && Mark->bRaisedFromTheDead ? TEXT("yes") : TEXT("NO"),
		Mark && Mark->bHealthKeptLive ? TEXT("yes") : TEXT("NO"), Mark ? Mark->TypeHealth : -1.0f, SavedTypeHealth,
		Mark ? Mark->HealthFromRows : -1.0f, SavedFromRows, *ControlLoaded, *ControlAfterTheStep));

	TestEqual(TEXT("the load put the character and its run back"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	if (!TestNotNull(TEXT("the Barrow Guard stands where it stood"), Guard)
		|| !TestNotNull(TEXT("carrying its army mark"), Mark))
	{
		return false;
	}
	TestEqual(TEXT("with the maximum and health it had"), LoadedFigures, GuardFigures);
	TestEqual(TEXT("its mark says it rose from the dead, as it did"), Mark->bRaisedFromTheDead, bSavedRaised);
	TestEqual(TEXT("and that its health is kept live"), Mark->bHealthKeptLive, bSavedKeptLive);
	TestEqual(TEXT("from the type health it had"), Mark->TypeHealth, SavedTypeHealth, 0.01f);
	TestEqual(TEXT("and the part its summoner's rows gave"), Mark->HealthFromRows, SavedFromRows, 0.01f);
	TestEqual(TEXT("and the share of its row's health it was raised with"), Mark->HealthShare, 0.6f, 0.001f);
	TestEqual(TEXT("and of its blow"), Mark->DamageShare, 0.6f, 0.001f);
	TestEqual(TEXT("and the rarity its remains gave it, which prices its reserve"), Mark->RaisedAtRarityStep, 3);
	TestEqual(TEXT("which is the blow it had"), Guard->OwnDamagePerHit, SavedBlow, 0.01f);
	TestEqual(TEXT("and between how many its reserve is shared"), Mark->ReserveSharedBetween, 2.0f, 0.001f);
	TestEqual(TEXT("so the mark's health rule changes nothing"), AfterTheStep, GuardFigures);
	TestTrue(TEXT("it still carries Minion.Permanent"), UCataclysmNecromancerArmy::IsPermanentMinion(Guard));
	if (TestNotNull(TEXT("CONTROL: the record with the mark's rows at nought was put back"), Control))
	{
		TestEqual(TEXT("CONTROL: it came back with the same figures"), ControlLoaded, GuardFigures);
		TestNotEqual(TEXT("CONTROL: and the mark's health rule then rewrites them"), ControlAfterTheStep, GuardFigures);
	}
	return true;
}


namespace CataclysmMinionTrapRowTest
{
	/** A trap row's fields a cast reads, as text, so the restored row and a placing's row are compared in one line. */
	FString TrapRowText(const FCataclysmWeaponSkill& Row)
	{
		return FString::Printf(
			TEXT("%s/%s shape %d slot %d tags %d damage %.1f crit %.1f radius %.1f angle %.1f targets %d trigger %.1f "
				 "arming %.2f life %.1f each %d ailment %s places %d"),
			*Row.RowName.ToString(), *Row.Name, static_cast<int32>(Row.Shape), static_cast<int32>(Row.Slot),
			Row.Tags.Num(), Row.DamagePercent, Row.CritChancePercent, Row.Params.RadiusCm, Row.Params.AngleDegrees,
			Row.Params.MaxTargets, Row.Params.TrapTriggerRadiusCm, Row.Params.TrapArmingSeconds,
			Row.Params.TrapLifeSeconds, Row.Params.bTrapStrikesEach ? 1 : 0, *Row.Params.Ailment,
			Row.Params.bPlacesTrap ? 1 : 0);
	}

	/** The table's skill of `RowName` among the weapon's, through the weapon's lookup rather than `SkillOfRow`. */
	bool WeaponsSkillOfRow(const UDataTable* Table, const FString& WeaponType, FName RowName, FCataclysmWeaponSkill& Out)
	{
		for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::SkillsFor(Table, WeaponType, TEXT("War")))
		{
			if (Skill.RowName == RowName)
			{
				Out = Skill;
				return true;
			}
		}
		return false;
	}

	/** The row a trap holds when the skill of `Skill`, stamped as a grant stamps it, places or leaves one in `Slot`. */
	FString PlacingsRow(const FCataclysmWeaponSkill& Skill, bool bLeftTrap, ECataclysmAbilitySlot Slot)
	{
		const TSubclassOf<UCataclysmGameplayAbility> Class = UCataclysmWeaponSkills::TemplateFor(Skill.Shape);
		UCataclysmSkillTemplate* Template =
			Class ? NewObject<UCataclysmSkillTemplate>(GetTransientPackage(), Class.Get()) : nullptr;
		if (!Template)
		{
			return TEXT("-");
		}
		UCataclysmWeaponSkills::StampOnto(*Template, Skill);
		FCataclysmWeaponSkill Row = bLeftTrap ? Template->RowForALeftTrap() : Template->RowForItsTrap();
		Row.Slot = Slot; // As `ACataclysmMinion::PlaceRowTrap` holds it.
		Row.Params.bPlacesTrap = false;
		return TrapRowText(Row);
	}

	bool HoldsASkillOfRow(const ACataclysmPlayerCharacter& Player, FName Row)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Player);
		for (const FGameplayAbilitySpec& Spec : Abilities ? Abilities->GetActivatableAbilities()
														   : TArray<FGameplayAbilitySpec>())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionTrapRowLoadTest,
	"Cataclysm.SaveLoad.ATrapCastingItsSkillsRowComesBackWithThatRowWhenTheSkillIsNotHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `FCataclysmSaveApply::MinionInto` puts back a trap that casts its skill's own row with the player holding NO skill of
 * that row, rebuilding the row from the weapon-skills table by its saved name: Proximity Mine's trap
 * (`War_Dagger_Special`, a trap skill's own) and Grapple's trip mine (`War_Crossbow_Movement`, the blast a move leaves).
 * Each holds the row a placing by that skill, stamped as a grant stamps it, would have given it. CONTROL: a record naming
 * a row the table does not hold is not put back and holds nothing. Prints "TRAP ROW LOAD".
 */
bool FCataclysmMinionTrapRowLoadTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmMinionSaveTest;
	using namespace CataclysmMinionTrapRowTest;

	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FName MineRow(TEXT("War_Dagger_Special"));
	const FName GrappleRow(TEXT("War_Crossbow_Movement"));
	FCataclysmWeaponSkill Mine;
	FCataclysmWeaponSkill Grapple;
	if (!TestNotNull(TEXT("set-up: the weapon-skills table"), Table)
		|| !TestTrue(TEXT("set-up: Proximity Mine's row"), WeaponsSkillOfRow(Table, TEXT("Dagger"), MineRow, Mine))
		|| !TestTrue(TEXT("set-up: Grapple's row"), WeaponsSkillOfRow(Table, TEXT("Crossbow"), GrappleRow, Grapple))
		|| !TestTrue(TEXT("set-up: Proximity Mine places a trap"), Mine.Params.bPlacesTrap)
		|| !TestTrue(TEXT("set-up: Grapple leaves one"), Grapple.Params.LeavesATrap()))
	{
		return false;
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForTheMinionsFervour(*Scene.Character);
	if (!TestFalse(TEXT("set-up: the player holds no skill of Proximity Mine's row"),
				   HoldsASkillOfRow(*Scene.Character, MineRow))
		|| !TestFalse(TEXT("set-up: nor of Grapple's"), HoldsASkillOfRow(*Scene.Character, GrappleRow)))
	{
		return false;
	}

	const FVector At = Scene.Character->GetActorLocation();
	FCataclysmSavedMinion MineSaved;
	MineSaved.TypeName = FString(ACataclysmMinion::SkillTrapTypeName);
	MineSaved.Location = At + FVector(300.0f, 0.0f, 0.0f);
	MineSaved.MaxHealth = 50.0f;
	MineSaved.Health = 50.0f;
	MineSaved.LifeSecondsLeft = 20.0f;
	MineSaved.ReservedFervour = 5.0f;
	MineSaved.SkillTrapSlot = ECataclysmAbilitySlot::Special;
	MineSaved.bSkillTrapArmed = true;
	MineSaved.bSkillTrapCastsItsOwnRow = true;
	MineSaved.SkillTrapOwnRow = MineRow;

	FCataclysmSavedMinion GrappleSaved = MineSaved;
	GrappleSaved.Location = At + FVector(0.0f, 300.0f, 0.0f);
	GrappleSaved.ReservedFervour = 0.0f;
	GrappleSaved.SkillTrapSlot = ECataclysmAbilitySlot::Movement;
	GrappleSaved.SkillTrapOwnRow = GrappleRow;
	GrappleSaved.bSkillTrapOwnRowIsALeftTrap = true;

	FCataclysmSavedMinion Unknown = MineSaved;
	Unknown.Location = At + FVector(-300.0f, 0.0f, 0.0f);
	Unknown.ReservedFervour = 4.0f;
	Unknown.SkillTrapOwnRow = FName(TEXT("Test_Minion_Trap_A_Row_The_Table_Does_Not_Hold"));

	ACataclysmMinion* MineBack = FCataclysmSaveApply::MinionInto(*Scene.World, MineSaved, *Scene.Character);
	ACataclysmMinion* GrappleBack = FCataclysmSaveApply::MinionInto(*Scene.World, GrappleSaved, *Scene.Character);
	ACataclysmMinion* UnknownBack = FCataclysmSaveApply::MinionInto(*Scene.World, Unknown, *Scene.Character);

	const FString MineWanted = PlacingsRow(Mine, /*bLeftTrap=*/false, ECataclysmAbilitySlot::Special);
	const FString GrappleWanted = PlacingsRow(Grapple, /*bLeftTrap=*/true, ECataclysmAbilitySlot::Movement);
	const FString MineGot = MineBack ? TrapRowText(MineBack->SkillTrapOwnRow) : FString(TEXT("NOT BACK"));
	const FString GrappleGot = GrappleBack ? TrapRowText(GrappleBack->SkillTrapOwnRow) : FString(TEXT("NOT BACK"));
	const float Reserved = UCataclysmCommand::ReservedFervourOf(Scene.Character);
	AddInfo(FString::Printf(TEXT("TRAP ROW LOAD: mine %s, wanted %s; grapple %s, wanted %s; unknown row %s; reserve %.1f"),
							*MineGot, *MineWanted, *GrappleGot, *GrappleWanted,
							UnknownBack ? TEXT("BACK") : TEXT("not back"), Reserved));

	if (!TestNotNull(TEXT("Proximity Mine's trap came back without its skill held"), MineBack)
		|| !TestNotNull(TEXT("and Grapple's trip mine"), GrappleBack))
	{
		return false;
	}
	TestTrue(TEXT("the mine casts its skill's own row"), MineBack->bSkillTrapCastsItsOwnRow);
	TestEqual(TEXT("the row a placing by Proximity Mine gives its trap"), MineGot, MineWanted);
	TestTrue(TEXT("the trip mine casts its skill's own row"), GrappleBack->bSkillTrapCastsItsOwnRow);
	TestTrue(TEXT("and is still marked as a left trap"), GrappleBack->bSkillTrapOwnRowIsALeftTrap);
	TestEqual(TEXT("the blast Grapple leaves, as its skill makes it"), GrappleGot, GrappleWanted);
	TestEqual(TEXT("the left trap's blast is a strike"), static_cast<int32>(GrappleBack->SkillTrapOwnRow.Shape),
			  static_cast<int32>(ECataclysmSkillShape::Strike));
	TestNull(TEXT("CONTROL: a trap naming a row the table does not hold is not put back"), UnknownBack);
	TestEqual(TEXT("CONTROL: and holds nothing, so only the mine's 5 is held"), Reserved, 5.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTrapStandingForEachLoadTest,
	"Cataclysm.SaveLoad.ATrapStandingForEachEnemyOnceComesBackStandingForEachOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A GUT WIRE THAT IS NOT USED UP (its skill enchantment, WAR-DAG-H-2, 2026-12-21) stands for every enemy once, which the
 * row it casts does not say: `FCataclysmSavedMinion::bSkillTrapStaysForEach` is written with the wire and read back. Two
 * wires are put back, one with the key and one without, and one enemy stands on each. The first goes off, still stands, and
 * does not go off at that enemy again; CONTROL, the second goes off and is used up. Prints "TRAP STANDING FOR EACH".
 */
bool FCataclysmTrapStandingForEachLoadTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmMinionSaveTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForTheMinionsFervour(*Scene.Character);

	const FVector At = Scene.Character->GetActorLocation();
	FCataclysmSavedMinion StaysSaved;
	StaysSaved.TypeName = FString(ACataclysmMinion::SkillTrapTypeName);
	// WITH ITS TYPE'S TAGS, as the game writes them into every save: a minion is a trap by them (`ACataclysmMinion::IsTrap`),
	// and one put back without them never goes off.
	for (const FGameplayTag& Tag : ACataclysmMinion::TagsOfType(StaysSaved.TypeName))
	{
		StaysSaved.TypeTags.Add(Tag.GetTagName());
	}
	StaysSaved.Location = At + FVector(800.0f, 0.0f, 0.0f);
	StaysSaved.MaxHealth = 50.0f;
	StaysSaved.Health = 50.0f;
	StaysSaved.LifeSecondsLeft = 4.0f;
	StaysSaved.ReservedFervour = 5.0f;
	StaysSaved.SkillTrapSlot = ECataclysmAbilitySlot::Heavy;
	StaysSaved.bSkillTrapArmed = true;
	StaysSaved.bSkillTrapCastsItsOwnRow = true;
	StaysSaved.SkillTrapOwnRow = FName(TEXT("War_Dagger_Heavy"));
	StaysSaved.bSkillTrapStaysForEach = true;
	// AIMED ALONG +X, SO THE WIRE LIES ALONG Y. The other as a file written before the way it lies was saved: with none, and it
	// lies across the way its player faces, which is +X here too.
	StaysSaved.SkillTrapFacing = FVector(1.0f, 0.0f, 0.0f);
	FCataclysmSavedMinion OnceSaved = StaysSaved;
	OnceSaved.SkillTrapFacing = FVector::ZeroVector;
	OnceSaved.Location = At + FVector(-800.0f, 0.0f, 0.0f);
	OnceSaved.bSkillTrapStaysForEach = false;

	ACataclysmMinion* Stays = FCataclysmSaveApply::MinionInto(*Scene.World, StaysSaved, *Scene.Character);
	ACataclysmMinion* Once = FCataclysmSaveApply::MinionInto(*Scene.World, OnceSaved, *Scene.Character);
	if (!TestNotNull(TEXT("the wire that stays came back"), Stays) || !TestNotNull(TEXT("CONTROL: and the other"), Once))
	{
		return false;
	}
	TestTrue(TEXT("set-up: both are traps that cast a skill"), Stays->IsSkillTrap() && Once->IsSkillTrap());
	TestTrue(TEXT("a wire of an older file lies across the way its player faces"),
			 Once->SkillTrapFacing.Equals(Scene.Character->GetActorForwardVector().GetSafeNormal2D(), 0.01f));
	TestTrue(TEXT("IT STANDS FOR EACH ENEMY ONCE"), Stays->SkillTrapStrikesEachEnemyOnce());
	TestTrue(TEXT("and a save written now says so"), FCataclysmSaveGather::MinionFrom(*Stays).bSkillTrapStaysForEach);
	TestFalse(TEXT("CONTROL: the other does not"), Once->SkillTrapStrikesEachEnemyOnce());
	TestFalse(TEXT("CONTROL: nor does its save say so"), FCataclysmSaveGather::MinionFrom(*Once).bSkillTrapStaysForEach);

	// ONE ENEMY ON EACH, a metre from its middle along the wire, SPAWNED AFTER THE LOAD, and each wire stepped by hand: a test world runs no quarter-second step.
	for (const ACataclysmMinion* Trap : {Stays, Once})
	{
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Enemy = Scene.World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Trap->GetActorLocation() + FVector(0.0f, 100.0f, 0.0f),
			FRotator::ZeroRotator, Always);
		if (!TestNotNull(TEXT("set-up: an enemy on the wire"), Enemy))
		{
			return false;
		}
		Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Enemy->SetHealth(100000.0f);
	}
	const bool bStaysWentOff = Stays->StepSkillTrap();
	const bool bStaysStands = !Stays->IsActorBeingDestroyed();
	const bool bStaysWentOffAgain = bStaysStands && Stays->StepSkillTrap();
	const bool bOnceWentOff = Once->StepSkillTrap();
	const bool bOnceStands = !Once->IsActorBeingDestroyed();
	AddInfo(FString::Printf(TEXT("TRAP STANDING FOR EACH: with the key it went off %d, stands %d, went off at the same enemy "
								 "again %d; without it it went off %d, stands %d"),
							bStaysWentOff ? 1 : 0, bStaysStands ? 1 : 0, bStaysWentOffAgain ? 1 : 0, bOnceWentOff ? 1 : 0,
							bOnceStands ? 1 : 0));
	TestTrue(TEXT("the wire that stays goes off at the enemy on it"), bStaysWentOff);
	TestTrue(TEXT("AND STILL STANDS"), bStaysStands);
	TestFalse(TEXT("and does not go off at that enemy again"), bStaysWentOffAgain);
	TestTrue(TEXT("CONTROL: the other goes off as well"), bOnceWentOff);
	TestFalse(TEXT("CONTROL: and is used up"), bOnceStands);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWornTrapLoadTest,
	"Cataclysm.SaveLoad.ATrapThePlayerWearsIsWornAgainAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SNARE LINE WORN AT THE BELT (its skill enchantment, WAR-WHP-S-2) IS WORN AGAIN AFTER A LOAD, by the player who is loaded.
 * Two of its traps are written and read back, one worn with 3 seconds and one that stands on the floor, and the player is
 * 5 m from where they were by then. The worn one is on the player at the height it was kept at, and is not used up by the
 * enemy 2 m from the player; CONTROL, the other is where it stood, and nobody wears it.
 */
bool FCataclysmWornTrapLoadTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmMinionSaveTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	RoomForTheMinionsFervour(*Scene.Character);

	FCataclysmWeaponSkill SnareLine;
	if (!TestTrue(TEXT("set-up: Snare Line's row"),
				  UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(),
													 FName(TEXT("War_Whip_Special")), SnareLine)))
	{
		return false;
	}
	const FVector Before = Scene.Character->GetActorLocation();
	const FVector OnTheFloor = Before + FVector(-1500.0f, 0.0f, 0.0f);
	ACataclysmMinion* Worn = ACataclysmMinion::PlaceRowTrap(Scene.Character, SnareLine, Before + FVector(0.0f, 0.0f, 30.0f));
	ACataclysmMinion* Placed = ACataclysmMinion::PlaceRowTrap(Scene.Character, SnareLine, OnTheFloor);
	if (!TestNotNull(TEXT("set-up: a trap to wear"), Worn) || !TestNotNull(TEXT("set-up: and one to stand"), Placed))
	{
		return false;
	}
	Worn->WearOn(Scene.Character, 3.0f);
	const float Height = Worn->WornHeightAboveWearerCm;
	TestTrue(TEXT("set-up: it is worn"), Worn->IsWorn());
	const FVector Stood = Placed->GetActorLocation();
	const FCataclysmSavedMinion WornSaved = FCataclysmSaveGather::MinionFrom(*Worn);
	const FCataclysmSavedMinion PlacedSaved = FCataclysmSaveGather::MinionFrom(*Placed);
	TestEqual(TEXT("the file says it is worn"), WornSaved.SkillTrapWornRearmSeconds, 3.0f, 0.001f);
	TestEqual(TEXT("control: and not of the other"), PlacedSaved.SkillTrapWornRearmSeconds, 0.0f);
	Worn->Destroy();
	Placed->Destroy();

	Scene.Character->SetActorLocation(Before + FVector(500.0f, 0.0f, 0.0f), /*bSweep=*/false, nullptr,
									  ETeleportType::TeleportPhysics);
	ACataclysmMinion* Back = FCataclysmSaveApply::MinionInto(*Scene.World, WornSaved, *Scene.Character);
	ACataclysmMinion* Other = FCataclysmSaveApply::MinionInto(*Scene.World, PlacedSaved, *Scene.Character);
	if (!TestNotNull(TEXT("the worn trap came back"), Back) || !TestNotNull(TEXT("control: and the other"), Other))
	{
		return false;
	}
	TestTrue(TEXT("THE PLAYER WEARS IT"), Back->IsWorn() && Back->WornBy.Get() == Scene.Character);
	TestTrue(TEXT("AND IT IS ON THE PLAYER, at the height it was kept at"),
			 Back->GetActorLocation().Equals(Scene.Character->GetActorLocation() + FVector(0.0f, 0.0f, Height), 1.0f));
	TestFalse(TEXT("control: nobody wears the other"), Other->IsWorn());
	TestTrue(TEXT("control: which is where it stood"), FVector::Dist2D(Other->GetActorLocation(), Stood) < 1.0f);

	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmEnemyCharacter* Enemy = Scene.World->SpawnActor<ACataclysmEnemyCharacter>(
		ACataclysmEnemyCharacter::StaticClass(), Scene.Character->GetActorLocation() + FVector(200.0f, 0.0f, 0.0f),
		FRotator::ZeroRotator, Always);
	if (!TestNotNull(TEXT("set-up: an enemy 2 m from the player"), Enemy))
	{
		return false;
	}
	Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Enemy->SetHealth(100000.0f);
	Back->BeginSkillTrapArming(0.0f);
	TestTrue(TEXT("armed, it goes off at that enemy"), Back->StepSkillTrap());
	TestFalse(TEXT("AND IS NOT USED UP"), Back->IsActorBeingDestroyed());
	return true;
}

namespace CataclysmSaveLoadTest
{
	/** `Times` beats of the floor's rules, each `SecondsBetweenWaveChecks` long, as `BeatOnce`. */
	void BeatTimes(ACataclysmDungeonGameMode& Mode, int32 Times)
	{
		for (int32 Index = 0; Index < Times; ++Index)
		{
			BeatOnce(Mode);
		}
	}

	/** How many beats a stretch of seconds takes. Every stretch these tests use is a whole number of beats. */
	int32 BeatsIn(float Seconds)
	{
		return FMath::RoundToInt(Seconds / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}

	/**
	 * ONE HUNTER'S WAIT ACROSS A SAVE AND A LOAD, issue #3242. A dungeon carrying `Row` (a Horde dungeon when `bArena`)
	 * is entered; floor 2 is reached and `FirstSeconds` beaten on it; in an arena the next wave, floor 3, walks into the
	 * same arena (`bKeptTheArena`) and `SecondSeconds` more are beaten there. That is the wait saved, under `DueSeconds`,
	 * so the hunter has not come. Saved to its slot and loaded into a fresh world. The hunter must then come once the
	 * REST of its wait has passed, `DueSeconds` less the wait saved, and not a beat before.
	 *
	 * THE BEATS AFTER THE LOAD ARE COUNTED FROM THE WAIT THE TEST BEAT, never from the one the save holds, so a save that
	 * dropped the wait cannot shorten what the test asks for. Without the wait put back the hunter comes a full
	 * `DueSeconds` after the load, so the second half fails. Prints `Label`.
	 */
	bool AHuntersWaitIsKeptAcrossALoad(FAutomationTestBase& Test, const TCHAR* Label, FName Row, bool bArena,
									   float FirstSeconds, float SecondSeconds, float DueSeconds,
									   TFunctionRef<float(const FCataclysmSavedFloorRuleState&)> SavedWaitOf,
									   TFunctionRef<bool(const ACataclysmDungeonGameMode&)> HasCome)
	{
		const float WaitBeaten = FirstSeconds + (bArena ? SecondSeconds : 0.0f);
		const int32 BeatsLeft = BeatsIn(DueSeconds - WaitBeaten);
		float WaitSaved = -1.0f;
		bool bCameBeforeTheSave = true;
		bool bCameABeatEarly = true;
		bool bCameOnTime = false;
		bool bLoaded = false;
		const bool bRan = ARoundTripOfRows(Test, {Row},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
			{
				if (!Test.TestTrue(TEXT("set-up: floor 2 was reached"), Mode.GoToFloor(2)))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatTimes(Mode, BeatsIn(FirstSeconds));
				if (bArena)
				{
					if (!Test.TestTrue(TEXT("set-up: the arena's next wave, floor 3, was reached"), Mode.GoToFloor(3))
						|| !Test.TestTrue(TEXT("set-up: and it walked into the same arena, kept"), Mode.bKeptTheArena))
					{
						return false;
					}
					StandAtTheEntrance(Mode, Player);
					BeatTimes(Mode, BeatsIn(SecondSeconds));
				}
				WaitSaved = SavedWaitOf(Mode.FloorRuleStateNow());
				bCameBeforeTheSave = HasCome(Mode);
				return Test.TestFalse(TEXT("set-up: the hunter has not come at the save"), bCameBeforeTheSave);
			},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, const FCataclysmLoadReport&)
			{
				bLoaded = true;
				StandAtTheEntrance(Mode, Player);
				BeatTimes(Mode, BeatsLeft - 1);
				bCameABeatEarly = HasCome(Mode);
				BeatTimes(Mode, 1);
				bCameOnTime = HasCome(Mode);
			},
			bArena ? ECataclysmDungeonSubType::Horde : ECataclysmDungeonSubType::None);
		Test.AddInfo(FString::Printf(TEXT("%s: %.2f of %.2f s beaten (%s), %.2f s saved; after the load, a beat before "
										  "the rest (%d beats) it %s, at the rest it %s"),
									 Label, WaitBeaten, DueSeconds, bArena ? TEXT("in a Horde arena, over two waves")
																		   : TEXT("on an ordinary floor"),
									 WaitSaved, BeatsLeft, bCameABeatEarly ? TEXT("HAD COME") : TEXT("had not come"),
									 bCameOnTime ? TEXT("came") : TEXT("DID NOT COME")));
		if (!bRan || !bLoaded || bCameBeforeTheSave)
		{
			return false;
		}
		Test.TestEqual(TEXT("the save holds the wait the hunter had counted"), WaitSaved, WaitBeaten, 0.001f);
		Test.TestFalse(TEXT("after the load it has not come a beat before the rest of its wait"), bCameABeatEarly);
		Test.TestTrue(TEXT("**after the load it comes when the rest of its wait has passed, not a full wait later**"),
					  bCameOnTime);
		return true;
	}
}

/**
 * The Reaper's wait, saved part way through a Horde arena -- four seconds on its first wave and two on its next, six of
 * its ten -- is kept by a load: it comes four seconds after the load, not ten. Issue #3242, ruled by the coordinating
 * session 2026-12-09: a load that started the wait again was a reward gained by loading. Prints "LOAD REAPER WAIT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadReaperWaitInAnArenaTest,
	"Cataclysm.SaveLoad.AReapersWaitSavedPartWayThroughAHordeArenaIsKeptByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSaveLoadReaperWaitInAnArenaTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;
	return WithTheSeedPutBack(*this, [this]()
	{
		return AHuntersWaitIsKeptAcrossALoad(*this, TEXT("LOAD REAPER WAIT"), FName(Effects::TheReaperKey),
			/*bArena=*/true, 4.0f, 2.0f, Effects::TheReaperDelaySeconds,
			[](const FCataclysmSavedFloorRuleState& State) { return State.TheReaperSecondsOnFloor; },
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.TheReaperOnTheFloor() != nullptr; });
	});
}

/**
 * The Corrupted Stalker's wait, saved part way through a Horde arena -- forty seconds on its first wave and ten on its
 * next, fifty of the sixty it waits on the first floor it hunts -- is kept by a load: it comes ten seconds after the load,
 * not sixty. Issue #3242. Prints "LOAD STALKER WAIT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadStalkerWaitInAnArenaTest,
	"Cataclysm.SaveLoad.ACorruptedStalkersWaitSavedPartWayThroughAHordeArenaIsKeptByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSaveLoadStalkerWaitInAnArenaTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;
	return WithTheSeedPutBack(*this, [this]()
	{
		return AHuntersWaitIsKeptAcrossALoad(*this, TEXT("LOAD STALKER WAIT"), FName(Effects::CorruptedStalkerKey),
			/*bArena=*/true, 40.0f, 10.0f, Effects::CorruptedStalkerFirstFloorSeconds,
			[](const FCataclysmSavedFloorRuleState& State) { return State.CorruptedStalkerSecondsOnFloor; },
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.CorruptedStalkerOnTheFloor() != nullptr; });
	});
}

/**
 * The Reaper's wait, saved six seconds into an ordinary floor, is kept by a load too: it comes four seconds after the
 * load. Issue #3242: the ruling keeps the three hunters' waits on every floor, not only in a Horde arena. Prints "LOAD
 * REAPER WAIT ON A FLOOR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadReaperWaitOnAFloorTest,
	"Cataclysm.SaveLoad.AHuntersWaitSavedOnAnOrdinaryFloorIsKeptByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSaveLoadReaperWaitOnAFloorTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;
	return WithTheSeedPutBack(*this, [this]()
	{
		return AHuntersWaitIsKeptAcrossALoad(*this, TEXT("LOAD REAPER WAIT ON A FLOOR"), FName(Effects::TheReaperKey),
			/*bArena=*/false, 6.0f, 0.0f, Effects::TheReaperDelaySeconds,
			[](const FCataclysmSavedFloorRuleState& State) { return State.TheReaperSecondsOnFloor; },
			[](const ACataclysmDungeonGameMode& Mode) { return Mode.TheReaperOnTheFloor() != nullptr; });
	});
}

/**
 * THE FLOOR'S OWN CLOCK, saved 37.5 seconds into floor 2 of a dungeon carrying no rows, is put back by a load: it reads
 * 37.5 after the load and 37.75 a beat later, not nought. The floor map shows the stairs at five minutes of it (the
 * owner's request of 2026-12-16), and without this a load hid them for a second five minutes. Prints "LOAD FLOOR CLOCK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadFloorClockTest,
	"Cataclysm.SaveLoad.TheFloorClockIsPutBackByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSaveLoadFloorClockTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	constexpr float Beaten = 37.5f;
	return WithTheSeedPutBack(*this, [this, Beaten]()
	{
		float Saved = -1.0f;
		float AfterTheLoad = -1.0f;
		float ABeatLater = -1.0f;
		const bool bRan = ARoundTripOfRows(*this, {},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
			{
				if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode.GoToFloor(2)))
				{
					return false;
				}
				StandAtTheEntrance(Mode, Player);
				BeatTimes(Mode, BeatsIn(Beaten));
				Saved = Mode.FloorRuleStateNow().FloorSecondsOnThisFloor;
				return TestEqual(TEXT("set-up: the floor's clock reads what was beaten"), Mode.SecondsOnThisFloor(),
								 Beaten, 0.001f);
			},
			[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld&, const FCataclysmLoadReport&)
			{
				AfterTheLoad = Mode.SecondsOnThisFloor();
				BeatTimes(Mode, 1);
				ABeatLater = Mode.SecondsOnThisFloor();
			});
		AddInfo(FString::Printf(TEXT("LOAD FLOOR CLOCK: %.2f s beaten, %.2f s saved, %.2f s after the load, %.2f s a beat "
									 "later"),
								Beaten, Saved, AfterTheLoad, ABeatLater));
		if (!bRan)
		{
			return false;
		}
		TestEqual(TEXT("the save holds the floor's clock"), Saved, Beaten, 0.001f);
		TestEqual(TEXT("**after the load the floor's clock reads what it read at the save, not nought**"), AfterTheLoad,
				  Beaten, 0.001f);
		TestEqual(TEXT("and it counts on from there"), ABeatLater,
				  Beaten + ACataclysmDungeonGameMode::SecondsBetweenWaveChecks, 0.001f);
		return true;
	});
}

/**
 * A damage type the forge added to the weapon made at creation is still there after a save, a load and the possession
 * that follows it. Issue #2845, option (b), ruled 2026-12-09. The character chooses a Dagger carrying War, and the
 * forge's infusion is stood in for by putting Death after War on that weapon, as `UCataclysmForgeCraft::CraftDamageType`
 * adds a type last, and putting it back with `ReplaceEquippedAt`, as the forge does. The save is written, read into a second world, and the loaded character possessed again:
 * `ACataclysmPlayerCharacter::PossessedBy` runs `ApplyCreationChoice`, which until this issue set that weapon's types back
 * to War alone on every load. Prints "FORGE TYPE THROUGH A LOAD".
 *
 * THE POSSESSION AFTER THE LOAD IS THE STEP UNDER TEST: the load itself puts the saved weapon back as it was saved
 * (`FCataclysmSaveApply::CharacterInto` restores the worn gear after it sets the creation choice), so the reading before
 * it is set-up. Its guard proof is the old line, `Weapon.DamageTypes = {DamageType};`, put back.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadForgeTypeOnTheCreationWeaponTest,
	"Cataclysm.SaveLoad.ADamageTypeTheForgeAddedToTheCreationWeaponSurvivesASaveALoadAndAPossession",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadForgeTypeOnTheCreationWeaponTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	const FName War(TEXT("War"));
	const FName Death(TEXT("Death"));
	const FName Dagger(TEXT("Dagger"));
	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the weapon skill table loads"), Skills)
		|| !TestNotNull(TEXT("set-up: the item base table loads"), Bases))
	{
		return false;
	}
	const auto TypesInHandOne = [](const FLoadScene& Scene)
	{
		const UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();
		const FCataclysmItem* Held = Equipment ? Equipment->EquippedAt(ECataclysmGearSlot::Weapon1) : nullptr;
		if (!Held)
		{
			return FString(TEXT("(nothing in hand 1)"));
		}
		return FString::Printf(TEXT("%s%s: %s"), *Held->Base.ToString(),
							   Held->bMadeAtCreation ? TEXT(" made at creation") : TEXT(""),
							   *FString::JoinBy(Held->DamageTypes, TEXT(", "),
												[](const FName& Type) { return Type.ToString(); }));
	};

	FSaved Saved;
	ON_SCOPE_EXIT { Saved.Forget(); };
	FString Before;
	{
		FLoadScene Scene = MakeScene();
		if (!TestTrue(TEXT("set-up: the saving world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return false;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		Saved.RunId = FGuid::NewGuid();
		Saved.CharacterId = FGuid::NewGuid();
		Scene.Writer->BeginRun(Saved.RunId, Saved.CharacterId, FName(TEXT("Sandbox")), 1);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		if (!TestNotNull(TEXT("set-up: an empire run was begun"), Scene.Instance->BeginEmpireRun(7)))
		{
			return false;
		}

		FString Reason;
		if (!TestTrue(TEXT("set-up: a Dagger carrying War is chosen"),
					  Scene.State->ChooseAtCreation(Skills, Bases, Dagger, War, Reason))
			|| !TestTrue(TEXT("set-up: and put in hand"), Scene.Character->ApplyCreationChoice()))
		{
			AddError(Reason);
			return false;
		}
		UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();
		const FCataclysmItem* Made = Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
		if (!TestTrue(TEXT("set-up: hand 1 holds the Dagger made at creation, carrying War"),
					  Made && Made->bMadeAtCreation && Made->DamageTypes == TArray<FName>{War}))
		{
			AddError(TypesInHandOne(Scene));
			return false;
		}
		// PUT BACK AS THE FORGE PUTS BACK A WORN PIECE IT CHANGED (`UCataclysmForgeCraft`'s `DoItemCraft`).
		FCataclysmItem Infused = *Made;
		Infused.DamageTypes.Add(Death);
		const bool bReplaced = Equipment->ReplaceEquippedAt(ECataclysmGearSlot::Weapon1, Infused);
		Before = TypesInHandOne(Scene);
		if (!TestTrue(TEXT("set-up: the infused Dagger is back in hand 1"), bReplaced)
			|| !TestEqual(TEXT("set-up: carrying War, then Death"), Before,
						  FString(TEXT("Weapon_Dagger made at creation: War, Death"))))
		{
			return false;
		}

		Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
		if (!TestNotNull(TEXT("set-up: the character record was written"),
						 Read<UCataclysmCharacterSave>(Saved.CharacterSlot())))
		{
			return false;
		}
	}

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmLoadReport Report =
		FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character, Saved.CharacterId);
	const FString Loaded = TypesInHandOne(Scene);
	APlayerController* Controller = Cast<APlayerController>(Scene.Character->GetController());
	if (!TestEqual(TEXT("set-up: the load put the character back"), static_cast<int32>(Report.Outcome),
				   static_cast<int32>(ECataclysmLoadOutcome::Loaded))
		|| !TestEqual(TEXT("set-up: the load put the Dagger back as it was saved"), Loaded, Before)
		|| !TestNotNull(TEXT("set-up: the loaded character has a controller"), Controller))
	{
		return false;
	}

	Controller->UnPossess();
	Controller->Possess(Scene.Character);
	const FString Possessed = TypesInHandOne(Scene);
	AddInfo(FString::Printf(TEXT("FORGE TYPE THROUGH A LOAD: saved %s; loaded %s; possessed %s"), *Before, *Loaded,
							*Possessed));
	TestEqual(TEXT("after the possession the Dagger made at creation still carries War, then Death"), Possessed,
			  FString(TEXT("Weapon_Dagger made at creation: War, Death")));
	return true;
}

// ---------------------------------------------------------------------------
// Save files that survive a power cut (docs/DECISIONS.md, 2026-12-16)
// ---------------------------------------------------------------------------

/**
 * The load, the select screen, the delete and the hand-over, each with the records as the power cut of 2026-12-15 left
 * them: the slot zero-filled at its own size, the record before it in `<slot>_Previous`. The storage itself is tested in
 * `CataclysmDurableSaveTests.cpp`; these check that every reader and every delete of a character goes through it.
 */
namespace CataclysmSaveLoadDurableTest
{
	using CataclysmSaveLoadTest::UserIndex;

	FString TextIn(const FString& SlotName)
	{
		TArray<uint8> Bytes;
		if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
		{
			UGameplayStatics::LoadDataFromSlot(Bytes, SlotName, UserIndex);
		}
		FString Text;
		FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
		return Text;
	}

	bool Put(const FString& SlotName, const FString& Text)
	{
		const FTCHARToUTF8 Converted(*Text);
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(Converted.Get()), Converted.Length());
		return UGameplayStatics::SaveDataToSlot(Bytes, SlotName, UserIndex);
	}

	/** The slot's record copied to `<slot>_Previous`, then the slot zero-filled at its own size, with the engine's write. */
	bool ZeroFillKeepingAPreviousCopy(const FString& SlotName)
	{
		TArray<uint8> Bytes;
		if (!UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex)
			|| !UGameplayStatics::LoadDataFromSlot(Bytes, SlotName, UserIndex) || Bytes.IsEmpty()
			|| !UGameplayStatics::SaveDataToSlot(Bytes, FCataclysmSaveStorage::PreviousSlotOf(SlotName), UserIndex))
		{
			return false;
		}
		TArray<uint8> Zeros;
		Zeros.SetNumZeroed(Bytes.Num());
		return UGameplayStatics::SaveDataToSlot(Zeros, SlotName, UserIndex);
	}

	/** Both records and both copies of each, once nothing is writing them. */
	void ForgetWithCopies(const CataclysmSaveLoadTest::FSaved& Saved)
	{
		for (const FString& SlotName : {Saved.RunSlot(), Saved.CharacterSlot()})
		{
			const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
			while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName) && FPlatformTime::Seconds() < GiveUpAt)
			{
				FPlatformProcess::Sleep(0.01f);
			}
			FCataclysmSaveStorage::DeleteSlot(SlotName, UserIndex);
		}
	}

	FString FallBackLine(const FString& SlotName)
	{
		return FString::Printf(TEXT("The record in slot '%s'"), *SlotName);
	}
}

/**
 * A character and its run, both zero-filled with good previous copies, load whole -- the character with every value it
 * saved and its own run, not a new one. On 2026-12-15 the character could not be loaded at all. Prints "ZERO-FILLED LOAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadZeroFilledTest,
	"Cataclysm.SaveLoad.AZeroFilledCharacterAndRunLoadFromTheirPreviousCopies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadZeroFilledTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmSaveLoadDurableTest;

	FSaved Saved;
	ON_SCOPE_EXIT { ForgetWithCopies(Saved); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: the character and run slots were zero-filled, each kept in its previous copy"),
				  ZeroFillKeepingAPreviousCopy(Saved.CharacterSlot()) && ZeroFillKeepingAPreviousCopy(Saved.RunSlot())))
	{
		return false;
	}
	// ONE OR MORE EACH: the load reads each record once, and what the writer does after a load is not this test's.
	AddExpectedMessagePlain(FallBackLine(Saved.CharacterSlot()), ELogVerbosity::Warning,
							EAutomationExpectedMessageFlags::Contains, 0);
	AddExpectedMessagePlain(FallBackLine(Saved.RunSlot()), ELogVerbosity::Warning,
							EAutomationExpectedMessageFlags::Contains, 0);

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
	const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																			 Saved.CharacterId);
	const FString After = Held(Scene);
	AddInfo(FString::Printf(TEXT("ZERO-FILLED LOAD: %s (%s); held '%s', saved '%s'"),
							FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why, *After, *Saved.Held));

	TestEqual(TEXT("the zero-filled character and run load, with the character's own run"),
			  static_cast<int32>(Report.Outcome), static_cast<int32>(ECataclysmLoadOutcome::Loaded));
	TestEqual(TEXT("and every value saved came back"), After, Saved.Held);
	return true;
}

/**
 * The character select screen lists a zero-filled character from its previous copy, with its name and its run's day, and
 * lists no previous copy as a character of its own. Prints "ZERO-FILLED LIST".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadZeroFilledListTest,
	"Cataclysm.SaveLoad.TheSelectScreenReadsAPreviousCopyAndListsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadZeroFilledListTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmSaveLoadDurableTest;

	FSaved Saved;
	ON_SCOPE_EXIT { ForgetWithCopies(Saved); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}
	const UCataclysmRunSave* Run = Read<UCataclysmRunSave>(Saved.RunSlot());
	const int32 SavedDay = Run ? Run->Day : INDEX_NONE;
	if (!TestNotNull(TEXT("set-up: the run record reads"), Run)
		|| !TestTrue(TEXT("set-up: the character and run slots were zero-filled, each kept in its previous copy"),
					 ZeroFillKeepingAPreviousCopy(Saved.CharacterSlot()) && ZeroFillKeepingAPreviousCopy(Saved.RunSlot())))
	{
		return false;
	}
	AddExpectedMessagePlain(FallBackLine(Saved.CharacterSlot()), ELogVerbosity::Warning,
							EAutomationExpectedMessageFlags::Contains, 1);
	AddExpectedMessagePlain(FallBackLine(Saved.RunSlot()), ELogVerbosity::Warning,
							EAutomationExpectedMessageFlags::Contains, 1);

	const TArray<FCataclysmCharacterSummary> Rows = FCataclysmSaveLoad::SavedCharacters(UserIndex);
	const FCataclysmCharacterSummary* Row = Rows.FindByPredicate(
		[&Saved](const FCataclysmCharacterSummary& Each) { return Each.CharacterId == Saved.CharacterId; });
	int32 CopiesListed = 0;
	for (const FCataclysmCharacterSummary& Each : Rows)
	{
		const bool bACopy = Each.SlotName.EndsWith(FCataclysmDurableFile::PreviousSuffix)
			|| Each.SlotName.EndsWith(FCataclysmDurableFile::WritingSuffix);
		CopiesListed += bACopy ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("ZERO-FILLED LIST: %s; %d rows, %d of them copies"),
							Row ? *FString::Printf(TEXT("'%s' readable %s, run readable %s, day %d (saved %d) -- %s"),
												   *Row->Name, Row->bReadable ? TEXT("yes") : TEXT("NO"),
												   Row->bRunReadable ? TEXT("yes") : TEXT("NO"), Row->Day, SavedDay,
												   *Row->Why)
								: TEXT("NOT LISTED"),
							Rows.Num(), CopiesListed));

	if (!TestNotNull(TEXT("the zero-filled character is listed"), Row))
	{
		return false;
	}
	TestTrue(TEXT("and listed as readable"), Row->bReadable);
	TestEqual(TEXT("with its saved name"), Row->Name, FString(SavedName));
	TestTrue(TEXT("and its run read"), Row->bRunReadable);
	TestEqual(TEXT("on the day it was saved on"), Row->Day, SavedDay);
	TestEqual(TEXT("and no previous copy or copy being written is listed as a character"), CopiesListed, 0);
	return true;
}

/**
 * Deleting a character deletes the copies the durable write keeps beside its records, `<slot>_Previous` and
 * `<slot>_Writing`, with the records, so none is left in the folder that nothing lists. Prints "DELETE COPIES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadDeleteCopiesTest,
	"Cataclysm.SaveLoad.DeletingACharacterDeletesItsCopies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadDeleteCopiesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmSaveLoadDurableTest;

	FSaved Saved;
	ON_SCOPE_EXIT { ForgetWithCopies(Saved); };
	if (!SaveACharacter(*this, /*bDies=*/false, Saved))
	{
		return false;
	}
	TArray<FString> Copies;
	bool bPut = true;
	for (const FString& Record : {Saved.CharacterSlot(), Saved.RunSlot()})
	{
		Copies.Add(FCataclysmSaveStorage::PreviousSlotOf(Record));
		Copies.Add(FCataclysmSaveStorage::WritingSlotOf(Record));
		bPut = bPut && Put(FCataclysmSaveStorage::PreviousSlotOf(Record), TextIn(Record))
			&& Put(FCataclysmSaveStorage::WritingSlotOf(Record), TEXT("{\"cut off"));
	}
	if (!TestTrue(TEXT("set-up: both records have both copies beside them"), bPut))
	{
		return false;
	}

	const TArray<FCataclysmCharacterSummary> Rows = FCataclysmSaveLoad::SavedCharacters(UserIndex);
	const FCataclysmCharacterSummary* Row = Rows.FindByPredicate(
		[&Saved](const FCataclysmCharacterSummary& Each) { return Each.CharacterId == Saved.CharacterId; });
	if (!TestNotNull(TEXT("set-up: the character is listed"), Row))
	{
		return false;
	}
	const TArray<FString> Named = FCataclysmSaveLoad::SlotsToDelete(*Row, EverySaveName(), Rows);
	TArray<FString> Deleted;
	FString Why;
	const bool bDeleted = FCataclysmSaveLoad::DeleteCharacter(*Row, Rows, UserIndex, nullptr, Deleted, Why);
	int32 CopiesNamed = 0;
	int32 CopiesLeft = 0;
	for (const FString& Copy : Copies)
	{
		CopiesNamed += Named.Contains(Copy) ? 1 : 0;
		CopiesLeft += UGameplayStatics::DoesSaveGameExist(Copy, UserIndex) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("DELETE COPIES: named [%s]; deleted %s (%s); %d of 4 copies named, %d left"),
							*FString::Join(Named, TEXT(" | ")), bDeleted ? TEXT("yes") : TEXT("NO"), *Why, CopiesNamed,
							CopiesLeft));
	TestEqual(TEXT("the delete names both copies of both records"), CopiesNamed, 4);
	TestTrue(TEXT("the character is deleted"), bDeleted);
	TestEqual(TEXT("and no copy is left"), CopiesLeft, 0);
	TestFalse(TEXT("and neither is its character slot"),
			  UGameplayStatics::DoesSaveGameExist(Saved.CharacterSlot(), UserIndex));
	return true;
}

/**
 * The hand-over on a level change, capital to dungeon and back, writes both records at once; each keeps the record it
 * replaced as its previous copy, and leaves no copy being written. Prints "HAND-OVER COPIES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadHandOverCopiesTest,
	"Cataclysm.SaveLoad.AHandOverLeavesBothRecordsAndTheirPreviousCopies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadHandOverCopiesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using namespace CataclysmSaveLoadDurableTest;

	FLoadScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSaved Ids;
	Ids.RunId = FGuid::NewGuid();
	Ids.CharacterId = FGuid::NewGuid();
	ON_SCOPE_EXIT { ForgetWithCopies(Ids); };
	Scene.Writer->BeginRun(Ids.RunId, Ids.CharacterId, FName(TEXT("Sandbox")), 1);
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
	if (!TestNotNull(TEXT("set-up: an empire run was begun"), Scene.Instance->BeginEmpireRun(7)))
	{
		return false;
	}

	// BOTH RECORDS WRITTEN ONCE BEFORE THE HAND-OVER, by the trigger that writes both before it returns.
	Scene.Writer->NoteTrigger(ECataclysmSaveTrigger::CharacterDied);
	if (!TestTrue(TEXT("set-up: both records reached the disk"),
				  WaitForSlot(Ids.RunSlot()) && WaitForSlot(Ids.CharacterSlot())))
	{
		return false;
	}
	const FString RunBefore = TextIn(Ids.RunSlot());
	const FString CharacterBefore = TextIn(Ids.CharacterSlot());

	const FGuid HandedOver = Scene.Writer->HandOver();
	const UCataclysmRunSave* Run = Read<UCataclysmRunSave>(Ids.RunSlot());
	const UCataclysmCharacterSave* Character = Read<UCataclysmCharacterSave>(Ids.CharacterSlot());
	const FString RunPrevious = TextIn(FCataclysmSaveStorage::PreviousSlotOf(Ids.RunSlot()));
	const FString CharacterPrevious = TextIn(FCataclysmSaveStorage::PreviousSlotOf(Ids.CharacterSlot()));
	const bool bWritingLeft =
		UGameplayStatics::DoesSaveGameExist(FCataclysmSaveStorage::WritingSlotOf(Ids.RunSlot()), UserIndex)
		|| UGameplayStatics::DoesSaveGameExist(FCataclysmSaveStorage::WritingSlotOf(Ids.CharacterSlot()), UserIndex);
	AddInfo(FString::Printf(TEXT("HAND-OVER COPIES: handed over %s; run %s, character %s; previous copies hold the "
								 "records before: run %s, character %s; a copy being written left %s"),
							HandedOver == Ids.CharacterId ? TEXT("yes") : TEXT("NO"), Run ? TEXT("reads") : TEXT("DOES NOT READ"),
							Character ? TEXT("reads") : TEXT("DOES NOT READ"),
							RunPrevious == RunBefore ? TEXT("yes") : TEXT("NO"),
							CharacterPrevious == CharacterBefore ? TEXT("yes") : TEXT("NO"),
							bWritingLeft ? TEXT("YES") : TEXT("no")));

	TestEqual(TEXT("the writer handed the character over"), HandedOver, Ids.CharacterId);
	TestNotNull(TEXT("the run record reads after the hand-over"), Run);
	TestNotNull(TEXT("and so does the character record"), Character);
	TestFalse(TEXT("control: the records before the hand-over were not empty"),
			  RunBefore.IsEmpty() || CharacterBefore.IsEmpty());
	TestEqual(TEXT("the run's previous copy holds the run record the hand-over replaced"), RunPrevious, RunBefore);
	TestEqual(TEXT("and the character's holds the character record it replaced"), CharacterPrevious, CharacterBefore);
	TestFalse(TEXT("and no copy being written is left"), bWritingLeft);
	return true;
}

/**
 * THE THREE RULES THAT COUNT DEATHS, AND WHAT IS SEEN OF THEM, AFTER A LOAD. The coordinating session, 2026-12-24. Until then a
 * load began the Blood Altar at nought, forgot the player's kills at the Blood Gates, and took every bearer of the Infernal Seal
 * for dead, which opened its stairs. EACH IS READ RIGHT AFTER THE LOAD, before any beat: the count, how far the model is, and
 * whether the stairs are shut. The models are the engine's cubes through the game's own rows.
 */
namespace CataclysmSaveLoadTest
{
	/** Kills creatures that count for the Blood Gates until so many are slain. */
	bool SlayForTheGates(FAutomationTestBase& Test, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player,
						 int32 Slain)
	{
		for (int32 Kill = 0; Kill < 200 && Mode.BloodGatesSlainCount() < Slain; ++Kill)
		{
			ACataclysmEnemyCharacter* Next = nullptr;
			for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode.FloorEnemies)
			{
				if (Mode.CountsTowardsTheBloodGates(Enemy.Get()) && !Enemy->bCannotBeHurt)
				{
					Next = Enemy.Get();
					break;
				}
			}
			if (!KillOnTheFloor(Test, Player, Next, TEXT("a creature that counts")))
			{
				return false;
			}
		}
		return Test.TestTrue(TEXT("set-up: enough are slain"), Mode.BloodGatesSlainCount() >= Slain);
	}

	/** So many creatures beside the floor's own, slain by the player: the altar takes every death. */
	bool SlayForTheAltar(FAutomationTestBase& Test, ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player,
						 UWorld& World, int32 Deaths)
	{
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		while (Mode.BloodAltarDeathsNow() < Deaths)
		{
			const int32 Before = Mode.BloodAltarDeathsNow();
			if (!KillOnTheFloor(Test, Player,
								World.SpawnActor<ACataclysmImpCharacter>(Player.GetActorLocation() + FVector(200.0f, 0.0f, 0.0f),
																		 FRotator::ZeroRotator, Always),
								TEXT("a creature for the altar"))
				|| !Test.TestTrue(TEXT("set-up: the altar took it"), Mode.BloodAltarDeathsNow() > Before))
			{
				return false;
			}
		}
		return true;
	}

	/** Beats, and time for what is seen, until nothing of it moves. */
	void BeatUntilAllLiesStill(ACataclysmDungeonGameMode& Mode, FName Rule)
	{
		for (int32 Beat = 0; Beat < 4; ++Beat)
		{
			BeatOnce(Mode);
			if (const ACataclysmRuleModel* Model = Mode.RuleModelNow(Rule))
			{
				Model->Look->Advance(5.0f);
			}
			Mode.Stairs->AdvanceSteps(5.0f);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadBloodAltarTest,
	"Cataclysm.SaveLoad.TheBloodAltarsDeathsAndItsBasinComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadBloodAltarTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	const FName Rule(Effects::BloodAltarKey);
	const FCataclysmPlacedThings::FScopedRows Rows(CataclysmPlacedShapes::OfRules({Rule}));
	bool bRan = true;
	for (const int32 Deaths : {30, Effects::BloodAltarDeathsToCeiling})
	{
		bRan &= WithTheSeedPutBack(*this, [this, Rule, Deaths]()
		{
			return ARoundTripOfRows(*this, {Rule},
				[this, Deaths](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World,
							   FPinnedDungeonSeed&)
				{
					StandAtTheEntrance(Mode, Player);
					return SlayForTheAltar(*this, Mode, Player, World, Deaths);
				},
				[this, Rule, Deaths](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld&,
									 const FCataclysmLoadReport&)
				{
					const ACataclysmRuleModel* Altar = Mode.RuleModelNow(Rule);
					TestEqual(TEXT("the deaths come back"), Mode.BloodAltarDeathsNow(), Deaths);
					if (TestNotNull(TEXT("the altar stands"), Altar))
					{
						TestEqual(TEXT("as full as it was"), Altar->Look->Progress(),
								  static_cast<float>(Deaths) / Effects::BloodAltarDeathsToCeiling, 0.001f);
						TestTrue(TEXT("at once"), Altar->Look->HasSettled());
						// A PART IS MADE WHEN IT IS FIRST SEEN, so the pool to the brim is not there at half, with or without the models.
						const auto* const Brim = Altar->Look->PartMesh(2);
						TestEqual(TEXT("and brimful only when it was"), Brim && Brim->IsVisible(),
								  Deaths == Effects::BloodAltarDeathsToCeiling);
					}
				});
		});
	}
	return bRan;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadBloodGatesTest,
	"Cataclysm.SaveLoad.TheBloodGatesKillsAndTheShutStairsComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadBloodGatesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	const FName Rule(Effects::BloodGatesKey);
	const FCataclysmPlacedThings::FScopedRows Rows(CataclysmPlacedShapes::OfRules({Rule}));
	bool bRan = true;
	for (const bool bOpen : {false, true})
	{
		int32 Slain = 0;
		int32 OpensAt = 0;
		bRan &= WithTheSeedPutBack(*this, [&]()
		{
			return ARoundTripOfRows(*this, {Rule},
				[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
				{
					StandAtTheEntrance(Mode, Player);
					OpensAt = Effects::BloodGatesOpenAt(Mode.BloodGatesPlacedCount());
					if (!TestTrue(TEXT("set-up: a floor with creatures enough"), OpensAt >= 4)
						|| !SlayForTheGates(*this, Mode, Player, bOpen ? OpensAt : OpensAt / 2))
					{
						return false;
					}
					BeatUntilAllLiesStill(Mode, Rule);
					Slain = Mode.BloodGatesSlainCount();
					OpensAt = Effects::BloodGatesOpenAt(Mode.BloodGatesPlacedCount());
					return TestEqual(TEXT("set-up: the stairs are shut, or open"), Mode.BloodGatesSealTheStairs(), !bOpen);
				},
				[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter&, UWorld&, const FCataclysmLoadReport&)
				{
					const ACataclysmRuleModel* Gates = Mode.RuleModelNow(Rule);
					TestEqual(TEXT("the kills come back"), Mode.BloodGatesSlainCount(), Slain);
					TestEqual(TEXT("and the number that opens the stairs"),
							  Effects::BloodGatesOpenAt(Mode.BloodGatesPlacedCount()), OpensAt);
					TestEqual(TEXT("shut or open as they were"), Mode.BloodGatesSealTheStairs(), !bOpen);
					TestEqual(TEXT("and so are the stairs' blocks"), Mode.Stairs->AreDown(), !bOpen);
					if (TestNotNull(TEXT("the wings lie there"), Gates))
					{
						TestEqual(TEXT("as full as they were"), Gates->Look->Progress(),
								  bOpen ? 1.0f : static_cast<float>(Slain) / OpensAt, 0.001f);
						TestTrue(TEXT("shut or open"), Gates->Look->State()
													  == (bOpen ? ECataclysmPlacedState::Gone : ECataclysmPlacedState::Unused));
						TestTrue(TEXT("at once"), Gates->Look->HasSettled());
					}
				});
		});
	}
	return bRan;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadInfernalSealTest,
	"Cataclysm.SaveLoad.TheInfernalSealsBearersAndQuartersComeBackAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadInfernalSealTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;
	using Effects = UCataclysmDungeonModifierEffects;

	const FName Rule(Effects::InfernalSealsKey);
	const FCataclysmPlacedThings::FScopedRows Rows(CataclysmPlacedShapes::OfRules({Rule}));
	bool bRan = true;
	for (const int32 Given : {2, 4})
	{
		uint32 Signs = 0;
		bRan &= WithTheSeedPutBack(*this, [&]()
		{
			return ARoundTripOfRows(*this, {Rule},
				[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld&, FPinnedDungeonSeed&)
				{
					StandAtTheEntrance(Mode, Player);
					const TArray<ACataclysmEnemyCharacter*> Bearers = Mode.InfernalSealBearersNow();
					if (!TestEqual(TEXT("set-up: four bearers"), Bearers.Num(), 4))
					{
						return false;
					}
					// THE SECOND AND THE FOURTH FIRST, so that a load that only counts would show the wrong two.
					const int32 Order[] = {1, 3, 0, 2};
					for (int32 Kill = 0; Kill < Given; ++Kill)
					{
						if (!KillOnTheFloor(*this, Player, Bearers[Order[Kill]], TEXT("a bearer")))
						{
							return false;
						}
						Signs |= 1u << Order[Kill];
					}
					BeatUntilAllLiesStill(Mode, Rule);
					return TestEqual(TEXT("set-up: their quarters are given"), Mode.InfernalSealPiecesHeld(), Given);
				},
				[&](ACataclysmDungeonGameMode& Mode, ACataclysmPlayerCharacter& Player, UWorld& World, const FCataclysmLoadReport&)
				{
					const bool bShut = Given < 4;
					const auto Look = [&](const TCHAR* When)
					{
						const ACataclysmRuleModel* Seal = Mode.RuleModelNow(Rule);
						const TArray<ACataclysmEnemyCharacter*> Bearers = Mode.InfernalSealBearersNow();
						TestEqual(FString::Printf(TEXT("%s: the quarters given"), When), Mode.InfernalSealPiecesHeld(), Given);
						TestEqual(FString::Printf(TEXT("%s: of four"), When), Mode.InfernalSealPiecesNeeded(), 4);
						TestEqual(FString::Printf(TEXT("%s: the bearers that stand"), When), Bearers.Num(), 4 - Given);
						TestEqual(FString::Printf(TEXT("%s: the stairs are shut, or open"), When),
								  Mode.InfernalSealsSealTheStairs(), bShut);
						TestEqual(FString::Printf(TEXT("%s: and their blocks down"), When), Mode.Stairs->AreDown(), bShut);
						if (TestNotNull(FString::Printf(TEXT("%s: the seal lies there"), When), Seal))
						{
							TestEqual(FString::Printf(TEXT("%s: with the same quarters"), When),
									  static_cast<int32>(Seal->Look->Signs()), static_cast<int32>(Signs));
							TestTrue(FString::Printf(TEXT("%s: whole or split"), When),
									 Seal->Look->State() == (bShut ? ECataclysmPlacedState::Unused : ECataclysmPlacedState::Gone));
							TestTrue(FString::Printf(TEXT("%s: and still"), When), Seal->Look->HasSettled());
						}
						int32 Marked = 0;
						for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
						{
							Marked += IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) && It->bIsASealBearer ? 1 : 0;
						}
						TestEqual(FString::Printf(TEXT("%s: and no other creature is marked"), When), Marked, 4 - Given);
						for (const ACataclysmEnemyCharacter* Bearer : Bearers)
						{
							TestNotNull(FString::Printf(TEXT("%s: a quarter on its back"), When),
										ACataclysmRuleModel::OnTheBackOf(*Bearer));
						}
					};
					Look(TEXT("right after the load"));
					StandAtTheEntrance(Mode, Player);
					BeatOnce(Mode);
					Look(TEXT("a beat later"));
				});
		});
	}
	return bRan;
}

/**
 * A FILE WRITTEN BEFORE THE THREE COUNTS WERE KEPT loads as it did: it holds nought, which leaves the rebuilt floor's own
 * bearers and quarters as they are. And one written then has no mark on any creature.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadCountsNotInFileTest,
	"Cataclysm.SaveLoad.AFileWithoutTheThreeCountsLeavesTheFloorsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveLoadCountsNotInFileTest::RunTest(const FString&)
{
	using namespace CataclysmSaveLoadTest;

	TestEqual(TEXT("a creature's record names no quarter unless it was written"), FCataclysmSavedCreature().InfernalSealQuarter, 0);
	const FCataclysmSavedFloorRuleState Older;
	TestTrue(TEXT("nor does a floor's hold a count"),
			 Older.BloodAltarDeaths == 0 && Older.BloodGatesSlain == 0 && Older.InfernalSealBearers == 0);

	FDungeonScene Scene = MakeDungeonScene();
	ON_SCOPE_EXIT
	{
		if (Scene.Base.World)
		{
			Scene.Base.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	if (!TestTrue(TEXT("set-up: the world was built"), Scene.IsUsable()))
	{
		return false;
	}
	const int32 DungeonId =
		PlaceADungeonCarrying(*this, Scene, {FName(UCataclysmDungeonModifierEffects::InfernalSealsKey)});
	if (!TestTrue(TEXT("set-up: the dungeon was entered"),
				  DungeonId != INDEX_NONE && Scene.Mode->EnterEmpireDungeon(DungeonId)))
	{
		return false;
	}
	const TArray<ACataclysmEnemyCharacter*> Before = Scene.Mode->InfernalSealBearersNow();
	TestEqual(TEXT("set-up: four bearers"), Before.Num(), 4);
	Scene.Mode->RestoreFloorRuleState(Older);
	TestTrue(TEXT("they are the same four"), Scene.Mode->InfernalSealBearersNow() == Before);
	TestEqual(TEXT("and none has given its quarter"), Scene.Mode->InfernalSealPiecesHeld(), 0);
	return true;
}

// ---------------------------------------------------------------------------
// A Solo Self-Found character's saved gold is its own
// ---------------------------------------------------------------------------

/**
 * THE GOLD A SOLO SELF-FOUND CHARACTER HOLDS IS ALL ITS OWN, so none of it is gold of earlier runs. The owner's yes of
 * 2026-12-30 (what a player owns opens with each tier) closes the gold of earlier runs above 50,000, 150,000 or 400,000;
 * the run counts its own gold in `UCataclysmEmpireRun::GoldOfThisRun`, and a run record written before that day holds no
 * such count and reads 0. Such a character's balance is shared with nothing, so a load counts all of it as its own
 * (`FCataclysmSaveLoad::CharacterAndRun`).
 *
 * THE RUN SAVED HERE OPENS WITH ITS TIER AND IS AT TIER 1, as the character's run is once it has won its present tier,
 * which is when the count would bite: without the rule 50,000 of the 600,000 could be used.
 */
namespace CataclysmSaveLoadSoloGoldTest
{
	constexpr int64 SavedGold = 600000;

	struct FLoaded
	{
		bool bLoaded = false;
		ECataclysmLoadOutcome Outcome = ECataclysmLoadOutcome::Refused;
		FString Why;
		bool bOpensWithTheTier = false;
		int32 OpenTier = 0;
		int64 CountedAsItsOwn = -1;
		int64 Usable = -1;
	};

	/**
	 * Saves a character and its run, writes 600,000 gold and the mode into the character record, loads it into another
	 * world, and answers what the game's run then counts as its own gold and how much `GoldHeldBy` says can be used.
	 *
	 * @param bWithItsRunRecord  false: the character record names no run, so the load begins a new one.
	 */
	FLoaded SaveAndLoad(FAutomationTestBase& Test, bool bSoloSelfFound, bool bWithItsRunRecord)
	{
		using namespace CataclysmSaveLoadTest;
		FLoaded Out;

		FSaved Saved;
		ON_SCOPE_EXIT { Saved.Forget(); };
		if (!SaveACharacter(Test, /*bDies=*/false, Saved)
			|| !RewriteCharacter(Test, Saved, [bSoloSelfFound, bWithItsRunRecord](UCataclysmCharacterSave& Record)
				{
					Record.Partition.bSoloSelfFound = bSoloSelfFound;
					Record.Gold = SavedGold;
					if (!bWithItsRunRecord)
					{
						Record.CurrentRunId.Invalidate();
					}
				}))
		{
			return Out;
		}

		const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenTheLoad; // Issue #2928: a load may begin a run.
		FLoadScene Scene = MakeScene();
		if (!Test.TestTrue(TEXT("set-up: the loading world was built"), Scene.IsUsable()))
		{
			if (Scene.World)
			{
				Scene.World->DestroyWorld(false);
			}
			return Out;
		}
		ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*Scene.World, *Scene.Character,
																				 Saved.CharacterId);
		Out.Outcome = Report.Outcome;
		Out.Why = Report.Why;
		const UCataclysmEmpireRun* Run = Scene.Instance->EmpireRun.Get();
		if (!Test.TestNotNull(TEXT("set-up: the game holds a run after the load"), Run))
		{
			return Out;
		}
		Out.bLoaded = true;
		Out.bOpensWithTheTier = Run->bOpensWithTheTier;
		Out.OpenTier = Run->OpenTier();
		Out.CountedAsItsOwn = Run->GoldOfThisRun;
		if (bSoloSelfFound)
		{
			UCataclysmGameInstance::GoldHeldBy(Scene.World, Out.Usable);
		}
		return Out;
	}

	/** One case and its control, the same file loaded as an ordinary character. Prints "SOLO GOLD LOAD". */
	bool TheCase(FAutomationTestBase& Test, bool bWithItsRunRecord, ECataclysmLoadOutcome Expected)
	{
		const FLoaded Solo = SaveAndLoad(Test, /*bSoloSelfFound=*/true, bWithItsRunRecord);
		const FLoaded Ordinary = SaveAndLoad(Test, /*bSoloSelfFound=*/false, bWithItsRunRecord);
		if (!Solo.bLoaded || !Ordinary.bLoaded)
		{
			return false;
		}
		Test.AddInfo(FString::Printf(TEXT("SOLO GOLD LOAD, %s: %s (%s); open tier %d; Solo Self-Found counts %lld of %lld "
										  "as its own and can use %lld; an ordinary character's run counts %lld"),
									 bWithItsRunRecord ? TEXT("with its run record") : TEXT("no run record"),
									 FCataclysmSaveLoad::Describe(Solo.Outcome), *Solo.Why, Solo.OpenTier,
									 Solo.CountedAsItsOwn, SavedGold, Solo.Usable, Ordinary.CountedAsItsOwn));

		Test.TestEqual(TEXT("set-up: the load's outcome"), static_cast<int32>(Solo.Outcome), static_cast<int32>(Expected));
		Test.TestTrue(TEXT("set-up: the run opens with its tier"), Solo.bOpensWithTheTier);
		Test.TestEqual(TEXT("set-up: at tier 1, where 50,000 of earlier gold can be used"), Solo.OpenTier, 1);
		Test.TestEqual(TEXT("the run counts all the Solo Self-Found character's gold as its own"), Solo.CountedAsItsOwn,
					   SavedGold);
		Test.TestEqual(TEXT("so all of it can be used"), Solo.Usable, SavedGold);
		Test.TestEqual(TEXT("CONTROL: an ordinary character's run is left as read, counting none"),
					   Ordinary.CountedAsItsOwn, static_cast<int64>(0));
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSoloGoldWithItsRunTest,
	"Cataclysm.SaveLoad.ASoloSelfFoundCharactersSavedGoldIsItsOwnWhenItsRunIsRead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The run record is read, and holds no count of the run's own gold, as one written before 2026-12-30. */
bool FCataclysmSaveLoadSoloGoldWithItsRunTest::RunTest(const FString&)
{
	return CataclysmSaveLoadSoloGoldTest::TheCase(*this, /*bWithItsRunRecord=*/true, ECataclysmLoadOutcome::Loaded);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveLoadSoloGoldWithANewRunTest,
	"Cataclysm.SaveLoad.ASoloSelfFoundCharactersSavedGoldIsItsOwnWhenANewRunIsBegun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The character record names no run, so the load begins a new one, which counts from nothing. */
bool FCataclysmSaveLoadSoloGoldWithANewRunTest::RunTest(const FString&)
{
	return CataclysmSaveLoadSoloGoldTest::TheCase(*this, /*bWithItsRunRecord=*/false,
												  ECataclysmLoadOutcome::LoadedWithANewRun);
}

#endif // WITH_AUTOMATION_TESTS
