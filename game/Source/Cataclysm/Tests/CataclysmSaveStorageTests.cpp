// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Save/CataclysmSaveRecord.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmTestSaves.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "UObject/Package.h"
#include "Tests/CataclysmSaveExampleRecord.h"
#include "Tests/CataclysmSaveFixtures.h"

/**
 * Writing a record to a slot and reading it back, through the engine's own save
 * system. Issue #529.
 *
 * THESE TESTS TOUCH THE DISK, and that is the point of them: everything else
 * about the save system can be tested by passing strings around, and the one
 * thing that cannot is whether a record survives the round trip through
 * `ISaveGameSystem`. In the editor that writes to `game/Saved/SaveGames/`, which
 * is not in version control.
 *
 * EVERY SLOT THEY USE IS NAMED FOR THIS TEST AND DELETED AFTERWARDS, so a run
 * cannot overwrite a real save and cannot leave anything behind. `Cleanup` is
 * called on every path out, including the failing ones.
 */
namespace CataclysmSaveStorageTest
{
	/** Nothing a player would ever have. */
	static const TCHAR* SlotPrefix = TEXT("CataclysmAutomationTest_");

	static constexpr int32 UserIndex = 0;

	static FString Slot(const TCHAR* Suffix)
	{
		return FString(SlotPrefix) + Suffix;
	}

	/**
	 * The name an older build's migration gave its backup of `SlotName` at `Version`. Nothing writes one since the
	 * migrations were removed (2026-11-27, issue #2928 slice 12); the name is built here for the checks that none is.
	 */
	static FString BackupName(const FString& SlotName, int32 Version)
	{
		return FString::Printf(TEXT("%s%s%d"), *SlotName, FCataclysmSaveStorage::BackupInfix, Version);
	}

	/** Delete a slot, its two copies and any backup beside it, whether or not they are there. */
	static void Cleanup(const FString& SlotName)
	{
		for (int32 Version = 0; Version <= 4; ++Version)
		{
			const FString Backup = BackupName(SlotName, Version);
			if (UGameplayStatics::DoesSaveGameExist(Backup, UserIndex))
			{
				UGameplayStatics::DeleteGameInSlot(Backup, UserIndex);
			}
		}

		// AND THE TWO COPIES THE DURABLE WRITE KEEPS BESIDE IT (2026-12-16).
		FCataclysmSaveStorage::DeleteSlot(SlotName, UserIndex);
	}

	/** Put text into a slot without going through the storage layer at all. */
	static bool PutTextInSlot(const FString& SlotName, const FString& Text)
	{
		const FTCHARToUTF8 Converted(*Text);
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(Converted.Get()), Converted.Length());
		return UGameplayStatics::SaveDataToSlot(Bytes, SlotName, UserIndex);
	}

	/** Read a slot's bytes back as text, without going through the storage layer. */
	static bool TextInSlot(const FString& SlotName, FString& OutText)
	{
		TArray<uint8> Bytes;
		if (!UGameplayStatics::LoadDataFromSlot(Bytes, SlotName, UserIndex))
		{
			return false;
		}
		FFileHelper::BufferToString(OutText, Bytes.GetData(), Bytes.Num());
		return true;
	}
}

