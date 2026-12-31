// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Empire/CataclysmEmpireRun.h"
#include "Tests/CataclysmTestRun.h"

/**
 * THE GOLD OF EARLIER RUNS, as the run counts it. The owner's yes of 2026-12-30: "if I play on a character with my gold
 * and full empire tree... it's way too easy."
 *
 * THE RULE: a run may use, in total, 50,000 gold of earlier runs at open tier 1, 150,000 at 2, 400,000 at 3 and all of
 * it at 4. The gold that can be used is this run's own and what that limit leaves, never more than the balance. Paying
 * takes this run's gold first. Everything added to the balance while the run is played is this run's.
 *
 * THE BALANCE IS HANDED IN, as the run is handed it in the game (`UCataclysmGameInstance`'s gold functions), so these
 * need no world. `Cataclysm.EarlierGold.` in the game module's tests asks the same through a character's balance.
 */
namespace CataclysmEarlierGoldRunTest
{
	UCataclysmEmpireRun* MakeRun(int32 DifficultyTier, bool bOpensWithTheTier = true)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(/* InSeed */ 1230, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, DifficultyTier);
		Run->bOpensWithTheTier = bOpensWithTheTier;
		return Run;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarlierGoldLimitTest,
	"Cataclysm.EarlierGoldOfTheRun.TheLimitIsFiftyAHundredAndFiftyOrFourHundredThousandAndNoneFromTierFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A balance of 1,229,083 nothing of which this run earned: 50,000 of it can be used at tier 1, 150,000 at 2, 400,000 at
 * 3, and all of it from tier 4 and in a run that does not open with its tier. A balance below the limit can all be used.
 */
bool FCataclysmEarlierGoldLimitTest::RunTest(const FString&)
{
	using namespace CataclysmEarlierGoldRunTest;

	constexpr int64 Balance = 1229083;
	const int64 Expected[] = {50000, 150000, 400000, Balance, Balance, Balance, Balance, Balance};
	for (int32 Tier = 1; Tier <= 8; ++Tier)
	{
		const UCataclysmEmpireRun* Run = MakeRun(Tier);
		TestEqual(FString::Printf(TEXT("the gold of earlier runs that can be used at tier %d"), Tier),
				  Run->UsableGoldOf(Balance), Expected[Tier - 1]);
		TestEqual(FString::Printf(TEXT("a balance below every limit can all be used at tier %d"), Tier),
				  Run->UsableGoldOf(30000), static_cast<int64>(30000));
		TestEqual(FString::Printf(TEXT("CONTROL: a run at tier %d that does not open with its tier uses all of it"), Tier),
				  MakeRun(Tier, /*bOpensWithTheTier=*/false)->UsableGoldOf(Balance), Balance);
	}
	TestEqual(TEXT("the limit at open tier 1"), UCataclysmEmpireRun::EarlierGoldLimitFor(1), static_cast<int64>(50000));
	TestEqual(TEXT("at 2"), UCataclysmEmpireRun::EarlierGoldLimitFor(2), static_cast<int64>(150000));
	TestEqual(TEXT("at 3"), UCataclysmEmpireRun::EarlierGoldLimitFor(3), static_cast<int64>(400000));
	TestEqual(TEXT("and none at 4"), UCataclysmEmpireRun::EarlierGoldLimitFor(4), UCataclysmEmpireRun::AllEarlierGold);
	TestEqual(TEXT("no balance, no gold"), MakeRun(1)->UsableGoldOf(0), static_cast<int64>(0));
	TestEqual(TEXT("and a balance below nought is none"), MakeRun(1)->UsableGoldOf(-5), static_cast<int64>(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarlierGoldCountTest,
	"Cataclysm.EarlierGoldOfTheRun.TheRunsOwnGoldPaysFirstAndTheLimitIsCountedOverTheWholeRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * At tier 1, on a balance of 1,229,083 from earlier runs: 30,000 spent leaves 20,000 usable; 10,000 earned makes it
 * 30,000; 25,000 spent takes the run's 10,000 first and 15,000 of the earlier gold, leaving 5,000; a price of 25,000
 * given back leaves 30,000; and once the 50,000 is used, only what the run earns can be spent. Entering nothing new,
 * the same counts at tier 2 leave 150,000 less what was used. Prints "EARLIER GOLD".
 */
bool FCataclysmEarlierGoldCountTest::RunTest(const FString&)
{
	using namespace CataclysmEarlierGoldRunTest;

	UCataclysmEmpireRun* Run = MakeRun(1);
	int64 Balance = 1229083;
	const auto Spend = [&](int64 Gold) { Run->NoteGoldSpent(Gold, Balance); Balance -= Gold; };
	const auto Earn = [&](int64 Gold) { Run->NoteGoldEarned(Gold, Balance); Balance += Gold; };

	const int64 AtFirst = Run->UsableGoldOf(Balance);
	Spend(30000);
	const int64 AfterThirty = Run->UsableGoldOf(Balance);
	const int64 UsedAfterThirty = Run->EarlierGoldUsed;
	Earn(10000);
	const int64 AfterEarning = Run->UsableGoldOf(Balance);
	const int64 OwnAfterEarning = Run->GoldOfThisRun;
	Spend(25000);
	const int64 AfterTwentyFive = Run->UsableGoldOf(Balance);
	const int64 OwnAfterTwentyFive = Run->GoldOfThisRun;
	const int64 UsedAfterTwentyFive = Run->EarlierGoldUsed;
	Earn(25000); // A price given back is added as any gold is.
	const int64 AfterGivingBack = Run->UsableGoldOf(Balance);
	Spend(30000);
	const int64 WithTheLimitUsed = Run->UsableGoldOf(Balance);
	const int64 UsedAtTheEnd = Run->EarlierGoldUsed;
	Earn(700);
	const int64 OnlyWhatItEarns = Run->UsableGoldOf(Balance);

	// THE SAME COUNTS AT TIER 2: 150,000 in total over the run, less the 50,000 used.
	Run->DifficultyTier = 2;
	const int64 AtTierTwo = Run->UsableGoldOf(Balance);

	// ANOTHER CHARACTER OF THE ACCOUNT PAID FROM THE SAME BALANCE: this run's gold is never more than the balance.
	UCataclysmEmpireRun* Shared = MakeRun(1);
	Shared->NoteGoldEarned(80000, 0);
	const int64 SharedBefore = Shared->UsableGoldOf(80000);
	const int64 SharedAfter = Shared->UsableGoldOf(20000);
	Shared->NoteGoldSpent(20000, 20000);

	// A RUN WITH EVERYTHING OPEN, as one played before 2026-12-30 until it finishes its tier: what it pays from its
	// earlier gold is not counted, so the tier it enters next has its whole limit. What it earns is counted.
	UCataclysmEmpireRun* Before = MakeRun(2, /*bOpensWithTheTier=*/false);
	Before->NoteGoldSpent(600000, 1229083);
	Before->NoteGoldEarned(40000, 629083);
	const int64 UsedWhileAllWasOpen = Before->EarlierGoldUsed;
	const int64 OwnWhileAllWasOpen = Before->GoldOfThisRun;
	Before->bOpensWithTheTier = true;
	Before->DifficultyTier = 3;
	const int64 UsableInItsNextTier = Before->UsableGoldOf(669083);

	AddInfo(FString::Printf(TEXT("EARLIER GOLD: usable %lld; after 30,000 spent %lld (used %lld); after 10,000 earned "
								 "%lld (own %lld); after 25,000 spent %lld (own %lld, used %lld); after 25,000 given back "
								 "%lld; after 30,000 spent %lld (used %lld); after 700 earned %lld; at tier 2 %lld; balance "
								 "%lld; shared %lld then %lld, own %lld, used %lld"),
							AtFirst, AfterThirty, UsedAfterThirty, AfterEarning, OwnAfterEarning, AfterTwentyFive,
							OwnAfterTwentyFive, UsedAfterTwentyFive, AfterGivingBack, WithTheLimitUsed, UsedAtTheEnd,
							OnlyWhatItEarns, AtTierTwo, Balance, SharedBefore, SharedAfter, Shared->GoldOfThisRun,
							Shared->EarlierGoldUsed));

	TestEqual(TEXT("50,000 of the earlier gold can be used at first"), AtFirst, static_cast<int64>(50000));
	TestEqual(TEXT("30,000 spent leaves 20,000"), AfterThirty, static_cast<int64>(20000));
	TestEqual(TEXT("and counts as earlier gold used"), UsedAfterThirty, static_cast<int64>(30000));
	TestEqual(TEXT("10,000 earned can be used on top"), AfterEarning, static_cast<int64>(30000));
	TestEqual(TEXT("and is this run's"), OwnAfterEarning, static_cast<int64>(10000));
	TestEqual(TEXT("25,000 spent leaves 5,000"), AfterTwentyFive, static_cast<int64>(5000));
	TestEqual(TEXT("THE RUN'S OWN GOLD PAID FIRST: none of it is left"), OwnAfterTwentyFive, static_cast<int64>(0));
	TestEqual(TEXT("and only the other 15,000 counts against the limit"), UsedAfterTwentyFive, static_cast<int64>(45000));
	TestEqual(TEXT("a price given back leaves what could be used before it was paid"), AfterGivingBack,
			  static_cast<int64>(30000));
	TestEqual(TEXT("with the 50,000 used, nothing of the earlier gold is left to use"), WithTheLimitUsed,
			  static_cast<int64>(0));
	TestEqual(TEXT("the limit was reached and not passed"), UsedAtTheEnd, static_cast<int64>(50000));
	TestEqual(TEXT("and only what the run earns can be spent"), OnlyWhatItEarns, static_cast<int64>(700));
	TestEqual(TEXT("at tier 2 the limit is 150,000 over the run, less the 50,000 used, and the 700"), AtTierTwo,
			  static_cast<int64>(100700));
	TestEqual(TEXT("CONTROL: the balance is what was earned less what was spent"), Balance,
			  static_cast<int64>(1229083 - 30000 + 10000 - 25000 + 25000 - 30000 + 700));
	TestEqual(TEXT("a run's own 80,000 can all be used"), SharedBefore, static_cast<int64>(80000));
	TestEqual(TEXT("and when the balance holds 20,000, no more than that"), SharedAfter, static_cast<int64>(20000));
	TestEqual(TEXT("paying it uses none of the earlier gold"), Shared->EarlierGoldUsed, static_cast<int64>(0));
	TestEqual(TEXT("and leaves none of this run's"), Shared->GoldOfThisRun, static_cast<int64>(0));
	TestEqual(TEXT("a run with everything open does not count the earlier gold it pays"), UsedWhileAllWasOpen,
			  static_cast<int64>(0));
	TestEqual(TEXT("but counts what it earns as its own"), OwnWhileAllWasOpen, static_cast<int64>(40000));
	TestEqual(TEXT("so in tier 3 it can use its 40,000 and the whole 400,000"), UsableInItsNextTier,
			  static_cast<int64>(440000));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
