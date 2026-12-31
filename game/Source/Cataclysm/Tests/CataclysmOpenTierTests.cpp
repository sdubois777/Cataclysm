// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Empire/CataclysmEmpireRun.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHICH TIER IS OPEN: `UCataclysmEmpireRun::OpenTier`, the one answer the empire upgrade tree's circles, the gold of
 * earlier runs and the city upgrade levels all ask. The owner's yes of 2026-12-30.
 *
 * THE RULE: the tier of the run, at most 4, for a run that opens with its tier (`bOpensWithTheTier`); 4 for a run that
 * does not, which is every run saved before the rule, so the character being played keeps everything until it finishes
 * its present tier. Every run the game begins opens with its tier, the run after a win among them; the run after a loss
 * keeps the lost run's value.
 */
namespace CataclysmOpenTierTest
{
	/** A run record's text with its `bOpensWithTheTier` line taken out: a run file as a disk held it before 2026-12-30. */
	bool WithoutTheValue(FAutomationTestBase& Test, const FString& Text, FString& OutOlder)
	{
		OutOlder = Text;
		for (const TCHAR* const Line : {TEXT("\t\"bOpensWithTheTier\": true,\r\n"), TEXT("\t\"bOpensWithTheTier\": true,\n")})
		{
			OutOlder.ReplaceInline(Line, TEXT(""));
		}
		return Test.TestTrue(TEXT("CONTROL: the text carried a bOpensWithTheTier line, or this test would prove nothing"),
							 OutOlder.Len() < Text.Len())
			&& Test.TestFalse(TEXT("CONTROL: the older shape really is missing the value"),
							  OutOlder.Contains(TEXT("bOpensWithTheTier")));
	}

