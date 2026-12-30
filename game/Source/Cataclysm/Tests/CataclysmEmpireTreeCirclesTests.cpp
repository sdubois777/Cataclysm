// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE EMPIRE TREE'S CIRCLES. The owner's yes of 2026-12-30: "You know what, I completely forgot abut the circles on the
 * tree. Great call on that." A node works only while the run's open tier (`UCataclysmEmpireRun::OpenTier`) is at least
 * the tier of the circle it stands in (`FCataclysmEmpireTreeNodeRow::WorksFromTier`). Below it the node SLEEPS: it keeps
 * its points, counts for buying, and does nothing.
 *
 * WHAT IS HERE: the one filter (`UCataclysmEmpireTree::WakingAllocation`) and that the game instance's two readers of
 * an effect read through it; that buying is unchanged; that a line the owner's moves of that day broke loses nothing;
 * and the one free respec. The screen's words are in `CataclysmEmpireTreeScreenTests.cpp`.
 *
 * WRITTEN BEFORE A BUILD. THE TIERS ARE READ FROM THE TABLE ASSET, which is made from `game/Data/EmpireTreeNodes.csv`:
 * against an asset made before the column existed every node reads tier 1 and the first test here says so.
 */
namespace CataclysmEmpireTreeCirclesTest
{
	// The tree file's identifiers, and the circle each stands in.
	const FName StructuralIntegrity(TEXT("basic_0000000w"));	// Architect, circle 1, 10 points
	const FName Foundation(TEXT("basic_0000000v"));			// Architect, circle 1, 10
	const FName FortifiedGates(TEXT("basic_arch_t1d"));			// Architect, circle 1, 8; Masonry Techniques opens at 6
	const FName MasonryTechniques(TEXT("basic_00000010"));		// Architect, circle 2, 15
	const FName ImperialRoads(TEXT("basic_arch_t3d"));			// Architect, circle 3, 10: a day a point off a fallen city's walk
	const FName ArchitecturalInsight(TEXT("basic_expl_t2g"));	// Explorer, circle 1: a floor a point for each 10 Architect points
	const FName AutoLoot(TEXT("keystone_0000002u"));			// Explorer, circle 4
	const FName ToolMaintenance(TEXT("basic_arts_t1e"));		// Artisan, circle 3 since 2026-12-30
	const FName LimitedKnowledge(TEXT("basic_arts_t1g"));		// Artisan, circle 3 since 2026-12-30, <- Tool Maintenance at 2
	const FName Foundations(TEXT("capstone_0000000m"));			// the centre, "as you enter Tier 1"; option 2 takes 5 days off a walk
	const FName Edicts(TEXT("capstone_0000000n"));				// "as you enter Tier 2"
	const FName Vanguard(TEXT("capstone_0000000o"));			// "as you enter Tier 3"
	const FName Zenith(TEXT("capstone_0000000p"));				// "as you enter Tier 4"; option 1 is Imperial Prowess

	/** A world with this project's game instance, a possessed Solo Self-Found player whose tree is its own, and a run. */
	struct FCirclesScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		bool IsUsable() const { return World && Instance && State && Run && Run->Clock; }

