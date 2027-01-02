// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Save/CataclysmSavePartition.h"

class ACataclysmPlayerCharacter;
class UWorld;
struct FCataclysmCharacterLook;

/** What a load did. */
enum class ECataclysmLoadOutcome : uint8
{
	/** The character and its run were put back. */
	Loaded,

	/** The character was put back, and a new run was begun because its run could not be read. */
	LoadedWithANewRun,

	/** Nothing was changed. */
	Refused,
};

/** What a load did, and why, in a sentence a person can read. */
struct CATACLYSM_API FCataclysmLoadReport
{
	ECataclysmLoadOutcome Outcome = ECataclysmLoadOutcome::Refused;

	/** Why it was refused, why a new run was begun, or what came back. */
	FString Why;

	/** Saved skill choices `AssignSkill` refused; see `FCataclysmSaveApply::CharacterInto`. */
	int32 SkillsRefused = 0;

	/** Creatures put back on the floor. */
	int32 CreaturesRestored = 0;

	/** Minions, gadgets and traps the player commanded, put back (`FCataclysmSaveApply::MinionInto`). */
	int32 MinionsRestored = 0;

	/**
	 * Whether the character was put back where its record says it stood: a placement found for it, on a record that
	 * holds a floor. False for a record with no floor (the character stays at the level's own start), a dropped sandbox
	 * floor, a run that could not be read and a refusal. WHAT A LEVEL'S START READS SO IT DOES NOT MOVE THE CHARACTER
	 * AFTERWARDS: `ACataclysmDungeonGameMode::StartPlay` stood it at the floor's entrance after the load until issue
	 * #2858.
	 */
	bool bPutWhereSaved = false;

	/** Where the record says the character stood, when `bPutWhereSaved`. */
	FVector SavedLocation = FVector::ZeroVector;

	/**
	 * Whether the load entered a dungeon again at the floor it was saved on (`ACataclysmDungeonGameMode::
	 * ResumeEmpireDungeon` succeeded): a walk resumed. False in the capital, with no run record, and on a refusal.
	 * Issue #2970.
	 */
	bool bResumedAWalk = false;

	/**
	 * Whether the walk was resumed at the first arena of a Cataclysm dungeon, without the saved floor's contents,
	 * because it was saved before the dungeon had arenas, on any floor, or on a floor deeper than its arena count. A
	 * walk saved in an arena resumes as any walk does. Slice S3 of `docs/Proposal_Cataclysm_Boss_Room.md`, the
	 * coordinating session's answers of 2026-12-04 (Q3, "arena 1, with the saved floor's contents dropped", and its
	 * answer 3, which made it any floor of a walk saved before the arenas). The character's health and potion charges
	 * come back, and its place does not.
	 */
	bool bStartedAtTheFirstArena = false;

	/**
	 * Whether the walk was resumed on another floor of a Hollow than the saved one, because the run was saved when a
	 * Hollow had 20 to 50 floors (`UCataclysmEmpireRun::GiveOldHollowsFourFloors`). As for the first arena, the saved
	 * floor's contents are dropped and the character stands at the entrance; the items that lay there lie beside it.
	 * 2026-12-23.
	 */
	bool bStartedOnAHollowsNewFloor = false;

	/** The same of a Quest dungeon of War saved before it was the siege (`UCataclysmEmpireRun::GiveOldSiegesEightFloors`). 2027-01-01. */
	bool bStartedOnASiegesNewFloor = false;

	/** Either of these two: the floor resumed is the one the conversion found for the saved one. */
	bool OnAConvertedFloor() const { return bStartedOnAHollowsNewFloor || bStartedOnASiegesNewFloor; }

	/** Any of the three above: the floor resumed is not the floor saved. */
	bool OnAnotherFloor() const { return bStartedAtTheFirstArena || OnAConvertedFloor(); }

	/**
	 * Whether the load asked the game's controller to pause the resumed walk until the first press
	 * (`ACataclysmPlayerController::HoldUntilFirstInput`). False when no walk was resumed, when the placement left the
	 * character dead, and when the character's controller is not the game's. Issue #2970.
	 */
	bool bHeldUntilFirstInput = false;
};

