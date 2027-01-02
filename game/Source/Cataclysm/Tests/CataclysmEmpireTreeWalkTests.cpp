// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Data/CataclysmDataRows.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Player/CataclysmEmpireTree.h"
#include "Tests/CataclysmTestRun.h"

/**
 * The empire upgrade tree's nodes for a dungeon's walk, and for a clear. Issue #2741 slice 4, and the owner's rule of
 * 2027-01-01: "keep the runtime ones up to however many get you to the 50% cap" --
 *
 *   the walk    read where it is charged: the stored walk days times what the nodes leave of them. Pacing 1% a point
 *               (10), Fleet Footed 10%, Rapid Descent 2% a point (20) and The Delver 10% are ADDED and are exactly half,
 *               which is also the most anything can take; Imperial Roads' 2% a point, for a Fallen City dungeon, is inside
 *               that half. The walk is whole days (`Cataclysm.WholeDayWalk.`). A Cow Level is not reduced; The Last Stand
 *               option is one day on a city the hits scheduled over 7 days would fell
 *   the depth   NO NODE AND NO CITY UPGRADE ADDS OR TAKES A FLOOR since 2027-01-01
 *   a clear     The Warlord's 15% to remove the soonest other dungeon on the city; Veteran's Edge's +3% a point on the
 *               award
 *
 * `Cataclysm.EmpireTreeWalk.` selects these. `Cataclysm.WholeDayWalk.`, at the end of this file, holds the owner's rule that
 * days are whole numbers (2026-12-21, and again 2027-01-01). A RUN MADE BY HAND,
 * handed bonuses through `UCataclysmEmpireRun::SetTreeBonuses`; the tests of the table add the nodes up through the real
 * tables.
 */
namespace CataclysmEmpireTreeWalkTest
{
	// The tree file's identifiers, by the node names the table gives them.
	const FName Pacing(TEXT("basic_00000029"));					// -1% of the run time a point, 10 points
	const FName HuntingGrounds(TEXT("basic_expl_t3h"));			// 2.5% of the Commons raised a point, 20 points (2026-12-30)
	const FName RetiredChartedShortcuts(TEXT("basic_expl_t3g")); // -1 floor a point, 20 points, until 2026-12-30
	const FName LordsOfTheDeep(TEXT("basic_expl_t4f"));			// 25 points; any node that is not retired
	const FName FleetFooted(TEXT("keystone_0000002b"));			// -10% of the run time
	const FName ImperialRoads(TEXT("basic_arch_t3d"));			// -2% of a Fallen City dungeon's run time a point, 10 points
	const FName RapidDescent(TEXT("basic_expl_t3e"));			// -2% of the run time a point, 10 points
	const FName VeteransEdge(TEXT("basic_expl_t1d"));			// +3% empire points a point, 10 points
	const FName Foundations(TEXT("capstone_0000000m"));			// option 2, The Delver: -10% of the run time
	const FName Opportunist(TEXT("basic_expl_t1e"));			// the city's others wait since 2027-01-01; was -1 day alone
	const FName ArchitectOfGreed(TEXT("basic_0000002l"));		// 2% of a tier stronger a point, 20 points; was +1 floor
	const FName Edicts(TEXT("capstone_0000000n"));				// option 2, The Collector's Decree: one more modifier
	const FName Vanguard(TEXT("capstone_0000000o"));			// option 1, The Warlord: 15%
	const FName Zenith(TEXT("capstone_0000000p"));				// option 2, The Last Stand: one day within 7 days

	FCataclysmEmpireTreeBonuses BonusesOf(const FCataclysmPassiveAllocation& Tree)
	{
		return UCataclysmEmpireTree::CityBonusesFor(UCataclysmEmpireTree::LoadNodeTable(),
													UCataclysmEmpireTree::LoadEffectTable(), Tree);
	}

	/** A run begun with these bonuses, its first day spent and its board emptied, as slice 3a's tests leave one. */
	UCataclysmEmpireRun* QuietRun(int32 Seed, const FCataclysmEmpireTreeBonuses& Bonuses = FCataclysmEmpireTreeBonuses())
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		Run->SetTreeBonuses(Bonuses);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed);
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		return Run;
	}

	FCataclysmCity* FirstOf(UCataclysmEmpireRun& Run, ECataclysmCityTier Tier)
	{
		for (FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Tier == Tier && !City.bFallen)
			{
				return &City;
			}
		}
		return nullptr;
	}

	/** Puts a dungeon on a city with a timer and a walk, as a surge would. */
	FCataclysmDungeon& Place(UCataclysmEmpireRun& Run, int32 DungeonId, ECataclysmDungeonType Type,
							 ECataclysmDungeonSubType SubType, const FCataclysmCity& City, float ResolveDays,
							 int32 Floors = 20, float WalkDays = 0.0f)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.Type = Type;
		Dungeon.SubType = SubType;
		Dungeon.CityId = City.CityId;
		Dungeon.CityTier = City.Tier;
		Dungeon.Floors = Floors;
		Dungeon.WalkDays = WalkDays;
		Dungeon.ResolveDays = ResolveDays;
		Dungeon.SpawnedDay = Run.Day();
		Dungeon.DefenceDamage = 100.0f;
		Dungeon.PopulationDamage = 400.0f;
		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(DungeonId, Dungeon.Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
		return Run.Dungeons.Last();
	}

	/** A dungeon not on the map, for asking the walk of. */
	FCataclysmDungeon Walk(int32 Floors, float WalkDays, ECataclysmDungeonType Type = ECataclysmDungeonType::Basic,
						   ECataclysmDungeonSubType SubType = ECataclysmDungeonSubType::None)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = 9900;
		Dungeon.Type = Type;
		Dungeon.SubType = SubType;
		Dungeon.CityId = INDEX_NONE;
		Dungeon.Floors = Floors;
		Dungeon.WalkDays = WalkDays;
		return Dungeon;
	}
}

// ---------------------------------------------------------------------------
// The table
// ---------------------------------------------------------------------------