		/** The run opens with its tier, as every run the game begins does, and is at this tier. */
		void PlayAtTier(int32 Tier) const
		{
			Run->bOpensWithTheTier = true;
			Run->DifficultyTier = Tier;
		}
	};

	FCirclesScene MakeScene()
	{
		FCirclesScene Out;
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
			FCataclysmCharacterPartition Partition;
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
			// SOLO SELF-FOUND: its empire tree is its own, on its player state, so no account slot is read or written.
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("Circlewalker"), Partition);
		}
		else
		{
			Out.State = nullptr;
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 2741, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		return Out;
	}

	/** A committed fixture's text with one of its lines taken out or put otherwise; false with an error when the line
	 *  is not there to change, since the test would then prove nothing. */
	bool FixtureWithTheLine(FAutomationTestBase& Test, const TCHAR* File, const FString& Key, const TCHAR* Value,
							FString& OutText)
	{
		FString Reason;
		if (!CataclysmSaveFixtures::Read(File, OutText, Reason))
		{
			Test.AddError(Reason);
			return false;
		}
		const FString Held = FString::Printf(TEXT("\t\"%s\": 1,"), *Key);
		if (!OutText.Contains(Held))
		{
			Test.AddError(FString::Printf(TEXT("%s no longer carries the line %s, so this test would prove nothing."), File,
										  *Held));
			return false;
		}
		// THE LINE'S END STAYS, so the file is the same shape with either line ending; an empty line is still JSON.
		OutText = OutText.Replace(*Held, Value != nullptr ? *FString::Printf(TEXT("\t\"%s\": %s,"), *Key, Value) : TEXT(""));
		return true;
	}

	/** The record a save file's text reads as, or null with an error added. */
	template <typename TRecord>
	TRecord* RecordOf(FAutomationTestBase& Test, const FString& Text)
	{
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		TRecord* Read = Cast<TRecord>(
			FCataclysmSaveStorage::FromJson(Text, TRecord::StaticClass(), GetTransientPackage(), Result, Message));
		if (Read == nullptr)
		{
			Test.AddError(FString::Printf(TEXT("the file would not load: %s -- %s"), FCataclysmSaveStorage::Describe(Result),
										  *Message));
		}
		return Read;
	}
}

// ---------------------------------------------------------------------------
// The one filter
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeCirclesTiersTest,
	"Cataclysm.EmpireTreeCircles.ANodeWorksFromTheTierOfItsCircle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The table says which tier each node works from: one node of each circle, the four picks of the centre by their text,
 * and the nodes the owner moved on 2026-12-30. And a node sleeps exactly while the open tier is below its own.
 */
