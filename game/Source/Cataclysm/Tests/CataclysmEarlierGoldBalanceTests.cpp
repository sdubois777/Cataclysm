// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * THE GOLD OF EARLIER RUNS, through the balance of the character playing. The owner's yes of 2026-12-30: "if I play on
 * a character with my gold and full empire tree... it's way too easy."
 *
 * `UCataclysmGameInstance::GoldHeldBy` answers the gold that can be used: this run's own, and of the gold of earlier
 * runs 50,000 in total at open tier 1, 150,000 at 2, 400,000 at 3, all of it at 4. `SpendGoldFor` pays no more than
 * that, this run's gold first; whatever is added is this run's. A win and a loss hand both counts to the next run, so
 * "this run" is the character's whole climb. The run's own arithmetic is `Cataclysm.EarlierGoldOfTheRun.` in the empire
 * module's tests. THE FIRST TWO TESTS RUN ON BOTH BALANCES, an account's and a Solo Self-Found character's own.
 *
 * `Cataclysm.EarlierGold.` IS A NEW GROUP and selects these and nothing else.
 */
namespace CataclysmEarlierGoldTest
{
	constexpr int64 FromEarlierRuns = 1229083;

	/** A world with a possessed player of one balance kind, and a run on the game instance that opens with its tier. */
	struct FEarlierGoldScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		FCataclysmCharacterPartition Partition;

