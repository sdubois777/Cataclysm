// Copyright Stephen Dubois. All Rights Reserved.

#include "Save/CataclysmSaveStorage.h"

#include "Cataclysm.h"
#include "Containers/Ticker.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "Dom/JsonObject.h"
#include "Items/CataclysmAffixRenames.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEnchantmentRenames.h"
#include "JsonObjectConverter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeLock.h"
#include "PlatformFeatures.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "SaveGameSystem.h"
#include "Save/CataclysmDurableFile.h"
#include "Save/CataclysmSaveRecord.h"
#include "Save/CataclysmSaveVersion.h"
#include "Save/CataclysmTestSaves.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Tasks/Pipe.h"

const TCHAR* FCataclysmSaveStorage::BackupInfix = TEXT("_BackupOfVersion");

namespace
{
	/** Parse the text. Null when it is not JSON, or is JSON that is not an object. */
	TSharedPtr<FJsonObject> ParseRecord(const FString& Json)
	{
		TSharedPtr<FJsonObject> Parsed;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Parsed))
		{
			return nullptr;
		}
		return Parsed;
	}

	/**
	 * A record's fields as JSON text. `Fields` is the record itself or an `FRecordCopy` of one: only its class's
	 * `UPROPERTY(SaveGame)` fields are read, so both hold everything this asks for.
	 */
	bool FieldsToJson(const UClass* Class, const void* Fields, int32 SchemaVersion, const FString& Type, FString& OutJson,
					  FString& OutError)
	{
		// NAMED APART FROM THE GATHER in a CSV capture, whose own timer is in `UCataclysmSaveWriter::WriteTheRunRecord`.
		CSV_SCOPED_TIMING_STAT_EXCLUSIVE(SaveRecordToJson);

		const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();

		// THE VERSION FIELD IS CLAIMED FIRST, BEFORE ANY OTHER FIELD EXISTS, and
		// that is the whole of how section 5 rule 1 is honoured. A JSON object has
		// no inherent order; what it has is the order its keys were added in, which
		// is the order they are written out in. Putting this key in the map before
		// the converter runs is what puts it at the top of the file. The converter
		// then overwrites the VALUE of a key that is already there, which does not
		// move it. `Cataclysm.SaveStorage.TheSchemaVersionIsTheFirstThingInTheFile`
		// reads the produced text and checks that this actually worked, rather than
		// trusting the paragraph you are reading.
		Json->SetNumberField(UCataclysmSaveRecord::SchemaVersionField, SchemaVersion);

		// CPF_SaveGame IS WHAT DECIDES WHAT IS PERSISTED. Section 4: mark persisted
		// fields UPROPERTY(SaveGame), so the set is declared on the field rather than
		// maintained in a list beside it. Passing 0 here would write every property
		// the class has, including whatever is transient.
		//
		// SkipStandardizeCase KEEPS THE JSON KEYS SPELLED THE WAY THE C++ FIELDS ARE.
		// Without it the converter lowercases the first letter, so `SchemaVersion`
		// would be written as `schemaVersion` while the reader looks the property up
		// under its authored name. Reading would still work, because an FString map
		// key compares without regard to case -- but a hand-written fixture and the
		// C++ field would then be spelled two ways for no reason.
		if (!FJsonObjectConverter::UStructToJsonAttributes(
				Class, Fields, Json, CPF_SaveGame, 0, nullptr,
				EJsonObjectConversionFlags::SkipStandardizeCase))
		{
			OutError = FString::Printf(TEXT("could not convert a %s record to JSON"), *Type);
			return false;
		}

		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
		if (!FJsonSerializer::Serialize(Json, Writer))
		{
			OutError = FString::Printf(TEXT("could not write a %s record out as text"), *Type);
			return false;
		}
		Writer->Close();

		return true;
	}

	/**
	 * A RECORD'S PERSISTED FIELDS, COPIED, for the save's own task to turn into text while the game goes on and gathers
	 * the next one into the record.
	 *
	 * PLAIN MEMORY AND NOT A SECOND RECORD OBJECT, so there is nothing for a garbage collection on the game thread to
	 * collect or to wait for while the task reads it. It is laid out as the class is and holds only the
	 * `UPROPERTY(SaveGame)` fields; every other byte is nought and nothing reads it.
	 *
	 * SAFE BECAUSE NO PERSISTED FIELD POINTS AT AN OBJECT, which a copy would not keep alive. A field that did would be
	 * a fault in the record: `Cataclysm.SaveCost.NoRecordPersistsAPointerToAnObject` looks at every one.
	 */
	class FRecordCopy
	{
	public:
		explicit FRecordCopy(const UCataclysmSaveRecord& Record)
			: Class(Record.GetClass())
			, SchemaVersion(Record.SchemaVersion)
			, Type(Record.RecordType().ToString())
			, Fields(FMemory::MallocZeroed(Class->GetPropertiesSize(), FMath::Max(Class->GetMinAlignment(), 16)))
		{
			for (TFieldIterator<FProperty> It(Class); It; ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_SaveGame))
				{
					It->InitializeValue_InContainer(Fields);
					It->CopyCompleteValue_InContainer(Fields, &Record);
				}
			}
		}

		~FRecordCopy()
		{
			for (TFieldIterator<FProperty> It(Class); It; ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_SaveGame))
				{
					It->DestroyValue_InContainer(Fields);
				}
			}
			FMemory::Free(Fields);
		}

		FRecordCopy(const FRecordCopy&) = delete;
		FRecordCopy& operator=(const FRecordCopy&) = delete;

		bool ToJson(FString& OutJson, FString& OutError) const
		{
			return FieldsToJson(Class, Fields, SchemaVersion, Type, OutJson, OutError);
		}

	private:
		const UClass* Class;
		int32 SchemaVersion;
		FString Type;
		void* Fields;
	};

	/** The text as the bytes that go in the file. UTF-8, and no byte order mark. */
	void ToUtf8(const FString& Json, TArray<uint8>& OutBytes)
	{
		const FTCHARToUTF8 Converted(*Json);
		OutBytes.Reset(Converted.Length());
		OutBytes.Append(reinterpret_cast<const uint8*>(Converted.Get()), Converted.Length());
	}

	/**
	 * THE ASYNCHRONOUS WRITES' OWN PIPE, AND THE LAST WRITE HANDED TO IT FOR EACH
	 * SLOT. Issue #2494: a death written synchronously while an item pickup's
	 * asynchronous write still held the same file open was refused, because the
	 * engine opens a file to write with no sharing. The synchronous write now
	 * waits for that slot's last task first.
	 *
	 * OUR OWN PIPE AND NOT THE ENGINE'S. `ISaveGameSystem::AsyncTaskPipe` is
	 * protected, and `SaveGameAsync` returns no task, so nothing could wait on a
	 * write handed to it. A pipe runs its tasks one after another in the order
	 * they were launched, so the last task for a slot finishing means every
	 * earlier one, for any slot, has finished too.
	 *
	 * THE RECORD DOES NOT GROW. Every finished task is dropped from it whenever it
	 * is read or added to, so it holds at most the slots with a write still in
	 * flight, which in play is the run and the character.
	 *
	 * STATIC, AS THE ENGINE'S PIPE IS. A pipe must outlive its last task, and the
	 * engine's own is a static of the same kind.
	 */
	struct FLastWrite
	{
		UE::Tasks::FTask Task;

		/** Larger than the number of every write handed over before it, for any slot. */
		uint64 Number = 0;
	};

	struct FWritesInFlight
	{
		UE::Tasks::FPipe Pipe{ TEXT("CataclysmSavePipe") };
		FCriticalSection Lock;
		TMap<FString, FLastWrite> LastBySlot;
		uint64 HandedOver = 0;
	};

	FWritesInFlight& WritesInFlight()
	{
		static FWritesInFlight Writes;
		return Writes;
	}

	/** Drop every finished write from the record. Called with the lock held. */
	void ForgetFinishedWrites(FWritesInFlight& Writes)
	{
		for (auto It = Writes.LastBySlot.CreateIterator(); It; ++It)
		{
			if (It.Value().Task.IsCompleted())
			{
				It.RemoveCurrent();
			}
		}
	}

	/** The last write handed over for a slot and not yet finished, or an empty task. */
	UE::Tasks::FTask LastWriteTo(const FString& SlotName)
	{
		FWritesInFlight& Writes = WritesInFlight();
		FScopeLock Guard(&Writes.Lock);
		ForgetFinishedWrites(Writes);
		const FLastWrite* Last = Writes.LastBySlot.Find(SlotName);
		return Last != nullptr ? Last->Task : UE::Tasks::FTask();
	}

	/**
	 * Whether a newer write for the slot waits behind the one with this number. Asked by a write as its turn comes. The write asking has not finished, so its slot is in the
	 * record, with its own number or a larger one.
	 */
	bool ANewerWriteWaits(const FString& SlotName, uint64 Number)
	{
		FWritesInFlight& Writes = WritesInFlight();
		FScopeLock Guard(&Writes.Lock);
		const FLastWrite* Last = Writes.LastBySlot.Find(SlotName);
		return Last != nullptr && Last->Number > Number;
	}
}

