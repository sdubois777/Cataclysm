// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Components/TextBlock.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmEmpireMapWidget.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmEmpireTree.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Tests for the empire overview, issue #1087.
 *
 * WHAT THEY CANNOT CHECK, AND IT IS THE THING THAT MATTERS MOST. The automation
 * test command in `tools/unreal_build.py` passes `-nullrhi`, so nothing is drawn
 * and no test here can say whether the screen is legible, whether the diamond
 * reads as a map, or whether a city's box is under the cursor. **Somebody has to
 * look.** These cover the arithmetic underneath: where a city lands, how big it
 * is drawn, what its box says, and which run the screen is showing.
 *
 * WHICH IS WHY MOST OF THEM ARE ABOUT `UCataclysmEmpireMapLayout` RATHER THAN
 * THE WIDGET. A widget in a headless test has no Widget Blueprint, so every one
 * of its `BindWidget` properties is null and it draws nothing at all --
 * `UCataclysmPassiveTreeWidget` is in exactly the same position. Everything that
 * can be decided without a screen is in the layout class so that it can be
 * covered.
 */

namespace CataclysmEmpireScreenTest
{
	UCataclysmEmpireMap* MakeMap()
	{
		UCataclysmEmpireMap* Map = NewObject<UCataclysmEmpireMap>();
		Map->Build();
		return Map;
	}

	/** A panel exactly big enough for the diamond at a scale of one. */
	FVector2D SnugPanel()
	{
		return UCataclysmEmpireMapLayout::DiamondSize()
			+ FVector2D(2.0 * UCataclysmEmpireMapLayout::FitMarginPx,
						2.0 * UCataclysmEmpireMapLayout::FitMarginPx);
	}
}