	/** The record a run file's text reads as, or null with an error added. */
	UCataclysmRunSave* RecordOf(FAutomationTestBase& Test, const FString& Text)
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
		if (Read == nullptr)
		{
			Test.AddError(FString::Printf(TEXT("the run file would not load: %s -- %s"),
										  FCataclysmSaveStorage::Describe(Result), *Message));
		}
		return Read;
	}

	/** A run's record as a save writes it, as text. */
	bool WrittenAsText(FAutomationTestBase& Test, const UCataclysmEmpireRun& Run, FString& OutJson)
	{
		UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>();
		Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
		FString Why;
		FCataclysmSaveGather::RunClockFrom(Run, *Record);
		FCataclysmSaveGather::CitiesFrom(Run, *Record);
		FCataclysmSaveGather::SurgeScheduleFrom(Run, *Record);
		FCataclysmSaveGather::ProgressFrom(Run, *Record);
		FCataclysmSaveGather::IdentityFrom(Run, *Record);
		if (!Test.TestTrue(TEXT("set-up: the run is written"), FCataclysmSaveGather::DungeonsFrom(Run, *Record, Why)
																   && FCataclysmSaveStorage::ToJson(Record, OutJson, Why)))
		{
			Test.AddError(Why);
			return false;
		}
		return Test.TestTrue(TEXT("the record holds what the run holds"), Record->bOpensWithTheTier == Run.bOpensWithTheTier);
	}

	/** A run's text read again and put back into a new run, or null with an error added. */
	UCataclysmEmpireRun* PutBack(FAutomationTestBase& Test, const FString& Text)
	{
		UCataclysmRunSave* Read = RecordOf(Test, Text);
		UCataclysmEmpireRun* Loaded = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		FString Why;
		if (Read == nullptr || !Test.TestTrue(TEXT("set-up: the record is read back into a run"),
											  FCataclysmSaveApply::RunInto(*Read, *Loaded, Why)))
		{
			Test.AddError(Why);
			return nullptr;
		}
		return Loaded;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenTierIsTheRunsTierTest,
	"Cataclysm.OpenTier.ItIsTheRunsTierAndAtMostFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Tiers 1 to 8 of a run that opens with its tier answer 1, 2, 3, 4, 4, 4, 4, 4; a tier below 1 answers 1. */
bool FCataclysmOpenTierIsTheRunsTierTest::RunTest(const FString&)
{
	const int32 Expected[] = {1, 2, 3, 4, 4, 4, 4, 4};
	for (int32 Tier = 1; Tier <= 8; ++Tier)
	{
		TestEqual(FString::Printf(TEXT("a run at tier %d that opens with its tier"), Tier),
				  UCataclysmEmpireRun::OpenTierFor(Tier, /*bInOpensWithTheTier=*/true), Expected[Tier - 1]);
		TestEqual(FString::Printf(TEXT("a run at tier %d that does not open with its tier has everything open"), Tier),
				  UCataclysmEmpireRun::OpenTierFor(Tier, /*bInOpensWithTheTier=*/false),
				  UCataclysmEmpireRun::EverythingOpenTier);
	}
	TestEqual(TEXT("a tier below 1 is held at 1"), UCataclysmEmpireRun::OpenTierFor(0, true), 1);
	TestEqual(TEXT("everything is open at 4"), UCataclysmEmpireRun::EverythingOpenTier, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenTierOfABareRunTest,
	"Cataclysm.OpenTier.ARunThatDoesNotOpenWithItsTierHasEverythingOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A run built bare and begun at tier 1 does not open with its tier and answers 4, as every run did before the rule. The
 * same run told to open with its tier answers 1, and `Begin` again leaves that as it is. No run answers 1.
 */
bool FCataclysmOpenTierOfABareRunTest::RunTest(const FString&)
{
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 1230, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* InDifficultyTier */ 1);

	TestFalse(TEXT("a run built bare does not open with its tier"), Run->bOpensWithTheTier);
	TestEqual(TEXT("so everything is open in it"), Run->OpenTier(), 4);
	TestEqual(TEXT("and the helper for a run that may be none agrees"), UCataclysmEmpireRun::OpenTierOf(Run), 4);

	Run->bOpensWithTheTier = true;
	TestEqual(TEXT("told to open with its tier, a run at tier 1 has tier 1 open"), Run->OpenTier(), 1);

	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 1231, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* InDifficultyTier */ 3);
	TestTrue(TEXT("`Begin` does not touch the value"), Run->bOpensWithTheTier);
	TestEqual(TEXT("and the run begun again at tier 3 has tier 3 open"), Run->OpenTier(), 3);

	TestEqual(TEXT("no run: as a run at tier 1"), UCataclysmEmpireRun::OpenTierOf(nullptr), 1);
	TestEqual(TEXT("and the game instance's helper says the same of no world"),
			  UCataclysmGameInstance::OpenTierFor(nullptr), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenTierOfANewRunTest,
	"Cataclysm.OpenTier.ARunTheGameBeginsOpensWithItsTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Begun as the game begins one, through the game instance: a run at tier 2 opens with its tier and has tier 2 open; a
 * run at tier 6 has 4. The world that holds the instance is answered the same by `UCataclysmGameInstance::OpenTierFor`,
 * and 1 before it has a run.
 */
bool FCataclysmOpenTierOfANewRunTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);

	TestEqual(TEXT("a world whose game instance has no run: as tier 1"), UCataclysmGameInstance::OpenTierFor(World), 1);
	TestNull(TEXT("CONTROL: asking did not begin a run"), Instance->EmpireRun.Get());

	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* AtTwo =
		Instance->BeginEmpireRun(/*Seed*/ 1230, ECataclysmSurgeMode::Static, /*LethalityRung*/ 0, /*DifficultyTier*/ 2);
	if (!TestNotNull(TEXT("a run begins"), AtTwo))
	{
		return false;
	}
	TestTrue(TEXT("a run the game begins opens with its tier"), AtTwo->bOpensWithTheTier);
	TestEqual(TEXT("at tier 2, tier 2 is open"), AtTwo->OpenTier(), 2);
	TestEqual(TEXT("and the world's answer is the run's"), UCataclysmGameInstance::OpenTierFor(World), 2);

	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* AtSix =
		Instance->BeginEmpireRun(/*Seed*/ 1231, ECataclysmSurgeMode::Static, /*LethalityRung*/ 0, /*DifficultyTier*/ 6);
	TestTrue(TEXT("the next run the game begins opens with its tier too"), AtSix != nullptr && AtSix->bOpensWithTheTier);
	TestEqual(TEXT("at tier 6 everything is open"), AtSix != nullptr ? AtSix->OpenTier() : 0, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenTierOfAnOlderFileTest,
	"Cataclysm.OpenTier.ARunSavedBeforeTheRuleLoadsWithEverythingOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Run_v23.json` without its `bOpensWithTheTier` line, the shape a run file had before 2026-12-30, still loads and reads
 * false; the record's version did not move. PUT BACK INTO A RUN: that file holds two cities of the map's 25 and cannot be,
 * so a run at tier 1 is written as a save writes it. Without the line it loads with everything open. CONTROL: with it, tier
 * 1 is open.
 */
bool FCataclysmOpenTierOfAnOlderFileTest::RunTest(const FString&)
{
	using namespace CataclysmOpenTierTest;

	TestEqual(TEXT("the run record's version did not move for the value"), UCataclysmRunSave::SchemaVersionNow, 23);

	FString Text;
	FString Reason;
	FString Older;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	UCataclysmRunSave* Now = RecordOf(*this, Text);
	UCataclysmRunSave* Before = WithoutTheValue(*this, Text, Older) ? RecordOf(*this, Older) : nullptr;
	if (Now == nullptr || Before == nullptr)
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the committed file holds true"), Now->bOpensWithTheTier);
	TestFalse(TEXT("a file without the value reads false"), Before->bOpensWithTheTier);
	TestEqual(TEXT("CONTROL: nothing else was lost with it: the day still reads"), Before->Day, 118);

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 1230, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* InDifficultyTier */ 1);
	Run->bOpensWithTheTier = true;
	FString Written;
	FString WrittenOlder;
	if (!WrittenAsText(*this, *Run, Written) || !WithoutTheValue(*this, Written, WrittenOlder))
	{
		return false;
	}
	const UCataclysmEmpireRun* Loaded = PutBack(*this, WrittenOlder);
	const UCataclysmEmpireRun* LoadedNow = PutBack(*this, Written);
	if (Loaded == nullptr || LoadedNow == nullptr)
	{
		return false;
	}
	TestFalse(TEXT("the loaded run does not open with its tier"), Loaded->bOpensWithTheTier);
	TestEqual(TEXT("CONTROL: it is at tier 1"), Loaded->DifficultyTier, 1);
	TestEqual(TEXT("**so at tier 1 it still has everything open**"), Loaded->OpenTier(), 4);
	TestEqual(TEXT("CONTROL: the same record with the value has tier 1 open"), LoadedNow->OpenTier(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenTierIsSavedTest,
	"Cataclysm.OpenTier.WhetherTheRunOpensWithItsTierIsSaved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A run at tier 2 that opens with its tier is written as a save writes it and read back: the loaded run has tier 2 open.
 * CONTROL: the same run not opening with its tier loads with everything open.
 */
bool FCataclysmOpenTierIsSavedTest::RunTest(const FString&)
{
	for (const bool bOpens : {true, false})
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(/* InSeed */ 1230, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* InDifficultyTier */ 2);
		Run->bOpensWithTheTier = bOpens;

		FString Json;
		const UCataclysmEmpireRun* Loaded =
			CataclysmOpenTierTest::WrittenAsText(*this, *Run, Json) ? CataclysmOpenTierTest::PutBack(*this, Json) : nullptr;
		if (Loaded == nullptr)
		{
			return false;
		}
		TestEqual(bOpens ? TEXT("a run that opens with its tier loads with tier 2 open")
						 : TEXT("CONTROL: a run that does not loads with everything open"),
				  Loaded->OpenTier(), bOpens ? 2 : 4);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOpenTierAfterAWinAndALossTest,
	"Cataclysm.OpenTier.AWinOpensWithTheNextTierAndALossKeepsWhatWasOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character's run at tier 1 that does not open with its tier, as one loaded from a file of before the rule, has
 * everything open. LOST, its replay of tier 1 still has everything open: the character has not finished the tier. WON,
 * the next run is at tier 2 and has tier 2 open: the run entered its next tier. CONTROL: a lost run that opened with its
 * tier is followed by one that does.
 */
bool FCataclysmOpenTierAfterAWinAndALossTest::RunTest(const FString&)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: a win reads the character's draw.

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("set-up: a player state"), State))
	{
		return false;
	}

	UCataclysmEmpireRun* Old =
		Instance->BeginEmpireRun(/*Seed*/ 1230, ECataclysmSurgeMode::Static, /*LethalityRung*/ 0, /*DifficultyTier*/ 1);
	if (!TestNotNull(TEXT("set-up: a run"), Old))
	{
		return false;
	}
	Old->bOpensWithTheTier = false; // As `FCataclysmSaveApply::RunInto` leaves a run of a file from before the rule.
	TestEqual(TEXT("CONTROL: the run from before the rule has everything open at tier 1"), Old->OpenTier(), 4);

	// LOST: the same tier again.
	Old->bLost = true;
	UCataclysmEmpireRun* Replay = Instance->BeginTheRunAfterALoss(*State, /*Writer=*/nullptr, /*Arena=*/1, /*Arenas=*/3);
	if (!TestNotNull(TEXT("the run after a loss begins"), Replay))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: it is another run"), Replay != Old);
	TestEqual(TEXT("CONTROL: at the same tier"), Replay->DifficultyTier, 1);
	TestFalse(TEXT("the replay of a tier keeps what the lost run had"), Replay->bOpensWithTheTier);
	TestEqual(TEXT("so everything is still open"), Replay->OpenTier(), 4);

	// WON: the next tier.
	Replay->bWon = true;
	UCataclysmEmpireRun* Next = Instance->BeginTheRunAfterAWin(*State, /*Writer=*/nullptr);
	if (!TestNotNull(TEXT("the run after a win begins"), Next))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: one tier higher"), Next->DifficultyTier, 2);
	TestTrue(TEXT("the run that enters the next tier opens with it"), Next->bOpensWithTheTier);
	TestEqual(TEXT("so tier 2 is open and no more"), Next->OpenTier(), 2);

	// AND A LOSS AFTER THAT keeps true.
	Next->bLost = true;
	UCataclysmEmpireRun* SecondReplay =
		Instance->BeginTheRunAfterALoss(*State, /*Writer=*/nullptr, /*Arena=*/1, /*Arenas=*/3);
	TestTrue(TEXT("CONTROL: a lost run that opened with its tier is followed by one that does"),
			 SecondReplay != nullptr && SecondReplay->bOpensWithTheTier);
	TestEqual(TEXT("CONTROL: with tier 2 open"), SecondReplay != nullptr ? SecondReplay->OpenTier() : 0, 2);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