// A NAMED NAMESPACE: a unity build joins this file to others, whose anonymous namespaces would share these names.
namespace CataclysmSaveStorageFiles
{
	/**
	 * THE ENGINE'S OWN PATH FOR A SLOT, NOT ONE WRITTEN HERE. `FGenericSaveGameSystem::GetSaveGamePath` is protected,
	 * so this subclass exists only to call it. It is never used as a save system; nothing reads or deletes through it.
	 */
	class FFilesOfSlots final : public FGenericSaveGameSystem
	{
	public:
		FString FileOf(const FString& SlotName)
		{
			return GetSaveGamePath(*SlotName);
		}
	};

	FFilesOfSlots& Files()
	{
		static FFilesOfSlots Instance;
		return Instance;
	}

	/**
	 * THE ONE WRITE, for the synchronous and the asynchronous route alike. On Windows, `FCataclysmDurableFile::Write`
	 * onto the file the engine reads; elsewhere the platform's own `SaveGame`, as before. See the header.
	 */
	bool WriteBytes(const FString& SlotName, int32 UserIndex, const TArray<uint8>& Bytes, FString& OutError)
	{
#if PLATFORM_WINDOWS
		return FCataclysmDurableFile::Write(Files().FileOf(SlotName), Bytes, OutError);
#else
		ISaveGameSystem* System = IPlatformFeaturesModule::Get().GetSaveGameSystem();
		if (!System || !System->SaveGame(/*bAttemptToUseUI=*/false, *SlotName, UserIndex, Bytes))
		{
			OutError = FString::Printf(TEXT("the save system would not write to slot '%s'"), *SlotName);
			return false;
		}
		return true;
#endif
	}

