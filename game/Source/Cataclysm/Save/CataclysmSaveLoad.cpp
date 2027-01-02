// Copyright Stephen Dubois. All Rights Reserved.

#include "Save/CataclysmSaveLoad.h"

#include "Cataclysm.h"
#include "Data/CataclysmDataRows.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerController.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "PlatformFeatures.h"
#include "SaveGameSystem.h"
#include "TimerManager.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "UObject/Package.h"

namespace CataclysmSaveLoad
{
	/**
	 * Whether the slot holds a record of a real version other than this build's -- older or newer -- and its version.
	 *
	 * READ FROM THE FILE'S OWN VERSION FIELD rather than from the read's result, because the result is the same
	 * `VersionRefusedIt` for an older file, a newer one and one with no usable version, and the reason given to the
	 * player differs. Section 5 rule 1 puts the version first so that it can be read without the rest.
	 */
	bool IsAnotherBuildsVersion(const FString& SlotName, int32 ThisBuildReads, int32& OutVersion)
	{
		// THROUGH THE SAME READ AS THE RECORD, so a slot that went bad is judged by its previous copy's version, the
		// copy the read refused. Not logged a second time: the read that came first logged any fallback.
		FString Json;
		FString SlotRead;
		FString Why;
		if (SlotName.IsEmpty()
			|| FCataclysmSaveStorage::ReadRecordText(SlotName, UCataclysmSaveWriter::UserIndex, Json, SlotRead, Why,
													 /*bLogAFallBack=*/false)
				   != ECataclysmSaveLoadResult::Loaded)
		{
			return false;
		}
		return FCataclysmSaveStorage::ReadSchemaVersion(Json, OutVersion)
			&& OutVersion >= UCataclysmSaveRecord::FirstSchemaVersion && OutVersion != ThisBuildReads;
	}

	/**
	 * Why a record of another build's version is refused, in words for the player and the log.
	 *
	 * AN OLDER RECORD IS NOT KEPT, by the owner's ruling of 2026-11-27, "Remove; old saves reset" (issue #2928 slice
	 * 12): there is no upgrade step, and the file is left on disk as it is. A newer one is refused rather than guessed
	 * at, as before.
	 */
	FString AnotherBuildsVersion(const TCHAR* Record, const FString& SlotName, int32 Version, int32 ThisBuildReads)
	{
		return Version > ThisBuildReads
			? FString::Printf(TEXT("the %s record in '%s' was written by a newer build, at version %d where this build "
								   "reads version %d, and is refused rather than guessed at"),
							  Record, *SlotName, Version, ThisBuildReads)
			: FString::Printf(TEXT("the %s record in '%s' was written by an older build, at version %d where this build "
								   "reads version %d; saves from before version %d are not kept, and the file is left "
								   "as it is"),
							  Record, *SlotName, Version, ThisBuildReads, ThisBuildReads);
	}

	/**
	 * Each creature put back that its record says was something to the walk: a thrall re-linked to the player (not
	 * taken again), the Imps a taken Gatekeeper called, and in a dungeon Soul Harvest's souls and Nothing Is Forgotten's
	 * boss. Issue #753, Group 2. BEFORE THE PLACEMENT, so the player's Fervour is written back against the reserve its
	 * thralls hold.
	 *
	 * AND THE MINIONS, GADGETS AND TRAPS THE PLAYER COMMANDED, put back after the creatures for the same reason. The
	 * owner's ruling of 2026-12-04, "Keep them (Recommended)", which reads "On a load in a dungeon" and ends "as thralls
	 * already do": thralls come back on both load paths, so minions do too (the coordinating session's judgement of the
	 * same day). Oldest first, as they were saved. Returns how many came back.
	 */
	int32 RelinkTheCreatures(const FCataclysmFloorRestored& Floor, const FCataclysmSavedFloor& Saved,
							ACataclysmPlayerCharacter& Player, ACataclysmDungeonGameMode* Dungeon)
	{
		// THE REBUILT FLOOR'S SOUL CHAINS BEARERS FORGOTTEN FIRST: the load has destroyed them, and the saved bearers
		// are given back below. Never chosen again after a load. Issue #753, Group 3c-1, ruled 2026-10-30.
		if (Dungeon)
		{
			Dungeon->ForgetTheSoulChainBearersForALoad();
		}
		for (const TPair<ACataclysmEnemyCharacter*, int32>& One : Floor.Spawned)
		{
			if (!IsValid(One.Key) || !Saved.Creatures.IsValidIndex(One.Value))
			{
				continue;
			}
			const FCataclysmSavedCreature& Record = Saved.Creatures[One.Value];
			FCataclysmSaveApply::ThrallInto(*One.Key, Record, Player);
			if (Dungeon)
			{
				Dungeon->RestoreCreatureRoles(*One.Key, Record);
			}
		}
		// AND WHAT A THRALL CALLED, once every thrall is the player's again, so the order of the records does not matter.
		FCataclysmSaveApply::ThrallsFollowersInto(Floor, Saved, Player);

		int32 MinionsBack = 0;
		if (UWorld* World = Player.GetWorld())
		{
			for (const FCataclysmSavedMinion& Minion : Saved.Minions)
			{
				if (FCataclysmSaveApply::MinionInto(*World, Minion, Player))
				{
					++MinionsBack;
				}
			}
		}
		return MinionsBack;
	}

	FCataclysmLoadReport Refused(const FString& Why)
	{
		FCataclysmLoadReport Report;
		Report.Outcome = ECataclysmLoadOutcome::Refused;
		Report.Why = Why;
		return Report;
	}
}

