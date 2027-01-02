// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Player/CataclysmEmpireTree.h"
#include "Tests/CataclysmEmpireTreeTestTables.h"

/**
 * The empire upgrade tree's buying rules, over the real generated tables. Issue #2741, slice 1a.
 *
 * THE REAL TREE AND NOT A HAND-MADE ONE. Every test reads `DT_EmpireTreeNodes` and `DT_EmpireTreeEdges`, so the rules
 * are tested against the graph a player buys from, and a node named here that the tree file loses fails here. Node
 * identifiers are the tree file's; each is named beside its constant.
 *
 * WHAT IS NOT HERE: where the allocation is kept and where the bank is spent from (the account record, slice 1b), and
 * what a bought node does (slices 3 to 5).
 */

namespace CataclysmEmpireTreeTestNodes
{
	// Architect.
	const FName StructuralIntegrity(TEXT("basic_0000000w"));	// a root, 10 points
	const FName FortifiedGates(TEXT("basic_arch_t1d"));			// <- Structural Integrity at 2, 8 points
	const FName EnduringFoundations(TEXT("basic_arch_t1e"));	// a root, 10 points
	const FName MasonryTechniques(TEXT("basic_00000010"));		// <- Fortified Gates at 6, or Enduring Foundations at 8
	const FName UrbanPlanning(TEXT("basic_0000000x"));			// <- Enduring Foundations at 2
	const FName Foundation(TEXT("basic_0000000v"));				// <- Urban Planning at 2, 10 points
	const FName Scaffolding(TEXT("keystone_0000000z"));			// <- Foundation full; buyable since issue #2832
	const FName MetropolitanGrowth(TEXT("basic_00000016"));		// 10 points
	const FName CivicPride(TEXT("basic_arch_civic_pride"));		// <- Metropolitan Growth at 8; buyable since #2741 slice 9
	const FName ImperialRoads(TEXT("basic_arch_t3d"));			// 10 points
	const FName ScorchedEarth(TEXT("keystone_00000019"));		// <- Imperial Roads full; waits on destroying an upgrade
	const FName RoyalEngineersBlessing(TEXT("capstone_0000001i"));	// the Architect branch's capstone

	// Explorer.
	const FName Pacing(TEXT("basic_00000029"));					// a root, 10 points
	const FName FleetFooted(TEXT("keystone_0000002b"));			// <- Pacing full

	// Treasury. (Coinage was the Treasury root used here until gold existed: issue #2741 slice 6 builds it. Rough Draft,
	// an Artisan root, was used after it until #2741's crafting slice C4 built it, 2026-11-25.)
	const FName MerchantGuild(TEXT("basic_tres_t1e"));		// <- Coinage at 2; waits on a market

	// The centre.
	const FName Foundations(TEXT("capstone_0000000m"));			// 25: Aegis of Hope, The Delver, The Hoarder
	const FName EdictsOfPower(TEXT("capstone_0000000n"));		// 50: option 3, The Soul Forge, built in #47 slice F6
	const FName ImperialZenith(TEXT("capstone_0000000p"));		// 200: option 1, Imperial Prowess, built in slice 8

	/**
	 * Puts `Points` into one branch's ordinary nodes, in the branch's own order, ignoring every rule. For a test whose
	 * subject is a threshold and not the path to it: how many points the tree holds is all a threshold reads.
	 */
	void FillBranch(const UDataTable* Nodes, FCataclysmPassiveAllocation& Allocation, const FString& Branch,
					int32 Points)
	{
		for (const FName Node : UCataclysmEmpireTree::NodesIn(Nodes, Branch))
		{
			const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(Nodes, Node);
			if (Points <= 0)
			{
				return;
			}
			if (!Row || Row->Kind == UCataclysmEmpireTree::CapstoneKind)
			{
				continue;
			}
			const int32 Taken = FMath::Min(Points, Row->MaxPoints - Allocation.PointsIn(Node));
			if (Taken > 0)
			{
				Allocation.Add(Node, Taken);
				Points -= Taken;
			}
		}
	}
}

// NO `using namespace` AT FILE SCOPE: in a unity build it would reach the test files compiled after this one, and a
// name such as `Foundation` or `Pacing` there would become ambiguous. Each test opens the namespace inside its body.

