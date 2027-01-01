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
 * The empire upgrade tree's nodes for a dungeon's walk and depth, and for a clear. Issue #2741 slice 4: the 19 nodes the
 * coordinating session's W1 to W9 of 2026-11-19 ruled on --
 *
 *   the walk    read where it is charged: the stored walk days, less the flat days (The Delver, Opportunist, Imperial
 *               Roads; Sovereign's Haste until 2026-12-17), times the share left (Pacing, Rapid Descent since
 *               2026-12-04, Fleet Footed; Overclock and Temporal Mastery until 2026-12-06), never below half the
 *               dungeon's base depth, rounded up (the owner's text and answers of 2026-12-17; one day until then); a
 *               Cow Level not reduced; The Last Stand option one day on a city the hits scheduled over 7 days would fell
 *   Tactical    since 2026-12-17 a dungeon rolled with 50 floors or more is made with half of them, before every floor
 *     Entry     modifier, a Fallen City's included and the boss dungeon's not; until then it halved the walk
 *   the depth   added when a dungeon is made, and to a standing one when the tree is changed (since 2026-12-31), and
 *               counted in `UpgradeFloors`, so the timer grows and the hit does not:
 *               Deep Boring, Architect of Greed, Exclusionary Mapping (until 2026-12-17), Charted Shortcuts and Collapsed Passages since
 *               2026-12-06, The Collector's Decree, Architectural Insight to
 *               +10, and Infinite Depths per active type but not on the boss
 *   a clear     The Warlord's 15% to remove the soonest other dungeon on the city; Veteran's Edge's +3% a point on the
 *               award
 *
 * `Cataclysm.EmpireTreeWalk.` IS A NEW GROUP and selects these and nothing else. `Cataclysm.WholeDayWalk.`, at the end
 * of this file, holds the owner's rule of 2026-12-21 that a walk and a timer are whole days. A RUN MADE BY HAND, handed bonuses
 * through `UCataclysmEmpireRun::SetTreeBonuses`; the first two tests add the nodes up through the real tables.
 */
namespace CataclysmEmpireTreeWalkTest
{
	// The tree file's identifiers, by the node names the table gives them.
	const FName Pacing(TEXT("basic_00000029"));					// -1% walk a point, 10 points (2.5% until 2026-12-17)
	const FName HuntingGrounds(TEXT("basic_expl_t3h"));			// 2.5% of the Commons raised a point, 20 points (2026-12-30)
	const FName RetiredChartedShortcuts(TEXT("basic_expl_t3g")); // -1 floor a point, 20 points, until 2026-12-30
	const FName CollapsedPassages(TEXT("basic_expl_t4f"));		// -1 floor a point, 25 points (Temporal Mastery until then)
	const FName FleetFooted(TEXT("keystone_0000002b"));			// -12% walk
	const FName TacticalEntry(TEXT("keystone_0000002d"));		// floors halved from 50 (the walk above 50 until 2026-12-17)
	const FName Opportunist(TEXT("basic_expl_t1e"));			// -1 day a point alone on its city, 5 points
	const FName SovereignsHaste(TEXT("keystone_0000002x"));		// experience since 2026-12-17 (slice 5); was -1 day a type
	const FName ImperialRoads(TEXT("basic_arch_t3d"));			// -1 day a point on a Fallen City dungeon, 10 points
	const FName RapidDescent(TEXT("basic_expl_t3e"));			// -2.5% walk a point, 10 points (ruled 2026-12-04)
	const FName DeepBoring(TEXT("basic_0000002g"));				// +1 floor a point, 10 points
	const FName ArchitectOfGreed(TEXT("basic_0000002l"));		// +1 floor a point, 20 points
	const FName ExclusionaryMapping(TEXT("basic_0000002f"));	// experience since 2026-12-17 (slice 5); was -1 floor
	const FName InfiniteDepths(TEXT("basic_expl_t4c"));			// +2 floors a point per active type, 10 points
	const FName ArchitecturalInsight(TEXT("basic_expl_t2g"));	// +1 floor a point per 10 Architect points, to +10
	const FName VeteransEdge(TEXT("basic_expl_t1d"));			// +3% empire points a point, 10 points
	const FName Foundation(TEXT("basic_0000000v"));				// an Architect node, for Architectural Insight's steps
	const FName Foundations(TEXT("capstone_0000000m"));			// option 2, The Delver: -5 days
	const FName Edicts(TEXT("capstone_0000000n"));				// option 2, The Collector's Decree: +10 floors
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

	/**
	 * A dungeon standing on a city as the scheduler makes one: rolled with this many floors, `Moved` by upgrades, its walk
	 * and its timer those of its depth, with this many days of it left.
	 */
	void Stand(UCataclysmEmpireRun& Run, int32 DungeonId, const FCataclysmCity& City, int32 Rolled, int32 Moved, float DaysLeft,
			   ECataclysmDungeonSubType SubType = ECataclysmDungeonSubType::None,
			   ECataclysmDungeonType Type = ECataclysmDungeonType::Basic)
	{
		const int32 Floors = Rolled + Moved;
		FCataclysmDungeon& Made =
			Place(Run, DungeonId, Type, SubType, City, UCataclysmDayClock::WholeDays(UCataclysmDayClock::ResolveDaysFor(Floors)),
				  Floors, UCataclysmSurgeScheduler::WalkDaysAsMade(Floors, SubType, City));
		Made.UpgradeFloors = Moved;
		Made.FloorsRolled = Rolled;
		Run.Clock->Timers.Last().DaysUntilResolve = DaysLeft;
	}