FCataclysmLoadReport FCataclysmSaveLoad::CharacterAndRun(UWorld& World, ACataclysmPlayerCharacter& Character,
														 const FGuid& CharacterId)
{
	using namespace CataclysmSaveLoad;

	UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(&World);
	if (!Writer || !Writer->IsWriting())
	{
		return Refused(TEXT("this world is not saving a run, so nothing names the floor to load onto"));
	}

	UCataclysmGameInstance* Instance = Cast<UCataclysmGameInstance>(World.GetGameInstance());
	if (!Instance)
	{
		return Refused(TEXT("there is no game instance of this game's class to hold the run"));
	}

	if (!CharacterId.IsValid())
	{
		return Refused(TEXT("no character was named"));
	}

	// 1. THE CHARACTER.
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
	FString Message;
	const FString CharacterSlot = UCataclysmSavePartition::CharacterSlotName(CharacterId);
	UCataclysmCharacterSave* SavedCharacter = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::ReadFromSlot(
		CharacterSlot, UCataclysmSaveWriter::UserIndex, UCataclysmCharacterSave::StaticClass(),
		GetTransientPackage(), Result, Message));
	if (!SavedCharacter || !FCataclysmSaveStorage::Succeeded(Result))
	{
		int32 Version = 0;
		if (IsAnotherBuildsVersion(CharacterSlot, UCataclysmCharacterSave::SchemaVersionNow, Version))
		{
			return Refused(AnotherBuildsVersion(TEXT("character"), CharacterSlot, Version,
												UCataclysmCharacterSave::SchemaVersionNow));
		}
		return Refused(FString::Printf(TEXT("the character record in '%s' could not be read: %s%s%s"),
									   *CharacterSlot, FCataclysmSaveStorage::Describe(Result),
									   Message.IsEmpty() ? TEXT("") : TEXT(", "), *Message));
	}
	if (SavedCharacter->CharacterId != CharacterId)
	{
		return Refused(FString::Printf(TEXT("the character record in '%s' names another character, %s"),
									   *CharacterSlot, *SavedCharacter->CharacterId.ToString(EGuidFormats::Digits)));
	}

	// 2. THE RUN IT NAMES.
	UCataclysmRunSave* SavedRun = nullptr;
	FString WhyNoRun;
	const FString RunSlot = UCataclysmSavePartition::RunSlotName(SavedCharacter->CurrentRunId);
	if (!SavedCharacter->CurrentRunId.IsValid())
	{
		WhyNoRun = TEXT("the character record names no run");
	}
	else
	{
		SavedRun = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::ReadFromSlot(
			RunSlot, UCataclysmSaveWriter::UserIndex, UCataclysmRunSave::StaticClass(), GetTransientPackage(),
			Result, Message));
		if (!SavedRun || !FCataclysmSaveStorage::Succeeded(Result))
		{
			SavedRun = nullptr;

			// A RUN OF ANOTHER BUILD'S VERSION REFUSES EVERYTHING: a newer one, ruled 2026-10-30, and an older one by the
			// same reasoning since the old saves stopped being upgraded (2026-11-27). A new run begun here would be
			// written over the character's `CurrentRunId` at its next write, and the run in that file would be lost
			// to it; the file is left as it is instead.
			int32 Version = 0;
			if (IsAnotherBuildsVersion(RunSlot, UCataclysmRunSave::SchemaVersionNow, Version))
			{
				return Refused(AnotherBuildsVersion(TEXT("run"), RunSlot, Version, UCataclysmRunSave::SchemaVersionNow)
							   + TEXT("; the character is refused with it, because beginning a new run would replace "
									  "the character's run"));
			}
			WhyNoRun = Result == ECataclysmSaveLoadResult::SlotIsEmpty
				? FString::Printf(TEXT("there is no run record in '%s'"), *RunSlot)
				: FString::Printf(TEXT("the run record in '%s' could not be read: %s%s%s"), *RunSlot,
								  FCataclysmSaveStorage::Describe(Result), Message.IsEmpty() ? TEXT("") : TEXT(", "),
								  *Message);
		}
		else if (SavedRun->RunId != SavedCharacter->CurrentRunId)
		{
			WhyNoRun = FString::Printf(TEXT("the run record in '%s' names another run, %s"), *RunSlot,
									   *SavedRun->RunId.ToString(EGuidFormats::Digits));
			SavedRun = nullptr;
		}
	}

	// 3. WHERE THE RUN WAS SAVED.
	ACataclysmDungeonGameMode* DungeonMode = nullptr;
	// A RUN SAVED ON THE SANDBOX'S FLOOR, LOADED IN A LEVEL WITH NO FLOOR, the capital, is accepted WITHOUT THAT FLOOR:
	// the character and the run are put back, and the floor's creatures and the character's place on it are not. The
	// coordinating session's ruling of 2026-11-17 on issue #2733 slice 2, Q1: every character saved before the capital
	// existed was saved on the sandbox's floor, and Continue now opens the capital. Every other floor mismatch is
	// refused below exactly as before.
	const bool bDropsTheSandboxFloor = SavedRun && SavedRun->CurrentDungeonId == INDEX_NONE
		&& SavedRun->Floor.IsOccupied() && SavedRun->Floor.Dungeon == FName(ACataclysmGameMode::SandboxFloorName)
		&& Writer->HoldsTheFloor() == 0;
	if (SavedRun && SavedRun->CurrentDungeonId != INDEX_NONE)
	{
		// INSIDE AN EMPIRE DUNGEON, WHICH IS ENTERED AGAIN AT ITS FLOOR. Issue #753, the dungeon step, ruled
		// 2026-10-30. Entering is what makes a death there pay its days (`EndTheDungeonForADeath` charges nothing
		// without `EmpireDungeonId`), so a run that cannot be entered again here is refused whole rather than loaded
		// beside the dungeon.
		const int32 SavedDungeon = SavedRun->CurrentDungeonId;
		DungeonMode = ACataclysmDungeonGameMode::InWorld(&World);
		if (!DungeonMode)
		{
			return Refused(FString::Printf(
				TEXT("the run was saved inside empire dungeon %d, and this level has no dungeon to enter it in: load "
					 "it in a dungeon level, where Cataclysm.EnterDungeon works"), SavedDungeon));
		}
		if (DungeonMode->EmpireDungeonId != INDEX_NONE)
		{
			return Refused(FString::Printf(
				TEXT("the run was saved inside empire dungeon %d, and this level is walking dungeon %d: leave it "
					 "first"), SavedDungeon, DungeonMode->EmpireDungeonId));
		}
		const FCataclysmDungeon* Saved = SavedRun->Dungeons.FindByPredicate(
			[SavedDungeon](const FCataclysmDungeon& Each) { return Each.DungeonId == SavedDungeon; });
		if (!Saved || SavedRun->Cities.Num() == 0)
		{
			return Refused(FString::Printf(
				TEXT("the run was saved inside empire dungeon %d, and the record holds no such dungeon on its map"),
				SavedDungeon));
		}
		if (SavedRun->Floor.Dungeon != DungeonMode->DungeonName || SavedRun->Floor.Floor < 1
			|| SavedRun->Floor.Floor > FMath::Max(1, Saved->Floors))
		{
			return Refused(FString::Printf(
				TEXT("the run was saved inside empire dungeon %d on floor %d of '%s', and this level's dungeon is "
					 "'%s' and that dungeon has %d floors"),
				SavedDungeon, SavedRun->Floor.Floor, *SavedRun->Floor.Dungeon.ToString(),
				*DungeonMode->DungeonName.ToString(), Saved->Floors));
		}
	}
	else if (bDropsTheSandboxFloor)
	{
		UE_LOG(LogCataclysm, Log,
			   TEXT("Cataclysm.LoadCharacter: the run was saved on floor %d of '%s', and this level has no floor: the "
					"character and the run are put back, and that floor's %d creatures and the character's place on "
					"it are dropped."),
			   SavedRun->Floor.Floor, *SavedRun->Floor.Dungeon.ToString(), SavedRun->Floor.Creatures.Num());
	}
	else if (SavedRun && SavedRun->Floor.IsOccupied()
			 && (SavedRun->Floor.Dungeon != Writer->HoldsTheDungeon()
				 || SavedRun->Floor.Floor != Writer->HoldsTheFloor()))
	{
		return Refused(FString::Printf(
			TEXT("the run was saved on floor %d of '%s', and this level is floor %d of '%s'"),
			SavedRun->Floor.Floor, *SavedRun->Floor.Dungeon.ToString(), Writer->HoldsTheFloor(),
			*Writer->HoldsTheDungeon().ToString()));
	}

	// 4. THE EMPIRE, INTO AN OBJECT NOTHING HOLDS YET. A record saved with no empire run going holds no cities, and
	// it is loaded as that: no empire, which the game starts when something asks for one.
	UCataclysmEmpireRun* RestoredEmpire = nullptr;
	if (SavedRun && SavedRun->Cities.Num() > 0)
	{
		RestoredEmpire = NewObject<UCataclysmEmpireRun>(Instance);
		FString Why;
		if (!FCataclysmSaveApply::RunInto(*SavedRun, *RestoredEmpire, Why))
		{
			WhyNoRun = FString::Printf(TEXT("the run record in '%s' would not go back: %s"), *RunSlot, *Why);
			SavedRun = nullptr;
			RestoredEmpire = nullptr;
		}
	}

	// 5. THE CHARACTER, WHICH REFUSES BEFORE IT CHANGES ANYTHING. THE RESTORED RUN IS THE GAME'S FIRST, none when the
	// record holds none: the character going back reads the empire upgrade tree for the tier its run has open
	// (`UCataclysmGameInstance::OpenTierFor`), when a Consumption mark of the old limits is measured against the residue
	// Residue Protocols leaves. With the run held before, or none, that was another character's tier or tier 1, the node
	// slept, the mark stayed, and the next save said the check was done. A RUN THAT COULD NOT BE READ is begun below,
	// after the character, whose tree its cities are built from: its character goes back with no run held.
	// THE RUN HELD BEFORE COMES BACK WHEN THE CHARACTER REFUSES, so a refused load still changes nothing.
	FCataclysmLoadReport Report;
	{
		UCataclysmEmpireRun* HeldBefore = Instance->EmpireRun.Get();
		Instance->EmpireRun = RestoredEmpire;
		FString Why;
		if (!FCataclysmSaveApply::CharacterInto(*SavedCharacter, Character, Report.SkillsRefused, Why))
		{
			Instance->EmpireRun = HeldBefore;
			return Refused(FString::Printf(TEXT("the character record would not go back: %s"), *Why));
		}
	}

	// WHERE THE SAVED CHARACTERS GO, which is out of the rock when their floor is carved otherwise now.
	TArray<FCataclysmSavedCharacterPlacement> CharactersOnTheFloor;
	if (SavedRun)
	{
		CharactersOnTheFloor = SavedRun->Floor.Characters;
	}

	// NOTHING BELOW REFUSES. The restored run is the game's already (step 5); a new one is begun when it could not be read.
	FGuid RunId;
	int32 ResumeFloor = 1; // The floor a resumed walk goes on at.
	if (SavedRun)
	{
		RunId = SavedRun->RunId;

		// AND THE EMPIRE UPGRADE TREE THE LOADED CHARACTER HOLDS, which the saved run does not: its cities and timers were
		// saved as the tree's base. The character went back above, so its tree is the one read. Issue #2741 slice 3a.
		// WRITING NOTHING INTO THE CITIES, which a tree changed in play does (issue #2859): they were saved holding what
		// they held under it.
		UCataclysmGameInstance::HandEmpireTreeBonusesToALoadedRun(&World);
		if (ACataclysmPlayerState* State = Character.GetPlayerState<ACataclysmPlayerState>())
		{
			State->RestoreRunKills(SavedRun->RunKills);
		}

		// THE FLOOR WITHOUT ITS CHARACTERS: the placement goes back once, last, below. `FloorInto` places the
		// record's characters too, and until 2026-10-30 this passed it the whole floor, so the character was placed
		// here, before the writer was told the loaded run, and placed again below. A character saved dead then died
		// here, and its death's write went to the slots the world began with rather than the loaded ones.
		FCataclysmSavedFloor OnlyTheFloor = SavedRun->Floor;
		OnlyTheFloor.Characters.Reset();

		if (DungeonMode && RestoredEmpire)
		{
			// A WALK OF THE BOSS DUNGEON SAVED BEFORE IT HAD ARENAS IS ENTERED AT THE FIRST ARENA, WITHOUT THE SAVED
			// FLOOR'S CONTENTS, whatever floor it was saved on: it was walked as the dungeon's floors, and none of them is
			// an arena. The record's own copy of the dungeon says so, as it was written: no arenas there, while the
			// restored run has given it some (`FCataclysmSaveApply::RunInto`). A walk saved in an arena resumes as any
			// walk does, its boss's health included. Slice S3; the coordinating session's Q3 and its answer 3 of
			// 2026-12-04. A floor past the arena count starts there too, as `ResumeEmpireDungeon` would refuse it. The
			// walk's counters still come back, as the ruling keeps run-long counters.
			const FCataclysmDungeon* Restored = RestoredEmpire->FindDungeon(SavedRun->CurrentDungeonId);
			const FCataclysmDungeon* AsWritten = SavedRun->Dungeons.FindByPredicate(
				[Id = SavedRun->CurrentDungeonId](const FCataclysmDungeon& Candidate) { return Candidate.DungeonId == Id; });
			const bool bWalkedAsFloors = AsWritten != nullptr && AsWritten->Arenas.Num() == 0;
			Report.bStartedAtTheFirstArena = Restored != nullptr && Restored->Type == ECataclysmDungeonType::Cataclysm
				&& Restored->Arenas.Num() > 0
				&& (bWalkedAsFloors || SavedRun->Floor.Floor > Restored->Arenas.Num());
			// AND A HOLLOW SAVED WHEN IT HAD 20 TO 50 FLOORS GOES ON AT THE FLOOR THE CONVERSION FOUND FOR IT, by the same
			// means: that floor is not the saved one, so nothing of the saved one belongs on it. 2026-12-23.
			Report.bStartedOnAHollowsNewFloor = Restored != nullptr && Restored->IsHollow() && AsWritten != nullptr
				&& AsWritten->HollowFrom > 0;
			// AND SO DOES A QUEST DUNGEON OF WAR SAVED BEFORE IT WAS THE SIEGE. 2027-01-01.
			Report.bStartedOnASiegesNewFloor = Restored != nullptr && Restored->IsTheSiege() && AsWritten != nullptr
				&& UCataclysmEmpireRun::IsAnOldSiege(*AsWritten);
			ResumeFloor = Report.bStartedAtTheFirstArena ? 1
				: Report.bStartedOnAHollowsNewFloor
					? UCataclysmEmpireRun::FloorOfAnOldHollow(SavedRun->Floor.Floor, AsWritten->Floors)
				: Report.bStartedOnASiegesNewFloor
					? UCataclysmEmpireRun::FloorOfAnOldSiege(SavedRun->Floor.Floor, AsWritten->Floors)
					: SavedRun->Floor.Floor;
			if (Report.OnAConvertedFloor())
			{
				UE_LOG(LogCataclysm, Log,
					   TEXT("Cataclysm.LoadCharacter: the walk was saved on floor %d of %d of %s %d. It goes on at floor "
							"%d of its new %d: the saved floor's %d creatures are dropped and its %d items lie at the "
							"entrance."),
					   SavedRun->Floor.Floor, AsWritten->Floors,
					   Report.bStartedOnASiegesNewFloor ? TEXT("War's Quest dungeon") : TEXT("Hollow"), SavedRun->CurrentDungeonId, ResumeFloor,
					   Restored->Floors, SavedRun->Floor.Creatures.Num(), SavedRun->Floor.GroundItems.Num());
			}
			if (Report.bStartedAtTheFirstArena)
			{
				UE_LOG(LogCataclysm, Log,
					   TEXT("Cataclysm.LoadCharacter: the walk was saved on floor %d of Cataclysm dungeon %d (%s), which "
							"has %d arenas: it begins again at the first arena, and the saved floor's %d creatures are "
							"dropped."),
					   SavedRun->Floor.Floor, SavedRun->CurrentDungeonId,
					   bWalkedAsFloors ? TEXT("walked as its floors when saved") : TEXT("deeper than its arenas"),
					   Restored->Arenas.Num(),
					   SavedRun->Floor.Creatures.Num());
			}

			// THE DUNGEON ENTERED AGAIN AT THE SAVED FLOOR, then the floor's creatures and drops put back onto what
			// it built. Asked of nothing that can refuse: every refusal of `ResumeEmpireDungeon` is asked above.
			Report.bResumedAWalk = DungeonMode->ResumeEmpireDungeon(
				SavedRun->CurrentDungeonId, ResumeFloor, SavedRun->Floor.bOnTheDarkFloor && !Report.OnAnotherFloor(),
				Report.OnAnotherFloor() ? 0 : SavedRun->Floor.DarkFloorFellFrom, &SavedRun->Walk);
			if (!Report.bResumedAWalk)
			{
				UE_LOG(LogCataclysm, Error, TEXT("Cataclysm.LoadCharacter: dungeon %d could not be entered again at "
												 "floor %d after every check for it had passed."),
					   SavedRun->CurrentDungeonId, ResumeFloor);
			}
			// NOTHING OF THE SAVED FLOOR ON THE FIRST ARENA: its creatures, minions, drops, used objects and rule state
			// were placed on a floor that is not this one. NOT EVEN AN EMPTY RESTORE, which clears the rebuilt floor
			// first (`FCataclysmSaveApply::DungeonFloorInto`) and would take the arena's boss with it.
			if (!Report.OnAnotherFloor())
			{
				// NOBODY INTO ROCK: a save made before the generator changed was made on other cells than these.
				if (const ACataclysmDungeonFloor* Rebuilt = DungeonMode->CurrentFloor)
				{
					const int32 Moved = FCataclysmSaveApply::PlacesOutOfTheRock(*Rebuilt, OnlyTheFloor);
					for (FCataclysmSavedCharacterPlacement& Placement : CharactersOnTheFloor)
					{
						Placement.Location = Rebuilt->OutOfTheRock(Placement.Location);
					}
					if (Moved > 0)
					{
						UE_LOG(LogCataclysm, Log,
							   TEXT("Cataclysm.LoadCharacter: %d saved places lie in rock on the floor as it is carved now, "
									"and were moved to the nearest walkable cell."),
							   Moved);
					}
				}
				const FCataclysmFloorRestored Floor = FCataclysmSaveApply::DungeonFloorInto(*DungeonMode, OnlyTheFloor);
				Report.CreaturesRestored = Floor.Creatures;
				Report.MinionsRestored = RelinkTheCreatures(Floor, OnlyTheFloor, Character, DungeonMode);

				// AND THE FLOOR OBJECTS THE PLAYER USED, MARKED USED WITHOUT THEIR REWARD OR COST, once the floor is
				// rebuilt and the walk is back. Issue #753, Group 3b.
				DungeonMode->RestoreFloorChoices(OnlyTheFloor.Choices, OnlyTheFloor.UsedObjects);

				// AND WHAT THE FLOOR'S RULE CREATURES LEFT, without any death's reward or cost again. Issue #753, 3c-1.
				DungeonMode->RestoreFloorRuleState(OnlyTheFloor.RuleState);
			}
			else if (Report.OnAConvertedFloor() && DungeonMode->CurrentFloor)
			{
				// THE ITEMS THAT LAY ON THE OLD FLOOR, in rings of eight around the new floor's entrance.
				for (int32 Index = 0; Index < OnlyTheFloor.GroundItems.Num(); ++Index)
				{
					FCataclysmSavedGroundItem Item = OnlyTheFloor.GroundItems[Index];
					const FVector Beside = FRotator(0.0f, 45.0f * (Index % 8), 0.0f).RotateVector(
						FVector(150.0f + 80.0f * (Index / 8), 0.0f, 0.0f));
					const FVector Where = DungeonMode->CurrentFloor->OutOfTheRock(
						DungeonMode->CurrentFloor->EntranceWorld() + Beside);
					Item.Location = FVector(Where.X, Where.Y, Item.Location.Z);
					FCataclysmSaveApply::GroundItemInto(World, Item);
				}
			}
		}
		else if (SavedRun->Floor.IsOccupied() && !bDropsTheSandboxFloor) // Not the sandbox's floor in the capital.
		{
			const FCataclysmFloorRestored Floor = FCataclysmSaveApply::FloorInto(World, OnlyTheFloor);
			Report.CreaturesRestored = Floor.Creatures;
			Report.MinionsRestored = RelinkTheCreatures(Floor, OnlyTheFloor, Character, nullptr);
		}
	}
	else
	{
		RunId = FGuid::NewGuid();
		// THE RUN'S CHANCE FROM THE CLOCK, A NEW RUN'S; ITS CATACLYSMS FROM THE CHARACTER, the same ones its last run at
		// this tier faced. Issue #1324 slice 6a.
		const int32 Seed = static_cast<int32>(FDateTime::Now().GetTicks() & 0x7FFFFFFF);
		Instance->BeginACharactersEmpireRun(Seed, SavedCharacter->CataclysmOrderSeed, ECataclysmSurgeMode::Static,
											static_cast<int32>(SavedCharacter->Partition.Lethality),
											SavedCharacter->DifficultyTier); // A load's new run: at the character's tier.
	}

	// A SOLO SELF-FOUND CHARACTER'S GOLD IS ALL ITS OWN: its balance is shared with nothing, so none of it can be gold of
	// earlier runs. A run record written before 2026-12-30 holds no `GoldOfThisRun` and reads 0, and a run begun above
	// because the record could not be read starts at 0; without this, what the character saved before that day would
	// be closed above 150,000 or 400,000 once it wins its present tier. AN ORDINARY CHARACTER IS LEFT AS READ: nothing
	// can tell what it earned from what its account held before. `docs/DECISIONS.md`, 2026-12-30.
	if (const ACataclysmPlayerState* State = Character.GetPlayerState<ACataclysmPlayerState>())
	{
		UCataclysmEmpireRun* Run = Instance->EmpireRun.Get();
		if (Run != nullptr && State->GetPartition().bSoloSelfFound)
		{
			Run->GoldOfThisRun = FMath::Max(Run->GoldOfThisRun, State->GetOwnGold());
		}
	}

	// THE WRITER GOES ON INTO THE LOADED SLOTS, FROM THE LOADED RECORDS, on the saved floor when there is one.
	const bool bSavedFloor = SavedRun && SavedRun->Floor.IsOccupied() && !bDropsTheSandboxFloor; // The level's own, then.
	// THE FIRST ARENA, WHEN THE WALK BEGAN AGAIN THERE (slice S3).
	const bool bAnotherFloor = Report.OnAnotherFloor();
	Writer->BeginRun(RunId, CharacterId,
					 bSavedFloor ? SavedRun->Floor.Dungeon : Writer->HoldsTheDungeon(),
					 bSavedFloor ? (bAnotherFloor ? ResumeFloor : SavedRun->Floor.Floor) : Writer->HoldsTheFloor(),
					 bSavedFloor && SavedRun->Floor.bOnTheDarkFloor && !bAnotherFloor,
					 bSavedFloor && !bAnotherFloor ? SavedRun->Floor.DarkFloorFellFrom : 0);
	Writer->AdoptLoaded(SavedRun, SavedCharacter);

	// THE PLACEMENT LAST, AND ONCE: a character saved at no health dies here, after the writer was told the loaded
	// run, so its death's write goes to the loaded slots.
	//
	// A RECORD WITH NO FLOOR PUTS BACK THE HEALTH AND THE POTIONS AND NOT THE PLACE: the capital's, and the hand-over a
	// trip between levels writes, whose place was in a level that is not this one. The character stays where this
	// level put it. Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17 (Q2).
	bool bPlaced = false;
	// NOT ON THE FIRST ARENA A DEEPER SAVE BEGINS AGAIN AT (slice S3): the place was on another floor, so the character
	// stays at the arena's entrance, where `ResumeEmpireDungeon` stood it, with its health and potions.
	const bool bPutInPlace = SavedRun && SavedRun->Floor.IsOccupied() && !Report.OnAnotherFloor();
	if (SavedRun && !bDropsTheSandboxFloor) // The sandbox's floor dropped in the capital: no place on it either.
	{
		for (const FCataclysmSavedCharacterPlacement& Placement : CharactersOnTheFloor)
		{
			if (Placement.CharacterId == CharacterId)
			{
				bPlaced = FCataclysmSaveApply::PlacementInto(Character, Placement, bPutInPlace); // A record with no floor: not in place.
				// WHERE IT STOOD, FOR THE LEVEL'S START: `PlacementInto` moves the character whenever the record holds a
				// floor, whatever its vitals did. Issue #2858.
				Report.bPutWhereSaved = bPutInPlace;
				Report.SavedLocation = Placement.Location;
				break;
			}
		}
	}

	// AND WHERE THE CHARACTER STANDS NOW, AND AGAIN A SECOND LATER. Issue #2858: a resume inside a dungeon logged
	// "placed where it was saved" while the character stood at the floor's entrance, because the level's start moved it
	// after this returned. The second line is what shows anything that moves it afterwards. A test world is never ticked,
	// so the second line is never written in a test.
	if (Report.bPutWhereSaved)
	{
		const FVector At = Character.GetActorLocation();
		UE_LOG(LogCataclysm, Log,
			   TEXT("Cataclysm.LoadCharacter: character %s was put back at X=%.0f Y=%.0f Z=%.0f, %.0f cm from where its "
					"record says it stood (X=%.0f Y=%.0f Z=%.0f) on floor %d of '%s'."),
			   *CharacterId.ToString(EGuidFormats::Digits), At.X, At.Y, At.Z,
			   FVector::Dist(At, Report.SavedLocation), Report.SavedLocation.X, Report.SavedLocation.Y,
			   Report.SavedLocation.Z, SavedRun->Floor.Floor, *SavedRun->Floor.Dungeon.ToString());

		const TWeakObjectPtr<ACataclysmPlayerCharacter> Loaded(&Character);
		const FVector SavedAt = Report.SavedLocation;
		FTimerHandle OneSecondLater;
		World.GetTimerManager().SetTimer(
			OneSecondLater,
			FTimerDelegate::CreateWeakLambda(&Character, [Loaded, SavedAt]()
			{
				if (const ACataclysmPlayerCharacter* Still = Loaded.Get())
				{
					const FVector Now = Still->GetActorLocation();
					UE_LOG(LogCataclysm, Log,
						   TEXT("Cataclysm.LoadCharacter: a second after the load the character stands at X=%.0f Y=%.0f "
								"Z=%.0f, %.0f cm from where its record says it stood."),
						   Now.X, Now.Y, Now.Z, FVector::Dist(Now, SavedAt));
				}
			}),
			1.0f, /*bLoop=*/false);
	}

	// NO SAVED POOLS PUT BACK: FILLED AT THE LOADED LEVEL. Issue #2744, ruled by the coordinating session on 2026-11-18.
	// The pawn was possessed before this load at the console variable's level, and possession filled its pools to that
	// level's maxima; the loaded level's stat line then lowered health with its maximum but not mana or shield, and
	// raised no pool at all. A placement puts back the pools the run record holds, through writes the attribute sets
	// hold inside the loaded maxima (`VitalsInto`), so it is left alone. Without one -- no run record, a run record with
	// no placement for this character, or the sandbox's floor dropped -- the save holds no pools, the character is
	// starting, and `ApplyChosenClassStats` fills them as possession does.
	if (!bPlaced)
	{
		Character.ApplyChosenClassStats(); // A load with no saved pools: full at the loaded level.
	}

	// A RESUMED WALK IS PAUSED UNTIL THE PLAYER'S FIRST PRESS. Issue #2970, the project owner, 2026-11-27: "Maybe just
	// make them load in paused?" LAST, after the placement, so nothing above runs in a paused world. ONLY A WALK RESUMED
	// INSIDE A DUNGEON: a load in the capital, entering a new floor and entering a new dungeon are not held. NOT A
	// CHARACTER THE PLACEMENT LEFT DEAD, whose death would otherwise wait for a key. Only the game's own controller
	// holds; a test scene's plain `APlayerController` does not.
	if (Report.bResumedAWalk && !UCataclysmSkillEffects::IsDead(&Character))
	{
		if (ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(Character.GetController()))
		{
			Report.bHeldUntilFirstInput = true;
			Controller->HoldUntilFirstInput();
		}
	}

	if (SavedRun)
	{
		Report.Outcome = ECataclysmLoadOutcome::Loaded;
		Report.Why = FString::Printf(
			TEXT("character %s and run %s were put back: %s, %d creatures, %s"),
			*CharacterId.ToString(EGuidFormats::Digits), *RunId.ToString(EGuidFormats::Digits),
			RestoredEmpire ? *FString::Printf(TEXT("day %d"), SavedRun->Day) : TEXT("no empire run"),
			Report.CreaturesRestored,
			bDropsTheSandboxFloor ? TEXT("the sandbox's floor it was saved on dropped, as this level has none")
			: bPlaced && bPutInPlace ? TEXT("placed where it was saved")
			: bPlaced ? TEXT("its health and potions put back, where this level starts it")
			: TEXT("with no placement saved"));
	}
	else
	{
		Report.Outcome = ECataclysmLoadOutcome::LoadedWithANewRun;
		Report.Why = FString::Printf(TEXT("character %s was put back and a new run, %s, was begun, because %s"),
									 *CharacterId.ToString(EGuidFormats::Digits),
									 *RunId.ToString(EGuidFormats::Digits), *WhyNoRun);
	}
	return Report;
}