/**
 * A record written to a slot comes back with its fields intact.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveSlotRoundTrip,
	"Cataclysm.SaveStorage.ARecordWrittenToASlotComesBackWhole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveSlotRoundTrip::RunTest(const FString&)
{
	using namespace CataclysmSaveStorageTest;

	const FString SlotName = Slot(TEXT("RoundTrip"));
	Cleanup(SlotName);

	UCataclysmAccountSave* Written = NewObject<UCataclysmAccountSave>();
	Written->SchemaVersion = UCataclysmAccountSave::SchemaVersionNow;
	Written->Lethality = ECataclysmLethality::Heretic;
	Written->Population = ECataclysmPopulation::Offline;
	Written->EmpireUpgradePoints = 37.0;
	Written->Characters.Add(FGuid(0x11112222, 0x33334444, 0x55556666, 0x77778888));

	FString Error;
	if (!FCataclysmSaveStorage::WriteToSlot(Written, SlotName, UserIndex, Error))
	{
		AddError(FString::Printf(TEXT("could not write to slot '%s': %s"), *SlotName, *Error));
		Cleanup(SlotName);
		return false;
	}

	// WHAT LANDED ON DISK IS READABLE TEXT, which is the whole reason section 4
	// chose JSON over the engine's binary archive. A binary write would still
	// pass every other check in this test.
	FString OnDisk;
	if (!TextInSlot(SlotName, OnDisk) || !OnDisk.Contains(TEXT("\"SchemaVersion\"")))
	{
		AddError(TEXT("what reached the slot is not the readable JSON the design asks for"));
		Cleanup(SlotName);
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
	FString Message;
	UCataclysmAccountSave* Read = Cast<UCataclysmAccountSave>(FCataclysmSaveStorage::ReadFromSlot(
		SlotName, UserIndex, UCataclysmAccountSave::StaticClass(), GetTransientPackage(),
		Result, Message));

	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("nothing came back from slot '%s': %s -- %s"),
			*SlotName, FCataclysmSaveStorage::Describe(Result), *Message));
		Cleanup(SlotName);
		return false;
	}

	TestEqual(TEXT("it was read rather than migrated"),
		static_cast<int32>(Result), static_cast<int32>(ECataclysmSaveLoadResult::Loaded));
	TestEqual(TEXT("the lethality mode came back"), static_cast<int32>(Read->Lethality),
		static_cast<int32>(ECataclysmLethality::Heretic));
	TestEqual(TEXT("the population came back"), static_cast<int32>(Read->Population),
		static_cast<int32>(ECataclysmPopulation::Offline));
	// A DOUBLE SINCE THE ACCOUNT RECORD'S VERSION 2 (issue #52), so the expected value is one: a whole-number literal
	// against a double would leave the call ambiguous between the engine's integer and floating overloads.
	TestEqual(TEXT("the banked points came back"), Read->EmpireUpgradePoints, 37.0);
	TestEqual(TEXT("the character list came back"), Read->Characters.Num(), 1);
	TestEqual(TEXT("and it is the same character"), Read->Characters[0], Written->Characters[0]);
	TestEqual(TEXT("the record knows which slot it came from"),
		Read->SlotItWasReadFrom, SlotName);

	Cleanup(SlotName);
	return true;
}

/**
 * An empty slot is an answer and not a failure, and rubbish in a slot is refused.
 *
 * THE FIRST IS WHAT A NEW PLAYER HAS, and what a Solo Self-Found character's
 * account slot always has, so a caller that treated it as an error would report
 * one every time the game started.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveEmptyAndBrokenSlots,
	"Cataclysm.SaveStorage.AnEmptySlotIsNotAFailureAndRubbishIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveEmptyAndBrokenSlots::RunTest(const FString&)
{
	using namespace CataclysmSaveStorageTest;

	const FString Missing = Slot(TEXT("NothingHere"));
	Cleanup(Missing);

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::Loaded;
	FString Message;
	UCataclysmSaveRecord* Nothing = FCataclysmSaveStorage::ReadFromSlot(Missing, UserIndex,
		UCataclysmAccountSave::StaticClass(), GetTransientPackage(), Result, Message);

	TestNull(TEXT("an empty slot yields no record"), Nothing);
	TestEqual(TEXT("and says so plainly"), static_cast<int32>(Result),
		static_cast<int32>(ECataclysmSaveLoadResult::SlotIsEmpty));
	TestFalse(TEXT("which is not one of the failures"),
		FCataclysmSaveStorage::Succeeded(Result));

	// AN EMPTY SLOT NAME IS THE ANSWER `UCataclysmSavePartition` GIVES FOR A
	// SOLO SELF-FOUND CHARACTER'S ACCOUNT RECORD, and writing to it anyway would
	// make one account record shared by every Solo Self-Found character there is.
	UCataclysmAccountSave* Record = NewObject<UCataclysmAccountSave>();
	Record->SchemaVersion = UCataclysmAccountSave::SchemaVersionNow;
	FString WriteError;
	TestFalse(TEXT("writing to an empty slot name is refused"),
		FCataclysmSaveStorage::WriteToSlot(Record, FString(), UserIndex, WriteError));
	TestFalse(TEXT("and it says why"), WriteError.IsEmpty());

	const FString Broken = Slot(TEXT("Rubbish"));
	Cleanup(Broken);
	if (!PutTextInSlot(Broken, TEXT("this is not JSON at all")))
	{
		AddError(TEXT("could not put anything in the slot to break it"));
		Cleanup(Broken);
		return false;
	}

	ECataclysmSaveLoadResult BrokenResult = ECataclysmSaveLoadResult::Loaded;
	FString BrokenMessage;
	UCataclysmSaveRecord* FromRubbish = FCataclysmSaveStorage::ReadFromSlot(Broken, UserIndex,
		UCataclysmAccountSave::StaticClass(), GetTransientPackage(), BrokenResult, BrokenMessage);

	TestNull(TEXT("nothing comes back from a slot holding rubbish"), FromRubbish);
	TestFalse(TEXT("and it is reported as a failure"),
		FCataclysmSaveStorage::Succeeded(BrokenResult));

	// AND NO BACKUP WAS WRITTEN FOR IT. There was no version to back up from,
	// and a backup named for a version nobody could read would be noise.
	for (int32 Version = 0; Version <= 4; ++Version)
	{
		const FString Backup = BackupName(Broken, Version);
		if (UGameplayStatics::DoesSaveGameExist(Backup, UserIndex))
		{
			AddError(FString::Printf(TEXT("a backup '%s' was written for an unreadable slot"),
				*Backup));
			Cleanup(Broken);
			return false;
		}
	}

	Cleanup(Broken);
	return true;
}

namespace CataclysmSaveStorageRaceTest
{
	/**
	 * How long the last queued write's label is, in characters, and so roughly
	 * its size on disk in bytes: 32 MB.
	 *
	 * LARGE SO THAT IT IS STILL WRITING WHEN THE SYNCHRONOUS WRITE COMES, which
	 * follows it with nothing between. A 32 MB write takes milliseconds; that gap
	 * is microseconds. Read, not measured. THE LAST AND NOT THE FIRST, since
	 * 2026-12-26: a write with a newer one for its slot behind it writes nothing.
	 */
	static constexpr int32 LargeLabelLength = 32 * 1024 * 1024;

	/** How many small writes are queued before the large one. */
	static constexpr int32 SmallWritesQueued = 3;

	/** How long to let queued writes finish before giving up. */
	static constexpr double LongestWaitSeconds = 30.0;

	static UCataclysmSaveExampleRecord* ExampleRecordOfSize(int32 Gold, int32 LabelLength)
	{
		UCataclysmSaveExampleRecord* Record = NewObject<UCataclysmSaveExampleRecord>();
		Record->SchemaVersion = UCataclysmSaveExampleRecord::SchemaVersionNow;
		Record->Label = FString::ChrN(LabelLength, TEXT('x'));
		Record->Gold = Gold;
		return Record;
	}

	/** Wait for every write to a slot to finish. Returns whether they did. */
	static bool WaitUntilNothingIsWriting(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + LongestWaitSeconds;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName))
		{
			if (FPlatformTime::Seconds() >= GiveUpAt)
			{
				return false;
			}
			FPlatformProcess::Sleep(0.01f);
		}
		return true;
	}
}