/**
 * The walk nodes add up through the generated tables: Pacing's 10 points, Rapid Descent's 10, Fleet Footed and The Delver
 * are exactly half the run time; Imperial Roads' 10 points a fifth of a Fallen City dungeon's; The Last Stand 7 days; The
 * Warlord 15%; Veteran's Edge +30%. And one point of each is worth what its text says.
 * And what three nodes do in place of floors and days: Opportunist's 5 points let the city's other dungeons wait 5 days,
 * Architect of Greed's 20 are two fifths of a tier, The Collector's Decree is one modifier.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkTableTest,
	"Cataclysm.EmpireTreeWalk.TheNodesAddUpFromTheirRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkTableTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	if (!TestNotNull(TEXT("set-up: DT_EmpireTreeEffects"), UCataclysmEmpireTree::LoadEffectTable()))
	{
		return false;
	}
	FCataclysmPassiveAllocation Tree;
	Tree.Add(Pacing, 10);
	Tree.Add(HuntingGrounds, 20);
	Tree.Add(FleetFooted, 1);
	Tree.Add(ImperialRoads, 10);
	Tree.Add(RapidDescent, 10);
	Tree.Add(Opportunist, 5);
	Tree.Add(ArchitectOfGreed, 20);
	Tree.Add(VeteransEdge, 10);
	for (const FName Capstone : { Foundations, Edicts, Vanguard, Zenith })
	{
		Tree.Add(Capstone, 1);
	}
	Tree.SetChosenOption(Foundations, 2);
	Tree.SetChosenOption(Edicts, 2);
	Tree.SetChosenOption(Vanguard, 1);
	Tree.SetChosenOption(Zenith, 2);
	const FCataclysmEmpireTreeBonuses Held = BonusesOf(Tree);

	AddInfo(FString::Printf(TEXT("WALK TABLE: %.4f of the run time removed, %.4f more of a Fallen City's, Last Stand %d; Warlord "
								 "%.2f; Veteran %.2f"),
							Held.RunTimeRemoved, Held.RunTimeRemovedOnFallenCities, Held.OneDayWalkWithinDaysOfFalling,
							Held.RemoveAnotherDungeonChance, Held.EmpirePointsIncrease));
	TestEqual(TEXT("**every run time node together: exactly half**"), Held.RunTimeRemoved, 0.5f, 0.00001f);
	TestEqual(TEXT("which is the most anything takes"), UCataclysmDayClock::MostRunTimeRemoved, 0.5f);
	TestEqual(TEXT("Imperial Roads at 10 points: a fifth"), Held.RunTimeRemovedOnFallenCities, 0.2f, 0.00001f);
	TestEqual(TEXT("The Last Stand: 7 days"), Held.OneDayWalkWithinDaysOfFalling, 7);
	TestEqual(TEXT("Opportunist at 5 points: the others wait 5 days"), Held.DaysTheOthersWaitAtAClear, 5.0f, 0.0001f);
	TestEqual(TEXT("Architect of Greed at 20 points: 40% of a tier"), Held.DungeonsStrongerByTierShare, 0.40f, 0.0001f);
	TestEqual(TEXT("The Collector's Decree: one more modifier"), Held.ModifiersMore, 1);
	TestEqual(TEXT("The Warlord: 15%"), Held.RemoveAnotherDungeonChance, 0.15f, 0.0001f);
	TestEqual(TEXT("Veteran's Edge at 10 points: +30%"), Held.EmpirePointsIncrease, 0.30f, 0.0001f);

	const TArray<TPair<FName, float>> OnePoint = {{Pacing, 0.01f}, {RapidDescent, 0.02f}, {FleetFooted, 0.10f}};
	for (const TPair<FName, float>& Node : OnePoint)
	{
		FCataclysmPassiveAllocation One;
		One.Add(Node.Key, 1);
		TestEqual(*FString::Printf(TEXT("one point of %s"), *Node.Key.ToString()), BonusesOf(One).RunTimeRemoved, Node.Value,
				  0.00001f);
	}
	return true;
}

/**
 * HUNTING GROUNDS STANDS WHERE CHARTED SHORTCUTS STOOD, ON A NEW ROW, AND RAISES COMMONS INSTEAD OF TAKING FLOORS. The
 * owner, 2026-12-30: "changing those to something like increasing enemy rarities?" Through the real tables: its 20 points
 * are a share of 0.5 (2.5% a point) in the player bonuses; 8 points are 0.2; the old row is
 * gone from the node table, so 20 points saved in it go back to the bank free and leave the allocation, while Lords of the
 * Deep keeps its 25. And the share reaches the floor: `BriefFor` copies it from the dungeon's identity, held between 0
 * and 1, and a War squad's rung is drawn at it (at a share of 1 no squad of 200 is Common; at 0 each is what it was).
 * Prints "HUNTING GROUNDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkHuntingGroundsTest,
	"Cataclysm.EmpireTreeWalk.HuntingGroundsRaisesCommonsOnANewRowAndChartedShortcutsPointsComeBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkHuntingGroundsTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	const UDataTable* NodeTable = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmEmpireTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: DT_EmpireTreeNodes"), NodeTable)
		|| !TestNotNull(TEXT("set-up: DT_EmpireTreeEffects"), EffectTable))
	{
		return false;
	}
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable, HuntingGrounds);
	if (!TestNotNull(TEXT("set-up: Hunting Grounds' row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("its name"), Row->NodeName, FString(TEXT("Hunting Grounds")));
	TestEqual(TEXT("its 20 points"), Row->MaxPoints, 20);
	TestTrue(TEXT("**Charted Shortcuts' row is gone**"),
			 UCataclysmEmpireTree::FindNode(NodeTable, RetiredChartedShortcuts) == nullptr);

	FCataclysmPassiveAllocation Full;
	Full.Add(HuntingGrounds, 20);
	FCataclysmPassiveAllocation Eight;
	Eight.Add(HuntingGrounds, 8);
	const float AtFull = UCataclysmEmpireTree::PlayerBonusesFor(NodeTable, EffectTable, Full).CommonEnemiesRaised;
	const float AtEight = UCataclysmEmpireTree::PlayerBonusesFor(NodeTable, EffectTable, Eight).CommonEnemiesRaised;
	const float AtNone =
		UCataclysmEmpireTree::PlayerBonusesFor(NodeTable, EffectTable, FCataclysmPassiveAllocation()).CommonEnemiesRaised;

	FCataclysmPassiveAllocation Saved;
	Saved.Add(RetiredChartedShortcuts, 20);
	Saved.Add(LordsOfTheDeep, 25);
	double Bank = 0.5;
	const int32 Returned = UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(NodeTable, Saved, Bank);

	AddInfo(FString::Printf(TEXT("HUNTING GROUNDS: 20 points raise %.3f of the Commons, 8 raise %.3f, none %.3f; %d "
								 "points of Charted Shortcuts returned, bank %.1f, Lords of the Deep holds %d"),
							AtFull, AtEight, AtNone, Returned, Bank, Saved.PointsIn(LordsOfTheDeep)));
	TestEqual(TEXT("**20 points: half the Commons**"), AtFull, 0.5f, 0.0001f);
	TestEqual(TEXT("8 points: a fifth"), AtEight, 0.2f, 0.0001f);
	TestEqual(TEXT("no point: none"), AtNone, 0.0f);
	TestEqual(TEXT("**20 points saved in Charted Shortcuts come back**"), Returned, 20);
	TestEqual(TEXT("to the bank, free"), Bank, 20.5, 0.0001);
	TestEqual(TEXT("and leave the allocation"), Saved.PointsIn(RetiredChartedShortcuts), 0);
	TestEqual(TEXT("CONTROL: Lords of the Deep keeps its 25"), Saved.PointsIn(LordsOfTheDeep), 25);

	// THE SHARE REACHES THE FLOOR. A dungeon's identity built by hand, as every rule of a brief is tested.
	FCataclysmDungeonIdentity Dungeon;
	Dungeon.DungeonSeed = 2741;
	Dungeon.TotalFloors = 10;
	const float BriefAtNone = FCataclysmDungeonFloorRules::BriefFor(Dungeon, 1).CommonEnemiesRaised;
	Dungeon.CommonEnemiesRaised = 0.5f;
	const float BriefAtHalf = FCataclysmDungeonFloorRules::BriefFor(Dungeon, 3).CommonEnemiesRaised;
	Dungeon.CommonEnemiesRaised = 7.0f;
	const float BriefAbove = FCataclysmDungeonFloorRules::BriefFor(Dungeon, 3).CommonEnemiesRaised;
	TestEqual(TEXT("a dungeon nobody raised: a brief at 0"), BriefAtNone, 0.0f);
	TestEqual(TEXT("**the brief carries the dungeon's share**"), BriefAtHalf, 0.5f, 0.0001f);
	TestEqual(TEXT("held at 1"), BriefAbove, 1.0f, 0.0001f);

	int32 CommonSquads = 0;
	int32 CommonSquadsRaised = 0;
	int32 SquadsMoved = 0;
	int32 SquadsLowered = 0;
	for (int32 Squad = 0; Squad < 200; ++Squad)
	{
		const int32 Was = FCataclysmFloorPopulator::DrawWarSquadRung(2741, Squad);
		const int32 AtNoShare = FCataclysmFloorPopulator::DrawWarSquadRung(2741, Squad, 0.0f);
		const int32 Raised = FCataclysmFloorPopulator::DrawWarSquadRung(2741, Squad, 1.0f);
		CommonSquads += Was == 0 ? 1 : 0;
		CommonSquadsRaised += Raised == 0 ? 1 : 0;
		SquadsMoved += Was != AtNoShare ? 1 : 0;
		SquadsLowered += Raised < Was ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("HUNTING GROUNDS: of 200 War squads %d are Common, %d at a share of 1; %d differ at no share, "
								 "%d are lower raised"),
							CommonSquads, CommonSquadsRaised, SquadsMoved, SquadsLowered));
	TestTrue(TEXT("set-up: some squads are Common at the table's weights"), CommonSquads > 0);
	TestEqual(TEXT("**at a share of 1 no War squad is Common**"), CommonSquadsRaised, 0);
	TestEqual(TEXT("at no share every squad is what it was"), SquadsMoved, 0);
	TestEqual(TEXT("and no squad is a lower rank raised"), SquadsLowered, 0);
	return true;
}

// ---------------------------------------------------------------------------
// The walk
// ---------------------------------------------------------------------------

/**
 * With no walk node the run charges the stored figure, in whole days: one storing none walks one day a floor; a hand-built
 * dungeon storing 7.5 days over 10 floors walks 8, a day on eight of its floors and none on two.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkNoneTest,
	"Cataclysm.EmpireTreeWalk.AWalkWithNoNodeIsChargedTheStoredFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkNoneTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	UCataclysmEmpireRun* Run = QuietRun(2741);
	const FCataclysmDungeon Stored = Walk(10, 7.5f);
	const FCataclysmDungeon None = Walk(12, 0.0f);
	int32 StoredCharged = 0;
	int32 StoredFree = 0;
	for (int32 Floor = 1; Floor <= Stored.Floors; ++Floor)
	{
		const int32 Days = Run->WalkDaysForFloor(Stored, Floor);
		StoredCharged += Days;
		StoredFree += Days == 0 ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("NO NODE: 7.5 stored walks %.2f, its floors %d, %d of them free; none stored %.2f, its first "
								 "floor %d and its last %d"),
							Run->EffectiveWalkDaysFor(Stored), StoredCharged, StoredFree, Run->EffectiveWalkDaysFor(None),
							Run->WalkDaysForFloor(None, 1), Run->WalkDaysForFloor(None, 12)));
	TestEqual(TEXT("7.5 days stored is walked in 8"), Run->EffectiveWalkDaysFor(Stored), 8.0f);
	TestEqual(TEXT("its 10 floors cost those 8 days between them"), StoredCharged, 8);
	TestEqual(TEXT("so two of them cost none"), StoredFree, 2);
	TestEqual(TEXT("none stored: 12 floors are 12 days"), Run->EffectiveWalkDaysFor(None), 12.0f);
	TestEqual(TEXT("a day on the first floor"), Run->WalkDaysForFloor(None, 1), 1);
	TestEqual(TEXT("and a day on the last"), Run->WalkDaysForFloor(None, 12), 1);
	return true;
}

/**
 * A SHARE OF THE WALK IS TAKEN OFF, AND NEVER MORE THAN HALF: a quarter off 40 days is 30; nine tenths, which no tree
 * reaches, is held at half. A Cow Level is not reduced, and a boss dungeon's one arena still costs its day.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkShareTest,
	"Cataclysm.EmpireTreeWalk.TheSharesAreAddedAndTakeHalfAtTheMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkShareTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Quarter;
	Quarter.RunTimeRemoved = 0.25f;
	FCataclysmEmpireTreeBonuses NineTenths;
	NineTenths.RunTimeRemoved = 0.9f;
	FCataclysmDungeon Boss = Walk(FCataclysmDungeon::ArenaScoredAsFloors, 1.0f, ECataclysmDungeonType::Cataclysm);
	Boss.Arenas = { ECataclysmType::War };
	UCataclysmEmpireRun* Steep = QuietRun(2741, NineTenths);
	const float Shortened = QuietRun(2741, Quarter)->EffectiveWalkDaysFor(Walk(40, 40.0f));
	const float Held = Steep->EffectiveWalkDaysFor(Walk(40, 40.0f));
	const float Odd = Steep->EffectiveWalkDaysFor(Walk(5, 5.0f));
	const float Cow = Steep->EffectiveWalkDaysFor(
		Walk(20, 40.0f, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::CowLevel));
	const float OneArena = Steep->EffectiveWalkDaysFor(Boss);

	AddInfo(FString::Printf(TEXT("SHARE: a quarter off 40 days %.2f; nine tenths off 40 %.2f and off 5 %.2f; a Cow Level %.2f; "
								 "the boss %.2f"),
							Shortened, Held, Odd, Cow, OneArena));
	TestEqual(TEXT("a quarter off 40 days"), Shortened, 30.0f, 0.0001f);
	TestEqual(TEXT("**nine tenths is held at half**"), Held, 20.0f, 0.0001f);
	TestEqual(TEXT("**and half of 5 days is 3, rounded up**"), Odd, 3.0f);
	TestEqual(TEXT("nine tenths counts as half removed"), Steep->RunTimeRemovedFrom(Walk(40, 40.0f)), 0.5f, 0.0001f);
	TestEqual(TEXT("a Cow Level cannot be reduced"), Cow, 40.0f, 0.0001f);
	TestEqual(TEXT("and none of it counts as removed"), Steep->RunTimeRemovedFrom(
		Walk(20, 40.0f, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::CowLevel)), 0.0f);
	TestEqual(TEXT("the boss's one arena is a day"), OneArena, 1.0f, 0.0001f);
	return true;
}

/**
 * IMPERIAL ROADS' SHARE IS FOR A FALLEN CITY DUNGEON, ADDED TO THE OTHERS AND INSIDE THE SAME HALF: a fifth alone takes 10
 * floors to 8 days, and an ordinary dungeon keeps its 10; with four tenths from the others it is held at half.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkRoadsTest,
	"Cataclysm.EmpireTreeWalk.ImperialRoadsReachesAFallenCityInsideTheHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkRoadsTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Roads;
	Roads.RunTimeRemovedOnFallenCities = 0.2f;
	FCataclysmEmpireTreeBonuses Both = Roads;
	Both.RunTimeRemoved = 0.4f;
	const FCataclysmDungeon Fallen = Walk(10, 0.0f, ECataclysmDungeonType::FallenCity);
	const FCataclysmDungeon Ordinary = Walk(10, 10.0f);
	UCataclysmEmpireRun* Alone = QuietRun(2741, Roads);
	UCataclysmEmpireRun* Together = QuietRun(2741, Both);
	AddInfo(FString::Printf(TEXT("IMPERIAL ROADS: alone %.2f days, an ordinary dungeon %.2f; with four tenths more %.2f and %.2f"),
							Alone->EffectiveWalkDaysFor(Fallen), Alone->EffectiveWalkDaysFor(Ordinary),
							Together->EffectiveWalkDaysFor(Fallen), Together->EffectiveWalkDaysFor(Ordinary)));
	TestEqual(TEXT("a fifth off a Fallen City dungeon's 10 days"), Alone->EffectiveWalkDaysFor(Fallen), 8.0f);
	TestEqual(TEXT("and nothing off an ordinary one's"), Alone->EffectiveWalkDaysFor(Ordinary), 10.0f);
	TestEqual(TEXT("**six tenths are held at half**"), Together->EffectiveWalkDaysFor(Fallen), 5.0f);
	TestEqual(TEXT("CONTROL: the ordinary one has its four tenths"), Together->EffectiveWalkDaysFor(Ordinary), 6.0f);
	return true;
}

/**
 * The Last Stand option (W5): an Outpost holding 50 with an ordinary dungeon resolving in 3 days is within 7 days of
 * falling, so a walk of a dungeon on it is one day; with that dungeon's timer at 9 days it is not, and the walk is its
 * 20. The scheduled loss counts a Quest timer inside 7 days at the ordinary row's 49, and 7 days of a Siege's share at
 * 10 a day plus 2.5 for each day it has stood: 140.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkLastStandTest,
	"Cataclysm.EmpireTreeWalk.TheLastStandOptionWalksADungeonOnAFallingCityInOneDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkLastStandTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses LastStand;
	LastStand.OneDayWalkWithinDaysOfFalling = 7;
	UCataclysmEmpireRun* Soon = QuietRun(2741, LastStand);
	UCataclysmEmpireRun* Later = QuietRun(2741, LastStand);
	UCataclysmEmpireRun* Counted = QuietRun(2741, LastStand);
	FCataclysmCity* SoonCity = FirstOf(*Soon, ECataclysmCityTier::Outpost);
	FCataclysmCity* LaterCity = FirstOf(*Later, ECataclysmCityTier::Outpost);
	FCataclysmCity* CountedCity = FirstOf(*Counted, ECataclysmCityTier::Outpost);
	if (!TestTrue(TEXT("set-up: an Outpost in each run"), SoonCity && LaterCity && CountedCity))
	{
		return false;
	}
	SoonCity->Defence = 50.0f;
	LaterCity->Defence = 50.0f;
	const FCataclysmDungeon Walked = Place(*Soon, 9001, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
										   *SoonCity, 50.0f, 20, 20.0f);
	Place(*Soon, 9002, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *SoonCity, 3.0f);
	const float SoonWalk = Soon->EffectiveWalkDaysFor(Walked);
	const FCataclysmDungeon NotYet = Place(*Later, 9001, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
										   *LaterCity, 50.0f, 20, 20.0f);
	Place(*Later, 9002, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *LaterCity, 9.0f);
	const float LaterWalk = Later->EffectiveWalkDaysFor(NotYet);

	const int32 CountedId = CountedCity->CityId;
	Place(*Counted, 9003, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::None, *CountedCity, 2.0f);
	const float QuestLoss = Counted->ScheduledDefenceLossOn(CountedId, 7);
	Counted->Dungeons.Empty();
	Counted->Clock->Timers.Empty();
	Place(*Counted, 9004, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::Siege, *CountedCity, 10000.0f);
	const float SiegeLoss = Counted->ScheduledDefenceLossOn(CountedId, 7);
	const float QuestRow = UCataclysmSurgeScheduler::SpecFor(ECataclysmDungeonType::Basic,
															 ECataclysmCityTier::Outpost).DefenceDamage;

	AddInfo(FString::Printf(TEXT("LAST STAND: a hit in 3 days walks %.1f, in 9 days %.1f; a Quest timer counts %.1f (the row "
								 "%.1f); a Siege's 7 days count %.1f"),
							SoonWalk, LaterWalk, QuestLoss, QuestRow, SiegeLoss));
	TestEqual(TEXT("a city a scheduled hit fells inside 7 days: one day"), SoonWalk, 1.0f, 0.0001f);
	TestEqual(TEXT("which counts as half its run time removed"), Soon->RunTimeRemovedFrom(Walked), 0.5f, 0.0001f);
	TestEqual(TEXT("CONTROL: and nothing is removed from the other"), Later->RunTimeRemovedFrom(NotYet), 0.0f);
	TestEqual(TEXT("CONTROL: the hit 9 days off: the walk's own 20"), LaterWalk, 20.0f, 0.0001f);
	TestEqual(TEXT("a Quest timer inside 7 days counts the ordinary row"), QuestLoss, QuestRow, 0.01f);
	TestEqual(TEXT("a Siege's 7 days: 7 x 10 + 2.5 x (1 + ... + 7)"), SiegeLoss, 140.0f, 0.01f);
	return true;
}

/**
 * THE RESPEC'S QUESTION NAMES THE DUNGEONS THAT WILL HIT UNDER THE EMPTY TREE, whose days it then passes. A dungeon with 4
 * days left of its own and 10 the tree gives shows 14, out of reach of a respec's five; without the tree it hits on the
 * fourth. Asking changes nothing, and the change itself leaves the timer that was forecast. (The tree moved floors, and
 * with them the timers, until 2027-01-01.)
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkRespecForecastTest,
	"Cataclysm.EmpireTreeWalk.TheRespecsWarningReadsTheTimersTheRespecLeaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkRespecForecastTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Ten;
	Ten.ResolveDaysAll = 10.0f;
	UCataclysmEmpireRun* Run = QuietRun(2741, Ten);
	const FCataclysmCity* Outpost = FirstOf(*Run, ECataclysmCityTier::Outpost);
	if (!TestNotNull(TEXT("set-up: an Outpost"), Outpost))
	{
		return false;
	}
	Place(*Run, 940, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *Outpost, 16.0f, 4, 4.0f);
	Run->Clock->Timers.Last().DaysUntilResolve = 4.0f;

	const FCataclysmEmpireTreeBonuses Empty;
	const FString AsShown = UCataclysmEmpireMapLayout::TimersRunningOutText(Run, 5);
	const TArray<FCataclysmTimerForecast> Forecast = Run->TimersRunningOutUnder(Empty, 5);
	const FString Warning = UCataclysmEmpireMapLayout::TimersRunningOutTextUnder(Run, 5, Empty);
	const FCataclysmDungeonTimer AskedTimer = *Run->Clock->FindTimer(940);
	const float AskedTree = Run->Clock->DaysUntilResolveFor(940);
	Run->ChangeTreeBonuses(Empty);
	const float Left = Run->Clock->DaysUntilResolveFor(940);

	AddInfo(FString::Printf(TEXT("RESPEC FORECAST: as shown \"%s\"; under the empty tree \"%s\"; then %.0f days left"),
							*AsShown, *Warning, Left));
	TestTrue(TEXT("CONTROL: with the timers shown, none runs out within five days"), AsShown.IsEmpty());
	if (TestEqual(TEXT("**under the empty tree one does**"), Forecast.Num(), 1))
	{
		TestEqual(TEXT("this one"), Forecast[0].DungeonId, 940);
		TestEqual(TEXT("**on the fourth day**"), Forecast[0].Day, Run->Day() + 4);
	}
	TestTrue(TEXT("and the warning names it"), Warning.Contains(TEXT("dungeon 940 (")));
	TestEqual(TEXT("asking changed no timer"), AskedTimer.DaysUntilResolve, 4.0f);
	TestEqual(TEXT("nor its length"), AskedTimer.ResolveDays, 16.0f);
	TestEqual(TEXT("nor the tree's days"), AskedTree, 14.0f);
	TestEqual(TEXT("**and the change leaves the four days forecast**"), Left, 4.0f);
	return true;
}

// ---------------------------------------------------------------------------
// A clear
// ---------------------------------------------------------------------------

/**
 * The Warlord at a certain chance removes the other dungeon on the city that resolves soonest, never a Fallen City
 * dungeon, through `RemoveDungeon`: the clear counts once and the run's stream does not move. CONTROL: at no chance
 * nothing is removed.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkWarlordTest,
	"Cataclysm.EmpireTreeWalk.TheWarlordRemovesTheSoonestOtherDungeonOnTheCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkWarlordTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Certain;
	Certain.RemoveAnotherDungeonChance = 1.0f;
	UCataclysmEmpireRun* Run = QuietRun(2741, Certain);
	UCataclysmEmpireRun* Control = QuietRun(2741);
	int32 Removed[2] = { INDEX_NONE, INDEX_NONE };
	int32 Left[2] = { 0, 0 };
	int32 Cleared[2] = { 0, 0 };
	int32 StreamBefore = 0;
	int32 StreamAfter = 0;
	UCataclysmEmpireRun* Runs[2] = { Run, Control };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UCataclysmEmpireRun& Each = *Runs[Index];
		const FCataclysmCity* Bulwark = FirstOf(Each, ECataclysmCityTier::Bulwark);
		if (!TestNotNull(TEXT("set-up: a Bulwark"), Bulwark))
		{
			return false;
		}
		const FCataclysmCity City = *Bulwark;
		Place(Each, 9001, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, City, 30.0f);
		Place(Each, 9002, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, City, 10.0f);
		Place(Each, 9003, ECataclysmDungeonType::FallenCity, ECataclysmDungeonSubType::None, City, 5.0f);
		Place(Each, 9004, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, City, 50.0f);
		if (Index == 0)
		{
			StreamBefore = Each.Stream.GetCurrentSeed();
		}
		Each.ClearDungeon(9004);
		if (Index == 0)
		{
			StreamAfter = Each.Stream.GetCurrentSeed();
		}
		Removed[Index] = Each.LastDungeonTheWarlordRemoved;
		Left[Index] = Each.Dungeons.Num();
		Cleared[Index] = Each.DungeonsCleared;
	}

	AddInfo(FString::Printf(TEXT("WARLORD: removed %d, %d left, %d cleared, stream %s; at no chance removed %d, %d left"),
							Removed[0], Left[0], Cleared[0], StreamBefore == StreamAfter ? TEXT("unmoved") : TEXT("MOVED"),
							Removed[1], Left[1]));
	TestEqual(TEXT("the soonest other dungeon that is not a Fallen City's"), Removed[0], 9002);
	TestEqual(TEXT("two left: the 30-day one and the Fallen City's"), Left[0], 2);
	TestEqual(TEXT("the clear counted once"), Cleared[0], 1);
	TestEqual(TEXT("and the run's stream did not move"), StreamAfter, StreamBefore);
	TestEqual(TEXT("CONTROL: at no chance nothing is removed"), Removed[1], static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("CONTROL: three left"), Left[1], 3);
	return true;
}

/**
 * The Warlord at its 15% removes another dungeon at about that rate, and the same run rolls the same: 100 clears, each
 * beside one other dungeon, remove between 5 and 30 of them, and a second run on the same seed removes the same ones.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkWarlordRateTest,
	"Cataclysm.EmpireTreeWalk.TheWarlordsRollIsAboutItsChanceAndRollsTheSameAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkWarlordRateTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Warlord;
	Warlord.RemoveAnotherDungeonChance = 0.15f;
	TArray<int32> Removals[2];
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		UCataclysmEmpireRun* Run = QuietRun(2741, Warlord);
		const FCataclysmCity* Bulwark = FirstOf(*Run, ECataclysmCityTier::Bulwark);
		if (!TestNotNull(TEXT("set-up: a Bulwark"), Bulwark))
		{
			return false;
		}
		const FCataclysmCity City = *Bulwark;
		for (int32 Clear = 0; Clear < 100; ++Clear)
		{
			const int32 Cleared = 10000 + 2 * Clear;
			Place(*Run, Cleared, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, City, 50.0f);
			Place(*Run, Cleared + 1, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, City, 40.0f);
			Run->ClearDungeon(Cleared);
			if (Run->LastDungeonTheWarlordRemoved == Cleared + 1)
			{
				Removals[Pass].Add(Cleared);
			}
			else
			{
				Run->ClearDungeon(Cleared + 1);
			}
		}
	}

	AddInfo(FString::Printf(TEXT("WARLORD RATE: %d of 100 clears removed another; again %d, the same %s"),
							Removals[0].Num(), Removals[1].Num(), Removals[0] == Removals[1] ? TEXT("yes") : TEXT("NO")));
	TestTrue(TEXT("between 5 and 30 of 100 at 15%"), Removals[0].Num() >= 5 && Removals[0].Num() <= 30);
	TestTrue(TEXT("and the same run rolls the same"), Removals[0] == Removals[1]);
	return true;
}

/**
 * Veteran's Edge at 10 points pays 1.3 times a clear's award (W7): two runs on one seed clear the same dungeon.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkVeteranTest,
	"Cataclysm.EmpireTreeWalk.VeteransEdgeRaisesAClearsAward",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkVeteranTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Veteran;
	Veteran.EmpirePointsIncrease = 0.3f;
	UCataclysmEmpireRun* Plain = QuietRun(2741);
	UCataclysmEmpireRun* Raised = QuietRun(2741, Veteran);
	double Awards[2] = { 0.0, 0.0 };
	UCataclysmEmpireRun* Runs[2] = { Plain, Raised };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FCataclysmCity* Bulwark = FirstOf(*Runs[Index], ECataclysmCityTier::Bulwark);
		if (!TestNotNull(TEXT("set-up: a Bulwark"), Bulwark))
		{
			return false;
		}
		Place(*Runs[Index], 9001, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *Bulwark, 50.0f);
		Runs[Index]->ClearDungeon(9001);
		Awards[Index] = Runs[Index]->LastEmpirePointsAwarded;
	}

	AddInfo(FString::Printf(TEXT("VETERAN: %.4f without, %.4f with"), Awards[0], Awards[1]));
	TestTrue(TEXT("set-up: the clear paid something"), Awards[0] > 0.0);
	TestEqual(TEXT("1.3 times the award"), Awards[1], Awards[0] * 1.3, 0.0001);
	return true;
}


// ---------------------------------------------------------------------------
// Whole days -- the owner, 2026-12-21 and 2027-01-01
// ---------------------------------------------------------------------------

/**
 * THE OWNER, 2026-12-21: "for some reason i'm getting dungeon walk times of decimals. We've been over this, you can't
 * have .x of a day. It's either a day or it isn't. ... it needs to round to the nearest whole number." And 2027-01-01, of a
 * map that was to read "Day 12.5": "We've already discussed this, days are whole numbers". The walk is rounded once, in
 * `UCataclysmEmpireRun::EffectiveWalkDaysFor`; each floor is charged whole days by `WalkDaysForFloor`; a dungeon's timer is
 * rounded where `UCataclysmSurgeScheduler::MakeDungeon` rolls it. `Cataclysm.WholeDayWalk.` selects these and nothing else.
 *
 * THE PART OF A DAY LEFT OVER IS ROLLED ONCE FOR EACH DUNGEON since dungeons became 3 to 15 floors deep, where 1% is less
 * than a sixth of a day. The owner, 2027-01-01, asked "Should each dungeon roll for the leftover part of a day?": "Yes, roll
 * it". Here 4,000 dungeons of one run, numbered one after the other as a run numbers them: a walk worked out as 9.5 days
 * is 9 for half of them and 10 for the others, one of 4.95 is 4 for one in twenty. Each dungeon's walk is the same each
 * time it is asked for, and comes from the run's seed and the dungeon's number, which a save holds; another run's dungeon of
 * the same number rolls its own; and a walk that comes out whole is that for every dungeon.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkLeftoverTest,
	"Cataclysm.WholeDayWalk.APartOfADayLeftOverIsRolledOnceForEachDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkLeftoverTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	struct FCase
	{
		float Removed;
		int32 Floors;
		/** The walk's two whole days, and the share of the dungeons that take the longer. */
		int32 Short;
		float LongShare;
	};
	const TArray<FCase> Cases = {
		{ 0.05f, 10, 9, 0.5f },   // 9.5
		{ 0.10f, 5, 4, 0.5f },    // 4.5
		{ 0.01f, 5, 4, 0.95f },   // 4.95: one point of Pacing on the smallest ring's deepest dungeon
		{ 0.01f, 15, 14, 0.85f }, // 14.85
		{ 0.30f, 12, 8, 0.4f },   // 8.4
		{ 0.30f, 8, 5, 0.6f },    // 5.6
		{ 0.20f, 10, 8, 0.0f },   // 8, whole
		{ 0.40f, 15, 9, 0.0f },   // 9, whole
	};
	constexpr int32 Dungeons = 4000;
	for (const FCase& Case : Cases)
	{
		FCataclysmEmpireTreeBonuses Bonuses;
		Bonuses.RunTimeRemoved = Case.Removed;
		UCataclysmEmpireRun* Run = QuietRun(2741, Bonuses);
		UCataclysmEmpireRun* SameSeed = QuietRun(2741, Bonuses);
		UCataclysmEmpireRun* Other = QuietRun(2742, Bonuses);
		FCataclysmDungeon Dungeon = Walk(Case.Floors, static_cast<float>(Case.Floors));
		int32 Long = 0;
		int32 Neither = 0;
		int32 Changed = 0;
		int32 OtherwiseInTheOtherRun = 0;
		for (int32 Id = 1; Id <= Dungeons; ++Id)
		{
			Dungeon.DungeonId = Id;
			const float Days = Run->EffectiveWalkDaysFor(Dungeon);
			Long += Days == static_cast<float>(Case.Short + 1) ? 1 : 0;
			Neither += Days != static_cast<float>(Case.Short) && Days != static_cast<float>(Case.Short + 1) ? 1 : 0;
			Changed += Days != Run->EffectiveWalkDaysFor(Dungeon) || Days != SameSeed->EffectiveWalkDaysFor(Dungeon) ? 1 : 0;
			OtherwiseInTheOtherRun += Days != Other->EffectiveWalkDaysFor(Dungeon) ? 1 : 0;
		}
		const float Share = static_cast<float>(Long) / Dungeons;
		// FOUR STANDARD ERRORS of a share of 4,000 draws, and nothing where the walk comes out whole.
		const float Most = 4.0f * FMath::Sqrt(Case.LongShare * (1.0f - Case.LongShare) / Dungeons);
		AddInfo(FString::Printf(TEXT("LEFTOVER DAY: %.2f off %d floors: %d of %d dungeons take %d days, the others %d; %d differ "
									 "in another run"),
								Case.Removed, Case.Floors, Long, Dungeons, Case.Short + 1, Case.Short, OtherwiseInTheOtherRun));
		TestTrue(*FString::Printf(TEXT("**%.2f off %d floors: %.3f of the dungeons take the longer walk, as the part left over "
									   "says (%.2f)**"),
								  Case.Removed, Case.Floors, Share, Case.LongShare),
				 FMath::Abs(Share - Case.LongShare) <= Most);
		TestEqual(TEXT("no walk is anything but one of the two whole days"), Neither, 0);
		TestEqual(TEXT("and none changes when it is asked for again, in a run of the same seed too"), Changed, 0);
		TestEqual(TEXT("another run's dungeons roll their own, unless nothing is left over"), OtherwiseInTheOtherRun > 0,
				  Case.LongShare > 0.0f);
		TestEqual(TEXT("and the share removed is the nodes' own"), Run->RunTimeRemovedFrom(Dungeon), Case.Removed, 0.0001f);
	}
	return true;
}

