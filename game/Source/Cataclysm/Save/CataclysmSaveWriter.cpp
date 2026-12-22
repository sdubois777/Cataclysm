// Copyright Stephen Dubois. All Rights Reserved.

#include "Save/CataclysmSaveWriter.h"

#include "Dungeon/CataclysmDungeonGameMode.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/World.h"
#include "Player/CataclysmGameInstance.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"

namespace
{
	/**
	 * What a run record holds of the character's place, in words, for the line each write logs. Issue #2858: a resume
	 * inside a dungeon put the character at the floor's entrance, and the log could not say whether the save had held
	 * the entrance or the load had moved it. NAMED FOR THIS FILE, because two files' anonymous helpers of one name
	 * collide in a unity build.
	 */
	FString SaveWriterPlaceWritten(const FCataclysmSavedFloor& Floor, const FGuid& CharacterId)
	{
		const FCataclysmSavedCharacterPlacement* Placement = Floor.Characters.FindByPredicate(
			[&CharacterId](const FCataclysmSavedCharacterPlacement& Each) { return Each.CharacterId == CharacterId; });
		if (!Placement)
		{
			return TEXT("no place for the character, which is dead or not in the world");
		}
		if (!Floor.IsOccupied())
		{
			return TEXT("no floor, so a load puts back the character's health and potions and not its place");
		}
		return FString::Printf(TEXT("the character at X=%.0f Y=%.0f Z=%.0f facing %.0f on floor %d of '%s'%s, with %d "
									"creature(s) standing"),
							   Placement->Location.X, Placement->Location.Y, Placement->Location.Z, Placement->Yaw,
							   Floor.Floor, *Floor.Dungeon.ToString(),
							   Floor.bOnTheDarkFloor ? TEXT(" (the dark floor)") : TEXT(""), Floor.Creatures.Num());
	}
}

UCataclysmSaveWriter* UCataclysmSaveWriter::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmSaveWriter>() : nullptr;
}

void UCataclysmSaveWriter::NoteTriggerIn(const UWorld* World,
										 ECataclysmSaveTrigger Trigger)
{
	// NULL IS THE ORDINARY CASE AT A CALL SITE. An enemy dying in a world built
	// by a test that does not care about saving has no writer, and neither does
	// an actor being torn down as a level unloads. Every call site is one line
	// because of this check.
	if (UCataclysmSaveWriter* Writer = In(World))
	{
		Writer->NoteTrigger(Trigger);
	}
}

void UCataclysmSaveWriter::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SecondsSinceClockWrite = 0.0f;
}

void UCataclysmSaveWriter::Deinitialize()
{
	LastRun = nullptr;
	LastCharacter = nullptr;
	Super::Deinitialize();
}

TStatId UCataclysmSaveWriter::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCataclysmSaveWriter, STATGROUP_Tickables);
}

void UCataclysmSaveWriter::BeginRun(const FGuid& InRunId, const FGuid& InCharacterId,
									FName InDungeon, int32 InFloor, bool bInOnTheDarkFloor,
									int32 InDarkFloorFellFrom)
{
	RunId = InRunId;
	CharacterId = InCharacterId;
	Dungeon = InDungeon;
	Floor = InFloor;

	// A RUN BEGINS ON NO DARK FLOOR, unless a load says it was saved on one. Issues #1820, #41 and #753.
	bOnTheDarkFloor = bInOnTheDarkFloor;
	DarkFloorFellFrom = bInOnTheDarkFloor ? InDarkFloorFellFrom : 0;

	// THE CLOCK STARTS FROM THE BEGINNING OF THE RUN rather than from whenever
	// the subsystem was made, so the first write is one interval into play and
	// not one interval after the level loaded.
	SecondsSinceClockWrite = 0.0f;
	LastHealthFraction = 1.0f;

	// A RUN BEGUN WRITES AGAIN, whatever an earlier hand-over stopped. Issue #2733 slice 3.
	bHandedOver = false;

	UE_LOG(LogCataclysm, Log,
		TEXT("The save writer is writing run %s and character %s."),
		*RunId.ToString(EGuidFormats::Digits),
		*CharacterId.ToString(EGuidFormats::Digits));
}