namespace
{
	/** A record read out of a slot's text, writing nothing; null with `OutWhy` when it cannot be read. */
	template <typename TRecord>
	TRecord* ReadForAList(const FString& SlotName, int32 UserIndex, FString& OutWhy, FString* OutSlotRead = nullptr)
	{
		// THROUGH THE SAME READ AS A LOAD'S, so a slot that went bad is listed from its previous copy, as the load
		// will read it.
		FString Json;
		FString SlotRead;
		FString Message;
		ECataclysmSaveLoadResult Result = FCataclysmSaveStorage::ReadRecordText(SlotName, UserIndex, Json, SlotRead,
																				Message);
		if (OutSlotRead)
		{
			*OutSlotRead = SlotRead;
		}
		if (Result != ECataclysmSaveLoadResult::Loaded)
		{
			OutWhy = FString::Printf(TEXT("%s%s%s"), FCataclysmSaveStorage::Describe(Result),
									 Message.IsEmpty() ? TEXT("") : TEXT(": "), *Message);
			return nullptr;
		}
		TRecord* Record = Cast<TRecord>(FCataclysmSaveStorage::FromJson(Json, TRecord::StaticClass(),
																		GetTransientPackage(), Result, Message));
		if (!Record)
		{
			OutWhy = FString::Printf(TEXT("%s%s%s"), FCataclysmSaveStorage::Describe(Result),
									 Message.IsEmpty() ? TEXT("") : TEXT(": "), *Message);
		}
		return Record;
	}

