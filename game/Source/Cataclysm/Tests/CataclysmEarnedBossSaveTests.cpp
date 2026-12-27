// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "UObject/Package.h"
#include "Tests/CataclysmTestRun.h"

/**
 * The run record keeps its Cataclysm boss dungeon, at version 4. Issue #1324
 * slice 6b, 2026-11-02.
 *
 * WHAT IS KEPT: whether it has opened, the day it opened and the floors it
 * rolled (`UCataclysmRunSave::bCataclysmDungeonOpened` and the two beside it).
 * Its depth is worked out from the roll and `BasicDungeonsCleared`, which was
 * saved already, and the dungeon itself is in `Dungeons` with a timer like any
 * other. The upgrade step to version 4 (removed 2026-11-27) wrote a boss not yet opened into a version 3 file.
 *
 * `Cataclysm.EarnedBossSave.` IS A NEW GROUP and selects these and nothing else;
 * the empire half is `Cataclysm.EarnedBoss.`, in the `CataclysmEmpire` module.
 */
namespace CataclysmEarnedBossSaveTest
{
	/** One dungeon of this kind, built by hand on the first city and cleared
	 *  through `ClearDungeon`. It draws nothing. */
	void ClearOneByHand(UCataclysmEmpireRun& Run, ECataclysmDungeonType Kind,
						ECataclysmType Sender)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId++;
		Dungeon.Type = Kind;
		Dungeon.Cataclysm = Sender;
		Dungeon.CityId = Run.Map->Cities[0].CityId;

		Run.Dungeons.Add(Dungeon);
		Run.ClearDungeon(Dungeon.DungeonId);
	}

	/** One ordinary dungeon with this sender and sub-type, built by hand and cleared through `ClearDungeon`. */
	void ClearOrdinary(UCataclysmEmpireRun& Run, ECataclysmType Sender, ECataclysmDungeonSubType SubType)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId++;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.Cataclysm = Sender;
		Dungeon.SubType = SubType;
		Dungeon.CityId = Run.Map->Cities[0].CityId;

		Run.Dungeons.Add(Dungeon);
		Run.ClearDungeon(Dungeon.DungeonId);
	}

	/**
	 * A tier 1 run that defeats three ordinary dungeons with named senders and sub-types, finishes its one Cataclysm,
	 * which opens the boss, and defeats one more. Issue #3037, slice S2. SINCE 2026-12-23 TWO CONTRIBUTIONS ARE LEFT OF
	 * THE FOUR: the first Quest dungeon takes off the one its own Cataclysm sent, and the second takes the one defeated last.
	 */
	UCataclysmEmpireRun* RunWithContributions()
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		// DEMONIC, because its Quest dungeons take off two of its ordinary dungeons below: the one cleared before them and the
		// one cleared after. Which Cataclysm a seed draws is not this test's to rely on.
		CataclysmTestRun::BeginFacing(*Run, {ECataclysmType::Demonic}, /* Seed */ 11);
		Run->AdvanceDays(4);

		ClearOrdinary(*Run, ECataclysmType::Demonic, ECataclysmDungeonSubType::Siege);
		ClearOrdinary(*Run, ECataclysmType::Death, ECataclysmDungeonSubType::Horde);
		ClearOrdinary(*Run, ECataclysmType::None, ECataclysmDungeonSubType::None);
		const ECataclysmType Only = Run->ActiveCataclysms[0];
		for (int32 Index = 0; Index < Run->QuestObjectivesToFinish(Only); ++Index)
		{
			ClearOneByHand(*Run, ECataclysmDungeonType::Quest, Only);
		}
		ClearOrdinary(*Run, ECataclysmType::Demonic, ECataclysmDungeonSubType::Elite);
		return Run;
	}

	/**
	 * The run gathered as the writer gathers it and written to JSON; `Edit` may change the text; then read back and put
	 * into a new run with `FCataclysmSaveApply::RunInto`. Null, with the reason added as an error, if any step fails.
	 */
	UCataclysmEmpireRun* WrittenAndRestored(FAutomationTestBase& Test, const UCataclysmEmpireRun& Live,
										  TFunctionRef<bool(FString&)> Edit)
	{
		UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>();
		Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
		FString Why;
		FCataclysmSaveGather::RunClockFrom(Live, *Record);
		FCataclysmSaveGather::CitiesFrom(Live, *Record);
		FCataclysmSaveGather::SurgeScheduleFrom(Live, *Record);
		FCataclysmSaveGather::ProgressFrom(Live, *Record);
		FCataclysmSaveGather::IdentityFrom(Live, *Record);
		FString Json;
		if (!FCataclysmSaveGather::DungeonsFrom(Live, *Record, Why) || !FCataclysmSaveStorage::ToJson(Record, Json, Why))
		{
			Test.AddError(FString::Printf(TEXT("set-up: the run could not be written: %s"), *Why));
			return nullptr;
		}
		if (!Edit(Json))
		{
			return nullptr;
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		const UCataclysmRunSave* Back = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			Json, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Why));
		UCataclysmEmpireRun* Restored = NewObject<UCataclysmEmpireRun>();
		if (Back == nullptr || !FCataclysmSaveApply::RunInto(*Back, *Restored, Why))
		{
			Test.AddError(FString::Printf(TEXT("set-up: the run could not be read back and restored: %s"), *Why));
			return nullptr;
		}
		return Restored;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossSaveRoundTripTest,
	"Cataclysm.EarnedBossSave.AnOpenedBossSurvivesTheRecordItsJsonAndARestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A tier 1 run defeats three ordinary dungeons, finishes its one Cataclysm, which
 * opens the boss, and defeats one more ordinary dungeon. It is gathered as the
 * writer gathers it, written to JSON, read back and put into a new run with
 * `FCataclysmSaveApply::RunInto`: the three fields, the depth, the boss on no
 * city and its timer all come back, and a quest clear on the restored run opens
 * no second boss. CONTROL: a run that never opened one comes back with none.
 * Prints "BOSS SAVED".
 */