// ---------------------------------------------------------------------------
// The tables
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeTablesTest,
	"Cataclysm.EmpireTree.TheTablesHoldEveryNodeInItsBranch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeTablesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the node table loads"), Nodes) || !TestNotNull(TEXT("the edge table loads"), Edges))
	{
		return false;
	}

	// WHAT THE TABLES MUST BE, AND NOT HOW BIG THEY ARE TODAY (issue #2928). The counts (159 nodes, 158 edges, 40, 39,
	// 38 and 38 a branch) only restated the tree file, and moved with every node added. What holds whatever the size:
	// every edge joins two nodes of the table, no two edges join the same pair, and every node sits in one of the four
	// branches or the centre.
	//
	// THIS USED TO SAY "ONE EDGE FEWER THAN NODES, SINCE THE TREE IS A TREE", and that was never a rule. On 2026-12-09
	// the tree held 159 nodes, 20 roots and 19 nodes with two parents, so 159 - 20 + 19 = 158 edges: one fewer only
	// because 20 and 19 differ by one. The owner's second route to Lessons of War (Exclusionary Mapping then), from Bounty, made it the
	// twentieth node with two parents.
	const int32 NodeCount = Nodes->GetRowMap().Num();
	TestTrue(TEXT("CONTROL: the node table holds nodes"), NodeCount > 0);
	TArray<FCataclysmEmpireTreeEdgeRow*> EdgeRows;
	Edges->GetAllRows(TEXT("TheTablesHoldEveryNodeInItsBranch"), EdgeRows);
	TestTrue(TEXT("CONTROL: the edge table holds edges"), EdgeRows.Num() > 0);
	TSet<FString> Pairs;
	for (const FCataclysmEmpireTreeEdgeRow* Row : EdgeRows)
	{
		TestTrue(FString::Printf(TEXT("the edge %s -> %s leaves a node"), *Row->Source, *Row->Target),
				 Nodes->GetRowMap().Contains(FName(*Row->Source)));
		TestTrue(FString::Printf(TEXT("the edge %s -> %s enters a node"), *Row->Source, *Row->Target),
				 Nodes->GetRowMap().Contains(FName(*Row->Target)));
		bool bAlreadyJoined = false;
		Pairs.Add(Row->Source + TEXT(" -> ") + Row->Target, &bAlreadyJoined);
		TestFalse(FString::Printf(TEXT("no second edge joins %s -> %s"), *Row->Source, *Row->Target), bAlreadyJoined);
	}
	int32 InABranch = 0;
	for (const TCHAR* Branch : {TEXT("Architect"), TEXT("Explorer"), TEXT("Treasury"), TEXT("Artisan")})
	{
		const int32 InThis = UCataclysmEmpireTree::NodesIn(Nodes, Branch).Num();
		TestTrue(FString::Printf(TEXT("the %s branch holds nodes"), Branch), InThis > 0);
		InABranch += InThis;
	}
	// THE FOUR TIER-MILESTONE CAPSTONES IN THE MIDDLE: a figure the design fixes, one for each milestone.
	const int32 InTheCentre = UCataclysmEmpireTree::NodesIn(Nodes, UCataclysmEmpireTree::CentreBranch).Num();
	TestEqual(TEXT("the centre holds the four tier milestones (the design's figure)"), InTheCentre, 4);
	TestEqual(TEXT("and every node is in a branch or the centre"), InABranch + InTheCentre, NodeCount);
	TestEqual(TEXT("Foundation is an Architect node"), UCataclysmEmpireTree::BranchOf(Nodes, Foundation),
			  FString(TEXT("Architect")));
	TestEqual(TEXT("Pacing is an Explorer node"), UCataclysmEmpireTree::BranchOf(Nodes, Pacing),
			  FString(TEXT("Explorer")));
	return true;
}

