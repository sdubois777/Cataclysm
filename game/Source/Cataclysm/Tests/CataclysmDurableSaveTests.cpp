// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Items/CataclysmLootFilter.h"
#include "Items/CataclysmLootFilterPreferences.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Save/CataclysmDurableFile.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecord.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Save/CataclysmTestSaves.h"
#include "UObject/Package.h"

/**
 * Save files that survive a power cut. On 2026-12-15 the power went out while the packaged game was saving, and the
 * account, a character and its run kept their sizes but held only zero bytes; the account was refused, and a day and a
 * half of play was lost to a restore from a backup (`docs/DECISIONS.md`, 2026-12-16).
 *
 * WHAT IS TESTED: that a write keeps the record it replaces as `<slot>_Previous`, that a slot holding no JSON object is
 * read from that copy, that both copies bad is still refused, that a missing slot is read as empty unless a write was cut
 * off beside it, and that the copies are deleted with their slots. WHAT CANNOT BE: that the bytes reached the disk
 * before the rename, which only a power cut shows; `tools/tests/test_durable_save_write_order.py` checks that the flush
 * calls are there.
 *
 * A ZERO-FILLED SLOT IS MADE AS THE POWER CUT MADE IT: the slot's own size, every byte zero, written over it with the
 * engine's own write so nothing of this change is involved in making it.
 *
 * EVERY SLOT IS THIS FILE'S OWN, deleted with both its copies before and after each test.
 */
namespace CataclysmDurableSaveTest
{
	static constexpr int32 UserIndex = UCataclysmSaveWriter::UserIndex;

	FString Slot(const TCHAR* Suffix)
	{
		return FString(TEXT("CataclysmAutomationTest_Durable_")) + Suffix;
	}

	/** Waits for any write to the slot to finish, then deletes it and both its copies. */
	void Cleanup(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 5.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		FCataclysmSaveStorage::DeleteSlot(SlotName, UserIndex);
	}

	bool Exists(const FString& SlotName)
	{
		return UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
	}

	/** The slot's bytes, read with the engine's own read; empty when it is not there. */
	TArray<uint8> BytesIn(const FString& SlotName)
	{
		TArray<uint8> Bytes;
		if (Exists(SlotName))
		{
			UGameplayStatics::LoadDataFromSlot(Bytes, SlotName, UserIndex);
		}
		return Bytes;
	}

	FString TextIn(const FString& SlotName)
	{
		const TArray<uint8> Bytes = BytesIn(SlotName);
		FString Text;
		FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
		return Text;
	}