// ---------------------------------------------------------------------------
// The shape of the drawing
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLayoutShapeTest,
	"Cataclysm.EmpireScreen.TheDiamondIsSevenCitiesAcross",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLayoutShapeTest::RunTest(const FString& Parameters)
{
	// SEVEN, AND DERIVED FROM THE MAP'S OWN RADIUS. The lattice runs from -3 to
	// 3 on each axis.
	TestEqual(TEXT("the lattice is seven cities across"),
			  UCataclysmEmpireMapLayout::CellsAcross(), 7);
	TestEqual(TEXT("which is what the map's radius gives"),
			  UCataclysmEmpireMapLayout::CellsAcross(),
			  2 * UCataclysmEmpireMap::Radius + 1);

	// HAND-WORKED. Six cells between the outermost centres, plus half a city
	// hanging off each end: 6 x 188 + 172 across, and 6 x 84 + 66 down.
	const FVector2D Diamond = UCataclysmEmpireMapLayout::DiamondSize();

	TestEqual(TEXT("the diamond is 1300 pixels across"), Diamond.X, 1300.0, 0.01);
	TestEqual(TEXT("and 570 down"), Diamond.Y, 570.0, 0.01);

	// WIDER THAN IT IS TALL, because a city is. A city's box holds its tier and
	// how much defence is left, which is a wide shape.
	TestTrue(TEXT("the diamond is wider than it is tall"), Diamond.X > Diamond.Y);
	TestTrue(TEXT("and a city is drawn wider than it is tall"),
			 UCataclysmEmpireMapLayout::CityWidthPx
			 > UCataclysmEmpireMapLayout::CityHeightPx);

	// A CITY IS SMALLER THAN ITS CELL, so two neighbours have clear space
	// between them. A diamond of touching boxes reads as a grid.
	TestTrue(TEXT("a city is narrower than the space between two of them"),
			 UCataclysmEmpireMapLayout::CityWidthPx
			 < UCataclysmEmpireMapLayout::CellWidthPx);
	TestTrue(TEXT("and shorter than the space between two rows"),
			 UCataclysmEmpireMapLayout::CityHeightPx
			 < UCataclysmEmpireMapLayout::CellHeightPx);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLayoutFitTest,
	"Cataclysm.EmpireScreen.TheWholeDiamondFitsWhateverPanelItIsGiven",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLayoutFitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireScreenTest;

	// A PANEL EXACTLY BIG ENOUGH IS A SCALE OF ONE.
	TestEqual(TEXT("a panel exactly big enough draws at full size"),
			  UCataclysmEmpireMapLayout::ScaleToFit(SnugPanel()), 1.0f, 0.001f);

	// HALF THE ROOM IS HALF THE SIZE. Hand-worked: the diamond is 1300 by 570
	// and the margins take 48 off each axis, so a panel of 698 by 333 leaves 650
	// by 285, which is exactly half of each.
	TestEqual(TEXT("half the room draws at half the size"),
			  UCataclysmEmpireMapLayout::ScaleToFit(FVector2D(698.0, 333.0)),
			  0.5f, 0.001f);

	// A HUGE PANEL DOES NOT DRAW A HUGE DIAMOND. The sizes are what a city is
	// meant to be read at; drawing one larger gains nothing because the words
	// inside it are already fully visible.
	TestEqual(TEXT("a panel with room to spare still draws at full size"),
			  UCataclysmEmpireMapLayout::ScaleToFit(FVector2D(4000.0, 3000.0)),
			  UCataclysmEmpireMapLayout::LargestScale, 0.001f);

	// AND THE SMALLER OF THE TWO AXES WINS, so the diamond fits both ways.
	// Wide and short: the height is what binds.
	const FVector2D WideAndShort(4000.0, 333.0);
	TestEqual(TEXT("a wide, short panel is bound by its height"),
			  UCataclysmEmpireMapLayout::ScaleToFit(WideAndShort), 0.5f, 0.001f);

	const FVector2D TallAndNarrow(698.0, 3000.0);
	TestEqual(TEXT("a tall, narrow panel is bound by its width"),
			  UCataclysmEmpireMapLayout::ScaleToFit(TallAndNarrow), 0.5f, 0.001f);

	// A PANEL SMALLER THAN ITS OWN MARGINS ANSWERS THE FLOOR, not zero and not a
	// negative. It happens while a screen is being laid out and before Slate has
	// given it a size.
	TestEqual(TEXT("a panel of no size answers the smallest scale"),
			  UCataclysmEmpireMapLayout::ScaleToFit(FVector2D::ZeroVector),
			  UCataclysmEmpireMapLayout::SmallestScale, 0.001f);
	TestEqual(TEXT("and so does a nonsensical negative one"),
			  UCataclysmEmpireMapLayout::ScaleToFit(FVector2D(-100.0, -100.0)),
			  UCataclysmEmpireMapLayout::SmallestScale, 0.001f);

	TestTrue(TEXT("the smallest scale is above zero, so 25 cities can never "
				  "land on one point"),
			 UCataclysmEmpireMapLayout::SmallestScale > 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLayoutPositionTest,
	"Cataclysm.EmpireScreen.ThePillarSitsInTheMiddleAndTheRimAtThePoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLayoutPositionTest::RunTest(const FString& Parameters)
{
	const FVector2D Panel(1200.0, 800.0);

	// THE PILLAR IS AT (0,0) AND LANDS IN THE MIDDLE ACROSS, with the diamond's top at the panel's top margin, whatever the
	// scale. It is the thing the whole map is about. NOT IN THE MIDDLE DOWN, since 2027-01-01: the line under the map takes its room
	// from the panel, and the map must stay where it is when that line grows.
	for (const float Scale : { 0.25f, 0.5f, 1.0f })
	{
		const FVector2D Pillar = UCataclysmEmpireMapLayout::PositionFor(0, 0, Scale, Panel);
		TestEqual(FString::Printf(TEXT("at a scale of %.2f the Pillar is in the middle across"), Scale), Pillar.X, Panel.X * 0.5, 0.01);
		TestEqual(FString::Printf(TEXT("at a scale of %.2f the diamond begins a margin under the panel's top"), Scale),
				  Pillar.Y - UCataclysmEmpireMapLayout::DiamondSize().Y * Scale * 0.5,
				  static_cast<double>(UCataclysmEmpireMapLayout::FitMarginPx), 0.01);
		TestEqual(FString::Printf(TEXT("**at a scale of %.2f it stays there in a panel 200 less tall**"), Scale),
				  UCataclysmEmpireMapLayout::PositionFor(0, 0, Scale, Panel - FVector2D(0.0, 200.0)), Pillar);
	}
	const FVector2D Fits(3000.0, 500.0);
	TestEqual(TEXT("in a panel the diamond just fits, it is the middle down as well"),
			  UCataclysmEmpireMapLayout::PositionFor(0, 0, UCataclysmEmpireMapLayout::ScaleToFit(Fits), Fits).Y, Fits.Y * 0.5, 0.01);
	const FVector2D Centre = UCataclysmEmpireMapLayout::PositionFor(0, 0, 1.0f, Panel);

	// THE ROW GROWS DOWNWARDS AND THE COLUMN RIGHTWARDS, which is what turns the
	// taxicab ball into a diamond rather than a square.
	const FVector2D Top = UCataclysmEmpireMapLayout::PositionFor(-3, 0, 1.0f, Panel);
	const FVector2D Bottom = UCataclysmEmpireMapLayout::PositionFor(3, 0, 1.0f, Panel);
	const FVector2D Left = UCataclysmEmpireMapLayout::PositionFor(0, -3, 1.0f, Panel);
	const FVector2D Right = UCataclysmEmpireMapLayout::PositionFor(0, 3, 1.0f, Panel);

	TestTrue(TEXT("the Outpost at row -3 is above the Pillar"), Top.Y < Centre.Y);
	TestTrue(TEXT("and directly above it"),
			 FMath::IsNearlyEqual(Top.X, Centre.X, 0.01));
	TestTrue(TEXT("the Outpost at row 3 is below"), Bottom.Y > Centre.Y);
	TestTrue(TEXT("the Outpost at column -3 is to the left"), Left.X < Centre.X);
	TestTrue(TEXT("and level with the Pillar"),
			 FMath::IsNearlyEqual(Left.Y, Centre.Y, 0.01));
	TestTrue(TEXT("and the one at column 3 to the right"), Right.X > Centre.X);

	// THE FOUR POINTS ARE THE SAME DISTANCE OUT AS EACH OTHER, which is what
	// makes it a diamond rather than a kite.
	TestEqual(TEXT("the top and bottom points are equally far out"),
			  Centre.Y - Top.Y, Bottom.Y - Centre.Y, 0.01);
	TestEqual(TEXT("and so are the left and right"),
			  Centre.X - Left.X, Right.X - Centre.X, 0.01);

	// HAND-WORKED: three cells at 140 across and 92 down.
	TestEqual(TEXT("the rightmost Outpost is three cells out"),
			  Right.X - Centre.X,
			  3.0 * UCataclysmEmpireMapLayout::CellWidthPx, 0.01);
	TestEqual(TEXT("and the topmost three rows up"),
			  Centre.Y - Top.Y,
			  3.0 * UCataclysmEmpireMapLayout::CellHeightPx, 0.01);

	// HALVING THE SCALE HALVES THE DISTANCE FROM THE MIDDLE, so zooming out
	// really does show a smaller map rather than the same one cropped.
	const FVector2D HalfRight =
		UCataclysmEmpireMapLayout::PositionFor(0, 3, 0.5f, Panel);
	TestEqual(TEXT("at half the scale a city is half as far from the middle"),
			  HalfRight.X - Centre.X, (Right.X - Centre.X) * 0.5, 0.01);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLayoutNoOverlapTest,
	"Cataclysm.EmpireScreen.EveryCityFitsThePanelAndNoTwoOverlap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLayoutNoOverlapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireScreenTest;

	UCataclysmEmpireMap* Map = MakeMap();

	// THREE PANELS, INCLUDING ONE THAT IS THE WRONG SHAPE. A layout that only
	// worked on the panel it was designed against would come apart the first
	// time somebody resized the window.
	const FVector2D Panels[] = {
		SnugPanel(),
		FVector2D(1600.0, 900.0),
		FVector2D(700.0, 1200.0),
	};

	for (const FVector2D& Panel : Panels)
	{
		const float Scale = UCataclysmEmpireMapLayout::ScaleToFit(Panel);
		const FVector2D Box = UCataclysmEmpireMapLayout::CitySize(Scale);

		TArray<FVector2D> Placed;

		for (const FCataclysmCity& City : Map->Cities)
		{
			const FVector2D At = UCataclysmEmpireMapLayout::PositionFor(
				City.R, City.C, Scale, Panel);

			// A CITY IS PLACED BY ITS CENTRE, so half its box hangs off each
			// side of the point it was given.
			const FVector2D Least = At - Box * 0.5;
			const FVector2D Most = At + Box * 0.5;

			TestTrue(FString::Printf(
				TEXT("on a %.0f by %.0f panel, %s is inside the left and top "
					 "edges"), Panel.X, Panel.Y, *City.Name),
				Least.X >= -0.01 && Least.Y >= -0.01);
			TestTrue(FString::Printf(
				TEXT("on a %.0f by %.0f panel, %s is inside the right and bottom "
					 "edges"), Panel.X, Panel.Y, *City.Name),
				Most.X <= Panel.X + 0.01 && Most.Y <= Panel.Y + 0.01);

			Placed.Add(At);
		}

		if (!TestEqual(TEXT("all twenty-five were placed"), Placed.Num(), 25))
		{
			return false;
		}

		// NO TWO BOXES TOUCH. Two rectangles miss each other when they are clear
		// on either axis. A map where two cities overlapped would be unclickable
		// and unreadable in exactly the places that matter most.
		for (int32 A = 0; A < Placed.Num(); ++A)
		{
			for (int32 B = A + 1; B < Placed.Num(); ++B)
			{
				const FVector2D Gap = (Placed[A] - Placed[B]).GetAbs();

				TestTrue(FString::Printf(
					TEXT("on a %.0f by %.0f panel, %s and %s do not overlap"),
					Panel.X, Panel.Y, *Map->Cities[A].Name, *Map->Cities[B].Name),
					Gap.X >= Box.X - 0.01 || Gap.Y >= Box.Y - 0.01);
			}
		}
	}

	return true;
}

// ---------------------------------------------------------------------------
// What a city says
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLayoutMarkTest,
	"Cataclysm.EmpireScreen.ACityReadsAsSealedExposedOrFallen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLayoutMarkTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireScreenTest;

	UCataclysmEmpireMap* Map = MakeMap();

	// THREE STATES AND NOT TWO. "Cannot be attacked yet" is the empire's whole
	// structure, and a player who cannot see which cities are exposed cannot
	// make the only decision the strategy layer asks of them.
	//
	// AT THE START, THE TWELVE RIM OUTPOSTS ARE EXPOSED AND NOTHING ELSE IS.
	int32 Exposed = 0;
	int32 Sealed = 0;

	for (const FCataclysmCity& City : Map->Cities)
	{
		const ECataclysmCityMark Mark =
			UCataclysmEmpireMapLayout::MarkFor(Map, City.CityId);

		TestFalse(FString::Printf(TEXT("%s has not fallen"), *City.Name),
				  Mark == ECataclysmCityMark::Fallen);

		if (Mark == ECataclysmCityMark::Exposed)
		{
			++Exposed;
			TestEqual(FString::Printf(TEXT("%s is on the rim"), *City.Name),
					  City.Ring(), UCataclysmEmpireMap::Radius);
		}
		else
		{
			++Sealed;
		}
	}

	TestEqual(TEXT("twelve cities read as exposed"), Exposed, 12);
	TestEqual(TEXT("and thirteen as sealed"), Sealed, 13);

	// A CITY THAT FALLS READS AS FALLEN, and the one behind it becomes exposed.
	Map->Fall(0);

	TestTrue(TEXT("the fallen Outpost reads as fallen"),
			 UCataclysmEmpireMapLayout::MarkFor(Map, 0)
			 == ECataclysmCityMark::Fallen);
	TestTrue(TEXT("the Bulwark behind it now reads as exposed"),
			 UCataclysmEmpireMapLayout::MarkFor(Map, 2)
			 == ECataclysmCityMark::Exposed);
	TestTrue(TEXT("and a Bulwark elsewhere still reads as sealed"),
			 UCataclysmEmpireMapLayout::MarkFor(Map, 5)
			 == ECataclysmCityMark::Sealed);

	// THE SCREEN AGREES WITH THE GAME. `IsExposed` is what decides where a surge
	// can land, so a screen that decided differently would be showing the player
	// a rule the game does not obey.
	for (const FCataclysmCity& City : Map->Cities)
	{
		const bool bScreenSaysExposed =
			UCataclysmEmpireMapLayout::MarkFor(Map, City.CityId)
			== ECataclysmCityMark::Exposed;

		TestEqual(FString::Printf(
			TEXT("%s reads as exposed exactly when the map says it is"),
			*City.Name),
			bScreenSaysExposed, Map->IsExposed(City.CityId));
	}

	// A MAP THAT IS NOT THERE ANSWERS SEALED rather than reading through null.
	TestTrue(TEXT("no map reads as sealed"),
			 UCataclysmEmpireMapLayout::MarkFor(nullptr, 0)
			 == ECataclysmCityMark::Sealed);
	TestTrue(TEXT("and so does a city that does not exist"),
			 UCataclysmEmpireMapLayout::MarkFor(Map, 999)
			 == ECataclysmCityMark::Sealed);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLayoutLabelTest,
	"Cataclysm.EmpireScreen.ACitysBoxSaysItsTierAndWhatIsLeftOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLayoutLabelTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireScreenTest;

	UCataclysmEmpireMap* Map = MakeMap();

	// AN INTACT CITY IS AT ITS FULL SHARE.
	TestEqual(TEXT("an untouched Outpost"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, 0),
			  FString(TEXT("Outpost 100%")));
	TestEqual(TEXT("an untouched Bulwark"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, 2),
			  FString(TEXT("Bulwark 100%")));
	TestEqual(TEXT("an untouched Sanctuary"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, 6),
			  FString(TEXT("Sanctuary 100%")));
	TestEqual(TEXT("and the Pillar"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, Map->PillarId),
			  FString(TEXT("Pillar 100%")));

	// THE SHARE AND NOT THE NUMBER. A Sanctuary has 8,000 defence and an Outpost
	// 1,000, so the raw figures cannot be compared by eye and what a player has
	// to decide is which city is closest to falling. A quarter off each reads
	// the same on both.
	Map->Bite(0, 0.25f, 0.0f);
	Map->Bite(6, 0.25f, 0.0f);

	TestEqual(TEXT("an Outpost a quarter down"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, 0),
			  FString(TEXT("Outpost 75%")));
	TestEqual(TEXT("and a Sanctuary a quarter down read the same"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, 6),
			  FString(TEXT("Sanctuary 75%")));

	// A CITY WITH ALMOST NOTHING LEFT NEVER READS AS NOTHING. A player told a
	// city is at 0% would stop defending it, and a city at 0.4% is still
	// standing and still savable.
	Map->Bite(1, 0.996f, 0.0f);

	TestEqual(TEXT("a city with a fraction of a percent left reads as 1%"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, 1),
			  FString(TEXT("Outpost 1%")));
	TestFalse(TEXT("and it has not fallen"), Map->Find(1)->bFallen);

	// AND A FALLEN CITY SAYS SO RATHER THAN SAYING 0%.
	Map->Fall(3);
	TestEqual(TEXT("a fallen Outpost"),
			  UCataclysmEmpireMapLayout::CityLabel(Map, 3),
			  FString(TEXT("Outpost lost")));

	// AND AN ERASED ONE SAYS THAT INSTEAD, since 2026-12-30: a lost city can be retaken and an erased one cannot.
	TestTrue(TEXT("set-up: ten Void stacks erase city 5"), Map->AddVoidStacks(5, 10));
	TestTrue(TEXT("an erased city says it is erased"),
			 UCataclysmEmpireMapLayout::CityLabel(Map, 5).EndsWith(TEXT(" erased")));

	TestEqual(TEXT("no map gives no label"),
			  UCataclysmEmpireMapLayout::CityLabel(nullptr, 0), FString());

	// AND EVERY LABEL IS ONE OF FOUR SHAPES, whatever the city. That is worth
	// pinning because it is what the measurement test enumerates: a fifth shape
	// would need measuring too and this is what would notice it appearing.
	//
	// WHETHER THEY FIT IS MEASURED SOMEWHERE ELSE, in
	// `EveryCityLabelMeasuresNarrowerThanItsBox`, and it has to be measured
	// rather than reasoned about. Issue #1089 was caused by reasoning about it:
	// "Sanctuary 100%" has the most CHARACTERS of any label here and "Outpost
	// 100%" is the widest in PIXELS, by 17 of them. Counting characters is not
	// measuring text.
	TSet<FString> Shapes;

	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		UCataclysmEmpireMap* Fresh = MakeMap();

		for (const FCataclysmCity& City : Fresh->Cities)
		{
			if (Pass == 1)
			{
				Fresh->Fall(City.CityId);
			}

			Shapes.Add(UCataclysmEmpireMapLayout::CityLabel(Fresh, City.CityId));
		}
	}

	// FOUR TIERS, EACH STANDING AT FULL DEFENCE OR LOST. Nothing was bitten
	// above except cities 0, 1 and 6, whose three labels make it seven.
	TestTrue(FString::Printf(
		TEXT("the screen produced %d distinct labels"), Shapes.Num()),
		Shapes.Num() <= 12);

	for (const FString& Shape : Shapes)
	{
		TestTrue(FString::Printf(TEXT("\"%s\" names a tier"), *Shape),
				 Shape.StartsWith(TEXT("Outpost"))
				 || Shape.StartsWith(TEXT("Bulwark"))
				 || Shape.StartsWith(TEXT("Sanctuary"))
				 || Shape.StartsWith(TEXT("Pillar")));

		TestTrue(FString::Printf(
			TEXT("\"%s\" then says what is left of it"), *Shape),
			Shape.EndsWith(TEXT("%")) || Shape.EndsWith(TEXT("lost")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLabelScaleTest,
	"Cataclysm.EmpireScreen.TheWordsInACityBoxAreAskedToShrinkWithTheBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLabelScaleTest::RunTest(const FString& Parameters)
{
	// WHAT THIS CANNOT CHECK IS THE ARITHMETIC ITSELF. A choice button in a
	// headless test has no Widget Blueprint, so `ChoiceLabel` is null: there is
	// no font to read a designed size from and none to write a scaled size into.
	// `LabelPoints` answers 0 and would answer 0 whatever `SetLabelScale` did.
	//
	// SO WHAT IS CHECKED IS THAT ASKING IS SAFE, THAT THE FLOOR IS SANE, AND
	// THAT THE SCREEN ASKS FOR THE SAME SCALE IT DRAWS THE BOX AT. Whether the
	// words then fit is issue #1089's acceptance criterion and somebody has to
	// look.
	UCataclysmChoiceButton* Button = NewObject<UCataclysmChoiceButton>();
	if (!TestNotNull(TEXT("a choice button was created"), Button))
	{
		return false;
	}

	TestEqual(TEXT("with no label to measure"), Button->LabelPoints(), 0);

	// SAFE TO CALL BEFORE THE WIDGET IS CONSTRUCTED, which is when the empire
	// overview calls it: the screen makes these and describes them in one
	// breath, before Slate has built anything.
	Button->SetLabelScale(0.5f);
	Button->SetLabelScale(1.0f);
	Button->SetLabelScale(0.0f);
	Button->SetLabelScale(-3.0f);

	TestEqual(TEXT("and none of that produced a label"), Button->LabelPoints(), 0);

	// THE FLOOR IS BELOW THE SIZE THE BLUEPRINT GIVES AND ABOVE NOTHING. A floor
	// at or above the designed 16 would mean the words never shrank at all, and
	// one at nothing would let a small panel ask for a font of no size.
	TestTrue(TEXT("the smallest label size is above nothing"),
			 UCataclysmChoiceButton::SmallestLabelPoints > 0);
	TestTrue(TEXT("and below the 16 points the Widget Blueprint gives"),
			 UCataclysmChoiceButton::SmallestLabelPoints < 16);

	// AND THE SCALE THE SCREEN HANDS THE BUTTON IS THE SCALE IT DRAWS THE BOX
	// AT, which is the whole point: at half the size the box holds exactly the
	// words it held at full size.
	const FVector2D Panel(698.0, 333.0);
	const float Scale = UCataclysmEmpireMapLayout::ScaleToFit(Panel);

	TestEqual(TEXT("a half-size panel draws at half scale"), Scale, 0.5f, 0.001f);
	TestEqual(TEXT("so the box is half as wide"),
			  UCataclysmEmpireMapLayout::CitySize(Scale).X,
			  UCataclysmEmpireMapLayout::CityWidthPx * 0.5, 0.01);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLabelFitsTest,
	"Cataclysm.EmpireScreen.EveryCityLabelMeasuresNarrowerThanItsBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLabelFitsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireScreenTest;

	// MEASURED RATHER THAN ESTIMATED, AND THAT IS THE POINT OF THIS TEST.
	// Issue #1089 happened because the box width was chosen against an ESTIMATE
	// of how wide "Sanctuary 100%" is. Slate can measure it, so nothing here has
	// to guess -- and the estimate was wrong twice over: "Outpost 100%" is the
	// widest label despite having fewer characters, and a font at half the points
	// is more than half as wide.
	if (!FSlateApplication::IsInitialized()
		|| !FSlateApplication::Get().GetRenderer())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no Slate renderer, so no font can be measured; that every "
				 "label names a tier and says what is left of it is still "
				 "checked by ACitysBoxSaysItsTierAndWhatIsLeftOfIt, but whether "
				 "any of them FITS is not checked at all"));
		return true;
	}

	const TSharedRef<FSlateFontMeasure> Measure =
		FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	// THE FONT THE WIDGET BLUEPRINT ACTUALLY STARTS FROM. A text block's default
	// font is what `WBP_ChoiceButton` has, because
	// `tools/generate_interface_assets.py` changes only its size, to 16.
	const UTextBlock* Probe = NewObject<UTextBlock>();
	if (!TestNotNull(TEXT("a text block was created to read its default font"),
					 Probe))
	{
		return false;
	}

	const FSlateFontInfo DesignedFont = Probe->GetFont();
	const int32 DesignedPoints = 16;

	// WHAT THE BUTTON ITSELF TAKES, left and right, before the words start. A
	// stated allowance rather than a measurement: it comes from the button
	// style in the Widget Blueprint, which this test has no route to. Generous
	// on purpose, because being generous is the safe direction for a fit.
	//
	// IT DOES NOT SCALE, AND THAT IS WHY SMALL SCALES CANNOT FIT. The box gets
	// smaller and this does not, so it eats a growing share of what is left.
	const float PaddingAllowancePx = 16.0f;

	// Every label the screen can produce, gathered rather than written out, so a
	// fifth tier or a changed format is measured too.
	TSet<FString> Labels;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		UCataclysmEmpireMap* Map = MakeMap();
		for (const FCataclysmCity& City : Map->Cities)
		{
			if (Pass == 1)
			{
				Map->Fall(City.CityId);
			}
			Labels.Add(UCataclysmEmpireMapLayout::CityLabel(Map, City.CityId));
		}
	}

	// AND THE ONES DRAWN SMALLER, since 2026-12-30: a city that holds Void stacks, whose second line says how many, and an
	// erased one. Each line of the two is measured on its own.
	TSet<FString> SmallLabels;
	UCataclysmEmpireMap* Marked = MakeMap();
	UCataclysmEmpireMap* Erased = MakeMap();
	for (const FCataclysmCity& City : Marked->Cities)
	{
		Marked->AddVoidStacks(City.CityId, 9);
		Erased->AddVoidStacks(City.CityId, 10);
		TArray<FString> Lines;
		(UCataclysmEmpireMapLayout::CityLabel(Marked, City.CityId) + UCataclysmEmpireMapLayout::VoidMark(Marked, City.CityId))
			.ParseIntoArray(Lines, TEXT("\n"));
		SmallLabels.Append(Lines);
		SmallLabels.Add(UCataclysmEmpireMapLayout::CityLabel(Erased, City.CityId));
	}

	// AND THE LINE THAT COUNTS A CITY'S DUNGEONS, of eights, the widest digit: more of both than a run has shown.
	SmallLabels.Add(TEXT("88 dungeons, 88 days"));

	TestTrue(TEXT("there are labels to measure"), Labels.Num() > 0 && SmallLabels.Num() > 0);

	// THE SAME ARITHMETIC THE BUTTON DOES. See
	// `UCataclysmChoiceButton::RefreshDisplay`: the font size is the designed
	// size times the scale, rounded DOWN, and never below the floor.
	auto NeededAt = [&](const FString& Text, float Scale)
	{
		FSlateFontInfo Font = DesignedFont;
		Font.Size = FMath::Max(
			UCataclysmChoiceButton::SmallestLabelPoints,
			FMath::FloorToInt(DesignedPoints * Scale));

		return static_cast<float>(Measure->Measure(Text, Font).X)
			+ PaddingAllowancePx;
	};

	// ---- every label fits at full size -------------------------------------
	//
	// THIS IS THE ONE THAT MATTERS, because the section below pins that a real
	// window draws at full size.
	float Worst = 0.0f;
	FString WorstLabel;

	for (const FString& Text : Labels)
	{
		const float Needed = NeededAt(Text, 1.0f);
		const float Room = UCataclysmEmpireMapLayout::CityWidthPx;

		TestTrue(FString::Printf(
			TEXT("at full size, \"%s\" needs %.0f pixels and its box is %.0f "
				 "wide"), *Text, Needed, Room),
			Needed <= Room);

		if (Needed / Room > Worst)
		{
			Worst = Needed / Room;
			WorstLabel = Text;
		}
	}

	for (const FString& Text : SmallLabels)
	{
		const float Needed = NeededAt(Text, UCataclysmEmpireMapLayout::TwoLineLabelShare);
		TestTrue(FString::Printf(TEXT("a marked or erased city's \"%s\" needs %.0f pixels of %.0f"), *Text, Needed,
								 UCataclysmEmpireMapLayout::CityWidthPx),
				 Needed <= UCataclysmEmpireMapLayout::CityWidthPx);
	}

	// AND THREE LINES OF THE SMALLER WORDS FIT THE BOX'S HEIGHT: the city, its dungeons and its Void stacks.
	{
		FSlateFontInfo Font = DesignedFont;
		Font.Size = FMath::FloorToInt(DesignedPoints * UCataclysmEmpireMapLayout::TwoLineLabelShare);
		const float Tall = 3.0f * static_cast<float>(Measure->GetMaxCharacterHeight(Font));
		TestTrue(FString::Printf(TEXT("three lines are %.0f pixels tall and the box %.0f"), Tall, UCataclysmEmpireMapLayout::CityHeightPx),
				 Tall <= UCataclysmEmpireMapLayout::CityHeightPx);
	}

	AddInfo(FString::Printf(
		TEXT("the widest label is \"%s\", filling %.0f%% of its box at full "
			 "size"), *WorstLabel, Worst * 100.0f));

	// NO ASSERTION ON HOW MUCH ROOM IS LEFT, only on whether it fits. Measured on
	// 2026-08-31 the widest label fills 98% of its box, which is tight -- but
	// every label's own fit is asserted above and would fail the moment one
	// stopped fitting, so a threshold on the margin would be a preference
	// dressed as a requirement.

	// ---- and a real window draws at full size ------------------------------
	//
	// THE PANEL THE PROJECT OWNER'S SCREEN GIVES, measured in the game's own picture at 2560 by 1080 on 2027-01-01
	// (`Cataclysm.EmpireMapShots`): 2464 by 822 under two lines of header and over three lines of detail, each of them 26 tall.
	// The canvas gets whatever height those labels leave, and the detail is longest for a city that more than
	// `DetailDungeonsNamed` dungeons stand on: its own line, theirs, and how many more there are. The engine scales the
	// screens so that the shorter side of any window counts 1080. Until that day this was 1852 by 528, worked back from a
	// screenshot of 2026-08-31, which the 456 pixels of a map with lower boxes fitted.
	const double DetailLines = UCataclysmEmpireMapLayout::DetailDungeonsNamed + 2;
	const FVector2D RealPanel(2464.0, 822.0 - 26.0 * (DetailLines - 3.0));
	const float RealScale = UCataclysmEmpireMapLayout::ScaleToFit(RealPanel);

	AddInfo(FString::Printf(
		TEXT("a %.0f by %.0f panel draws the map at a scale of %.2f"),
		RealPanel.X, RealPanel.Y, RealScale));

	TestEqual(TEXT("the panel a real window gives draws the map at full size, "
				   "which is where the words fit"),
			  RealScale, UCataclysmEmpireMapLayout::LargestScale, 0.001f);

	// ---- and below full size the words are cut -----------------------------
	//
	// SAID OUT LOUD RATHER THAN LEFT TO BE DISCOVERED. Scaling the words helps
	// and cannot be enough: the button's padding does not scale, and a font at
	// half the points is more than half as wide. A panel shorter than the one
	// above draws a map whose labels are cut, and the line under the map is what
	// carries them. Issue #1089.
	float SmallestFitting = 1.0f;

	for (float Scale = 1.0f; Scale >= 0.3f; Scale -= 0.05f)
	{
		bool bAllFit = true;
		for (const FString& Text : Labels)
		{
			bAllFit = bAllFit
				&& NeededAt(Text, Scale)
					<= UCataclysmEmpireMapLayout::CitySize(Scale).X;
		}

		if (!bAllFit)
		{
			break;
		}

		SmallestFitting = Scale;
	}

	AddInfo(FString::Printf(
		TEXT("every label still fits down to a scale of %.2f, and is cut below "
			 "it"), SmallestFitting));

	TestTrue(FString::Printf(
		TEXT("a real window's scale of %.2f is at or above the %.2f the words "
			 "need"), RealScale, SmallestFitting),
		RealScale >= SmallestFitting - 0.001f);

	return true;
}