/**
 * Reading a saved character and its run back into a running game. Issue #753, the start-up step, ruled 2026-10-30.
 *
 * WHAT CHOOSES THE CHARACTER IS A CONSOLE COMMAND FOR NOW, `Cataclysm.LoadCharacter <character id>`, as the ruling
 * of 2026-10-29 says: the test path now, a character select screen as the design (#49).
 *
 * THE ORDER, AND WHY. Everything that can refuse is asked before anything is changed, so a refusal changes nothing:
 *   1. the character record is read; a record that cannot be read, or one written by a newer build, is refused;
 *   2. the run record `CurrentRunId` names is read; one written by a newer build refuses the whole load;
 *   3. a run saved inside an empire dungeon refuses the whole load unless this level's dungeon can enter it again
 *      at its floor; a run saved outside one, on a floor this level is not, refuses it too;
 *   4. the run is put into a new run object, which nothing holds yet;
 *   5. the character is put back, `FCataclysmSaveApply::CharacterInto`, which refuses before changing anything.
 * Then the run becomes the game's, the run's kills go back, a dungeon is entered again at the saved floor
 * (`ACataclysmDungeonGameMode::ResumeEmpireDungeon`), the floor's creatures and drops go back, the writer is told the
 * loaded identifiers and handed the loaded records, and the character's placement goes back LAST and once: a
 * character saved at no health dies there, and the death's own write reaches the loaded slots.
 *
 * A RUN THAT CANNOT BE READ BEGINS A NEW ONE AND SAYS SO: no run named, an empty slot, a file that will not read, or a
 * record `FCataclysmSaveApply::RunInto` refuses. #753's acceptance criteria. A RUN WRITTEN BY A NEWER BUILD IS NOT
 * ONE OF THOSE, ruled 2026-10-30: it refuses the whole load, because a new run would replace the character's
 * `CurrentRunId` at its next write and lose the newer run (`docs/Save_System_Design.md` section 5, rule 5).
 *
 * A RUN SAVED INSIDE AN EMPIRE DUNGEON IS ENTERED AGAIN, since the dungeon step of 2026-10-30, because the death's
 * days are charged only while the dungeon is entered. Where it cannot be (no dungeon in this level, a walk already
 * under way, a dungeon or floor the record does not hold) it is refused whole. THE WALK'S AND THE FLOOR'S RULE STATE
 * IS NOT SAVED, and comes back as a floor starting; #753's next step saves what carries across floors.
 */
/**
 * One saved character, as the character select screen lists it. Issue #753, select-screen step 2, ruled 2026-10-31.
 *
 * AN UNREADABLE SLOT IS LISTED, NOT HIDDEN (ruling 2): `bReadable` false, `Why` saying what reading it said, and only the
 * slot and the identifier its name gives.
 */
struct CATACLYSM_API FCataclysmCharacterSummary
{
	FString SlotName;
	FGuid CharacterId;
	bool bReadable = false;
	FString Why;

	FString Name;
	int32 Level = 0;
	FCataclysmCharacterPartition Partition;

	/** The character's difficulty tier, from its record. Issue #1472. */
	int32 DifficultyTier = 1;

	/** The first worn weapon's type, in the weapon slots' order, else the type chosen at creation, else empty. */
	FString WeaponType;

	/** Whether the record names a run, and whether that run's record could be read for its day and floor. */
	bool bInARun = false;
	bool bRunReadable = false;
	int32 Day = 0;

	/** The run the record names, which a delete removes with it (select-screen step 5); invalid when it names none. */
	FGuid RunId;

	/** The dungeon and floor the run was saved on; `Floor` 0 when it was saved outside a dungeon. */
	FName Dungeon;
	int32 Floor = 0;

	/** When the record was last written; `bTimed` false for a record written before the time was saved. */
	bool bTimed = false;
	FDateTime LastWrittenUtc;
};