	TArray<uint8> Utf8(const FString& Text)
	{
		const FTCHARToUTF8 Converted(*Text);
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(Converted.Get()), Converted.Length());
		return Bytes;
	}

	/** Bytes put in a slot with the engine's own write, in place, as a build before this change wrote. */
	bool Put(const FString& SlotName, const TArray<uint8>& Bytes)
	{
		return UGameplayStatics::SaveDataToSlot(Bytes, SlotName, UserIndex);
	}

	/** The slot made as the power cut of 2026-12-15 left three: its own size, every byte zero. */
	bool ZeroFill(const FString& SlotName)
	{
		TArray<uint8> Zeros;
		Zeros.SetNumZeroed(BytesIn(SlotName).Num());
		return Zeros.Num() > 0 && Put(SlotName, Zeros);
	}

	FString JsonOf(const UCataclysmSaveRecord* Record)
	{
		FString Json;
		FString Error;
		FCataclysmSaveStorage::ToJson(Record, Json, Error);
		return Json;
	}

	UCataclysmAccountSave* AnAccount(double Points)
	{
		UCataclysmAccountSave* Record = NewObject<UCataclysmAccountSave>(GetTransientPackage());
		Record->SchemaVersion = UCataclysmAccountSave::SchemaVersionNow;
		Record->EmpireUpgradePoints = Points;
		return Record;
	}

	UCataclysmCharacterSave* ACharacterRecord(const TCHAR* Name)
	{
		UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>(GetTransientPackage());
		Record->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
		Record->CharacterId = FGuid(0x0D0AB1E5, 0x00004C15, 0xA0000000, 0x1);
		Record->CharacterName = Name;
		return Record;
	}

	UCataclysmRunSave* ARun(int32 Day)
	{
		UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>(GetTransientPackage());
		Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
		Record->RunId = FGuid(0x0D0AB1E5, 0x00004C15, 0xA0000000, 0x2);
		Record->Day = Day;
		return Record;
	}

	/** A record read back through `ReadFromSlot`, with what the read said. */
	struct FReadBack
	{
		UCataclysmSaveRecord* Record = nullptr;
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::Loaded;
		FString Message;
	};

	FReadBack ReadBack(const FString& SlotName, TSubclassOf<UCataclysmSaveRecord> RecordClass)
	{
		FReadBack Out;
		Out.Record = FCataclysmSaveStorage::ReadFromSlot(SlotName, UserIndex, RecordClass, GetTransientPackage(),
														 Out.Result, Out.Message);
		return Out;
	}

	/** The text the fallback logs for a slot, as a Warning, once per read that used the previous copy. */
	FString FallBackLine(const FString& SlotName)
	{
		return FString::Printf(TEXT("The record in slot '%s'"), *SlotName);
	}

	/**
	 * A zero-filled slot with a good previous copy is read from that copy, and the record knows the slot, not the copy,
	 * as where it came from. One test per record kind; this is the body they share.
	 */
	bool ZeroFilledSlotReadsItsPreviousCopy(FAutomationTestBase& Test, const FString& SlotName,
											UCataclysmSaveRecord* First, UCataclysmSaveRecord* Second)
	{
		Cleanup(SlotName);
		ON_SCOPE_EXIT { Cleanup(SlotName); };

		FString Error;
		if (!Test.TestTrue(TEXT("set-up: the first record was written"),
						   FCataclysmSaveStorage::WriteToSlot(First, SlotName, UserIndex, Error))
			|| !Test.TestTrue(TEXT("set-up: and the second over it"),
							  FCataclysmSaveStorage::WriteToSlot(Second, SlotName, UserIndex, Error)))
		{
			Test.AddInfo(Error);
			return false;
		}

		// CONTROL: before the slot is broken, the slot is read, and it is the second record.
		const FReadBack Before = ReadBack(SlotName, First->GetClass());
		Test.TestTrue(TEXT("control: with the slot whole, the second record is read from it"),
					  Before.Record != nullptr && JsonOf(Before.Record) == JsonOf(Second));

		if (!Test.TestTrue(TEXT("set-up: the slot was zero-filled at its own size"), ZeroFill(SlotName)))
		{
			return false;
		}
		Test.AddExpectedMessagePlain(FallBackLine(SlotName), ELogVerbosity::Warning,
									 EAutomationExpectedMessageFlags::Contains, 1);

		const FReadBack After = ReadBack(SlotName, First->GetClass());
		Test.AddInfo(FString::Printf(TEXT("ZERO-FILLED %s: %s (%s)"), *First->RecordType().ToString(),
									 FCataclysmSaveStorage::Describe(After.Result), *After.Message));
		Test.TestEqual(TEXT("the zero-filled slot is read"), static_cast<int32>(After.Result),
					   static_cast<int32>(ECataclysmSaveLoadResult::Loaded));
		Test.TestTrue(TEXT("and the record read is the first, the one its previous copy holds"),
					  After.Record != nullptr && JsonOf(After.Record) == JsonOf(First));
		Test.TestTrue(TEXT("and it says it came from the slot, so it is written back to the slot"),
					  After.Record != nullptr && After.Record->SlotItWasReadFrom == SlotName);
		return true;
	}

	/** Waits for every write to a slot to finish. Whether they did. */
	bool WaitUntilWritten(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 10.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName))
		{
			if (FPlatformTime::Seconds() > GiveUpAt)
			{
				return false;
			}
			FPlatformProcess::Sleep(0.01f);
		}
		return true;
	}
}

// ---------------------------------------------------------------------------
// The write
// ---------------------------------------------------------------------------