	/** One copy's text, judged only on whether it is a JSON object. */
	ECataclysmSaveLoadResult ReadOneCopy(const FString& SlotName, int32 UserIndex, FString& OutJson,
										 FString& OutMessage)
	{
		// ASKED WHETHER IT EXISTS FIRST. Reading a file that is not there logs a warning from the engine, and a
		// warning fails whichever automation test is running.
		if (!UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
		{
			return ECataclysmSaveLoadResult::SlotIsEmpty;
		}
		TArray<uint8> Bytes;
		if (!UGameplayStatics::LoadDataFromSlot(Bytes, SlotName, UserIndex) || Bytes.Num() == 0)
		{
			OutMessage = FString::Printf(TEXT("slot '%s' exists but nothing could be read out of it"), *SlotName);
			return ECataclysmSaveLoadResult::SlotCouldNotBeRead;
		}
		FFileHelper::BufferToString(OutJson, Bytes.GetData(), Bytes.Num());
		if (!FCataclysmDurableFile::IsAJsonObject(OutJson))
		{
			OutMessage = FString::Printf(TEXT("slot '%s' does not hold a JSON object"), *SlotName);
			return OutJson.TrimStartAndEnd().StartsWith(TEXT("{")) ? ECataclysmSaveLoadResult::NotValidJson
																   : ECataclysmSaveLoadResult::NotARecord;
		}
		return ECataclysmSaveLoadResult::Loaded;
	}
}

bool FCataclysmSaveStorage::ToJson(const UCataclysmSaveRecord* Record, FString& OutJson, FString& OutError)
{
	OutJson.Reset();
	OutError.Reset();

	if (Record == nullptr)
	{
		OutError = TEXT("there is no record to write");
		return false;
	}

	return FieldsToJson(Record->GetClass(), Record, Record->SchemaVersion, Record->RecordType().ToString(), OutJson, OutError);
}

bool FCataclysmSaveStorage::ReadSchemaVersion(const FString& Json, int32& OutVersion)
{
	OutVersion = 0;

	const TSharedPtr<FJsonObject> Parsed = ParseRecord(Json);
	if (!Parsed.IsValid())
	{
		return false;
	}

	double AsNumber = 0.0;
	if (Parsed->TryGetNumberField(UCataclysmSaveRecord::SchemaVersionField, AsNumber)
		&& AsNumber == FMath::TruncToDouble(AsNumber))
	{
		OutVersion = static_cast<int32>(AsNumber);
		return true;
	}

	FString AsString;
	if (Parsed->TryGetStringField(UCataclysmSaveRecord::SchemaVersionField, AsString)
		&& AsString.IsNumeric())
	{
		OutVersion = FCString::Atoi(*AsString);
		return true;
	}

	return false;
}

UCataclysmSaveRecord* FCataclysmSaveStorage::FromJson(
	const FString& Json,
	TSubclassOf<UCataclysmSaveRecord> RecordClass,
	UObject* Outer,
	ECataclysmSaveLoadResult& OutResult,
	FString& OutMessage)
{
	OutMessage.Reset();
	OutResult = ECataclysmSaveLoadResult::NotValidJson;

	const UCataclysmSaveRecord* Default = RecordClass.GetDefaultObject();
	if (Default == nullptr)
	{
		OutMessage = TEXT("no record class was given to read into");
		return nullptr;
	}

	const TSharedPtr<FJsonObject> Parsed = ParseRecord(Json);
	if (!Parsed.IsValid())
	{
		OutResult = Json.TrimStartAndEnd().StartsWith(TEXT("{"))
			? ECataclysmSaveLoadResult::NotValidJson
			: ECataclysmSaveLoadResult::NotARecord;
		OutMessage = FString::Printf(TEXT("a %s record could not be parsed as a JSON object"),
			*Default->RecordType().ToString());
		return nullptr;
	}

	const TSharedRef<FJsonObject> Record = Parsed.ToSharedRef();

	// THE VERSION IS CHECKED BEFORE ANYTHING IS INTERPRETED. Only this build's
	// version is read: an older record may lack a field this build needs, and a
	// newer one may hold fields it would drop, so either is refused whole rather
	// than half-read. The owner's ruling of 2026-11-27, "Remove; old saves reset"
	// (issue #2928 slice 12): there is no upgrade step, and the file is left as it is.
	FString VersionMessage;
	const ECataclysmSaveVersionResult Version =
		FCataclysmSaveVersion::Check(Default->CurrentSchemaVersion(), Record, VersionMessage);

	if (Version != ECataclysmSaveVersionResult::Current)
	{
		OutResult = ECataclysmSaveLoadResult::VersionRefusedIt;
		OutMessage = FString::Printf(TEXT("a %s record was refused: %s -- %s"),
			*Default->RecordType().ToString(),
			FCataclysmSaveVersion::Describe(Version),
			*VersionMessage);
		return nullptr;
	}

	UCataclysmSaveRecord* Loaded = NewObject<UCataclysmSaveRecord>(
		Outer != nullptr ? Outer : GetTransientPackage(), RecordClass);

	FText FailReason;
	if (!FJsonObjectConverter::JsonObjectToUStruct(
			Record, RecordClass, Loaded, CPF_SaveGame, 0, false, &FailReason))
	{
		OutResult = ECataclysmSaveLoadResult::FieldsWouldNotRead;
		OutMessage = FString::Printf(TEXT("a %s record parsed but its fields would not read back: %s"),
			*Default->RecordType().ToString(), *FailReason.ToString());
		return nullptr;
	}

	// AND EVERY ROLLED ENCHANTMENT IS POINTED AT ITS CURRENT ROW. Issue #1799,
	// the owner's decision of 2026-09-30: a reword that renamed a row must not
	// leave the saved items carrying the old name with an enchantment that finds
	// nothing. Here, after the fields are read, because this is the one door every
	// record comes in by. See `FCataclysmEnchantmentRenames`.
	FCataclysmEnchantmentRenames::RenameIn(Loaded);

	// AND EVERY AFFIX NAME IS POINTED AT ITS CURRENT ROW: each rolled affix, and the learned affixes' keys. Fervour
	// slice B, 2026-12-18. See `FCataclysmAffixRenames`.
	FCataclysmAffixRenames::RenameIn(Loaded);

	// AND EVERY HYBRID STORED BELOW TIER 3 IS LIFTED TO IT, the lowest tier a hybrid has, since the forge made them at
	// tier 1 until issue #2915. Its value was read at tier 3 already. After the renames, which put its row's name right.
	FCataclysmAffixRenames::LiftHybridsIn(Loaded, UCataclysmDropRoll::LoadAffixTable());

	// THE VERSION IS NOT STAMPED ON AFTERWARDS. It is read out of the record like
	// every other field, so a build where the version field stopped being
	// persisted produces a record saying 0 and the tests notice. Stamping it here
	// would hide exactly that.
	OutResult = ECataclysmSaveLoadResult::Loaded;
	return Loaded;
}

bool FCataclysmSaveStorage::WriteToSlot(const UCataclysmSaveRecord* Record, const FString& SlotName,
										int32 UserIndex, FString& OutError)
{
	OutError.Reset();

	if (SlotName.IsEmpty())
	{
		// AN EMPTY SLOT NAME IS AN ANSWER `UCataclysmSavePartition` GIVES ON
		// PURPOSE: a Solo Self-Found character has no account record. Writing to
		// it anyway would create one shared by every Solo Self-Found character in
		// the game, which is the opposite of what the mode means.
		OutError = TEXT("there is no slot name to write to");
		return false;
	}

	FString Json;
	if (!ToJson(Record, Json, OutError))
	{
		return false;
	}

	TArray<uint8> Bytes;
	ToUtf8(Json, Bytes);

	// AND THE ASYNCHRONOUS WRITES TO THIS SLOT FINISH FIRST. Issue #2494: one
	// still holding the file open makes the open below fail, and the death went
	// unrecorded. This cannot deadlock: the task waited on only writes the file
	// and queues its callback on the core ticker; it never waits for the game
	// thread, and the callback is not part of the task.
	LastWriteTo(SlotName).Wait();

	// A TEST'S NEW SLOT IS NOTED BEFORE IT IS WRITTEN, so the end of the test deletes it. Issue #2658.
	FCataclysmTestSaves::NoteAWrite(SlotName, UserIndex);
	return CataclysmSaveStorageFiles::WriteBytes(SlotName, UserIndex, Bytes, OutError);
}

bool FCataclysmSaveStorage::WriteToSlotAsync(const UCataclysmSaveRecord* Record,
											 const FString& SlotName, int32 UserIndex,
											 TFunction<void(bool)> WhenDone,
											 FString& OutError)
{
	OutError.Reset();

	if (SlotName.IsEmpty())
	{
		OutError = TEXT("there is no slot name to write to");
		return false;
	}

	if (Record == nullptr)
	{
		OutError = TEXT("there is no record to write");
		return false;
	}

	// COPIED NOW, ON THIS THREAD, AND TURNED INTO TEXT BY THE TASK. See the header: handing the record itself to the
	// task would race the next frame's gather. The text took the game thread once for every creature standing, on every
	// save, and nothing on the game thread waits for it.
	TSharedPtr<const FRecordCopy> Copy;
	{
		CSV_SCOPED_TIMING_STAT_EXCLUSIVE(SaveRecordCopy);
		Copy = MakeShared<FRecordCopy>(*Record);
	}

	// ON THIS FILE'S OWN PIPE, SO `WriteToSlot` CAN WAIT FOR IT. Issue #2494. The
	// task builds the text, then does what `ISaveGameSystem::SaveGameAsync` does on the engine's pipe:
	// the blocking write (the durable one on Windows, since 2026-12-16), then the
	// callback handed to the core ticker, with the same flags. `OnAsyncComplete`, the engine's helper for that last step,
	// is protected, so its one line is repeated here.
	// A TEST'S NEW SLOT IS NOTED HERE, ON THE CALLER'S THREAD AND BEFORE THE WRITE IS QUEUED, while "did it exist before"
	// still means before this write and not whenever the task lands. Issue #2658, ruled 2026-11-01.
	FCataclysmTestSaves::NoteAWrite(SlotName, UserIndex);

	FWritesInFlight& Writes = WritesInFlight();
	FScopeLock Guard(&Writes.Lock);
	ForgetFinishedWrites(Writes);
	const uint64 Number = ++Writes.HandedOver;
	UE::Tasks::FTask Task = Writes.Pipe.Launch(UE_SOURCE_LOCATION,
		[SlotName, UserIndex, Copy, WhenDone, Number]()
		{
			// A NEWER ONE FOR THE SAME SLOT WAITS BEHIND THIS ONE, so this one writes nothing: the newer record replaces it at once. A file held open from outside makes each write
			// try for a second, and a queue of them was still there as the game closed (2026-12-26). The copy goes as this task ends. The newest always writes.
			const bool bGivesWay = ANewerWriteWaits(SlotName, Number);
			FString WriteError;
			FString Json;
			bool bSucceeded = bGivesWay || Copy->ToJson(Json, WriteError);
			if (bSucceeded && !bGivesWay)
			{
				TArray<uint8> Bytes;
				ToUtf8(Json, Bytes);
				bSucceeded = CataclysmSaveStorageFiles::WriteBytes(SlotName, UserIndex, Bytes, WriteError);
			}
			if (!bSucceeded)
			{
				// THE REASON, which `WhenDone` cannot carry: the writer's own line says only that the write failed.
				UE_LOG(LogCataclysm, Warning, TEXT("Writing slot '%s' failed: %s"), *SlotName, *WriteError);
			}

			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
				[WhenDone, bSucceeded](float) -> bool
				{
					// THE CORE TICKER RUNS ON THE GAME THREAD, as it did when the
					// engine queued this, and UGameplayStatics::AsyncSaveGameToSlot
					// checks it with the same assertion. A caller may therefore
					// touch the world from here.
					check(IsInGameThread());
					if (WhenDone)
					{
						WhenDone(bSucceeded);
					}
					return false;
				}));
		},
		UE::Tasks::ETaskPriority::Default,
		UE::Tasks::EExtendedTaskPriority::None,
		UE::Tasks::ETaskFlags::DoNotRunInsideBusyWait);
	Writes.LastBySlot.Add(SlotName, FLastWrite{ MoveTemp(Task), Number });

	return true;
}