bool FCataclysmEarnedBossSaveRoundTripTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossSaveTest;

	const auto SavedAndRestored = [this](const UCataclysmEmpireRun& Live) -> UCataclysmEmpireRun*
	{
		UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>();
		Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
		FString Why;
		FCataclysmSaveGather::RunClockFrom(Live, *Record);
		FCataclysmSaveGather::CitiesFrom(Live, *Record);
		FCataclysmSaveGather::SurgeScheduleFrom(Live, *Record);
		FCataclysmSaveGather::ProgressFrom(Live, *Record);
		FCataclysmSaveGather::IdentityFrom(Live, *Record);
		FString Json;
		if (!FCataclysmSaveGather::DungeonsFrom(Live, *Record, Why) || !FCataclysmSaveStorage::ToJson(Record, Json, Why))
		{
			AddError(FString::Printf(TEXT("set-up: the run could not be written: %s"), *Why));
			return nullptr;
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		const UCataclysmRunSave* Back = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			Json, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Why));
		UCataclysmEmpireRun* Restored = NewObject<UCataclysmEmpireRun>();
		if (Back == nullptr || !FCataclysmSaveApply::RunInto(*Back, *Restored, Why))
		{
			AddError(FString::Printf(TEXT("set-up: the run could not be read back and restored: %s"), *Why));
			return nullptr;
		}
		return Restored;
	};

	const auto Begun = []()
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(/* Seed */ 11, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* DifficultyTier */ 1);
		Run->AdvanceDays(4);
		return Run;
	};

	UCataclysmEmpireRun* Live = Begun();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		ClearOneByHand(*Live, ECataclysmDungeonType::Basic, ECataclysmType::None);
	}
	const ECataclysmType Only = Live->ActiveCataclysms[0];
	for (int32 Index = 0; Index < Live->QuestObjectivesToFinish(Only); ++Index)
	{
		ClearOneByHand(*Live, ECataclysmDungeonType::Quest, Only);
	}
	ClearOneByHand(*Live, ECataclysmDungeonType::Basic, ECataclysmType::None);

	const FCataclysmDungeon* LiveBoss = Live->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the live run opened its boss"), LiveBoss)
		|| !TestEqual(TEXT("set-up: four ordinary dungeons were defeated"), Live->BasicDungeonsCleared, 4))
	{
		return false;
	}
	const int32 BossId = LiveBoss->DungeonId;
	const int32 LiveFloors = LiveBoss->Floors;

	UCataclysmEmpireRun* Restored = SavedAndRestored(*Live);
	UCataclysmEmpireRun* Unopened = Begun();
	UCataclysmEmpireRun* RestoredUnopened = SavedAndRestored(*Unopened);
	if (!TestNotNull(TEXT("set-up: the run with a boss was restored"), Restored)
		|| !TestNotNull(TEXT("set-up: the control was restored"), RestoredUnopened))
	{
		return false;
	}

	const FCataclysmDungeon* Boss = Restored->FindDungeon(BossId);
	const FCataclysmDungeonTimer* Timer = Restored->Clock->FindTimer(BossId);

	AddInfo(FString::Printf(
		TEXT("BOSS SAVED: opened %s on day %d, rolled %d, %d now against %d live, the "
			 "dungeon %s on city %d, timer %.1f; the control opened %s"),
		Restored->bCataclysmDungeonOpened ? TEXT("yes") : TEXT("no"), Restored->CataclysmDungeonOpenedDay,
		Restored->CataclysmDungeonBaseFloors, Restored->CataclysmDungeonFloorsNow(), LiveFloors,
		Boss ? TEXT("standing") : TEXT("GONE"), Boss ? Boss->CityId : -2,
		Timer ? Timer->DaysUntilResolve : -1.0f,
		RestoredUnopened->bCataclysmDungeonOpened ? TEXT("yes") : TEXT("no")));

	TestTrue(TEXT("it comes back opened"), Restored->bCataclysmDungeonOpened);
	TestEqual(TEXT("on the day it opened"), Restored->CataclysmDungeonOpenedDay, Live->CataclysmDungeonOpenedDay);
	TestEqual(TEXT("with the floors it rolled"), Restored->CataclysmDungeonBaseFloors,
			  Live->CataclysmDungeonBaseFloors);
	TestEqual(TEXT("and as deep as it was"), Restored->CataclysmDungeonFloorsNow(), LiveFloors);
	TestTrue(TEXT("the dungeon stands with its floors"), Boss != nullptr && Boss->Floors == LiveFloors);
	TestTrue(TEXT("on no city"), Boss != nullptr && Boss->CityId == INDEX_NONE);
	TestTrue(TEXT("with its timer unchanged by the JSON"),
			 Timer != nullptr && Timer->DaysUntilResolve == UCataclysmSurgeScheduler::NeverResolveDays);

	// AND THE RESTORED RUN DOES NOT OPEN A SECOND ONE.
	const int32 StandingBefore = Restored->DungeonCount();
	ClearOneByHand(*Restored, ECataclysmDungeonType::Quest, Only);
	TestEqual(TEXT("a quest clear on the restored run opens no second boss"), Restored->DungeonCount(),
			  StandingBefore);

	TestFalse(TEXT("CONTROL: a run that never opened one comes back with none"),
			  RestoredUnopened->bCataclysmDungeonOpened);
	TestEqual(TEXT("CONTROL: and no depth"), RestoredUnopened->CataclysmDungeonFloorsNow(), 0);
	TestNull(TEXT("CONTROL: and no boss dungeon"), RestoredUnopened->FindCataclysmDungeon());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossSaveCommittedFileTest,
	"Cataclysm.EarnedBossSave.TheCommittedRunFileReadsIntoTheBossDungeonItStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Run_v23.json` reads into the three values it states, none of them a default, so
 * each is read and not re-defaulted. Prints "BOSS FILE". It read `Run_v4.json`
 * until the run record went to version 5 on 2026-11-03 (issue #1324 slice 6e),
 * `Run_v5.json` until it went to version 6 on 2026-11-17 (issue #2733 slice 3),
 * `Run_v6.json` until it went to version 7 on 2026-11-18 (issue #2742), and
 * `Run_v7.json` until it went to version 8 the same day (issue #2749, B10), and
 * `Run_v8.json` until it went to version 9 on 2026-11-19 (issue #2741 slice 3b), and
 * `Run_v9.json` until it went to version 10 the same day (issue #2725), and
 * `Run_v10.json` until it went to version 11 on 2026-11-20 (issue #2741 slice 5b),
 * `Run_v11.json` until it went to version 12 the same day (issue #2741 slice 6b);
 * `Run_v12.json` until it went to version 13 on 2026-11-21 (issue #2825),
 * `Run_v13.json` until it went to version 14 on 2026-11-22 (issue #46);
 * `Run_v14.json` until it went to version 15 the same day (issue #2741 slice 9);
 * `Run_v15.json` until it went to version 16 the same day (issue #2838);
 * `Run_v16.json` until it went to version 17 the same day (issue #2840);
 * `Run_v17.json` until it went to version 18 on 2026-11-24 (issue #2848);
 * `Run_v18.json` until it went to version 19 the same day (issue #51);
 * `Run_v19.json` until it went to version 20 on 2026-11-25 (issue #2864), `Run_v20.json`
 * until it went to version 21 the same day (issue #51 slice B4), `Run_v21.json` until it went to version 22 the same day (issue #51 slice B5), `Run_v22.json` until it went to version 23 on 2026-12-03 (issue #3071); `Run_v23.json` holds the same three values, and the older files are migration
 * inputs now.
 */
bool FCataclysmEarnedBossSaveCommittedFileTest::RunTest(const FString& Parameters)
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
		AddError(FString::Printf(TEXT("Run_v23.json would not load: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	AddInfo(FString::Printf(TEXT("BOSS FILE: version %d; opened %s on day %d, rolled %d"),
							Read->SchemaVersion, Read->bCataclysmDungeonOpened ? TEXT("yes") : TEXT("no"),
							Read->CataclysmDungeonOpenedDay, Read->CataclysmDungeonBaseFloors));

	TestEqual(TEXT("it says it is the current version"), Read->SchemaVersion,
			  UCataclysmRunSave::SchemaVersionNow); // Read from the record since issue #2741 slice 9.
	TestTrue(TEXT("the boss opened"), Read->bCataclysmDungeonOpened);
	TestEqual(TEXT("on day 109"), Read->CataclysmDungeonOpenedDay, 109);
	TestEqual(TEXT("having rolled 137 floors"), Read->CataclysmDungeonBaseFloors, 137);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossSaveNewShapeTest,
	"Cataclysm.EarnedBossSave.ANewShapeBossAndItsContributionsComeBackUnchanged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3037, slice S2. A run whose boss has its arenas and whose ordinary clears have their senders and sub-types is
 * saved, written to JSON, read back and restored: every contribution comes back with its sender and sub-type, in
 * order, and the boss with its arenas. THE CONTROL FOR `AnOldShapeBossAndNoContributionsLoadAsTheNewShape` below: the
 * same run with nothing removed keeps the senders the conversion there would replace. Prints "BOSS NEW SHAPE".
 */
bool FCataclysmEarnedBossSaveNewShapeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossSaveTest;

	UCataclysmEmpireRun* Live = RunWithContributions();
	const FCataclysmDungeon* LiveBoss = Live->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the live run opened its boss"), LiveBoss)
		|| !TestEqual(TEXT("set-up: four ordinary dungeons were defeated"), Live->BasicDungeonsCleared, 4)
		|| !TestEqual(TEXT("set-up: the Quest dungeons took two of the four contributions off"),
					  Live->ContributionsTakenByQuests, 2)
		|| !TestEqual(TEXT("set-up: so two are left"), Live->CataclysmContributions.Num(), 2)
		|| !TestTrue(TEXT("set-up: and more Quest dungeons wait for the next"),
					 Live->ContributionsOwedToQuests.FindRef(Live->ActiveCataclysms[0]) > 0)
		|| !TestTrue(TEXT("set-up: the boss has its arenas"), LiveBoss->Arenas.Num() > 0))
	{
		return false;
	}

	UCataclysmEmpireRun* Restored = WrittenAndRestored(*this, *Live, [](FString&) { return true; });
	if (Restored == nullptr)
	{
		return false;
	}
	const FCataclysmDungeon* Boss = Restored->FindDungeon(LiveBoss->DungeonId);

	AddInfo(FString::Printf(TEXT("BOSS NEW SHAPE: %d contributions back against %d live, %d arenas against %d"),
							Restored->CataclysmContributions.Num(), Live->CataclysmContributions.Num(),
							Boss ? Boss->Arenas.Num() : -1, LiveBoss->Arenas.Num()));

	TestEqual(TEXT("how many were taken off comes back"), Restored->ContributionsTakenByQuests,
			  Live->ContributionsTakenByQuests);
	TestTrue(TEXT("how many wait for the next ordinary dungeon comes back, for each Cataclysm"),
			 Restored->ContributionsOwedToQuests.OrderIndependentCompareEqual(Live->ContributionsOwedToQuests));
	if (!TestEqual(TEXT("every contribution comes back, and the one taken off does not"),
				   Restored->CataclysmContributions.Num(), Live->CataclysmContributions.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < Live->CataclysmContributions.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("contribution %d keeps its sender"), Index),
				 Restored->CataclysmContributions[Index].Sender == Live->CataclysmContributions[Index].Sender);
		TestTrue(FString::Printf(TEXT("contribution %d keeps its sub-type"), Index),
				 Restored->CataclysmContributions[Index].SubType == Live->CataclysmContributions[Index].SubType);
	}
	TestTrue(TEXT("the boss keeps its arenas"), Boss != nullptr && Boss->Arenas == LiveBoss->Arenas);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossSaveOldShapeTest,
	"Cataclysm.EarnedBossSave.AnOldShapeBossAndNoContributionsLoadAsTheNewShape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3037, slice S2, and the save rule of 2026-12-04: a field added without a version raise needs a test that a
 * file without it loads. The same run as above is written, and `CataclysmContributions`, `ContributionsTakenByQuests`,
 * `ContributionsOwedToQuests` and the boss dungeon's `Arenas` are taken out of the text, which is what a file written before slice S2 holds. It loads, and the conversion
 * in `FCataclysmSaveApply::RunInto` gives it one contribution with no sender and no sub-type for each ordinary dungeon
 * defeated, and the boss one arena per active Cataclysm in order. The boss keeps its floors, which stay until slice
 * S3. Prints "BOSS OLD SHAPE".
 */
bool FCataclysmEarnedBossSaveOldShapeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossSaveTest;

	UCataclysmEmpireRun* Live = RunWithContributions();
	const FCataclysmDungeon* LiveBoss = Live->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the live run opened its boss"), LiveBoss))
	{
		return false;
	}

	bool bRemovedBoth = false;
	const auto ToOldShape = [this, &bRemovedBoth](FString& Json) -> bool
	{
		TSharedPtr<FJsonObject> Object;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object.IsValid())
		{
			AddError(TEXT("set-up: the written run is not a JSON object"));
			return false;
		}
		const bool bHadContributions = Object->HasField(TEXT("CataclysmContributions"));
		Object->RemoveField(TEXT("CataclysmContributions"));
		const bool bHadTaken = Object->HasField(TEXT("ContributionsTakenByQuests"));
		Object->RemoveField(TEXT("ContributionsTakenByQuests"));
		const bool bHadOwed = Object->HasField(TEXT("ContributionsOwedToQuests"));
		Object->RemoveField(TEXT("ContributionsOwedToQuests"));

		bool bHadArenas = false;
		const TArray<TSharedPtr<FJsonValue>>* Dungeons = nullptr;
		if (Object->TryGetArrayField(TEXT("Dungeons"), Dungeons))
		{
			for (const TSharedPtr<FJsonValue>& Value : *Dungeons)
			{
				const TSharedPtr<FJsonObject> Dungeon = Value->AsObject();
				if (Dungeon.IsValid() && Dungeon->GetStringField(TEXT("Type")) == TEXT("Cataclysm"))
				{
					bHadArenas = Dungeon->HasField(TEXT("Arenas"));
					Dungeon->RemoveField(TEXT("Arenas"));
				}
			}
		}

		Json.Reset();
		FJsonSerializer::Serialize(Object.ToSharedRef(), TJsonWriterFactory<>::Create(&Json));
		bRemovedBoth = bHadContributions && bHadTaken && bHadOwed && bHadArenas;
		return true;
	};

	UCataclysmEmpireRun* Restored = WrittenAndRestored(*this, *Live, ToOldShape);
	// THE TEXT REALLY WAS IN THE OLD SHAPE, or the assertions below could pass for the wrong reason.
	if (!TestTrue(TEXT("set-up: the four fields were in the text and were taken out"), bRemovedBoth)
		|| !TestNotNull(TEXT("a file without the four fields still loads"), Restored))
	{
		return false;
	}
	const FCataclysmDungeon* Boss = Restored->FindDungeon(LiveBoss->DungeonId);

	FString Names;
	for (const ECataclysmType Arena : Boss != nullptr ? Boss->Arenas : TArray<ECataclysmType>())
	{
		Names += Names.IsEmpty() ? TEXT("") : TEXT(", ");
		Names += UEnum::GetValueAsString(Arena);
	}
	AddInfo(FString::Printf(TEXT("BOSS OLD SHAPE: %d contributions for %d ordinary clears; arenas %s; floors %d "
								 "against %d live"),
							Restored->CataclysmContributions.Num(), Restored->BasicDungeonsCleared, *Names,
							Boss ? Boss->Floors : -1, LiveBoss->Floors));

	if (!TestEqual(TEXT("one contribution for every ordinary dungeon defeated"), Restored->CataclysmContributions.Num(),
				   Live->BasicDungeonsCleared))
	{
		return false;
	}
	for (int32 Index = 0; Index < Restored->CataclysmContributions.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("converted contribution %d has no sender"), Index),
				 Restored->CataclysmContributions[Index].Sender == ECataclysmType::None);
		TestTrue(FString::Printf(TEXT("converted contribution %d has no sub-type"), Index),
				 Restored->CataclysmContributions[Index].SubType == ECataclysmDungeonSubType::None);
	}
	if (!TestNotNull(TEXT("the boss dungeon came back"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("the boss is given one arena per active Cataclysm, in order"),
			 Boss->Arenas == Restored->ActiveCataclysms && Boss->Arenas.Num() > 0);
	TestTrue(TEXT("which are the arenas it opened with"), Boss->Arenas == LiveBoss->Arenas);
	TestEqual(TEXT("and it keeps its floors, the depth it is worth, which the game does not walk since slice S3"), Boss->Floors, LiveBoss->Floors);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossSaveStoppedTest,
	"Cataclysm.EarnedBossSave.TheStoppedCataclysmsComeBackAndAFileWithoutThemStopsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Per-Cataclysm bosses, slice S3, 2026-12-09, and the save rule of 2026-12-04. A run facing two Cataclysms kills the
 * first one's boss; saved, written to JSON, read back and restored, it still has that Cataclysm stopped and the other
 * living. THE CONTROL: the same run with `StoppedCataclysms` taken out of the text, which is what a file written before
 * slice S3 holds, loads with none stopped. Prints "STOPPED BACK".
 */
bool FCataclysmEarnedBossSaveStoppedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossSaveTest;

	const ECataclysmType Stopped = ECataclysmType::Demonic;
	const ECataclysmType Living = ECataclysmType::Death;
	UCataclysmEmpireRun* Live = NewObject<UCataclysmEmpireRun>();
	CataclysmTestRun::BeginFacing(*Live, {Stopped, Living}, /* Seed */ 3189);
	Live->AdvanceDays(4);
	for (int32 Index = 0; Index < Live->QuestObjectivesToFinish(Stopped); ++Index)
	{
		ClearOneByHand(*Live, ECataclysmDungeonType::Quest, Stopped);
	}
	const FCataclysmDungeon* Boss = Live->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the finished Cataclysm opened its boss"), Boss))
	{
		return false;
	}
	Live->ClearDungeon(Boss->DungeonId);
	if (!TestTrue(TEXT("set-up: its boss's death stopped it"),
				  Live->StoppedCataclysms == TArray<ECataclysmType>({Stopped})))
	{
		return false;
	}

	UCataclysmEmpireRun* Restored = WrittenAndRestored(*this, *Live, [](FString&) { return true; });
	bool bRemoved = false;
	const auto WithoutThem = [this, &bRemoved](FString& Json) -> bool
	{
		TSharedPtr<FJsonObject> Object;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object.IsValid())
		{
			AddError(TEXT("set-up: the written run is not a JSON object"));
			return false;
		}
		bRemoved = Object->HasField(TEXT("StoppedCataclysms"));
		Object->RemoveField(TEXT("StoppedCataclysms"));
		Json.Reset();
		FJsonSerializer::Serialize(Object.ToSharedRef(), TJsonWriterFactory<>::Create(&Json));
		return true;
	};
	UCataclysmEmpireRun* Old = WrittenAndRestored(*this, *Live, WithoutThem);
	if (!TestNotNull(TEXT("the run comes back"), Restored)
		|| !TestTrue(TEXT("set-up: the field was in the text and was taken out"), bRemoved)
		|| !TestNotNull(TEXT("a file without it still loads"), Old))
	{
		return false;
	}

	AddInfo(FString::Printf(TEXT("STOPPED BACK: %d stopped back against %d live; %d from a file without them"),
							Restored->StoppedCataclysms.Num(), Live->StoppedCataclysms.Num(),
							Old->StoppedCataclysms.Num()));

	TestTrue(TEXT("the stopped Cataclysm comes back stopped"), Restored->StoppedCataclysms == Live->StoppedCataclysms);
	TestTrue(TEXT("and the other comes back living"),
			 Restored->LivingCataclysms() == TArray<ECataclysmType>({Living}));
	TestTrue(TEXT("CONTROL: a file without them stops none"), Old->StoppedCataclysms.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmQuestWaitSavedTest,
	"Cataclysm.SaveRecords.TheLastDayWithAQuestDungeonComesBackAndAFileWithoutItReadsZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The day the wait for a Quest dungeon is measured from survives a save, and an older file without it loads as 0. */
bool FCataclysmQuestWaitSavedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossSaveTest;

	UCataclysmEmpireRun* Live = NewObject<UCataclysmEmpireRun>();
	CataclysmTestRun::BeginFacing(*Live, {ECataclysmType::Death, ECataclysmType::Void}, /* Seed */ 3189);
	Live->AdvanceDays(4);
	Live->LastDayWithAQuestDungeon = 3;
	Live->LastDaysAway.FromDay = 1;
	Live->LastDaysAway.ToDay = 4;
	Live->LastDaysAway.QuestAfterALongWait = {ECataclysmType::Void};

	UCataclysmEmpireRun* Restored = WrittenAndRestored(*this, *Live, [](FString&) { return true; });
	bool bRemoved = false;
	UCataclysmEmpireRun* Old = WrittenAndRestored(*this, *Live, [&bRemoved](FString& Json) -> bool
	{
		TSharedPtr<FJsonObject> Object;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object.IsValid())
		{
			return false;
		}
		bRemoved = Object->HasField(TEXT("LastDayWithAQuestDungeon"));
		Object->RemoveField(TEXT("LastDayWithAQuestDungeon"));
		Json.Reset();
		FJsonSerializer::Serialize(Object.ToSharedRef(), TJsonWriterFactory<>::Create(&Json));
		return true;
	});
	if (!TestNotNull(TEXT("the run comes back"), Restored) || !TestNotNull(TEXT("and an older file loads"), Old))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the field was in the text and was taken out"), bRemoved);
	TestEqual(TEXT("the day comes back"), Restored->LastDayWithAQuestDungeon, 3);
	TestEqual(TEXT("a file without it reads 0"), Old->LastDayWithAQuestDungeon, 0);
	TestTrue(TEXT("the map still says after a load that one opened"),
			 UCataclysmEmpireMapLayout::DaysAwayLine(Restored).Contains(TEXT("a Void Quest dungeon opened")));
	FCataclysmDayReport Day;
	Day.QuestAfterALongWait.Add(71);
	TestTrue(TEXT("a day that opened one did something"), FCataclysmPlayLoopLog::DaysDidSomething({Day}));
	TestTrue(TEXT("and the log's account names it"), FCataclysmPlayLoopLog::AwayAccount(1, 2, {Day}, {}, Live)
		.Contains(TEXT("Quest dungeon 71 opened after a long wait")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossSaveWeakenedLineTest,
	"Cataclysm.EarnedBossSave.TheMapSaysAQuestClearWeakenedTheBossAndSaysItAfterALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's rule of 2026-12-23: a Quest dungeon cleared takes the strength of one ordinary dungeon off its Cataclysm's
 * boss, and the map's clear line says so, also after the load that a walk's end is. One that finds none to take says the
 * next will not count, and how many when more wait. CONTROL: an ordinary clear says nothing of it. Prints "WEAKENED LINE".
 */
bool FCataclysmEarnedBossSaveWeakenedLineTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossSaveTest;

	UCataclysmEmpireRun* Live = NewObject<UCataclysmEmpireRun>();
	CataclysmTestRun::BeginFacing(*Live, {ECataclysmType::Void, ECataclysmType::Death}, /* Seed */ 3189);
	Live->AdvanceDays(4);
	const auto LineAfter = [](UCataclysmEmpireRun& Run)
	{
		Run.NoteClear(9, TEXT("the dungeon on a city"), 4); // As the dungeon's game mode does after every clear.
		return UCataclysmEmpireMapLayout::LastClearLine(&Run);
	};
	const FString Plain = TEXT("Day 9: you cleared the dungeon on a city. The walk's 4 days ran.");

	ClearOrdinary(*Live, ECataclysmType::Void, ECataclysmDungeonSubType::Elite);
	ClearOrdinary(*Live, ECataclysmType::Death, ECataclysmDungeonSubType::Elite);
	ClearOneByHand(*Live, ECataclysmDungeonType::Quest, ECataclysmType::Void);
	const FString Weakened = LineAfter(*Live);
	UCataclysmEmpireRun* Restored = WrittenAndRestored(*this, *Live, [](FString&) { return true; });
	if (!TestNotNull(TEXT("the run comes back"), Restored))
	{
		return false;
	}
	const FString AfterALoad = UCataclysmEmpireMapLayout::LastClearLine(Restored);

	ClearOneByHand(*Live, ECataclysmDungeonType::Quest, ECataclysmType::Void);
	const FString TheNext = LineAfter(*Live);
	ClearOneByHand(*Live, ECataclysmDungeonType::Quest, ECataclysmType::Void);
	const FString TheNextTwo = LineAfter(*Live);
	UCataclysmEmpireRun* Waiting = WrittenAndRestored(*this, *Live, [](FString&) { return true; });
	const FString TheNextTwoLoaded = Waiting ? UCataclysmEmpireMapLayout::LastClearLine(Waiting) : FString();
	ClearOneByHand(*Live, ECataclysmDungeonType::Quest, ECataclysmType::Death);
	const FString Deaths = LineAfter(*Live);
	ClearOrdinary(*Live, ECataclysmType::Death, ECataclysmDungeonSubType::Elite);
	const FString Ordinary = LineAfter(*Live);

	AddInfo(FString::Printf(TEXT("WEAKENED LINE: \"%s\"; loaded \"%s\"; none held \"%s\" and \"%s\"; Death \"%s\"; ordinary \"%s\""),
							*Weakened, *AfterALoad, *TheNext, *TheNextTwo, *Deaths, *Ordinary));

	TestEqual(TEXT("the line says whose boss lost the strength of one dungeon"), Weakened,
			  Plain + TEXT(" It took the strength of one ordinary dungeon off the last boss of the Void."));
	TestEqual(TEXT("and says the same after a load"), AfterALoad, Weakened);
	TestEqual(TEXT("one that finds none to take says the next will not count"), TheNext,
			  Plain + TEXT(" The next ordinary dungeon of the Void will not strengthen its last boss."));
	TestEqual(TEXT("and a second one says two"), TheNextTwo,
			  Plain + TEXT(" The next 2 ordinary dungeons of the Void will not strengthen its last boss."));
	TestEqual(TEXT("which a load keeps"), TheNextTwoLoaded, TheNextTwo);
	TestEqual(TEXT("another Cataclysm is named by its own name"), Deaths,
			  Plain + TEXT(" It took the strength of one ordinary dungeon off the last boss of Death."));
	TestEqual(TEXT("CONTROL: an ordinary clear says nothing of it"), Ordinary, Plain);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