	/** The first worn weapon's type, in the weapon slots' order, as `EquippedWeaponType` reads it, else empty. */
	FString WornWeaponTypeOf(const UCataclysmCharacterSave& Record)
	{
		const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
		if (!BaseTable)
		{
			return FString();
		}
		for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::WeaponSlots())
		{
			for (const FCataclysmWornItem& Worn : Record.WornGear)
			{
				if (Worn.Slot != Slot)
				{
					continue;
				}
				const FCataclysmItemBaseRow* Base = BaseTable->FindRow<FCataclysmItemBaseRow>(
					Worn.Item.Base, TEXT("SavedCharacters"), /*bWarnIfMissing=*/false);
				if (Base && !Base->WeaponType.IsEmpty())
				{
					return Base->WeaponType;
				}
			}
		}
		return FString();
	}
}

TArray<FCataclysmCharacterSummary> FCataclysmSaveLoad::SavedCharacters(int32 UserIndex)
{
	TArray<FCataclysmCharacterSummary> Out;
	ISaveGameSystem* System = IPlatformFeaturesModule::Get().GetSaveGameSystem();
	TArray<FString> Names;
	if (!System || !System->GetSaveGameNames(Names, UserIndex))
	{
		return Out;
	}

	const FString Prefix = TEXT("Character_");
	for (const FString& SlotName : Names)
	{
		// ONLY A CHARACTER'S OWN SLOT: its name is the prefix and the 32 digits of its identifier, so a backup an
		// older build's migration left, which has more after them, is left out.
		FGuid Id;
		if (!SlotName.StartsWith(Prefix, ESearchCase::CaseSensitive)
			|| !FGuid::ParseExact(SlotName.RightChop(Prefix.Len()), EGuidFormats::Digits, Id)
			|| UCataclysmSavePartition::CharacterSlotName(Id) != SlotName)
		{
			continue;
		}

		FCataclysmCharacterSummary& Row = Out.AddDefaulted_GetRef();
		Row.SlotName = SlotName;
		Row.CharacterId = Id;
		const UCataclysmCharacterSave* Record = ReadForAList<UCataclysmCharacterSave>(SlotName, UserIndex, Row.Why);
		if (!Record)
		{
			continue;
		}
		Row.bReadable = true;
		Row.Name = Record->CharacterName;
		Row.Level = Record->Level;
		Row.Partition = Record->Partition;
		Row.DifficultyTier = Record->DifficultyTier;
		Row.WeaponType = WornWeaponTypeOf(*Record);
		if (Row.WeaponType.IsEmpty() && !Record->StartingWeaponType.IsNone())
		{
			Row.WeaponType = Record->StartingWeaponType.ToString();
		}
		Row.bTimed = !Record->LastWrittenUtc.IsEmpty() && FDateTime::ParseIso8601(*Record->LastWrittenUtc, Row.LastWrittenUtc);

		// AND THE RUN IT IS IN, for its day and, when saved inside a dungeon, its floor (ruling 2).
		if (Record->CurrentRunId.IsValid())
		{
			Row.bInARun = true;
			Row.RunId = Record->CurrentRunId;
			FString RunWhy;
			if (const UCataclysmRunSave* Run = ReadForAList<UCataclysmRunSave>(
					UCataclysmSavePartition::RunSlotName(Record->CurrentRunId), UserIndex, RunWhy))
			{
				Row.bRunReadable = true;
				Row.Day = Run->Day;
				if (Run->Floor.IsOccupied())
				{
					Row.Dungeon = Run->Floor.Dungeon;
					Row.Floor = Run->Floor.Floor;
				}
			}
		}
	}

	// NEWEST FIRST; THEN THE UNTIMED BY NAME; THEN BY SLOT, so the order is the same every time.
	Out.Sort([](const FCataclysmCharacterSummary& A, const FCataclysmCharacterSummary& B)
	{
		if (A.bTimed != B.bTimed)
		{
			return A.bTimed;
		}
		if (A.bTimed && A.LastWrittenUtc != B.LastWrittenUtc)
		{
			return A.LastWrittenUtc > B.LastWrittenUtc;
		}
		if (A.Name != B.Name)
		{
			return A.Name < B.Name;
		}
		return A.SlotName < B.SlotName;
	});
	return Out;
}