#if WITH_AUTOMATION_TESTS
namespace CataclysmSaveStorageHold
{
	/** The event the holding task waits on, and the task, while a test holds the writes. */
	struct FHold
	{
		FCriticalSection Lock;
		FEvent* Gate = nullptr;
		UE::Tasks::FTask Holding;
	};

	FHold& Hold()
	{
		static FHold Shared;
		return Shared;
	}
}

void FCataclysmSaveStorage::HoldTheWritesForATest()
{
	CataclysmSaveStorageHold::FHold& H = CataclysmSaveStorageHold::Hold();
	FScopeLock HoldGuard(&H.Lock);
	if (H.Gate != nullptr)
	{
		return;
	}
	FEvent* Gate = FPlatformProcess::GetSynchEventFromPool(/*bIsManualReset=*/true);
	H.Gate = Gate;
	FWritesInFlight& Writes = WritesInFlight();
	FScopeLock WritesGuard(&Writes.Lock);
	H.Holding = Writes.Pipe.Launch(UE_SOURCE_LOCATION, [Gate]() { Gate->Wait(); }, UE::Tasks::ETaskPriority::Default,
								   UE::Tasks::EExtendedTaskPriority::None, UE::Tasks::ETaskFlags::DoNotRunInsideBusyWait);
}