/**
 * A synchronous write to a slot waits for the asynchronous writes queued to it,
 * then succeeds, and its bytes are what stays in the file. Issue #2494.
 *
 * THE PLAY EFFECT: a character that dies just after picking something up keeps
 * its death record. A pickup writes the character asynchronously and a death
 * writes it synchronously; with the pickup's write still holding the file open,
 * the death's write was refused.
 *
 * THE CONTROL COMES FIRST: the same synchronous write with nothing queued.
 *
 * WITHOUT THE WAIT, BY READING, IT FAILS EITHER WAY ROUND. If the large write
 * has opened the file first, the synchronous open is refused; if the
 * synchronous write gets in first, the queued writes land after it and the
 * file ends holding the last of them. In both, a write is still in flight when
 * the synchronous call returns. The callbacks are unset on purpose: a write
 * refused while the guard is in would otherwise log an error in a later test.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveWaitsForItsSlot,
	"Cataclysm.SaveStorage.ASynchronousWriteWaitsForTheAsynchronousWritesToItsSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveWaitsForItsSlot::RunTest(const FString&)
{
	using namespace CataclysmSaveStorageTest;
	using namespace CataclysmSaveStorageRaceTest;

	const FString SlotName = Slot(TEXT("SynchronousAfterAsynchronous"));
	Cleanup(SlotName);

	UCataclysmSaveExampleRecord* Synchronous = ExampleRecordOfSize(99, 0);
	FString Expected;
	FString JsonError;
	if (!FCataclysmSaveStorage::ToJson(Synchronous, Expected, JsonError))
	{
		AddError(FString::Printf(TEXT("the synchronous record would not turn into JSON: %s"),
			*JsonError));
		return false;
	}

	// THE CONTROL: nothing queued.
	{
		FString Error;
		const bool bWritten =
			FCataclysmSaveStorage::WriteToSlot(Synchronous, SlotName, UserIndex, Error);
		const bool bStillWriting = FCataclysmSaveStorage::HasAWriteInFlight(SlotName);
		FString OnDisk;
		TextInSlot(SlotName, OnDisk);

		TestTrue(FString::Printf(TEXT("control: with nothing queued the synchronous write succeeds (%s)"),
			*Error), bWritten);
		TestFalse(TEXT("control: and nothing is in flight when it returns"), bStillWriting);
		TestTrue(TEXT("control: and the file holds the synchronous record's bytes"),
			OnDisk == Expected);
	}

	// EVERY RECORD IS BUILT BEFORE ANY WRITE IS QUEUED, so the gap between the
	// large write being handed over and the synchronous one is as short as it
	// can be made.
	TArray<UCataclysmSaveExampleRecord*> Queued;
	for (int32 Index = 0; Index < SmallWritesQueued; ++Index)
	{
		Queued.Add(ExampleRecordOfSize(1 + Index, 0));
	}
	Queued.Add(ExampleRecordOfSize(1 + SmallWritesQueued, LargeLabelLength));

	int32 Started = 0;
	FString QueueError;
	for (const UCataclysmSaveExampleRecord* Record : Queued)
	{
		if (FCataclysmSaveStorage::WriteToSlotAsync(Record, SlotName, UserIndex, nullptr, QueueError))
		{
			++Started;
		}
	}

	// AT ONCE. Nothing between the queuing above and this call.
	FString Error;
	const bool bWritten =
		FCataclysmSaveStorage::WriteToSlot(Synchronous, SlotName, UserIndex, Error);
	const bool bStillWriting = FCataclysmSaveStorage::HasAWriteInFlight(SlotName);

	// AND THEN EVERYTHING IS LET FINISH, so a queued write that would land after
	// the synchronous one has landed before the file is read.
	const bool bDrained = WaitUntilNothingIsWriting(SlotName);
	FString OnDisk;
	if (bDrained)
	{
		TextInSlot(SlotName, OnDisk);
	}

	TestEqual(TEXT("every queued write was handed over"), Started, SmallWritesQueued + 1);
	TestTrue(FString::Printf(TEXT("with writes queued the synchronous write still succeeds (%s)"),
		*Error), bWritten);
	TestFalse(TEXT("and no write to the slot is in flight when it returns"), bStillWriting);
	TestTrue(TEXT("every queued write finished within the wait"), bDrained);
	TestTrue(TEXT("and the file holds the synchronous record's bytes, not a queued one's"),
		OnDisk == Expected);

	if (bDrained)
	{
		Cleanup(SlotName);
	}
	return true;
}

/**
 * The slots a test writes are deleted when it ends, and nothing that was there before. Issue #2658, ruled 2026-11-01.
 * `FCataclysmTestSaves::DeleteWhatTheTestWrote` is what the end of every test runs; this runs it in the middle and looks:
 *
 * - a slot this test made with `WriteToSlot` is deleted;
 * - a slot that was there before, written over by `WriteToSlot`, is kept;
 * - and an asynchronous write's slot is noted when the write is queued, before it lands, and is deleted.
 *
 * IT ALSO CHECKED THAT A MIGRATION'S BACKUP OF A SLOT THE TEST MADE WENT WITH IT, AND ONE OF A SLOT THERE BEFORE WAS KEPT,
 * until the migrations and their backups were removed on 2026-11-27 (issue #2928 slice 12).
 *
 * "THERE BEFORE" IS A SLOT PUT DOWN WITHOUT THE STORAGE LAYER, as a save from before the test would have been. That the
 * framework runs the clean-up at every test's end is `EachTestsEndLogsTheRunsTestSavesLine`'s to show. Prints "TEST SAVES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTestSavesDeletedTest,
	"Cataclysm.SaveStorage.ATestsSavesAreDeletedWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTestSavesDeletedTest::RunTest(const FString&)
{
	using namespace CataclysmSaveStorageTest;

	const FString Made = Slot(TEXT("TestSavesMade"));
	const FString Before = Slot(TEXT("TestSavesThereBefore"));
	const FString Queued = Slot(TEXT("TestSavesQueued"));
	const TArray<FString> Slots = {Made, Before, Queued};
	for (const FString& Each : Slots)
	{
		Cleanup(Each);
	}
	ON_SCOPE_EXIT
	{
		for (const FString& Each : Slots)
		{
			Cleanup(Each);
		}
	};
	// WHATEVER EARLIER STEPS OF THIS TEST NOTED, forgotten, so only what follows is measured.
	FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex);

	UCataclysmSaveExampleRecord* Record = NewObject<UCataclysmSaveExampleRecord>();
	Record->SchemaVersion = UCataclysmSaveExampleRecord::SchemaVersionNow;
	Record->Label = TEXT("A test's record");

	// MADE BY THE TEST, and THERE BEFORE IT, written over.
	FString Error;
	const bool bMade = FCataclysmSaveStorage::WriteToSlot(Record, Made, UserIndex, Error);
	const bool bBeforePut = PutTextInSlot(Before, TEXT("{ \"SchemaVersion\": 3 }"));
	const bool bBeforeWritten = FCataclysmSaveStorage::WriteToSlot(Record, Before, UserIndex, Error);

	// QUEUED: noted before it lands.
	const bool bQueued = FCataclysmSaveStorage::WriteToSlotAsync(Record, Queued, UserIndex, nullptr, Error);
	const bool bNotedWhenQueued = FCataclysmTestSaves::IsNoted(Queued);

	const TArray<FString> Deleted = FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex);
	auto Exists = [](const FString& Name) { return UGameplayStatics::DoesSaveGameExist(Name, UserIndex); };
	AddInfo(FString::Printf(TEXT("TEST SAVES: deleted [%s]; made %s, there before %s, queued %s (noted when queued: %s)"),
							*FString::Join(Deleted, TEXT(" | ")), Exists(Made) ? TEXT("KEPT") : TEXT("gone"),
							Exists(Before) ? TEXT("kept") : TEXT("GONE"), Exists(Queued) ? TEXT("KEPT") : TEXT("gone"),
							bNotedWhenQueued ? TEXT("yes") : TEXT("NO")));

	if (!TestTrue(TEXT("set-up: every slot was written"), bMade && bBeforePut && bBeforeWritten && bQueued))
	{
		return false;
	}
	TestFalse(TEXT("a slot the test made is deleted when it ends"), Exists(Made));
	TestTrue(TEXT("a slot that was there before the test wrote over it is kept"), Exists(Before));
	TestTrue(TEXT("an asynchronous write's slot is noted when the write is queued, before it lands"), bNotedWhenQueued);
	TestFalse(TEXT("and is deleted"), Exists(Queued));
	return true;
}

/**
 * A slot still being written when a test ends is not deleted under its write and not forgotten: it stays noted, and the
 * next clean-up deletes it once the write has landed. The slot-enchantments whole run of 2026-12-17 left four test saves
 * because the clean-up then waited two seconds, deleted what existed, and forgot the rest; writes queued behind a slow
 * disk landed afterwards.
 *
 * THE SLOW DISK IS MADE BY HOLDING THE SAVE PIPE (`HoldTheWritesForATest`), so the write is in flight for as long as the
 * test says, on any machine. The slot is written once before the hold, so it exists while the queued write waits: a
 * clean-up that does not wait for it deletes it there, and the write then lands and leaves it.
 *
 * Prints "STILL WRITING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTestSavesStillWritingTest,
	"Cataclysm.SaveStorage.ASlotStillBeingWrittenWhenATestEndsIsDeletedOnceItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTestSavesStillWritingTest::RunTest(const FString&)
{
	using namespace CataclysmSaveStorageTest;

	const FString Writing = Slot(TEXT("TestSavesStillWriting"));
	Cleanup(Writing);
	ON_SCOPE_EXIT
	{
		FCataclysmSaveStorage::ReleaseTheWritesForATest();
		Cleanup(Writing);
	};
	// WHATEVER EARLIER STEPS OF THIS TEST NOTED, forgotten, so only what follows is measured.
	FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex);

	UCataclysmSaveExampleRecord* Record = NewObject<UCataclysmSaveExampleRecord>();
	Record->SchemaVersion = UCataclysmSaveExampleRecord::SchemaVersionNow;
	Record->Label = TEXT("A test's record, written behind a slow disk");
	auto Exists = [](const FString& Name) { return UGameplayStatics::DoesSaveGameExist(Name, UserIndex); };

	// WRITTEN ONCE, THEN A SECOND WRITE QUEUED BEHIND THE HOLD.
	FString Error;
	const bool bFirst = FCataclysmSaveStorage::WriteToSlot(Record, Writing, UserIndex, Error);
	FCataclysmSaveStorage::HoldTheWritesForATest();
	const bool bQueued = FCataclysmSaveStorage::WriteToSlotAsync(Record, Writing, UserIndex, nullptr, Error);
	const bool bInFlight = FCataclysmSaveStorage::HasAWriteInFlight(Writing);

	// A TEST'S END WHILE IT IS STILL IN FLIGHT, with a short wait so the test does not take the ten seconds.
	const TArray<FString> DeletedWhileWriting = FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex, 0.2);
	const bool bKeptWhileWriting = Exists(Writing);
	const bool bNotedWhileWriting = FCataclysmTestSaves::IsNoted(Writing);
	const bool bCopyNotedWhileWriting = FCataclysmTestSaves::IsNoted(FCataclysmSaveStorage::PreviousSlotOf(Writing));

	// THE DISK CATCHES UP: the queued write lands.
	FCataclysmSaveStorage::ReleaseTheWritesForATest();
	const double GiveUpAt = FPlatformTime::Seconds() + 10.0;
	while (FCataclysmSaveStorage::HasAWriteInFlight(Writing) && FPlatformTime::Seconds() < GiveUpAt)
	{
		FPlatformProcess::Sleep(0.01f);
	}
	const bool bLanded = !FCataclysmSaveStorage::HasAWriteInFlight(Writing);

	// THE NEXT TEST'S END.
	const TArray<FString> DeletedAfter = FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex);
	const bool bGoneAfter = !Exists(Writing) && !Exists(FCataclysmSaveStorage::PreviousSlotOf(Writing))
		&& !Exists(FCataclysmSaveStorage::WritingSlotOf(Writing));

	AddInfo(FString::Printf(TEXT("STILL WRITING: in flight %s; first clean-up deleted [%s], slot %s, noted %s; landed %s; ")
							TEXT("second clean-up deleted [%s], slot and copies %s"),
							bInFlight ? TEXT("yes") : TEXT("NO"), *FString::Join(DeletedWhileWriting, TEXT(" | ")),
							bKeptWhileWriting ? TEXT("kept") : TEXT("DELETED"), bNotedWhileWriting ? TEXT("yes") : TEXT("NO"),
							bLanded ? TEXT("yes") : TEXT("NO"), *FString::Join(DeletedAfter, TEXT(" | ")),
							bGoneAfter ? TEXT("gone") : TEXT("LEFT")));

	if (!TestTrue(TEXT("set-up: the slot was written, and a second write queued behind the hold is in flight"),
				  bFirst && bQueued && bInFlight))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the queued write landed once the hold was released"), bLanded);
	TestTrue(TEXT("**a test's end does not delete a slot while a write to it is in flight**"),
			 bKeptWhileWriting && DeletedWhileWriting.IsEmpty());
	TestTrue(TEXT("**the slot stays noted**"), bNotedWhileWriting);
	TestTrue(TEXT("**and so does its previous copy, which the queued write makes**"), bCopyNotedWhileWriting);
	TestTrue(TEXT("**the next test's end deletes the slot and both copies once the write has landed**"), bGoneAfter);
	TestFalse(TEXT("and forgets it"), FCataclysmTestSaves::IsNoted(Writing));
	return true;
}

/**
 * Of five writes that wait for one slot only the fifth writes, and each of the five is told that it worked. Two slots whose writes wait in turn do not take each other's place.
 * Ordered 2026-12-26: a save file held open from outside made a queue that was still there as the game closed.
 *
 * THE PREVIOUS COPY SHOWS WHETHER ONE OF THE FIRST FOUR WROTE: a slot that was written once has none. THE ANSWERS COME A FRAME LATER, on the core ticker, so the test
 * waits for them after this function returns. Prints "NEWEST WRITES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveNewestWritesTest,
	"Cataclysm.SaveStorage.OfSeveralWritesWaitingForASlotOnlyTheNewestWrites",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveNewestWritesTest::RunTest(const FString&)
{
	using namespace CataclysmSaveStorageTest;
	using namespace CataclysmSaveStorageRaceTest;

	constexpr int32 WritesToEach = 5;
	const TArray<FString> Slots = {Slot(TEXT("NewestWritesOne")), Slot(TEXT("NewestWritesTwo"))};
	for (const FString& Each : Slots)
	{
		Cleanup(Each);
	}
	struct FAnswers
	{
		int32 Worked = 0;
		int32 Failed = 0;
	};
	const TSharedRef<FAnswers> Answers = MakeShared<FAnswers>();

	FCataclysmSaveStorage::HoldTheWritesForATest();
	int32 Started = 0;
	for (int32 Which = 1; Which <= WritesToEach; ++Which)
	{
		for (int32 Of = 0; Of < Slots.Num(); ++Of)
		{
			FString Error;
			Started += FCataclysmSaveStorage::WriteToSlotAsync(
				ExampleRecordOfSize(100 * Of + Which, 0), Slots[Of], UserIndex,
				[Answers](bool bWorked) { ++(bWorked ? Answers->Worked : Answers->Failed); }, Error) ? 1 : 0;
		}
	}
	const int32 SlotsWaiting = FCataclysmSaveStorage::NumWritesInFlight();
	FCataclysmSaveStorage::ReleaseTheWritesForATest();

	for (int32 Of = 0; Of < Slots.Num(); ++Of)
	{
		TestTrue(TEXT("set-up: the writes finished"), WaitUntilNothingIsWriting(Slots[Of]));
		FString Expected;
		FString OnDisk;
		FString Error;
		FCataclysmSaveStorage::ToJson(ExampleRecordOfSize(100 * Of + WritesToEach, 0), Expected, Error);
		TextInSlot(Slots[Of], OnDisk);
		const bool bWrittenTwice = UGameplayStatics::DoesSaveGameExist(FCataclysmSaveStorage::PreviousSlotOf(Slots[Of]), UserIndex);
		AddInfo(FString::Printf(TEXT("NEWEST WRITES: slot %d holds the fifth %s, was written more than once %s"), Of + 1,
								OnDisk == Expected ? TEXT("yes") : TEXT("NO"), bWrittenTwice ? TEXT("YES") : TEXT("no")));
		TestTrue(TEXT("**the slot holds its own fifth record**"), !Expected.IsEmpty() && OnDisk == Expected);
		TestFalse(TEXT("**and none of the four before it was written**"), bWrittenTwice);
		Cleanup(Slots[Of]);
	}
	TestEqual(TEXT("set-up: every write was handed over"), Started, WritesToEach * Slots.Num());
	TestEqual(TEXT("set-up: both slots waited"), SlotsWaiting, Slots.Num());

	const double GiveUpAt = FPlatformTime::Seconds() + 10.0;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Answers, GiveUpAt, All = Started]()
	{
		if (Answers->Worked + Answers->Failed < All && FPlatformTime::Seconds() < GiveUpAt)
		{
			return false;
		}
		TestEqual(TEXT("**every one of them was told that it worked**"), Answers->Worked, All);
		TestEqual(TEXT("and none that it failed"), Answers->Failed, 0);
		return true;
	}));
	return true;
}

namespace CataclysmSaveStorageTest
{
	/** Holds the writes, queues one, and lets it go from another thread 0.2 s later. What waits for it is called in between. */
	void WaitsForAHeldWrite(FAutomationTestBase& Test, const TCHAR* Suffix, TFunctionRef<void()> Wait)
	{
		const FString SlotName = Slot(Suffix);
		Cleanup(SlotName);
		FCataclysmSaveStorage::FinishTheWrites();
		FCataclysmSaveStorage::HoldTheWritesForATest();
		FString Error;
		const bool bQueued = FCataclysmSaveStorage::WriteToSlotAsync(
			CataclysmSaveStorageRaceTest::ExampleRecordOfSize(7, 0), SlotName, UserIndex, nullptr, Error);
		const int32 Before = FCataclysmSaveStorage::NumWritesInFlight();
		TFuture<void> LetGo = Async(EAsyncExecution::Thread, []()
		{
			FPlatformProcess::Sleep(0.2f);
			FCataclysmSaveStorage::ReleaseTheWritesForATest();
		});
		const double Start = FPlatformTime::Seconds();
		Wait();
		const double Seconds = FPlatformTime::Seconds() - Start;
		const int32 After = FCataclysmSaveStorage::NumWritesInFlight();
		const bool bWritten = UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
		LetGo.Wait();
		Test.TestTrue(TEXT("set-up: the write finished in the end"), CataclysmSaveStorageRaceTest::WaitUntilNothingIsWriting(SlotName));
		Cleanup(SlotName);

		Test.AddInfo(FString::Printf(TEXT("FINISHING: %d slot(s) in flight before, %d after %.2f s"), Before, After, Seconds));
		Test.TestTrue(FString::Printf(TEXT("set-up: a write was queued and in flight (%s)"), *Error), bQueued && Before == 1);
		Test.TestEqual(TEXT("**nothing is in flight when it comes back**"), After, 0);
		Test.TestTrue(TEXT("**and the write is on the disk**"), bWritten);
	}
}