/**
 * ONE POINT MORE NEVER MAKES A WALK LONGER, whatever a dungeon rolled: its draw stays and the days worked out only fall. 200
 * dungeons of each depth from 3 to 15 floors at every percent from 1 to 50, and at the last each is walked in its least.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkNeverLongerTest,
	"Cataclysm.WholeDayWalk.OnePointMoreNeverMakesAWalkLonger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkNeverLongerTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	constexpr int32 Fewest = 3;
	constexpr int32 Deepest = 15;
	constexpr int32 OfEachDepth = 200;
	UCataclysmEmpireRun* Run = QuietRun(2741);
	TArray<float> Before;
	Before.Init(static_cast<float>(Deepest), (Deepest - Fewest + 1) * OfEachDepth);
	int32 Longer = 0;
	int32 Shorter = 0;
	int32 NotAtTheLeast = 0;
	for (int32 Percent = 1; Percent <= 50; ++Percent)
	{
		FCataclysmEmpireTreeBonuses Bonuses;
		Bonuses.RunTimeRemoved = static_cast<float>(Percent) / 100.0f;
		Run->SetTreeBonuses(Bonuses);
		for (int32 Index = 0; Index < Before.Num(); ++Index)
		{
			const int32 Floors = Fewest + Index / OfEachDepth;
			FCataclysmDungeon Dungeon = Walk(Floors, static_cast<float>(Floors));
			Dungeon.DungeonId = Index + 1;
			const float Days = Run->EffectiveWalkDaysFor(Dungeon);
			Longer += Days > Before[Index] ? 1 : 0;
			Shorter += Percent > 1 && Days < Before[Index] ? 1 : 0;
			NotAtTheLeast += Percent == 50 && Days != Dungeon.MinimumWalkDays() ? 1 : 0;
			Before[Index] = Days;
		}
	}
	AddInfo(FString::Printf(TEXT("ONE POINT MORE: %d dungeons, %d walks became shorter, %d longer"), Before.Num(), Shorter, Longer));
	TestEqual(TEXT("**no walk becomes longer with a percent more**"), Longer, 0);
	TestTrue(TEXT("CONTROL: walks become shorter"), Shorter > Before.Num());
	TestEqual(TEXT("and at half the run time each is walked in its least"), NotAtTheLeast, 0);
	return true;
}

/**
 * NO WALK IS UNDER A DAY, AND NONE GOES BELOW HALF ITS FLOORS, ROUNDED UP: at half the run time one floor and two are one
 * day each, three are 2, five are 3, ten are 5 and fifteen are 8.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkLeastTest,
	"Cataclysm.WholeDayWalk.AWalkReducedBelowADayStillCostsOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkLeastTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Half;
	Half.RunTimeRemoved = 0.5f;
	UCataclysmEmpireRun* Run = QuietRun(2741, Half);
	const int32 Least[][2] = { { 1, 1 }, { 2, 1 }, { 3, 2 }, { 5, 3 }, { 10, 5 }, { 15, 8 } };
	for (const int32(&Each)[2] : Least)
	{
		// FIFTY DUNGEONS, whatever each of them rolls: half of five floors is 2.5, and its 2 is below the least.
		FCataclysmDungeon Dungeon = Walk(Each[0], static_cast<float>(Each[0]));
		int32 Otherwise = 0;
		for (Dungeon.DungeonId = 1; Dungeon.DungeonId <= 50; ++Dungeon.DungeonId)
		{
			Otherwise += Run->EffectiveWalkDaysFor(Dungeon) != static_cast<float>(Each[1]) ? 1 : 0;
		}
		TestEqual(*FString::Printf(TEXT("**%d floors at half the run time are %d days for every dungeon**"), Each[0], Each[1]),
				  Otherwise, 0);
	}
	const FCataclysmDungeon Two = Walk(2, 2.0f);
	TestEqual(TEXT("the one floor is charged its day"), Run->WalkDaysForFloor(Walk(1, 1.0f), 1), 1);
	TestEqual(TEXT("the two floors are charged one day between them"),
			  Run->WalkDaysForFloor(Two, 1) + Run->WalkDaysForFloor(Two, 2), 1);
	return true;
}

/**
 * Every floor is charged whole days, the floors of a whole walk add up to exactly the figure the screen shows, and the
 * clock spends exactly that many days with no part of one left over. Spent through `SpendFloorTime` outside a dungeon,
 * where each whole day runs at once and gives a report, so the reports count the days. A 7-day walk over 10 floors is
 * the case a float rate of 0.7 a floor got wrong. A HORDE'S WAVES ARE ITS FLOORS HERE, two for each floor of its depth, so
 * ten waves cost five days. A walk left after 3 of its 10 floors has spent whole days only. The game mode's own call,
 * `WalkDaysForFloor` of the floor just reached, is held by `tools/tests/test_empire_tree_walk_and_depth.py`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkFloorsTest,
	"Cataclysm.WholeDayWalk.EveryFloorIsChargedWholeDaysAndAWalkSpendsTheFigureShown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkFloorsTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	struct FCase
	{
		int32 Floors;
		float Removed;
		bool bHorde;
	};
	const TArray<FCase> Cases = { { 10, 0.3f, false }, { 10, 0.25f, false }, { 3, 0.1f, false }, { 7, 0.15f, false },
								  { 15, 0.3f, false }, { 5, 0.5f, false }, { 5, 0.0f, true }, { 5, 0.3f, true } };
	int32 Wrong = 0;
	for (const FCase& Case : Cases)
	{
		FCataclysmEmpireTreeBonuses Bonuses;
		Bonuses.RunTimeRemoved = Case.Removed;
		UCataclysmEmpireRun* Run = QuietRun(2741, Bonuses);
		FCataclysmDungeon Dungeon = Walk(Case.Floors, static_cast<float>(Case.Floors), ECataclysmDungeonType::Basic,
										 Case.bHorde ? ECataclysmDungeonSubType::Horde : ECataclysmDungeonSubType::None);
		Dungeon.bShortDepth = true;
		const int32 Walked = Dungeon.FloorsWalked();
		const float Figure = Run->EffectiveWalkDaysFor(Dungeon);
		const FString Shown = UCataclysmEmpireMapLayout::WalkDaysShown(Figure);

		int32 Charged = 0;
		int32 Reports = 0;
		bool bEachAtMostCeil = true;
		const int32 MostAFloor = FMath::CeilToInt(Figure / static_cast<float>(Walked));
		for (int32 Floor = 1; Floor <= Walked; ++Floor)
		{
			const int32 Days = Run->WalkDaysForFloor(Dungeon, Floor);
			bEachAtMostCeil &= Days >= 0 && Days <= MostAFloor;
			Charged += Days;
			Reports += Run->SpendFloorTime(static_cast<float>(Days)).Num();
		}
		AddInfo(FString::Printf(TEXT("WHOLE DAY FLOORS: %d floors less %.2f, %d walked: \"%s\", charged %d, the clock ran %d "
									 "days, %.4f of a day left"),
								Case.Floors, Case.Removed, Walked, *Shown, Charged, Reports, Run->Clock->PartialDay));
		const bool bRight = Shown == FString::Printf(TEXT("walk %d day%s"), Charged, Charged == 1 ? TEXT("") : TEXT("s"))
			&& Walked == (Case.bHorde ? 2 : 1) * Case.Floors && Reports == Charged && Run->Clock->PartialDay == 0.0f
			&& bEachAtMostCeil;
		Wrong += bRight ? 0 : 1;
	}
	TestEqual(TEXT("**every walk's floors add up to the figure shown, and the clock ran exactly that, nothing left**"),
			  Wrong, 0);

	// THE 7-DAY WALK OVER 10 FLOORS, LEFT AFTER 3: whole days, and no part of one carried.
	FCataclysmEmpireTreeBonuses ThreeTenths;
	ThreeTenths.RunTimeRemoved = 0.3f;
	UCataclysmEmpireRun* Run = QuietRun(2741, ThreeTenths);
	const FCataclysmDungeon Ten = Walk(10, 10.0f);
	int32 Left = 0;
	for (int32 Floor = 1; Floor <= 3; ++Floor)
	{
		Left += Run->SpendFloorTime(static_cast<float>(Run->WalkDaysForFloor(Ten, Floor))).Num();
	}
	AddInfo(FString::Printf(TEXT("WHOLE DAY LEFT EARLY: 3 of 10 floors of a 7-day walk ran %d days, %.4f of a day left"),
							Left, Run->Clock->PartialDay));
	TestEqual(TEXT("the walk is 7 days"), Run->EffectiveWalkDaysFor(Ten), 7.0f);
	TestEqual(TEXT("3 of its 10 floors ran 2 whole days"), Left, 2);
	TestEqual(TEXT("and carried no part of one"), Run->Clock->PartialDay, 0.0f);
	return true;
}

/**
 * NO WALK FIGURE REACHES THE SCREEN WITH A FRACTION, for every reduction the tree's run time nodes can give: Pacing and
 * Rapid Descent at every point count from 0 to 10, with and without Fleet Footed, added up through the real tables, on
 * every depth from 1 to 30 floors. The figure is a whole number, between half the floors rounded up and the floors, its
 * words hold no ".", and one more point of Pacing never makes a walk longer.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkScreenTest,
	"Cataclysm.WholeDayWalk.NoWalkFigureReachesTheScreenWithAFraction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkScreenTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	if (!TestNotNull(TEXT("set-up: DT_EmpireTreeEffects"), UCataclysmEmpireTree::LoadEffectTable()))
	{
		return false;
	}
	constexpr int32 Deepest = 30;
	int32 Checked = 0;
	int32 Wrong = 0;
	int32 Reduced = 0;
	int32 Longer = 0;
	FString First;
	for (int32 RapidPoints = 0; RapidPoints <= 10; ++RapidPoints)
	{
		for (const bool bFleet : { false, true })
		{
			TArray<float> Before;
			Before.Init(MAX_flt, Deepest + 1);
			for (int32 PacingPoints = 0; PacingPoints <= 10; ++PacingPoints)
			{
				FCataclysmPassiveAllocation Tree;
				if (PacingPoints > 0)
				{
					Tree.Add(Pacing, PacingPoints);
				}
				if (RapidPoints > 0)
				{
					Tree.Add(RapidDescent, RapidPoints);
				}
				if (bFleet)
				{
					Tree.Add(FleetFooted, 1);
				}
				UCataclysmEmpireRun* Run = QuietRun(2741, BonusesOf(Tree));
				for (int32 Floors = 1; Floors <= Deepest; ++Floors)
				{
					// A DUNGEON OF ITS OWN FOR EVERY DEPTH, the same through all the points, so its roll stays as it is.
					FCataclysmDungeon Dungeon = Walk(Floors, static_cast<float>(Floors));
					Dungeon.DungeonId = Floors;
					const float Figure = Run->EffectiveWalkDaysFor(Dungeon);
					const FString Shown = UCataclysmEmpireMapLayout::WalkDaysShown(Figure);
					++Checked;
					Reduced += Figure < static_cast<float>(Floors) ? 1 : 0;
					Longer += Figure > Before[Floors] ? 1 : 0;
					Before[Floors] = Figure;
					if (Figure != FMath::RoundToFloat(Figure) || Shown.Contains(TEXT("."))
						|| Figure < static_cast<float>(FMath::DivideAndRoundUp(Floors, 2)) || Figure > static_cast<float>(Floors))
					{
						++Wrong;
						if (First.IsEmpty())
						{
							First = FString::Printf(TEXT("Pacing %d, Rapid Descent %d, Fleet Footed %d, %d floors: %f, "
														 "\"%s\""),
													PacingPoints, RapidPoints, bFleet ? 1 : 0, Floors, Figure, *Shown);
						}
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("WHOLE DAY SCREEN: %d walks checked, %d reduced, %d wrong, %d longer by a point of Pacing%s%s"),
							Checked, Reduced, Wrong, Longer, First.IsEmpty() ? TEXT("") : TEXT("; the first wrong: "), *First));
	TestTrue(TEXT("set-up: the reductions reached most of the walks"), Reduced > Checked / 2);
	TestEqual(TEXT("**no walk figure or its words holds a fraction, and none is outside its half**"), Wrong, 0);
	TestEqual(TEXT("and no point of Pacing makes a walk longer"), Longer, 0);
	return true;
}

/**
 * A dungeon's timer is rolled as a whole number of days, and the screen's "days left" is the day it bites. Until
 * 2026-12-21 the timer kept the fraction of its jitter, bit on the first whole day at or after it, and was printed
 * rounded to the nearest, so a timer of 3.4 days showed "3 days left" and bit on the fourth. Forty dungeons rolled on
 * an Outpost through `MakeDungeon`, each placed on the run's clock and counted down day by day to its resolve.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkTimerTest,
	"Cataclysm.WholeDayWalk.ARolledTimerIsWholeAndTheScreenShowsTheDayItBites",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkTimerTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	UCataclysmEmpireRun* Run = QuietRun(2741);
	const FCataclysmCity* Outpost = FirstOf(*Run, ECataclysmCityTier::Outpost);
	if (!TestNotNull(TEXT("set-up: an Outpost"), Outpost))
	{
		return false;
	}
	FRandomStream Stream(2121);
	int32 Fractions = 0;
	int32 Wrong = 0;
	TSet<int32> Timers;
	for (int32 Roll = 0; Roll < 40; ++Roll)
	{
		const FCataclysmDungeon Made = Run->Surges->MakeDungeon(8000 + Roll, *Outpost, Run->Day(), Stream);
		Fractions += Made.ResolveDays != FMath::RoundToFloat(Made.ResolveDays) ? 1 : 0;
		Timers.Add(FMath::RoundToInt(Made.ResolveDays));

		Run->Dungeons.Add(Made);
		Run->Clock->AddDungeon(Made.DungeonId, Made.Floors);
		Run->Clock->SetResolveDays(Made.DungeonId, Made.ResolveDays);
		const FString Line = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, Made.DungeonId);
		const int32 Shown = FMath::RoundToInt(Run->Clock->DaysUntilResolveFor(Made.DungeonId));

		int32 Days = 0;
		bool bBit = false;
		while (!bBit && Days < 1000)
		{
			++Days;
			bBit = Run->Clock->AdvanceDay().Contains(Made.DungeonId);
		}
		const bool bRight = bBit && Days == Shown && Line.Contains(FString::Printf(TEXT(", %d days left"), Shown));
		if (!bRight)
		{
			++Wrong;
			AddInfo(FString::Printf(TEXT("WHOLE DAY TIMER WRONG: %.3f days, shown %d, bit after %d: \"%s\""),
									Made.ResolveDays, Shown, Days, *Line));
		}
		Run->Clock->Timers.Empty();
		Run->Dungeons.Empty();
	}
	AddInfo(FString::Printf(TEXT("WHOLE DAY TIMER: 40 rolled, %d with a fraction, %d different timers, %d shown wrong"),
							Fractions, Timers.Num(), Wrong));
	TestEqual(TEXT("**every rolled timer is a whole number of days**"), Fractions, 0);
	TestTrue(TEXT("and the jitter still varies them"), Timers.Num() > 1);
	TestEqual(TEXT("**the days left shown is the day it bites, for every one**"), Wrong, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