bool FCataclysmEmpireTreeCirclesTiersTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeCirclesTest;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	if (!TestNotNull(TEXT("set-up: the node table"), Nodes))
	{
		return false;
	}
	const TPair<FName, int32> Expected[] = {
		{StructuralIntegrity, 1}, {MasonryTechniques, 2}, {ImperialRoads, 3}, {AutoLoot, 4},
		{Foundations, 1}, {Edicts, 2}, {Vanguard, 3}, {Zenith, 4},
		{ToolMaintenance, 3}, {LimitedKnowledge, 3}};
	for (const TPair<FName, int32>& Each : Expected)
	{
		TestEqual(FString::Printf(TEXT("%s works from tier %d"), *Each.Key.ToString(), Each.Value),
				  UCataclysmEmpireTree::WorksFromTier(Nodes, Each.Key), Each.Value);
		for (int32 Open = 1; Open <= 4; ++Open)
		{
			TestTrue(FString::Printf(TEXT("%s, with tier %d open, sleeps exactly when its tier is above it"),
									 *Each.Key.ToString(), Open),
					 UCataclysmEmpireTree::IsAsleep(Nodes, Each.Key, Open) == (Open < Each.Value));
		}
	}
	TestEqual(TEXT("a node the table does not have is of tier 1"),
			  UCataclysmEmpireTree::WorksFromTier(Nodes, FName(TEXT("no_such_node"))), 1);

	TestEqual(TEXT("a sleeping node's line names its tier and the run's"),
			  UCataclysmEmpireTree::SleepingLine(Nodes, ImperialRoads, 1),
			  FString(TEXT("Works from tier 3. This run is in tier 1.")));
	TestEqual(TEXT("and in a later tier"), UCataclysmEmpireTree::SleepingLine(Nodes, AutoLoot, 3),
			  FString(TEXT("Works from tier 4. This run is in tier 3.")));
	TestTrue(TEXT("CONTROL: a node that works now has no such line"),
			 UCataclysmEmpireTree::SleepingLine(Nodes, ImperialRoads, 3).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeCirclesFilterTest,
	"Cataclysm.EmpireTreeCircles.ASleepingNodeIsTakenOutBeforeAnyEffectIsRead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A tree holding points in circles 1, 2 and 3: with tier 1 open only the first circle's are left, with tier 2 the
 * second's too, with tier 3 all. Imperial Roads' ten days off a fallen city's walk are there only from tier 3.
 * Architectural Insight, which counts the Architect branch's points, counts the waking ones only: 1, 2 and 3 floors.
 * CONTROL: the allocation itself is not changed, so buying still counts every point; at tier 4 the copy is the whole.
 * Prints "FILTER".
 */
bool FCataclysmEmpireTreeCirclesFilterTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeCirclesTest;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Effects = UCataclysmEmpireTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the node table"), Nodes) || !TestNotNull(TEXT("set-up: the effect table"), Effects))
	{
		return false;
	}

	FCataclysmPassiveAllocation Tree;
	Tree.Add(FortifiedGates, 6);		// circle 1
	Tree.Add(Foundation, 10);			// circle 1
	Tree.Add(ArchitecturalInsight, 1);	// circle 1, in the Explorer branch
	Tree.Add(MasonryTechniques, 10);	// circle 2
	Tree.Add(ImperialRoads, 10);		// circle 3

	const int32 AwakeAt[] = {17, 27, 37, 37};	  // Every point of the circles that are open.
	const int32 FloorsAt[] = {1, 2, 3, 3};		  // A floor for each whole 10 Architect points awake: 16, 26, 36, 36.
	const float RoadDaysAt[] = {0.0f, 0.0f, 10.0f, 10.0f};
	TArray<FString> Parts;
	for (int32 Open = 1; Open <= 4; ++Open)
	{
		const FCataclysmPassiveAllocation Waking = UCataclysmEmpireTree::WakingAllocation(Nodes, Effects, Tree, Open);
		const FCataclysmEmpireTreeBonuses Bonuses = UCataclysmEmpireTree::CityBonusesFor(Nodes, Effects, Waking);
		Parts.Add(FString::Printf(TEXT("tier %d: %d awake, %d floors, %.0f road days"), Open, Waking.Total(),
								  Bonuses.FloorsAdded, Bonuses.WalkDaysFewerOnFallenCities));
		const FString Where = FString::Printf(TEXT("with tier %d open: "), Open);
		TestEqual(*(Where + TEXT("the points left are the open circles'")), Waking.Total(), AwakeAt[Open - 1]);
		TestEqual(*(Where + TEXT("which is what the screen's line counts")),
				  UCataclysmEmpireTree::SpentAwake(Nodes, Tree, Open), AwakeAt[Open - 1]);
		TestEqual(*(Where + TEXT("the first circle's points are always there")), Waking.PointsIn(Foundation), 10);
		TestEqual(*(Where + TEXT("the second circle's from tier 2")), Waking.PointsIn(MasonryTechniques),
				  Open >= 2 ? 10 : 0);
		TestEqual(*(Where + TEXT("the third circle's from tier 3")), Waking.PointsIn(ImperialRoads), Open >= 3 ? 10 : 0);
		TestEqual(*(Where + TEXT("Imperial Roads' days")), Bonuses.WalkDaysFewerOnFallenCities, RoadDaysAt[Open - 1],
				  0.001f);
		TestEqual(*(Where + TEXT("Architectural Insight counts the waking Architect points only")), Bonuses.FloorsAdded,
				  FloorsAt[Open - 1]);
	}
	AddInfo(FString::Printf(TEXT("FILTER: %s"), *FString::Join(Parts, TEXT("; "))));

	TestEqual(TEXT("CONTROL: the allocation itself still holds every point, which is what buying counts"), Tree.Total(),
			  37);
	TestEqual(TEXT("CONTROL: and its third circle's points"), Tree.PointsIn(ImperialRoads), 10);
	TestEqual(TEXT("at tier 4 the copy holds every node"),
			  UCataclysmEmpireTree::WakingAllocation(Nodes, Effects, Tree, 4).Nodes.Num(), Tree.Nodes.Num());
	TestEqual(TEXT("and a tier above 4 is read as 4"),
			  UCataclysmEmpireTree::WakingAllocation(Nodes, Effects, Tree, 8).Total(), 37);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeCirclesExtraOptionTest,
	"Cataclysm.EmpireTreeCircles.ImperialProwesssExtraOptionSleepsWithTheMilestoneThatGrantsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Imperial Prowess is an option of the last milestone, which works from tier 4; the extra option it grants sits on an
 * earlier milestone that works sooner. Below tier 4 the extra option is gone with what grants it: the first milestone's
 * second option, taken as the extra one, takes no days off a walk. At tier 4 it takes its 5. CONTROL: the first
 * milestone's own chosen option is there at every tier.
 */
bool FCataclysmEmpireTreeCirclesExtraOptionTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeCirclesTest;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Effects = UCataclysmEmpireTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the node table"), Nodes) || !TestNotNull(TEXT("set-up: the effect table"), Effects))
	{
		return false;
	}

	FCataclysmPassiveAllocation Tree;
	Tree.Add(Foundations, 1);
	Tree.SetChosenOption(Foundations, 1);
	Tree.Add(Zenith, 1);
	Tree.SetChosenOption(Zenith, 1);	 // Imperial Prowess.
	Tree.SetExtraOption(Foundations, 2); // The Delver's 5 days off a walk, as the extra option.

	if (!TestEqual(TEXT("set-up: the whole tree grants one extra option"),
				   UCataclysmEmpireTree::PlayerBonusesFor(Nodes, Effects, Tree).ExtraEarlierMilestoneOptions, 1)
		|| !TestEqual(TEXT("set-up: and the extra option takes its 5 days off a walk"),
					  UCataclysmEmpireTree::CityBonusesFor(Nodes, Effects, Tree).WalkDaysFewer, 5.0f, 0.001f))
	{
		return false;
	}

	for (int32 Open = 1; Open <= 4; ++Open)
	{
		const FCataclysmPassiveAllocation Waking = UCataclysmEmpireTree::WakingAllocation(Nodes, Effects, Tree, Open);
		const FString Where = FString::Printf(TEXT("with tier %d open: "), Open);
		TestEqual(*(Where + TEXT("the extra option is held only from tier 4")), Waking.ExtraOptionIn(Foundations),
				  Open >= 4 ? 2 : 0);
		TestEqual(*(Where + TEXT("and takes its days only from tier 4")),
				  UCataclysmEmpireTree::CityBonusesFor(Nodes, Effects, Waking).WalkDaysFewer, Open >= 4 ? 5.0f : 0.0f,
				  0.001f);
		TestEqual(*(Where + TEXT("CONTROL: the first milestone's own choice is there")),
				  Waking.ChosenOptionIn(Foundations), 1);
	}
	TestEqual(TEXT("CONTROL: the allocation itself still holds the extra option"), Tree.ExtraOptionIn(Foundations), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeCirclesInstanceTest,
	"Cataclysm.EmpireTreeCircles.TheGameReadsTheTreeForTheTierTheRunHasOpenAndBuyingIsUnchanged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Through the game instance, which is where every reader of an effect asks: a run that does not open with its tier (a
 * run saved before 2026-12-30) has the whole tree; a run that does has its tier's circles, 1, 2 and 3; and without a run
 * the tree is read as in tier 1. BUYING IS UNCHANGED: with tier 1 open a point is bought into Masonry Techniques, which
 * sleeps, and it does nothing until tier 2. Prints "TIERS".
 */
bool FCataclysmEmpireTreeCirclesInstanceTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeCirclesTest;

	FCirclesScene Scene = MakeScene();
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}

	FCataclysmPassiveAllocation Tree;
	Tree.Add(FortifiedGates, 6);
	Tree.Add(Foundation, 10);
	Tree.Add(ArchitecturalInsight, 1);
	Tree.Add(MasonryTechniques, 9);
	Tree.Add(ImperialRoads, 10);
	Scene.State->SetOwnEmpireTree(/*Banked*/ 1.0, Tree);

	const auto Floors = [&] { return UCataclysmGameInstance::EmpireTreeBonusesFor(Scene.World).FloorsAdded; };
	const auto RoadDays = [&] { return UCataclysmGameInstance::EmpireTreeBonusesFor(Scene.World).WalkDaysFewerOnFallenCities; };

	// A RUN THAT DOES NOT OPEN WITH ITS TIER: everything, at tier 1. 35 Architect points are 3 floors.
	TestEqual(TEXT("set-up: the scene's run is at tier 1"), Scene.Run->DifficultyTier, 1);
	TestEqual(TEXT("a run saved before the rule has tier 4 open"), UCataclysmGameInstance::OpenTierFor(Scene.World), 4);
	TestEqual(TEXT("and the whole tree: 3 floors"), Floors(), 3);
	TestEqual(TEXT("and Imperial Roads' 10 days"), RoadDays(), 10.0f, 0.001f);

	// A RUN THAT OPENS WITH ITS TIER.
	Scene.PlayAtTier(1);
	const int32 FloorsAtOne = Floors();
	const float RoadsAtOne = RoadDays();
	TestEqual(TEXT("at tier 1 the first circle: 16 Architect points, 1 floor"), FloorsAtOne, 1);
	TestEqual(TEXT("and no day from Imperial Roads"), RoadsAtOne, 0.0f, 0.001f);

	// BUYING IS UNCHANGED: Masonry Techniques sleeps, opens at Fortified Gates' 6, and takes the bank's one point.
	const FString Refusal = UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint(Scene.World, MasonryTechniques);
	FString Reason;
	const bool bBought = UCataclysmGameInstance::BuyEmpireTreePoint(Scene.World, MasonryTechniques, Reason);
	TestTrue(TEXT("a sleeping node is not refused for sleeping"), Refusal.IsEmpty());
	TestTrue(TEXT("**and a point is bought into it**"), bBought);
	TestEqual(TEXT("which it holds"), Scene.State->GetOwnEmpireTree().PointsIn(MasonryTechniques), 10);
	TestTrue(TEXT("paid from the bank"), Scene.State->GetOwnEmpireUpgradePoints() == 0.0);
	TestEqual(TEXT("**and it does nothing while it sleeps: still 1 floor**"), Floors(), 1);

	Scene.PlayAtTier(2);
	const int32 FloorsAtTwo = Floors();
	TestEqual(TEXT("at tier 2 the second circle wakes: 26 Architect points, 2 floors"), FloorsAtTwo, 2);
	TestEqual(TEXT("and Imperial Roads still sleeps"), RoadDays(), 0.0f, 0.001f);

	Scene.PlayAtTier(3);
	TestEqual(TEXT("at tier 3 the third: 36 points, 3 floors"), Floors(), 3);
	TestEqual(TEXT("and Imperial Roads' 10 days"), RoadDays(), 10.0f, 0.001f);

	Scene.PlayAtTier(8);
	TestEqual(TEXT("a tier above 4 has tier 4 open"), UCataclysmGameInstance::OpenTierFor(Scene.World), 4);

	// WITHOUT A RUN: AS TIER 1.
	Scene.Instance->EmpireRun = nullptr;
	TestEqual(TEXT("without a run tier 1 is open"), UCataclysmGameInstance::OpenTierFor(Scene.World), 1);
	TestEqual(TEXT("and the tree is read as in tier 1: 1 floor"), Floors(), 1);

	AddInfo(FString::Printf(TEXT("TIERS: tier 1 gives %d floor(s) and %.0f road day(s); bought asleep %s (%s); tier 2 gives "
								 "%d floor(s)"),
							FloorsAtOne, RoadsAtOne, bBought ? TEXT("yes") : TEXT("no"), *Reason, FloorsAtTwo));
	return true;
}