void UCataclysmSaveWriter::AdoptLoaded(UCataclysmRunSave* Run, UCataclysmCharacterSave* Character)
{
	LastRun = Run;
	LastCharacter = Character;
}

void UCataclysmSaveWriter::SetFloor(FName InDungeon, int32 InFloor, bool bInOnTheDarkFloor,
									int32 InDarkFloorFellFrom)
{
	// NOTHING TO WRITE WHEN NOTHING DIFFERS. The dungeon and the floor number, as before; and whether the floor is
	// the dark floor a fall leads to, with the floor fallen from. The dark floor carries the number of the floor
	// its stairs lead to, so the second pair is the only thing that differs when the player leaves it by its
	// stairs. A caller that passes neither holds and passes "not the dark floor", and the second test is true.
	const bool bSameFloor = Dungeon == InDungeon && Floor == InFloor;
	const bool bSameDarkFloor = bOnTheDarkFloor == bInOnTheDarkFloor && DarkFloorFellFrom == InDarkFloorFellFrom;
	if (bSameFloor && bSameDarkFloor)
	{
		return;
	}

	Dungeon = InDungeon;
	Floor = InFloor;
	bOnTheDarkFloor = bInOnTheDarkFloor;
	DarkFloorFellFrom = InDarkFloorFellFrom;
	++FloorChangesNotedCount;

	NoteTrigger(ECataclysmSaveTrigger::ChangedFloor);
}

FGuid UCataclysmSaveWriter::HandOver(bool bWithItsFloor)
{
	if (!IsWriting())
	{
		return FGuid();
	}

	// NO FLOOR, SET HERE RATHER THAN THROUGH `SetFloor`, which would raise `ChangedFloor` and write a record this
	// replaces in the same frame. Kept to put back if a write fails, so the writer goes on as it was.
	const FName WasDungeon = Dungeon;
	const int32 WasFloor = Floor;
	const bool bWasOnTheDarkFloor = bOnTheDarkFloor;
	const int32 WasFellFrom = DarkFloorFellFrom;
	if (!bWithItsFloor)
	{
		Dungeon = NAME_None;
		Floor = 0;
		bOnTheDarkFloor = false;
		DarkFloorFellFrom = 0;
	}

	// BOTH RECORDS, EACH ASKED WHETHER IT WAS WRITTEN, which `NoteTrigger`'s one answer cannot say: the trip needs
	// both. `LeavingTheLevel` writes both, before this returns (`UCataclysmSaveTriggers`).
	LastTriggerSeen = ECataclysmSaveTrigger::LeavingTheLevel;
	const bool bRunWritten = WriteTheRunRecord(ECataclysmSaveTrigger::LeavingTheLevel);
	const bool bCharacterWritten = WriteTheCharacterRecord(ECataclysmSaveTrigger::LeavingTheLevel);
	if (!bRunWritten || !bCharacterWritten)
	{
		Dungeon = WasDungeon;
		Floor = WasFloor;
		bOnTheDarkFloor = bWasOnTheDarkFloor;
		DarkFloorFellFrom = WasFellFrom;
		UE_LOG(LogCataclysm, Error,
			   TEXT("The character could not be handed over to another level: the %s record was not written. It stays "
					"in this level, and the writer goes on writing."),
			   !bRunWritten ? TEXT("run") : TEXT("character"));
		return FGuid();
	}

	// AND NOTHING MORE FROM THIS LEVEL.
	const FGuid Leaving = CharacterId;
	UE_LOG(LogCataclysm, Log,
		   TEXT("The save writer handed character %s and run %s over to the level that loads them next, and writes nothing "
				"more here."),
		   *CharacterId.ToString(EGuidFormats::Digits), *RunId.ToString(EGuidFormats::Digits));
	RunId.Invalidate();
	CharacterId.Invalidate();
	bHandedOver = true;
	return Leaving;
}