namespace
{
	/**
	 * A character's record as the last write left it: a write still under way for its slot finishes first.
	 *
	 * NEVER FROM THE PREVIOUS COPY. A slot that cannot be opened at this moment, because a backup program holds it for one, is read
	 * from `<slot>_Previous`, which is right for a list and for a load. A change of look writes what it read back into the slot, so
	 * from there it would put an older character over a newer one.
	 */
	UCataclysmCharacterSave* CharacterRecordForItsLook(const FGuid& CharacterId, int32 UserIndex, FString& OutWhy)
	{
		const FString SlotName = UCataclysmSavePartition::CharacterSlotName(CharacterId);
		if (FCataclysmSaveStorage::HasAWriteInFlight(SlotName))
		{
			FCataclysmSaveStorage::FinishTheWrites();
		}
		FString SlotRead;
		UCataclysmCharacterSave* Record = ReadForAList<UCataclysmCharacterSave>(SlotName, UserIndex, OutWhy, &SlotRead);
		if (!SlotRead.IsEmpty() && SlotRead != SlotName)
		{
			OutWhy = TEXT("This character's save can't be read right now. Try again.");
			return nullptr;
		}
		return Record;
	}
}

bool FCataclysmSaveLoad::LookOf(const FGuid& CharacterId, int32 UserIndex, FCataclysmCharacterLook& OutLook, FString& OutWhy)
{
	const UCataclysmCharacterSave* Record = CharacterRecordForItsLook(CharacterId, UserIndex, OutWhy);
	if (!Record)
	{
		return false;
	}
	OutLook = Record->Look.Allowed();
	return true;
}