// ---------------------------------------------------------------------------
// What opens a node
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeEdgeTest,
	"Cataclysm.EmpireTree.ANodeOpensWhenItsParentHoldsWhatTheEdgeAsks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeEdgeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	TestTrue(TEXT("a node with no edge into it is open"),
			 UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, StructuralIntegrity, 5.0).IsEmpty());

	Allocation.Add(StructuralIntegrity, 1);
	const FString Shut = UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, FortifiedGates, 5.0);
	TestTrue(TEXT("its child is shut with one point in it"), Shut.Contains(TEXT("is shut")));

	Allocation.Add(StructuralIntegrity, 1);
	TestTrue(TEXT("and open at the edge's two"),
			 UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, FortifiedGates, 5.0).IsEmpty());

	// A KEYSTONE ASKS FOR ITS PARENT FULL, which the file writes into the edge.
	FCataclysmPassiveAllocation Keystone;
	Keystone.Add(Pacing, 9);
	TestFalse(TEXT("Fleet Footed is shut at nine of Pacing's ten"),
			  UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Keystone, FleetFooted));
	Keystone.Add(Pacing, 1);
	TestTrue(TEXT("and open at ten"), UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Keystone, FleetFooted));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeAnyParentTest,
	"Cataclysm.EmpireTree.ANodeWithTwoParentsOpensWhenEitherIsSatisfied",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeAnyParentTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	// MASONRY TECHNIQUES: Fortified Gates at 6, or Enduring Foundations at 8. The coordinating session's C2.
	FCataclysmPassiveAllocation Neither;
	Neither.Add(FortifiedGates, 5);
	Neither.Add(EnduringFoundations, 7);
	TestFalse(TEXT("shut with each parent one short"),
			  UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Neither, MasonryTechniques));

	FCataclysmPassiveAllocation First;
	First.Add(FortifiedGates, 6);
	TestTrue(TEXT("open through Fortified Gates alone"),
			 UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, First, MasonryTechniques));

	FCataclysmPassiveAllocation Second;
	Second.Add(EnduringFoundations, 8);
	TestTrue(TEXT("open through Enduring Foundations alone"),
			 UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Second, MasonryTechniques));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeLessonsOfWarFromBountyTest,
	"Cataclysm.EmpireTree.LessonsOfWarOpensFromBountyWithoutTheArchitectRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeLessonsOfWarFromBountyTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	// A SECOND ROUTE TO EXCLUSIONARY MAPPING, FROM BOUNTY AT 3. The owner, 2026-12-09: "give exclusionary mapping a
	// secound route from bounty"; the 3 points are the coordinating session's, the same as Bounty to Scout Parties.
	// Before it the node was reached only through Deep Boring at 2 and Architectural Insight at 8, both of which added
	// floors then. The route here is Pacing 2, Opportunist 4, Bounty 3, with no point in either. SINCE 2027-01-01 DEEP
	// BORING IS CROWDED HALLS AND EXCLUSIONARY MAPPING IS LESSONS OF WAR, in the same places.
	const FName Opportunist(TEXT("basic_expl_t1e"));			// <- Pacing at 2
	const FName Bounty(TEXT("basic_0000002e"));					// <- Opportunist at 4, or Architectural Insight at 8
	const FName CrowdedHalls(TEXT("basic_0000002g"));			// a root
	const FName ArchitecturalInsight(TEXT("basic_expl_t2g"));	// <- Crowded Halls at 2
	const FName LessonsOfWar(TEXT("basic_0000002f"));			// <- Architectural Insight at 8, or Bounty at 3

	FCataclysmPassiveAllocation Route;
	Route.Add(Pacing, 2);
	TestTrue(TEXT("CONTROL: Pacing at 2 opens Opportunist"),
			 UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Route, Opportunist));
	Route.Add(Opportunist, 4);
	TestTrue(TEXT("CONTROL: Opportunist at 4 opens Bounty"), UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Route, Bounty));
	Route.Add(Bounty, 2);
	TestFalse(TEXT("CONTROL: with Bounty at 2, Lessons of War is shut"),
			  UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Route, LessonsOfWar));
	Route.Add(Bounty, 1);
	TestEqual(TEXT("CONTROL: no point in Crowded Halls"), Route.PointsIn(CrowdedHalls), 0);
	TestEqual(TEXT("CONTROL: no point in Architectural Insight"), Route.PointsIn(ArchitecturalInsight), 0);
	TestEqual(TEXT("Bounty holds 3"), Route.PointsIn(Bounty), 3);
	TestTrue(TEXT("**with Bounty at 3, a point can go into Lessons of War**"),
			 UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Route, LessonsOfWar, 50.0).IsEmpty());

	// THE FIRST ROUTE STAYS: Architectural Insight at 8 still opens it, with nothing in Bounty.
	FCataclysmPassiveAllocation Architect;
	Architect.Add(ArchitecturalInsight, 8);
	TestTrue(TEXT("Architectural Insight at 8 still opens it"),
			 UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Architect, LessonsOfWar));
	return true;
}