// ---------------------------------------------------------------------------
// Where a run lives
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireGameInstanceTest,
	"Cataclysm.EmpireScreen.TheGameInstanceHoldsOneRunAtATime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireGameInstanceTest::RunTest(const FString& Parameters)
{
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();

	// NULL RATHER THAN AN EMPTY RUN, so "no run has been started" and "a run in
	// which no day has passed yet" are different states. They are: the second
	// has its opening wave standing (issue #2733; until then, a surge due).
	TestNull(TEXT("a fresh game instance holds no run"), Instance->EmpireRun.Get());

	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* First = Instance->BeginEmpireRun(7);

	if (!TestNotNull(TEXT("a run can be started"), First))
	{
		return false;
	}

	TestTrue(TEXT("and it is the one the instance holds"),
			 Instance->EmpireRun.Get() == First);
	TestEqual(TEXT("on day 0"), First->Day(), 0);
	TestEqual(TEXT("with an intact empire"), First->Map->FallenCityCount(), 0);

	First->AdvanceDays(300);
	const FString AfterThreeHundred = First->Map->Render();

	// EVERY DUNGEON THAT STANDS, BY KIND, SUB-TYPE, FLOORS, CITY AND THE DAY IT CAME, since 2027-01-01: with 24 dungeons a
	// surge and nobody clearing one, every city but the Pillar has fallen after three hundred days for either seed, so
	// the map's picture is the same for both seeds and only what stands on it tells them apart.
	const auto StandingOn = [](const UCataclysmEmpireRun& Run)
	{
		FString Text;
		for (const FCataclysmDungeon& Each : Run.Dungeons)
		{
			Text += FString::Printf(TEXT("%d/%d, %d floors on %d since %d; "), static_cast<int32>(Each.Type),
									static_cast<int32>(Each.SubType), Each.Floors, Each.CityId, Each.SpawnedDay);
		}
		return Text;
	};
	const FString StandingAfterThreeHundred = StandingOn(*First);

	// THE SAME SEED GIVES THE SAME EMPIRE, which is what makes a bug worth
	// reporting: a person can say which seed it happened on.
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* Same = Instance->BeginEmpireRun(7);
	Same->AdvanceDays(300);

	TestEqual(TEXT("the same seed gives the same empire three hundred days in"),
			  Same->Map->Render(), AfterThreeHundred);
	TestEqual(TEXT("with the same dungeons on it"), StandingOn(*Same), StandingAfterThreeHundred);

	// AND STARTING ONE THROWS THE LAST AWAY. A second run begins on day 0
	// rather than continuing where the first had reached.
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten3; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* Other = Instance->BeginEmpireRun(8);
	TestEqual(TEXT("a run started after another begins on day 0"),
			  Other->Day(), 0);
	TestEqual(TEXT("with an intact empire"),
			  Other->Map->FallenCityCount(), 0);

	Other->AdvanceDays(300);
	TestNotEqual(TEXT("and a different seed gives a different empire"), StandingOn(*Other), StandingAfterThreeHundred);

	// THE LETHALITY MODE AND THE ESCALATION REACH THE SCHEDULE.
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten4; // Issue #2928: the Cataclysms this run faces are named.
	UCataclysmEmpireRun* Heretic = Instance->BeginEmpireRun(
		1, ECataclysmSurgeMode::Accelerating, /*Heretic*/ 2);

	TestTrue(TEXT("an accelerating run escalates"),
			 Heretic->Surges->Mode == ECataclysmSurgeMode::Accelerating);
	// ITS OPENING WAVE HAS LANDED, on day 0: 24 since 2027-01-01, and 24 x 1.25 = 30 on Heretic, the most one surge
	// brings. The next surge is the second, 24 again.
	TestEqual(TEXT("and a Heretic run opens with thirty dungeons rather than twenty-four"),
			  Heretic->DungeonCount(), 30);
	TestEqual(TEXT("and its next surge brings 24 x 1.25 = 30"),
			  Heretic->Surges->DungeonsInNextSurge(), 30);

	// `GetOrBeginEmpireRun` KEEPS WHAT IS THERE. It is what a console command
	// asking to see the empire calls, and it must not restart a campaign.
	TestTrue(TEXT("asking for the run again gives the same one"),
			 Instance->GetOrBeginEmpireRun() == Heretic);

	// AND STARTS ONE WHEN THERE IS NONE.
	UCataclysmGameInstance* Empty = NewObject<UCataclysmGameInstance>();
	TestNotNull(TEXT("asking an empty instance starts a run"),
				Empty->GetOrBeginEmpireRun());
	TestNotNull(TEXT("which it then holds"), Empty->EmpireRun.Get());

	// NOTHING TO ASK ANSWERS NOTHING, rather than reading through null.
	TestNull(TEXT("no world context gives no run"),
			 UCataclysmGameInstance::EmpireRunFor(nullptr));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireWidgetRunTest,
	"Cataclysm.EmpireScreen.TheScreenShowsTheRunItIsGivenAndSurvivesHavingNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireWidgetRunTest::RunTest(const FString& Parameters)
{
	// THE WIDGET WITH NO BLUEPRINT AT ALL, which is every widget in a headless
	// test: every `BindWidget` property is null and it draws nothing. What can
	// be checked is which run it decided to show and that it does not fall over
	// without one. `UCataclysmPassiveTreeWidget` is in the same position.
	UCataclysmEmpireMapWidget* Screen = NewObject<UCataclysmEmpireMapWidget>();
	if (!TestNotNull(TEXT("the screen was created"), Screen))
	{
		return false;
	}

	TestNull(TEXT("with no run to show"), Screen->ShownRun());

	// REFRESHING WITH NOTHING TO SHOW MUST NOT FALL OVER. It is the state the
	// screen is in the moment it is created, before anything has been handed to
	// it.
	Screen->Refresh();
	TestEqual(TEXT("and no city is drawn"), Screen->CityCount(), 0);

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten5; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(3);

	Screen->SetRunForTests(Run);
	TestTrue(TEXT("the run it is given is the run it shows"),
			 Screen->ShownRun() == Run);

	Screen->SetPanelSizeForTests(FVector2D(1600.0, 900.0));
	Screen->Refresh();

	// STILL NO CITIES, AND THAT IS THE HEADLESS CASE RATHER THAN A FAULT. The
	// boxes go on `MapCanvas`, which is a `BindWidget` and is null without a
	// Widget Blueprint. Where they WOULD go is `UCataclysmEmpireMapLayout`, and
	// that is covered above.
	TestEqual(TEXT("no boxes are made without a Widget Blueprint"),
			  Screen->CityCount(), 0);
	TestEqual(TEXT("and the day it drew for is the run's"),
			  Screen->ShownDay(), Run->Day());

	Run->AdvanceDays(150);
	Screen->Refresh();
	TestEqual(TEXT("after a hundred and fifty days it draws for day 150"),
			  Screen->ShownDay(), 150);

	return true;
}

// ---------------------------------------------------------------------------
// What the player has achieved -- issue #1324 slice 5
// ---------------------------------------------------------------------------

/**
 * The screen's one line about what the PLAYER has done.
 *
 * WHY IT IS WORTH A TEST OF ITS OWN. Everything else the empire screen says
 * describes the empire's decline: the day, the cities lost, the dungeons
 * standing, the next surge. `ProgressLine` is the only part of it that describes
 * progress, and a count of Quest dungeons cleared is often one, so the plural is
 * a real case rather than pedantry. Its words are "Quest dungeons cleared" and
 * not "quest objectives" since issue #2800.
 *
 * IT IS ON THE LAYOUT CLASS SO THAT IT CAN BE READ BACK. The widget's
 * `StatusLabel` is a `BindWidget` and is null in a headless test, so a string
 * built inside `WriteStatus` would be uncoverable -- which is the reason this
 * whole class exists.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireProgressLineTest,
	"Cataclysm.EmpireScreen.TheScreenSaysWhatThePlayerHasClearedAndEarned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireProgressLineTest::RunTest(const FString& Parameters)
{
	// NO RUN AT ALL SAYS NOTHING. A screen with no run already says so in its
	// own words, and "No dungeons cleared yet" beside it would read as a run
	// that had begun and achieved nothing.
	TestEqual(TEXT("no run says nothing"),
			  UCataclysmEmpireMapLayout::ProgressLine(nullptr), FString());

	// A RUN THAT HAS NOT BEGUN EITHER. `Begin` is what builds the map, so a
	// freshly constructed run object is the same case.
	UCataclysmEmpireRun* NotStarted = NewObject<UCataclysmEmpireRun>();
	TestEqual(TEXT("a run that has not begun says nothing"),
			  UCataclysmEmpireMapLayout::ProgressLine(NotStarted), FString());

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten6; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);

	// THE CATACLYSM CLAUSE ON THE END of every line below is issue #1324 slice
	// 6c's: `Begin(7)` is tier 1, so the run faces one Cataclysm and the boss
	// opens when that one is finished. The counters set below do not finish it:
	// a Cataclysm is finished by `QuestObjectivesByCataclysm`, which only a
	// quest clear raises, and `Cataclysm.BossOnTheMap.` covers that clause.
	const FString Tail = TEXT(", 0 of 1 Cataclysm finished; its boss dungeon opens when it is finished");

	TestEqual(TEXT("a fresh run has cleared nothing and earned nothing"),
			  UCataclysmEmpireMapLayout::ProgressLine(Run),
			  FString(TEXT("No dungeons cleared yet, no Quest dungeons cleared")) + Tail);

	// THE COUNTERS ARE SET DIRECTLY HERE, AND THAT IS THE POINT OF THIS TEST.
	// Whether they are RAISED correctly is
	// `Cataclysm.EmpireRun.ClearingADungeonCountsItAndOnlyTheRightKindsCountTwice`,
	// which drives twenty campaigns to find out. What this covers is the
	// wording, and reaching each case through a campaign would mean hunting for
	// a seed that produced exactly one quest objective.
	Run->DungeonsCleared = 1;

	TestEqual(TEXT("one dungeon, singular, and still no objectives"),
			  UCataclysmEmpireMapLayout::ProgressLine(Run),
			  FString(TEXT("1 dungeon cleared, no Quest dungeons cleared")) + Tail);

	Run->DungeonsCleared = 4;
	Run->QuestObjectives = 1;

	TestEqual(TEXT("four dungeons and one objective, each with its own plural"),
			  UCataclysmEmpireMapLayout::ProgressLine(Run),
			  FString(TEXT("4 dungeons cleared, 1 Quest dungeon cleared")) + Tail);

	Run->DungeonsCleared = 12;
	Run->QuestObjectives = 3;

	TestEqual(TEXT("and both plural"),
			  UCataclysmEmpireMapLayout::ProgressLine(Run),
			  FString(TEXT("12 dungeons cleared, 3 Quest dungeons cleared")) + Tail);

	// **NO DENOMINATOR FOR THE OBJECTIVES.** The design states a different
	// objective count for each of the eight Cataclysms, so "3 of 8 quest
	// objectives" would add counts that belong to different Cataclysms. This said
	// the line held no " of " at all until issue #1324 slice 6c gave it the one
	// fraction issue #1357 made honest, Cataclysms finished of those faced; so the
	// line holds exactly that one, and this fails if an objective fraction is
	// added beside it.
	const FString Twelve = UCataclysmEmpireMapLayout::ProgressLine(Run);
	TestEqual(TEXT("and its only fraction is the Cataclysms'"),
			  Twelve.Len() - Twelve.Replace(TEXT(" of "), TEXT("")).Len(), 4);

	return true;
}

/**
 * The overview's words at the owner's day 78, issue #2800. Ruled by the coordinating session, 2026-11-21: "2 dungeons
 * standing   1 dungeon cleared, 1 quest objective" was read as "one of the two standing is a Quest dungeon" while both
 * were. The top line now says how many of those standing are Quest dungeons, in brackets, and counts Quest dungeons
 * cleared rather than "quest objectives". The scene is the owner's: two Quest dungeons standing and one cleared.
 * The controls: an ordinary dungeon standing alone has no bracket, and the singular and plural forms of both phrases.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireQuestWordsTest,
	"Cataclysm.EmpireScreen.TheOverviewCountsQuestDungeonsStandingAndCleared",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireQuestWordsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no run says nothing"), UCataclysmEmpireMapLayout::StandingPart(nullptr), FString());

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten7; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);
	if (!TestNotNull(TEXT("set-up: the run has a map"), Run->Map.Get()))
	{
		return false;
	}

	// THE BOARD IS SET BY HAND, as `ProgressLine`'s test sets its counters: the words are what is tested.
	auto Board = [Run](const TArray<ECataclysmDungeonType>& Kinds)
	{
		Run->Dungeons.Reset();
		for (int32 Index = 0; Index < Kinds.Num(); ++Index)
		{
			FCataclysmDungeon Dungeon;
			Dungeon.DungeonId = 900 + Index;
			Dungeon.CityId = Run->Map->Cities[0].CityId;
			Dungeon.Floors = 22;
			Dungeon.Type = Kinds[Index];
			Run->Dungeons.Add(Dungeon);
		}
	};
	const FString Tail = TEXT(", 0 of 1 Cataclysm finished; its boss dungeon opens when it is finished");

	// THE OWNER'S DAY 78: two Quest dungeons standing, one Quest dungeon cleared.
	Board({ECataclysmDungeonType::Quest, ECataclysmDungeonType::Quest});
	Run->DungeonsCleared = 1;
	Run->QuestObjectives = 1;
	const FString Standing = UCataclysmEmpireMapLayout::StandingPart(Run);
	const FString Progress = UCataclysmEmpireMapLayout::ProgressLine(Run);
	AddInfo(FString::Printf(TEXT("THE OVERVIEW AT DAY 78: \"%s   %s\""), *Standing, *Progress));
	TestEqual(TEXT("both standing are counted as Quest dungeons"), Standing, FString(TEXT("2 dungeons standing (2 Quest)")));
	TestEqual(TEXT("and the one cleared is a Quest dungeon cleared"), Progress,
			  FString(TEXT("1 dungeon cleared, 1 Quest dungeon cleared")) + Tail);

	// THE CONTROL: an ordinary dungeon standing alone has no bracket, and the singular is kept.
	Board({ECataclysmDungeonType::Basic});
	TestEqual(TEXT("CONTROL: one ordinary dungeon standing, no bracket"), UCataclysmEmpireMapLayout::StandingPart(Run),
			  FString(TEXT("1 dungeon standing")));

	// A MIXED BOARD COUNTS ONLY THE QUEST DUNGEONS, the boss dungeon and a Fallen City among those that are not.
	Board({ECataclysmDungeonType::Basic, ECataclysmDungeonType::Quest, ECataclysmDungeonType::FallenCity,
		   ECataclysmDungeonType::Cataclysm});
	TestEqual(TEXT("four standing, one of them a Quest dungeon"), UCataclysmEmpireMapLayout::StandingPart(Run),
			  FString(TEXT("4 dungeons standing (1 Quest)")));

	// AND NONE AT ALL.
	Board({});
	TestEqual(TEXT("an empty board"), UCataclysmEmpireMapLayout::StandingPart(Run), FString(TEXT("0 dungeons standing")));

	// THE PLURAL OF QUEST DUNGEONS CLEARED.
	Run->DungeonsCleared = 5;
	Run->QuestObjectives = 2;
	TestEqual(TEXT("two Quest dungeons cleared, plural"), UCataclysmEmpireMapLayout::ProgressLine(Run),
			  FString(TEXT("5 dungeons cleared, 2 Quest dungeons cleared")) + Tail);

	// AND NO LINE SAYS "QUEST OBJECTIVE" ANY MORE.
	TestFalse(TEXT("the old words are gone"), UCataclysmEmpireMapLayout::ProgressLine(Run).Contains(TEXT("objective")));
	return true;
}

/**
 * A city's detail on the empire map names each dungeon's sub-type, and a Quest dungeon as one. Issue #2800, ruled by
 * the coordinating session 2026-11-21: "Elite Quest dungeon of 22 floors, 7 days left" for a Quest dungeon, "Elite
 * dungeon of 9 floors, 30 days left" for any other, and no word for a sub-type of `None`. The words moved from the
 * widget to `UCataclysmEmpireMapLayout::CityDetailDungeonLine` so this test can read them.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireCityDetailKindTest,
	"Cataclysm.EmpireScreen.ACitysDetailNamesEachDungeonsSubTypeAndAQuestDungeonsKind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireCityDetailKindTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no run says nothing"), UCataclysmEmpireMapLayout::CityDetailDungeonLine(nullptr, 1), FString());

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten8; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);
	if (!TestNotNull(TEXT("set-up: the run has a map"), Run->Map.Get())
		|| !TestNotNull(TEXT("set-up: and a clock"), Run->Clock.Get()))
	{
		return false;
	}

	// FOUR DUNGEONS, EACH WITH ITS OWN TIMER, SET BY HAND: the words are what is tested.
	auto Place = [Run](int32 DungeonId, int32 Floors, float ResolveDays, ECataclysmDungeonType Type,
					   ECataclysmDungeonSubType SubType)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.CityId = Run->Map->Cities[0].CityId;
		Dungeon.Floors = Floors;
		Dungeon.ResolveDays = ResolveDays;
		Dungeon.Type = Type;
		Dungeon.SubType = SubType;
		Run->Dungeons.Add(Dungeon);
		Run->Clock->AddDungeon(DungeonId, Floors);
		Run->Clock->SetResolveDays(DungeonId, ResolveDays);
	};
	Place(950, 22, 7.0f, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Elite);
	Place(951, 9, 30.0f, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::Elite);
	Place(952, 12, 9.0f, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None);
	Place(953, 25, 20.0f, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::None);

	const FString QuestElite = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 950);
	AddInfo(FString::Printf(TEXT("CITY DETAIL: \"%s\""), *QuestElite));
	TestEqual(TEXT("an Elite Quest dungeon"), QuestElite,
			  FString(TEXT("Elite Quest dungeon of 22 floors, walk 22 days, 7 days left")));
	TestEqual(TEXT("CONTROL: an Elite Basic dungeon names its sub-type and no kind"),
			  UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 951),
			  FString(TEXT("Elite dungeon of 9 floors, walk 9 days, 30 days left")));
	TestEqual(TEXT("a dungeon with no sub-type and no named kind reads as the line always did"),
			  UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 952),
			  FString(TEXT("dungeon of 12 floors, walk 12 days, 9 days left")));
	TestEqual(TEXT("a Quest dungeon with no sub-type is still named a Quest dungeon"),
			  UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 953),
			  FString(TEXT("Quest dungeon of 25 floors, walk 25 days, 20 days left")));
	TestEqual(TEXT("a dungeon the run does not hold says nothing"),
			  UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 999), FString());
	return true;
}

/**
 * EACH CITY'S BOX SAYS HOW MANY DUNGEONS STAND ON IT AND WHEN THE FIRST OF THEM HITS, and the line under the map lists them one
 * below another, the first to hit on top. Since 2027-01-01, when a surge began to bring 24 dungeons in place of 8: which city to save is
 * the choice they are there for. CONTROLS: a city without a dungeon has one line, at the map's size, and a fallen one counts none.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireDungeonsOnACityTest,
	"Cataclysm.EmpireScreen.ACitysBoxCountsItsDungeonsAndItsLineListsTheFirstToHitOnTop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireDungeonsOnACityTest::RunTest(const FString& Parameters)
{
	using Layout = UCataclysmEmpireMapLayout;

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten AsWritten;
	Run->Begin(7);
	UCataclysmEmpireMap* Map = Run->Map;
	if (!TestTrue(TEXT("set-up: the run has a map and a clock"), Map != nullptr && Run->Clock != nullptr))
	{
		return false;
	}
	const int32 City = 0;
	const int32 Bare = 1;
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();
	const auto Place = [&](int32 DungeonId, float Days)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.CityId = City;
		Dungeon.CityTier = Map->Find(City)->Tier;
		Dungeon.Cataclysm = ECataclysmType::Death;
		Dungeon.Floors = 4;
		Dungeon.bShortDepth = true;
		Dungeon.ResolveDays = Days;
		Run->Dungeons.Add(Dungeon);
		Run->Clock->AddDungeon(DungeonId, Dungeon.Floors);
		Run->Clock->SetResolveDays(DungeonId, Days);
	};

	TestEqual(TEXT("CONTROL: a city without a dungeon has one line"), Layout::DungeonsMark(Run, City), FString());
	TestEqual(TEXT("CONTROL: at the map's size"), Layout::CityLabelScale(Run, City, 1.0f), 1.0f);

	Place(970, 9.0f);
	TestEqual(TEXT("**one dungeon and its days**"), Layout::DungeonsMark(Run, City), FString(TEXT("\n1 dungeon, 9 days")));
	TestEqual(TEXT("in smaller words, for the second line"), Layout::CityLabelScale(Run, City, 1.0f), Layout::TwoLineLabelShare);

	// EIGHT MORE, NOT IN THE ORDER THEY HIT. The last of them hits first, tomorrow.
	const float Days[] = {14.0f, 12.0f, 20.0f, 11.0f, 19.0f, 13.0f, 18.0f, 1.0f};
	for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Days)); ++Index)
	{
		Place(971 + Index, Days[Index]);
	}
	TestEqual(TEXT("**nine, and the days of the one that hits first**"), Layout::DungeonsMark(Run, City), FString(TEXT("\n9 dungeons, 1 day")));

	const TArray<FString> Lines = Layout::CityDetailDungeonLines(Run, City, /*PlayerScore*/ 200);
	AddInfo(FString::Printf(TEXT("A CITY'S DUNGEONS: %s"), *FString::Join(Lines, TEXT(" | "))));
	const int32 InOrder[] = {1, 9, 11, 12, 13, 14, 18};
	if (!TestEqual(TEXT("set-up: seven are named"), Layout::DetailDungeonsNamed, static_cast<int32>(UE_ARRAY_COUNT(InOrder)))
		|| !TestEqual(TEXT("**seven lines, and one that says how many more**"), Lines.Num(), Layout::DetailDungeonsNamed + 1))
	{
		return false;
	}
	for (int32 Index = 0; Index < Layout::DetailDungeonsNamed; ++Index)
	{
		TestTrue(FString::Printf(TEXT("**line %d is the one that hits in %d**"), Index + 1, InOrder[Index]),
				 Lines[Index].Contains(FString::Printf(TEXT(", %d day%s left"), InOrder[Index], InOrder[Index] == 1 ? TEXT("") : TEXT("s"))));
		TestTrue(TEXT("with its score"), Lines[Index].Contains(TEXT("Dungeon Score ")));
	}
	TestTrue(TEXT("**and two more**"), Lines.Last().StartsWith(TEXT("and 2 more")));

	TestEqual(TEXT("CONTROL: the next city's box counts none of them"), Layout::DungeonsMark(Run, Bare), FString());
	TestTrue(TEXT("CONTROL: and its line lists none"), Layout::CityDetailDungeonLines(Run, Bare, 200).IsEmpty());
	Map->FindMutable(City)->bFallen = true;
	TestEqual(TEXT("CONTROL: a fallen city's box counts none"), Layout::DungeonsMark(Run, City), FString());
	return true;
}

