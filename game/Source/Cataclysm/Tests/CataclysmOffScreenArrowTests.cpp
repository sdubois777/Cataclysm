// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Interface/CataclysmOffScreenArrow.h"

/**
 * WHERE THE ARROW FOR AN OFF-SCREEN HEADSTONE IS DRAWN (row 11 of the Death boss): on the line from the screen's centre to
 * the projected point, where it crosses the rectangle `InsetPx` inside the edge, pointing outward; reversed for a point
 * behind the camera; and none for a point on screen. Pure arithmetic on a 1920 by 1080 screen, so every figure below is
 * worked by hand. Prints "OFF-SCREEN ARROW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOffScreenArrowPlacementTest,
	"Cataclysm.OffScreenArrow.ItSitsInsideTheScreenEdgeOnTheLineToAnOffScreenPointAndNoneShowsForAnOnScreenOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOffScreenArrowPlacementTest::RunTest(const FString& Parameters)
{
	using Arrow = UCataclysmOffScreenArrow;
	const FVector2D Screen(1920.0, 1080.0);
	TestEqual(TEXT("set-up: the inset these figures were worked with"), Arrow::InsetPx, 40.0f);

	struct FCase
	{
		const TCHAR* Name;
		FVector Projected;
		FVector2D Tip;
		FVector2D Direction;
	};
	// THE CENTRE IS (960, 540); THE RECTANGLE RUNS 40 TO 1880 ACROSS AND 40 TO 1040 DOWN. The corner case: out by
	// (2000, 2000), which meets the bottom first, at a quarter of the way: (960 + 500, 540 + 500).
	const double Half = UE_DOUBLE_HALF_SQRT_2;
	const FCase Cases[] = {
		{TEXT("off the right"), FVector(3000.0, 540.0, 1.0), FVector2D(1880.0, 540.0), FVector2D(1.0, 0.0)},
		{TEXT("off the left"), FVector(-500.0, 540.0, 1.0), FVector2D(40.0, 540.0), FVector2D(-1.0, 0.0)},
		{TEXT("off the top"), FVector(960.0, -2000.0, 1.0), FVector2D(960.0, 40.0), FVector2D(0.0, -1.0)},
		{TEXT("off a corner"), FVector(2960.0, 2540.0, 1.0), FVector2D(1460.0, 1040.0), FVector2D(Half, Half)},
		{TEXT("behind the camera, projected right of centre: reversed, so to the left"), FVector(1060.0, 540.0, -1.0),
		 FVector2D(40.0, 540.0), FVector2D(-1.0, 0.0)},
	};
	FString Seen;
	for (const FCase& Case : Cases)
	{
		const FCataclysmEdgeArrow Made = Arrow::ArrowFor(Case.Projected, Screen);
		TestTrue(FString::Printf(TEXT("**%s: shown**"), Case.Name), Made.bShown);
		TestTrue(FString::Printf(TEXT("**%s: its point at (%.1f, %.1f), wanted (%.1f, %.1f)**"), Case.Name, Made.Tip.X,
								 Made.Tip.Y, Case.Tip.X, Case.Tip.Y),
				 Made.Tip.Equals(Case.Tip, 0.01));
		TestTrue(FString::Printf(TEXT("**%s: pointing (%.3f, %.3f), wanted (%.3f, %.3f)**"), Case.Name, Made.Direction.X,
								 Made.Direction.Y, Case.Direction.X, Case.Direction.Y),
				 Made.Direction.Equals(Case.Direction, 0.001));
		Seen += FString::Printf(TEXT("%s(%.0f, %.0f)"), Seen.IsEmpty() ? TEXT("") : TEXT(" "), Made.Tip.X, Made.Tip.Y);
	}

	// ON SCREEN, IN FRONT: NONE, edges included.
	for (const FVector OnScreen : {FVector(500.0, 500.0, 1.0), FVector(0.0, 0.0, 1.0), FVector(1920.0, 1080.0, 1.0)})
	{
		TestFalse(FString::Printf(TEXT("**none for a point on screen at (%.0f, %.0f)**"), OnScreen.X, OnScreen.Y),
				  Arrow::ArrowFor(OnScreen, Screen).bShown);
	}

	// ITS CORNERS: the point on the rectangle, the base 24 px back towards the centre and 18 px across.
	FVector2D Point;
	FVector2D Left;
	FVector2D Right;
	Arrow::CornersOf(Arrow::ArrowFor(FVector(3000.0, 540.0, 1.0), Screen), Point, Left, Right);
	TestTrue(TEXT("**its point is its tip**"), Point.Equals(FVector2D(1880.0, 540.0), 0.01));
	TestTrue(FString::Printf(TEXT("**its base 24 px back and 18 px across: (%.1f, %.1f) to (%.1f, %.1f)**"), Left.X, Left.Y,
							 Right.X, Right.Y),
			 Left.Equals(FVector2D(1856.0, 531.0), 0.01) && Right.Equals(FVector2D(1856.0, 549.0), 0.01));
	AddInfo(TEXT("OFF-SCREEN ARROW: ") + Seen);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