	/** Buys a city one upgrade with this effect, for nothing and finished at once. */
	bool Buy(UCataclysmEmpireRun& Run, int32 CityId, const TCHAR* Row, ECataclysmCityUpgradeEffect Effect, float Value)
	{
		FCataclysmCityUpgrade Upgrade;
		Upgrade.RowName = FName(Row);
		Upgrade.Effect = Effect;
		Upgrade.Value = Value;
		return Run.BuyCityUpgrade(CityId, Upgrade, 0, 0, 0) == ECataclysmCityUpgradeResult::Bought;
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
 * The walk and depth nodes add up through the generated tables: Pacing at 1% (the owner's text of 2026-12-17; 2.5% until
 * then) and Rapid Descent at 2.5%, 10 points each, and Fleet Footed leave 0.99^10 x 0.975^10 x 0.88 of a walk, the
 * simulation's `run_days_mult`; Tactical Entry halves from 50 floors; The Delver 5 days; Opportunist 5; Imperial Roads
 * 10; The Last Stand 7 days; Deep Boring, Architect of Greed, Collapsed Passages and The Collector's
 * Decree +15 floors (-5 until 2026-12-30, with Charted Shortcuts' -20; Hunting Grounds, in its place, moves no floor). SOVEREIGN'S HASTE AND EXCLUSIONARY MAPPING ARE HELD AND GIVE THE WALK NOTHING since the owner's edit
 * of 2026-12-17 made them experience nodes (slice 5, `Cataclysm.EmpireTreeLoot.`): until then 10 days a type to 30, and -10 floors
 * (-15 in all); UNTIL 2026-12-06 Overclock and Temporal Mastery were two more share nodes (0.975^65 x 0.88) and the floors
 * were +30; Infinite Depths +20 a type; The Warlord 15%; Veteran's Edge +30%.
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
	Tree.Add(CollapsedPassages, 25);
	Tree.Add(FleetFooted, 1);
	Tree.Add(TacticalEntry, 1);
	Tree.Add(Opportunist, 5);
	Tree.Add(SovereignsHaste, 10);
	Tree.Add(ImperialRoads, 10);
	Tree.Add(RapidDescent, 10);
	Tree.Add(DeepBoring, 10);
	Tree.Add(ArchitectOfGreed, 20);
	Tree.Add(ExclusionaryMapping, 10);
	Tree.Add(InfiniteDepths, 10);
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
	// RAPID DESCENT'S 10 POINTS ARE IN IT SINCE 2026-12-04, the owner's "-2.5% per point"; OVERCLOCK'S 20 AND TEMPORAL
	// MASTERY'S 25 LEFT IT ON 2026-12-06, when they became floor nodes. PACING'S 10 ARE AT 1% SINCE 2026-12-17.
	const float SimulationsShare = FMath::Pow(0.99f, 10.0f) * FMath::Pow(0.975f, 10.0f) * 0.88f;

	AddInfo(FString::Printf(TEXT("WALK TABLE: share %.4f (simulation %.4f), halve from %d, Delver %.1f, alone %.1f, per type "
								 "%.1f to %.1f, Fallen City %.1f, Last Stand %d; floors %d and %d a type; "
								 "Warlord %.2f; Veteran %.2f"),
							Held.WalkTimeFactor, SimulationsShare, Held.HalveFloorsFrom, Held.WalkDaysFewer,
							Held.WalkDaysFewerWhenAlone, Held.WalkDaysFewerPerActiveType,
							Held.WalkDaysFewerPerActiveTypeCap, Held.WalkDaysFewerOnFallenCities,
							Held.OneDayWalkWithinDaysOfFalling, Held.FloorsAdded,
							Held.FloorsAddedPerActiveType, Held.RemoveAnotherDungeonChance, Held.EmpirePointsIncrease));
	TestEqual(TEXT("the share left is the simulation's run_days_mult"), Held.WalkTimeFactor, SimulationsShare, 0.0001f);
	TestEqual(TEXT("Tactical Entry from 50 floors"), Held.HalveFloorsFrom, 50);
	TestEqual(TEXT("The Delver: 5 days"), Held.WalkDaysFewer, 5.0f, 0.0001f);
	TestEqual(TEXT("Opportunist at 5 points: 5 days"), Held.WalkDaysFewerWhenAlone, 5.0f, 0.0001f);
	TestEqual(TEXT("**Sovereign's Haste, experience since 2026-12-17: no days a type**"), Held.WalkDaysFewerPerActiveType,
			  0.0f);
	TestEqual(TEXT("and no cap"), Held.WalkDaysFewerPerActiveTypeCap, 0.0f);
	TestEqual(TEXT("Imperial Roads at 10 points: 10 days"), Held.WalkDaysFewerOnFallenCities, 10.0f, 0.0001f);
	TestEqual(TEXT("The Last Stand: 7 days"), Held.OneDayWalkWithinDaysOfFalling, 7);
	TestEqual(TEXT("+10 +20 -25 +10 floors: Exclusionary Mapping's -10 gone since 2026-12-17, and Charted Shortcuts' -20 "
				   "since 2026-12-30, when Hunting Grounds took its place"),
			  Held.FloorsAdded, 15);
	TestEqual(TEXT("Infinite Depths at 10 points: 20 a type"), Held.FloorsAddedPerActiveType, 20);
	TestEqual(TEXT("The Warlord: 15%"), Held.RemoveAnotherDungeonChance, 0.15f, 0.0001f);
	TestEqual(TEXT("Veteran's Edge at 10 points: +30%"), Held.EmpirePointsIncrease, 0.30f, 0.0001f);
	return true;
}

/**
 * HUNTING GROUNDS STANDS WHERE CHARTED SHORTCUTS STOOD, ON A NEW ROW, AND RAISES COMMONS INSTEAD OF TAKING FLOORS. The
 * owner, 2026-12-30: "changing those to something like increasing enemy rarities?" Through the real tables: its 20 points
 * are a share of 0.5 (2.5% a point) in the player bonuses and no floor in the run's; 8 points are 0.2; the old row is
 * gone from the node table, so 20 points saved in it go back to the bank free and leave the allocation, while Collapsed
 * Passages keeps its 25. And the share reaches the floor: `BriefFor` copies it from the dungeon's identity, held between 0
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
	const int32 FloorsItMoves = BonusesOf(Full).FloorsAdded;

	FCataclysmPassiveAllocation Saved;
	Saved.Add(RetiredChartedShortcuts, 20);
	Saved.Add(CollapsedPassages, 25);
	double Bank = 0.5;
	const int32 Returned = UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(NodeTable, Saved, Bank);

	AddInfo(FString::Printf(TEXT("HUNTING GROUNDS: 20 points raise %.3f of the Commons, 8 raise %.3f, none %.3f; it moves %d "
								 "floors; %d points of Charted Shortcuts returned, bank %.1f, Collapsed Passages holds %d"),
							AtFull, AtEight, AtNone, FloorsItMoves, Returned, Bank, Saved.PointsIn(CollapsedPassages)));
	TestEqual(TEXT("**20 points: half the Commons**"), AtFull, 0.5f, 0.0001f);
	TestEqual(TEXT("8 points: a fifth"), AtEight, 0.2f, 0.0001f);
	TestEqual(TEXT("no point: none"), AtNone, 0.0f);
	TestEqual(TEXT("**and it takes no floor**"), FloorsItMoves, 0);
	TestEqual(TEXT("**20 points saved in Charted Shortcuts come back**"), Returned, 20);
	TestEqual(TEXT("to the bank, free"), Bank, 20.5, 0.0001);
	TestEqual(TEXT("and leave the allocation"), Saved.PointsIn(RetiredChartedShortcuts), 0);
	TestEqual(TEXT("CONTROL: Collapsed Passages keeps its 25"), Saved.PointsIn(CollapsedPassages), 25);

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

/**
 * Architectural Insight counts whole 10-point steps of the Architect branch, per point, held at +10 floors (W4): 10
 * points with 9 Architect points add nothing, with 20 add 20 and are held at 10, and 1 point with 50 adds 5.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkInsightTest,
	"Cataclysm.EmpireTreeWalk.ArchitecturalInsightCountsArchitectStepsAndStopsAtItsCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkInsightTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	auto Insight = [](int32 Points, int32 ArchitectPoints)
	{
		FCataclysmPassiveAllocation Tree;
		Tree.Add(ArchitecturalInsight, Points);
		Tree.Add(Foundation, ArchitectPoints); // One node holding them all: only the branch's total is counted.
		return BonusesOf(Tree).FloorsAdded;
	};
	const int32 NineArchitect = Insight(10, 9);
	const int32 TwentyArchitect = Insight(10, 20);
	const int32 OnePoint = Insight(1, 50);

	AddInfo(FString::Printf(TEXT("INSIGHT: 10 points with 9 / 20 Architect points +%d / +%d floors; 1 point with 50 +%d"),
							NineArchitect, TwentyArchitect, OnePoint));
	TestEqual(TEXT("9 Architect points is no step"), NineArchitect, 0);
	TestEqual(TEXT("10 points at 2 steps would be 20 and is held at 10"), TwentyArchitect, 10);
	TestEqual(TEXT("1 point at 5 steps: 5"), OnePoint, 5);
	return true;
}

// ---------------------------------------------------------------------------
// The walk
// ---------------------------------------------------------------------------

/**
 * With no walk node the run charges the stored figure: one storing none walks one day a floor, a whole day on each of
 * its 12. SINCE 2026-12-17 NEVER BELOW HALF ITS BASE DEPTH: a 10-floor dungeon a city upgrade left storing 3 days walks
 * 5. SINCE 2026-12-21 IN WHOLE DAYS: a hand-built dungeon storing 7.5 days over 10 floors walks 8, charged as whole days
 * on its floors that add up to 8 (`WalkDaysForFloor`); until then it walked 0.75 a floor.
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

	int32 StoredSum = 0;
	int32 NoneSum = 0;
	bool bNoneADayAFloor = true;
	for (int32 Floor = 1; Floor <= 12; ++Floor)
	{
		StoredSum += Floor <= 10 ? Run->WalkDaysForFloor(Stored, Floor) : 0;
		NoneSum += Run->WalkDaysForFloor(None, Floor);
		bNoneADayAFloor &= Run->WalkDaysForFloor(None, Floor) == 1;
	}
	AddInfo(FString::Printf(TEXT("NO NODE: 7.5 stored walks %.1f, its 10 floors %d days; none stored walks %.1f, its 12 "
								 "floors %d days"),
							Run->EffectiveWalkDaysFor(Stored), StoredSum, Run->EffectiveWalkDaysFor(None), NoneSum));
	TestEqual(TEXT("**7.5 days stored is walked in the nearest whole days, 8**"), Run->EffectiveWalkDaysFor(Stored), 8.0f,
			  0.00001f);
	TestEqual(TEXT("and its 10 floors are charged 8 whole days in all"), StoredSum, 8);
	TestTrue(TEXT("none stored: one day a floor"), bNoneADayAFloor);
	TestEqual(TEXT("its 12 floors charged 12"), NoneSum, 12);
	TestEqual(TEXT("and 12 days in all"), Run->EffectiveWalkDaysFor(None), 12.0f, 0.00001f);
	TestEqual(TEXT("**3 days stored for 10 floors is held at half of them, 5**"), Run->EffectiveWalkDaysFor(Walk(10, 3.0f)),
			  5.0f, 0.00001f);
	return true;
}

/**
 * The share left, never below half the base depth, rounded up (the owner's text and answers of 2026-12-17): at 0.75 a
 * 40-floor walk of 40 days is 30; at 0.4 it would be 16 and is held at 20; a 21-floor walk at 0.4 would be 8.4 and is
 * held at 11, half of 21 rounded up; a Cow Level of 40 is not reduced. Tactical Entry halved the walk here until
 * 2026-12-17, so a 60-floor walk at 0.5 was 15; it halves the floors a dungeon is made with since, and a hand-built
 * 60-floor dungeon with Tactical Entry's figure set walks 30 at 0.5, held at its 30.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkShareTest,
	"Cataclysm.EmpireTreeWalk.TheShareShortensAWalkToHalfItsBaseDepthAndNotACowLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkShareTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Mild;
	Mild.WalkTimeFactor = 0.75f;
	FCataclysmEmpireTreeBonuses Steep;
	Steep.WalkTimeFactor = 0.4f;
	FCataclysmEmpireTreeBonuses Half;
	Half.WalkTimeFactor = 0.5f;
	Half.HalveFloorsFrom = 50;
	UCataclysmEmpireRun* MildRun = QuietRun(2741, Mild);
	UCataclysmEmpireRun* SteepRun = QuietRun(2741, Steep);
	const float Shortened = MildRun->EffectiveWalkDaysFor(Walk(40, 40.0f));
	const float Held = SteepRun->EffectiveWalkDaysFor(Walk(40, 40.0f));
	const float Odd = SteepRun->EffectiveWalkDaysFor(Walk(21, 21.0f));
	const float Cow = SteepRun->EffectiveWalkDaysFor(
		Walk(20, 40.0f, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::CowLevel));
	const float Sixty = QuietRun(2741, Half)->EffectiveWalkDaysFor(Walk(60, 60.0f));

	AddInfo(FString::Printf(TEXT("SHARE: 40 floors at 0.75 %.2f, at 0.4 %.2f; 21 floors at 0.4 %.2f; a Cow Level %.2f; 60 "
								 "floors at 0.5 with Tactical Entry's figure %.2f"),
							Shortened, Held, Odd, Cow, Sixty));
	TestEqual(TEXT("0.75 of 40 days"), Shortened, 30.0f, 0.0001f);
	TestEqual(TEXT("**0.4 of 40 is 16, held at half the 40 floors**"), Held, 20.0f, 0.0001f);
	TestEqual(TEXT("**0.4 of 21 is 8.4, held at half of 21 rounded up**"), Odd, 11.0f, 0.0001f);
	TestEqual(TEXT("a Cow Level cannot be reduced"), Cow, 40.0f, 0.0001f);
	TestEqual(TEXT("Tactical Entry no longer halves a walk: 60 at 0.5 is 30"), Sixty, 30.0f, 0.0001f);
	return true;
}

/**
 * The flat days come before the share, and the minimum holds (W1): The Delver's 5 off 40 days at 0.8 is 28, where the
 * share first would give 27; off 6 days at 0.8 it would be 0.8 and is held at half the 6 floors, 3. A one-day minimum
 * until the owner's text of 2026-12-17.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkOrderTest,
	"Cataclysm.EmpireTreeWalk.TheFlatDaysComeBeforeTheShareAndTheWalkIsNeverBelowHalfItsFloors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkOrderTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Bonuses;
	Bonuses.WalkDaysFewer = 5.0f;
	Bonuses.WalkTimeFactor = 0.8f;
	UCataclysmEmpireRun* Run = QuietRun(2741, Bonuses);
	const float Long = Run->EffectiveWalkDaysFor(Walk(40, 40.0f));
	const float Short = Run->EffectiveWalkDaysFor(Walk(6, 6.0f));

	AddInfo(FString::Printf(TEXT("ORDER: 40 days to %.2f, 6 days to %.2f"), Long, Short));
	TestEqual(TEXT("(40 - 5) x 0.8"), Long, 28.0f, 0.0001f);
	TestEqual(TEXT("**(6 - 5) x 0.8 is held at half the 6 floors, 3**"), Short, 3.0f, 0.0001f);
	return true;
}

/**
 * The conditional flat days: Opportunist's 5 only for a dungeon alone on its city (W9); Sovereign's Haste's 10 a type,
 * 20 for two active types and held at 30 for four (W8), read from the bonuses set by hand, since the node is refused
 * from 2026-12-17 and its row gives nothing; Imperial Roads' 10 only on a Fallen City dungeon. The depths are chosen so
 * that no walk reaches half its floors, the minimum since 2026-12-17. Rapid Descent
 * was a fourth, 1 day a floor for each floor before the last (W2), until the owner ruled it a share on 2026-12-04;
 * `RapidDescentIsAShareOfTheWalkAsTheOwnerRuled` below holds it now.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkConditionsTest,
	"Cataclysm.EmpireTreeWalk.TheConditionalDaysReadTheirConditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkConditionsTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	// OPPORTUNIST.
	FCataclysmEmpireTreeBonuses Alone;
	Alone.WalkDaysFewerWhenAlone = 5.0f;
	UCataclysmEmpireRun* Run = QuietRun(2741, Alone);
	const FCataclysmCity* Bulwark = FirstOf(*Run, ECataclysmCityTier::Bulwark);
	if (!TestNotNull(TEXT("set-up: a Bulwark"), Bulwark))
	{
		return false;
	}
	const FCataclysmDungeon Lone = Place(*Run, 9001, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *Bulwark,
										 50.0f, 20, 20.0f);
	const float WhenAlone = Run->EffectiveWalkDaysFor(Lone);
	Place(*Run, 9002, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *Bulwark, 50.0f, 20, 20.0f);
	const float WithAnother = Run->EffectiveWalkDaysFor(Run->Dungeons[0]);

	// SOVEREIGN'S HASTE.
	FCataclysmEmpireTreeBonuses Haste;
	Haste.WalkDaysFewerPerActiveType = 10.0f;
	Haste.WalkDaysFewerPerActiveTypeCap = 30.0f;
	UCataclysmEmpireRun* Hasty = QuietRun(2741, Haste);
	Hasty->ActiveCataclysms = { ECataclysmType::War, ECataclysmType::Famine };
	const float TwoTypes = Hasty->EffectiveWalkDaysFor(Walk(80, 80.0f));
	Hasty->ActiveCataclysms = { ECataclysmType::War, ECataclysmType::Famine, ECataclysmType::Pestilence,
								ECataclysmType::Void };
	const float FourTypes = Hasty->EffectiveWalkDaysFor(Walk(80, 80.0f));

	// IMPERIAL ROADS.
	FCataclysmEmpireTreeBonuses Roads;
	Roads.WalkDaysFewerOnFallenCities = 10.0f;
	UCataclysmEmpireRun* Roaded = QuietRun(2741, Roads);
	const float Fallen = Roaded->EffectiveWalkDaysFor(Walk(30, 0.0f, ECataclysmDungeonType::FallenCity));
	const float Ordinary = Roaded->EffectiveWalkDaysFor(Walk(30, 30.0f));

	AddInfo(FString::Printf(TEXT("CONDITIONS: alone %.1f, with another %.1f; two types %.1f, four %.1f; Fallen City %.1f, "
								 "ordinary %.1f"),
							WhenAlone, WithAnother, TwoTypes, FourTypes, Fallen, Ordinary));
	TestEqual(TEXT("Opportunist: alone, 20 - 5"), WhenAlone, 15.0f, 0.0001f);
	TestEqual(TEXT("with another dungeon on the city, nothing"), WithAnother, 20.0f, 0.0001f);
	TestEqual(TEXT("Sovereign's Haste, two types: 80 - 20"), TwoTypes, 60.0f, 0.0001f);
	TestEqual(TEXT("four types: 40, held at 30"), FourTypes, 50.0f, 0.0001f);
	TestEqual(TEXT("Imperial Roads on a Fallen City dungeon: 30 - 10"), Fallen, 20.0f, 0.0001f);
	TestEqual(TEXT("and not on an ordinary one"), Ordinary, 30.0f, 0.0001f);
	return true;
}

/**
 * RAPID DESCENT IS A SHARE OF THE WALK, -2.5% A POINT COMPOUNDED, AS THE OWNER RULED ON 2026-12-04 ("-2.5% per point"),
 * read through the generated tables. Until then it took 0.1 day a point for each floor cleared before the last, which at
 * its 10 points is the whole one-day-a-floor rate: the owner's 20-floor dungeon walked in one day, and so did every other
 * depth. The figures are the ones the owner was shown:
 *
 *   the owner's tree     Pacing 10, Fleet Footed, Rapid Descent 10, Opportunist 5 and Tactical Entry, from their
 *                        account record: 20 x 0.99^10 x 0.975^10 x 0.88 = 12.36 days for 20 floors, walked as
 *                        12 since the owner's rule of 2026-12-21 that a walk is whole days, rounded to the nearest
 *   the control          the same tree without Rapid Descent: 20 x 0.99^10 x 0.88 = 15.92, walked as 16, so the node
 *                        is worth 22% before the rounding
 *   the whole stack      every share node, The Delver's 5, Opportunist's 5 alone on its city, a 51-floor dungeon
 *                        storing 39 days under a 12-day city upgrade: (39 - 5 - 5) x 0.6178 = 17.92, HELD AT 26, half
 *                        its 51 floors rounded up
 *
 * PACING WAS 2.5% A POINT UNTIL THE OWNER'S TEXT OF 2026-12-17 and Tactical Entry halved a walk above 50 floors: the
 * figures were 10.61, 13.66 and 7.69, the last with no minimum but a day. The owner's answer that day: "you can lower it
 * down to 1 floor and it would still take 25 days to run".
 *
 * UNTIL 2026-12-06 THE OWNER'S TREE ALSO HELD OVERCLOCK 20 AND TEMPORAL MASTERY 2, and the figures were 6.08, 7.83 and
 * 2.46, the last the owner's "fifty floors in a couple of days". Those two nodes became floor nodes that day and the
 * points in them go back to the bank when the save loads; the whole stack's 7.69 days is with the owner, who has been
 * asked whether to raise Pacing and Rapid Descent instead (`docs/DECISIONS.md`, 2026-12-06).
 *
 * Opportunist does not reach the first two: `Walk` stands on no city. Its dungeon is placed alone on a Bulwark for the
 * third.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkRapidDescentTest,
	"Cataclysm.EmpireTreeWalk.RapidDescentIsAShareOfTheWalkAsTheOwnerRuled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkRapidDescentTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	if (!TestNotNull(TEXT("set-up: DT_EmpireTreeEffects"), UCataclysmEmpireTree::LoadEffectTable()))
	{
		return false;
	}
	FCataclysmPassiveAllocation OwnersTree;
	OwnersTree.Add(Pacing, 10);
	OwnersTree.Add(FleetFooted, 1);
	OwnersTree.Add(Opportunist, 5);
	OwnersTree.Add(TacticalEntry, 1);
	FCataclysmPassiveAllocation Control = OwnersTree;
	OwnersTree.Add(RapidDescent, 10);

	FCataclysmPassiveAllocation WholeStack;
	WholeStack.Add(Pacing, 10);
	WholeStack.Add(RapidDescent, 10);
	WholeStack.Add(FleetFooted, 1);
	WholeStack.Add(Opportunist, 5);
	WholeStack.Add(TacticalEntry, 1);
	WholeStack.Add(Foundations, 1);
	WholeStack.SetChosenOption(Foundations, 2); // The Delver.

	const FCataclysmEmpireTreeBonuses Owners = BonusesOf(OwnersTree);
	const float Owner = QuietRun(2741, Owners)->EffectiveWalkDaysFor(Walk(20, 20.0f));
	const float Without = QuietRun(2741, BonusesOf(Control))->EffectiveWalkDaysFor(Walk(20, 20.0f));
	const float OwnerFifty = QuietRun(2741, Owners)->EffectiveWalkDaysFor(Walk(50, 50.0f));

	UCataclysmEmpireRun* Invested = QuietRun(2741, BonusesOf(WholeStack));
	const FCataclysmCity* Bulwark = FirstOf(*Invested, ECataclysmCityTier::Bulwark);
	if (!TestNotNull(TEXT("set-up: a Bulwark"), Bulwark))
	{
		return false;
	}
	const FCataclysmDungeon Deep = Place(*Invested, 9001, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
										 *Bulwark, 200.0f, 51, 39.0f);
	const float Stack = Invested->EffectiveWalkDaysFor(Deep);

	AddInfo(FString::Printf(TEXT("RAPID DESCENT: the owner's tree %.3f days for 20 floors (share %.4f), %.3f for 50; without "
								 "Rapid Descent %.3f; the whole stack %.3f for 51 floors"),
							Owner, Owners.WalkTimeFactor, OwnerFifty, Without, Stack));
	// IN WHOLE DAYS SINCE 2026-12-21: each figure is the share of the walk rounded to the nearest day.
	const float Share = FMath::Pow(0.99f, 10.0f) * FMath::Pow(0.975f, 10.0f) * 0.88f;
	TestEqual(TEXT("the owner's tree: 20 x 0.99^10 x 0.975^10 x 0.88, rounded"), Owner,
			  FMath::RoundToFloat(20.0f * Share), 0.001f);
	TestEqual(TEXT("which is 12.36, so 12 days"), Owner, 12.0f, 0.001f);
	TestEqual(TEXT("and 50 floors 30.89, so 31"), OwnerFifty, 31.0f, 0.001f);
	TestEqual(TEXT("the control without Rapid Descent: 15.92, so 16"), Without, 16.0f, 0.001f);
	TestTrue(TEXT("Rapid Descent shortens the walk"), Owner < Without);
	TestEqual(TEXT("the control is 20 x 0.99^10 x 0.88, rounded"), Without,
			  FMath::RoundToFloat(20.0f * FMath::Pow(0.99f, 10.0f) * 0.88f), 0.001f);
	TestTrue(TEXT("set-up: the whole stack would take the walk below its minimum"), 29.0f * Share < 26.0f);
	TestEqual(TEXT("**the whole stack, 51 floors: held at half of them rounded up, 26**"), Stack, 26.0f, 0.001f);
	return true;
}

/**
 * The Last Stand option (W5): an Outpost holding 50 with an ordinary dungeon resolving in 3 days is within 7 days of
 * falling, so a walk of a dungeon on it is one day; with that dungeon's timer at 9 days it is not, and the walk is its
 * 20. The scheduled loss counts a Quest timer inside 7 days at the ordinary row's 70, and 7 days of a Siege's share at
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
	LastStand.WalkDaysFewer = 0.0f;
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
	TestEqual(TEXT("CONTROL: the hit 9 days off: the walk's own 20"), LaterWalk, 20.0f, 0.0001f);
	TestEqual(TEXT("a Quest timer inside 7 days counts the ordinary row"), QuestLoss, QuestRow, 0.01f);
	TestEqual(TEXT("a Siege's 7 days: 7 x 10 + 2.5 x (1 + ... + 7)"), SiegeLoss, 140.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// The depth
// ---------------------------------------------------------------------------

/**
 * Floors are added when a dungeon is made and counted in `UpgradeFloors` (W3): two runs on one seed, one adding 30, fire
 * the same surge; each of its dungeons has 30 more floors in the second, the same `BiteScale`, and a longer timer. The
 * tree takes no draw, so the two waves are the same dungeons.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkFloorsTest,
	"Cataclysm.EmpireTreeWalk.FloorsAreAddedWhenADungeonIsMadeAndNotToItsHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkFloorsTest::RunTest(const FString&)
{
	// THE BUILT LIST THIS TEST WAS WRITTEN AGAINST, Demonic, Death and War: its fixed seed faced War, and since War left
	// the built list (2026-11-26) the same seed faces Demonic or Death, whose waves, Quest dungeons and modifiers follow
	// their own rules. See `FCataclysmBuiltCataclysmsForTests`.
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Deeper;
	Deeper.FloorsAdded = 30;
	UCataclysmEmpireRun* Plain = QuietRun(2741);
	UCataclysmEmpireRun* Deep = QuietRun(2741, Deeper);
	for (UCataclysmEmpireRun* Run : { Plain, Deep })
	{
		Run->Surges->NextSurgeDay = static_cast<float>(Run->Day() + 1);
		Run->AdvanceDay();
	}
	if (!TestTrue(TEXT("set-up: both surges landed the same number of dungeons"),
				  Plain->Dungeons.Num() > 0 && Plain->Dungeons.Num() == Deep->Dungeons.Num()))
	{
		return false;
	}

	int32 ThirtyMore = 0;
	int32 SameHit = 0;
	int32 LongerTimer = 0;
	for (int32 Index = 0; Index < Plain->Dungeons.Num(); ++Index)
	{
		const FCataclysmDungeon& A = Plain->Dungeons[Index];
		const FCataclysmDungeon& B = Deep->Dungeons[Index];
		ThirtyMore += (B.Floors - A.Floors == 30 && B.UpgradeFloors - A.UpgradeFloors == 30) ? 1 : 0;
		SameHit += FMath::IsNearlyEqual(A.BiteScale(), B.BiteScale()) ? 1 : 0;
		LongerTimer += B.ResolveDays > A.ResolveDays ? 1 : 0;
	}

	AddInfo(FString::Printf(TEXT("FLOORS: %d dungeons; %d with 30 more floors counted as added, %d with the same hit, %d "
								 "with a longer timer"),
							Plain->Dungeons.Num(), ThirtyMore, SameHit, LongerTimer));
	TestEqual(TEXT("every dungeon has 30 more floors, counted as added"), ThirtyMore, Plain->Dungeons.Num());
	TestEqual(TEXT("and the same hit"), SameHit, Plain->Dungeons.Num());
	TestEqual(TEXT("and a longer timer"), LongerTimer, Plain->Dungeons.Num());
	return true;
}

/**
 * Infinite Depths adds its floors for each active type, and fewer floors never go below half the dungeon's starting
 * depth, rounded up: a run facing its types with 2 a type adds 2 x that many; a tree taking 500 floors away leaves every
 * dungeon half the floors it rolled. NAMED `...AndFloorsNeverGoBelowOne` UNTIL 2026-12-30, when the owner asked for
 * "limiting how many floors you can reduce dungeons to"; until then 500 fewer left one floor.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkPerTypeTest,
	"Cataclysm.EmpireTreeWalk.InfiniteDepthsCountsActiveTypesAndFloorsNeverGoBelowHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkPerTypeTest::RunTest(const FString&)
{
	// THE BUILT LIST THIS TEST WAS WRITTEN AGAINST, Demonic, Death and War: its fixed seed faced War, and since War left
	// the built list (2026-11-26) the same seed faces Demonic or Death, whose waves, Quest dungeons and modifiers follow
	// their own rules. See `FCataclysmBuiltCataclysmsForTests`.
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Depths;
	Depths.FloorsAddedPerActiveType = 2;
	FCataclysmEmpireTreeBonuses Shallow;
	Shallow.FloorsAdded = -500;
	UCataclysmEmpireRun* Plain = QuietRun(2741);
	UCataclysmEmpireRun* Deep = QuietRun(2741, Depths);
	UCataclysmEmpireRun* Flat = QuietRun(2741, Shallow);
	for (UCataclysmEmpireRun* Run : { Plain, Deep, Flat })
	{
		Run->Surges->NextSurgeDay = static_cast<float>(Run->Day() + 1);
		Run->AdvanceDay();
	}
	const int32 Types = Deep->ActiveCataclysms.Num();
	const int32 Added = Deep->Dungeons.Num() > 0 && Plain->Dungeons.Num() > 0
		? Deep->Dungeons[0].Floors - Plain->Dungeons[0].Floors : -1;
	// A COW LEVEL KEEPS ITS FLOORS, since 2026-12-30; the two runs make the same dungeons in the same order.
	int32 OneFloor = 0;
	int32 AboveOneFloor = 0;
	for (int32 Index = 0; Index < Flat->Dungeons.Num() && Plain->Dungeons.IsValidIndex(Index); ++Index)
	{
		const FCataclysmDungeon& Dungeon = Flat->Dungeons[Index];
		const bool bCow = Dungeon.SubType == ECataclysmDungeonSubType::CowLevel;
		const int32 Rolled = Plain->Dungeons[Index].Floors;
		OneFloor += Dungeon.Floors == (bCow ? Rolled : UCataclysmSurgeScheduler::FewestFloorsFor(Rolled)) ? 1 : 0;
		AboveOneFloor += Dungeon.Floors > 1 ? 1 : 0;
	}

	AddInfo(FString::Printf(TEXT("PER TYPE: %d active types add %d floors; %d of %d dungeons at half their floors, or a Cow "
								 "Level at its own; %d above one floor"),
							Types, Added, OneFloor, Flat->Dungeons.Num(), AboveOneFloor));
	TestTrue(TEXT("set-up: the run faces at least one type"), Types > 0);
	TestEqual(TEXT("2 floors for each active type"), Added, 2 * Types);
	TestTrue(TEXT("set-up: a surge landed"), Flat->Dungeons.Num() > 0);
	TestEqual(TEXT("**500 floors fewer leaves every dungeon half its floors, rounded up, and a Cow Level its own**"), OneFloor,
			  Flat->Dungeons.Num());
	TestTrue(TEXT("so at least one of them has more than the one floor it had until 2026-12-30"), AboveOneFloor > 0);
	return true;
}

/**
 * A STANDING DUNGEON FOLLOWS THE TREE WHEN IT IS CHANGED, since 2026-12-31; until then a floor node reached only dungeons
 * made after it (W3), and the owner's outposts still held 30 floors after a respec. Two runs of one seed, one under 20
 * added floors: after the respec each of its dungeons has the floors and the walk the other run's has, and its timer
 * within the one day that rounding twice can cost. A Fallen City dungeon made with 30 added floors has its depth plus 30.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkStandingTest,
	"Cataclysm.EmpireTreeWalk.AStandingDungeonFollowsTheTreeWhenItIsChanged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkStandingTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Deeper;
	Deeper.FloorsAdded = 20;
	UCataclysmEmpireRun* Run = QuietRun(2741, Deeper);
	UCataclysmEmpireRun* Bare = QuietRun(2741);
	for (UCataclysmEmpireRun* One : {Run, Bare})
	{
		One->Surges->NextSurgeDay = static_cast<float>(One->Day() + 1);
		One->AdvanceDay();
	}
	if (!TestTrue(TEXT("set-up: a surge landed on both, the same number of dungeons"),
				  Run->Dungeons.Num() > 0 && Run->Dungeons.Num() == Bare->Dungeons.Num()))
	{
		return false;
	}

	const auto Unlike = [Run, Bare](float& OutFurthest)
	{
		int32 Count = 0;
		OutFurthest = 0.0f;
		for (int32 Index = 0; Index < Run->Dungeons.Num(); ++Index)
		{
			const FCataclysmDungeon& Now = Run->Dungeons[Index];
			const FCataclysmDungeon& Made = Bare->Dungeons[Index];
			const FCataclysmDungeonTimer* Timer = Run->Clock->FindTimer(Now.DungeonId);
			const bool bAlike = Now.DungeonId == Made.DungeonId && Now.Floors == Made.Floors
				&& Now.UpgradeFloors == Made.UpgradeFloors && Now.WalkDays == Made.WalkDays && Timer != nullptr
				&& Timer->Floors == Now.Floors && Timer->ResolveDays == Now.ResolveDays;
			Count += bAlike ? 0 : 1;
			OutFurthest = FMath::Max(OutFurthest, FMath::Abs(Now.ResolveDays - Made.ResolveDays));
		}
		return Count;
	};
	float FurthestBefore = 0.0f;
	const int32 Before = Unlike(FurthestBefore);
	const TArray<int32> Changed = Run->ChangeTreeBonuses(FCataclysmEmpireTreeBonuses());
	float FurthestAfter = 0.0f;
	const int32 After = Unlike(FurthestAfter);
	const TArray<int32> Again = Run->ChangeTreeBonuses(FCataclysmEmpireTreeBonuses());

	const FCataclysmCity* Outpost = FirstOf(*Run, ECataclysmCityTier::Outpost);
	if (!TestNotNull(TEXT("set-up: an Outpost"), Outpost))
	{
		return false;
	}
	const FCataclysmDungeon Fallen = UCataclysmSurgeScheduler::MakeFallenCityDungeon(9, *Outpost, 40, 1, 30);
	const FCataclysmDungeon Plain = UCataclysmSurgeScheduler::MakeFallenCityDungeon(9, *Outpost, 40, 1);

	AddInfo(FString::Printf(TEXT("STANDING: %d of %d dungeons unlike the run without the tree, timers up to %.0f days apart; "
								 "after the respec %d unlike, %.0f days; a Fallen City dungeon %d floors with 30 added, %d without"),
							Before, Run->Dungeons.Num(), FurthestBefore, After, FurthestAfter, Fallen.Floors, Plain.Floors));
	TestTrue(TEXT("CONTROL: the tree made some of them deeper"), Before > 0 && FurthestBefore > 20.0f);
	TestEqual(TEXT("**after the respec every one has the floors and the walk it has without the tree**"), After, 0);
	TestTrue(TEXT("and its timer, to a day"), FurthestAfter <= 1.0f);
	TestEqual(TEXT("those the change reached are named"), Changed.Num(), Before);
	TestEqual(TEXT("and a change that moves nothing names none"), Again.Num(), 0);
	TestEqual(TEXT("a Fallen City dungeon made with 30 added: its depth plus 30"), Fallen.Floors, Plain.Floors + 30);
	return true;
}

/**
 * THE TIMER KEEPS THE SHARE IT HAD LEFT, AND TWENTY POINTS ONE BY ONE END WHERE TWENTY AT ONCE DO. A 10-floor dungeon with
 * 3 of its 26 days left becomes one of 30 floors with 7 of 58, both ways, and goes back to 3 of 26.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkStandingShareTest,
	"Cataclysm.EmpireTreeWalk.AStandingDungeonsTimerKeepsItsShareHoweverThePointsAreSpent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkStandingShareTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Twenty;
	Twenty.FloorsAdded = 20;
	UCataclysmEmpireRun* OneByOne = QuietRun(2741);
	UCataclysmEmpireRun* AtOnce = QuietRun(2741);
	for (UCataclysmEmpireRun* Run : {OneByOne, AtOnce})
	{
		const FCataclysmCity* Outpost = FirstOf(*Run, ECataclysmCityTier::Outpost);
		if (!TestNotNull(TEXT("set-up: an Outpost"), Outpost))
		{
			return false;
		}
		Stand(*Run, 900, *Outpost, 10, 0, 3.0f);
	}
	for (int32 Points = 1; Points <= 20; ++Points)
	{
		FCataclysmEmpireTreeBonuses Bonuses;
		Bonuses.FloorsAdded = Points;
		OneByOne->ChangeTreeBonuses(Bonuses);
	}
	AtOnce->ChangeTreeBonuses(Twenty);
	for (UCataclysmEmpireRun* Run : {OneByOne, AtOnce})
	{
		const FCataclysmDungeonTimer Deep = *Run->Clock->FindTimer(900);
		const FCataclysmDungeon Dungeon = *Run->FindDungeon(900);
		Run->ChangeTreeBonuses(FCataclysmEmpireTreeBonuses());
		const FCataclysmDungeonTimer Back = *Run->Clock->FindTimer(900);
		AddInfo(FString::Printf(TEXT("SHARE, %s: %d floors, %.0f of %.0f days left; back at %d floors, %.0f of %.0f"),
								Run == AtOnce ? TEXT("at once") : TEXT("one by one"), Deep.Floors, Deep.DaysUntilResolve,
								Deep.ResolveDays, Back.Floors, Back.DaysUntilResolve, Back.ResolveDays));
		TestEqual(TEXT("30 floors"), Dungeon.Floors, 30);
		TestEqual(TEXT("walked in 30 days"), Dungeon.WalkDays, 30.0f);
		TestEqual(TEXT("**58 days, a 30-floor dungeon's**"), Deep.ResolveDays, 58.0f);
		TestEqual(TEXT("**with the same share of them left, 7**"), Deep.DaysUntilResolve, 7.0f);
		TestEqual(TEXT("taken back: 26 days"), Back.ResolveDays, 26.0f);
		TestEqual(TEXT("and 3 left"), Back.DaysUntilResolve, 3.0f);
	}
	return true;
}

/**
 * THE DAYS THE TREE ADDS TO A TIMER COUNT IN THE SHARE, AND A TIMER HELD AT ITS LAST DAY GAINS NONE. A dungeon of 30 floors
 * stands on 10 days of the tree, its own figure at -4 of 58: 6 of 68 days are shown. Without its 20 added floors it shows 3
 * of 36, where lifting its own figure to one day showed 11, and 6 again with them. Without the tree's days it has run out,
 * as it had before its floors followed. BESIDE IT: 1 day of 58 becomes 1 of 26, and 1 of 58 again, not 2.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkStandingBonusDaysTest,
	"Cataclysm.EmpireTreeWalk.TheTreesDaysCountInTheShareAStandingDungeonKeeps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkStandingBonusDaysTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Days;
	Days.ResolveDaysAll = 10.0f;
	FCataclysmEmpireTreeBonuses Floors;
	Floors.FloorsAdded = 20;
	FCataclysmEmpireTreeBonuses Both = Days;
	Both.FloorsAdded = 20;
	UCataclysmEmpireRun* Run = QuietRun(2741, Both);
	UCataclysmEmpireRun* Plain = QuietRun(2741, Floors);
	const FCataclysmCity* Outpost = FirstOf(*Run, ECataclysmCityTier::Outpost);
	const FCataclysmCity* PlainOutpost = FirstOf(*Plain, ECataclysmCityTier::Outpost);
	if (!TestTrue(TEXT("set-up: an Outpost in both"), Outpost != nullptr && PlainOutpost != nullptr))
	{
		return false;
	}
	Stand(*Run, 930, *Outpost, 10, 20, -4.0f);
	Stand(*Plain, 931, *PlainOutpost, 10, 20, 1.0f);

	const float Before = Run->Clock->DaysUntilResolveFor(930);
	Run->ChangeTreeBonuses(Days);
	const float Shallow = Run->Clock->DaysUntilResolveFor(930);
	Run->ChangeTreeBonuses(Both);
	const float Back = Run->Clock->DaysUntilResolveFor(930);
	Run->ChangeTreeBonuses(FCataclysmEmpireTreeBonuses());
	const float Gone = Run->Clock->DaysUntilResolveFor(930);
	Plain->ChangeTreeBonuses(FCataclysmEmpireTreeBonuses());
	const float Last = Plain->Clock->DaysUntilResolveFor(931);
	Plain->ChangeTreeBonuses(Floors);
	const float LastBack = Plain->Clock->DaysUntilResolveFor(931);

	AddInfo(FString::Printf(TEXT("BONUS DAYS: %.0f shown of 68, %.0f of 36, %.0f of 68 again, %.0f without the tree; the last "
								 "day %.0f, then %.0f"),
							Before, Shallow, Back, Gone, Last, LastBack));
	TestEqual(TEXT("CONTROL: six days shown"), Before, 6.0f);
	TestEqual(TEXT("**three of the shallower dungeon's 36**"), Shallow, 3.0f);
	TestEqual(TEXT("and six again"), Back, 6.0f);
	TestEqual(TEXT("**without the tree's days it has run out**"), Gone, -4.0f);
	TestEqual(TEXT("a last day stays a day"), Last, 1.0f);
	TestEqual(TEXT("**and gains none on the way back**"), LastBack, 1.0f);
	return true;
}

/**
 * THE RESPEC'S QUESTION NAMES THE DUNGEONS THAT WILL HIT UNDER THE EMPTY TREE, whose days it then passes. A dungeon with 10
 * of its 58 days left is out of reach of a respec's five; without its 20 added floors it has 4 of 26, and hits. Asking
 * changes nothing, and the change itself leaves the timer that was forecast.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkRespecForecastTest,
	"Cataclysm.EmpireTreeWalk.TheRespecsWarningReadsTheTimersTheRespecLeaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkRespecForecastTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Twenty;
	Twenty.FloorsAdded = 20;
	UCataclysmEmpireRun* Run = QuietRun(2741, Twenty);
	const FCataclysmCity* Outpost = FirstOf(*Run, ECataclysmCityTier::Outpost);
	if (!TestNotNull(TEXT("set-up: an Outpost"), Outpost))
	{
		return false;
	}
	Stand(*Run, 940, *Outpost, 10, 20, 10.0f);

	const FCataclysmEmpireTreeBonuses Empty;
	const FString AsShown = UCataclysmEmpireMapLayout::TimersRunningOutText(Run, 5);
	const TArray<FCataclysmTimerForecast> Forecast = Run->TimersRunningOutUnder(Empty, 5);
	const FString Warning = UCataclysmEmpireMapLayout::TimersRunningOutTextUnder(Run, 5, Empty);
	const FCataclysmDungeon Asked = *Run->FindDungeon(940);
	const FCataclysmDungeonTimer AskedTimer = *Run->Clock->FindTimer(940);
	const int32 AskedTree = Run->Surges->FloorsTheTreeAdds;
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
	TestEqual(TEXT("asking changed no floors"), Asked.Floors, 30);
	TestEqual(TEXT("nor the timer"), AskedTimer.DaysUntilResolve, 10.0f);
	TestEqual(TEXT("nor its length"), AskedTimer.ResolveDays, 58.0f);
	TestEqual(TEXT("nor the tree"), AskedTree, 20);
	TestEqual(TEXT("**and the change leaves the four days forecast**"), Left, 4.0f);
	return true;
}

/**
 * TACTICAL ENTRY REACHES A STANDING DUNGEON AND GIVES IT BACK WHOLE, AND WHAT DOES NOT FOLLOW: a Cow Level is not halved, a
 * Rift and a Hollow keep their four floors, the dungeon being walked is not changed, and one made before the limit of
 * 2026-12-30 with 2 of its 10 floors keeps them. A Fallen City dungeon's floors follow and its timer, which never runs
 * out, is left alone.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkWhichFollowTest,
	"Cataclysm.EmpireTreeWalk.TacticalEntryReachesAStandingDungeonAndFixedDepthsStay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkWhichFollowTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	UCataclysmEmpireRun* Run = QuietRun(2741);
	const FCataclysmCity* Pillar = FirstOf(*Run, ECataclysmCityTier::Pillar);
	if (!TestNotNull(TEXT("set-up: a Pillar"), Pillar))
	{
		return false;
	}
	enum { Halved = 910, Cow, Rift, Hollow, Walked, Shallow, Fallen };
	Stand(*Run, Halved, *Pillar, 60, 0, 50.0f);
	Stand(*Run, Cow, *Pillar, 60, 0, 50.0f, ECataclysmDungeonSubType::CowLevel);
	Stand(*Run, Rift, *Pillar, 4, 0, 9.0f, ECataclysmDungeonSubType::None, ECataclysmDungeonType::Quest);
	Run->Dungeons.Last().Cataclysm = ECataclysmType::Demonic;
	Stand(*Run, Hollow, *Pillar, 4, 0, 9.0f, ECataclysmDungeonSubType::Hollow, ECataclysmDungeonType::Quest);
	Run->Dungeons.Last().Cataclysm = ECataclysmType::Void;
	Stand(*Run, Walked, *Pillar, 60, 0, 50.0f);
	Stand(*Run, Shallow, *Pillar, 10, -8, 9.0f);
	Stand(*Run, Fallen, *Pillar, 40, 0, 500.0f, ECataclysmDungeonSubType::None, ECataclysmDungeonType::FallenCity);
	Run->Clock->CurrentDungeonId = Walked;

	const auto Floors = [Run](int32 DungeonId) { return Run->FindDungeon(DungeonId)->Floors; };
	FCataclysmEmpireTreeBonuses Bonuses;
	Bonuses.HalveFloorsFrom = 50;
	Bonuses.FloorsAdded = 5;
	Run->ChangeTreeBonuses(Bonuses);
	AddInfo(FString::Printf(TEXT("WHICH FOLLOW: halved %d, cow %d, rift %d, hollow %d, walked %d, shallow %d, fallen city %d"),
							Floors(Halved), Floors(Cow), Floors(Rift), Floors(Hollow), Floors(Walked), Floors(Shallow),
							Floors(Fallen)));
	TestEqual(TEXT("**60 floors halved to 30, and 5 added**"), Floors(Halved), 35);
	TestEqual(TEXT("its starting depth is the halved one"), Run->FindDungeon(Halved)->BaseFloors(), 30);
	TestEqual(TEXT("a Cow Level is deepened and not halved"), Floors(Cow), 65);
	TestEqual(TEXT("and walked at two days a floor"), Run->FindDungeon(Cow)->WalkDays, 130.0f);
	TestEqual(TEXT("a Rift keeps its four"), Floors(Rift), 4);
	TestEqual(TEXT("a Hollow keeps its four"), Floors(Hollow), 4);
	TestEqual(TEXT("the dungeon being walked keeps its floors"), Floors(Walked), 60);
	TestEqual(TEXT("one made before the limit keeps its two"), Floors(Shallow), 2);
	TestEqual(TEXT("a Fallen City dungeon is deepened"), Floors(Fallen), 45);
	TestEqual(TEXT("and its timer is left alone"), Run->Clock->FindTimer(Fallen)->DaysUntilResolve, 500.0f);

	Run->Clock->CurrentDungeonId = INDEX_NONE;
	Run->ChangeTreeBonuses(FCataclysmEmpireTreeBonuses());
	TestEqual(TEXT("**the respec gives the 60 floors back**"), Floors(Halved), 60);
	TestEqual(TEXT("and the Cow Level's"), Floors(Cow), 60);
	TestEqual(TEXT("and the Fallen City's 40"), Floors(Fallen), 40);
	return true;
}

/**
 * "DUNGEONS HERE HAVE 5 FEWER FLOORS" MEANS THE ONES STANDING THERE TOO, since 2026-12-31, and so does the walk upgrade. Two
 * Outposts, a 10-floor dungeon on each: the upgrade bought on one leaves its dungeon 5 floors, walked in 5 days, at the
 * share of its timer it had left; the other city's is untouched until that city buys 3 walk days off.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkCityUpgradeTest,
	"Cataclysm.EmpireTreeWalk.ACityUpgradeReachesTheDungeonsStandingThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkCityUpgradeTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	UCataclysmEmpireRun* Run = QuietRun(2741);
	TArray<int32> Outposts;
	for (const FCataclysmCity& City : Run->Map->Cities)
	{
		if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen)
		{
			Outposts.Add(City.CityId);
		}
	}
	if (!TestTrue(TEXT("set-up: two Outposts"), Outposts.Num() >= 2))
	{
		return false;
	}
	Stand(*Run, 920, *Run->Map->Find(Outposts[0]), 10, 0, 13.0f);
	Stand(*Run, 921, *Run->Map->Find(Outposts[1]), 10, 0, 13.0f);
	const bool bFewer = Buy(*Run, Outposts[0], TEXT("Test_Fewer"), ECataclysmCityUpgradeEffect::DungeonFloorsFewer, 5.0f);
	const FCataclysmDungeon Shorter = *Run->FindDungeon(920);
	const FCataclysmDungeonTimer Timer = *Run->Clock->FindTimer(920);
	const FCataclysmDungeon Other = *Run->FindDungeon(921);
	const bool bQuicker = Buy(*Run, Outposts[1], TEXT("Test_Quicker"), ECataclysmCityUpgradeEffect::DungeonWalkDaysFewer, 3.0f);
	const FCataclysmDungeon Quicker = *Run->FindDungeon(921);

	AddInfo(FString::Printf(TEXT("CITY: %d floors walked in %.0f days, %.0f of %.0f days left; the other city's %d floors in "
								 "%.0f days, then %.0f"),
							Shorter.Floors, Shorter.WalkDays, Timer.DaysUntilResolve, Timer.ResolveDays, Other.Floors,
							Other.WalkDays, Quicker.WalkDays));
	TestTrue(TEXT("set-up: both upgrades were bought"), bFewer && bQuicker);
	TestEqual(TEXT("**the dungeon standing there has 5 floors**"), Shorter.Floors, 5);
	TestEqual(TEXT("walked in 5 days"), Shorter.WalkDays, 5.0f);
	TestEqual(TEXT("a 5-floor dungeon's 18 days"), Timer.ResolveDays, 18.0f);
	TestEqual(TEXT("half of them left, as before"), Timer.DaysUntilResolve, 9.0f);
	TestEqual(TEXT("the other city's keeps its 10"), Other.Floors, 10);
	TestEqual(TEXT("**and is walked in 7 days once that city buys 3 off**"), Quicker.WalkDays, 7.0f);
	TestEqual(TEXT("at the depth it had"), Quicker.Floors, 10);
	return true;
}

/**
 * A QUEST DUNGEON THAT MOVES FOLLOWS THE UPGRADES OF THE CITY IT ARRIVES ON, by its timer's move and by a fall's. War's, 20
 * floors, stands on an Outpost that bought 10 floors fewer and 3 walk days: 10 floors, walked in 7 days. On a city that
 * bought nothing it has its 20 again, walked in 20, with a 20-floor dungeon's timer, full because it has just hit.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkQuestMoveTest,
	"Cataclysm.EmpireTreeWalk.AQuestDungeonThatMovesFollowsItsNewCitysUpgrades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkQuestMoveTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	for (const bool bByAFall : {false, true})
	{
		UCataclysmEmpireRun* Run = QuietRun(2741);
		const FCataclysmCity* From = FirstOf(*Run, ECataclysmCityTier::Outpost);
		if (!TestNotNull(TEXT("set-up: an Outpost"), From))
		{
			return false;
		}
		const int32 Left = From->CityId;
		Stand(*Run, 950, *From, 20, 0, 1.0f, ECataclysmDungeonSubType::None, ECataclysmDungeonType::Quest);
		Run->Dungeons.Last().Cataclysm = ECataclysmType::War;
		const bool bBought =
			Buy(*Run, Left, TEXT("Test_Fewer"), ECataclysmCityUpgradeEffect::DungeonFloorsFewer, 10.0f)
			&& Buy(*Run, Left, TEXT("Test_Quicker"), ECataclysmCityUpgradeEffect::DungeonWalkDaysFewer, 3.0f);
		const FCataclysmDungeon There = *Run->FindDungeon(950);

		// ITS TIMER RUNS OUT EVERY DAY UNTIL IT HAS MOVED: the move is a coin's, a fall's is not.
		FCataclysmDayReport Report;
		for (int32 Tries = 0; Tries < 60 && Run->FindDungeon(950)->CityId == Left; ++Tries)
		{
			for (FCataclysmDungeonTimer& Timer : Run->Clock->Timers)
			{
				Timer.DaysUntilResolve = Timer.DungeonId == 950 ? 1.0f : 60.0f;
			}
			FCataclysmCity* City = Run->Map->Cities.FindByPredicate([Left](const FCataclysmCity& Each) { return Each.CityId == Left; });
			City->Defence = bByAFall ? 1.0f : City->MaxDefence;
			City->Population = City->MaxPopulation;
			Report = Run->AdvanceDay();
		}
		const FCataclysmDungeon Moved = *Run->FindDungeon(950);
		const FCataclysmDungeonTimer Timer = *Run->Clock->FindTimer(950);

		AddInfo(FString::Printf(TEXT("QUEST MOVE, %s: %d floors in %.0f days on its city; then %s, %d floors in %.0f days, %.0f "
									 "of %.0f days left"),
								bByAFall ? TEXT("by a fall") : TEXT("by its timer"), There.Floors, There.WalkDays,
								Moved.CityId != Left ? TEXT("moved") : TEXT("STILL THERE"), Moved.Floors, Moved.WalkDays,
								Timer.DaysUntilResolve, Timer.ResolveDays));
		TestTrue(TEXT("set-up: both upgrades were bought"), bBought);
		TestEqual(TEXT("CONTROL: 10 floors where the upgrade stands"), There.Floors, 10);
		TestEqual(TEXT("walked in 7 days"), There.WalkDays, 7.0f);
		TestTrue(TEXT("it moved"), Moved.CityId != Left);
		TestEqual(TEXT("the way this turn is about"), Report.MovedByAFall.Contains(950), bByAFall);
		TestEqual(TEXT("**its 20 floors on the new city**"), Moved.Floors, 20);
		TestEqual(TEXT("walked in 20 days"), Moved.WalkDays, 20.0f);
		TestEqual(TEXT("with a 20-floor dungeon's timer"), Timer.ResolveDays, 42.0f);
		TestEqual(TEXT("full, for it has just hit"), Timer.DaysUntilResolve, 42.0f);
	}
	return true;
}

/**
 * NO FLOORS OF THE TREE REACH THE BOSS SINCE 2026-12-09: a boss dungeon is as deep as its arena is paid, 125 floors, by
 * the coordinating session's ruling for per-Cataclysm bosses slice S2. With 30 flat floors and 20 a type for Infinite
 * Depths it is 125, and with 500 fewer it is 125. CONTROL: the ordinary dungeons a surge makes still get both. Until then
 * the boss got the flat floors and not Infinite Depths (W3), and was 130 here.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkBossTest,
	"Cataclysm.EmpireTreeWalk.NoFloorsOfTheTreeReachTheBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkBossTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Both;
	Both.FloorsAdded = 30;
	Both.FloorsAddedPerActiveType = 20;
	UCataclysmEmpireRun* Run = QuietRun(2741, Both);
	Run->bCataclysmDungeonOpened = true;
	Run->CataclysmDungeonBaseFloors = 100;
	Run->BasicDungeonsCleared = 0;
	const int32 WithTheTree = Run->CataclysmDungeonFloorsNow();
	const int32 OrdinaryAdds = Run->Surges != nullptr ? Run->Surges->FloorsTheTreeAdds : -1;
	FCataclysmEmpireTreeBonuses Shallow;
	Shallow.FloorsAdded = -500;
	Run->SetTreeBonuses(Shallow);
	const int32 Shallowest = Run->CataclysmDungeonFloorsNow();

	AddInfo(FString::Printf(TEXT("BOSS: with the tree %d; with 500 fewer %d; an ordinary dungeon gets %d"), WithTheTree,
							Shallowest, OrdinaryAdds));
	TestEqual(TEXT("the boss is 125 floors with the tree's floors"), WithTheTree, FCataclysmDungeon::ArenaScoredAsFloors);
	TestEqual(TEXT("and 125 with 500 fewer"), Shallowest, FCataclysmDungeon::ArenaScoredAsFloors);
	TestEqual(TEXT("CONTROL: an ordinary dungeon gets the flat floors and 20 for each Cataclysm faced"), OrdinaryAdds,
			  30 + 20 * Run->ActiveCataclysms.Num());
	return true;
}

// ---------------------------------------------------------------------------
// Tactical Entry and the minimum, the owner's text and answers of 2026-12-17
// ---------------------------------------------------------------------------

/**
 * TACTICAL ENTRY HALVES A DUNGEON'S FLOORS FROM 50, ROUNDED UP, BEFORE EVERY FLOOR MODIFIER: the owner's answer "50 and
 * above". 49 stays 49, 50 is 25, 51 is 26 and 100 is 50; with no node 60 stays 60. A Fallen City dungeon absorbing 60 is
 * halved before the tree's 30 floors are added, and keeps those 30 in `UpgradeFloors`, so its base depth is the halved
 * one; absorbing 49 it is not halved.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkTacticalEntryTest,
	"Cataclysm.EmpireTreeWalk.TacticalEntryHalvesTheFloorsFromFiftyBeforeTheModifiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkTacticalEntryTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	const int32 FortyNine = UCataclysmSurgeScheduler::HalvedByTacticalEntry(49, 50);
	const int32 Fifty = UCataclysmSurgeScheduler::HalvedByTacticalEntry(50, 50);
	const int32 FiftyOne = UCataclysmSurgeScheduler::HalvedByTacticalEntry(51, 50);
	const int32 Hundred = UCataclysmSurgeScheduler::HalvedByTacticalEntry(100, 50);
	const int32 NoNode = UCataclysmSurgeScheduler::HalvedByTacticalEntry(60, 0);

	UCataclysmEmpireRun* Run = QuietRun(2741);
	const FCataclysmCity* Outpost = FirstOf(*Run, ECataclysmCityTier::Outpost);
	if (!TestNotNull(TEXT("set-up: an Outpost"), Outpost))
	{
		return false;
	}
	const int32 Least = UCataclysmSurgeScheduler::SpecFor(ECataclysmDungeonType::FallenCity, Outpost->Tier).LeastFloors;
	const FCataclysmDungeon Halved = UCataclysmSurgeScheduler::MakeFallenCityDungeon(9, *Outpost, 40, 60, 30, 50);
	const FCataclysmDungeon Whole = UCataclysmSurgeScheduler::MakeFallenCityDungeon(9, *Outpost, 40, 49, 30, 50);

	AddInfo(FString::Printf(TEXT("TACTICAL ENTRY: 49 -> %d, 50 -> %d, 51 -> %d, 100 -> %d, no node 60 -> %d; a Fallen City "
								 "absorbing 60 with 30 added %d floors (%d added, base %d), absorbing 49 %d (base %d); "
								 "the tier's least %d"),
							FortyNine, Fifty, FiftyOne, Hundred, NoNode, Halved.Floors, Halved.UpgradeFloors,
							Halved.BaseFloors(), Whole.Floors, Whole.BaseFloors(), Least));
	TestEqual(TEXT("**49 floors is not halved**"), FortyNine, 49);
	TestEqual(TEXT("**50 floors is: 25**"), Fifty, 25);
	TestEqual(TEXT("51 is 26, rounded up"), FiftyOne, 26);
	TestEqual(TEXT("100 is 50"), Hundred, 50);
	TestEqual(TEXT("no node: 60 stays 60"), NoNode, 60);
	TestTrue(TEXT("set-up: the tier's least floors are under 49"), Least < 49);
	TestEqual(TEXT("a Fallen City absorbing 60: halved to 30, then 30 added"), Halved.Floors, 60);
	TestEqual(TEXT("the 30 kept as added"), Halved.UpgradeFloors, 30);
	TestEqual(TEXT("so its base depth is the halved 30"), Halved.BaseFloors(), 30);
	TestEqual(TEXT("absorbing 49: not halved, 49 + 30"), Whole.Floors, 79);
	TestEqual(TEXT("base 49"), Whole.BaseFloors(), 49);
	return true;
}

/**
 * A SURGE'S DUNGEONS ARE MADE HALVED: two runs on one seed, one with Tactical Entry's figure at 1 so that every roll is
 * halved, fire the same surge; each dungeon that is not a Quest has half the floors, rounded up, none counted as added,
 * and its halved floors as its base depth. QUEST DUNGEONS ARE LEFT OUT OF THE COUNT: a Rift, a Demonic Quest dungeon,
 * is never halved, as no floor modifier moves it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkTacticalSurgeTest,
	"Cataclysm.EmpireTreeWalk.ASurgeMakesItsDungeonsWithTacticalEntrysHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkTacticalSurgeTest::RunTest(const FString&)
{
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Halving;
	Halving.HalveFloorsFrom = 1;
	UCataclysmEmpireRun* Plain = QuietRun(2741);
	UCataclysmEmpireRun* Halved = QuietRun(2741, Halving);
	for (UCataclysmEmpireRun* Run : { Plain, Halved })
	{
		Run->Surges->NextSurgeDay = static_cast<float>(Run->Day() + 1);
		Run->AdvanceDay();
	}
	if (!TestTrue(TEXT("set-up: both surges landed the same number of dungeons"),
				  Plain->Dungeons.Num() > 0 && Plain->Dungeons.Num() == Halved->Dungeons.Num()))
	{
		return false;
	}

	int32 Checked = 0;
	int32 HalvedRight = 0;
	int32 Quests = 0;
	for (int32 Index = 0; Index < Plain->Dungeons.Num(); ++Index)
	{
		const FCataclysmDungeon& A = Plain->Dungeons[Index];
		const FCataclysmDungeon& B = Halved->Dungeons[Index];
		if (A.Type == ECataclysmDungeonType::Quest)
		{
			++Quests;
			continue;
		}
		++Checked;
		// A COW LEVEL KEEPS ITS FLOORS, since 2026-12-30.
		const int32 Expected = A.SubType == ECataclysmDungeonSubType::CowLevel ? A.Floors : FMath::DivideAndRoundUp(A.Floors, 2);
		HalvedRight += (B.Floors == Expected && B.UpgradeFloors == 0
						&& B.BaseFloors() == B.Floors) ? 1 : 0;
	}

	AddInfo(FString::Printf(TEXT("TACTICAL SURGE: %d dungeons, %d not Quests, %d of them halved as made; %d Quests"),
							Plain->Dungeons.Num(), Checked, HalvedRight, Quests));
	TestTrue(TEXT("set-up: the surge made a dungeon that is not a Quest"), Checked > 0);
	TestEqual(TEXT("every one is made with half its floors, a Cow Level with all of them, none counted as added"), HalvedRight, Checked);
	return true;
}

/**
 * THE MINIMUM IS HALF THE BASE DEPTH, ROUNDED UP, AND FLOORS REMOVED LATER NEVER LOWER IT. The owner's example: a
 * 50-floor dungeon brought to one floor "would still take 25 days to run", with no node at all and with a share of 0.1.
 * A 60-floor roll halved by Tactical Entry is a base of 30, a 15-day minimum. A boss dungeon's base is its one arena, a
 * one-day minimum, though it is 125 floors deep (the coordinating session's ruling of 2026-12-17). The Last Stand's one
 * day stands under the minimum (the same ruling; `TheLastStandOptionWalksADungeonOnAFallingCityInOneDay` walks a
 * 20-floor dungeon in one day), and a Cow Level is not reduced at all.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWalkMinimumTest,
	"Cataclysm.EmpireTreeWalk.TheMinimumIsHalfTheBaseDepthWhateverFloorsAreRemoved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeWalkMinimumTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmDungeon OneFloor = Walk(1, 1.0f);
	OneFloor.UpgradeFloors = -49;
	FCataclysmDungeon HalvedRoll = Walk(30, 30.0f);
	FCataclysmDungeon Boss = Walk(FCataclysmDungeon::ArenaScoredAsFloors, 1.0f, ECataclysmDungeonType::Cataclysm);
	Boss.Arenas = { ECataclysmType::War };

	FCataclysmEmpireTreeBonuses Steep;
	Steep.WalkTimeFactor = 0.1f;
	UCataclysmEmpireRun* Bare = QuietRun(2741);
	UCataclysmEmpireRun* Fast = QuietRun(2741, Steep);
	const float BareOne = Bare->EffectiveWalkDaysFor(OneFloor);
	const float FastOne = Fast->EffectiveWalkDaysFor(OneFloor);
	const float FastHalved = Fast->EffectiveWalkDaysFor(HalvedRoll);
	const float FastBoss = Fast->EffectiveWalkDaysFor(Boss);

	AddInfo(FString::Printf(TEXT("MINIMUM: 50 floors brought to 1, no node %.1f, at 0.1 %.1f (base %d); a halved 60 at 0.1 "
								 "%.1f; the boss at 0.1 %.1f (base %d)"),
							BareOne, FastOne, OneFloor.BaseFloors(), FastHalved, FastBoss, Boss.BaseFloors()));
	TestEqual(TEXT("set-up: the base depth of 1 floor with 49 removed is 50"), OneFloor.BaseFloors(), 50);
	TestEqual(TEXT("**the owner's example, no node: 25 days**"), BareOne, 25.0f, 0.0001f);
	TestEqual(TEXT("**and with a share of 0.1: still 25**"), FastOne, 25.0f, 0.0001f);
	TestEqual(TEXT("a 60-floor roll halved to 30: 15 days at 0.1"), FastHalved, 15.0f, 0.0001f);
	TestEqual(TEXT("the boss dungeon's base is its one arena"), Boss.BaseFloors(), 1);
	TestEqual(TEXT("so its minimum is a day"), FastBoss, 1.0f, 0.0001f);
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
// Whole days -- the owner, 2026-12-21
// ---------------------------------------------------------------------------

/**
 * THE OWNER, 2026-12-21: "for some reason i'm getting dungeon walk times of decimals. We've been over this, you can't
 * have .x of a day. It's either a day or it isn't. ... it needs to round to the nearest whole number." The walk is
 * rounded once, in `UCataclysmEmpireRun::EffectiveWalkDaysFor`, through `UCataclysmDayClock::WholeDays`; each floor is
 * charged whole days by `WalkDaysForFloor`; a dungeon's timer is rounded where `UCataclysmSurgeScheduler::MakeDungeon`
 * rolls it. `Cataclysm.WholeDayWalk.` IS A NEW GROUP and selects these and nothing else.
 *
 * The shares are written as `WalkTimeFactor` by hand so the fractions are known: 0.7 of 12 days is 8.4, 0.75 of 10 is
 * 7.5 (exact in binary, so a true half), and 0.7 of 8 is 5.6. Each stays above half its floors, the minimum.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkRoundingTest,
	"Cataclysm.WholeDayWalk.AReducedWalkIsRoundedToTheNearestWholeDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkRoundingTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Seven;
	Seven.WalkTimeFactor = 0.7f;
	FCataclysmEmpireTreeBonuses ThreeQuarters;
	ThreeQuarters.WalkTimeFactor = 0.75f;
	UCataclysmEmpireRun* SevenRun = QuietRun(2741, Seven);
	UCataclysmEmpireRun* QuarterRun = QuietRun(2741, ThreeQuarters);

	const float PointFour = SevenRun->EffectiveWalkDaysFor(Walk(12, 12.0f));
	const float PointFive = QuarterRun->EffectiveWalkDaysFor(Walk(10, 10.0f));
	const float PointSix = SevenRun->EffectiveWalkDaysFor(Walk(8, 8.0f));
	AddInfo(FString::Printf(TEXT("WHOLE DAY ROUNDING: 8.4 is %.3f, 7.5 is %.3f, 5.6 is %.3f"), PointFour, PointFive,
							PointSix));

	TestEqual(TEXT("**0.7 of 12 is 8.4, rounded down to 8**"), PointFour, 8.0f);
	TestEqual(TEXT("**0.75 of 10 is 7.5, rounded up to 8**"), PointFive, 8.0f);
	TestEqual(TEXT("0.7 of 8 is 5.6, rounded up to 6"), PointSix, 6.0f);
	TestEqual(TEXT("and shown so"), UCataclysmEmpireMapLayout::WalkDaysShown(PointFour), FString(TEXT("walk 8 days")));
	return true;
}

/**
 * A reduction that takes a walk below one day still costs one: a 1-floor dungeon at 0.3 of its walk would be 0.3 days,
 * rounded to none, and a 2-floor dungeon at 0.1 would be 0.2. Both are held at the minimum, half the base depth rounded
 * up, which is one day for either.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWholeDayWalkLeastTest,
	"Cataclysm.WholeDayWalk.AWalkReducedBelowADayStillCostsOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWholeDayWalkLeastTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeWalkTest;

	FCataclysmEmpireTreeBonuses Steep;
	Steep.WalkTimeFactor = 0.3f;
	FCataclysmEmpireTreeBonuses Steeper;
	Steeper.WalkTimeFactor = 0.1f;
	const FCataclysmDungeon One = Walk(1, 1.0f);
	const FCataclysmDungeon Two = Walk(2, 2.0f);
	UCataclysmEmpireRun* SteepRun = QuietRun(2741, Steep);
	UCataclysmEmpireRun* SteeperRun = QuietRun(2741, Steeper);
	const float OneFloor = SteepRun->EffectiveWalkDaysFor(One);
	const float TwoFloors = SteeperRun->EffectiveWalkDaysFor(Two);
	AddInfo(FString::Printf(TEXT("WHOLE DAY LEAST: 1 floor at 0.3 %.3f, 2 floors at 0.1 %.3f"), OneFloor, TwoFloors));

	TestEqual(TEXT("**0.3 of a day is one day**"), OneFloor, 1.0f);
	TestEqual(TEXT("0.2 of a day is one day"), TwoFloors, 1.0f);
	TestEqual(TEXT("and the one floor is charged that day"), SteepRun->WalkDaysForFloor(One, 1), 1);
	TestEqual(TEXT("the two floors are charged one day between them"),
			  SteeperRun->WalkDaysForFloor(Two, 1) + SteeperRun->WalkDaysForFloor(Two, 2), 1);
	return true;
}

/**
 * Every floor is charged whole days, the floors of a whole walk add up to exactly the figure the screen shows, and the
 * clock spends exactly that many days with no part of one left over. Spent through `SpendFloorTime` outside a dungeon,
 * where each whole day runs at once and gives a report, so the reports count the days. A 7-day walk over 10 floors is
 * the case a float rate of 0.7 a floor got wrong. A walk left after 3 of its 10 floors has spent whole days only. The
 * game mode's own call, `WalkDaysForFloor` of the floor just reached, is held by
 * `tools/tests/test_empire_tree_walk_and_depth.py`.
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
		float Factor;
	};
	const TArray<FCase> Cases = { { 10, 0.7f }, { 10, 0.75f }, { 3, 0.9f }, { 7, 0.85f }, { 25, 0.7f }, { 12, 0.7f } };
	int32 Wrong = 0;
	for (const FCase& Case : Cases)
	{
		FCataclysmEmpireTreeBonuses Bonuses;
		Bonuses.WalkTimeFactor = Case.Factor;
		UCataclysmEmpireRun* Run = QuietRun(2741, Bonuses);
		const FCataclysmDungeon Dungeon = Walk(Case.Floors, static_cast<float>(Case.Floors));
		const float Figure = Run->EffectiveWalkDaysFor(Dungeon);
		const FString Shown = UCataclysmEmpireMapLayout::WalkDaysShown(Figure);

		int32 Charged = 0;
		int32 Reports = 0;
		bool bEachAtMostCeil = true;
		const int32 MostAFloor = FMath::CeilToInt(Figure / static_cast<float>(Case.Floors));
		for (int32 Floor = 1; Floor <= Case.Floors; ++Floor)
		{
			const int32 Days = Run->WalkDaysForFloor(Dungeon, Floor);
			bEachAtMostCeil &= Days >= 0 && Days <= MostAFloor;
			Charged += Days;
			Reports += Run->SpendFloorTime(static_cast<float>(Days)).Num();
		}
		AddInfo(FString::Printf(TEXT("WHOLE DAY FLOORS: %d floors at %.2f: \"%s\", charged %d, the clock ran %d days, %.4f "
									 "of a day left"),
								Case.Floors, Case.Factor, *Shown, Charged, Reports, Run->Clock->PartialDay));
		const bool bRight = Shown == FString::Printf(TEXT("walk %d day%s"), Charged, Charged == 1 ? TEXT("") : TEXT("s"))
			&& Reports == Charged && Run->Clock->PartialDay == 0.0f && bEachAtMostCeil;
		Wrong += bRight ? 0 : 1;
	}
	TestEqual(TEXT("**every walk's floors add up to the figure shown, and the clock ran exactly that, nothing left**"),
			  Wrong, 0);

	// THE 7-DAY WALK OVER 10 FLOORS, LEFT AFTER 3: whole days, and no part of one carried.
	FCataclysmEmpireTreeBonuses Seven;
	Seven.WalkTimeFactor = 0.7f;
	UCataclysmEmpireRun* Run = QuietRun(2741, Seven);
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
 * NO WALK FIGURE REACHES THE SCREEN WITH A FRACTION, for every reduction the tree's share nodes can give: Pacing and
 * Rapid Descent at every point count from 0 to 10, with and without Fleet Footed, added up through the real tables, on
 * every depth from 1 to 60 floors. The figure is a whole number and its words hold no ".".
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
	int32 Checked = 0;
	int32 Fractions = 0;
	int32 Reduced = 0;
	FString First;
	for (int32 PacingPoints = 0; PacingPoints <= 10; ++PacingPoints)
	{
		for (int32 RapidPoints = 0; RapidPoints <= 10; ++RapidPoints)
		{
			for (const bool bFleet : { false, true })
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
				for (int32 Floors = 1; Floors <= 60; ++Floors)
				{
					const float Figure = Run->EffectiveWalkDaysFor(Walk(Floors, static_cast<float>(Floors)));
					const FString Shown = UCataclysmEmpireMapLayout::WalkDaysShown(Figure);
					++Checked;
					Reduced += Figure < static_cast<float>(Floors) ? 1 : 0;
					if (Figure != FMath::RoundToFloat(Figure) || Shown.Contains(TEXT(".")))
					{
						++Fractions;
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
	AddInfo(FString::Printf(TEXT("WHOLE DAY SCREEN: %d walks checked, %d reduced, %d with a fraction%s%s"), Checked,
							Reduced, Fractions, First.IsEmpty() ? TEXT("") : TEXT(", the first "), *First));
	TestTrue(TEXT("set-up: the reductions reached most of the walks"), Reduced > Checked / 2);
	TestEqual(TEXT("**no walk figure or its words holds a fraction**"), Fractions, 0);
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