// ---------------------------------------------------------------------------
// A node not built yet can be bought, and opens the node behind it. Issue #3015
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeWaitsOnTest,
	"Cataclysm.EmpireTree.ANodeNotBuiltYetCanBeBoughtAndOpensTheNodeBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-12-02 (issue #3015): "There are passives in the empire upgrade tree that can't be bought because they
 * haven't been built, however they block access to stuff behind them. Either finish the empire upgrade tree or make it so
 * you can still buy them even if they don't do anything." The coordinating session chose the second. Until then a node
 * waiting on a system was refused before anything else (the owner's scope ruling of 2026-11-18), and this test asserted
 * that refusal under the name `ANodeWhoseSystemIsMissingIsRefusedAndSaysWhich`.
 */
bool FCataclysmEmpireTreeWaitsOnTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	// SCORCHED EARTH, NOT BUILT, WITH ITS EDGE SATISFIED: bought.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(ImperialRoads, 10);
	TestFalse(TEXT("CONTROL: Scorched Earth still waits on a system"),
			  UCataclysmEmpireTree::WaitsOn(Nodes, ScorchedEarth).IsEmpty());
	TestTrue(TEXT("**with Imperial Roads full, nothing refuses Scorched Earth**"),
			 UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, ScorchedEarth, 50.0).IsEmpty());
	double Bank = 50.0;
	FString Reason;
	TestTrue(TEXT("**and a point goes into it**"),
			 UCataclysmEmpireTree::Spend(Nodes, Edges, Allocation, ScorchedEarth, Bank, Reason));
	TestEqual(TEXT("it holds the point"), Allocation.PointsIn(ScorchedEarth), 1);
	TestEqual(TEXT("which came off the bank"), Bank, 49.0);

	// MERCHANT GUILD, NOT BUILT, WITH ITS EDGE SHUT: still refused, now by the edge (Coinage at 2), not by the market.
	FCataclysmPassiveAllocation Empty;
	const FString Shut = UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Empty, MerchantGuild, 50.0);
	TestFalse(TEXT("Merchant Guild, with nothing leading to it, is refused"), Shut.IsEmpty());
	TestFalse(FString::Printf(TEXT("by its edge, not by the market (\"%s\")"), *Shut), Shut.Contains(TEXT("a market")));

	// GAMBLE, NOT BUILT, OPENS ARCHITECT OF GREED BEHIND IT at 2 points: the path the owner found shut.
	const FName Gamble(TEXT("basic_0000002h"));
	const FName LessonsOfWar(TEXT("basic_0000002f"));
	const FName ArchitectOfGreed(TEXT("basic_0000002l"));
	FCataclysmPassiveAllocation Path;
	Path.Add(LessonsOfWar, 2);
	TestFalse(TEXT("CONTROL: Gamble waits on a system"), UCataclysmEmpireTree::WaitsOn(Nodes, Gamble).IsEmpty());
	TestFalse(TEXT("CONTROL: with Gamble empty, Architect of Greed is shut"),
			  UCataclysmEmpireTree::EdgesAllow(Nodes, Edges, Path, ArchitectOfGreed));
	double PathBank = 50.0;
	TestTrue(TEXT("a first point goes into Gamble"),
			 UCataclysmEmpireTree::Spend(Nodes, Edges, Path, Gamble, PathBank, Reason));
	TestTrue(TEXT("and a second"), UCataclysmEmpireTree::Spend(Nodes, Edges, Path, Gamble, PathBank, Reason));
	TestTrue(TEXT("**with Gamble at 2, Architect of Greed is open**"),
			 UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Path, ArchitectOfGreed, PathBank).IsEmpty());
	return true;
}