bool FCataclysmSaveLoad::WornBasesOf(const FGuid& CharacterId, int32 UserIndex, TArray<CataclysmPlayerFigure::FWornBase>& OutBases, FString& OutWhy)
{
	const UCataclysmCharacterSave* Record = CharacterRecordForItsLook(CharacterId, UserIndex, OutWhy);
	if (!Record)
	{
		return false;
	}
	OutBases.Reset();
	for (const FCataclysmWornItem& Worn : Record->WornGear)
	{
		OutBases.Emplace(Worn.Item.Base, CataclysmPlayerFigure::ConditionOfItem(Worn.Item));
	}
	return true;
}

bool FCataclysmSaveLoad::ChangeLook(const FGuid& CharacterId, const FCataclysmCharacterLook& Look, int32 UserIndex, FString& OutWhy)
{
	UCataclysmCharacterSave* Record = CharacterRecordForItsLook(CharacterId, UserIndex, OutWhy);
	if (!Record)
	{
		return false;
	}
	Record->Look = Look.Allowed(); // A change of look: the one field that is written anew.
	return FCataclysmSaveStorage::WriteToSlot(Record, UCataclysmSavePartition::CharacterSlotName(CharacterId), UserIndex, OutWhy);
}

TArray<FString> FCataclysmSaveLoad::SlotsToDelete(const FCataclysmCharacterSummary& Row,
												  const TArray<FString>& AllSlotNames,
												  const TArray<FCataclysmCharacterSummary>& OtherRows)
{
	TArray<FString> Out;
	const FString CharacterSlot = UCataclysmSavePartition::CharacterSlotName(Row.CharacterId);
	if (!Row.CharacterId.IsValid() || !AllSlotNames.Contains(CharacterSlot))
	{
		return Out;
	}
	Out.Add(CharacterSlot); // A delete's: the character's own slot, by its exact name.

	// AN UNREADABLE RECORD: ITS SLOT ONLY (Q2). Its run cannot be known, and its backups are how it is recovered.
	if (!Row.bReadable)
	{
		return Out;
	}

	TArray<FString> Records = {CharacterSlot};
	if (Row.RunId.IsValid())
	{
		bool bNamedByAnother = false;
		for (const FCataclysmCharacterSummary& Other : OtherRows)
		{
			if (Other.SlotName != Row.SlotName && Other.RunId == Row.RunId) // A delete's: a run another character names stays.
			{
				bNamedByAnother = true;
			}
		}
		const FString RunSlot = UCataclysmSavePartition::RunSlotName(Row.RunId);
		if (!bNamedByAnother && AllSlotNames.Contains(RunSlot))
		{
			Out.Add(RunSlot);
			Records.Add(RunSlot);
		}
	}

	// THE COPIES THE DURABLE WRITE KEEPS BESIDE THOSE SLOTS, `<slot>_Previous` and `<slot>_Writing`, when they are
	// there. Added after their slots, so the delete, which runs this list from the end, removes them first.
	for (const FString& Record : Records)
	{
		for (const FString& Copy :
			 {FCataclysmSaveStorage::PreviousSlotOf(Record), FCataclysmSaveStorage::WritingSlotOf(Record)})
		{
			if (AllSlotNames.Contains(Copy)) // A delete's: the record's own copies.
			{
				Out.Add(Copy);
			}
		}
	}

	// THE BACKUPS OF THOSE SLOTS, `<slot>_BackupOfVersion<N>` exactly: the slot's whole name, the infix, then digits only.
	// Nothing writes one since the migrations were removed (2026-11-27), but an older build's may still be on disk.
	for (const FString& Record : Records)
	{
		const FString Prefix = Record + FCataclysmSaveStorage::BackupInfix;
		for (const FString& Name : AllSlotNames)
		{
			if (!Name.StartsWith(Prefix, ESearchCase::CaseSensitive))
			{
				continue;
			}
			const FString Version = Name.RightChop(Prefix.Len());
			bool bDigitsOnly = !Version.IsEmpty();
			for (const TCHAR Character : Version)
			{
				bDigitsOnly = bDigitsOnly && FChar::IsDigit(Character);
			}
			if (bDigitsOnly) // A delete's: a backup's version, digits only.
			{
				Out.Add(Name);
			}
		}
	}
	return Out;
}

