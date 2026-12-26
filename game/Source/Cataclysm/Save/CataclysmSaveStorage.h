// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class UCataclysmSaveRecord;

/** What happened when a record was read. */
enum class ECataclysmSaveLoadResult : uint8
{
	/** Read, at the version this build writes. */
	Loaded,

	/** There is nothing in that slot. NOT a failure: it is what a new player has. */
	SlotIsEmpty,

	/** There is something in the slot but it could not be read back. */
	SlotCouldNotBeRead,

	/** What was there is not JSON. */
	NotValidJson,

	/** It is JSON but the top of it is not an object. */
	NotARecord,

	/**
	 * Its version is not this build's: older, newer, missing or not real. `Describe` and the message say which. An
	 * older record is refused and left on disk, the owner's ruling of 2026-11-27 (issue #2928 slice 12).
	 */
	VersionRefusedIt,

	/** It is at this build's version, but the fields would not read back into the record. */
	FieldsWouldNotRead,
};

/**
 * Writing a record to a slot as JSON, and reading one back.
 *
 * WHY JSON AND NOT THE ENGINE'S BINARY ARCHIVE. `docs/Save_System_Design.md`
 * section 4 weighs both against shipped games in the genre -- Last Epoch writes
 * JSON, Grim Dawn writes a custom binary -- and picks JSON, because this game
 * will change constantly through development and a readable file can be
 * inspected, diffed and tested by hand. The cost is size
 * and load time, and the document says to measure before ever switching.
 *
 * WHICH ENGINE CALL, AND WHY NOT THE OBVIOUS ONE.
 * `UGameplayStatics::SaveGameToSlot` takes a `USaveGame` and serialises it with
 * the engine's binary archive, which throws away the readable file the design
 * chose JSON for. `SaveDataToSlot` and `LoadDataFromSlot` take raw bytes, so the
 * JSON is built here and the bytes handed to the engine. That keeps the platform
 * abstraction -- `ISaveGameSystem` underneath, so a packaged console build still
 * works, which section 4 requires -- while the file stays readable.
 *
 * EVERYTHING HERE IS SYNCHRONOUS, and that is right for the one write that
 * cannot be relaxed: section 6 requires death to be written in the same frame
 * health reaches zero. The clock-driven and event-driven writes should not stall
 * the frame, and the route for those is to build the JSON on the game thread and
 * hand the bytes to a background task. NOTHING CALLS ANY OF THIS
 * YET: the triggers, the clock and the death write are the next piece of issue
 * #529 and are not built.
 *
 * SINCE #2494 THAT TASK IS THIS FILE'S OWN, on its own pipe, and not
 * `ISaveGameSystem::SaveGameAsync`, so that the synchronous write can wait for
 * the asynchronous writes to its slot. The sentence above saying nothing calls
 * this was already out of date: `UCataclysmSaveWriter` does.
 *
 * WHERE FILES GO is `ISaveGameSystem`'s business and not this file's. In the
 * editor that is `game/Saved/SaveGames/`; in a packaged build it is the
 * platform's own location. Section 4: do not hard-code a path.
 *
 * ON WINDOWS THE WRITES GO THROUGH `FCataclysmDurableFile` INSTEAD, since the
 * power cut of 2026-12-15 left three save files zero-filled (`docs/DECISIONS.md`,
 * 2026-12-16). The engine's own write puts the bytes straight onto the slot's
 * file with no flush. The path still is not hard-coded: it is the engine's own
 * `FGenericSaveGameSystem::GetSaveGamePath`, reached through a subclass. The one
 * assumption is that Windows' save system is that generic one. No engine or
 * project setting names another, and
 * `Cataclysm.SaveStorage.TheDurableWriteUsesTheFileTheEngineReads` checks on the
 * machine it runs on that the engine reads the file this writes. Reads, existence
 * checks and deletes still go through `ISaveGameSystem`. Every other platform
 * writes through `ISaveGameSystem::SaveGame`, as before.
 *
 * EACH SLOT HAS TWO COPIES BESIDE IT: `<slot>_Previous`, the record the last
 * write replaced, and `<slot>_Writing`, the new record until it is renamed over
 * the slot. A read falls back to `_Previous` when the slot holds no JSON object,
 * and when the slot is missing beside a `_Writing` copy. It never falls back when
 * the record parsed but was refused, by its version or its fields.
 */