/**
 * THE MAP SAYS HOW MANY VOID STACKS A CITY HOLDS AND WHAT IS COMING. The owner, 2026-12-26: "I think cities are being
 * "erased by the void" even if they have less than 10 void marks on them." None was: no line of the map counted them, and
 * the line of the days away left a Void dungeon's hits out. So a city's box counts them, an erased city says how many it
 * ended with, a Void dungeon's line says what it will add, and the days away say what was added.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireVoidStacksShownTest,
	"Cataclysm.EmpireScreen.TheMapCountsACitysVoidStacksAndSaysWhatAddsThemAndWhatTheyErased",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireVoidStacksShownTest::RunTest(const FString& Parameters)
{
	using Layout = UCataclysmEmpireMapLayout;

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten AsWritten;
	Run->Begin(7);
	UCataclysmEmpireMap* Map = Run->Map;
	if (!TestTrue(TEXT("set-up: the run has a map and a clock"), Map != nullptr && Run->Clock != nullptr))
	{
		return false;
	}
	const int32 City = 0;
	const FString Name = Map->Find(City)->Name;
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();
	const auto Place = [&](int32 DungeonId, ECataclysmType Sender, int32 Floors)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.CityId = City;
		Dungeon.CityTier = Map->Find(City)->Tier;
		Dungeon.Cataclysm = Sender;
		Dungeon.Floors = Floors;
		Dungeon.ResolveDays = 9.0f;
		Run->Dungeons.Add(Dungeon);
		Run->Clock->AddDungeon(DungeonId, Floors);
		Run->Clock->SetResolveDays(DungeonId, 9.0f);
	};
	const FCataclysmDungeonSpec Spec =
		UCataclysmSurgeScheduler::SpecFor(ECataclysmDungeonType::Basic, Map->Find(City)->Tier);

	// NOTHING OF THE VOID ON A CITY IT HAS NOT TOUCHED. Asked before a dungeon stands on it, which has a line of its own.
	TestEqual(TEXT("CONTROL: a city with no stacks has one line"), Layout::VoidMark(Map, City), FString());
	TestEqual(TEXT("CONTROL: at the map's size"), Layout::CityLabelScale(Run, City, 1.0f), 1.0f);

	Place(960, ECataclysmType::Void, Spec.MostFloors);
	Place(961, ECataclysmType::Void, Spec.LeastFloors);
	Place(962, ECataclysmType::Death, Spec.MostFloors);

	// WHAT EACH DUNGEON WILL ADD.
	TestTrue(TEXT("**the deepest Void dungeon says it adds three**"),
			 Layout::CityDetailDungeonLine(Run, 960).EndsWith(TEXT(", 9 days left, then it adds 3 Void stacks")));
	TestTrue(TEXT("and the shallowest one"),
			 Layout::CityDetailDungeonLine(Run, 961).EndsWith(TEXT(", 9 days left, then it adds 1 Void stack")));
	TestTrue(TEXT("CONTROL: Death's says nothing of them"),
			 Layout::CityDetailDungeonLine(Run, 962).EndsWith(TEXT(", 9 days left")));

	// NINE STACKS: THE CITY STANDS, AND ITS BOX COUNTS THEM.
	TestFalse(TEXT("**nine stacks do not erase a city**"), Map->AddVoidStacks(City, 9));
	TestFalse(TEXT("it stands"), Map->Find(City)->bFallen);
	TestEqual(TEXT("**its box counts them**"), Layout::VoidMark(Map, City), FString(TEXT("\nVoid 9/10")));
	TestEqual(TEXT("in smaller words, for the second line"), Layout::CityLabelScale(Run, City, 1.0f),
			  Layout::TwoLineLabelShare);
	TestEqual(TEXT("and what it took, with how many it holds"), Layout::CityLossWords(Run, City, Name, 0.0f, 0.0f, 3),
			  Name + TEXT(" took 3 Void stacks (9 / 10)"));
	TestEqual(TEXT("with what else it lost"), Layout::CityLossWords(Run, City, Name, 40.0f, 86.0f, 1),
			  Name + TEXT(" lost 40 defence and 86 people and took 1 Void stack (9 / 10)"));
	TestEqual(TEXT("CONTROL: a city that took none reads as before"), Layout::CityLossWords(Run, City, Name, 40.0f, 86.0f, 0),
			  Name + TEXT(" lost 40 defence and 86 people"));

	// THE TENTH, FROM A DUNGEON OF THE VOID WHOSE TIMER RUNS OUT, AND THE DAYS AWAY SAY SO.
	Run->Clock->SetResolveDays(961, 1.0f);
	const int32 From = Run->Day();
	const TArray<FCataclysmDayReport> Days = Run->AdvanceDays(1);
	Run->NoteDaysAway(From, Run->Day(), Days, /*bEndedInAClear*/ false);
	TestTrue(TEXT("set-up: the tenth stack erased it"), Map->Find(City)->bErased);
	// THREE OTHER CITIES HIT BEFORE IT AND ONE MORE THAT TOOK A STACK, one more than the line names: the stacks still show.
	Run->LastDaysAway.Cities.RemoveAll([City](const FCataclysmCityLosses& Lost) { return Lost.CityId != City; });
	for (const int32 Other : {1, 2, 3, 4})
	{
		FCataclysmCityLosses Lost;
		Lost.CityId = Other;
		Lost.DefenceLost = 10.0f;
		Lost.PopulationLost = 50.0f;
		Lost.VoidStacksAdded = Other == 4 ? 2 : 0;
		Run->LastDaysAway.Cities.Insert(Lost, Other - 1);
	}
	Run->LastDaysAway.Fallen = {City, 1};
	const FString Away = Layout::DaysAwayLine(Run);
	AddInfo(FString::Printf(TEXT("VOID STACKS SHOWN: \"%s\" | \"%s\""), *Away, *Layout::FallenCityDetail(Run, City)));
	TestTrue(TEXT("**the days away name the stack and the count it was erased at**"),
			 Away.Contains(Name + TEXT(" took 1 Void stack and was erased (10 / 10)")));
	TestTrue(TEXT("**and the city that took two**"),
			 Away.Contains(Map->Find(4)->Name + TEXT(" lost 10 defence and 50 people and took 2 Void stacks (")));
	TestTrue(TEXT("CONTROL: two of the other three are counted"), Away.Contains(TEXT("and 2 more cities were hit")));
	TestTrue(TEXT("CONTROL: a city that fell and stands to be retaken is said to have fallen"),
			 Away.Contains(TEXT("; ") + Map->Find(1)->Name + TEXT(" fell")));
	TestFalse(TEXT("**and the erased one is not**"), Away.Contains(Name + TEXT(" fell")) || Away.Contains(Name + TEXT(" and ")));
	TestEqual(TEXT("**and the erased city says how many it had**"), Layout::FallenCityDetail(Run, City),
			  FString(TEXT("erased by the Void with 10 Void stacks, it can never be retaken")));
	TestEqual(TEXT("an erased city's box has no second line"), Layout::VoidMark(Map, City), FString());

	// THREE STACKS ONTO NINE ARE TWELVE, AND NO LINE SAYS MORE THAN TEN.
	Map->FindMutable(City)->VoidStacks = 12;
	TestEqual(TEXT("**twelve are shown as ten once it is erased**"), Layout::FallenCityDetail(Run, City),
			  FString(TEXT("erased by the Void with 10 Void stacks, it can never be retaken")));
	TestTrue(TEXT("**on the city screen too**"),
			 UCataclysmCityScreenLayout::StatusTextFor(Run, City).Contains(TEXT("Erased by the Void with 10 Void stacks")));
	TestEqual(TEXT("**and in what it took**"), Layout::CityLossWords(Run, City, Name, 0.0f, 0.0f, 3),
			  Name + TEXT(" took 3 Void stacks and was erased (10 / 10)"));
	TestEqual(TEXT("CONTROL: the count itself stays"), Map->Find(City)->VoidStacks, 12);
	return true;
}