/**
 * A write keeps the record it replaces as `<slot>_Previous`, and leaves no `<slot>_Writing` behind. The first write to a
 * new slot has nothing to keep, and keeps nothing: the control.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveWriteKeepsTheReplacedRecordTest,
	"Cataclysm.DurableSave.AWriteLeavesTheSlotAndItsPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveWriteKeepsTheReplacedRecordTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	const FString SlotName = Slot(TEXT("Write"));
	const FString Previous = FCataclysmSaveStorage::PreviousSlotOf(SlotName);
	Cleanup(SlotName);
	ON_SCOPE_EXIT { Cleanup(SlotName); };

	UCataclysmAccountSave* First = AnAccount(1.0);
	UCataclysmAccountSave* Second = AnAccount(2.0);
	FString Error;
	const bool bFirst = FCataclysmSaveStorage::WriteToSlot(First, SlotName, UserIndex, Error);
	const bool bPreviousAfterTheFirst = Exists(Previous);
	const bool bSecond = FCataclysmSaveStorage::WriteToSlot(Second, SlotName, UserIndex, Error);

	AddInfo(FString::Printf(TEXT("WRITE: first %s, second %s (%s); previous after the first %s; after the second '%s'"),
							bFirst ? TEXT("written") : TEXT("FAILED"), bSecond ? TEXT("written") : TEXT("FAILED"),
							*Error, bPreviousAfterTheFirst ? TEXT("THERE") : TEXT("none"), *TextIn(Previous)));
	if (!TestTrue(TEXT("set-up: both records were written"), bFirst && bSecond))
	{
		return false;
	}
	TestFalse(TEXT("control: the first write to a new slot keeps no previous copy"), bPreviousAfterTheFirst);
	TestEqual(TEXT("the slot holds the second record"), TextIn(SlotName), JsonOf(Second));
	TestEqual(TEXT("and its previous copy holds the first"), TextIn(Previous), JsonOf(First));
	TestFalse(TEXT("and no copy being written is left"), Exists(FCataclysmSaveStorage::WritingSlotOf(SlotName)));
	return true;
}

/** The same through the asynchronous write, on the save pipe's thread, which is how most of play saves. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveAsynchronousWriteTest,
	"Cataclysm.DurableSave.AnAsynchronousWriteLeavesTheSlotAndItsPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveAsynchronousWriteTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	const FString SlotName = Slot(TEXT("AsynchronousWrite"));
	const FString Previous = FCataclysmSaveStorage::PreviousSlotOf(SlotName);
	Cleanup(SlotName);
	ON_SCOPE_EXIT { Cleanup(SlotName); };

	UCataclysmRunSave* First = ARun(4);
	UCataclysmRunSave* Second = ARun(5);
	FString Error;
	const bool bFirst = FCataclysmSaveStorage::WriteToSlotAsync(First, SlotName, UserIndex, nullptr, Error);
	const bool bFirstLanded = WaitUntilWritten(SlotName);
	const bool bSecond = FCataclysmSaveStorage::WriteToSlotAsync(Second, SlotName, UserIndex, nullptr, Error);
	const bool bSecondLanded = WaitUntilWritten(SlotName);

	AddInfo(FString::Printf(TEXT("ASYNCHRONOUS WRITE: handed over %s %s, landed %s %s (%s)"),
							bFirst ? TEXT("yes") : TEXT("NO"), bSecond ? TEXT("yes") : TEXT("NO"),
							bFirstLanded ? TEXT("yes") : TEXT("NO"), bSecondLanded ? TEXT("yes") : TEXT("NO"), *Error));
	if (!TestTrue(TEXT("set-up: both writes were handed over and finished"),
				  bFirst && bSecond && bFirstLanded && bSecondLanded))
	{
		return false;
	}
	TestEqual(TEXT("the slot holds the second record"), TextIn(SlotName), JsonOf(Second));
	TestEqual(TEXT("and its previous copy holds the first"), TextIn(Previous), JsonOf(First));
	TestFalse(TEXT("and no copy being written is left"), Exists(FCataclysmSaveStorage::WritingSlotOf(SlotName)));
	return true;
}

/**
 * The durable write writes the file the engine reads, and the engine's own write writes the file the durable write
 * would replace. The one assumption behind writing on Windows outside `ISaveGameSystem` is that its save system is the
 * engine's generic one; this checks it on the machine the tests run on. Prints "FILES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveSameFileTest,
	"Cataclysm.DurableSave.TheDurableWriteUsesTheFileTheEngineReads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveSameFileTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

#if PLATFORM_WINDOWS
	const FString Ours = Slot(TEXT("FileOurs"));
	const FString Engines = Slot(TEXT("FileEngines"));
	Cleanup(Ours);
	Cleanup(Engines);
	ON_SCOPE_EXIT
	{
		Cleanup(Ours);
		Cleanup(Engines);
	};

	// THE DURABLE WRITE, READ BY THE ENGINE.
	UCataclysmAccountSave* Record = AnAccount(3.0);
	FString Error;
	const bool bWritten = FCataclysmSaveStorage::WriteToSlot(Record, Ours, UserIndex, Error);
	const TArray<uint8> Expected = Utf8(JsonOf(Record));
	TArray<uint8> OnTheFile;
	FFileHelper::LoadFileToArray(OnTheFile, *FCataclysmSaveStorage::FileOfSlot(Ours), FILEREAD_Silent);

	// THE ENGINE'S WRITE, FOUND WHERE THE DURABLE WRITE LOOKS.
	const TArray<uint8> Engine = Utf8(TEXT("{\"Written\": \"by the engine\"}"));
	const bool bEngineWrote = Put(Engines, Engine);
	TArray<uint8> WhereWeLook;
	FFileHelper::LoadFileToArray(WhereWeLook, *FCataclysmSaveStorage::FileOfSlot(Engines), FILEREAD_Silent);

	AddInfo(FString::Printf(TEXT("FILES: ours at '%s', %d bytes on the file, %d read by the engine; the engine's at '%s',"
								 " %d bytes where we look"),
							*FCataclysmSaveStorage::FileOfSlot(Ours), OnTheFile.Num(), BytesIn(Ours).Num(),
							*FCataclysmSaveStorage::FileOfSlot(Engines), WhereWeLook.Num()));
	if (!TestTrue(FString::Printf(TEXT("set-up: both writes worked (%s)"), *Error), bWritten && bEngineWrote))
	{
		return false;
	}
	TestTrue(TEXT("the durable write put the record's bytes in the file it names"), OnTheFile == Expected);
	TestTrue(TEXT("and the engine reads those same bytes from the slot"), BytesIn(Ours) == Expected);
	TestTrue(TEXT("and the engine's own write lands in the file the durable write names for its slot"),
			 WhereWeLook == Engine);
#else
	TestTrue(TEXT("a platform that writes through its own save system names no file"),
			 FCataclysmSaveStorage::FileOfSlot(Slot(TEXT("FileOurs"))).IsEmpty());
#endif
	return true;
}

/**
 * A write over a slot that holds no JSON object leaves the previous copy as it was. Without that, the first write after
 * a slot went bad -- zero-filled under a build before this change, or anything else -- would put the bad bytes in the
 * previous copy and lose the last good record. The control is the ordinary write, which does replace it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveBadSlotKeepsThePreviousTest,
	"Cataclysm.DurableSave.AWriteOverABadSlotKeepsTheGoodPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveBadSlotKeepsThePreviousTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	const FString SlotName = Slot(TEXT("BadSlotWrite"));
	const FString Previous = FCataclysmSaveStorage::PreviousSlotOf(SlotName);
	Cleanup(SlotName);
	ON_SCOPE_EXIT { Cleanup(SlotName); };

	UCataclysmAccountSave* First = AnAccount(1.0);
	UCataclysmAccountSave* Second = AnAccount(2.0);
	UCataclysmAccountSave* Third = AnAccount(3.0);
	FString Error;
	if (!TestTrue(TEXT("set-up: two records were written"),
				  FCataclysmSaveStorage::WriteToSlot(First, SlotName, UserIndex, Error)
					  && FCataclysmSaveStorage::WriteToSlot(Second, SlotName, UserIndex, Error)))
	{
		AddInfo(Error);
		return false;
	}
	TestEqual(TEXT("control: an ordinary write put the record it replaced in the previous copy"), TextIn(Previous),
			  JsonOf(First));

	if (!TestTrue(TEXT("set-up: the slot was zero-filled"), ZeroFill(SlotName)))
	{
		return false;
	}
	const bool bThird = FCataclysmSaveStorage::WriteToSlot(Third, SlotName, UserIndex, Error);
	AddInfo(FString::Printf(TEXT("BAD SLOT WRITE: third %s (%s); previous now '%s'"),
							bThird ? TEXT("written") : TEXT("FAILED"), *Error, *TextIn(Previous)));
	TestTrue(TEXT("the write over the zero-filled slot worked"), bThird);
	TestEqual(TEXT("and the slot holds the new record"), TextIn(SlotName), JsonOf(Third));
	TestEqual(TEXT("and the previous copy still holds the last good record, not the zeros"), TextIn(Previous),
			  JsonOf(First));
	return true;
}

// ---------------------------------------------------------------------------
// The read
// ---------------------------------------------------------------------------

/** The account, as the power cut left it: zero-filled, with a good previous copy. Prints "ZERO-FILLED". */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveZeroFilledAccountTest,
	"Cataclysm.DurableSave.AZeroFilledAccountLoadsFromItsPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveZeroFilledAccountTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;
	return ZeroFilledSlotReadsItsPreviousCopy(*this, Slot(TEXT("ZeroAccount")), AnAccount(4.0), AnAccount(5.0));
}