		bool IsUsable() const
		{
			return World && Instance && State && Run && (Partition.bSoloSelfFound || Instance->AccountFor(Partition) != nullptr);
		}
		/** The whole balance, the gold not open included, read where it is kept and not through the functions tested. */
		int64 Whole() const
		{
			return Partition.bSoloSelfFound ? State->GetOwnGold() : Instance->AccountFor(Partition)->Gold;
		}
		int64 Usable() const
		{
			int64 Gold = 0;
			return UCataclysmGameInstance::GoldHeldBy(World, Gold) ? Gold : -1;
		}
		int64 Closed() const
		{
			int64 Gold = 0;
			return UCataclysmGameInstance::GoldClosedBy(World, Gold) ? Gold : -1;
		}
		void Destroy() const
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
	};

	/** The scene at a difficulty tier, holding `Gold` that no run of its own earned: gold of earlier runs. */
	FEarlierGoldScene MakeScene(bool bSoloSelfFound, int32 DifficultyTier, int64 Gold = FromEarlierRuns)
	{
		FEarlierGoldScene Out;
		Out.Partition.Lethality = ECataclysmLethality::Standard;
		Out.Partition.Population = ECataclysmPopulation::Offline;
		Out.Partition.bSoloSelfFound = bSoloSelfFound;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Character);
			Out.State->SetIdentity(TEXT("Heir"), Out.Partition);
			Out.State->SetOwnGold(bSoloSelfFound ? Gold : 0);
			Out.State->SetOwnGoldOwed(0, 0);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 1230, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, DifficultyTier);
		Out.Run->bOpensWithTheTier = true; // As every run the game begins; a run built bare has everything open.
		Out.Instance->EmpireRun = Out.Run;
		if (!bSoloSelfFound)
		{
			if (UCataclysmAccountSave* Account = Out.Instance->AccountFor(Out.Partition))
			{
				Account->Gold = Gold;
				Account->GoldOwed = 0;
				Account->GoldOwedEachDay = 0;
			}
		}
		return Out;
	}

	const TCHAR* KindName(bool bSoloSelfFound)
	{
		return bSoloSelfFound ? TEXT("Solo Self-Found") : TEXT("account");
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarlierGoldUsableTest,
	"Cataclysm.EarlierGold.OnlySoMuchOfItCanBeUsedAndTheScreensSayHowMuchIsClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character at tier 1 whose balance holds 1,229,083 from earlier runs: the gold held is 50,000, the screens show
 * "50,000 gold" and under it "1,179,083 more from earlier runs opens in higher tiers.". A price of 60,000 is refused and
 * takes nothing; 30,000 is paid and leaves 20,000 usable. 10,000 earned makes it 30,000. At tier 2 the same counts leave
 * 130,000, at tier 4 the whole balance and no extra line. CONTROLS: a run that does not open with its tier, and a world
 * whose game instance has no run, can use all of it. Prints "EARLIER GOLD HELD" for each balance.
 */
bool FCataclysmEarlierGoldUsableTest::RunTest(const FString&)
{
	using namespace CataclysmEarlierGoldTest;

	for (const bool bSolo : { false, true })
	{
		FEarlierGoldScene Scene = MakeScene(bSolo, /*DifficultyTier=*/1);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
		{
			return false;
		}
		const FString Kind = FString::Printf(TEXT("%s: "), KindName(bSolo));

		const int64 UsableAtFirst = Scene.Usable();
		const int64 ClosedAtFirst = Scene.Closed();
		const FString BalanceText = UCataclysmGameInstance::GoldBalanceText(Scene.World);
		const FString ClosedText = UCataclysmGameInstance::GoldClosedText(Scene.World);
		const FString TwoLines = UCataclysmGameInstance::WithTheGoldClosedLine(Scene.World, BalanceText);
		const FString CityLine = UCataclysmCityScreenLayout::SlotsAndGoldTextFor(Scene.World, Scene.Run, /*CityId=*/0);

		bool bFromTheCharacter = false;
		const bool bTooDear = UCataclysmGameInstance::SpendGoldFor(Scene.World, 60000, bFromTheCharacter);
		const int64 WholeAfterTooDear = Scene.Whole();
		const bool bPaid = UCataclysmGameInstance::SpendGoldFor(Scene.World, 30000, bFromTheCharacter);
		const int64 WholeAfterPaying = Scene.Whole();
		const int64 UsableAfterPaying = Scene.Usable();

		bool bIntoTheCharacter = false;
		int64 Earned = 0;
		const bool bEarned = UCataclysmGameInstance::EarnGoldFor(Scene.World, 10000, bIntoTheCharacter, Earned);
		const int64 UsableAfterEarning = Scene.Usable();
		const bool bPaidAgain = UCataclysmGameInstance::SpendGoldFor(Scene.World, 25000, bFromTheCharacter);
		const int64 UsableAfterPayingAgain = Scene.Usable();
		const int64 OwnAfterPayingAgain = Scene.Run->GoldOfThisRun;
		const int64 UsedAfterPayingAgain = Scene.Run->EarlierGoldUsed;
		const bool bGivenBack = UCataclysmGameInstance::AddGoldFor(Scene.World, 25000, bIntoTheCharacter);
		const int64 UsableAfterGivingBack = Scene.Usable();

		Scene.Run->DifficultyTier = 2;
		const int64 UsableAtTwo = Scene.Usable();
		Scene.Run->DifficultyTier = 4;
		const int64 UsableAtFour = Scene.Usable();
		const FString ClosedTextAtFour = UCataclysmGameInstance::GoldClosedText(Scene.World);
		const FString OneLineAtFour = UCataclysmGameInstance::WithTheGoldClosedLine(Scene.World, TEXT("the gold line"));

		Scene.Run->DifficultyTier = 1;
		Scene.Run->bOpensWithTheTier = false;
		const int64 UsableInAnOlderRun = Scene.Usable();
		Scene.Run->bOpensWithTheTier = true;
		const int64 UsableAgain = Scene.Usable();
		Scene.Instance->EmpireRun = nullptr;
		const int64 UsableWithNoRun = Scene.Usable();
		const int64 Whole = Scene.Whole();

		AddInfo(FString::Printf(TEXT("EARLIER GOLD HELD, %s: usable %lld, closed %lld, \"%s\" / \"%s\", city \"%s\"; 60,000 "
									 "paid %d; 30,000 paid %d, whole %lld, usable %lld; earned %lld, usable %lld; 25,000 "
									 "paid %d, usable %lld, own %lld, used %lld; given back, usable %lld; tier 2 %lld; tier 4 "
									 "%lld \"%s\"; older run %lld; no run %lld of %lld"),
								KindName(bSolo), UsableAtFirst, ClosedAtFirst, *BalanceText, *ClosedText,
								*CityLine.Replace(TEXT("\n"), TEXT(" / ")), bTooDear ? 1 : 0, bPaid ? 1 : 0, WholeAfterPaying,
								UsableAfterPaying, Earned, UsableAfterEarning, bPaidAgain ? 1 : 0, UsableAfterPayingAgain,
								OwnAfterPayingAgain, UsedAfterPayingAgain, UsableAfterGivingBack, UsableAtTwo, UsableAtFour,
								*ClosedTextAtFour, UsableInAnOlderRun, UsableWithNoRun, Whole));

		TestEqual(Kind + TEXT("50,000 of the gold of earlier runs is held at tier 1"), UsableAtFirst, static_cast<int64>(50000));
		TestEqual(Kind + TEXT("and the rest is closed"), ClosedAtFirst, FromEarlierRuns - 50000);
		TestEqual(Kind + TEXT("the balance every screen shows is the gold that can be used"), BalanceText,
				  FString(TEXT("50,000 gold")));
		TestEqual(Kind + TEXT("and the line under it says how much is closed"), ClosedText,
				  FString(TEXT("1,179,083 more from earlier runs opens in higher tiers.")));
		TestEqual(Kind + TEXT("on one more line"), TwoLines,
				  FString(TEXT("50,000 gold\n1,179,083 more from earlier runs opens in higher tiers.")));
		TestTrue(Kind + TEXT("the city screen's line ends with it"),
				 CityLine.EndsWith(TEXT("50,000 gold\n1,179,083 more from earlier runs opens in higher tiers.")));
		TestFalse(Kind + TEXT("a price above the gold that can be used is refused"), bTooDear);
		TestEqual(Kind + TEXT("and takes nothing"), WholeAfterTooDear, FromEarlierRuns);
		TestTrue(Kind + TEXT("a price within it is paid"), bPaid);
		TestEqual(Kind + TEXT("from the balance"), WholeAfterPaying, FromEarlierRuns - 30000);
		TestEqual(Kind + TEXT("leaving 20,000 of the limit"), UsableAfterPaying, static_cast<int64>(20000));
		TestTrue(Kind + TEXT("an earning is paid in"), bEarned && Earned == 10000);
		TestEqual(Kind + TEXT("and can be used on top"), UsableAfterEarning, static_cast<int64>(30000));
		TestTrue(Kind + TEXT("25,000 is paid"), bPaidAgain);
		TestEqual(Kind + TEXT("THE RUN'S OWN GOLD FIRST: none of its 10,000 is left"), OwnAfterPayingAgain,
				  static_cast<int64>(0));
		TestEqual(Kind + TEXT("and 45,000 of the earlier gold is used"), UsedAfterPayingAgain, static_cast<int64>(45000));
		TestEqual(Kind + TEXT("leaving 5,000"), UsableAfterPayingAgain, static_cast<int64>(5000));
		TestTrue(Kind + TEXT("a price is given back"), bGivenBack);
		TestEqual(Kind + TEXT("and as much can be used as before it was paid"), UsableAfterGivingBack,
				  static_cast<int64>(30000));
		TestEqual(Kind + TEXT("at tier 2: the 25,000 of this run and 150,000 less the 45,000 used"), UsableAtTwo,
				  static_cast<int64>(130000));
		TestEqual(Kind + TEXT("at tier 4 the whole balance"), UsableAtFour, Whole);
		TestTrue(Kind + TEXT("with no line about closed gold"), ClosedTextAtFour.IsEmpty());
		TestEqual(Kind + TEXT("so a screen's gold line stays one line"), OneLineAtFour, FString(TEXT("the gold line")));
		TestEqual(Kind + TEXT("CONTROL: a run that does not open with its tier uses the whole balance at tier 1"),
				  UsableInAnOlderRun, Whole);
		TestEqual(Kind + TEXT("CONTROL: and the same run opening with its tier does not"), UsableAgain,
				  static_cast<int64>(30000));
		TestEqual(Kind + TEXT("CONTROL: with no run there is no record to count against, and all of it can be used"),
				  UsableWithNoRun, Whole);
		TestEqual(Kind + TEXT("CONTROL: the whole balance is what was put in, less what was paid, and what was earned"),
				  Whole, FromEarlierRuns - 30000 + 10000 - 25000 + 25000);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarlierGoldCreditTest,
	"Cataclysm.EarlierGold.CreditAndADebtsDailyPartTakeOnlyTheGoldThatCanBeUsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * At tier 1 with 1,229,083 from earlier runs, a price of 60,000 on a credit of 20,000: the 50,000 that can be used is
 * taken and 10,000 is owed, a tenth of it each day; the rest of the balance is not touched. The day's part then pays
 * nothing, because no gold can be used; after 400 is earned it pays 400. Undone, the credit gives the 50,000 back to be
 * used. A pile picked up pays the debt down first and the rest is this run's. Prints "EARLIER GOLD CREDIT".
 */
bool FCataclysmEarlierGoldCreditTest::RunTest(const FString&)
{
	using namespace CataclysmEarlierGoldTest;

	for (const bool bSolo : { false, true })
	{
		FEarlierGoldScene Scene = MakeScene(bSolo, /*DifficultyTier=*/1);
		ON_SCOPE_EXIT { Scene.Destroy(); };
		if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
		{
			return false;
		}
		const FString Kind = FString::Printf(TEXT("%s: "), KindName(bSolo));
		const auto OwedNow = [&Scene]()
		{
			int64 Owed = 0;
			int64 EachDay = 0;
			UCataclysmGameInstance::GoldOwedBy(Scene.World, Owed, EachDay);
			return Owed;
		};

		bool bFromTheCharacter = false;
		int64 Owed = 0;
		const bool bBeyondTheCredit = UCataclysmGameInstance::SpendGoldOnCreditFor(
			Scene.World, 80000, /*Allowance=*/20000, /*bRepaidDaily=*/true, bFromTheCharacter, Owed);
		const bool bOnCredit = UCataclysmGameInstance::SpendGoldOnCreditFor(
			Scene.World, 60000, /*Allowance=*/20000, /*bRepaidDaily=*/true, bFromTheCharacter, Owed);
		const int64 WholeAfterCredit = Scene.Whole();
		const int64 UsableAfterCredit = Scene.Usable();
		const int64 PaidWithNothingUsable = UCataclysmGameInstance::RepayTheDaysPartFor(Scene.World, bFromTheCharacter);

		bool bIntoTheCharacter = false;
		int64 Earned = 0;
		UCataclysmGameInstance::EarnGoldFor(Scene.World, 400, bIntoTheCharacter, Earned);
		const int64 PaidOfTheEarning = UCataclysmGameInstance::RepayTheDaysPartFor(Scene.World, bFromTheCharacter);
		const int64 OwedAfterTheDay = OwedNow();
		const int64 WholeAfterTheDay = Scene.Whole();

		int64 Repaid = 0;
		const bool bPickedUp = UCataclysmGameInstance::AddPickedUpGoldFor(Scene.World, 10000, bIntoTheCharacter, Repaid);
		const int64 UsableAfterThePile = Scene.Usable();

		// A SECOND SCENE FOR THE UNDO, so the credit undone is the only thing that happened to it.
		FEarlierGoldScene Other = MakeScene(bSolo, /*DifficultyTier=*/1);
		ON_SCOPE_EXIT { Other.Destroy(); };
		int64 OtherOwed = 0;
		const bool bOtherOnCredit = Other.IsUsable() && UCataclysmGameInstance::SpendGoldOnCreditFor(
			Other.World, 60000, /*Allowance=*/20000, /*bRepaidDaily=*/false, bFromTheCharacter, OtherOwed);
		const bool bUndone = bOtherOnCredit && UCataclysmGameInstance::UndoCreditFor(Other.World, 60000 - OtherOwed, OtherOwed);
		const int64 UsableAfterTheUndo = bUndone ? Other.Usable() : -1;
		const int64 WholeAfterTheUndo = bUndone ? Other.Whole() : -1;

		AddInfo(FString::Printf(TEXT("EARLIER GOLD CREDIT, %s: beyond the credit %d; on credit %d, owed %lld, whole %lld, "
									 "usable %lld; the day's part %lld, then %lld of 400 earned, owed %lld, whole %lld; a "
									 "pile of 10,000 repaid %lld, usable %lld; undone %d, usable %lld of %lld"),
								KindName(bSolo), bBeyondTheCredit ? 1 : 0, bOnCredit ? 1 : 0, Owed, WholeAfterCredit,
								UsableAfterCredit, PaidWithNothingUsable, PaidOfTheEarning, OwedAfterTheDay,
								WholeAfterTheDay, Repaid, UsableAfterThePile, bUndone ? 1 : 0, UsableAfterTheUndo,
								WholeAfterTheUndo));

		TestFalse(Kind + TEXT("a price the gold that can be used and the credit do not cover is refused, though the "
							  "balance holds more"), bBeyondTheCredit);
		TestTrue(Kind + TEXT("a price they cover is taken on credit"), bOnCredit);
		TestEqual(Kind + TEXT("what the gold that can be used does not cover is owed"), Owed, static_cast<int64>(10000));
		TestEqual(Kind + TEXT("only the 50,000 left the balance"), WholeAfterCredit, FromEarlierRuns - 50000);
		TestEqual(Kind + TEXT("and no gold can be used after it"), UsableAfterCredit, static_cast<int64>(0));
		TestEqual(Kind + TEXT("the day's part takes nothing of the gold that is closed"), PaidWithNothingUsable,
				  static_cast<int64>(0));
		TestEqual(Kind + TEXT("and of 400 earned it takes the 400"), PaidOfTheEarning, static_cast<int64>(400));
		TestEqual(Kind + TEXT("off the debt"), OwedAfterTheDay, static_cast<int64>(9600));
		TestEqual(Kind + TEXT("CONTROL: the closed gold is still all there"), WholeAfterTheDay, FromEarlierRuns - 50000);
		TestTrue(Kind + TEXT("a pile of 10,000 is picked up"), bPickedUp);
		TestEqual(Kind + TEXT("9,600 of it pays the debt"), Repaid, static_cast<int64>(9600));
		TestEqual(Kind + TEXT("and the other 400 is this run's, and can be used"), UsableAfterThePile, static_cast<int64>(400));
		TestTrue(Kind + TEXT("set-up: a credit is taken and undone"), bUndone);
		TestEqual(Kind + TEXT("the 50,000 given back can be used again"), UsableAfterTheUndo, static_cast<int64>(50000));
		TestEqual(Kind + TEXT("and the balance is whole again"), WholeAfterTheUndo, FromEarlierRuns);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarlierGoldNextRunTest,
	"Cataclysm.EarlierGold.AWinAndALossGoOnCountingWhereTheRunStopped",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A run at tier 1 that holds 70,000 of its own gold and has used 20,000 of the earlier gold can use 100,000 of a
 * balance of 1,000,000. LOST, its replay of tier 1 holds the same two counts and can use the same 100,000: a loss gives
 * no new limit. WON, the run at tier 2 holds them too: the 70,000 the character earned is still its own, and of the
 * earlier gold 150,000 less the 20,000 used, 200,000 in all. CONTROL: a run begun for a character that has none before
 * it starts both at 0.
 */
bool FCataclysmEarlierGoldNextRunTest::RunTest(const FString&)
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

	UCataclysmEmpireRun* First =
		Instance->BeginEmpireRun(/*Seed*/ 1230, ECataclysmSurgeMode::Static, /*LethalityRung*/ 0, /*DifficultyTier*/ 1);
	if (!TestNotNull(TEXT("set-up: a run"), First))
	{
		return false;
	}
	constexpr int64 Balance = 1000000;
	TestTrue(TEXT("CONTROL: a run the game begins opens with its tier"), First->bOpensWithTheTier);
	TestEqual(TEXT("CONTROL: a first run has earned nothing yet"), First->GoldOfThisRun, static_cast<int64>(0));
	TestEqual(TEXT("CONTROL: and used nothing"), First->EarlierGoldUsed, static_cast<int64>(0));
	First->GoldOfThisRun = 70000;
	First->EarlierGoldUsed = 20000;
	TestEqual(TEXT("CONTROL: its 70,000 and the 30,000 the limit leaves"), First->UsableGoldOf(Balance),
			  static_cast<int64>(100000));

	// LOST: the same tier again.
	First->bLost = true;
	UCataclysmEmpireRun* Replay = Instance->BeginTheRunAfterALoss(*State, /*Writer=*/nullptr, /*Arena=*/1, /*Arenas=*/3);
	if (!TestNotNull(TEXT("the run after a loss begins"), Replay))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: it is another run"), Replay != First);
	TestEqual(TEXT("the replay holds the gold the lost run earned"), Replay->GoldOfThisRun, static_cast<int64>(70000));
	TestEqual(TEXT("and the earlier gold it used"), Replay->EarlierGoldUsed, static_cast<int64>(20000));
	TestEqual(TEXT("so a loss gives no new limit"), Replay->UsableGoldOf(Balance), static_cast<int64>(100000));

	// WON: the next tier.
	Replay->bWon = true;
	UCataclysmEmpireRun* Next = Instance->BeginTheRunAfterAWin(*State, /*Writer=*/nullptr);
	if (!TestNotNull(TEXT("the run after a win begins"), Next))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: one tier higher"), Next->DifficultyTier, 2);
	TestEqual(TEXT("what the character earned in tier 1 is still its own in tier 2"), Next->GoldOfThisRun,
			  static_cast<int64>(70000));
	TestEqual(TEXT("and what tier 1 used still counts"), Next->EarlierGoldUsed, static_cast<int64>(20000));
	TestEqual(TEXT("so tier 2 has its 70,000 and 150,000 less the 20,000"), Next->UsableGoldOf(Balance),
			  static_cast<int64>(200000));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarlierGoldSavedTest,
	"Cataclysm.EarlierGold.TheRunsCountOfItsGoldIsSavedAndAnOlderFileReadsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A run at tier 1 that earned 23,750 and used 50,000 of the earlier gold is written as a save writes it and read back
 * with both counts, so of a balance of 1,229,083 it can still use only its 23,750. `Run_v23.json` holds both values; the
 * same file without them, as a disk held it before 2026-12-30, loads, reads 0 for both, and the record's version did
 * not move.
 */
bool FCataclysmEarlierGoldSavedTest::RunTest(const FString&)
{
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 1230, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* InDifficultyTier */ 1);
	Run->bOpensWithTheTier = true;
	Run->GoldOfThisRun = 23750;
	Run->EarlierGoldUsed = 50000;

	UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>();
	Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
	FString Why;
	FString Json;
	FCataclysmSaveGather::RunClockFrom(*Run, *Record);
	FCataclysmSaveGather::CitiesFrom(*Run, *Record);
	FCataclysmSaveGather::SurgeScheduleFrom(*Run, *Record);
	FCataclysmSaveGather::ProgressFrom(*Run, *Record);
	FCataclysmSaveGather::IdentityFrom(*Run, *Record);
	if (!TestTrue(TEXT("set-up: the run is written"), FCataclysmSaveGather::DungeonsFrom(*Run, *Record, Why)
														  && FCataclysmSaveStorage::ToJson(Record, Json, Why)))
	{
		AddError(Why);
		return false;
	}
	TestEqual(TEXT("the record holds this run's gold"), Record->GoldOfThisRun, static_cast<int64>(23750));
	TestEqual(TEXT("and the earlier gold it used"), Record->EarlierGoldUsed, static_cast<int64>(50000));

	const auto RecordOf = [this](const FString& Text) -> UCataclysmRunSave*
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
		if (Read == nullptr)
		{
			AddError(FString::Printf(TEXT("the run file would not load: %s -- %s"),
									 FCataclysmSaveStorage::Describe(Result), *Message));
		}
		return Read;
	};

	UCataclysmRunSave* Read = RecordOf(Json);
	UCataclysmEmpireRun* Loaded = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
	if (Read == nullptr || !TestTrue(TEXT("set-up: the record is read back into a run"),
									 FCataclysmSaveApply::RunInto(*Read, *Loaded, Why)))
	{
		AddError(Why);
		return false;
	}
	TestEqual(TEXT("the loaded run holds this run's gold"), Loaded->GoldOfThisRun, static_cast<int64>(23750));
	TestEqual(TEXT("and the earlier gold it used"), Loaded->EarlierGoldUsed, static_cast<int64>(50000));
	TestEqual(TEXT("so of 1,229,083 it can use its own 23,750 and no more"), Loaded->UsableGoldOf(1229083),
			  static_cast<int64>(23750));

	// THE EXAMPLE FILE, AND THE SAME FILE AS A DISK HELD IT BEFORE THE VALUES EXISTED.
	TestEqual(TEXT("the run record's version did not move for the values"), UCataclysmRunSave::SchemaVersionNow, 23);
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	const UCataclysmRunSave* Now = RecordOf(Text);
	if (Now == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("Run_v23.json holds this run's gold"), Now->GoldOfThisRun, static_cast<int64>(23750));
	TestEqual(TEXT("and the earlier gold used"), Now->EarlierGoldUsed, static_cast<int64>(50000));

	FString Older = Text;
	for (const TCHAR* Line : { TEXT("\t\"GoldOfThisRun\": 23750,"), TEXT("\t\"EarlierGoldUsed\": 50000,") })
	{
		const FString WithReturn = FString(Line) + TEXT("\r\n");
		const FString WithoutReturn = FString(Line) + TEXT("\n");
		if (!TestTrue(FString::Printf(TEXT("set-up: Run_v23.json carries the line %s to remove"), Line),
					  Older.Contains(WithReturn) || Older.Contains(WithoutReturn)))
		{
			return false;
		}
		Older = Older.Contains(WithReturn) ? Older.Replace(*WithReturn, TEXT("")) : Older.Replace(*WithoutReturn, TEXT(""));
	}
	TestFalse(TEXT("CONTROL: the older shape really is missing both"),
			  Older.Contains(TEXT("GoldOfThisRun")) || Older.Contains(TEXT("EarlierGoldUsed")));
	const UCataclysmRunSave* Before = RecordOf(Older);
	if (Before == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("a file without the values reads no gold of this run"), Before->GoldOfThisRun, static_cast<int64>(0));
	TestEqual(TEXT("and none of the earlier gold used"), Before->EarlierGoldUsed, static_cast<int64>(0));
	TestEqual(TEXT("CONTROL: nothing else was lost with them: the day still reads"), Before->Day, 118);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