class CATACLYSM_API FCataclysmSaveStorage
{
public:
	/**
	 * Turn a record into the text that goes in the file.
	 *
	 * ONLY FIELDS MARKED `UPROPERTY(SaveGame)` ARE WRITTEN. That is the whole
	 * point of the flag: the set of persisted fields is declared on the field
	 * rather than kept in a separate list that drifts from it. It reaches into
	 * nested structures too, so a struct held by a record persists only the
	 * members that carry the flag themselves.
	 *
	 * THE VERSION IS WRITTEN FIRST, which section 5 rule 1 requires so that it
	 * can be read without interpreting the rest.
	 */
	static bool ToJson(const UCataclysmSaveRecord* Record, FString& OutJson, FString& OutError);

	/**
	 * Read the schema version out of the text, without interpreting the record.
	 *
	 * THIS IS WHAT RULE 1 IS FOR. Whether to refuse a record is decided before
	 * anything knows what shape the rest of the file is.
	 */
	static bool ReadSchemaVersion(const FString& Json, int32& OutVersion);

	/**
	 * Build a record from the text, refusing it whole when its version is not this build's.
	 *
	 * @param Outer       what owns the new object. `GetTransientPackage()` when
	 *                    nothing else does.
	 * @param OutMessage  why, whenever the answer is not Loaded.
	 * @return the record, or null. A null answer with `SlotIsEmpty` is normal.
	 */
	static UCataclysmSaveRecord* FromJson(
		const FString& Json,
		TSubclassOf<UCataclysmSaveRecord> RecordClass,
		UObject* Outer,
		ECataclysmSaveLoadResult& OutResult,
		FString& OutMessage);

	/**
	 * Write a record to a slot. Synchronous.
	 *
	 * THE ROUTE FOR THE DEATH WRITE, which section 6 says must happen in the
	 * same frame health reaches zero. Every other write should use
	 * `WriteToSlotAsync` below.
	 *
	 * IT WAITS FOR THE ASYNCHRONOUS WRITES TO THE SAME SLOT FIRST. Issue #2494:
	 * one still writing holds the file open, and the open here would fail.
	 */
	static bool WriteToSlot(const UCataclysmSaveRecord* Record, const FString& SlotName,
							int32 UserIndex, FString& OutError);

	/**
	 * Write a record to a slot without stalling the frame.
	 *
	 * THE RECORD'S PERSISTED FIELDS ARE COPIED HERE, ON THE CALLING THREAD, AND
	 * THE SAVE'S OWN TASK TURNS THE COPY INTO JSON AND WRITES IT. Until
	 * 2026-12-21 the JSON was built here too, on the game thread. NOT
	 * `UGameplayStatics::AsyncSaveGameToSlot`, which serialises the object with
	 * the engine's binary archive and would throw away the readable file section
	 * 4 chose JSON for.
	 *
	 * SINCE #2494 THE BYTES GO TO THIS FILE'S OWN PIPE INSTEAD, whose task does
	 * what `SaveGameAsync` does: the blocking `ISaveGameSystem::SaveGame`, then
	 * `WhenDone` on the core ticker. The engine returns no task to wait on, and
	 * `WriteToSlot` must wait for this slot's writes before it writes.
	 *
	 * THE RECORD ITSELF IS READ ONLY BEFORE THIS RETURNS, so the caller may
	 * change or discard it immediately. The record handed to a background thread
	 * and read there would be a race against the next frame's gather.
	 *
	 * A WRITE THAT HAS A NEWER ONE FOR ITS SLOT BEHIND IT AS ITS TURN COMES WRITES NOTHING, since 2026-12-26, and says
	 * it worked: the newer record replaces it at once. So no more than one write a slot is ever waited for after the
	 * one under way. The newest always writes.
	 *
	 * @param WhenDone  called on the GAME THREAD when the write finishes, with
	 *                  whether it worked. May be unset.
	 * @return whether the write was STARTED. A true answer says the copy was
	 *         handed over, not that it became text or reached the disk; either
	 *         failing is logged with its reason and told to `WhenDone`.
	 */
	static bool WriteToSlotAsync(const UCataclysmSaveRecord* Record,
								 const FString& SlotName, int32 UserIndex,
								 TFunction<void(bool)> WhenDone, FString& OutError);

	/**
	 * Whether an asynchronous write to this slot has been handed over and has not
	 * yet finished writing. Issue #2494.
	 *
	 * "FINISHED" MEANS THE FILE IS WRITTEN AND CLOSED, not that the `WhenDone`
	 * callback has run: that waits for the core ticker, a frame later.
	 * `WriteToSlot` waits for this to be false before it writes.
	 */
	static bool HasAWriteInFlight(const FString& SlotName);

	/**
	 * How many slots have an asynchronous write handed over and not yet finished, across every slot. Issue #2986: the
	 * pause screen's Quit to Desktop waits for these before it closes the game, so a quit never cuts a write off.
	 */
	static int32 NumWritesInFlight();