// ---------------------------------------------------------------------------
// The bank
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeBankTest,
	"Cataclysm.EmpireTree.APointCostsOneWholePointFromTheBank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeBankTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	double Bank = 2.5;
	FString Reason;
	TestTrue(TEXT("the first point is bought"),
			 UCataclysmEmpireTree::Spend(Nodes, Edges, Allocation, Pacing, Bank, Reason));
	TestTrue(TEXT("and the second"), UCataclysmEmpireTree::Spend(Nodes, Edges, Allocation, Pacing, Bank, Reason));
	TestFalse(TEXT("and not a third from half a point"),
			  UCataclysmEmpireTree::Spend(Nodes, Edges, Allocation, Pacing, Bank, Reason));
	TestEqual(TEXT("the refusal says why"), Reason,
			  FString(TEXT("No empire upgrade point to spend: a node takes a whole point.")));
	TestEqual(TEXT("the half stays banked"), Bank, 0.5);
	TestEqual(TEXT("Pacing holds two"), Allocation.PointsIn(Pacing), 2);

	// A BANK A HAIR SHORT OF A POINT PAYS FOR IT, as the empire map shows it as 1.0, and is left at nought.
	double Noisy = 1.0 - 1.0e-9;
	TestTrue(TEXT("a bank a billionth short of a point buys one"),
			 UCataclysmEmpireTree::Spend(Nodes, Edges, Allocation, Pacing, Noisy, Reason));
	TestEqual(TEXT("and is left at nought, not below it"), Noisy, 0.0);

	TestEqual(TEXT("0.9 pays for no point"), UCataclysmEmpireTree::WholePointsIn(0.9), 0);
	TestEqual(TEXT("12.5 pays for twelve"), UCataclysmEmpireTree::WholePointsIn(12.5), 12);
	TestEqual(TEXT("a negative bank pays for none"), UCataclysmEmpireTree::WholePointsIn(-3.0), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeFullTest,
	"Cataclysm.EmpireTree.AFullNodeTakesNoMorePoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeFullTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Pacing, 10);
	TestEqual(TEXT("Pacing is full at ten"),
			  UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, Pacing, 5.0),
			  FString(TEXT("Pacing is full at 10 points.")));
	return true;
}