bool UCataclysmSaveWriter::FloorRecordNow(FCataclysmSavedFloor& OutFloor) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// NO FLOOR, NOTHING ON ONE: the capital, or the hand-over before a level change. Only the characters'
	// placements, which carry their health and potions; see `FCataclysmSaveGather::PlacementsFrom`. Issue #2733
	// slice 3. Without it a hand-over from a dungeon would write the floor it leaves, creatures and drops, into a
	// record that names no floor.
	if (Floor <= 0)
	{
		OutFloor = FCataclysmSavedFloor();
		OutFloor.Dungeon = Dungeon;
		OutFloor.Floor = Floor;
		FCataclysmSaveGather::PlacementsFrom(*World, CharacterId, OutFloor.Characters);
		return true;
	}

	OutFloor = FCataclysmSaveGather::FloorFrom(*World, Dungeon, Floor, CharacterId);

	// AND WHETHER IT IS THE DARK FLOOR, WHICH THE WORLD CANNOT SAY AND THE FLOOR NUMBER CANNOT EITHER. The game
	// mode told `SetFloor`; see `FCataclysmSavedFloor::bOnTheDarkFloor`.
	OutFloor.bOnTheDarkFloor = bOnTheDarkFloor;
	OutFloor.DarkFloorFellFrom = DarkFloorFellFrom;
	return true;
}

FString UCataclysmSaveWriter::RunSlotName() const
{
	return UCataclysmSavePartition::RunSlotName(RunId);
}

FString UCataclysmSaveWriter::CharacterSlotName() const
{
	return UCataclysmSavePartition::CharacterSlotName(CharacterId);
}

bool UCataclysmSaveWriter::NoteTrigger(ECataclysmSaveTrigger Trigger)
{
	LastTriggerSeen = Trigger;

	if (!IsWriting())
	{
		// NOTHING HAS SAID WHICH RUN THIS IS, so there is no slot. Counted
		// rather than logged, because in the sandbox this would be every kill.
		++NowhereToWriteCount;
		return false;
	}

	bool bStartedAnything = false;

	if (UCataclysmSaveTriggers::WritesTheRunRecord(Trigger))
	{
		bStartedAnything |= WriteTheRunRecord(Trigger);
	}

	if (UCataclysmSaveTriggers::WritesTheCharacterRecord(Trigger))
	{
		bStartedAnything |= WriteTheCharacterRecord(Trigger);
	}

	// THE ACCOUNT RECORD, ONLY WHEN IT CHANGED. `UCataclysmSaveTriggers::WritesTheAccountRecord` answers true for
	// exactly one trigger, and since issue #52 a defeated dungeon raises it after banking its empire upgrade points
	// (`ACataclysmDungeonGameMode::ClearEmpireDungeon`). This said nothing raised it until then.
	if (UCataclysmSaveTriggers::WritesTheAccountRecord(Trigger))
	{
		bStartedAnything |= WriteTheAccountRecord(Trigger);
	}

	// AND THE CLOCK IS RESET BY ANY WRITE, not only by its own. A run record
	// written because a creature died is as current as one written by the
	// clock, so restarting the interval is what stops the two writing twice in
	// quick succession for the same state.
	if (bStartedAnything)
	{
		SecondsSinceClockWrite = 0.0f;
	}

	return bStartedAnything;
}