/** `FinishTheWrites` comes back only when nothing is in flight. Prints "FINISHING". */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveFinishTheWritesTest,
	"Cataclysm.SaveStorage.FinishingTheWritesWaitsForTheLastOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveFinishTheWritesTest::RunTest(const FString&)
{
	CataclysmSaveStorageTest::WaitsForAHeldWrite(*this, TEXT("FinishTheWrites"), []() { FCataclysmSaveStorage::FinishTheWrites(); });
	return true;
}

/** And the game's own instance does that as it shuts down, before anything of the engine is taken down. Prints "FINISHING". */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveShutdownFinishesTheWritesTest,
	"Cataclysm.SaveStorage.TheGameWaitsForItsWritesAsItShutsDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveShutdownFinishesTheWritesTest::RunTest(const FString&)
{
	UCataclysmGameInstance* const Instance = NewObject<UCataclysmGameInstance>(GEngine);
	CataclysmSaveStorageTest::WaitsForAHeldWrite(*this, TEXT("Shutdown"), [Instance]() { Instance->Shutdown(); });
	return true;
}

namespace CataclysmSaveStorageTest
{
	/** Every `LogCataclysm` line logged while it lives that begins "Test saves: ". */
	struct FTestSavesLines : public FOutputDevice
	{
		TArray<FString> Lines;
		FTestSavesLines() { if (GLog) { GLog->AddOutputDevice(this); } }
		virtual ~FTestSavesLines() { if (GLog) { GLog->RemoveOutputDevice(this); } }
		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type, const FName& Category) override
		{
			if (Category == FName(TEXT("LogCataclysm")) && FCString::Strncmp(Text, TEXT("Test saves: "), 12) == 0)
			{
				Lines.Add(FString(Text));
			}
		}
		/** The lines caught, after the log is flushed: a line from another thread is buffered until then. #1522. */
		TArray<FString> Caught()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
	};
}