void FCataclysmSaveStorage::ReleaseTheWritesForATest()
{
	CataclysmSaveStorageHold::FHold& H = CataclysmSaveStorageHold::Hold();
	FScopeLock HoldGuard(&H.Lock);
	if (H.Gate == nullptr)
	{
		return;
	}
	H.Gate->Trigger();
	H.Holding.Wait();
	FPlatformProcess::ReturnSynchEventToPool(H.Gate);
	H.Gate = nullptr;
	H.Holding = UE::Tasks::FTask();
}
#endif

bool FCataclysmSaveStorage::HasAWriteInFlight(const FString& SlotName)
{
	return !LastWriteTo(SlotName).IsCompleted();
}

int32 FCataclysmSaveStorage::NumWritesInFlight()
{
	// THE RECORD HOLDS ONLY THE LAST WRITE PER SLOT, and a slot's writes run in order on one pipe, so the slots whose
	// last write is unfinished are exactly the slots with anything still writing.
	FWritesInFlight& Writes = WritesInFlight();
	FScopeLock Guard(&Writes.Lock);
	ForgetFinishedWrites(Writes);
	return Writes.LastBySlot.Num();
}

void FCataclysmSaveStorage::FinishTheWrites()
{
	const double Start = FPlatformTime::Seconds();
	// THE PIPE AND NOT THE LAST WRITE OF EACH SLOT: it is empty only once the last task has let go of its copy. NOT UNDER THE LOCK, which each write takes as its turn comes.
	WritesInFlight().Pipe.WaitUntilEmpty();
	const double Seconds = FPlatformTime::Seconds() - Start;
	if (Seconds > 0.1)
	{
		UE_LOG(LogCataclysm, Display, TEXT("SAVES: waited %.2f s for the last save writes to finish."), Seconds);
	}
}