// ---------------------------------------------------------------------------
// Capstones
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeCentreTest,
	"Cataclysm.EmpireTree.ACentreCapstoneOpensAtItsThresholdInTheWholeTree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeCentreTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	// 24 POINTS IN TWO BRANCHES. The whole tree counts, not one branch.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Pacing, 10);
	Allocation.Add(StructuralIntegrity, 10);
	Allocation.Add(EnduringFoundations, 4);

	FString Reason;
	TestFalse(TEXT("an option cannot be chosen at 24"),
			  UCataclysmEmpireTree::ChooseOption(Nodes, Allocation, Foundations, 1, Reason));
	TestEqual(TEXT("and the refusal counts the whole tree"), Reason,
			  FString(TEXT("Foundations of the Empire opens at 25 points spent in the tree. 24 so far.")));
	TestFalse(TEXT("nor is a decision awaited"),
			  UCataclysmEmpireTree::AwaitsAnOptionChoice(Nodes, Allocation, Foundations));

	Allocation.Add(EnduringFoundations, 1);
	TestTrue(TEXT("at 25 a decision is awaited"),
			 UCataclysmEmpireTree::AwaitsAnOptionChoice(Nodes, Allocation, Foundations));
	TestEqual(TEXT("its point waits for the choice"),
			  UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, Foundations, 5.0),
			  FString(TEXT("Choose one of Foundations of the Empire's three options first.")));

	TestTrue(TEXT("The Aegis of Hope is chosen"),
			 UCataclysmEmpireTree::ChooseOption(Nodes, Allocation, Foundations, 1, Reason));
	TestFalse(TEXT("and no decision is awaited after it"),
			  UCataclysmEmpireTree::AwaitsAnOptionChoice(Nodes, Allocation, Foundations));

	double Bank = 1.0;
	TestTrue(TEXT("the capstone's point is spent"),
			 UCataclysmEmpireTree::Spend(Nodes, Edges, Allocation, Foundations, Bank, Reason));
	TestEqual(TEXT("it holds its one point and its choice"), Allocation.PointsIn(Foundations), 1);
	TestEqual(TEXT("option 1"), Allocation.ChosenOptionIn(Foundations), 1);

	// A CHOICE STANDS UNTIL A RESPEC.
	TestFalse(TEXT("another option is refused"),
			  UCataclysmEmpireTree::ChooseOption(Nodes, Allocation, Foundations, 2, Reason));
	TestEqual(TEXT("and the refusal names the choice and the way to free it"), Reason,
			  FString(TEXT("Foundations of the Empire is already committed to The Aegis of Hope. A respec of the "
						   "empire tree frees the choice.")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeOptionWaitsTest,
	"Cataclysm.EmpireTree.AnOptionWhoseSystemIsMissingCannotBeChosen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeOptionWaitsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the table loads"), Nodes))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	FillBranch(Nodes, Allocation, TEXT("Architect"), 200);
	TestEqual(TEXT("200 points are spent"), Allocation.Total(), 200);

	// NO OPTION OF THE GENERATED TABLE WAITS SINCE #47 SLICE F6, so the refusal is shown on a copy in which The Soul
	// Forge waits on crafting as it did (`CataclysmEmpireTreeTestTables::WithAnOptionWaiting`).
	const UDataTable* Waiting = CataclysmEmpireTreeTestTables::WithAnOptionWaiting(
		Nodes, EdictsOfPower, 3, CataclysmEmpireTreeTestTables::CraftingReason());
	TestTrue(TEXT("CONTROL: in the generated table The Soul Forge can be chosen, since #47 slice F6"),
			 UCataclysmEmpireTree::RefusalForChoosingOption(Nodes, Allocation, EdictsOfPower, 3).IsEmpty());
	FString Reason;
	TestFalse(TEXT("The Soul Forge, Edicts of Power's third, cannot be chosen while it waits"),
			  UCataclysmEmpireTree::ChooseOption(Waiting, Allocation, EdictsOfPower, 3, Reason));
	TestEqual(TEXT("and the refusal names crafting"), Reason,
			  FString(TEXT("The Soul Forge cannot be chosen yet: it needs crafting, which the game does not have yet "
						   "(issue #47).")));
	TestTrue(TEXT("The Collector's Decree, its second, can"),
			 UCataclysmEmpireTree::RefusalForChoosingOption(Nodes, Allocation, EdictsOfPower, 2).IsEmpty());

	// IMPERIAL PROWESS WAITED ON A RULING (Q5) UNTIL THE PROJECT OWNER'S OF 2026-11-21, and slice 8 of #2741 builds it:
	// all three options of The Imperial Zenith can be chosen now.
	TestTrue(TEXT("Imperial Prowess can be chosen"),
			 UCataclysmEmpireTree::RefusalForChoosingOption(Nodes, Allocation, ImperialZenith, 1).IsEmpty());
	TestTrue(TEXT("and The Imperial Zenith awaits a decision"),
			 UCataclysmEmpireTree::AwaitsAnOptionChoice(Nodes, Allocation, ImperialZenith));
	TestFalse(TEXT("an option that does not exist is refused"),
			  UCataclysmEmpireTree::ChooseOption(Nodes, Allocation, ImperialZenith, 4, Reason));
	TestFalse(TEXT("an ordinary node offers no choice"),
			  UCataclysmEmpireTree::ChooseOption(Nodes, Allocation, Foundation, 1, Reason));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeBranchCapstoneTest,
	"Cataclysm.EmpireTree.ABranchCapstoneOpensAtTwoHundredInItsOwnBranch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeBranchCapstoneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	if (!TestNotNull(TEXT("the tables load"), Nodes) || !TestNotNull(TEXT("the edges load"), Edges))
	{
		return false;
	}

	// 199 IN THE ARCHITECT BRANCH AND 100 ELSEWHERE: the other branch does not count.
	FCataclysmPassiveAllocation Allocation;
	FillBranch(Nodes, Allocation, TEXT("Architect"), 199);
	FillBranch(Nodes, Allocation, TEXT("Explorer"), 100);
	TestEqual(TEXT("199 in the branch"), UCataclysmEmpireTree::SpentInBranch(Nodes, Allocation, TEXT("Architect")),
			  199);
	TestEqual(TEXT("299 in the tree"), UCataclysmEmpireTree::SpentInTree(Allocation), 299);
	TestEqual(TEXT("The Royal Engineer's Blessing is shut at 199 in its branch"),
			  UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, RoyalEngineersBlessing, 5.0),
			  FString(TEXT("The Royal Engineer's Blessing opens at 200 points spent in the Architect branch. 199 so "
						   "far.")));

	FillBranch(Nodes, Allocation, TEXT("Architect"), 1);
	TestTrue(TEXT("and open at 200, with no option to choose"),
			 UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Allocation, RoyalEngineersBlessing, 5.0)
				 .IsEmpty());
	TestFalse(TEXT("a branch capstone awaits no choice"),
			  UCataclysmEmpireTree::AwaitsAnOptionChoice(Nodes, Allocation, RoyalEngineersBlessing));
	return true;
}