// ---------------------------------------------------------------------------
// A line the moves of 2026-12-30 broke
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeCirclesBrokenLineTest,
	"Cataclysm.EmpireTreeCircles.PointsBehindALineTheMovesBrokeAreKeptAndStillWork",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Limited Knowledge was a starting node's neighbour until 2026-12-30 and now hangs on Tool Maintenance at 2, in the third
 * circle. An account that holds 5 points in it and none in Tool Maintenance has a line that is no longer open. WHAT A
 * LOAD DOES TO A TREE is `ReturnPointsOfRetiredNodes` and nothing else, and it returns the points of nodes the table no
 * longer has: Limited Knowledge kept its row name, so nothing is returned, the points stay, and they still work.
 * CONTROL: the line really is shut for this tree, since a sixth point is refused; and a node the table does not have is
 * returned, so the call did run.
 */
bool FCataclysmEmpireTreeCirclesBrokenLineTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeCirclesTest;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	const UDataTable* Effects = UCataclysmEmpireTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the node table"), Nodes) || !TestNotNull(TEXT("set-up: the edge table"), Edges)
		|| !TestNotNull(TEXT("set-up: the effect table"), Effects))
	{
		return false;
	}

	FCataclysmPassiveAllocation Tree;
	Tree.Add(LimitedKnowledge, 5);
	Tree.Add(FName(TEXT("basic_0000002m")), 3); // Overclock, retired on 2026-12-06: the control.
	double Bank = 2.0;

	const FString Shut = UCataclysmEmpireTree::RefusalForSpending(Nodes, Edges, Tree, LimitedKnowledge, Bank);
	const int32 Returned = UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(Nodes, Tree, Bank);
	const float Kept = UCataclysmEmpireTree::PlayerBonusesFor(Nodes, Effects, Tree).LowLevelCraftResidueFactor;

	AddInfo(FString::Printf(TEXT("BROKEN LINE: a sixth point \"%s\"; %d point(s) returned, %g banked; Limited Knowledge "
								 "holds %d and keeps %.4f of the residue"),
							*Shut, Returned, Bank, Tree.PointsIn(LimitedKnowledge), Kept));
	TestTrue(TEXT("CONTROL: the line is shut for this tree: a sixth point is refused for it"),
			 Shut.Contains(TEXT("is shut")));
	TestEqual(TEXT("CONTROL: the load's call ran: the retired node's 3 points came back"), Returned, 3);
	TestTrue(TEXT("into the bank, 2 to 5"), Bank == 5.0);
	TestEqual(TEXT("**Limited Knowledge keeps its 5 points**"), Tree.PointsIn(LimitedKnowledge), 5);
	TestEqual(TEXT("**and they still work: 0.975 to the fifth of the residue**"), Kept,
			  FMath::Pow(0.975f, 5.0f), 0.0001f);
	return true;
}