/** A character, as the power cut left it. Prints "ZERO-FILLED". */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveZeroFilledCharacterTest,
	"Cataclysm.DurableSave.AZeroFilledCharacterLoadsFromItsPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveZeroFilledCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;
	return ZeroFilledSlotReadsItsPreviousCopy(*this, Slot(TEXT("ZeroCharacter")), ACharacterRecord(TEXT("Before")),
											  ACharacterRecord(TEXT("After")));
}

/** A run, as the power cut left it. Prints "ZERO-FILLED". */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveZeroFilledRunTest,
	"Cataclysm.DurableSave.AZeroFilledRunLoadsFromItsPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveZeroFilledRunTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;
	return ZeroFilledSlotReadsItsPreviousCopy(*this, Slot(TEXT("ZeroRun")), ARun(6), ARun(7));
}

/**
 * Both copies bad is refused, as one bad slot was refused before this change: not read, and not taken for an empty
 * slot, which the account would answer with a new empty bank written over the file. For each record kind, a zero-filled
 * slot beside a zero-filled previous copy, and a zero-filled slot with no previous copy at all. And a missing slot
 * beside a cut-off write whose previous copy is bad is refused too, rather than read as empty. Prints "BOTH BAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveBothBadTest,
	"Cataclysm.DurableSave.BothCopiesBadAreRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveBothBadTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	struct FCase
	{
		const TCHAR* Name;
		UCataclysmSaveRecord* First;
		UCataclysmSaveRecord* Second;
	};
	const FCase Cases[] = {
		{TEXT("BothBadAccount"), AnAccount(1.0), AnAccount(2.0)},
		{TEXT("BothBadCharacter"), ACharacterRecord(TEXT("One")), ACharacterRecord(TEXT("Two"))},
		{TEXT("BothBadRun"), ARun(1), ARun(2)},
	};

	for (const FCase& Case : Cases)
	{
		const FString SlotName = Slot(Case.Name);
		const FString Previous = FCataclysmSaveStorage::PreviousSlotOf(SlotName);
		Cleanup(SlotName);
		ON_SCOPE_EXIT { Cleanup(SlotName); };

		FString Error;
		if (!TestTrue(FString::Printf(TEXT("%s: set-up: two records were written"), Case.Name),
					  FCataclysmSaveStorage::WriteToSlot(Case.First, SlotName, UserIndex, Error)
						  && FCataclysmSaveStorage::WriteToSlot(Case.Second, SlotName, UserIndex, Error))
			|| !TestTrue(FString::Printf(TEXT("%s: set-up: the slot and its previous copy were zero-filled"), Case.Name),
						 ZeroFill(SlotName) && ZeroFill(Previous)))
		{
			continue;
		}
		const FReadBack Both = ReadBack(SlotName, Case.First->GetClass());
		AddInfo(FString::Printf(TEXT("BOTH BAD %s: %s (%s)"), Case.Name, FCataclysmSaveStorage::Describe(Both.Result),
								*Both.Message));
		TestNull(FString::Printf(TEXT("%s: no record comes back"), Case.Name), Both.Record);
		TestEqual(FString::Printf(TEXT("%s: refused as what is in the slot is not a record, not taken for an empty slot"),
								  Case.Name),
				  static_cast<int32>(Both.Result), static_cast<int32>(ECataclysmSaveLoadResult::NotARecord));
		TestTrue(FString::Printf(TEXT("%s: and the message says the previous copy failed too"), Case.Name),
				 Both.Message.Contains(TEXT("previous copy failed too")));

		// NO PREVIOUS COPY AT ALL: the slot's own failure, as before this change.
		UGameplayStatics::DeleteGameInSlot(Previous, UserIndex);
		const FReadBack Alone = ReadBack(SlotName, Case.First->GetClass());
		TestEqual(FString::Printf(TEXT("%s: with no previous copy the bad slot is refused as before"), Case.Name),
				  static_cast<int32>(Alone.Result), static_cast<int32>(ECataclysmSaveLoadResult::NotARecord));

		// A MISSING SLOT BESIDE A CUT-OFF WRITE, WITH A BAD PREVIOUS COPY: refused, not read as a new player's.
		UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);
		TArray<uint8> Zeros;
		Zeros.SetNumZeroed(64);
		if (TestTrue(FString::Printf(TEXT("%s: set-up: a cut-off write and a bad previous copy were put down"), Case.Name),
					 Put(FCataclysmSaveStorage::WritingSlotOf(SlotName), Zeros) && Put(Previous, Zeros)))
		{
			const FReadBack CutOff = ReadBack(SlotName, Case.First->GetClass());
			TestEqual(FString::Printf(TEXT("%s: a missing slot beside a cut-off write and a bad copy is refused"),
									  Case.Name),
					  static_cast<int32>(CutOff.Result), static_cast<int32>(ECataclysmSaveLoadResult::NotARecord));
		}
	}
	return true;
}

/**
 * A record of another build's version is refused from the slot it is in, and never replaced by its previous copy,
 * which an older build wrote and this build could read: reading it and writing it back would throw away what the newer
 * build saved. Also: a zero-filled slot whose previous copy is another build's is refused by that copy's version.
 * Prints "VERSION".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveVersionTest,
	"Cataclysm.DurableSave.AnotherBuildsVersionDoesNotFallBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveVersionTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	const FString SlotName = Slot(TEXT("Version"));
	const FString Previous = FCataclysmSaveStorage::PreviousSlotOf(SlotName);
	Cleanup(SlotName);
	ON_SCOPE_EXIT { Cleanup(SlotName); };

	const FString Newer = TEXT("{\"SchemaVersion\": 99, \"EmpireUpgradePoints\": 9}");
	if (!TestTrue(TEXT("set-up: a newer build's record in the slot, a good one in its previous copy"),
				  Put(SlotName, Utf8(Newer)) && Put(Previous, Utf8(JsonOf(AnAccount(8.0))))))
	{
		return false;
	}
	const FReadBack InTheSlot = ReadBack(SlotName, UCataclysmAccountSave::StaticClass());
	AddInfo(FString::Printf(TEXT("VERSION in the slot: %s (%s)"), FCataclysmSaveStorage::Describe(InTheSlot.Result),
							*InTheSlot.Message));
	TestNull(TEXT("a newer build's record is not read"), InTheSlot.Record);
	TestEqual(TEXT("it is refused for its version"), static_cast<int32>(InTheSlot.Result),
			  static_cast<int32>(ECataclysmSaveLoadResult::VersionRefusedIt));

	// THE OTHER WAY: the slot zero-filled, the newer build's record in the previous copy. The copy is read, and refused.
	if (!TestTrue(TEXT("set-up: the slot zero-filled, the newer record in its previous copy"),
				  ZeroFill(SlotName) && Put(Previous, Utf8(Newer))))
	{
		return false;
	}
	AddExpectedMessagePlain(FallBackLine(SlotName), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const FReadBack FromTheCopy = ReadBack(SlotName, UCataclysmAccountSave::StaticClass());
	AddInfo(FString::Printf(TEXT("VERSION in the copy: %s (%s)"), FCataclysmSaveStorage::Describe(FromTheCopy.Result),
							*FromTheCopy.Message));
	TestEqual(TEXT("a zero-filled slot whose previous copy is another build's is refused for that version"),
			  static_cast<int32>(FromTheCopy.Result), static_cast<int32>(ECataclysmSaveLoadResult::VersionRefusedIt));
	return true;
}

/**
 * A missing slot is a slot never written or deleted, read as empty, so a previous copy left beside a deleted slot never
 * brings its record back. The one exception is a missing slot beside a `<slot>_Writing` copy, which only a write cut off
 * part way leaves: then the previous copy is read. Prints "MISSING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveMissingSlotTest,
	"Cataclysm.DurableSave.AMissingSlotIsEmptyUnlessAWriteWasCutOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveMissingSlotTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	const FString SlotName = Slot(TEXT("Missing"));
	const FString Previous = FCataclysmSaveStorage::PreviousSlotOf(SlotName);
	const FString Writing = FCataclysmSaveStorage::WritingSlotOf(SlotName);
	Cleanup(SlotName);
	ON_SCOPE_EXIT { Cleanup(SlotName); };

	UCataclysmAccountSave* Good = AnAccount(6.0);
	if (!TestTrue(TEXT("set-up: a good record in the previous copy alone"), Put(Previous, Utf8(JsonOf(Good)))))
	{
		return false;
	}
	const FReadBack Deleted = ReadBack(SlotName, UCataclysmAccountSave::StaticClass());
	TestEqual(TEXT("a missing slot with only a previous copy beside it is empty, as a deleted slot is"),
			  static_cast<int32>(Deleted.Result), static_cast<int32>(ECataclysmSaveLoadResult::SlotIsEmpty));

	if (!TestTrue(TEXT("set-up: and a cut-off write beside it"), Put(Writing, Utf8(TEXT("{\"Schema")))))
	{
		return false;
	}
	AddExpectedMessagePlain(FallBackLine(SlotName), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const FReadBack CutOff = ReadBack(SlotName, UCataclysmAccountSave::StaticClass());
	AddInfo(FString::Printf(TEXT("MISSING: deleted %s; beside a cut-off write %s (%s)"),
							FCataclysmSaveStorage::Describe(Deleted.Result),
							FCataclysmSaveStorage::Describe(CutOff.Result), *CutOff.Message));
	TestEqual(TEXT("a missing slot beside a cut-off write is read from its previous copy"),
			  static_cast<int32>(CutOff.Result), static_cast<int32>(ECataclysmSaveLoadResult::Loaded));
	TestTrue(TEXT("and it is the previous copy's record"), CutOff.Record != nullptr && JsonOf(CutOff.Record) == JsonOf(Good));

	// A CUT-OFF FIRST WRITE: no previous copy to read, so the slot is what it was, empty.
	UGameplayStatics::DeleteGameInSlot(Previous, UserIndex);
	const FReadBack FirstWrite = ReadBack(SlotName, UCataclysmAccountSave::StaticClass());
	TestEqual(TEXT("a cut-off first write, with no previous copy, leaves the slot empty"),
			  static_cast<int32>(FirstWrite.Result), static_cast<int32>(ECataclysmSaveLoadResult::SlotIsEmpty));
	return true;
}

/**
 * The game instance's account read, which refused the zero-filled account on 2026-12-16 and so banked nothing all
 * session, reads it from its previous copy; and with both copies bad still refuses it rather than starting an empty
 * bank. Prints "ACCOUNT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveGameInstanceAccountTest,
	"Cataclysm.DurableSave.TheGameInstanceReadsAZeroFilledAccountFromItsPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveGameInstanceAccountTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	FCataclysmCharacterPartition Partition;
	const FString SlotName = UCataclysmGameInstance::AccountSlotFor(Partition);
	Cleanup(SlotName);
	ON_SCOPE_EXIT { Cleanup(SlotName); };

	UCataclysmAccountSave* First = AnAccount(7.5);
	First->Lethality = Partition.Lethality;
	First->Population = Partition.Population;
	UCataclysmAccountSave* Second = AnAccount(9.0);
	Second->Lethality = Partition.Lethality;
	Second->Population = Partition.Population;
	FString Error;
	if (!TestTrue(TEXT("set-up: two account records were written and the slot zero-filled"),
				  FCataclysmSaveStorage::WriteToSlot(First, SlotName, UserIndex, Error)
					  && FCataclysmSaveStorage::WriteToSlot(Second, SlotName, UserIndex, Error) && ZeroFill(SlotName)))
	{
		AddInfo(Error);
		return false;
	}

	AddExpectedMessagePlain(FallBackLine(SlotName), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>(GetTransientPackage());
	const UCataclysmAccountSave* Read = Instance->AccountFor(Partition);

	// BOTH BAD, IN A NEW GAME INSTANCE, as the next session would read them.
	const bool bBroken = ZeroFill(FCataclysmSaveStorage::PreviousSlotOf(SlotName));
	AddExpectedErrorPlain(FString::Printf(TEXT("The account record in '%s' could not be read"), *SlotName),
						  EAutomationExpectedErrorFlags::Contains, 1);
	UCataclysmGameInstance* Later = NewObject<UCataclysmGameInstance>(GetTransientPackage());
	const UCataclysmAccountSave* Refused = Later->AccountFor(Partition);

	AddInfo(FString::Printf(TEXT("ACCOUNT: zero-filled read %s holding %g; both bad %s"),
							Read ? TEXT("a record") : TEXT("NOTHING"), Read ? Read->EmpireUpgradePoints : -1.0,
							Refused ? TEXT("A RECORD") : TEXT("refused")));
	TestTrue(TEXT("the zero-filled account is read from its previous copy, holding its 7.5 points"),
			 Read != nullptr && Read->EmpireUpgradePoints == 7.5);
	if (TestTrue(TEXT("set-up: the previous copy was zero-filled too"), bBroken))
	{
		TestNull(TEXT("with both copies bad the account is refused, not replaced by an empty bank"), Refused);
	}
	return true;
}

// ---------------------------------------------------------------------------
// Test saves
// ---------------------------------------------------------------------------

/**
 * The copies a test's write makes are noted with the slot, by the same rule -- only a copy that did not exist before the
 * write -- and deleted with it when the test ends, so a run leaves none behind. A previous copy that was there before is
 * kept. `FCataclysmTestSaves::DeleteWhatTheTestWrote` is run here in the middle, as the existing test of it does.
 * Prints "TEST SAVE COPIES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveTestSavesTest,
	"Cataclysm.DurableSave.ATestsCopiesAreNotedAndDeleted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveTestSavesTest::RunTest(const FString&)
{
	using namespace CataclysmDurableSaveTest;

	const FString Made = Slot(TEXT("NotedMade"));
	const FString Kept = Slot(TEXT("NotedKept"));
	Cleanup(Made);
	Cleanup(Kept);
	ON_SCOPE_EXIT
	{
		Cleanup(Made);
		Cleanup(Kept);
	};
	// WHATEVER EARLIER STEPS OF THIS TEST NOTED, forgotten, so only what follows is measured.
	FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex);

	const FString MadePrevious = FCataclysmSaveStorage::PreviousSlotOf(Made);
	const FString KeptPrevious = FCataclysmSaveStorage::PreviousSlotOf(Kept);
	FString Error;
	const bool bMade = FCataclysmSaveStorage::WriteToSlot(AnAccount(1.0), Made, UserIndex, Error)
		&& FCataclysmSaveStorage::WriteToSlot(AnAccount(2.0), Made, UserIndex, Error);
	const bool bNotedPrevious = FCataclysmTestSaves::IsNoted(MadePrevious);
	const bool bNotedWriting = FCataclysmTestSaves::IsNoted(FCataclysmSaveStorage::WritingSlotOf(Made));

	// THERE BEFORE: a slot and a previous copy put down without the storage layer, as a player's would be.
	const bool bKept = Put(KeptPrevious, Utf8(JsonOf(AnAccount(3.0)))) && Put(Kept, Utf8(JsonOf(AnAccount(4.0))))
		&& FCataclysmSaveStorage::WriteToSlot(AnAccount(5.0), Kept, UserIndex, Error);

	const TArray<FString> Deleted = FCataclysmTestSaves::DeleteWhatTheTestWrote(UserIndex);
	AddInfo(FString::Printf(TEXT("TEST SAVE COPIES: deleted [%s]; noted previous %s, writing %s; made's copy %s; "
								 "kept's copy %s"),
							*FString::Join(Deleted, TEXT(" | ")), bNotedPrevious ? TEXT("yes") : TEXT("NO"),
							bNotedWriting ? TEXT("yes") : TEXT("NO"), Exists(MadePrevious) ? TEXT("KEPT") : TEXT("gone"),
							Exists(KeptPrevious) ? TEXT("kept") : TEXT("GONE")));
	if (!TestTrue(FString::Printf(TEXT("set-up: every slot was written (%s)"), *Error), bMade && bKept))
	{
		return false;
	}
	TestTrue(TEXT("the previous copy of a slot the test made is noted"), bNotedPrevious);
	TestTrue(TEXT("and so is its copy being written, in case a write leaves one"), bNotedWriting);
	TestFalse(TEXT("the previous copy of a slot the test made is deleted when it ends"), Exists(MadePrevious));
	TestTrue(TEXT("and is counted among what was deleted"), Deleted.Contains(MadePrevious));
	TestTrue(TEXT("a previous copy that was there before the test is kept"), Exists(KeptPrevious));
	return true;
}

// ---------------------------------------------------------------------------
// The loot filter file
// ---------------------------------------------------------------------------

/**
 * The loot filter file, `Saved/Preferences/LootFilters.json`, is written and read the same way: a save keeps the file
 * it replaces, and a zero-filled file is read from that copy. In a folder of the test's own, never the player's file.
 * Prints "LOOT FILTERS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDurableSaveLootFilterTest,
	"Cataclysm.DurableSave.TheLootFilterFileKeepsAPreviousCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDurableSaveLootFilterTest::RunTest(const FString&)
{
	const FString Folder = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CataclysmAutomationTest_Durable"));
	const FString Path = FPaths::Combine(Folder, TEXT("LootFilters.json"));
	const FString Previous = FCataclysmDurableFile::PreviousPathOf(Path);
	auto Remove = [&]()
	{
		IFileManager::Get().DeleteDirectory(*Folder, /*RequireExists=*/false, /*Tree=*/true);
	};
	Remove();
	ON_SCOPE_EXIT { Remove(); };

	FCataclysmLootFilterPreferences First = UCataclysmLootFilterStore::NewPlayer();
	First.Filters.AddDefaulted_GetRef().Name = TEXT("Kept by the copy");
	FCataclysmLootFilterPreferences Second = First;
	Second.Filters.AddDefaulted_GetRef().Name = TEXT("Written after");

	const bool bSaved = UCataclysmLootFilterStore::Save(Path, First) && UCataclysmLootFilterStore::Save(Path, Second);
	FString PreviousText;
	FFileHelper::LoadFileToString(PreviousText, *Previous, FFileHelper::EHashOptions::None, FILEREAD_Silent);

	TArray<uint8> Zeros;
	Zeros.SetNumZeroed(static_cast<int32>(FMath::Max<int64>(IFileManager::Get().FileSize(*Path), 1)));
	const bool bZeroed = FFileHelper::SaveArrayToFile(Zeros, *Path);
	AddExpectedMessagePlain(FString::Printf(TEXT("'%s' does not hold a JSON object"), *Path), ELogVerbosity::Warning,
							EAutomationExpectedMessageFlags::Contains, 1);
	FCataclysmLootFilterPreferences Read;
	const bool bRead = UCataclysmLootFilterStore::Load(Path, Read);

	AddInfo(FString::Printf(TEXT("LOOT FILTERS: saved %s, zero-filled %s, read %s holding %d filters"),
							bSaved ? TEXT("yes") : TEXT("NO"), bZeroed ? TEXT("yes") : TEXT("NO"),
							bRead ? TEXT("yes") : TEXT("NO"), Read.Filters.Num()));
	if (!TestTrue(TEXT("set-up: both saves worked and the file was zero-filled"), bSaved && bZeroed))
	{
		return false;
	}
	TestEqual(TEXT("the second save kept the first's file as the previous copy"), PreviousText,
			  UCataclysmLootFilterStore::ToJson(First));
	TestTrue(TEXT("the zero-filled file is read from its previous copy"), bRead);
	TestTrue(TEXT("and holds the first save's one filter of the player's own"),
			 Read.Filters.Num() == 1 && Read.Filters[0].Name == TEXT("Kept by the copy"));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