struct CATACLYSM_API FCataclysmSaveLoad
{
	/**
	 * Load one character, and the run it is in, into `Character` and the world's game.
	 *
	 * NEEDS a world whose save writer is writing, which is what names this level's floor, and a game instance of this
	 * game's class, which is what holds a run. Refused without either.
	 */
	static FCataclysmLoadReport CharacterAndRun(UWorld& World, ACataclysmPlayerCharacter& Character,
												const FGuid& CharacterId);

	/** The outcome in words. */
	static const TCHAR* Describe(ECataclysmLoadOutcome Outcome);

	/**
	 * Every saved character, newest first by its record's last write, then those with no time by name, then by slot.
	 *
	 * FOUND BY SCANNING THE `Character_` SLOTS the save system holds (ruling 1), not from the account records: a Solo
	 * Self-Found character has no account record, and the account record's list is never written. A backup an older
	 * build's migration left is left out.
	 *
	 * READS AND WRITES NOTHING. A record of another build's version -- older or newer -- is listed as unreadable with the
	 * refusal as its reason, and its file is left as it is (issue #2928 slice 12, 2026-11-27).
	 */
	static TArray<FCataclysmCharacterSummary> SavedCharacters(int32 UserIndex);

	/** The look in a character's record. False, with why, for a record that cannot be read. */
	static bool LookOf(const FGuid& CharacterId, int32 UserIndex, FCataclysmCharacterLook& OutLook, FString& OutWhy);

	/** The bases of the items a character's record says it has on, each with how well kept its item is drawn, for its figure in the front end. False, with why, for a record that cannot be read. */
	static bool WornBasesOf(const FGuid& CharacterId, int32 UserIndex, TArray<CataclysmPlayerFigure::FWornBase>& OutBases, FString& OutWhy);

	/**
	 * Changes the look in a character's record, brought into its limits, and nothing else of it: not its place in the list either,
	 * which is the time it was last played. The owner's sliders of 2026-12-30, for a character that exists. False, with why, and the
	 * record as it was, when it cannot be read or written; also when only its previous copy can be read, which is older. NOT FOR A CHARACTER BEING PLAYED: the writer would write its own over it.
	 */
	static bool ChangeLook(const FGuid& CharacterId, const FCataclysmCharacterLook& Look, int32 UserIndex, FString& OutWhy);

	/**
	 * Exactly the slots deleting `Row`'s character removes, among `AllSlotNames`, its character slot first. Select-screen
	 * step 5, ruled 2026-11-01. EVERY NAME IS BUILT FROM AN IDENTIFIER AND MATCHED WHOLE, never by a pattern:
	 *
	 * - its character slot, `Character_<its identifier>`;
	 * - for a record that reads, its run's slot, `Run_<the run it names>` (ruling 6), unless one of `OtherRows` names the
	 *   same run, which solo play never does;
	 * - and the backups an older build's migration left of those two slots, `<slot>_BackupOfVersion` and digits only (Q1).
	 *
	 * AN UNREADABLE RECORD GIVES ITS CHARACTER SLOT ONLY (Q2): its run cannot be known, and its backups are kept, being the
	 * only way to recover it. Empty when the character slot is not among `AllSlotNames`.
	 */
	static TArray<FString> SlotsToDelete(const FCataclysmCharacterSummary& Row, const TArray<FString>& AllSlotNames,
										 const TArray<FCataclysmCharacterSummary>& OtherRows);

	/**
	 * Deletes `Row`'s character: the slots `SlotsToDelete` names among those the save system holds, its character slot
	 * last, so a delete that stops part way leaves the character listed. Writes in flight to any of them finish first.
	 *
	 * OUTSIDE A RUN ONLY: refused, deleting nothing, when `World`'s save writer is writing. False with why when nothing
	 * can be deleted or a delete fails; `OutDeleted` holds what was deleted either way.
	 */
	static bool DeleteCharacter(const FCataclysmCharacterSummary& Row, const TArray<FCataclysmCharacterSummary>& OtherRows,
								int32 UserIndex, const UWorld* World, TArray<FString>& OutDeleted, FString& OutWhy);
};