// ---------------------------------------------------------------------------
// Respec
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeRespecTest,
	"Cataclysm.EmpireTree.ARespecReturnsEveryPointAndClearsEveryChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeRespecTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	if (!TestNotNull(TEXT("the table loads"), Nodes))
	{
		return false;
	}

	FCataclysmPassiveAllocation Allocation;
	FillBranch(Nodes, Allocation, TEXT("Explorer"), 30);
	Allocation.Add(Foundations, 1);
	Allocation.SetChosenOption(Foundations, 2);
	double Bank = 0.5;

	FString Reason;
	TestEqual(TEXT("31 points come back"), UCataclysmEmpireTree::Respec(Allocation, Bank, true, Reason), 31);
	TestTrue(TEXT("with no refusal"), Reason.IsEmpty());
	TestEqual(TEXT("onto the half already banked"), Bank, 31.5);
	TestEqual(TEXT("nothing is left in the tree"), Allocation.Nodes.Num(), 0);
	TestEqual(TEXT("and no choice"), Allocation.ChosenOptionIn(Foundations), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeRespecRefusedTest,
	"Cataclysm.EmpireTree.ARespecIsRefusedWithNothingInTheTreeOrNoRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeRespecRefusedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	FCataclysmPassiveAllocation Empty;
	double Bank = 3.0;
	FString Reason;
	TestEqual(TEXT("an empty tree returns nothing"), UCataclysmEmpireTree::Respec(Empty, Bank, true, Reason), 0);
	TestEqual(TEXT("and says why"), Reason,
			  FString(TEXT("Nothing is spent or chosen in the empire upgrade tree, so there is nothing to respec.")));

	FCataclysmPassiveAllocation Spent;
	Spent.Add(Pacing, 4);
	TestEqual(TEXT("with no run, nothing comes back"), UCataclysmEmpireTree::Respec(Spent, Bank, false, Reason), 0);
	TestEqual(TEXT("and says why"), Reason,
			  FString(TEXT("A respec of the empire upgrade tree costs days of a run, and no run is being played.")));
	TestEqual(TEXT("the points stay where they were"), Spent.PointsIn(Pacing), 4);
	TestEqual(TEXT("and the bank as it was"), Bank, 3.0);

	// A CHOICE WITH NO POINT BEHIND IT CAN BE RESPECCED: a choice stands until a respec, so this is how it is undone.
	FCataclysmPassiveAllocation ChosenOnly;
	ChosenOnly.SetChosenOption(Foundations, 3);
	TestTrue(TEXT("a choice alone may be respecced"),
			 UCataclysmEmpireTree::RefusalForRespec(ChosenOnly, true).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeRespecDaysTest,
	"Cataclysm.EmpireTree.ARespecCostsTheModesDeathCostInDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeRespecDaysTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireTreeTestNodes;

	TestEqual(TEXT("Standard"), UCataclysmEmpireTree::RespecDays(0), 5);
	TestEqual(TEXT("Hardcore"), UCataclysmEmpireTree::RespecDays(1), 10);
	TestEqual(TEXT("Heretic"), UCataclysmEmpireTree::RespecDays(2), 15);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