bool UCataclysmSaveWriter::WriteTheRunRecord(ECataclysmSaveTrigger Trigger)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// ONCE A FRAME, UNLESS IT IS A DEATH. Four creatures killed by one blow
	// raise four triggers in one frame, and the first three writes would each
	// be replaced by the next before reaching the disk. The state the last one
	// writes is the state all four would have written, because the gather runs
	// after all of them have died.
	// A DEATH, AND THE PROCESSING OF ONE, ARE WRITTEN WHATEVER ELSE WROTE IN THE SAME FRAME. The processing write
	// exists to replace the record of an unpaid death with the paid one, and leaving the dungeon on the way can raise
	// another trigger in that frame; skipping it would leave the unpaid death on disk. Issue #753, the start-up step.
	// SO ARE A WON RUN (#1324 slice 6e) AND A NEW CHARACTER (#2733): each gathers a run that an earlier write in the
	// same frame could not see -- the gather runs at each write, not at the end of the frame, so "the state the last
	// one writes" holds only for triggers that change nothing the run record reads. See
	// `UCataclysmSaveTriggers::WritesEvenIfTheRunWasWrittenThisFrame`.
	const bool bWritesWhateverElseWroteThisFrame =
		UCataclysmSaveTriggers::WritesEvenIfTheRunWasWrittenThisFrame(Trigger);
	if (!bWritesWhateverElseWroteThisFrame && LastRunWriteFrame == GFrameCounter && StartedCount > 0)
	{
		return false;
	}
	LastRunWriteFrame = GFrameCounter;

	// NAMED IN A CSV CAPTURE: the gather runs on the game thread, inside whatever raised the trigger. The copy and the
	// text have timers of their own in CataclysmSaveStorage.cpp, and an asynchronous write builds its text in its task.
	CSV_SCOPED_TIMING_STAT_EXCLUSIVE(RunRecordWrite);

	if (!LastRun)
	{
		LastRun = NewObject<UCataclysmRunSave>(this);
	}

	LastRun->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
	LastRun->RunId = RunId;
	LastRun->Characters = { CharacterId };
	FloorRecordNow(LastRun->Floor);

	// AND WHAT THE DUNGEON BEING WALKED HAS BUILT UP, or nothing while none is. Issue #753, Group 1.
	const ACataclysmDungeonGameMode* Walking = ACataclysmDungeonGameMode::InWorld(const_cast<UWorld*>(World));
	LastRun->Walk = Walking && Walking->EmpireDungeonId != INDEX_NONE ? Walking->WalkStateNow() : FCataclysmSavedWalk();

	// AND THIS RUN'S KILLS, off the character playing it. Issue #1833.
	if (const ACataclysmPlayerCharacter* Playing = FCataclysmSaveGather::CharacterIn(*World))
	{
		FCataclysmSaveGather::RunKillsFrom(*Playing, *LastRun);
	}

	// AND THE EMPIRE'S CLOCK, WHEN THERE IS A RUN TO READ IT FROM. Both halves:
	// the whole days and the time spent that has not yet added up to one. A save
	// that kept only the first loses up to just under a day of empire progress
	// every time it is written, which became possible when a dungeon's walk time
	// was separated from its floor count. Issue #1299.
	//
	// THIS COMMENT USED TO SAY THE DAY WAS NOT SET, BECAUSE THE EMPIRE MODULE
	// WAS "a build file with nothing in it". That was true when it was written
	// and stopped being true when `UCataclysmDayClock` landed. The source it
	// said did not exist is `UCataclysmEmpireRun::Day`.
	//
	// NOT STARTING A RUN TO SAVE ONE. `EmpireRunFor` is asked not to begin a
	// campaign, so a save written while nobody is playing one leaves these
	// fields alone rather than writing a zero over what the record already held.
	// That was the one good half of the old behaviour and it is kept.
	if (const UCataclysmEmpireRun* Run =
			UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false))
	{
		FCataclysmSaveGather::RunClockFrom(*Run, *LastRun);

		// AND THE 25 CITIES: what each has left, what it has bought, and whether
		// it still stands. Only the mutable half of each one is written; see
		// `FCataclysmCity`. Issue #1307.
		//
		FCataclysmSaveGather::CitiesFrom(*Run, *LastRun);

		// AND WHEN THE NEXT WAVE IS DUE, WITH WHERE THE RUN'S CHANCE HAD GOT TO.
		// Without the second of those a restored run would put the same board
		// back and then roll a DIFFERENT future onto it. See
		// `UCataclysmRunSave::RandomStreamSeed`.
		FCataclysmSaveGather::SurgeScheduleFrom(*Run, *LastRun);

		// AND WHAT THE PLAYER HAS ACHIEVED: quest objectives, dungeons cleared and
		// detonated, the next dungeon number, and the empire screen's last lines.
		// Issue #1374.
		FCataclysmSaveGather::ProgressFrom(*Run, *LastRun);

		// AND WHAT THE RUN IS: its tier and the Cataclysms it faces. Issue #1471.
		FCataclysmSaveGather::IdentityFrom(*Run, *LastRun);

		// AND THE DUNGEONS STANDING ON THOSE CITIES, WITH THEIR TIMERS. This one
		// can refuse: it writes neither list unless the two agree, so a file can
		// never hold a dungeon with no timer or a timer with no dungeon.
		//
		// A REFUSAL IS LOGGED AND THE SAVE STILL HAPPENS. The rest of the record
		// is sound and worth keeping; dropping the whole write would cost the
		// player their floor and their character to protect a pair that was
		// already wrong. The log names the run so the fault can be found.
		FString Disagreement;
		if (!FCataclysmSaveGather::DungeonsFrom(*Run, *LastRun, Disagreement))
		{
			UE_LOG(LogCataclysm, Warning,
				   TEXT("The empire's dungeons were not saved: %s. Everything "
						"else in run %s was written."),
				   *Disagreement, *RunId.ToString(EGuidFormats::Digits));
		}
	}

	// AND WHAT IT HOLDS OF THE CHARACTER'S PLACE, AND WHY IT WAS WRITTEN: the clock, a floor change, the hand-over or
	// another trigger. Issue #2858. EVERY RUN RECORD WRITE, at most one a frame by the rule above, because the last one
	// before a quit is the one a resume reads, whatever raised it.
	const bool bStarted = Write(LastRun, RunSlotName(), Trigger);
	UE_LOG(LogCataclysm, Log, TEXT("The run record %s for %s: %s."),
		   bStarted ? TEXT("was written") : TEXT("could NOT be written"), UCataclysmSaveTriggers::NameOf(Trigger),
		   *SaveWriterPlaceWritten(LastRun->Floor, CharacterId));
	return bStarted;
}