// ---------------------------------------------------------------------------
// The one free respec
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeFreeRespecFilesTest,
	"Cataclysm.EmpireTreeCircles.AnAccountOrCharacterSavedBeforeTheCirclesHasOneFreeRespec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An account file and a character file without the free-respec line, the shape every file had before 2026-12-30, still
 * load and read one free respec. CONTROL: the same files saying 0 read 0, so the 1 is the missing line's and not a
 * value the reader always gives. Neither record's version moved. A new character's player state has none.
 */
bool FCataclysmEmpireTreeFreeRespecFilesTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeCirclesTest;

	TestEqual(TEXT("the account record's version did not move"), UCataclysmAccountSave::SchemaVersionNow, 8);
	TestEqual(TEXT("nor the character record's"), UCataclysmCharacterSave::SchemaVersionNow, 19);

	FString Older;
	FString Used;
	if (!FixtureWithTheLine(*this, TEXT("Account_v8.json"), TEXT("FreeEmpireTreeRespecs"), nullptr, Older)
		|| !FixtureWithTheLine(*this, TEXT("Account_v8.json"), TEXT("FreeEmpireTreeRespecs"), TEXT("0"), Used))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: the older account file really is missing the line"),
			  Older.Contains(TEXT("FreeEmpireTreeRespecs")));
	const UCataclysmAccountSave* OlderAccount = RecordOf<UCataclysmAccountSave>(*this, Older);
	const UCataclysmAccountSave* UsedAccount = RecordOf<UCataclysmAccountSave>(*this, Used);
	if (OlderAccount == nullptr || UsedAccount == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("**an account saved before the circles has one free respec**"), OlderAccount->FreeEmpireTreeRespecs, 1);
	TestTrue(TEXT("CONTROL: nothing else was lost with the line: its bank still reads"),
			 OlderAccount->EmpireUpgradePoints == 37.625);
	TestEqual(TEXT("CONTROL: an account that says 0 has none"), UsedAccount->FreeEmpireTreeRespecs, 0);

	if (!FixtureWithTheLine(*this, TEXT("Character_v19.json"), TEXT("PrivateFreeEmpireTreeRespecs"), nullptr, Older)
		|| !FixtureWithTheLine(*this, TEXT("Character_v19.json"), TEXT("PrivateFreeEmpireTreeRespecs"), TEXT("0"), Used))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: the older character file really is missing the line"),
			  Older.Contains(TEXT("PrivateFreeEmpireTreeRespecs")));
	const UCataclysmCharacterSave* OlderCharacter = RecordOf<UCataclysmCharacterSave>(*this, Older);
	const UCataclysmCharacterSave* UsedCharacter = RecordOf<UCataclysmCharacterSave>(*this, Used);
	if (OlderCharacter == nullptr || UsedCharacter == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("**a character saved before the circles has one free respec of its own tree**"),
			  OlderCharacter->PrivateFreeEmpireTreeRespecs, 1);
	TestTrue(TEXT("CONTROL: its own bank still reads"), OlderCharacter->PrivateEmpireUpgradePoints == 12.75);
	TestEqual(TEXT("CONTROL: a character that says 0 has none"), UsedCharacter->PrivateFreeEmpireTreeRespecs, 0);

	TestEqual(TEXT("**a new character's player state has none**"),
			  GetDefault<ACataclysmPlayerState>()->GetOwnFreeEmpireTreeRespecs(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeFreeRespecTest,
	"Cataclysm.EmpireTreeCircles.TheFreeRespecCostsNoDaysAndIsUsedFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With one free respec, a respec returns the points, passes no day and uses the free one; the next respec costs the
 * mode's days. A free respec needs no run, since it takes no days from one; without a free one and without a run a
 * respec is refused, as before. CONTROL: the scene's character, a new one, begins with none. Prints "FREE".
 */
bool FCataclysmEmpireTreeFreeRespecTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeCirclesTest;

	FCirclesScene Scene = MakeScene();
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: a new character has no free respec"), Scene.State->GetOwnFreeEmpireTreeRespecs(), 0);

	FCataclysmHeldEmpireTree Held;
	if (!TestTrue(TEXT("set-up: the character holds its own tree"),
				  UCataclysmGameInstance::EmpireTreeHeldBy(Scene.World, Held))
		|| !TestNotNull(TEXT("set-up: with its free respecs beside it"), Held.FreeRespecs))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: and its next respec is not free"), Held.HasAFreeRespec());

	FCataclysmPassiveAllocation Spent;
	Spent.Add(StructuralIntegrity, 3);
	const int32 ModeDays = UCataclysmEmpireTree::RespecDays(/*LethalityRung*/ 0);

	// ONE FREE RESPEC, as a character saved before 2026-12-30 loads with.
	Scene.State->SetOwnEmpireTree(/*Banked*/ 0.0, Spent);
	Scene.State->SetOwnFreeEmpireTreeRespecs(1);
	const int32 DayBefore = Scene.Run->Day();
	int32 Returned = 0;
	int32 Days = -1;
	FString Reason;
	const bool bFree = UCataclysmGameInstance::RespecEmpireTree(Scene.World, Returned, Days, Reason);
	const int32 DayAfterFree = Scene.Run->Day();
	const int32 LeftAfterFree = Scene.State->GetOwnFreeEmpireTreeRespecs();
	TestTrue(TEXT("the free respec is done"), bFree);
	TestEqual(TEXT("the 3 points are returned"), Returned, 3);
	TestTrue(TEXT("into the bank"), Scene.State->GetOwnEmpireUpgradePoints() == 3.0);
	TestEqual(TEXT("the tree holds nothing"), Scene.State->GetOwnEmpireTree().Nodes.Num(), 0);
	TestEqual(TEXT("**it costs no days**"), Days, 0);
	TestEqual(TEXT("**and the run passed none**"), DayAfterFree, DayBefore);
	TestEqual(TEXT("**the free one is used**"), LeftAfterFree, 0);

	// THE NEXT ONE IS PAID.
	Scene.State->SetOwnEmpireTree(/*Banked*/ 0.0, Spent);
	const bool bPaid = UCataclysmGameInstance::RespecEmpireTree(Scene.World, Returned, Days, Reason);
	TestTrue(TEXT("the next respec is done"), bPaid);
	TestEqual(TEXT("and costs the mode's days"), Days, ModeDays);
	TestEqual(TEXT("which the run passed"), Scene.Run->Day(), DayBefore + ModeDays);
	TestEqual(TEXT("and no free respec is owed for it"), Scene.State->GetOwnFreeEmpireTreeRespecs(), 0);

	// WITHOUT A RUN: a free respec is done, and a paid one is refused as before.
	Scene.Instance->EmpireRun = nullptr;
	Scene.State->SetOwnEmpireTree(/*Banked*/ 0.0, Spent);
	Scene.State->SetOwnFreeEmpireTreeRespecs(1);
	const bool bFreeWithoutARun = UCataclysmGameInstance::RespecEmpireTree(Scene.World, Returned, Days, Reason);
	TestTrue(TEXT("without a run the free respec is done"), bFreeWithoutARun);
	TestEqual(TEXT("for no days"), Days, 0);
	TestEqual(TEXT("and is used"), Scene.State->GetOwnFreeEmpireTreeRespecs(), 0);

	Scene.State->SetOwnEmpireTree(/*Banked*/ 0.0, Spent);
	FString Runless;
	const bool bPaidWithoutARun = UCataclysmGameInstance::RespecEmpireTree(Scene.World, Returned, Days, Runless);
	TestFalse(TEXT("CONTROL: without a run and without a free one a respec is refused"), bPaidWithoutARun);
	TestEqual(TEXT("in the words it was refused in before"), Runless,
			  FString(TEXT("A respec of the empire upgrade tree costs days of a run, and no run is being played.")));
	TestEqual(TEXT("and the points stay spent"), Scene.State->GetOwnEmpireTree().PointsIn(StructuralIntegrity), 3);

	AddInfo(FString::Printf(TEXT("FREE: free %s, day %d to %d, %d left; paid %s for %d day(s); without a run free %s, paid "
								 "%s (\"%s\")"),
							bFree ? TEXT("done") : TEXT("refused"), DayBefore, DayAfterFree, LeftAfterFree,
							bPaid ? TEXT("done") : TEXT("refused"), ModeDays,
							bFreeWithoutARun ? TEXT("done") : TEXT("refused"),
							bPaidWithoutARun ? TEXT("done") : TEXT("refused"), *Runless));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