UCataclysmSaveRecord* FCataclysmSaveStorage::ReadFromSlot(
	const FString& SlotName,
	int32 UserIndex,
	TSubclassOf<UCataclysmSaveRecord> RecordClass,
	UObject* Outer,
	ECataclysmSaveLoadResult& OutResult,
	FString& OutMessage)
{
	OutMessage.Reset();

	// AN EMPTY SLOT IS NOT A FAILURE. It is what a player who has never saved has, and what a Solo Self-Found
	// character's account slot always has. A slot that went bad is read from its previous copy here.
	FString Json;
	FString SlotRead;
	OutResult = SlotName.IsEmpty() ? ECataclysmSaveLoadResult::SlotIsEmpty
								   : ReadRecordText(SlotName, UserIndex, Json, SlotRead, OutMessage);
	if (OutResult != ECataclysmSaveLoadResult::Loaded)
	{
		return nullptr;
	}

	UCataclysmSaveRecord* Loaded = FromJson(Json, RecordClass, Outer, OutResult, OutMessage);
	if (Loaded == nullptr)
	{
		return nullptr;
	}

	// WHERE IT CAME FROM, WHICH IS NOT PART OF THE RECORD. It is not persisted,
	// so it never reaches the file; it is here so a caller writing the record back
	// does not have to be told the slot a second time. THE SLOT, NOT ITS PREVIOUS
	// COPY, when the text came from the copy: the record is written back to the slot.
	Loaded->SlotItWasReadFrom = SlotName;
	return Loaded;
}