bool UCataclysmSaveWriter::WriteTheCharacterRecord(ECataclysmSaveTrigger Trigger)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const ACataclysmPlayerCharacter* Character = FCataclysmSaveGather::CharacterIn(*World);
	if (!Character)
	{
		return false;
	}

	if (!LastCharacter)
	{
		LastCharacter = NewObject<UCataclysmCharacterSave>(this);
	}

	LastCharacter->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	LastCharacter->CharacterId = CharacterId;

	// AND THE RUN IT IS IN, which is how a load finds the run's slot. Issue #753, the start-up step.
	LastCharacter->CurrentRunId = RunId;

	// AND WHEN, which orders the character select screen's list. Select-screen step 2.
	LastCharacter->LastWrittenUtc = FDateTime::UtcNow().ToIso8601(); // A save's: when it was written.

	if (!FCataclysmSaveGather::CharacterFrom(*Character, *LastCharacter))
	{
		return false;
	}

	return Write(LastCharacter, CharacterSlotName(), Trigger);
}

bool UCataclysmSaveWriter::WriteTheAccountRecord(ECataclysmSaveTrigger Trigger)
{
	UCataclysmGameInstance* Instance = UCataclysmGameInstance::In(GetWorld());
	const UCataclysmAccountSave* Account = Instance != nullptr ? Instance->HeldAccount.Get() : nullptr;
	if (Account == nullptr)
	{
		return false;
	}

	// THE SLOT OF THE PARTITION THE RECORD NAMES, which is the one it was read from or made for
	// (`UCataclysmGameInstance::AccountFor`). An account record is never a Solo Self-Found character's.
	FCataclysmCharacterPartition Partition;
	Partition.Lethality = Account->Lethality;
	Partition.Population = Account->Population;
	Partition.bSoloSelfFound = false;
	return Write(Account, UCataclysmGameInstance::AccountSlotFor(Partition), Trigger);
}