// ---------------------------------------------------------------------------
// The last hit a dungeon's timer landed
// ---------------------------------------------------------------------------

/**
 * The empire screen's one line for the last city a dungeon's timer hit.
 *
 * HEADLESS: a run object with no world, no widget and no actor. The line is
 * built by `UCataclysmEmpireMapLayout::LastHitLine` for the reason
 * `ProgressLine` gives: a headless widget's labels are null.
 *
 * THE HITS ARE MADE BY THE RUN, NOT WRITTEN ONTO IT. A dungeon is put on the
 * map and on the clock with one day left and a day is advanced, so the line is
 * read after `UCataclysmEmpireRun::ResolveDungeon` filled the three fields.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireLastHitLineTest,
	"Cataclysm.EmpireScreen.TheScreenNamesTheLastCityADungeonsTimerHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireLastHitLineTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no run says nothing"),
			  UCataclysmEmpireMapLayout::LastHitLine(nullptr), FString());

	UCataclysmEmpireRun* NotStarted = NewObject<UCataclysmEmpireRun>();
	TestEqual(TEXT("a run that has not begun says nothing"),
			  UCataclysmEmpireMapLayout::LastHitLine(NotStarted), FString());

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten9; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);

	// THE OPENING WAVE IS TAKEN OFF, both lists, so the only timers that run
	// out below are the two this test puts down. The last surge is then day 1.
	// Since issue #2865 a day that ends with no ordinary dungeon standing brings
	// a wave at its end, with no least interval; no timer of it runs out within
	// 15 days, so the two put down are still the only ones that run out below.
	// Until then nothing could bring a wave before day 26.
	Run->AdvanceDay();
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();

	// THE CONTROL: with a run begun and no hit yet, the line is empty.
	TestEqual(TEXT("CONTROL: a run in which no timer has hit a city says nothing"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run), FString());

	// TWO OUTPOSTS THAT STAND, found rather than assumed.
	TArray<int32> Outposts;
	for (const FCataclysmCity& City : Run->Map->Cities)
	{
		if (Outposts.Num() < 2 && City.Tier == ECataclysmCityTier::Outpost
			&& !City.bFallen)
		{
			Outposts.Add(City.CityId);
		}
	}

	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"),
				   Outposts.Num(), 2)
		|| !TestEqual(TEXT("set-up: the run is on day 1"), Run->Day(), 1))
	{
		return false;
	}

	const FString FirstName = Run->Map->Find(Outposts[0])->Name;
	const FString SecondName = Run->Map->Find(Outposts[1])->Name;

	if (!TestTrue(TEXT("set-up: the two Outposts have names, and different ones"),
				  !FirstName.IsEmpty() && !SecondName.IsEmpty()
					  && FirstName != SecondName))
	{
		return false;
	}

	/** Puts one dungeon on a city with a timer that runs out the next day. */
	const auto PutDown = [Run](int32 DungeonId, ECataclysmDungeonType Type,
							   int32 CityId, float DefencePoints)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.Type = Type;
		Dungeon.CityId = CityId;
		Dungeon.CityTier = ECataclysmCityTier::Outpost;
		Dungeon.Floors = 12;
		Dungeon.ResolveDays = 30.0f;
		Dungeon.DefenceDamage = DefencePoints;
		Dungeon.SpawnedDay = Run->Day();

		Run->Dungeons.Add(Dungeon);
		Run->Clock->AddDungeon(DungeonId, Dungeon.Floors);
		Run->Clock->SetResolveDays(DungeonId, 30.0f);

		for (FCataclysmDungeonTimer& Counting : Run->Clock->Timers)
		{
			if (Counting.DungeonId == DungeonId)
			{
				Counting.DaysUntilResolve = 1.0f;
			}
		}
	};

	// AN ORDINARY DUNGEON HITS THE FIRST OUTPOST ON DAY 2 AND LEAVES.
	PutDown(9801, ECataclysmDungeonType::Basic, Outposts[0], 100.0f);

	const FCataclysmDayReport OrdinaryDay = Run->AdvanceDay();

	if (!TestEqual(TEXT("set-up: the day advanced is day 2"), OrdinaryDay.Day, 2)
		|| !TestTrue(TEXT("set-up: the day's report names the first Outpost as hit by a dungeon that left"),
					 OrdinaryDay.HitAndLeft.Contains(Outposts[0])))
	{
		return false;
	}

	TestEqual(TEXT("the line names the day and the city the ordinary dungeon hit and left"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run),
			  FString::Printf(TEXT("Day 2: a dungeon hit %s and left."),
							  *FirstName));

	// A QUEST DUNGEON'S TIMER HITS THE SECOND OUTPOST ON DAY 3, AND THE LINE IS
	// THEN ABOUT THAT ONE.
	PutDown(9802, ECataclysmDungeonType::Quest, Outposts[1], 0.0f);

	const FCataclysmDayReport QuestDay = Run->AdvanceDay();

	if (!TestEqual(TEXT("set-up: the next day is day 3"), QuestDay.Day, 3)
		|| !TestTrue(TEXT("set-up: the day's report names the second Outpost as hit by a Quest timer"),
					 QuestDay.QuestHits.Contains(Outposts[1])))
	{
		return false;
	}

	TestEqual(TEXT("the line names the day and the city the Quest dungeon's timer hit"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run),
			  FString::Printf(TEXT("Day 3: a Quest dungeon's timer hit %s."),
							  *SecondName));

	// A NEW RUN HAS NO LAST HIT. `Begin` clears the three fields.
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten10; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);
	TestEqual(TEXT("a run begun again says nothing"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run), FString());

	return true;
}

