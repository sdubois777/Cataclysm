// Copyright Stephen Dubois. All Rights Reserved.

/**
 * EACH CATACLYSM HAS ITS OWN BOSS. The project owner's ruling of 2026-12-06 (`docs/DECISIONS.md`, #3186 and #3189),
 * built in the empire run by slice S3 on 2026-12-09:
 *
 *   - a Cataclysm whose quest count is met opens its own boss dungeon: one arena, its own, walked as one floor and as
 *     deep as the 125 floors its arena is paid as;
 *   - that boss's death stops the Cataclysm: it sends nothing more, every standing dungeon it sent leaves the board,
 *     and its modifiers leave the pool;
 *   - the run is won when the last boss dies;
 *   - one boss dungeon's pay, 125 floors of clear gold and 25 empire points, is split between the Cataclysms faced:
 *     floor(125 / faced) floors for each boss, the remainder to the boss whose death wins the run, and exactly
 *     25 / faced points.
 *
 * The model's half is `sim/tests/test_each_cataclysm_has_its_own_boss.py`; `tools/tests/test_surge_port.py`'s
 * `TestTheEarnedBossDungeon` holds the two to the same text.
 */

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Tests/CataclysmTestRun.h"

namespace CataclysmPerCataclysmBossTest
{
	/** A run facing exactly `Facing`, in that order. */
	UCataclysmEmpireRun* MakeRunFacing(const TArray<ECataclysmType>& Facing, int32 Seed = 3186)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		CataclysmTestRun::BeginFacing(*Run, Facing, Seed);
		return Run;
	}

	/** One standing dungeon of `Type` sent by `Sender`, on the first city, put on the board by hand. Its id. */
	int32 AddDungeonSentBy(UCataclysmEmpireRun& Run, ECataclysmType Sender,
						   ECataclysmDungeonType Type = ECataclysmDungeonType::Basic)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId++;
		Dungeon.Type = Type;
		Dungeon.Cataclysm = Sender;
		Dungeon.CityId = Run.Map->Cities[0].CityId;
		Dungeon.Floors = 3;
		Run.Dungeons.Add(Dungeon);
		return Dungeon.DungeonId;
	}

	/** Clears as many quest dungeons as `Cataclysm` asks for, through `ClearDungeon`, which opens its boss. */
	void FinishCataclysm(UCataclysmEmpireRun& Run, ECataclysmType Cataclysm)
	{
		const int32 Needed = Run.QuestObjectivesToFinish(Cataclysm);
		for (int32 Index = 0; Index < Needed; ++Index)
		{
			Run.ClearDungeon(AddDungeonSentBy(Run, Cataclysm, ECataclysmDungeonType::Quest));
		}
	}

	/** Every Cataclysm boss dungeon standing on the board. */
	TArray<const FCataclysmDungeon*> Bosses(const UCataclysmEmpireRun& Run)
	{
		TArray<const FCataclysmDungeon*> Found;
		for (const FCataclysmDungeon& Standing : Run.Dungeons)
		{
			if (Standing.Type == ECataclysmDungeonType::Cataclysm)
			{
				Found.Add(&Standing);
			}
		}
		return Found;
	}

	/** The standing boss dungeon of `Cataclysm`'s, or null. */
	const FCataclysmDungeon* BossOf(const UCataclysmEmpireRun& Run, ECataclysmType Cataclysm)
	{
		return Run.Dungeons.FindByPredicate(
			[Cataclysm](const FCataclysmDungeon& Standing)
			{
				return Standing.Type == ECataclysmDungeonType::Cataclysm && Standing.Cataclysm == Cataclysm;
			});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPerCataclysmBossOpensItsOwnTest,
	"Cataclysm.PerCataclysmBoss.AFinishedCataclysmOpensOnlyItsOwnBossOfOneArenaAndOneFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPerCataclysmBossOpensItsOwnTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPerCataclysmBossTest;

	const ECataclysmType First = ECataclysmType::Demonic;
	const ECataclysmType Second = ECataclysmType::Death;
	const ECataclysmType Third = ECataclysmType::War;
	UCataclysmEmpireRun* Run = MakeRunFacing({First, Second, Third});

	TestFalse(TEXT("set-up: no boss stands before any Cataclysm is finished"), Run->IsCataclysmDungeonUnlocked());
	TestEqual(TEXT("set-up: no boss dungeon on the board"), Bosses(*Run).Num(), 0);

	// THE MIDDLE ONE, so a rule that sent the boss from the newest or the first would be seen.
	FinishCataclysm(*Run, Second);

	TestTrue(TEXT("one finished Cataclysm unlocks"), Run->IsCataclysmDungeonUnlocked());
	TestEqual(TEXT("and opens exactly one boss"), Bosses(*Run).Num(), 1);
	const FCataclysmDungeon* Boss = BossOf(*Run, Second);
	if (!TestNotNull(TEXT("and it is the finished Cataclysm's own"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("its one arena is its own Cataclysm's"), Boss->Arenas == TArray<ECataclysmType>({Second}));
	TestEqual(TEXT("it is as deep as its arena is paid"), Boss->Floors, FCataclysmDungeon::ArenaScoredAsFloors);
	TestEqual(TEXT("it is walked as one floor"), Boss->WalkDays, UCataclysmDayClock::DaysPerFloor);
	TestEqual(TEXT("it stands on no city"), Boss->CityId, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("the finished Cataclysm has had its boss"), Run->HasHadItsBoss(Second));
	TestFalse(TEXT("the other two have not"), Run->HasHadItsBoss(First) || Run->HasHadItsBoss(Third));
	TestTrue(TEXT("the run records that a boss opened"), Run->bCataclysmDungeonOpened);

	// AN ORDINARY CLEAR DOES NOT DEEPEN IT. Until 2026-12-09 each added a floor.
	Run->ClearDungeon(AddDungeonSentBy(*Run, First));
	TestEqual(TEXT("an ordinary clear leaves its depth"), BossOf(*Run, Second)->Floors,
			  FCataclysmDungeon::ArenaScoredAsFloors);

	// A QUEST CLEAR PAST THE COUNT OPENS NO SECOND BOSS FOR IT.
	Run->ClearDungeon(AddDungeonSentBy(*Run, Second, ECataclysmDungeonType::Quest));
	TestEqual(TEXT("a further quest clear of a finished Cataclysm opens nothing"), Bosses(*Run).Num(), 1);

	// CONTROL: A SECOND FINISHED CATACLYSM OPENS A SECOND BOSS, ITS OWN.
	FinishCataclysm(*Run, First);
	TestEqual(TEXT("a second finished Cataclysm opens a second boss"), Bosses(*Run).Num(), 2);
	const FCataclysmDungeon* FirstBoss = BossOf(*Run, First);
	TestTrue(TEXT("of its own one arena"),
			 FirstBoss != nullptr && FirstBoss->Arenas == TArray<ECataclysmType>({First}));
	TestFalse(TEXT("the third, unfinished, has none"), Run->HasHadItsBoss(Third));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPerCataclysmBossStopsItsCataclysmTest,
	"Cataclysm.PerCataclysmBoss.ABossDeathStopsItsCataclysmAndTakesItsDungeonsOffTheBoard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPerCataclysmBossStopsItsCataclysmTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPerCataclysmBossTest;

	const ECataclysmType Stopping = ECataclysmType::Demonic;
	const ECataclysmType Staying = ECataclysmType::Death;
	UCataclysmEmpireRun* Run = MakeRunFacing({Stopping, Staying, ECataclysmType::War});

	FinishCataclysm(*Run, Stopping);
	const FCataclysmDungeon* Boss = BossOf(*Run, Stopping);
	if (!TestNotNull(TEXT("set-up: the finished Cataclysm's boss stands"), Boss))
	{
		return false;
	}
	const int32 BossId = Boss->DungeonId;
	const int32 ItsDungeon = AddDungeonSentBy(*Run, Stopping);
	const int32 OthersDungeon = AddDungeonSentBy(*Run, Staying);

	TestTrue(TEXT("the boss's clear counts"), Run->ClearDungeon(BossId));

	TestTrue(TEXT("its Cataclysm is stopped"), Run->StoppedCataclysms == TArray<ECataclysmType>({Stopping}));
	TestFalse(TEXT("and no longer living"), Run->LivingCataclysms().Contains(Stopping));
	TestTrue(TEXT("the others still live, in the run's order"),
			 Run->LivingCataclysms() == TArray<ECataclysmType>({Staying, ECataclysmType::War}));
	TestEqual(TEXT("the run still faces all three"), Run->ActiveCataclysms.Num(), 3);
	TestNull(TEXT("its standing dungeon has left the board"), Run->FindDungeon(ItsDungeon));
	TestNotNull(TEXT("CONTROL: another Cataclysm's dungeon stays"), Run->FindDungeon(OthersDungeon));
	TestFalse(TEXT("one boss of three is not the win"), Run->bWon);

	// IT SENDS NOTHING MORE. Read through the day clock, the public way dungeons arrive: every dungeon that appears
	// after the boss's death names its sender. `RollCataclysm` is private, so it is not called here.
	TSet<int32> Seen;
	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		Seen.Add(Dungeon.DungeonId);
	}
	bool bSentByStopped = false;
	TSet<ECataclysmType> Senders;
	int32 Arrived = 0;
	for (int32 Day = 0; Day < 120 && Arrived < 30 && !Run->bLost && !Run->bWon; ++Day)
	{
		Run->AdvanceDays(1);
		for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			if (Seen.Contains(Dungeon.DungeonId))
			{
				continue;
			}
			Seen.Add(Dungeon.DungeonId);
			++Arrived;
			bSentByStopped |= Dungeon.Cataclysm == Stopping;
			Senders.Add(Dungeon.Cataclysm);
		}
	}
	AddInfo(FString::Printf(TEXT("SENT AFTER THE BOSS DIED: %d dungeons"), Arrived));
	TestTrue(TEXT("set-up: dungeons arrived after the boss died"), Arrived >= 10);
	TestFalse(TEXT("none of them is sent by the stopped Cataclysm"), bSentByStopped);
	TestTrue(TEXT("CONTROL: both living ones send"), Senders.Contains(Staying) && Senders.Contains(ECataclysmType::War));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPerCataclysmBossWinsAtTheLastTest,
	"Cataclysm.PerCataclysmBoss.TheRunIsWonOnlyWhenTheLastBossDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPerCataclysmBossWinsAtTheLastTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPerCataclysmBossTest;

	const ECataclysmType First = ECataclysmType::Demonic;
	const ECataclysmType Last = ECataclysmType::Death;
	UCataclysmEmpireRun* Run = MakeRunFacing({First, Last});

	FinishCataclysm(*Run, First);
	FinishCataclysm(*Run, Last);
	const FCataclysmDungeon* FirstBoss = BossOf(*Run, First);
	const FCataclysmDungeon* LastBoss = BossOf(*Run, Last);
	if (!TestTrue(TEXT("set-up: both bosses stand"), FirstBoss != nullptr && LastBoss != nullptr))
	{
		return false;
	}
	const int32 FirstId = FirstBoss->DungeonId;
	const int32 LastId = LastBoss->DungeonId;
	const int32 LastsDungeon = AddDungeonSentBy(*Run, Last);

	Run->ClearDungeon(FirstId);
	TestFalse(TEXT("the first boss's death does not win"), Run->bWon);
	TestNotNull(TEXT("the last boss still stands"), Run->FindDungeon(LastId));

	Run->ClearDungeon(LastId);
	TestTrue(TEXT("the last boss's death wins"), Run->bWon);
	TestTrue(TEXT("both stopped, in the order they died"),
			 Run->StoppedCataclysms == TArray<ECataclysmType>({First, Last}));
	TestTrue(TEXT("none is left living"), Run->LivingCataclysms().IsEmpty());
	TestNotNull(TEXT("the last stop removes nothing: the run ends with it"), Run->FindDungeon(LastsDungeon));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPerCataclysmBossPaysItsShareTest,
	"Cataclysm.PerCataclysmBoss.EachBossIsPaidItsShareOfOneBossDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPerCataclysmBossPaysItsShareTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPerCataclysmBossTest;

	// THREE FACED: 125 / 3 is 41 and 2 over, so the winning boss is paid 43 and the three 125 between them.
	const TArray<ECataclysmType> Facing = {ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War};
	UCataclysmEmpireRun* Run = MakeRunFacing(Facing);
	for (const ECataclysmType Cataclysm : Facing)
	{
		FinishCataclysm(*Run, Cataclysm);
	}

	const TArray<int32> Expected = {41, 41, 43};
	int32 Total = 0;
	double PointsTotal = 0.0;
	double WholeAtFirst = 0.0;
	for (int32 Index = 0; Index < Facing.Num(); ++Index)
	{
		const FCataclysmDungeon* Boss = BossOf(*Run, Facing[Index]);
		if (!TestNotNull(FString::Printf(TEXT("set-up: boss %d stands"), Index), Boss))
		{
			return false;
		}
		const int32 Paid = Run->FloorsPaidByTheClearOf(*Boss);
		TestEqual(FString::Printf(TEXT("boss %d is paid %d floors"), Index, Expected[Index]), Paid, Expected[Index]);
		TestTrue(TEXT("and a third of the points"), FMath::IsNearlyEqual(Run->EmpirePointsShareOf(*Boss), 1.0 / 3.0, 1e-12));

		const double Whole = UCataclysmEmpireRun::EmpirePointsFor(ECataclysmDungeonType::Cataclysm,
			static_cast<double>(Run->Map->TotalPopulation()), static_cast<double>(Run->Map->TotalMaxPopulation()));
		Run->ClearDungeon(Boss->DungeonId);
		TestTrue(FString::Printf(TEXT("boss %d's clear awards a third of a boss dungeon's %.4f points: %.4f"), Index, Whole,
								 Run->LastEmpirePointsAwarded),
				 Whole > 0.0 && FMath::IsNearlyEqual(Run->LastEmpirePointsAwarded, Whole / 3.0, 1e-9));
		Total += Paid;
		PointsTotal += Run->LastEmpirePointsAwarded;
		if (Index == 0)
		{
			WholeAtFirst = Whole;
		}
	}
	// EACH CLEAR PAYS ITS OWN THIRD, NOT A THIRD FOR EVERY CATACLYSM STOPPED SO FAR: three bosses pay one boss dungeon's
	// points between them. The population does not move between these clears, so the whole is the same at each.
	TestTrue(FString::Printf(TEXT("the three pay one boss dungeon's %.4f points between them: %.4f"), WholeAtFirst,
							 PointsTotal),
			 WholeAtFirst > 0.0 && FMath::IsNearlyEqual(PointsTotal, WholeAtFirst, 1e-9));
	TestEqual(TEXT("the three are paid one boss dungeon's 125 floors"), Total, FCataclysmDungeon::ArenaScoredAsFloors);
	TestTrue(TEXT("the run is won"), Run->bWon);

	// CONTROL: ANY OTHER DUNGEON IS PAID ITS OWN FLOORS AND ALL ITS POINTS.
	FCataclysmDungeon Ordinary;
	Ordinary.Type = ECataclysmDungeonType::Basic;
	Ordinary.Floors = 7;
	TestEqual(TEXT("an ordinary dungeon is paid its floors"), Run->FloorsPaidByTheClearOf(Ordinary), 7);
	TestTrue(TEXT("and all its points"), FMath::IsNearlyEqual(Run->EmpirePointsShareOf(Ordinary), 1.0, 1e-12));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPerCataclysmBossOldDungeonTest,
	"Cataclysm.PerCataclysmBoss.AnOldBossOfEveryArenaStopsThemAllAndWins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPerCataclysmBossOldDungeonTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPerCataclysmBossTest;

	// A BOSS DUNGEON AN OLDER SAVE HOLDS: every faced Cataclysm's arenas, sent by the newest. The coordinating
	// session's ruling of 2026-12-07: no conversion, and its clear stops every Cataclysm in its arenas.
	const TArray<ECataclysmType> Facing = {ECataclysmType::Demonic, ECataclysmType::Death};
	UCataclysmEmpireRun* Run = MakeRunFacing(Facing);
	const int32 OldId = AddDungeonSentBy(*Run, Facing.Last(), ECataclysmDungeonType::Cataclysm);
	FCataclysmDungeon* Old = Run->Dungeons.FindByPredicate(
		[OldId](const FCataclysmDungeon& Standing) { return Standing.DungeonId == OldId; });
	Old->Arenas = Facing;
	Old->CityId = INDEX_NONE;
	Old->Floors = 140;

	TestEqual(TEXT("it is paid one boss dungeon's 125 floors"), Run->FloorsPaidByTheClearOf(*Old),
			  FCataclysmDungeon::ArenaScoredAsFloors);
	TestTrue(TEXT("and all its points"), FMath::IsNearlyEqual(Run->EmpirePointsShareOf(*Old), 1.0, 1e-12));
	TestTrue(TEXT("HasHadItsBoss answers for every arena it holds"),
			 Run->HasHadItsBoss(Facing[0]) && Run->HasHadItsBoss(Facing[1]));

	Run->ClearDungeon(OldId);
	TestTrue(TEXT("its clear stops every Cataclysm of its arenas"), Run->StoppedCataclysms == Facing);
	TestTrue(TEXT("and wins"), Run->bWon);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