/**
 * The end of every test logs the run's "Test saves:" line as it stands, after deleting what the test wrote, so a run
 * whose forced exit loses the exit-time line still has one: the last test's. Issue #2677, ruled 2026-11-01; window w131
 * measured a narrow run whose log ended at "Engine exit requested" with no such line.
 *
 * THE FRAMEWORK'S CALL IS ASKED OF THE FRAMEWORK: `IsCalledAtEachTestsEnd` is whether `OnTestEndEvent` holds the hook
 * object, as `CataclysmCollectGarbageBetweenTests.cpp` asks of its own. What the call does is run here in the middle of
 * the test, where its log line can be caught. Prints "TEST SAVES LINE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTestSavesLineTest,
	"Cataclysm.SaveStorage.EachTestsEndLogsTheRunsTestSavesLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTestSavesLineTest::RunTest(const FString&)
{
	using namespace CataclysmSaveStorageTest;

	const FString Made = Slot(TEXT("TestSavesLine"));
	Cleanup(Made);
	ON_SCOPE_EXIT { Cleanup(Made); };
	// WHATEVER EARLIER STEPS OF THIS TEST NOTED, forgotten, so only what follows is measured.
	FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex);

	UCataclysmSaveExampleRecord* Record = NewObject<UCataclysmSaveExampleRecord>();
	Record->SchemaVersion = UCataclysmSaveExampleRecord::SchemaVersionNow;
	Record->Label = TEXT("A test's record");
	FString Error;
	const bool bMade = FCataclysmSaveStorage::WriteToSlot(Record, Made, UserIndex, Error);

	FString Returned;
	TArray<FString> Logged;
	{
		FTestSavesLines Capture;
		Returned = FCataclysmTestSaves::EndATest(UserIndex);
		Logged = Capture.Caught();
	}
	const bool bGone = !UGameplayStatics::DoesSaveGameExist(Made, UserIndex);
	const bool bCalled = FCataclysmTestSaves::IsCalledAtEachTestsEnd();
	AddInfo(FString::Printf(TEXT("TEST SAVES LINE: called at each test's end %s; returned '%s'; logged %d [%s]; the slot %s"),
							bCalled ? TEXT("yes") : TEXT("NO"), *Returned, Logged.Num(), *FString::Join(Logged, TEXT(" | ")),
							bGone ? TEXT("gone") : TEXT("KEPT")));

	if (!TestTrue(TEXT("set-up: the test wrote a slot of its own"), bMade))
	{
		return false;
	}
	TestTrue(TEXT("the framework calls it at the end of each test"), bCalled);
	TestTrue(TEXT("it deletes what the test wrote"), bGone);
	TestTrue(TEXT("its line is in the form tools/unreal_build.py reads"),
			 Returned.StartsWith(TEXT("Test saves: ")) && Returned.Contains(TEXT(" written and deleted, "))
				 && Returned.Contains(TEXT(" left behind")));
	TestEqual(TEXT("it logs one line"), Logged.Num(), 1);
	TestTrue(TEXT("and the line logged is the line returned"), Logged.Num() == 1 && Logged[0] == Returned);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