/**
 * The empire screen's one line says where a city's fall moved a Quest
 * dungeon, and says it in place of a hit on the same day.
 *
 * Since 2026-10-21 a Quest dungeon standing on a city that falls moves to the
 * city `UCataclysmSurgeScheduler::PickRefuge` answers rather than being
 * absorbed. The coordinating session ruled the same day that the screen shows
 * it, verbatim in shape: "Day %d: a Quest dungeon moved from %s to %s because
 * %s fell."
 *
 * THE PRECEDENCE IS ASSERTED, NOT ONLY THE TEXT. On day 2 a Quest dungeon's
 * own hit fells its Outpost, so a hit and a move land on the same day and the
 * move is shown. On day 3 an ordinary dungeon hits another city and leaves,
 * and the line is then about that hit: the later of the two is shown.
 *
 * HEADLESS, like the test above: the hits and the fall are made by the run.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireFallMoveLineTest,
	"Cataclysm.EmpireScreen.TheScreenSaysWhereACitysFallMovedAQuestDungeon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireFallMoveLineTest::RunTest(const FString& Parameters)
{
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten11; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);

	// THE OPENING WAVE IS TAKEN OFF, both lists, as in the test above.
	Run->AdvanceDay();
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();

	TestEqual(TEXT("CONTROL: a run with no hit and no move says nothing"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run), FString());

	// THE FIRST TWO OUTPOSTS THAT STAND, found rather than assumed. The Quest
	// dungeon's hit fells the first; the ordinary dungeon hits the second.
	TArray<int32> Outposts;
	for (const FCataclysmCity& City : Run->Map->Cities)
	{
		if (Outposts.Num() < 2 && City.Tier == ECataclysmCityTier::Outpost
			&& !City.bFallen)
		{
			Outposts.Add(City.CityId);
		}
	}

	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"),
				   Outposts.Num(), 2)
		|| !TestEqual(TEXT("set-up: the run is on day 1"), Run->Day(), 1))
	{
		return false;
	}

	/** Puts one dungeon on a city with a timer that runs out the next day. */
	const auto PutDown = [Run](int32 DungeonId, ECataclysmDungeonType Type,
							   int32 CityId, float DefencePoints)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.Type = Type;
		Dungeon.CityId = CityId;
		Dungeon.CityTier = ECataclysmCityTier::Outpost;
		Dungeon.Floors = 12;
		Dungeon.ResolveDays = 30.0f;
		Dungeon.DefenceDamage = DefencePoints;
		Dungeon.SpawnedDay = Run->Day();

		Run->Dungeons.Add(Dungeon);
		Run->Clock->AddDungeon(DungeonId, Dungeon.Floors);
		Run->Clock->SetResolveDays(DungeonId, 30.0f);

		for (FCataclysmDungeonTimer& Counting : Run->Clock->Timers)
		{
			if (Counting.DungeonId == DungeonId)
			{
				Counting.DaysUntilResolve = 1.0f;
			}
		}
	};

	// THE FIRST OUTPOST IS LEFT WITH HALF AN ORDINARY HIT, so the Quest
	// dungeon's hit fells it.
	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);
	const float FullDefence = Run->Map->Find(Outposts[0])->Defence;

	if (!TestFalse(TEXT("set-up: taking the first Outpost down did not fell it"),
				   Run->Map->Damage(Outposts[0],
									FullDefence - 0.5f * OutpostRow.DefenceDamage, 0.0f)))
	{
		return false;
	}

	PutDown(9811, ECataclysmDungeonType::Quest, Outposts[0], 0.0f);

	const FCataclysmDayReport FallDay = Run->AdvanceDay();

	if (!TestEqual(TEXT("set-up: the day advanced is day 2"), FallDay.Day, 2)
		|| !TestTrue(TEXT("set-up: the Quest dungeon's timer hit the first Outpost"),
					 FallDay.QuestHits.Contains(Outposts[0]))
		|| !TestTrue(TEXT("set-up: and the first Outpost fell"),
					 FallDay.Fallen.Contains(Outposts[0]))
		|| !TestTrue(TEXT("set-up: and the fall moved the Quest dungeon"),
					 FallDay.MovedByAFall.Contains(9811))
		|| !TestTrue(TEXT("set-up: the run keeps day 2 as its last hit, a Quest timer's"),
					 Run->LastHitDay == 2 && Run->bLastHitWasAQuestTimer)
		|| !TestNotNull(TEXT("set-up: the Quest dungeon is on the map"),
						Run->FindDungeon(9811)))
	{
		return false;
	}

	const FString FallenName = Run->Map->Find(Outposts[0])->Name;
	const int32 RefugeId = Run->FindDungeon(9811)->CityId;
	const FCataclysmCity* Refuge = Run->Map->Find(RefugeId);
	if (!TestNotNull(TEXT("set-up: the city it moved to is on the map"), Refuge)
		|| !TestTrue(TEXT("set-up: the two cities have names, and different ones"),
					 !FallenName.IsEmpty() && !Refuge->Name.IsEmpty()
						 && FallenName != Refuge->Name))
	{
		return false;
	}

	// A HIT AND A MOVE ON ONE DAY: THE MOVE IS SHOWN.
	TestEqual(TEXT("the line says where the fall moved the Quest dungeon, in place of the hit the same day"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run),
			  FString::Printf(
				  TEXT("Day 2: a Quest dungeon moved from %s to %s because %s fell."),
				  *FallenName, *Refuge->Name, *FallenName));

	// A LATER HIT: THE LINE IS ABOUT THE HIT. On a city other than the one the
	// Quest dungeon moved to, so the city named says which event it is.
	int32 HitId = Outposts[1];
	if (HitId == RefugeId)
	{
		for (const FCataclysmCity& City : Run->Map->Cities)
		{
			if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen
				&& City.CityId != RefugeId)
			{
				HitId = City.CityId;
				break;
			}
		}
	}

	if (!TestNotEqual(TEXT("set-up: a standing Outpost other than the refuge was found"),
					  HitId, RefugeId))
	{
		return false;
	}

	PutDown(9812, ECataclysmDungeonType::Basic, HitId, 100.0f);

	const FCataclysmDayReport HitDay = Run->AdvanceDay();

	if (!TestEqual(TEXT("set-up: the next day is day 3"), HitDay.Day, 3)
		|| !TestTrue(TEXT("set-up: the ordinary dungeon hit its city and left"),
					 HitDay.HitAndLeft.Contains(HitId))
		|| !TestEqual(TEXT("set-up: and no fall moved anything that day"),
					  HitDay.MovedByAFall.Num(), 0))
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: a hit on a later day than the move is shown instead"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run),
			  FString::Printf(TEXT("Day 3: a dungeon hit %s and left."),
							  *Run->Map->Find(HitId)->Name));

	// A NEW RUN HAS NO LAST MOVE. `Begin` clears the three fields.
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten12; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);
	TestEqual(TEXT("a run begun again says nothing"),
			  UCataclysmEmpireMapLayout::LastHitLine(Run), FString());
	TestEqual(TEXT("and keeps no last move"), Run->LastMoveDay, 0);

	return true;
}