ECataclysmSaveLoadResult FCataclysmSaveStorage::ReadRecordText(const FString& SlotName, int32 UserIndex,
															   FString& OutJson, FString& OutSlotRead,
															   FString& OutMessage, bool bLogAFallBack)
{
	using namespace CataclysmSaveStorageFiles;
	OutJson.Reset();
	OutSlotRead.Reset();
	OutMessage.Reset();

	FString SlotJson;
	FString SlotWhy;
	const ECataclysmSaveLoadResult SlotResult = ReadOneCopy(SlotName, UserIndex, SlotJson, SlotWhy);
	if (SlotResult == ECataclysmSaveLoadResult::Loaded)
	{
		OutJson = MoveTemp(SlotJson);
		OutSlotRead = SlotName;
		return SlotResult;
	}

	const bool bSlotExists = SlotResult != ECataclysmSaveLoadResult::SlotIsEmpty;
	if (!FCataclysmDurableFile::ReadsThePrevious(
			bSlotExists, /*bFileIsAJsonObject=*/false,
			UGameplayStatics::DoesSaveGameExist(WritingSlotOf(SlotName), UserIndex)))
	{
		OutMessage = SlotWhy;
		return SlotResult;
	}

	const FString Previous = PreviousSlotOf(SlotName);
	FString PreviousJson;
	FString PreviousWhy;
	const ECataclysmSaveLoadResult PreviousResult = ReadOneCopy(Previous, UserIndex, PreviousJson, PreviousWhy);
	if (PreviousResult == ECataclysmSaveLoadResult::Loaded)
	{
		if (bLogAFallBack)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("The record in slot '%s' %s, so its previous copy '%s' was read instead."),
				   *SlotName,
				   bSlotExists ? TEXT("does not hold a JSON object")
							   : TEXT("is missing beside a write that was cut off"),
				   *Previous);
		}
		OutJson = MoveTemp(PreviousJson);
		OutSlotRead = Previous;
		return PreviousResult;
	}

	// BOTH COPIES FAILED. The slot's failure, so a caller refuses what it would refuse today; and when the slot is
	// missing, the previous copy's failure rather than an empty slot, so a bad copy is never taken for a new player.
	if (!bSlotExists)
	{
		OutMessage = PreviousWhy;
		return PreviousResult;
	}
	OutMessage = PreviousResult == ECataclysmSaveLoadResult::SlotIsEmpty
		? FString::Printf(TEXT("%s, and there is no previous copy"), *SlotWhy)
		: FString::Printf(TEXT("%s, and its previous copy failed too: %s"), *SlotWhy, *PreviousWhy);
	return SlotResult;
}

