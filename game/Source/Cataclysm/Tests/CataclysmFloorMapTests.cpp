// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmFloorMapShots.h"
#include "Misc/StringOutputDevice.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestRun.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"
#include "Interface/CataclysmFloorMap.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the map Tab shows. Issue #2805, from the owner's playtest of 2026-11-21: "Tab brings up a map overlay so
 * you can make sure you aren't running in circles".
 *
 * WHAT NO TEST HERE CAN SEE: the map on the screen. `AHUD::DrawHUD` does not run under -nullrhi (issue #650), so these
 * hold the statics `ACataclysmHUD::DrawFloorMap` draws from, and the seen-cell record on the floor.
 */

namespace CataclysmFloorMapTest
{
	using Map = UCataclysmFloorMap;

	/** A floor of this size, every cell walkable. */
	static FCataclysmFloorPlan OpenRoom(int32 Width, int32 Height)
	{
		FCataclysmFloorPlan Plan;
		Plan.Reset(Width, Height);
		for (int32 Y = 0; Y < Height; ++Y)
		{
			for (int32 X = 0; X < Width; ++X)
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
		// AN ENTRANCE AND AN EXIT ON THE FLOOR, in opposite corners, because a plan without them is not built
		// (`FCataclysmFloorPlan::IsBuilt`) and `ACataclysmDungeonFloor::Build` refuses it. Window E's first run.
		Plan.Entrance = FIntPoint(0, 0);
		Plan.Exit = FIntPoint(Width - 1, Height - 1);
		return Plan;
	}

	static int32 CountSeen(const FCataclysmFloorPlan& Plan, const TBitArray<>& Seen)
	{
		int32 Count = 0;
		for (int32 Y = 0; Y < Plan.Height; ++Y)
		{
			for (int32 X = 0; X < Plan.Width; ++X)
			{
				Count += Map::IsSeen(Plan, Seen, FIntPoint(X, Y)) ? 1 : 0;
			}
		}
		return Count;
	}

	/** Two points agree, axis by axis. The automation base has no overload for a 2D vector. */
	static void ExpectPoint(FAutomationTestBase& Test, const FString& What, const FVector2D& Actual,
							const FVector2D& Expected, double Tolerance = 0.001)
	{
		Test.TestEqual(What + TEXT(", across"), Actual.X, Expected.X, Tolerance);
		Test.TestEqual(What + TEXT(", down"), Actual.Y, Expected.Y, Tolerance);
	}

	/** The 1080p layout every placement test reads. */
	static FCataclysmFloorMapLayout At1080()
	{
		return Map::LayoutFor(FVector2D(1920.0, 1080.0));
	}
}

// --------------------------------------------------------------------------
// What has been seen
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapRevealsWithinThreeCellsNotThroughWalls,
	"Cataclysm.FloorMap.TheCellsWithinThreeAreSeenAndAWallHidesWhatIsBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapRevealsWithinThreeCellsNotThroughWalls::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	TestEqual(TEXT("the reveal reaches three cells"), Map::RevealRadiusCells, 3);

	// THE CONTROL: an open room. From its middle, everything within three cells is seen and nothing further.
	FCataclysmFloorPlan Open = OpenRoom(11, 11);
	TBitArray<> Seen;
	const FIntPoint Middle(5, 5);
	const int32 Revealed = Map::RevealAround(Open, Seen, Middle, Map::RevealRadiusCells);
	TestTrue(TEXT("three cells up is seen"), Map::IsSeen(Open, Seen, FIntPoint(8, 5)));
	TestTrue(TEXT("three cells right is seen"), Map::IsSeen(Open, Seen, FIntPoint(5, 8)));
	TestTrue(TEXT("two by two diagonally, 2.83 cells, is seen"), Map::IsSeen(Open, Seen, FIntPoint(7, 7)));
	TestFalse(TEXT("four cells up is not"), Map::IsSeen(Open, Seen, FIntPoint(9, 5)));
	TestFalse(TEXT("three by three diagonally, 4.24 cells, is not"), Map::IsSeen(Open, Seen, FIntPoint(8, 8)));
	TestEqual(TEXT("the count returned is the cells now seen"), Revealed, CountSeen(Open, Seen));

	// A WALL ACROSS THE LINE: the same room with cell (7, 5) solid. The wall itself is seen; (8, 5) behind it is not.
	FCataclysmFloorPlan Walled = OpenRoom(11, 11);
	Walled.Fill(FIntPoint(7, 5));
	TBitArray<> SeenWalled;
	Map::RevealAround(Walled, SeenWalled, Middle, Map::RevealRadiusCells);
	TestTrue(TEXT("the wall's own cell is seen"), Map::IsSeen(Walled, SeenWalled, FIntPoint(7, 5)));
	TestFalse(TEXT("**the cell behind the wall is not**"), Map::IsSeen(Walled, SeenWalled, FIntPoint(8, 5)));
	TestTrue(TEXT("and it was, in the room without the wall"), Map::IsSeen(Open, Seen, FIntPoint(8, 5)));
	// (7, 4), 2.24 cells away, whose line passes (6, 4) and not the wall. Not (8, 4): that is 3.16 cells away, beyond
	// the reveal, and unseen with or without the wall (window E's first run).
	TestTrue(TEXT("a line that misses the wall still sees"), Map::IsSeen(Walled, SeenWalled, FIntPoint(7, 4)));
	TestTrue(TEXT("as it does without the wall"), Map::IsSeen(Open, Seen, FIntPoint(7, 4)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapRevealsOnlyFromTheFloor,
	"Cataclysm.FloorMap.NothingIsSeenFromOffTheFloorAndOnlyNewCellsAreCounted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapRevealsOnlyFromTheFloor::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	FCataclysmFloorPlan Room = OpenRoom(9, 9);
	TBitArray<> Seen;
	TestEqual(TEXT("from off the grid, nothing"), Map::RevealAround(Room, Seen, FIntPoint(-5, 2), 3), 0);
	Room.Fill(FIntPoint(4, 4));
	TestEqual(TEXT("from a solid cell, nothing"), Map::RevealAround(Room, Seen, FIntPoint(4, 4), 3), 0);
	TestEqual(TEXT("so nothing is seen"), CountSeen(Room, Seen), 0);

	const int32 First = Map::RevealAround(Room, Seen, FIntPoint(2, 2), 3);
	TestTrue(TEXT("from a walkable cell, something"), First > 0);
	TestEqual(TEXT("**the same place again sees nothing new**"), Map::RevealAround(Room, Seen, FIntPoint(2, 2), 3), 0);
	TestTrue(TEXT("a step away sees some more"), Map::RevealAround(Room, Seen, FIntPoint(2, 5), 3) > 0);
	TestFalse(TEXT("and a cell off the grid is never seen"), Map::IsSeen(Room, Seen, FIntPoint(9, 9)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapRunsCoverTheSeenFloor,
	"Cataclysm.FloorMap.TheRunsCoverExactlyTheSeenWalkableCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapRunsCoverTheSeenFloor::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	// A ROOM WITH A PILLAR, seen from one side: the runs must skip the pillar and everything unseen.
	FCataclysmFloorPlan Room = OpenRoom(9, 9);
	Room.Fill(FIntPoint(4, 4));
	TBitArray<> Seen;
	Map::RevealAround(Room, Seen, FIntPoint(4, 2), 3);

	int32 Covered = 0;
	for (const FCataclysmFloorMapRun& Run : Map::RunsOf(Room, Seen))
	{
		TestTrue(TEXT("a run runs forwards"), Run.FirstY <= Run.LastY);
		for (int32 Y = Run.FirstY; Y <= Run.LastY; ++Y)
		{
			const FIntPoint Cell(Run.X, Y);
			if (!Room.IsFloor(Cell) || !Map::IsSeen(Room, Seen, Cell))
			{
				AddError(FString::Printf(TEXT("a run covers (%d, %d), which is unseen or not walkable"), Cell.X, Y));
			}
			++Covered;
		}
	}
	int32 SeenFloor = 0;
	for (int32 Y = 0; Y < Room.Height; ++Y)
	{
		for (int32 X = 0; X < Room.Width; ++X)
		{
			SeenFloor += (Room.IsFloor(FIntPoint(X, Y)) && Map::IsSeen(Room, Seen, FIntPoint(X, Y))) ? 1 : 0;
		}
	}
	TestTrue(TEXT("something was seen"), SeenFloor > 0);
	TestEqual(TEXT("**the runs cover every seen walkable cell once**"), Covered, SeenFloor);
	TestEqual(TEXT("and nothing seen gives no runs"), Map::RunsOf(Room, TBitArray<>()).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapANewFloorStartsUnseen,
	"Cataclysm.FloorMap.ANewFloorStartsWithNothingSeen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapANewFloorStartsUnseen::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmDungeonFloor* Floor = World->SpawnActor<ACataclysmDungeonFloor>();
	if (!TestNotNull(TEXT("a floor"), Floor) || !TestTrue(TEXT("built"), Floor->Build(OpenRoom(9, 9))))
	{
		return false;
	}
	const int32 FirstBuild = Floor->BuildGeneration();
	TestEqual(TEXT("a built floor has nothing seen"), CountSeen(Floor->GetPlan(), Floor->SeenCells()), 0);

	const int32 ChangesBefore = Floor->SeenChangeCount();
	TestTrue(TEXT("standing on it sees something"), Floor->RevealAround(FIntPoint(4, 4)) > 0);
	TestTrue(TEXT("and that counts as a change"), Floor->SeenChangeCount() > ChangesBefore);
	const int32 ChangesAfter = Floor->SeenChangeCount();
	Floor->RevealAround(FIntPoint(4, 4));
	TestEqual(TEXT("standing there again changes nothing"), Floor->SeenChangeCount(), ChangesAfter);

	// THE NEXT FLOOR: the same actor rebuilt, as going down the stairs does.
	TestTrue(TEXT("built again"), Floor->Build(OpenRoom(12, 10)));
	TestTrue(TEXT("a new build is a new generation"), Floor->BuildGeneration() > FirstBuild);
	TestEqual(TEXT("**the new floor has nothing seen**"), CountSeen(Floor->GetPlan(), Floor->SeenCells()), 0);
	TestEqual(TEXT("and its record is its own size"), Floor->SeenCells().Num(), 12 * 10);
	return true;
}

// --------------------------------------------------------------------------
// Where it is drawn
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapLayoutIsTheJudgedSize,
	"Cataclysm.FloorMap.TheMapIsSeventyPercentOfTheShorterSideAtTwentyFourPixelsACell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapLayoutIsTheJudgedSize::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	const FCataclysmFloorMapLayout Hd = Map::LayoutFor(FVector2D(1920.0, 1080.0));
	ExpectPoint(*this, TEXT("centred"), Hd.Centre, FVector2D(960.0, 540.0));
	TestEqual(TEXT("a 756 pixel square at 1080"), Hd.HalfSide * 2.0f, 756.0f, 0.01f);
	TestEqual(TEXT("24 pixels a cell at 1080"), Hd.PxPerCell, 24.0f, 0.001f);
	TestTrue(TEXT("**more detail than fitting a 48 cell floor, about 16 a cell**"),
		Hd.PxPerCell > Hd.HalfSide * 2.0f / 48.0f);

	const FCataclysmFloorMapLayout Uhd = Map::LayoutFor(FVector2D(3840.0, 2160.0));
	TestEqual(TEXT("it scales with the screen's height"), Uhd.PxPerCell, 48.0f, 0.001f);
	const FCataclysmFloorMapLayout Tall = Map::LayoutFor(FVector2D(1080.0, 1920.0));
	TestEqual(TEXT("and the square is of the shorter side"), Tall.HalfSide * 2.0f, 756.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapPlayerIsAtTheCentre,
	"Cataclysm.FloorMap.ThePlayerIsAtTheCentreWithPlusXUpAndPlusYRight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapPlayerIsAtTheCentre::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	const FCataclysmFloorMapLayout Layout = At1080();
	const FVector2D Player(10.4, 20.7);
	ExpectPoint(*this, TEXT("**the player's own position is the centre**"), Map::ScreenOf(Player, Player, Layout),
		Layout.Centre);
	const FVector2D Ahead = Map::ScreenOf(Player + FVector2D(1.0, 0.0), Player, Layout);
	ExpectPoint(*this, TEXT("one cell along world +X is one cell up"), Ahead, Layout.Centre - FVector2D(0.0, 24.0));
	const FVector2D Right = Map::ScreenOf(Player + FVector2D(0.0, 1.0), Player, Layout);
	ExpectPoint(*this, TEXT("one cell along world +Y is one cell right"), Right, Layout.Centre + FVector2D(24.0, 0.0));

	// THE PLAYER'S MARKER POINTS THE WAY THEY FACE: facing world +X, the tip is above the centre.
	FVector2D Corners[3];
	Map::FacingTriangle(Layout.Centre, 0.0f, 12.0f, Corners);
	TestTrue(TEXT("facing +X, the tip is above"), Corners[0].Y < Layout.Centre.Y);
	TestEqual(TEXT("and straight above"), Corners[0].X, Layout.Centre.X, 0.001);
	Map::FacingTriangle(Layout.Centre, 90.0f, 12.0f, Corners);
	TestTrue(TEXT("facing +Y, the tip is to the right"), Corners[0].X > Layout.Centre.X);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapClipsToTheSquare,
	"Cataclysm.FloorMap.ACellBeyondTheMapsEdgeIsClippedAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapClipsToTheSquare::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	const FCataclysmFloorMapLayout Layout = At1080();
	const FVector2D Player(10.0, 10.0);

	// THE CONTROL: the player's own cell is inside, and is not changed.
	FBox2D Own = Map::BoxOf(FCataclysmFloorMapRun{10, 10, 10}, Player, Layout);
	const FBox2D OwnBefore = Own;
	TestTrue(TEXT("the player's cell is drawn"), Map::ClipToArea(Own, Layout));
	ExpectPoint(*this, TEXT("as it was"), Own.Min, OwnBefore.Min);
	TestEqual(TEXT("its whole width, one cell"), Own.Max.X - Own.Min.X, 24.0, 0.001);

	// 20 CELLS AHEAD IS 480 PIXELS UP, past the 378 pixel half side: nothing to draw.
	FBox2D Far = Map::BoxOf(FCataclysmFloorMapRun{30, 10, 10}, Player, Layout);
	TestFalse(TEXT("**a cell beyond the edge is clipped away**"), Map::ClipToArea(Far, Layout));

	// A RUN ACROSS BOTH EDGES is cut at each: 25 cells, 600 pixels, either side of a player at its middle, past the 378
	// pixel half side. (Window E's first run had the player 10 cells from the run's start, inside the square.)
	const FVector2D Middle(10.0, 25.0);
	FBox2D Across = Map::BoxOf(FCataclysmFloorMapRun{10, 0, 50}, Middle, Layout);
	TestTrue(TEXT("a run across the edge is drawn"), Map::ClipToArea(Across, Layout));
	TestEqual(TEXT("up to the right edge"), Across.Max.X, Layout.Area().Max.X, 0.001);
	TestEqual(TEXT("and from the left edge"), Across.Min.X, Layout.Area().Min.X, 0.001);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapExitMarkerOnTheEdge,
	"Cataclysm.FloorMap.TheStairsBeyondTheEdgeAreMarkedOnTheEdgeInTheirDirection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapExitMarkerOnTheEdge::RunTest(const FString&)
{
	using namespace CataclysmFloorMapTest;

	const FCataclysmFloorMapLayout Layout = At1080();
	const FBox2D Area = Layout.Area();
	const FVector2D Player(20.0, 20.0);
	bool bOnTheEdge = true;

	// THE CONTROL: stairs two cells ahead are drawn where they are.
	const FVector2D Near = Map::MarkerAt(Player + FVector2D(2.0, 0.0), Player, Layout, bOnTheEdge);
	TestFalse(TEXT("stairs inside the map are not moved"), bOnTheEdge);
	ExpectPoint(*this, TEXT("they are where they are"), Near, Map::ScreenOf(Player + FVector2D(2.0, 0.0), Player, Layout));

	struct FCase
	{
		const TCHAR* What;
		FVector2D Offset;
		FVector2D Expected;
	};
	const FCase Cases[] = {
		{TEXT("far ahead (+X): the top edge, straight above"), FVector2D(40.0, 0.0),
			FVector2D(Layout.Centre.X, Area.Min.Y)},
		{TEXT("far behind (-X): the bottom edge"), FVector2D(-40.0, 0.0), FVector2D(Layout.Centre.X, Area.Max.Y)},
		{TEXT("far to +Y: the right edge"), FVector2D(0.0, 40.0), FVector2D(Area.Max.X, Layout.Centre.Y)},
		{TEXT("far to -Y: the left edge"), FVector2D(0.0, -40.0), FVector2D(Area.Min.X, Layout.Centre.Y)},
		{TEXT("far along both: the top right corner"), FVector2D(40.0, 40.0), FVector2D(Area.Max.X, Area.Min.Y)},
	};
	for (const FCase& Case : Cases)
	{
		const FVector2D At = Map::MarkerAt(Player + Case.Offset, Player, Layout, bOnTheEdge);
		TestTrue(FString::Printf(TEXT("%s, and it is pulled in"), Case.What), bOnTheEdge);
		ExpectPoint(*this, FString::Printf(TEXT("**%s**"), Case.What), At, Case.Expected, 0.01);
	}

	// IN ITS DIRECTION, not only on the edge: a point 40 ahead and 10 right meets the top edge a quarter of the way.
	const FVector2D Slanted = Map::MarkerAt(Player + FVector2D(40.0, 10.0), Player, Layout, bOnTheEdge);
	TestEqual(TEXT("a slanted direction meets the top edge"), Slanted.Y, Area.Min.Y, 0.01);
	TestEqual(TEXT("a quarter of the half side to the right"), Slanted.X, Layout.Centre.X + Layout.HalfSide * 0.25,
		0.01);
	return true;
}

// --------------------------------------------------------------------------
// When it is drawn, and what it costs
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapWhenDrawn,
	"Cataclysm.FloorMap.ItIsDrawnWhenShownOnAFloorAndNotUnderAFullScreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapWhenDrawn::RunTest(const FString&)
{
	using Map = UCataclysmFloorMap;
	TestTrue(TEXT("shown, on a floor, nothing open: drawn"), Map::ShouldDraw(true, true, false));
	TestFalse(TEXT("not shown: not drawn"), Map::ShouldDraw(false, true, false));
	TestFalse(TEXT("no floor: not drawn"), Map::ShouldDraw(true, false, false));
	TestFalse(TEXT("**a full screen open: not drawn**"), Map::ShouldDraw(true, true, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapRunCountOnGeneratedFloors,
	"Cataclysm.FloorMap.TheRunsOnAWhollySeenFloorAreMeasuredForEveryLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapRunCountOnGeneratedFloors::RunTest(const FString&)
{
	using Map = UCataclysmFloorMap;

	// THE COST PER FRAME IS ONE RECTANGLE A RUN, so the most runs a floor can have is its worst case: every cell seen.
	// MEASURED, NOT ESTIMATED: twenty seeds of each layout. The bound asserted is the arithmetic one -- a run every
	// other cell, half a 48 by 48 floor -- and the measured figure is what the window reports.
	int32 Most = 0;
	for (uint8 Index = 0; Index < static_cast<uint8>(ECataclysmFloorLayout::Count); ++Index)
	{
		const ECataclysmFloorLayout Layout = static_cast<ECataclysmFloorLayout>(Index);
		int32 MostForLayout = 0;
		for (int32 Seed = 1; Seed <= 20; ++Seed)
		{
			FCataclysmFloorRequest Request;
			Request.DungeonSeed = Seed;
			Request.FloorNumber = 1;
			Request.Layout = Layout;
			const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
			TBitArray<> All(true, Plan.Width * Plan.Height);
			MostForLayout = FMath::Max(MostForLayout, Map::RunsOf(Plan, All).Num());
		}
		AddInfo(FString::Printf(TEXT("layout %d: at most %d runs on a wholly seen floor, over 20 seeds"),
			static_cast<int32>(Index), MostForLayout));
		Most = FMath::Max(Most, MostForLayout);
	}
	TestTrue(TEXT("a run was measured"), Most > 0);
	TestTrue(FString::Printf(TEXT("**at most %d rectangles a frame, under half a 48 by 48 floor**"), Most),
		Most <= 48 * 48 / 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapSlateAndTab,
	"Cataclysm.FloorMap.WhatSlateDoesWithTabIsRecorded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapSlateAndTab::RunTest(const FString&)
{
	// WHAT THIS CAN AND CANNOT SAY. Slate's navigation turns Tab into "next" focus when a widget has keyboard focus,
	// and a focused widget may take the key before Enhanced Input sees it. This records what the navigation
	// configuration does with Tab. Whether a press reaches the map's action while a screen has focus is not something
	// a headless test can drive; it is checked in play. The map is not drawn under a full screen anyway
	// (`ShouldDraw`), so the case is a press the map would ignore.
	if (!FSlateApplication::IsInitialized())
	{
		AddInfo(TEXT("Slate is not initialised in this run, so what it does with Tab could not be read."));
		return true;
	}
	const TSharedRef<FNavigationConfig> Config = FSlateApplication::Get().GetNavigationConfig();
	const FKeyEvent Tab(EKeys::Tab, FModifierKeysState(), 0, false, 0, 0);
	const EUINavigation Direction = Config->GetNavigationDirectionFromKey(Tab);
	AddInfo(FString::Printf(TEXT("Slate reads Tab as navigation %d (Next is %d, Invalid is %d)."),
		static_cast<int32>(Direction), static_cast<int32>(EUINavigation::Next), static_cast<int32>(EUINavigation::Invalid)));
	TestTrue(TEXT("Slate's answer is one of the two expected"),
		Direction == EUINavigation::Next || Direction == EUINavigation::Invalid);
	return true;
}

// --------------------------------------------------------------------------
// Valuable drops. Issue #3031, the owner's playtest of 2026-12-02: "It would be nice if legendary and above items
// shows on the overlay map"
// --------------------------------------------------------------------------

namespace CataclysmFloorMapDropTest
{
	/** A ring of this rarity: as many affixes and enchantments as the rarity is made of. */
	static FCataclysmItem Ring(ECataclysmRarity Rarity)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Ring_Band"));
		Item.EnchantmentCount = UCataclysmItemValues::EnchantmentsFor(Rarity);
		for (int32 Index = 0; Index < UCataclysmItemValues::AffixSlotsFor(Rarity); ++Index)
		{
			FCataclysmRolledAffix Rolled;
			Rolled.Affix = FName(*FString::Printf(TEXT("Affix_%d"), Index));
			Rolled.Tier = 1;
			Item.Affixes.Add(Rolled);
		}
		return Item;
	}

	/** A 9 by 9 floor seen from its middle, (4, 4), three cells round: (8, 8) is not seen. */
	static ACataclysmDungeonFloor* SeenFromTheMiddle(UWorld* World)
	{
		ACataclysmDungeonFloor* Floor = World->SpawnActor<ACataclysmDungeonFloor>();
		if (!Floor || !Floor->Build(CataclysmFloorMapTest::OpenRoom(9, 9)))
		{
			return nullptr;
		}
		Floor->RevealAround(FIntPoint(4, 4));
		return Floor;
	}

	static ACataclysmDroppedItem* GearAt(UWorld* World, const ACataclysmDungeonFloor& Floor, FIntPoint Cell,
										 ECataclysmRarity Rarity)
	{
		return UCataclysmDropSpawner::PutOnTheFloor(World, Floor.WorldOfCell(Cell), Ring(Rarity), NAME_None, 0);
	}

	/** The rarities marked, in the order `DropsToMark` gives them. */
	static TArray<ECataclysmRarity> RaritiesOf(const TArray<FCataclysmFloorMapDrop>& Marked)
	{
		TArray<ECataclysmRarity> Rarities;
		for (const FCataclysmFloorMapDrop& Mark : Marked)
		{
			Rarities.Add(Mark.Rarity);
		}
		return Rarities;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapMarksLegendaryAndAbove,
	"Cataclysm.FloorMap.ALegendaryOrRarerPieceOrGemIsMarkedAndAMasterfulOneIsNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapMarksLegendaryAndAbove::RunTest(const FString&)
{
	// THE RULE, PURE. Gear and gems of Legendary and every rung above, in a seen cell, are marked. THE CONTROLS:
	// Masterful, the rung below; Legendary in an unseen cell; and a drop that is neither gear nor gems, a crafting
	// material or gold, whatever rarity it is handed.
	using Map = UCataclysmFloorMap;
	for (const ECataclysmRarity Rung : {ECataclysmRarity::Legendary, ECataclysmRarity::Mythical,
										ECataclysmRarity::Ascendant, ECataclysmRarity::Cataclysmic})
	{
		TestTrue(FString::Printf(TEXT("**%s gear is marked**"), *UEnum::GetValueAsString(Rung)),
				 Map::MarksDrop(true, false, Rung, true));
		TestTrue(FString::Printf(TEXT("**%s gems are marked**"), *UEnum::GetValueAsString(Rung)),
				 Map::MarksDrop(false, true, Rung, true));
	}
	TestFalse(TEXT("CONTROL: Masterful gear, the rung below, is not"),
			  Map::MarksDrop(true, false, ECataclysmRarity::Masterful, true));
	TestFalse(TEXT("CONTROL: Masterful gems are not"), Map::MarksDrop(false, true, ECataclysmRarity::Masterful, true));
	TestFalse(TEXT("CONTROL: Legendary gear in a cell not seen is not"),
			  Map::MarksDrop(true, false, ECataclysmRarity::Legendary, false));
	TestFalse(TEXT("CONTROL: a material or gold, neither gear nor gems, is not"),
			  Map::MarksDrop(false, false, ECataclysmRarity::Cataclysmic, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapMarksTheFloorsDrops,
	"Cataclysm.FloorMap.TheFloorsLegendaryDropsInSeenCellsAreWhatTheMapMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapMarksTheFloorsDrops::RunTest(const FString&)
{
	// REAL DROPS ON A REAL FLOOR. A Legendary ring and a Legendary gem in seen cells are marked, where they lie, in
	// Legendary's colour from the gear rarity table. THE CONTROLS, in the same world: a Masterful ring in a seen cell,
	// a Mythical ring in the unseen corner, a crafting material and a gold pile in seen cells are not.
	using namespace CataclysmFloorMapDropTest;
	using Map = UCataclysmFloorMap;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor = SeenFromTheMiddle(World);
	if (!TestNotNull(TEXT("set-up: a built floor seen from its middle"), Floor)
		|| !TestFalse(TEXT("set-up: the corner (8, 8) is not seen"),
					  Map::IsSeen(Floor->GetPlan(), Floor->SeenCells(), FIntPoint(8, 8))))
	{
		return false;
	}

	ACataclysmDroppedItem* Legendary = GearAt(World, *Floor, FIntPoint(5, 4), ECataclysmRarity::Legendary);
	ACataclysmDroppedItem* Masterful = GearAt(World, *Floor, FIntPoint(4, 5), ECataclysmRarity::Masterful);
	ACataclysmDroppedItem* Unseen = GearAt(World, *Floor, FIntPoint(8, 8), ECataclysmRarity::Mythical);
	ACataclysmDroppedItem* Gem = UCataclysmDropSpawner::PutOnTheFloor(
		World, Floor->WorldOfCell(FIntPoint(3, 4)), FCataclysmItem(), NAME_None, 0, 0, FName(TEXT("Gem_Of_The_Abyss")),
		ECataclysmRarity::Legendary, 1);
	ACataclysmDroppedItem* Material = UCataclysmDropSpawner::PutOnTheFloor(
		World, Floor->WorldOfCell(FIntPoint(4, 3)), FCataclysmItem(), FName(TEXT("Material_Aetherial_Shard")), 3);
	ACataclysmDroppedItem* Gold = UCataclysmDropSpawner::PutOnTheFloor(
		World, Floor->WorldOfCell(FIntPoint(5, 5)), FCataclysmItem(), NAME_None, 0, 100);
	if (!TestNotNull(TEXT("set-up: the Legendary ring"), Legendary) || !TestNotNull(TEXT("set-up: the Masterful ring"), Masterful)
		|| !TestNotNull(TEXT("set-up: the Mythical ring"), Unseen) || !TestNotNull(TEXT("set-up: the gem"), Gem)
		|| !TestNotNull(TEXT("set-up: the material"), Material) || !TestNotNull(TEXT("set-up: the gold"), Gold)
		|| !TestEqual(TEXT("set-up: the ring is Legendary"), static_cast<int32>(Legendary->Rarity),
					  static_cast<int32>(ECataclysmRarity::Legendary))
		|| !TestEqual(TEXT("set-up: the other ring is Masterful"), static_cast<int32>(Masterful->Rarity),
					  static_cast<int32>(ECataclysmRarity::Masterful))
		|| !TestEqual(TEXT("set-up: the corner ring is Mythical"), static_cast<int32>(Unseen->Rarity),
					  static_cast<int32>(ECataclysmRarity::Mythical))
		|| !TestTrue(TEXT("set-up: the gem drop is a gem of Legendary rarity"),
					 Gem->IsGem() && Gem->Rarity == ECataclysmRarity::Legendary)
		|| !TestTrue(TEXT("set-up: the material drop is a material"), Material->IsMaterial())
		|| !TestTrue(TEXT("set-up: the gold drop is gold"), Gold->IsGold()))
	{
		return false;
	}

	const TArray<FCataclysmFloorMapDrop> Marked = Map::DropsToMark(World, *Floor);
	AddInfo(FString::Printf(TEXT("MARKED: %d drop(s)"), Marked.Num()));
	if (!TestEqual(TEXT("**two drops are marked: the Legendary ring and the Legendary gem**"), Marked.Num(), 2))
	{
		return true;
	}
	const FLinearColor LegendaryColour =
		UCataclysmDropSpawner::ColourFor(UCataclysmDropRoll::LoadGearRarityTable(), ECataclysmRarity::Legendary);
	bool bRingMarked = false;
	bool bGemMarked = false;
	for (const FCataclysmFloorMapDrop& Mark : Marked)
	{
		TestEqual(TEXT("**each is Legendary**"), static_cast<int32>(Mark.Rarity), static_cast<int32>(ECataclysmRarity::Legendary));
		TestTrue(TEXT("**each in Legendary's colour from the gear rarity table**"), Mark.Colour.Equals(LegendaryColour));
		bRingMarked |= Mark.CellPosition.Equals(FVector2D(5.0, 4.0), 0.05);
		bGemMarked |= Mark.CellPosition.Equals(FVector2D(3.0, 4.0), 0.05);
	}
	TestTrue(TEXT("**the ring is marked where it lies, (5, 4)**"), bRingMarked);
	TestTrue(TEXT("**the gem is marked where it lies, (3, 4)**"), bGemMarked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapDropMarkerIsADiamond,
	"Cataclysm.FloorMap.TheDropMarkerIsADiamondCentredOnItsPoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapDropMarkerIsADiamond::RunTest(const FString&)
{
	// A 10 PIXEL DIAMOND ROUND (100, 200): its corners 5 above, right of, below and left of the point.
	using namespace CataclysmFloorMapTest;
	FVector2D Corners[4];
	Map::DiamondCorners(FVector2D(100.0, 200.0), 10.0f, Corners);
	ExpectPoint(*this, TEXT("**the top corner**"), Corners[0], FVector2D(100.0, 195.0));
	ExpectPoint(*this, TEXT("**the right corner**"), Corners[1], FVector2D(105.0, 200.0));
	ExpectPoint(*this, TEXT("**the bottom corner**"), Corners[2], FVector2D(100.0, 205.0));
	ExpectPoint(*this, TEXT("**the left corner**"), Corners[3], FVector2D(95.0, 200.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapRarerDropIsDrawnLast,
	"Cataclysm.FloorMap.TheRarerDropIsDrawnLast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapRarerDropIsDrawnLast::RunTest(const FString&)
{
	// PUT DOWN CATACLYSMIC, LEGENDARY, MYTHICAL, in that order, in seen cells: marked commonest first, so the
	// Cataclysmic marker is drawn last and on top.
	using namespace CataclysmFloorMapDropTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmDungeonFloor* Floor = SeenFromTheMiddle(World);
	if (!TestNotNull(TEXT("set-up: a built floor seen from its middle"), Floor)
		|| !TestNotNull(TEXT("set-up: the Cataclysmic ring"), GearAt(World, *Floor, FIntPoint(4, 3), ECataclysmRarity::Cataclysmic))
		|| !TestNotNull(TEXT("set-up: the Legendary ring"), GearAt(World, *Floor, FIntPoint(4, 4), ECataclysmRarity::Legendary))
		|| !TestNotNull(TEXT("set-up: the Mythical ring"), GearAt(World, *Floor, FIntPoint(4, 5), ECataclysmRarity::Mythical)))
	{
		return false;
	}
	const TArray<ECataclysmRarity> Order = RaritiesOf(UCataclysmFloorMap::DropsToMark(World, *Floor));
	TestTrue(TEXT("**Legendary, then Mythical, then Cataclysmic**"),
			 Order == TArray<ECataclysmRarity>{ECataclysmRarity::Legendary, ECataclysmRarity::Mythical,
											   ECataclysmRarity::Cataclysmic});
	AddInfo(FString::Printf(TEXT("ORDER: %d marked, rarity rungs %s"), Order.Num(),
							*FString::JoinBy(Order, TEXT(", "), [](ECataclysmRarity R) { return FString::FromInt(static_cast<int32>(R)); })));
	return true;
}

// --------------------------------------------------------------------------
// The stairs after five minutes, and what holds them. The owner's request of 2026-12-16: "I think after 5 minutes on a
// floor we should show where the stairs are. And for other mandatory things like killing altars in rift dungeons or
// seal bearers etc we should show where they are or the general direction on the map."
//
// THE PLAYER IN THESE TESTS IS POSSESSED BY THE ENGINE'S PLAIN CONTROLLER, which reveals nothing: only the game's own
// controller (`ACataclysmPlayerController`) records seen cells. So a cell is seen in these tests only when a test
// reveals it.
// --------------------------------------------------------------------------

namespace CataclysmFloorMapObjectivesTest
{
	using Map = UCataclysmFloorMap;
	using GameMode = ACataclysmDungeonGameMode;

	/** A player character possessed by a plain controller, as the dungeon game mode finds one. */
	struct FMapPlayer
	{
		explicit FMapPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (State && Controller && Character)
			{
				Controller->SetPlayerState(State);
				Controller->Possess(Character);
			}
		}

		bool IsUsable() const { return State && Controller && Character && Character->GetAbilitySystemComponent(); }

		ACataclysmPlayerState* State = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
	};

	/** Kills a creature by writing its health to nought, as `Cataclysm.DungeonMode.`'s `KillOutright`. */
	bool Kill(ACataclysmEnemyCharacter* Creature)
	{
		UAbilitySystemComponent* Abilities = IsValid(Creature) ? Creature->GetAbilitySystemComponent() : nullptr;
		if (!Abilities)
		{
			return false;
		}
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		return UCataclysmSkillEffects::IsDead(Creature);
	}

	/** The game mode's beat, `Times` times, each `SecondsBetweenWaveChecks` long. */
	void Beat(GameMode* Mode, int32 Times)
	{
		for (int32 Index = 0; Index < Times; ++Index)
		{
			Mode->Tick(GameMode::SecondsBetweenWaveChecks);
		}
	}

	/** A dungeon with no empire dungeon behind it, on floor 1, carrying `Rows`, with its stairs and its own creatures. */
	GameMode* ASandboxFloor(FAutomationTestBase& Test, UWorld* World, const TArray<FName>& Rows)
	{
		GameMode* Mode = World->SpawnActor<GameMode>();
		if (!Test.TestNotNull(TEXT("set-up: the dungeon game mode spawned"), Mode))
		{
			return nullptr;
		}
		Mode->StartPlay();
		Mode->DungeonModifiers = Rows;
		if (!Test.TestTrue(TEXT("set-up: floor 1 was reached"), Mode->GoToFloor(1))
			|| !Test.TestNotNull(TEXT("set-up: and it has stairs"), Mode->Stairs.Get()))
		{
			return nullptr;
		}
		for (const FName& Row : Rows)
		{
			if (!Test.TestTrue(FString::Printf(TEXT("set-up: the floor carries %s"), *Row.ToString()),
							   Mode->FloorBrief.Modifiers.Contains(Row)))
			{
				return nullptr;
			}
		}
		return Mode;
	}

	/** Where a thing stands on the game mode's floor, in cell coordinates. */
	FVector2D CellPositionOf(const GameMode* Mode, const AActor* Thing)
	{
		return Mode->CurrentFloor->CellPositionOfWorld(Thing->GetActorLocation());
	}

	/** Whether `Marks` holds a mark at `At`, to a tenth of a cell. */
	bool HasMarkAt(const TArray<FVector2D>& Marks, const FVector2D& At)
	{
		for (const FVector2D& Mark : Marks)
		{
			if (Mark.Equals(At, 0.1))
			{
				return true;
			}
		}
		return false;
	}

	/** The marks, for a message. */
	FString MarksLine(const TArray<FVector2D>& Marks)
	{
		return FString::JoinBy(Marks, TEXT("; "), [](const FVector2D& Mark)
		{
			return FString::Printf(TEXT("(%.1f, %.1f)"), Mark.X, Mark.Y);
		});
	}

	/** A dungeon game mode bound to an empire run begun on a seed, a day in. */
	struct FEmpireScene
	{
		GameMode* Mode = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
	};

	/** The scene, placing `EnemyScale` of each floor's creatures. */
	FEmpireScene MakeEmpireScene(UWorld* World, int32 Seed, float EnemyScale)
	{
		FEmpireScene Out;
		Out.Mode = World->SpawnActor<GameMode>();
		Out.Run = NewObject<UCataclysmEmpireRun>();
		if (Out.Mode && Out.Run)
		{
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
			Out.Run->Begin(Seed);
			Out.Run->AdvanceDay();
			Out.Mode->SetEmpireRunForTests(Out.Run);
			Out.Mode->EnemyScale = EnemyScale;
		}
		return Out;
	}

	/**
	 * Takes the first dungeon of the run that is not a Cow Level, makes it `Floors` deep, of this kind, sent by this
	 * Cataclysm, of this sub-type and carrying no modifiers, and enters it. `Cataclysm.RiftAltars.`'s set-up. Answers
	 * whether it was entered.
	 */
	bool EnterADungeon(FAutomationTestBase& Test, GameMode* Mode, UCataclysmEmpireRun* Run, int32 Floors,
					   ECataclysmDungeonType Type, ECataclysmType Sender, ECataclysmDungeonSubType SubType)
	{
		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			if (Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel)
			{
				Chosen = Index;
			}
		}
		if (!Test.TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return false;
		}
		FCataclysmDungeon& Dungeon = Run->Dungeons[Chosen];
		Dungeon.Floors = Floors;
		Dungeon.Type = Type;
		Dungeon.Cataclysm = Sender;
		Dungeon.SubType = SubType;
		Dungeon.Modifiers.Reset();
		Dungeon.ModifierScore = 0.0f;
		return Test.TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(Dungeon.DungeonId));
	}

	/**
	 * Lets the arriving Horde wave finish with nothing killed, in steps of `WaveGroupMaxGapSeconds`, as
	 * `Cataclysm.DungeonMode.`'s `LetTheWaveArrive`. Answers whether it finished.
	 */
	bool LetTheWaveArrive(GameMode* Mode)
	{
		const int32 MostSteps = FMath::DivideAndRoundUp(Mode->CreaturesStillArriving(), GameMode::WaveCreaturesPerFrame)
			+ GameMode::WaveGroupsPerWave + 1;
		for (int32 Steps = 0; Steps <= MostSteps && Mode->CreaturesStillArriving() > 0; ++Steps)
		{
			++GFrameCounter;
			Mode->Tick(GameMode::WaveGroupMaxGapSeconds);
		}
		return Mode->CreaturesStillArriving() == 0;
	}

	/**
	 * A game mode on the last wave of an empire dungeon made a Horde dungeon, its wave all arrived and standing, as
	 * `Cataclysm.DungeonMode.`'s `EnterAnEmpireHordeWave` builds it on seed 5150, with the dungeon's modifiers taken
	 * off so no row adds a seal. Null, with the reason reported, on any failure.
	 */
	GameMode* EnterAHordesLastWave(FAutomationTestBase& Test, UWorld* World, FEmpireScene& Scene)
	{
		Scene = MakeEmpireScene(World, 5150, 0.1f);
		if (!Test.TestNotNull(TEXT("set-up: the dungeon game mode spawned"), Scene.Mode)
			|| !Test.TestTrue(TEXT("set-up: the first surge put a dungeon on the map"), Scene.Run->Dungeons.Num() > 0))
		{
			return nullptr;
		}
		GameMode* Mode = Scene.Mode;
		FCataclysmDungeon& Dungeon = Scene.Run->Dungeons[0];
		Dungeon.Modifiers.Reset();
		Dungeon.ModifierScore = 0.0f;
		const int32 Floors = Dungeon.Floors;
		if (!Test.TestTrue(FString::Printf(TEXT("set-up: the dungeon has a wave above its last: %d floors"), Floors),
						   Floors > 1)
			|| !Test.TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(Dungeon.DungeonId)))
		{
			return nullptr;
		}
		// MADE A HORDE DUNGEON AFTER ENTERING, which overwrites the sub-type from the dungeon it binds.
		Mode->DungeonSubType = ECataclysmDungeonSubType::Horde;
		if (!Test.TestTrue(TEXT("set-up: the last wave was reached"), Mode->GoToFloor(Floors))
			|| !Test.TestTrue(TEXT("set-up: it is a wave"), Mode->FloorBrief.bWaveWalksIn)
			|| !Test.TestTrue(TEXT("set-up: on the dungeon's last floor"), Mode->IsOnTheLastFloor())
			|| !Test.TestTrue(TEXT("set-up: the wave finished arriving"), LetTheWaveArrive(Mode))
			|| !Test.TestTrue(TEXT("set-up: and has creatures in it"), Mode->WaveStillAlive() > 0))
		{
			return nullptr;
		}
		return Mode;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapStairsAfterFiveMinutes,
	"Cataclysm.FloorMap.TheStairsAreShownAfterFiveMinutesOnTheFloorThoughUnseen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapStairsAfterFiveMinutes::RunTest(const FString&)
{
	using Map = UCataclysmFloorMap;
	TestEqual(TEXT("the figure is five minutes"), Map::StairsRevealSeconds, 300.0f);
	TestTrue(TEXT("**unseen stairs are shown at five minutes on the floor**"), Map::ShowsTheStairs(true, false, 300.0f));
	TestTrue(TEXT("and after"), Map::ShowsTheStairs(true, false, 1000.0f));
	TestFalse(TEXT("CONTROL: unseen stairs are not shown a tenth of a second before"),
			  Map::ShowsTheStairs(true, false, 299.9f));
	TestFalse(TEXT("CONTROL: no stairs standing are never shown"), Map::ShowsTheStairs(false, true, 1000.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapStairsWhenSeen,
	"Cataclysm.FloorMap.TheStairsAreShownAtOnceWhenTheirCellIsSeen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapStairsWhenSeen::RunTest(const FString&)
{
	using Map = UCataclysmFloorMap;
	TestTrue(TEXT("**seen stairs are shown in the floor's first moment**"), Map::ShowsTheStairs(true, true, 0.0f));
	TestFalse(TEXT("CONTROL: unseen stairs are not, in the floor's first moment"), Map::ShowsTheStairs(true, false, 0.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapRealClockRevealsTheStairs,
	"Cataclysm.FloorMap.ARealFloorsClockRevealsTheStairsAtFiveMinutes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapRealClockRevealsTheStairs::RunTest(const FString&)
{
	// A REAL FLOOR, ITS CLOCK MOVED ONLY BY THE GAME MODE'S OWN BEAT: the stairs are not shown at 299 seconds and are
	// shown at 300, their cell never seen. The floor's creatures are cleared so the beat has nothing else to do.
	using namespace CataclysmFloorMapObjectivesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMapPlayer Player(World);
	GameMode* Mode = ASandboxFloor(*this, World, {});
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Mode)
	{
		return false;
	}
	Mode->ClearFloorEnemies();
	const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
	if (!TestFalse(TEXT("set-up: the stairs' cell is not seen"),
				   Map::IsSeen(Plan, Mode->CurrentFloor->SeenCells(), Plan.Exit))
		|| !TestEqual(TEXT("set-up: the floor's clock starts at nought"), Mode->SecondsOnThisFloor(), 0.0f, 0.001f))
	{
		return false;
	}
	const FCataclysmFloorMapStairs AtTheStart = Map::StairsToMark(*Mode);
	TestFalse(TEXT("at the start they are not shown"), AtTheStart.bShown);
	TestTrue(TEXT("and they are read where they stand, the plan's exit"),
			 AtTheStart.CellPosition.Equals(FVector2D(Plan.Exit.X, Plan.Exit.Y), 0.5));

	Beat(Mode, FMath::RoundToInt(299.0f / GameMode::SecondsBetweenWaveChecks));
	TestEqual(TEXT("set-up: the clock reads 299 seconds"), Mode->SecondsOnThisFloor(), 299.0f, 0.001f);
	TestFalse(TEXT("**CONTROL: at 299 seconds they are not shown**"), Map::StairsToMark(*Mode).bShown);
	Beat(Mode, FMath::RoundToInt(1.0f / GameMode::SecondsBetweenWaveChecks));
	TestEqual(TEXT("set-up: the clock reads 300 seconds"), Mode->SecondsOnThisFloor(), 300.0f, 0.001f);
	TestFalse(TEXT("set-up: their cell is still not seen"), Map::IsSeen(Plan, Mode->CurrentFloor->SeenCells(), Plan.Exit));
	TestTrue(TEXT("**at 300 seconds they are shown, unseen**"), Map::StairsToMark(*Mode).bShown);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapRiftAltarsMarked,
	"Cataclysm.FloorMap.EachStandingRiftAltarIsMarkedAndAFallenOneIsNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapRiftAltarsMarked::RunTest(const FString&)
{
	// A RIFT TWO FLOORS DEEP, as `Cataclysm.RiftAltars.` builds one: its last floor holds three altars and the Rift's
	// boss, every one of which seals the way out. Each is marked once, where it stands; a fallen altar is not.
	using namespace CataclysmFloorMapObjectivesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMapPlayer Player(World);
	FEmpireScene Scene = MakeEmpireScene(World, 1, 0.0f);
	GameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("set-up: the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !EnterADungeon(*this, Mode, Scene.Run, 2, ECataclysmDungeonType::Quest, ECataclysmType::Demonic,
						  ECataclysmDungeonSubType::Elite)
		|| !TestTrue(TEXT("set-up: it is a Rift"), Mode->IsARift()))
	{
		return false;
	}

	// FLOOR 1: ITS ALTAR AND ITS BOSS FELLED, AND DOWN.
	const TArray<ACataclysmEnemyCharacter*> FirstFloors = Mode->RiftAltarsStandingNow();
	if (!TestEqual(TEXT("set-up: floor 1 holds one altar"), FirstFloors.Num(), 1)
		|| !TestTrue(TEXT("set-up: floor 1's altar is felled"), Kill(FirstFloors[0]))
		|| !TestTrue(TEXT("set-up: floor 1's boss is felled"), Kill(Mode->FloorBossNow())))
	{
		return false;
	}
	Mode->HandleStairsTaken();
	if (!TestEqual(TEXT("set-up: the stairs took the player to floor 2"), Mode->FloorNumber, 2))
	{
		return false;
	}

	const TArray<ACataclysmEnemyCharacter*> Altars = Mode->RiftAltarsStandingNow();
	ACataclysmEnemyCharacter* Boss = Mode->RiftBossNow();
	if (!TestEqual(TEXT("set-up: three altars stand on the last floor"), Altars.Num(), 3)
		|| !TestNotNull(TEXT("set-up: with the Rift's boss"), Boss))
	{
		return false;
	}
	const FVector2D Player2D = CellPositionOf(Mode, Player.Character);
	const FCataclysmFloorMapObjectives Before = Map::ObjectivesToMark(*Mode, Player2D);
	AddInfo(FString::Printf(TEXT("RIFT MARKS: %d: %s"), Before.Marks.Num(), *MarksLine(Before.Marks)));
	TestEqual(TEXT("**four marks: the three altars and the boss, each once**"), Before.Marks.Num(), 4);
	for (int32 Index = 0; Index < Altars.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("**altar %d is marked where it stands**"), Index + 1),
				 HasMarkAt(Before.Marks, CellPositionOf(Mode, Altars[Index])));
	}
	TestTrue(TEXT("**and the Rift's boss**"), HasMarkAt(Before.Marks, CellPositionOf(Mode, Boss)));

	const FVector2D FallenAt = CellPositionOf(Mode, Altars[0]);
	if (!TestTrue(TEXT("set-up: the first altar is felled"), Kill(Altars[0])))
	{
		return false;
	}
	const FCataclysmFloorMapObjectives After = Map::ObjectivesToMark(*Mode, Player2D);
	TestFalse(TEXT("**the fallen altar is not marked**"), HasMarkAt(After.Marks, FallenAt));
	TestEqual(TEXT("three marks are left"), After.Marks.Num(), 3);
	TestTrue(TEXT("CONTROL: the second altar still is"), HasMarkAt(After.Marks, CellPositionOf(Mode, Altars[1])));
	TestTrue(TEXT("CONTROL: and the third"), HasMarkAt(After.Marks, CellPositionOf(Mode, Altars[2])));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapSealBearersMarked,
	"Cataclysm.FloorMap.ASealBearerIsMarkedWhereItStandsAndTheMarkMovesWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapSealBearersMarked::RunTest(const FString&)
{
	// INFERNAL SEALS ON A REAL FLOOR, its bearers chosen from the floor's own creatures. Each bearer is marked where it
	// stands; one moved two cells is marked where it moved to and not where it was; one slain gives its piece on the
	// beat and is no longer marked, while the others still are.
	using namespace CataclysmFloorMapObjectivesTest;
	using Effects = UCataclysmDungeonModifierEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMapPlayer Player(World);
	GameMode* Mode = ASandboxFloor(*this, World, {FName(Effects::InfernalSealsKey)});
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Mode)
	{
		return false;
	}
	Mode->ChooseTheSealBearers();
	const TArray<ACataclysmEnemyCharacter*> Bearers = Mode->InfernalSealBearersNow();
	if (!TestTrue(FString::Printf(TEXT("set-up: three or more bearers were chosen (%d)"), Bearers.Num()),
				  Bearers.Num() >= 3)
		|| !TestTrue(TEXT("set-up: the seals hold the stairs"),
					 Mode->StairsSealedBy().Contains(FName(Effects::InfernalSealsKey))))
	{
		return false;
	}
	const FVector2D Player2D = CellPositionOf(Mode, Player.Character);
	const FCataclysmFloorMapObjectives First = Map::ObjectivesToMark(*Mode, Player2D);
	AddInfo(FString::Printf(TEXT("SEAL MARKS: %d bearers, %d marks: %s"), Bearers.Num(), First.Marks.Num(),
							*MarksLine(First.Marks)));
	for (int32 Index = 0; Index < Bearers.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("**bearer %d is marked where it stands**"), Index + 1),
				 HasMarkAt(First.Marks, CellPositionOf(Mode, Bearers[Index])));
	}

	// MOVED TWO CELLS ALONG X.
	const FVector2D WasAt = CellPositionOf(Mode, Bearers[0]);
	Bearers[0]->SetActorLocation(Bearers[0]->GetActorLocation() + FVector(800.0, 0.0, 0.0), false, nullptr,
								 ETeleportType::TeleportPhysics);
	const FVector2D NowAt = CellPositionOf(Mode, Bearers[0]);
	if (!TestEqual(TEXT("set-up: the bearer is two cells along"), NowAt.X - WasAt.X, 2.0, 0.01))
	{
		return false;
	}
	const FCataclysmFloorMapObjectives Moved = Map::ObjectivesToMark(*Mode, Player2D);
	TestTrue(TEXT("**the moved bearer is marked where it is now**"), HasMarkAt(Moved.Marks, NowAt));
	TestFalse(TEXT("**and not where it was**"), HasMarkAt(Moved.Marks, WasAt));

	// SLAIN: ITS PIECE IS GIVEN ON THE BEAT.
	const FVector2D SlainAt = CellPositionOf(Mode, Bearers[1]);
	if (!TestTrue(TEXT("set-up: the second bearer is slain"), Kill(Bearers[1])))
	{
		return false;
	}
	Beat(Mode, 1);
	if (!TestEqual(TEXT("set-up: it gave its piece"), Mode->InfernalSealPiecesHeld(), 1)
		|| !TestTrue(TEXT("set-up: the seals still hold the stairs"), Mode->InfernalSealsSealTheStairs()))
	{
		return false;
	}
	const FCataclysmFloorMapObjectives Slain = Map::ObjectivesToMark(*Mode, Player2D);
	TestFalse(TEXT("**a bearer that gave its piece is not marked**"), HasMarkAt(Slain.Marks, SlainAt));
	TestTrue(TEXT("CONTROL: the moved bearer still is"), HasMarkAt(Slain.Marks, CellPositionOf(Mode, Bearers[0])));
	TestTrue(TEXT("CONTROL: and the third"), HasMarkAt(Slain.Marks, CellPositionOf(Mode, Bearers[2])));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapSealingBossMarked,
	"Cataclysm.FloorMap.ABossThatSealsTheStairsIsMarkedAndItsMarkGoesWhenItDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapSealingBossMarked::RunTest(const FString&)
{
	// AN ELITE DUNGEON'S FIRST FLOOR, its boss at the exit and nothing else placed: the boss seals the stairs and is
	// marked where it stands, the stairs are sealed; once it dies there is no mark and the stairs are open.
	using namespace CataclysmFloorMapObjectivesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMapPlayer Player(World);
	FEmpireScene Scene = MakeEmpireScene(World, 1, 0.0f);
	GameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("set-up: the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !EnterADungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmType::Demonic,
						  ECataclysmDungeonSubType::Elite))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Mode->FloorBossNow();
	if (!TestNotNull(TEXT("set-up: floor 1's boss stands"), Boss)
		|| !TestTrue(TEXT("set-up: and it alone seals the stairs"),
					 Mode->StairsSealedBy() == TArray<FName>{FName(GameMode::FloorBossSealKey)}))
	{
		return false;
	}
	const FVector2D Player2D = CellPositionOf(Mode, Player.Character);
	const FCataclysmFloorMapObjectives Standing = Map::ObjectivesToMark(*Mode, Player2D);
	TestEqual(TEXT("**one mark**"), Standing.Marks.Num(), 1);
	TestTrue(TEXT("**where the boss stands**"), HasMarkAt(Standing.Marks, CellPositionOf(Mode, Boss)));
	TestTrue(TEXT("and the stairs are sealed"), Map::StairsToMark(*Mode).bSealed);

	if (!TestTrue(TEXT("set-up: the boss is slain"), Kill(Boss)))
	{
		return false;
	}
	const FCataclysmFloorMapObjectives Dead = Map::ObjectivesToMark(*Mode, Player2D);
	TestEqual(TEXT("**once it dies there is no mark**"), Dead.Marks.Num(), 0);
	TestFalse(TEXT("and the stairs are open"), Map::StairsToMark(*Mode).bSealed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapHordeBossNotMarked,
	"Cataclysm.FloorMap.AHordeArenasBossIsNotMarkedForItSealsNoStairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapHordeBossNotMarked::RunTest(const FString&)
{
	// A HORDE ARENA'S LAST WAVE HOLDS A PLACED BOSS (`FloorBossNow`), but a Horde arena has no stairs for it to seal
	// (`FloorBossGuardsTheStairsHere`), so no rule names it and it is not marked. The wave as a whole holds the
	// stairwell, and that is the arrow's to point at, not a mark's.
	using namespace CataclysmFloorMapObjectivesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FEmpireScene Scene;
	GameMode* Mode = EnterAHordesLastWave(*this, World, Scene);
	if (!Mode)
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Mode->FloorBossNow();
	if (!TestNotNull(TEXT("set-up: the last wave's placed boss stands"), Boss)
		|| !TestFalse(TEXT("set-up: and it guards no stairs here"), Mode->FloorBossGuardsTheStairsHere()))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("HORDE SEALS: %d rule(s) seal the stairs; %d of the wave alive"),
							Mode->StairsSealedBy().Num(), Mode->WaveStillAlive()));
	TestFalse(TEXT("no rule names the boss"), Mode->StairsSealedBy().Contains(FName(GameMode::FloorBossSealKey)));
	const FCataclysmFloorMapObjectives Objectives =
		Map::ObjectivesToMark(*Mode, CellPositionOf(Mode, Boss) + FVector2D(1.0, 0.0));
	TestEqual(TEXT("**the Horde arena's boss is not marked: no marks at all**"), Objectives.Marks.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapObjectiveOnTheEdge,
	"Cataclysm.FloorMap.AnObjectiveBeyondTheMapIsHeldAtItsEdgeWithAChevron",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapObjectiveOnTheEdge::RunTest(const FString&)
{
	// AN OBJECTIVE 40 CELLS TO +Y, past the 378 pixel half side, is held on the right edge, level with the centre, and
	// the chevron beside it points right: its tip furthest out, its arms back towards the centre and either side.
	using namespace CataclysmFloorMapTest;
	const FCataclysmFloorMapLayout Layout = At1080();
	const FBox2D Area = Layout.Area();
	const FVector2D Player(20.0, 20.0);
	bool bOnTheEdge = false;
	const FVector2D At = Map::MarkerAt(Player + FVector2D(0.0, 40.0), Player, Layout, bOnTheEdge);
	TestTrue(TEXT("**it is held on the edge**"), bOnTheEdge);
	ExpectPoint(*this, TEXT("on the right edge, level with the centre"), At, FVector2D(Area.Max.X, Layout.Centre.Y));

	FVector2D Chevron[3];
	Map::ChevronCorners(At + FVector2D(10.0, 0.0), Layout.Centre, 7.0f, Chevron);
	ExpectPoint(*this, TEXT("**the chevron's tip is where it was put, past the mark**"), Chevron[0],
				At + FVector2D(10.0, 0.0));
	ExpectPoint(*this, TEXT("**one arm 7 back towards the centre and 4.2 to one side**"), Chevron[1],
				At + FVector2D(3.0, 4.2));
	ExpectPoint(*this, TEXT("**the other 4.2 to the other side**"), Chevron[2], At + FVector2D(3.0, -4.2));

	// THE CONTROL: an objective two cells ahead is inside the square, not held, at its own place.
	const FVector2D Near = Map::MarkerAt(Player + FVector2D(2.0, 0.0), Player, Layout, bOnTheEdge);
	TestFalse(TEXT("CONTROL: one inside the square is not held"), bOnTheEdge);
	ExpectPoint(*this, TEXT("and is where it is"), Near, Map::ScreenOf(Player + FVector2D(2.0, 0.0), Player, Layout));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapSealedStairsOutline,
	"Cataclysm.FloorMap.SealedStairsAreAnOutlineAndOpenStairsAreFilled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapSealedStairsOutline::RunTest(const FString&)
{
	// LIGHTFORGED WALLS ON A REAL FLOOR: while the floor's own creatures stand the stairs are sealed, which the map
	// draws as an outline; once every one is slain they are open, drawn filled. Their cell is revealed by the test.
	using namespace CataclysmFloorMapObjectivesTest;
	using Effects = UCataclysmDungeonModifierEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMapPlayer Player(World);
	GameMode* Mode = ASandboxFloor(*this, World, {FName(Effects::LightforgedWallsKey)});
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Mode
		|| !TestTrue(TEXT("set-up: the floor's own creatures stand"), Mode->LightforgedWallsStanding() > 0))
	{
		return false;
	}
	const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
	Mode->CurrentFloor->RevealAround(Plan.Exit);
	const FCataclysmFloorMapStairs Sealed = Map::StairsToMark(*Mode);
	TestTrue(TEXT("set-up: the stairs are shown, their cell seen"), Sealed.bShown);
	TestTrue(TEXT("**while the walls hold, the stairs are sealed: an outline**"), Sealed.bSealed);

	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode->FloorEnemies)
	{
		if (Mode->IsOneOfTheFloorsOwnStanding(Enemy.Get()) && !TestTrue(TEXT("set-up: a creature is slain"), Kill(Enemy.Get())))
		{
			return false;
		}
	}
	if (!TestEqual(TEXT("set-up: none of the floor's own stands"), Mode->LightforgedWallsStanding(), 0)
		|| !TestEqual(TEXT("set-up: and nothing seals the stairs"), Mode->StairsSealedBy().Num(), 0))
	{
		return false;
	}
	const FCataclysmFloorMapStairs Open = Map::StairsToMark(*Mode);
	TestTrue(TEXT("they are still shown"), Open.bShown);
	TestFalse(TEXT("**open, they are filled**"), Open.bSealed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapArrowThreshold,
	"Cataclysm.FloorMap.TheDirectionArrowShowsAtFiveRemainingAndNotAtSix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapArrowThreshold::RunTest(const FString&)
{
	// THE THRESHOLD: one to five still to be slain shows the arrow; six does not, nor nought. AND WHERE: always on the
	// square's edge in the creature's direction, even for one two cells ahead, inside the square.
	using namespace CataclysmFloorMapTest;
	TestEqual(TEXT("the figure is five"), Map::ArrowAtOrBelow, 5);
	TestTrue(TEXT("**five left: the arrow**"), Map::ShowsTheArrow(5));
	TestTrue(TEXT("one left: the arrow"), Map::ShowsTheArrow(1));
	TestFalse(TEXT("**CONTROL: six left: no arrow**"), Map::ShowsTheArrow(6));
	TestFalse(TEXT("CONTROL: none left: no arrow"), Map::ShowsTheArrow(0));

	const FCataclysmFloorMapLayout Layout = At1080();
	const FBox2D Area = Layout.Area();
	const FVector2D Player(20.0, 20.0);
	ExpectPoint(*this, TEXT("**two cells ahead, inside the square: the arrow is on the top edge, straight above**"),
				Map::EdgePointToward(Player + FVector2D(2.0, 0.0), Player, Layout),
				FVector2D(Layout.Centre.X, Area.Min.Y));
	ExpectPoint(*this, TEXT("forty cells to -Y: the left edge"),
				Map::EdgePointToward(Player + FVector2D(0.0, -40.0), Player, Layout),
				FVector2D(Area.Min.X, Layout.Centre.Y));
	ExpectPoint(*this, TEXT("the player's own cell: the centre"), Map::EdgePointToward(Player, Player, Layout),
				Layout.Centre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapCountingSeals,
	"Cataclysm.FloorMap.TheCountingSealsNameWhatTheyStillNeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapCountingSeals::RunTest(const FString&)
{
	// REAL FLOORS. FLOOR 1, BLOOD GATES ALONE: still needed is the gate's figure less the kills, and every creature the
	// gate counts is counted. FLOOR 2, BLOOD GATES AND LIGHTFORGED WALLS: still needed is the larger of the two
	// (judgement D2), the creatures counted are both rules' together; with many standing there is no arrow, and with
	// three standing the arrow points at the nearest of them.
	using namespace CataclysmFloorMapObjectivesTest;
	using Effects = UCataclysmDungeonModifierEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMapPlayer Player(World);
	const FName Gates(Effects::BloodGatesKey);
	const FName Walls(Effects::LightforgedWallsKey);
	GameMode* Mode = ASandboxFloor(*this, World, {Gates});
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Mode
		|| !TestTrue(TEXT("set-up: Blood Gates seal the stairs"), Mode->BloodGatesSealTheStairs()))
	{
		return false;
	}
	const auto GatesStillNeed = [Mode]()
	{
		return Effects::BloodGatesOpenAt(Mode->BloodGatesPlacedCount()) - Mode->BloodGatesSlainCount();
	};
	const auto GatesCount = [Mode]()
	{
		int32 Count = 0;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode->FloorEnemies)
		{
			Count += Mode->CountsTowardsTheBloodGates(Enemy.Get()) ? 1 : 0;
		}
		return Count;
	};
	TArray<ACataclysmEnemyCharacter*> Counted;
	const int32 GatesNeeded = Mode->KillsStillNeededForTheStairs(Counted);
	AddInfo(FString::Printf(TEXT("BLOOD GATES: %d placed, %d slain, %d still needed, %d counted"),
							Mode->BloodGatesPlacedCount(), Mode->BloodGatesSlainCount(), GatesNeeded, Counted.Num()));
	TestTrue(TEXT("something is still needed"), GatesNeeded > 0);
	TestEqual(TEXT("**Blood Gates: the gate's figure less the kills**"), GatesNeeded, GatesStillNeed());
	TestEqual(TEXT("**every creature the gate counts is counted**"), Counted.Num(), GatesCount());

	// FLOOR 2, BOTH.
	Mode->DungeonModifiers = {Gates, Walls};
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2))
		|| !TestTrue(TEXT("set-up: Blood Gates seal its stairs"), Mode->BloodGatesSealTheStairs())
		|| !TestTrue(TEXT("set-up: and Lightforged Walls"), Mode->LightforgedWallsSealTheStairs())
		|| !TestTrue(FString::Printf(TEXT("set-up: seven or more of the floor's own stand (%d)"),
									 Mode->LightforgedWallsStanding()),
					 Mode->LightforgedWallsStanding() >= 7))
	{
		return false;
	}
	const FVector2D Player2D = CellPositionOf(Mode, Player.Character);
	const int32 BothNeeded = Mode->KillsStillNeededForTheStairs(Counted);
	AddInfo(FString::Printf(TEXT("BOTH: walls %d standing, gates %d still needed, %d needed, %d counted"),
							Mode->LightforgedWallsStanding(), GatesStillNeed(), BothNeeded, Counted.Num()));
	TestEqual(TEXT("**both: the larger of the two figures**"), BothNeeded,
			  FMath::Max(Mode->LightforgedWallsStanding(), GatesStillNeed()));
	TArray<ACataclysmEnemyCharacter*> Either;
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode->FloorEnemies)
	{
		if (Mode->IsOneOfTheFloorsOwnStanding(Enemy.Get()) || Mode->CountsTowardsTheBloodGates(Enemy.Get()))
		{
			Either.AddUnique(Enemy.Get());
		}
	}
	TestEqual(TEXT("**the creatures counted are either rule's**"), Counted.Num(), Either.Num());
	TestFalse(TEXT("CONTROL: with seven or more still needed there is no arrow"),
			  Map::ObjectivesToMark(*Mode, Player2D).bArrow);

	// DOWN TO THREE OF THE FLOOR'S OWN.
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode->FloorEnemies)
	{
		if (Mode->LightforgedWallsStanding() <= 3)
		{
			break;
		}
		if (Mode->IsOneOfTheFloorsOwnStanding(Enemy.Get()) && !TestTrue(TEXT("set-up: a creature is slain"), Kill(Enemy.Get())))
		{
			return false;
		}
	}
	const FCataclysmFloorMapObjectives Few = Map::ObjectivesToMark(*Mode, Player2D);
	const int32 FewNeeded = Mode->KillsStillNeededForTheStairs(Counted);
	AddInfo(FString::Printf(TEXT("FEW: walls %d standing, gates %d still needed, %d needed, %d counted, arrow %s"),
							Mode->LightforgedWallsStanding(), GatesStillNeed(), FewNeeded, Counted.Num(),
							Few.bArrow ? TEXT("shown") : TEXT("NOT SHOWN")));
	if (!TestEqual(TEXT("set-up: three of the floor's own stand"), Mode->LightforgedWallsStanding(), 3))
	{
		return false;
	}
	TestEqual(TEXT("still needed is the larger figure"), FewNeeded,
			  FMath::Max(Mode->LightforgedWallsStanding(), GatesStillNeed()));
	TestEqual(TEXT("and the map reads the same"), Few.StillNeeded, FewNeeded);
	TestTrue(TEXT("**with three left the arrow shows**"), Few.bArrow);
	double Nearest = TNumericLimits<double>::Max();
	FVector2D NearestAt = FVector2D::ZeroVector;
	for (const ACataclysmEnemyCharacter* Creature : Counted)
	{
		const FVector2D At = CellPositionOf(Mode, Creature);
		if (FVector2D::DistSquared(At, Player2D) < Nearest)
		{
			Nearest = FVector2D::DistSquared(At, Player2D);
			NearestAt = At;
		}
	}
	TestTrue(TEXT("**it points towards the counted creature nearest the player**"),
			 Few.ArrowToward.Equals(NearestAt, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapHordeStairwell,
	"Cataclysm.FloorMap.AHordeStairwellIsMarkedWhereTheStairsStandAndNothingBeforeIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapHordeStairwell::RunTest(const FString&)
{
	// A HORDE ARENA'S LAST WAVE: no stairs stand, so none are shown, and the count the arrow reads is the wave's. Once
	// the wave is cleared the stairwell stands in the arena's middle and is shown there, open, and not at the plan's
	// exit; nothing is still needed.
	using namespace CataclysmFloorMapObjectivesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FEmpireScene Scene;
	GameMode* Mode = EnterAHordesLastWave(*this, World, Scene);
	if (!Mode)
	{
		return false;
	}
	TestFalse(TEXT("set-up: no stairs stand while the last wave is alive"), IsValid(Mode->Stairs));
	TestFalse(TEXT("**none are shown**"), Map::StairsToMark(*Mode).bShown);
	TArray<ACataclysmEnemyCharacter*> Counted;
	TestEqual(TEXT("**the count the arrow reads is the last wave's**"), Mode->KillsStillNeededForTheStairs(Counted),
			  Mode->WaveStillAlive() + Mode->CreaturesStillArriving());
	TestEqual(TEXT("and its creatures are the ones counted"), Counted.Num(), Mode->WaveStillAlive());

	TArray<ACataclysmEnemyCharacter*> Wave;
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Mode->CurrentWave)
	{
		Wave.Add(Enemy.Get());
	}
	for (ACataclysmEnemyCharacter* Enemy : Wave)
	{
		if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy)
			&& !TestTrue(TEXT("set-up: a creature of the wave is slain"), Kill(Enemy)))
		{
			return false;
		}
	}
	Mode->Tick(GameMode::SecondsBetweenWaveChecks * 4.0f);
	if (!TestNotNull(TEXT("set-up: the stairwell stands"), Mode->Stairs.Get()))
	{
		return false;
	}
	const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
	const FVector2D StairwellAt = CellPositionOf(Mode, Mode->Stairs.Get());
	const FIntPoint StairwellCell(FMath::RoundToInt(StairwellAt.X), FMath::RoundToInt(StairwellAt.Y));
	if (!TestTrue(TEXT("set-up: the stairwell is not at the plan's exit"), StairwellCell != Plan.Exit))
	{
		return false;
	}
	Mode->CurrentFloor->RevealAround(StairwellCell);
	const FCataclysmFloorMapStairs Stairwell = Map::StairsToMark(*Mode);
	TestTrue(TEXT("**the stairwell is shown, its cell seen**"), Stairwell.bShown);
	TestTrue(TEXT("**where it stands, not at the plan's exit**"), Stairwell.CellPosition.Equals(StairwellAt, 0.01));
	TestFalse(TEXT("open"), Stairwell.bSealed);
	TestEqual(TEXT("and nothing is still needed"), Mode->KillsStillNeededForTheStairs(Counted), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapMarkedOnce,
	"Cataclysm.FloorMap.ACreatureTwoRulesNameIsMarkedOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapMarkedOnce::RunTest(const FString&)
{
	// AN ELITE DUNGEON'S SECOND FLOOR OF THREE, CARRYING INFERNAL SEALS, its boss the only creature placed. The seals
	// choose the highest rungs first, so the boss is a bearer; it is also the boss that seals the stairs. Two rules name
	// it, and it is marked once.
	using namespace CataclysmFloorMapObjectivesTest;
	using Effects = UCataclysmDungeonModifierEffects;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMapPlayer Player(World);
	FEmpireScene Scene = MakeEmpireScene(World, 1, 0.0f);
	GameMode* Mode = Scene.Mode;
	if (!TestNotNull(TEXT("set-up: the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !EnterADungeon(*this, Mode, Scene.Run, 3, ECataclysmDungeonType::Basic, ECataclysmType::Demonic,
						  ECataclysmDungeonSubType::Elite))
	{
		return false;
	}
	Mode->DungeonModifiers = {FName(Effects::InfernalSealsKey)};
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2)))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Boss = Mode->FloorBossNow();
	const TArray<ACataclysmEnemyCharacter*> Bearers = Mode->InfernalSealBearersNow();
	const TArray<FName> Sealing = Mode->StairsSealedBy();
	AddInfo(FString::Printf(TEXT("MARKED ONCE: %d bearer(s); sealed by %s"), Bearers.Num(),
							*FString::JoinBy(Sealing, TEXT(", "), [](const FName& Key) { return Key.ToString(); })));
	if (!TestNotNull(TEXT("set-up: floor 2's boss stands"), Boss)
		|| !TestTrue(TEXT("set-up: it is an Infernal Seals bearer"), Bearers.Contains(Boss))
		|| !TestTrue(TEXT("set-up: the seals hold the stairs"), Sealing.Contains(FName(Effects::InfernalSealsKey)))
		|| !TestTrue(TEXT("set-up: and so does the boss"), Sealing.Contains(FName(GameMode::FloorBossSealKey))))
	{
		return false;
	}
	TArray<const ACataclysmEnemyCharacter*> Named;
	for (const ACataclysmEnemyCharacter* Bearer : Bearers)
	{
		Named.AddUnique(Bearer);
	}
	Named.AddUnique(Boss);
	const FCataclysmFloorMapObjectives Objectives = Map::ObjectivesToMark(*Mode, CellPositionOf(Mode, Player.Character));
	AddInfo(FString::Printf(TEXT("MARKED ONCE: %d creature(s) named, %d mark(s): %s"), Named.Num(),
							Objectives.Marks.Num(), *MarksLine(Objectives.Marks)));
	TestEqual(TEXT("**one mark for each creature named, the boss once**"), Objectives.Marks.Num(), Named.Num());
	TestTrue(TEXT("and the boss is marked where it stands"), HasMarkAt(Objectives.Marks, CellPositionOf(Mode, Boss)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmFloorMapShotsCommand,
	"Cataclysm.FloorMap.TheShotsCommandOpensTheMapAndSetsATimerPerShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorMapShotsCommand::RunTest(const FString&)
{
	// THE DEVELOPMENT COMMAND THE SCREENSHOT WINDOW DRIVES, typed as the console types it: two numbers open the map and
	// set two timers; a nought is refused whole, setting none and leaving the map as it was. NO TIMER IS LET FIRE, so
	// no capture is asked for under -nullrhi.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	FURL WithTheGameMode;
	WithTheGameMode.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(WithTheGameMode);
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	if (!TestNotNull(TEXT("set-up: a Cataclysm player controller"), Controller)
		|| !TestTrue(TEXT("set-up: it is the world's first"), World->GetFirstPlayerController() == Controller)
		|| !TestFalse(TEXT("set-up: its map starts hidden"), Controller->IsFloorMapShown()))
	{
		return false;
	}
	Controller->SetActorTickEnabled(false);

	FStringOutputDevice Output;
	IConsoleManager::Get().ProcessUserConsoleInput(TEXT("Cataclysm.FloorMapShots 0"), Output, World);
	TestFalse(TEXT("CONTROL: a nought is refused, and the map is left hidden"), Controller->IsFloorMapShown());
	TestEqual(TEXT("CONTROL: and no timer is set"), CataclysmFloorMapShots::LastTimersForTests().Num(), 0);

	IConsoleManager::Get().ProcessUserConsoleInput(TEXT("Cataclysm.FloorMapShots 5 10"), Output, World);
	AddInfo(FString::Printf(TEXT("SHOTS COMMAND: %s"), *Output.Replace(TEXT("\n"), TEXT(" | "))));
	TestTrue(TEXT("**the map is shown**"), Controller->IsFloorMapShown());
	const TArray<FTimerHandle>& Timers = CataclysmFloorMapShots::LastTimersForTests();
	if (!TestEqual(TEXT("**two timers, one for each number**"), Timers.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("the first is pending"), World->GetTimerManager().IsTimerActive(Timers[0]));
	TestTrue(TEXT("and the second"), World->GetTimerManager().IsTimerActive(Timers[1]));
	TestEqual(TEXT("the first fires in five seconds"), World->GetTimerManager().GetTimerRemaining(Timers[0]), 5.0f, 0.01f);
	TestEqual(TEXT("the second in ten"), World->GetTimerManager().GetTimerRemaining(Timers[1]), 10.0f, 0.01f);
	for (FTimerHandle Handle : Timers)
	{
		World->GetTimerManager().ClearTimer(Handle);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