bool FCataclysmSaveLoad::DeleteCharacter(const FCataclysmCharacterSummary& Row,
										 const TArray<FCataclysmCharacterSummary>& OtherRows, int32 UserIndex,
										 const UWorld* World, TArray<FString>& OutDeleted, FString& OutWhy)
{
	OutDeleted.Reset();
	const UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(World);
	if (Writer && Writer->IsWriting()) // A delete's: never while a run is being saved.
	{
		OutWhy = TEXT("a run is being saved here; a character is deleted only from the character select screen");
		return false;
	}

	ISaveGameSystem* System = IPlatformFeaturesModule::Get().GetSaveGameSystem();
	TArray<FString> Names;
	if (!System || !System->GetSaveGameNames(Names, UserIndex))
	{
		OutWhy = TEXT("the saves could not be listed");
		return false;
	}
	const TArray<FString> Slots = SlotsToDelete(Row, Names, OtherRows);
	if (Slots.IsEmpty())
	{
		OutWhy = FString::Printf(TEXT("there is no save named %s to delete"), *Row.SlotName);
		return false;
	}

	// WRITES IN FLIGHT FINISH FIRST, as every test's `Delete` waits for them.
	const double GiveUpAt = FPlatformTime::Seconds() + 2.0;
	for (const FString& Slot : Slots)
	{
		while (FCataclysmSaveStorage::HasAWriteInFlight(Slot))
		{
			if (FPlatformTime::Seconds() > GiveUpAt)
			{
				OutWhy = FString::Printf(TEXT("%s is still being written; nothing was deleted"), *Slot);
				return false;
			}
			FPlatformProcess::Sleep(0.01f);
		}
	}

	// THE CHARACTER SLOT LAST, so a delete that stops part way leaves the character listed and deletable again.
	for (int32 Index = Slots.Num() - 1; Index >= 0; --Index)
	{
		if (!UGameplayStatics::DeleteGameInSlot(Slots[Index], UserIndex))
		{
			OutWhy = FString::Printf(TEXT("%s could not be deleted; %d of %d were"), *Slots[Index], OutDeleted.Num(),
									 Slots.Num());
			return false;
		}
		OutDeleted.Add(Slots[Index]);
	}
	UE_LOG(LogCataclysm, Log, TEXT("A character was deleted: %s"), *FString::Join(OutDeleted, TEXT(", ")));
	return true;
}