FString FCataclysmSaveStorage::PreviousSlotOf(const FString& SlotName)
{
	return SlotName + FCataclysmDurableFile::PreviousSuffix;
}

FString FCataclysmSaveStorage::WritingSlotOf(const FString& SlotName)
{
	return SlotName + FCataclysmDurableFile::WritingSuffix;
}

bool FCataclysmSaveStorage::DeleteSlot(const FString& SlotName, int32 UserIndex)
{
	if (SlotName.IsEmpty())
	{
		return false;
	}
	// THE COPIES FIRST, so a delete cut short leaves the slot, which can be deleted again, rather than a copy alone.
	for (const FString& Name : {WritingSlotOf(SlotName), PreviousSlotOf(SlotName), SlotName})
	{
		if (UGameplayStatics::DoesSaveGameExist(Name, UserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(Name, UserIndex);
		}
	}
	return !UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
}

FString FCataclysmSaveStorage::FileOfSlot(const FString& SlotName)
{
#if PLATFORM_WINDOWS
	return CataclysmSaveStorageFiles::Files().FileOf(SlotName);
#else
	return FString();
#endif
}

const TCHAR* FCataclysmSaveStorage::Describe(ECataclysmSaveLoadResult Result)
{
	switch (Result)
	{
		case ECataclysmSaveLoadResult::Loaded:            return TEXT("read");
		case ECataclysmSaveLoadResult::SlotIsEmpty:       return TEXT("there is nothing in that slot");
		case ECataclysmSaveLoadResult::SlotCouldNotBeRead: return TEXT("the slot could not be read");
		case ECataclysmSaveLoadResult::NotValidJson:      return TEXT("what is in the slot is not valid JSON");
		case ECataclysmSaveLoadResult::NotARecord:        return TEXT("what is in the slot is not a JSON object");
		case ECataclysmSaveLoadResult::VersionRefusedIt:  return TEXT("its version is not this build's");
		case ECataclysmSaveLoadResult::FieldsWouldNotRead: return TEXT("its fields would not read back");
	}

	return TEXT("an unnamed result");
}