/**
 * The screen's line about the days a walk under way will pass when the player leaves.
 *
 * WHY IT IS NEEDED. Since 2026-10-24 nothing resolves while the player is inside a dungeon, by the owner's decision,
 * so the day the screen shows stands still during a walk. The coordinating session ruled that day that the status line
 * says so. On the layout class for the reason `ProgressLine` is.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireDaysOwedLineTest,
	"Cataclysm.EmpireScreen.TheScreenSaysHowManyDaysPassWhenThePlayerLeaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireDaysOwedLineTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no run says nothing"), UCataclysmEmpireMapLayout::DaysOwedLine(nullptr), FString());

	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten13; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(7);
	TestEqual(TEXT("a run owing nothing says nothing"), UCataclysmEmpireMapLayout::DaysOwedLine(Run), FString());

	// SET DIRECTLY, as `ProgressLine`'s test sets its counters: whether the count is RAISED correctly is
	// `Cataclysm.EmpireRun.InsideADungeonFloorTimeIsOwedAndSettlingRunsItInOrder`. This covers the wording.
	Run->OwedDays = 1;
	TestEqual(TEXT("one day, singular"), UCataclysmEmpireMapLayout::DaysOwedLine(Run),
			  FString(TEXT("1 day passes when you leave")));

	Run->OwedDays = 12;
	TestEqual(TEXT("twelve days, plural"), UCataclysmEmpireMapLayout::DaysOwedLine(Run),
			  FString(TEXT("12 days pass when you leave")));

	return true;
}

// ---------------------------------------------------------------------------
// The walk on each dungeon's line
// ---------------------------------------------------------------------------

/**
 * Each dungeon's line names the days the run charges to walk it. The owner, 2026-12-03: "OH I see, i'm lowering the
 * amount of time it takes to run those 17 floors, and we don't show the time right now. Go ahead and add that line to
 * the dungeons then." The figure is `UCataclysmEmpireRun::EffectiveWalkDaysFor`, shown by
 * `UCataclysmEmpireMapLayout::WalkDaysShown`: a whole number of days, rounded to the nearest, "day" singular only at exactly
 * one. The owner, 2026-12-21: "you can't have .x of a day", and 2027-01-01: "days are whole numbers".
 */
namespace CataclysmEmpireScreenWalkTest
{
	// The tree file's identifiers, as `CataclysmEmpireTreeWalkTests.cpp` names them.
	const FName Pacing(TEXT("basic_00000029"));			// 1% of the walk a point, 10 points
	const FName FleetFooted(TEXT("keystone_0000002b"));	// 10% of the walk

	/** What the run holds with Pacing at these points, and Fleet Footed if asked, added up through the real tables. */
	FCataclysmEmpireTreeBonuses BonusesOf(int32 PacingPoints, bool bFleetFooted)
	{
		FCataclysmPassiveAllocation Tree;
		Tree.Add(Pacing, PacingPoints);
		if (bFleetFooted)
		{
			Tree.Add(FleetFooted, 1);
		}
		return UCataclysmEmpireTree::CityBonusesFor(UCataclysmEmpireTree::LoadNodeTable(),
													UCataclysmEmpireTree::LoadEffectTable(), Tree);
	}