const TCHAR* FCataclysmSaveLoad::Describe(ECataclysmLoadOutcome Outcome)
{
	switch (Outcome)
	{
		case ECataclysmLoadOutcome::Loaded:            return TEXT("Loaded");
		case ECataclysmLoadOutcome::LoadedWithANewRun: return TEXT("Loaded with a new run");
		case ECataclysmLoadOutcome::Refused:           return TEXT("Refused, and nothing was changed");
	}
	return TEXT("An unnamed outcome");
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmLoadCharacter(
	TEXT("Cataclysm.LoadCharacter"),
	TEXT("Load a saved character and the run it is in, by the character's id: the 32 hex digits after "
		 "'Character_' in its save file's name. Issue #753."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerCharacter* Character =
				Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (!Character)
			{
				Ar.Log(TEXT("There is no player character. Press Play first."));
				return;
			}

			FGuid CharacterId;
			if (Args.Num() < 1 || !FGuid::Parse(Args[0], CharacterId))
			{
				Ar.Log(TEXT("Cataclysm.LoadCharacter <character id>. The id is the 32 hex digits after 'Character_' "
							"in the save file's name, in the game's SaveGames folder."));
				return;
			}

			const FCataclysmLoadReport Report = FCataclysmSaveLoad::CharacterAndRun(*World, *Character, CharacterId);
			const FString Line = FString::Printf(TEXT("%s: %s. %d saved skill choices refused."),
												 FCataclysmSaveLoad::Describe(Report.Outcome), *Report.Why,
												 Report.SkillsRefused);
			Ar.Log(*Line);
			UE_LOG(LogCataclysm, Log, TEXT("Cataclysm.LoadCharacter: %s"), *Line);
		}));
