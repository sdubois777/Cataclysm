// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Subsystems/WorldSubsystem.h"
#include "CataclysmSaveWriter.generated.h"

class UCataclysmCharacterSave;
class UCataclysmSaveRecord;
class UCataclysmRunSave;
struct FCataclysmSavedFloor;

/**
 * The thing that decides a save is due and writes it.
 *
 * **THE GAME SAVES ITSELF AND THERE IS NO MANUAL SAVE.** The project owner set
 * that on 2026-08-20: a Hardcore character must not be able to leave a losing
 * boss fight by closing the game, and a player who is cut off must come back
 * where they were. `docs/Save_System_Design.md` section 6 is the whole of it.
 *
 * A WORLD SUBSYSTEM, so there is exactly one per world and anything with a world
 * pointer can reach it without being handed one. `NoteTriggerIn` below is the
 * one-line form every call site uses.
 *
 * IT WRITES NOTHING UNTIL SOMETHING SAYS WHICH RUN IS BEING PLAYED. A record is
 * stored in a slot named after a generated identifier -- see
 * `UCataclysmSavePartition` -- and until `BeginRun` supplies one there is no
 * slot to write to. That is not a switch: `FCataclysmSaveStorage::WriteToSlot`
 * refuses an empty slot name on purpose, because writing to one would put every
 * character in the game into a single shared file.
 *
 * WHAT IS DELIBERATELY NOT HERE. Loading. `FCataclysmSaveLoad` reads a character
 * and its run back and hands both records here through `AdoptLoaded`, so the
 * writing goes on into the same slots. Issue #753, the start-up step.
 */