	/**
	 * Returns once no asynchronous write is waiting or under way, for any slot. Logs one line when that took more than
	 * 0.1 s. `UCataclysmGameInstance::Shutdown` calls it.
	 *
	 * A WRITE STILL WAITING WHEN THE ENGINE CLOSES CRASHES THE GAME: its copy is taken down with the record's class,
	 * which is gone by then. Found 2026-12-26 with a save file held open from outside.
	 */
	static void FinishTheWrites();

#if WITH_AUTOMATION_TESTS
	/**
	 * FOR A TEST ONLY: hold every asynchronous write behind one that does not finish until `ReleaseTheWritesForATest`,
	 * so a test can see what happens to a write still in flight, as a slow disk leaves one. A task is put on the save
	 * pipe that waits on an event; writes queued after it run in order once it is released. Issue: the slot-enchantments
	 * whole run of 2026-12-17 left four test saves whose writes outlasted the test-end clean-up's wait.
	 *
	 * A second hold while one is held does nothing. Compiled only where automation tests are, as the test-save hooks are.
	 */
	static void HoldTheWritesForATest();

	/** Lets the held writes run, and returns once the holding task has finished. Nothing when nothing is held. */
	static void ReleaseTheWritesForATest();
#endif

	/**
	 * Read a record from a slot.
	 *
	 * NOTHING IS WRITTEN. A record of another version is refused and the file is
	 * left exactly as it was; there is no migration, so there is nothing to back up
	 * and nothing to write back (issue #2928 slice 12, 2026-11-27).
	 */
	static UCataclysmSaveRecord* ReadFromSlot(
		const FString& SlotName,
		int32 UserIndex,
		TSubclassOf<UCataclysmSaveRecord> RecordClass,
		UObject* Outer,
		ECataclysmSaveLoadResult& OutResult,
		FString& OutMessage);

	/**
	 * The text of a slot's record, read from the slot or, when `FCataclysmDurableFile::ReadsThePrevious` says so, from
	 * `<slot>_Previous`. What every reader of a record reads through: `ReadFromSlot`, the character select screen's
	 * list and the check for another build's version.
	 *
	 * NOTHING ABOUT THE RECORD IS JUDGED HERE BUT WHETHER IT IS A JSON OBJECT, so a record of another build's version
	 * comes back from the slot it is in and is refused afterwards, never replaced by its previous copy.
	 *
	 * @param OutSlotRead      the slot the text came from: `SlotName` or its previous copy's name.
	 * @param bLogAFallBack    whether reading the previous copy logs a Warning. False only for a second read of a
	 *                         slot whose first read already logged it.
	 * @return `Loaded` with the text; `SlotIsEmpty` when the slot is missing and nothing says a write was cut off;
	 *         otherwise the slot's failure, with the previous copy's appended to `OutMessage` when it failed too.
	 */
	static ECataclysmSaveLoadResult ReadRecordText(const FString& SlotName, int32 UserIndex, FString& OutJson,
												   FString& OutSlotRead, FString& OutMessage,
												   bool bLogAFallBack = true);

	/** `<slot>_Previous`: the record the last write to `SlotName` replaced. */
	static FString PreviousSlotOf(const FString& SlotName);

	/** `<slot>_Writing`: present only while a write to `SlotName` is under way, or after one was cut off. */
	static FString WritingSlotOf(const FString& SlotName);

	/**
	 * Delete a slot and both copies beside it, the copies first. Whether the slot is gone.
	 *
	 * WRITES IN FLIGHT ARE NOT WAITED FOR HERE; a caller deleting a slot the writer may still be writing waits for
	 * `HasAWriteInFlight` first, as every caller already does.
	 */
	static bool DeleteSlot(const FString& SlotName, int32 UserIndex);

	/**
	 * The file the durable write writes for `SlotName`, from the engine's own `GetSaveGamePath`. Empty on a platform
	 * that writes through its own save system instead.
	 */
	static FString FileOfSlot(const FString& SlotName);

	/** The result in words, for a log line or a test failure. */
	static const TCHAR* Describe(ECataclysmSaveLoadResult Result);

	/** Whether a record came back usable. */
	static bool Succeeded(ECataclysmSaveLoadResult Result)
	{
		return Result == ECataclysmSaveLoadResult::Loaded;
	}

	/**
	 * What the backups written before a migration had in the middle of their slot names, `<slot>_BackupOfVersion<N>`.
	 *
	 * NOTHING WRITES ONE ANY MORE: the migration chain and its backups were removed on 2026-11-27 (issue #2928 slice
	 * 12). Kept so that deleting a character still deletes the backups an older build left beside its slots.
	 */
	static const TCHAR* BackupInfix;
};