bool UCataclysmSaveWriter::Write(const UCataclysmSaveRecord* Record,
								 const FString& SlotName,
								 ECataclysmSaveTrigger Trigger)
{
	if (!Record || SlotName.IsEmpty())
	{
		return false;
	}

	FString Error;

	if (UCataclysmSaveTriggers::MustBeWrittenBeforeTheFrameEnds(Trigger))
	{
		// THE ONE RULE THAT CANNOT BE RELAXED. Section 6: a death is written "in
		// the same frame the health reaches zero, through the synchronous write,
		// before the death is otherwise processed". An asynchronous write here
		// would finish a moment later, and that moment is exactly the window a
		// player closing the game would use -- which is the escape this whole
		// feature exists to close.
		const bool bWritten =
			FCataclysmSaveStorage::WriteToSlot(Record, SlotName, UserIndex, Error);

		++StartedCount;
		++SynchronousCount;

		if (!bWritten)
		{
			UE_LOG(LogCataclysm, Error,
				TEXT("A %s record could not be written to '%s' for %s: %s"),
				*Record->RecordType().ToString(), *SlotName,
				UCataclysmSaveTriggers::NameOf(Trigger), *Error);
		}

		return bWritten;
	}

	const bool bStarted = FCataclysmSaveStorage::WriteToSlotAsync(
		Record, SlotName, UserIndex,
		[Type = Record->RecordType(), SlotName, Trigger](bool bSucceeded)
		{
			if (!bSucceeded)
			{
				UE_LOG(LogCataclysm, Error,
					TEXT("A %s record was handed to the save system for '%s' after "
						 "%s and the write failed."),
					*Type.ToString(), *SlotName,
					UCataclysmSaveTriggers::NameOf(Trigger));
			}
		},
		Error);

	if (bStarted)
	{
		++StartedCount;
	}
	else
	{
		UE_LOG(LogCataclysm, Error,
			TEXT("A %s record could not be handed to the save system for '%s' "
				 "after %s: %s"),
			*Record->RecordType().ToString(), *SlotName,
			UCataclysmSaveTriggers::NameOf(Trigger), *Error);
	}

	return bStarted;
}

void UCataclysmSaveWriter::CheckHealth()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const ACataclysmPlayerCharacter* Character = FCataclysmSaveGather::CharacterIn(*World);
	if (!Character)
	{
		return;
	}

	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Character);
	if (!AbilitySystem)
	{
		return;
	}

	const float Health = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float MaxHealth = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute());

	if (MaxHealth <= 0.0f)
	{
		// THE ATTRIBUTES HAVE NOT ARRIVED YET. A character on the frame it
		// spawns has no maximum health, and treating that as zero health would
		// fire the threshold on the first tick of every session.
		return;
	}

	const float Now = UCataclysmSaveTriggers::HealthFraction(Health, MaxHealth);
	const bool bCrossed = UCataclysmSaveTriggers::HealthCrossedTheThreshold(
		LastHealthFraction, Now,
		UCataclysmSaveTriggers::HealthFractionThatForcesAWrite);

	LastHealthFraction = Now;

	if (bCrossed)
	{
		NoteTrigger(ECataclysmSaveTrigger::HealthCrossedThreshold);
	}
}

void UCataclysmSaveWriter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsWriting())
	{
		return;
	}

	// HEALTH IS SAMPLED ONCE A FRAME RATHER THAN CHECKED INSIDE THE DAMAGE
	// CALCULATION, and that is a deliberate choice rather than the easy one.
	// Section 6 calls health falling through a threshold an event that writes
	// "immediately"; a check here is at most one frame later than the blow that
	// caused it, and it keeps the save system out of the hot path that every
	// hit in the game runs through. The alternative -- a call from
	// `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` -- would put a
	// map lookup and a branch on every point of damage dealt by anything.
	CheckHealth();

	SecondsSinceClockWrite += DeltaTime;

	if (UCataclysmSaveTriggers::ClockHasElapsed(
			SecondsSinceClockWrite,
			UCataclysmSaveTriggers::SecondsBetweenClockWrites))
	{
		// NoteTrigger RESETS THE CLOCK WHEN IT WRITES. It is reset here as well
		// for the case where the write did not start -- no character in the
		// world, for instance -- so a failing clock write does not retry on
		// every frame from then on.
		SecondsSinceClockWrite = 0.0f;
		NoteTrigger(ECataclysmSaveTrigger::Clock);
	}
}