	/** A run begun at seed 7 with its opening board emptied, so only the dungeons a test places stand. */
	UCataclysmEmpireRun* EmptyRun()
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(7);
		if (Run->Map != nullptr && Run->Clock != nullptr)
		{
			Run->Dungeons.Empty();
			Run->Clock->Timers.Empty();
		}
		return Run;
	}

	/** Puts a dungeon on the run with a stored walk -- nought for none, as a Fallen City's -- and a timer. */
	void Place(UCataclysmEmpireRun& Run, int32 DungeonId, int32 CityId, ECataclysmDungeonType Type,
			   ECataclysmType Sender, int32 Floors, float WalkDays, float ResolveDays)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.CityId = CityId;
		Dungeon.Type = Type;
		Dungeon.Cataclysm = Sender;
		Dungeon.Floors = Floors;
		Dungeon.WalkDays = WalkDays;
		Dungeon.ResolveDays = ResolveDays;
		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(DungeonId, Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireWalkShownTest,
	"Cataclysm.EmpireScreen.TheWalkIsShownInWholeDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The figure's words: whole days, rounded to the nearest, the owner's rule of 2026-12-21. And so every other count of days. */
bool FCataclysmEmpireWalkShownTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("6.84 is shown as the nearest whole day"), UCataclysmEmpireMapLayout::WalkDaysShown(6.84f),
			  FString(TEXT("walk 7 days")));
	TestEqual(TEXT("6.4 rounds down"), UCataclysmEmpireMapLayout::WalkDaysShown(6.4f), FString(TEXT("walk 6 days")));
	TestEqual(TEXT("**and a countdown of 2.3 days is 2**"), UCataclysmEmpireMapLayout::DaysShown(2.3f), FString(TEXT("2 days")));
	TestEqual(TEXT("one day is one day"), UCataclysmEmpireMapLayout::DaysShown(1.0f), FString(TEXT("1 day")));
	TestEqual(TEXT("a whole number is itself"), UCataclysmEmpireMapLayout::WalkDaysShown(7.0f),
			  FString(TEXT("walk 7 days")));
	TestEqual(TEXT("exactly one is singular"), UCataclysmEmpireMapLayout::WalkDaysShown(1.0f),
			  FString(TEXT("walk 1 day")));
	TestEqual(TEXT("and many plural"), UCataclysmEmpireMapLayout::WalkDaysShown(15.0f), FString(TEXT("walk 15 days")));
	TestEqual(TEXT("a dungeon the run does not hold has no walk"), UCataclysmEmpireMapLayout::WalkPartFor(nullptr, 1),
			  FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireWalkOnEachLineTest,
	"Cataclysm.EmpireScreen.EachDungeonLineShowsTheWalkTheRunCharges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An ordinary dungeon, a Quest dungeon, a Rift, a lair, a Fallen City dungeon and the boss, each line read in three
 * states: no tree; Pacing at 10 and Fleet Footed held, which take 10% and 10% of a walk away, so a fifth of each; and
 * a stored walk that is not the floors, as a dungeon of an older run can hold. Each figure is written out, and each is also the run's own
 * `EffectiveWalkDaysFor`. The Fallen City dungeon stores no walk, so it is charged a day a floor. Prints "WALK LINE".
 */
bool FCataclysmEmpireWalkOnEachLineTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireScreenWalkTest;

	UCataclysmEmpireRun* Run = EmptyRun();
	if (!TestNotNull(TEXT("set-up: the run has a map"), Run->Map.Get())
		|| !TestNotNull(TEXT("set-up: and a clock"), Run->Clock.Get())
		|| !TestTrue(TEXT("set-up: two cities"), Run->Map->Cities.Num() >= 2))
	{
		return false;
	}
	const int32 City = Run->Map->Cities[0].CityId;
	const int32 Other = Run->Map->Cities[1].CityId;
	Place(*Run, 960, City, ECataclysmDungeonType::Basic, ECataclysmType::None, 22, 22.0f, 7.0f);
	Place(*Run, 961, City, ECataclysmDungeonType::Quest, ECataclysmType::None, 18, 18.0f, 20.0f);
	Place(*Run, 962, City, ECataclysmDungeonType::Quest, ECataclysmType::Demonic, 4, 4.0f, 3.0f);
	Place(*Run, 963, City, ECataclysmDungeonType::Quest, ECataclysmType::Death, 12, 12.0f, 9.0f);
	Place(*Run, 964, Other, ECataclysmDungeonType::FallenCity, ECataclysmType::None, 10, 0.0f, 15.0f);
	Place(*Run, 965, INDEX_NONE, ECataclysmDungeonType::Cataclysm, ECataclysmType::None, 30, 30.0f, 999.0f);
	if (!TestTrue(TEXT("set-up: the Demonic one is a Rift"), Run->FindDungeon(962)->IsARift())
		|| !TestTrue(TEXT("set-up: the Death one is a lair"), Run->FindDungeon(963)->IsALair())
		|| !TestTrue(TEXT("set-up: the boss is found as the boss"), Run->FindCataclysmDungeon() != nullptr
					 && Run->FindCataclysmDungeon()->DungeonId == 965))
	{
		return false;
	}

	const TArray<int32> Ids = { 960, 961, 962, 963, 964, 965 };
	auto LineOf = [Run](int32 DungeonId)
	{
		return DungeonId == 965 ? UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Run)
								: UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, DungeonId);
	};

	// EACH LINE CARRIES THE WALK GIVEN, AND IT IS THE RUN'S OWN CHARGE.
	auto Check = [this, Run, &Ids, &LineOf](const TCHAR* State, const TArray<FString>& Walks)
	{
		for (int32 Index = 0; Index < Ids.Num(); ++Index)
		{
			const FString Line = LineOf(Ids[Index]);
			AddInfo(FString::Printf(TEXT("WALK LINE (%s): \"%s\""), State, *Line));
			// THE BOSS'S BRIEF ENDS ITS SENTENCE WITH THE WALK, so a full stop follows it there and a comma everywhere else.
			const bool bTheBoss = Run->FindDungeon(Ids[Index])->Type == ECataclysmDungeonType::Cataclysm;
			const FString Part = FString::Printf(TEXT(", %s%s"), *Walks[Index], bTheBoss ? TEXT(". ") : TEXT(", "));
			TestTrue(*FString::Printf(TEXT("%s: dungeon %d shows \"%s\""), State, Ids[Index], *Walks[Index]),
					 Line.Contains(Part));
			TestEqual(*FString::Printf(TEXT("%s: dungeon %d's figure is what the run charges"), State, Ids[Index]),
					  Walks[Index],
					  UCataclysmEmpireMapLayout::WalkDaysShown(Run->EffectiveWalkDaysFor(*Run->FindDungeon(Ids[Index]))));
		}
	};

	// (a) NO TREE: the stored walk, and the Fallen City a day a floor.
	const TArray<FString> NoTree = { TEXT("walk 22 days"), TEXT("walk 18 days"), TEXT("walk 4 days"),
									 TEXT("walk 12 days"), TEXT("walk 10 days"), TEXT("walk 30 days") };
	Check(TEXT("no tree"), NoTree);
	const FString OrdinaryBefore = LineOf(960);

	// (b) PACING AT 10 AND FLEET FOOTED.
	const FCataclysmEmpireTreeBonuses Held = BonusesOf(10, true);
	if (!TestEqual(TEXT("set-up: together they take a fifth of a walk away"), Held.RunTimeRemoved, 0.2f, 0.0001f))
	{
		return false;
	}
	Run->ChangeTreeBonuses(Held);
	// WHOLE DAYS: 17.6, 14.4, 3.2 and 9.6 are one of their two whole neighbours, as each dungeon rolled; 8 and 24 are whole.
	const float WorkedOut[] = { 17.6f, 14.4f, 3.2f, 9.6f, 8.0f, 24.0f };
	TArray<FString> WithTree;
	for (int32 Index = 0; Index < Ids.Num(); ++Index)
	{
		const float Charged = Run->EffectiveWalkDaysFor(*Run->FindDungeon(Ids[Index]));
		TestTrue(*FString::Printf(TEXT("dungeon %d's %.1f days are walked in %.1f"), Ids[Index], WorkedOut[Index], Charged),
				 Charged == FMath::FloorToFloat(WorkedOut[Index]) || Charged == FMath::CeilToFloat(WorkedOut[Index]));
		WithTree.Add(FString::Printf(TEXT("walk %d days"), FMath::RoundToInt(Charged)));
	}
	Check(TEXT("Pacing and Fleet Footed"), WithTree);
	TestNotEqual(TEXT("the tree changed what the line shows"), LineOf(960), OrdinaryBefore);

	// (c) THE ORDINARY DUNGEON'S STORED WALK IS FOUR DAYS SHORTER THAN ITS FLOORS, as an older run's can be.
	Run->ChangeTreeBonuses(FCataclysmEmpireTreeBonuses());
	Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& Dungeon) { return Dungeon.DungeonId == 960; })->WalkDays =
		18.0f;
	TestEqual(TEXT("the stored walk is shown, and the depth is not"), LineOf(960),
			  FString(TEXT("dungeon of 22 floors, walk 18 days, 7 days left")));
	TestEqual(TEXT("and it is what the run charges"), UCataclysmEmpireMapLayout::WalkPartFor(Run, 960),
			  UCataclysmEmpireMapLayout::WalkDaysShown(Run->EffectiveWalkDaysFor(*Run->FindDungeon(960))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireWalkNodeBoughtTest,
	"Cataclysm.EmpireScreen.BuyingAWalkNodeChangesTheShownWalkAndNotTheDaysLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Pacing bought through `ChangeTreeBonuses`, the path the game takes when a node is bought, and nothing else done: the
 * walk the line shows falls to the new charge, and the days left, which scale with depth and never with the walk, do
 * not move. Prints "WALK BOUGHT".
 */
bool FCataclysmEmpireWalkNodeBoughtTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireScreenWalkTest;

	UCataclysmEmpireRun* Run = EmptyRun();
	if (!TestNotNull(TEXT("set-up: the run has a map"), Run->Map.Get())
		|| !TestNotNull(TEXT("set-up: and a clock"), Run->Clock.Get()))
	{
		return false;
	}
	Place(*Run, 970, Run->Map->Cities[0].CityId, ECataclysmDungeonType::Basic, ECataclysmType::None, 22, 22.0f, 7.0f);
	const FString Before = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 970);
	const float DaysLeftBefore = Run->Clock->DaysUntilResolveFor(970);

	Run->ChangeTreeBonuses(BonusesOf(10, false));
	const FString After = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 970);
	AddInfo(FString::Printf(TEXT("WALK BOUGHT: \"%s\" then \"%s\""), *Before, *After));

	TestEqual(TEXT("before, the stored walk"), Before, FString(TEXT("dungeon of 22 floors, walk 22 days, 7 days left")));
	// NINE TENTHS OF 22 DAYS IS 19.8: 20, or 19 if this dungeon rolled so.
	const int32 Charged = FMath::RoundToInt(Run->EffectiveWalkDaysFor(*Run->FindDungeon(970)));
	TestTrue(TEXT("after, nine tenths of it, 19.8, in whole days"), Charged == 19 || Charged == 20);
	TestEqual(TEXT("and the line says it"), After,
			  FString::Printf(TEXT("dungeon of 22 floors, walk %d days, 7 days left"), Charged));
	TestEqual(TEXT("which is what the run now charges"), UCataclysmEmpireMapLayout::WalkPartFor(Run, 970),
			  UCataclysmEmpireMapLayout::WalkDaysShown(Run->EffectiveWalkDaysFor(*Run->FindDungeon(970))));
	const FString TailBefore = Before.Mid(Before.Find(TEXT(", "), ESearchCase::CaseSensitive, ESearchDir::FromEnd));
	TestEqual(TEXT("the text after the walk is the days left"), TailBefore, FString(TEXT(", 7 days left")));
	TestEqual(TEXT("and it is the same after"),
			  After.Mid(After.Find(TEXT(", "), ESearchCase::CaseSensitive, ESearchDir::FromEnd)), TailBefore);
	TestEqual(TEXT("and the days left did not move"), Run->Clock->DaysUntilResolveFor(970), DaysLeftBefore);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