UCLASS()
class CATACLYSM_API UCataclysmSaveWriter : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	//~ Reaching it.

	/** The writer for a world, or null when there is no world. */
	static UCataclysmSaveWriter* In(const UWorld* World);

	/**
	 * Tell the writer something happened, from anywhere that has a world.
	 *
	 * SAFE WHEN THERE IS NO WRITER AT ALL, which is what every call site needs:
	 * an enemy dying in a test world with no subsystem must not have to check.
	 */
	static void NoteTriggerIn(const UWorld* World, ECataclysmSaveTrigger Trigger);

	//~ Being told what to do.

	/**
	 * Say which run and which character this session is playing, and where they
	 * are.
	 *
	 * THE GAME MODE CALLS THIS with a run started fresh each session, and
	 * `FCataclysmSaveLoad` calls it again with a loaded character's identifiers,
	 * so the writing goes on into the slots the load came from (#753). **There is
	 * no new-game or continue flow yet**: the console command
	 * `Cataclysm.LoadCharacter` is the only way a save is read back.
	 */
	void BeginRun(const FGuid& InRunId, const FGuid& InCharacterId,
				  FName InDungeon, int32 InFloor, bool bInOnTheDarkFloor = false,
				  int32 InDarkFloorFellFrom = 0);

	/** Whether a run has been begun, so there is somewhere to write. */
	bool IsWriting() const { return RunId.IsValid() && CharacterId.IsValid(); }

	/**
	 * Start every later write from these records rather than from fresh ones. Issue #753, the start-up step.
	 *
	 * WHY A LOAD NEEDS IT. Each write fills only the fields the game holds and leaves the rest of the record as it
	 * was. A fresh record would write the character's name, partition, residue and stash as empty into the slot the
	 * load came from. CALL IT AFTER `BeginRun`. A null run record is taken as given: the next write starts a fresh one.
	 */
	void AdoptLoaded(UCataclysmRunSave* Run, UCataclysmCharacterSave* Character);

	/**
	 * The character the writer writes, whose identifier names its slot; invalid until `BeginRun`. A won run reads it
	 * for a character that never drew a Cataclysm order seed, which the record is written with the seed this
	 * identifier gives (`UCataclysmGameInstance::BeginTheRunAfterAWin`, issue #1324 slice 6e).
	 */
	const FGuid& HoldsTheCharacter() const { return CharacterId; }

	/** The dungeon name and the floor number the writer holds, which a load compares with the record's floor. */
	FName HoldsTheDungeon() const { return Dungeon; }
	int32 HoldsTheFloor() const { return Floor; }

	/**
	 * Write the character record and the run record for a trip to another level, before this returns, and write
	 * nothing more from this level. Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17.
	 *
	 * A TRIP IS A SAVE AND A CONTINUE. The next level loads the character from these two records, by the identifier
	 * this returns, which the caller puts on the game instance (`UCataclysmGameInstance::PendingCharacterId`).
	 *
	 * WITH NO FLOOR. The records are written with no dungeon and floor 0, so the run record holds the characters'
	 * placements and nothing of the floor being left (`FloorRecordNow`), the capital accepts it, a Continue after a
	 * quit during the load opens the capital, and the load puts back the health and potions without the place.
	 *
	 * SYNCHRONOUSLY, through `ECataclysmSaveTrigger::LeavingTheLevel`, which also ignores the once-a-frame rule: the
	 * last floor's clear, a win and a death all write the run record in the frame the player leaves.
	 *
	 * AND THEN IT STOPS: the run and the character it held are forgotten, so `IsWriting` answers false and no clock,
	 * creature or item in the level being left can write over the hand-over before the level changes.
	 *
	 * OR WITH THE FLOOR IT IS ON, for a campaign kept in the middle of a walk (`UCataclysmKeptCampaign::Keep`): the run
	 * record then holds the walk whole, as the writes during play do, and the load that gives it back resumes it.
	 *
	 * @param bWithItsFloor  whether the run record keeps the dungeon, the floor and what stands on it
	 * @return the character the records hold; invalid, with the writer still writing, when it was not writing or
	 *         either record could not be written. A caller must not travel then: the next level would load an older
	 *         record, and the character would lose what it did since.
	 */
	FGuid HandOver(bool bWithItsFloor = false);

	/** Whether this writer handed its character over to another level, and so writes nothing more. For a test. */
	bool HasHandedOver() const { return bHandedOver; }

	/**
	 * Something happened that the design says is worth writing for.
	 *
	 * A DEATH IS WRITTEN BEFORE THIS RETURNS. Everything else is handed to the
	 * save system and this returns immediately.
	 *
	 * @return whether a write was started
	 */
	bool NoteTrigger(ECataclysmSaveTrigger Trigger);

	/**
	 * Which floor the party is on.
	 *
	 * `ACataclysmDungeonGameMode::GoToFloor` calls it when the player takes the
	 * stairs down. It was written when the save system was built and nothing
	 * called it until then, because nothing changed floors.
	 *
	 * AND WHETHER THAT FLOOR IS THE DARK FLOOR A FALL LEADS TO, with the floor fallen from. Issues #1820 and #41,
	 * 2026-10-09. The dark floor carries the number of the floor its stairs lead to, so leaving it by its stairs
	 * changes neither the dungeon nor the number. This returns without writing only when all four are what it
	 * holds, so that change is written too. Both default to "not the dark floor", and a caller that passes
	 * neither is answered exactly as before.
	 */
	void SetFloor(FName InDungeon, int32 InFloor, bool bInOnTheDarkFloor = false,
				  int32 InDarkFloorFellFrom = 0);

	/**
	 * The floor as a run record written now would hold it: what `FCataclysmSaveGather::FloorFrom` reads off the
	 * world, with the dark floor's two fields. `WriteTheRunRecord` fills the record's floor with this and nothing
	 * else, so a test can read what a write stores without waiting for one: the run record is written at most
	 * once a frame, and a test's whole body is one frame. False, and nothing filled, with no world.
	 */
	bool FloorRecordNow(FCataclysmSavedFloor& OutFloor) const;

	/** Whether the writer holds the floor as the dark floor, and the floor fallen from. For a test. */
	bool HoldsTheDarkFloor() const { return bOnTheDarkFloor; }
	int32 HoldsTheFloorFallenFrom() const { return DarkFloorFellFrom; }

	/** How many times `SetFloor` was told something it did not already hold, and so raised its trigger. */
	int32 FloorChangesNoted() const { return FloorChangesNotedCount; }

	//~ The clock, and health.

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Seconds since the clock last wrote. */
	float SecondsSinceTheClockWrote() const { return SecondsSinceClockWrite; }

	/** The share of maximum health the character had when it was last looked at. */
	float LastHealthFractionSeen() const { return LastHealthFraction; }

	//~ What happened, for a test and for a log line.

	/** How many writes have been started, of any kind. */
	int32 WritesStarted() const { return StartedCount; }

	/** How many of those were written before the frame ended. */
	int32 SynchronousWrites() const { return SynchronousCount; }

	/** How many triggers were refused because no run has been begun. */
	int32 TriggersWithNowhereToWrite() const { return NowhereToWriteCount; }

	/** The last trigger that was noted, whether or not it wrote. */
	ECataclysmSaveTrigger LastTrigger() const { return LastTriggerSeen; }

	/** The run record as it was last built. Null until something has been written. */
	const UCataclysmRunSave* LastRunRecord() const { return LastRun; }

	/** The character record as it was last built or adopted. Null until then. */
	const UCataclysmCharacterSave* LastCharacterRecord() const { return LastCharacter; }

	//~ Which slots it writes to.

	FString RunSlotName() const;
	FString CharacterSlotName() const;

	/**
	 * Which player this is, for the save system's own user index.
	 *
	 * ZERO, AND THERE IS NO SECOND PLAYER TO BE ANYTHING ELSE. Split-screen is
	 * not in the design; co-operative play is networked, so each player has
	 * their own machine and their own index zero.
	 */
	static constexpr int32 UserIndex = 0;

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	/** Build the run record from the world as it stands, and write it. */
	bool WriteTheRunRecord(ECataclysmSaveTrigger Trigger);

	/** Build the character record from the world as it stands, and write it. */
	bool WriteTheCharacterRecord(ECataclysmSaveTrigger Trigger);

	/**
	 * Write the account record the game instance holds, the bank a defeated dungeon added to
	 * (`UCataclysmGameInstance::HeldAccount`), to its partition's slot. Nothing is gathered from the world: the record
	 * is the game instance's and is written as it stands. False with no game instance of this project's or no record
	 * held. Issue #52.
	 */
	bool WriteTheAccountRecord(ECataclysmSaveTrigger Trigger);

	/** Send one record to its slot, synchronously or not as the trigger requires. */
	bool Write(const UCataclysmSaveRecord* Record, const FString& SlotName,
			   ECataclysmSaveTrigger Trigger);

	/** Look at the character's health and write if it fell through the line. */
	void CheckHealth();

	UPROPERTY(Transient)
	TObjectPtr<UCataclysmRunSave> LastRun;

	UPROPERTY(Transient)
	TObjectPtr<UCataclysmCharacterSave> LastCharacter;

	FGuid RunId;
	FGuid CharacterId;
	FName Dungeon;
	int32 Floor = 0;

	/** Whether the floor is the dark floor a fall leads to, and the floor fallen from. See `SetFloor`. */
	bool bOnTheDarkFloor = false;
	int32 DarkFloorFellFrom = 0;
	int32 FloorChangesNotedCount = 0;

	/** Whether `HandOver` wrote the records for a trip and the writer stopped. */
	bool bHandedOver = false;

	float SecondsSinceClockWrite = 0.0f;

	/**
	 * The character's share of maximum health when it was last looked at.
	 *
	 * STARTS AT ONE RATHER THAN ZERO, so that a character which begins the
	 * session below the threshold writes on the first tick rather than never.
	 * Starting at zero would mean the "was above, is below" test never saw a
	 * crossing for a character that was already hurt.
	 */
	float LastHealthFraction = 1.0f;

	/**
	 * The frame the run record was last written on.
	 *
	 * WHAT IT IS FOR: several creatures dying in one frame is ordinary, and
	 * every one of them raises a trigger. Without this each would build the
	 * whole floor into JSON and hand it over separately, and every one of
	 * those writes but the last would be overwritten by the next before it
	 * reached the disk.
	 *
	 * A DEATH, AND THE PROCESSING OF ONE, IGNORE IT:
	 * `UCataclysmSaveTriggers::WritesEvenIfTheRunWasWrittenThisFrame`. A death
	 * must be written whatever else happened in the frame, which is the one rule
	 * section 6 does not relax, and the write after it is paid for must replace
	 * the unpaid death on disk (#753). So do a won run (#1324 slice 6e) and a
	 * new character (#2733), whose writes record a run that an earlier write in
	 * the same frame gathered before it existed; and, since #2733 slice 3, the
	 * hand-over before a level change and a change of floor, each of which
	 * replaces what an earlier write that frame gathered.
	 */
	uint64 LastRunWriteFrame = 0;

	int32 StartedCount = 0;
	int32 SynchronousCount = 0;
	int32 NowhereToWriteCount = 0;

	ECataclysmSaveTrigger LastTriggerSeen = ECataclysmSaveTrigger::Clock;
};
