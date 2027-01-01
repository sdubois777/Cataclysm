// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmFieldSoil.h"
#include "Dungeon/CataclysmFieldStrip.h"

/**
 * The ground of War's battlefield as shapes and numbers: that it has no hole, that it stays under a red warning, and that prints, grooves and water lie
 * where somebody walked, drove or dug.
 *
 * WHAT THESE CANNOT SAY. Nothing is drawn here: whether it looks like mud is for the pictures of `tools/war_field_strip.py`.
 */
namespace CataclysmFieldSoilTest
{
	float FarFrom(const FVector2f& Place, const TArray<FVector2f>& Line)
	{
		float Nearest = 1.0e9f;
		for (int32 Leg = 0; Leg + 1 < Line.Num(); ++Leg)
		{
			const FVector2f Way = Line[Leg + 1] - Line[Leg], To = Place - Line[Leg];
			const float Share = FMath::Clamp((To | Way) / FMath::Max(Way.SizeSquared(), 1.0f), 0.0f, 1.0f);
			Nearest = FMath::Min(Nearest, (To - Way * Share).Size());
		}
		return Nearest;
	}

	/** Sixteen metres with nothing on them. */
	FCataclysmFieldMarks Bare()
	{
		FCataclysmFieldMarks Made;
		Made.Size = FVector2f(1600.0f, 1600.0f);
		Made.Seed = 5;
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldGroundHasNoHoleTest, "Cataclysm.FieldSoil.TheGroundHasNoHoleAndNothingOfItLiesTwice",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldGroundHasNoHoleTest::RunTest(const FString& Parameters)
{
	const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(CataclysmFieldStrip::Marks());
	TArray<FCataclysmFieldSoil::FSheet> Sheets;
	Soil.MakeSheets(Sheets);
	double Area = 0.0;
	int32 Triangles = 0, Bent = 0;
	for (const FCataclysmFieldSoil::FSheet& Sheet : Sheets)
	{
		for (int32 Corner = 0; Corner + 2 < Sheet.Corners.Num(); Corner += 3)
		{
			const FVector3f A = Sheet.Points[Sheet.Corners[Corner]], B = Sheet.Points[Sheet.Corners[Corner + 1]], C = Sheet.Points[Sheet.Corners[Corner + 2]];
			// SEEN FROM ABOVE: a hole would be missing from the sum, a fold would be taken from it.
			Area += 0.5 * static_cast<double>((B.Y - A.Y) * (C.X - A.X) - (B.X - A.X) * (C.Y - A.Y));
			++Triangles;
		}
		for (const FVector3f& Normal : Sheet.Normals)
		{
			Bent += FMath::Abs((Normal | Normal) - 1.0f) > 0.01f ? 1 : 0;
		}
	}
	const double Whole = static_cast<double>(CataclysmFieldStrip::SideCm) * CataclysmFieldStrip::SideCm;
	TestTrue(TEXT("seen from above the triangles fill the strip once and only once"), FMath::Abs(Area / Whole - 1.0) < 0.0005);
	TestTrue(TEXT("the strip has triangles"), Triangles > 5000);
	TestEqual(TEXT("normals that are not one long"), Bent, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldStaysUnderWarningsTest, "Cataclysm.FieldSoil.WalkedGroundStaysUnderARedWarning",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldStaysUnderWarningsTest::RunTest(const FString& Parameters)
{
	float Highest = -1000.0f, Lowest = 1000.0f;
	for (int32 Seed = 0; Seed < 12; ++Seed)
	{
		FCataclysmFieldMarks Marks = CataclysmFieldSoilTest::Bare();
		Marks.Seed = Seed;
		const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
		for (int32 Y = 0; Y < Soil.Deep; ++Y)
		{
			for (int32 X = 0; X < Soil.Wide; ++X)
			{
				const float Height = Soil.HeightAt(Soil.PlaceOf(X, Y));
				Highest = FMath::Max(Highest, Height);
				Lowest = FMath::Min(Lowest, Height);
			}
		}
	}
	// A warning's lowest piece lies 1.6 cm over the floor: `ACataclysmTelegraphMarker::LowestPieceOverTheFloorCm`.
	TestTrue(TEXT("no walked ground is higher than a warning's lowest piece"), Highest < 1.5f);
	TestTrue(TEXT("no walked ground lies more than nine centimetres under a body's feet"), Lowest > -9.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldPrintsWhereWalkedTest, "Cataclysm.FieldSoil.PrintsLieWhereSomebodyWalkedAndNowhereElse",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldPrintsWhereWalkedTest::RunTest(const FString& Parameters)
{
	FCataclysmFieldMarks Marks = CataclysmFieldSoilTest::Bare();
	Marks.Walks.Add({{FVector2f(100.0f, 200.0f), FVector2f(800.0f, 900.0f), FVector2f(1500.0f, 1400.0f)}, 1, 0.0f, 0.0f});
	const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
	int32 Near = 0, Far = 0;
	for (int32 Lay = 0; Lay < FCataclysmFieldSoil::PrintLays; ++Lay)
	{
		for (int32 Y = 0; Y < Soil.PrintsDeep; ++Y)
		{
			for (int32 X = 0; X < Soil.PrintsWide; ++X)
			{
				const FCataclysmFieldSoil::FPrint& Print = Soil.Steps[Soil.PrintAt(X, Y, Lay)];
				// THE OLD ONES, 64 and more, belong to nobody and lie thinly everywhere.
				if (Print.Deep > 0.0f && Print.Which < 64)
				{
					const FVector2f At = FVector2f(static_cast<float>(X) + Print.Up, static_cast<float>(Y) + Print.Right) * FCataclysmFieldSoil::PrintCm;
					(CataclysmFieldSoilTest::FarFrom(At, Marks.Walks[0].Points) < 75.0f ? Near : Far) += 1;
				}
			}
		}
	}
	TestTrue(TEXT("one person leaves a print for every step of 72 cm"), Near >= 22 && Near <= 28);
	TestEqual(TEXT("fresh prints away from the one who walked"), Far, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldTroddenTest, "Cataclysm.FieldSoil.WhereManyPassedPrintsLieOverOneAnotherAndElsewhereFew",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldTroddenTest::RunTest(const FString& Parameters)
{
	FCataclysmFieldMarks Marks = CataclysmFieldSoilTest::Bare();
	Marks.Stood.Add({FVector2f(400.0f, 800.0f), FVector2f(300.0f, 700.0f), 0.0f, 300});
	const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
	// PRINTS ON A SQUARE METRE, in the middle of where they stood and far from it.
	const auto OnAMetre = [&Soil](int32 FromX, int32 ToX)
	{
		int32 Prints = 0;
		for (int32 Lay = 0; Lay < FCataclysmFieldSoil::PrintLays; ++Lay)
		{
			for (int32 Y = 5; Y < 35; ++Y)
			{
				for (int32 X = FromX; X < ToX; ++X)
				{
					Prints += Soil.Steps[Soil.PrintAt(X, Y, Lay)].Deep > 0.0f ? 1 : 0;
				}
			}
		}
		return static_cast<float>(Prints) / (static_cast<float>((ToX - FromX) * 30) * 0.16f);
	};
	const float Trodden = OnAMetre(4, 16), Quiet = OnAMetre(25, 39);
	AddInfo(FString::Printf(TEXT("%.1f prints on a square metre where they stood, %.1f elsewhere"), Trodden, Quiet));
	TestTrue(TEXT("15 to 21 prints on a square metre where many stood"), Trodden >= 15.0f && Trodden <= 21.0f);
	TestTrue(TEXT("2 to 6 elsewhere"), Quiet >= 2.0f && Quiet <= 6.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldGroovesTest, "Cataclysm.FieldSoil.TwoGroovesFollowACartAndTheirMiddleIsInThePicture",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldGroovesTest::RunTest(const FString& Parameters)
{
	FCataclysmFieldMarks Marks = CataclysmFieldSoilTest::Bare();
	Marks.Tracks.Add({{FVector2f(-400.0f, 800.0f), FVector2f(2000.0f, 800.0f)}, 1.0f, 0, 0.3f});
	const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
	int32 Wrong = 0, Strong = 0, Jumps = 0;
	for (int32 X = 0; X < Soil.Wide; ++X)
	{
		for (int32 Y = 0; Y + 1 < Soil.Deep; ++Y)
		{
			const FCataclysmFieldSoil::FRut& Here = Soil.Ruts[0][Soil.IndexOf(X, Y)];
			const FCataclysmFieldSoil::FRut& Next = Soil.Ruts[0][Soil.IndexOf(X, Y + 1)];
			const float Power = FMath::Sqrt(Here.AlongCos * Here.AlongCos + Here.AlongSin * Here.AlongSin), Right = Soil.PlaceOf(X, Y).Y;
			// THE WHEELS run 74 cm to both sides of the way, and wander by five.
			const float Wheel = Right < 800.0f ? 726.0f : 874.0f;
			Strong += Power > 0.3f ? 1 : 0;
			Wrong += Power > 0.01f && FMath::Abs(FMath::Abs(Here.Aside) - FMath::Abs(Right - Wheel)) > 8.0f ? 1 : 0;
			// BETWEEN TWO POINTS the picture is mixed: where one of them has strength its neighbour may not stand on the groove's other side far away.
			Jumps += Power > 0.01f && FMath::Abs(Here.Aside - Next.Aside) > 40.0f ? 1 : 0;
		}
	}
	TestTrue(TEXT("the cart has left grooves"), Strong > 500);
	TestEqual(TEXT("points that are told a wrong way to the groove's middle"), Wrong, 0);
	TestEqual(TEXT("places where the picture would sweep over a groove that is not there"), Jumps, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldWaterTest, "Cataclysm.FieldSoil.WaterStandsInLowPlacesAndNotOnOpenGround",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldWaterTest::RunTest(const FString& Parameters)
{
	FCataclysmFieldMarks Marks = CataclysmFieldSoilTest::Bare();
	const FCataclysmFieldSoil Dry = FCataclysmFieldSoil::Of(Marks);
	float Most = -100.0f;
	for (const float Water : Dry.Water)
	{
		Most = FMath::Max(Most, Water);
	}
	TestTrue(TEXT("where the floor names no low place water stays two centimetres and more under the ground"), Most < -2.0f);
	Marks.Pools.Add({FVector2f(400.0f, 400.0f), 150.0f, 10.0f});
	Marks.Craters.Add({FVector2f(1100.0f, 1100.0f), 150.0f, 62.0f});
	const FCataclysmFieldSoil Wet = FCataclysmFieldSoil::Of(Marks);
	const auto WaterAt = [&Wet](float X, float Y) { return Wet.Water[Wet.IndexOf(FMath::RoundToInt32(X / FCataclysmFieldSoil::StepCm), FMath::RoundToInt32(Y / FCataclysmFieldSoil::StepCm))]; };
	TestTrue(TEXT("water stands in the low place"), WaterAt(400.0f, 400.0f) > 0.0f);
	TestTrue(TEXT("water stands in the crater"), WaterAt(1100.0f, 1100.0f) > 3.0f);
	TestTrue(TEXT("none stands between them"), WaterAt(400.0f, 1300.0f) < -2.0f);

	// ON THE WALLS OF A TRENCH, its ends above all. What stands at its bottom is not in this field, the picture knows it by the depth.
	FCataclysmFieldMarks Cut = CataclysmFieldSoilTest::Bare();
	FCataclysmFieldMarks::FTrench Trench;
	Trench.At = 500.0f;
	Trench.From = 400.0f;
	Trench.To = 1200.0f;
	Cut.Trenches.Add(Trench);
	const FCataclysmFieldSoil WithATrench = FCataclysmFieldSoil::Of(Cut);
	float Highest = -100.0f;
	for (const float Water : WithATrench.Water)
	{
		Highest = FMath::Max(Highest, Water);
	}
	TestTrue(TEXT("**no water stands on a trench's walls**"), Highest < -2.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldTrenchFitsItsBoardsTest, "Cataclysm.FieldSoil.TheTrenchLeavesItsBoardsFreeAndCoversTheNearOnes",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldTrenchFitsItsBoardsTest::RunTest(const FString& Parameters)
{
	// THE PIECES' OWN NUMBERS, in cm behind the near brim: the far boards stand at 255 and the earth stays 7 cm behind them; the near boards stand at 17 with their tops
	// 9 cm or more under the ground, so the earth over them must be higher than that; baskets and stakes stand on the bank at 322.
	constexpr float FarEarth = 262.0f, NearBoards = 17.0f, NearBoardsTop = -9.0f, Baskets = 322.0f;
	int32 InTheBoards = 0, BoardsSeen = 0, NoBank = 0, Asked = 0;
	float Nearest = 1.0e6f, Farthest = 0.0f;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		FCataclysmFieldMarks Marks;
		Marks.Size = FVector2f(1600.0f, 2400.0f);
		Marks.Seed = Seed * 37;
		Marks.Trenches.Add({600.0f, -200.0f, 2600.0f});
		const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
		TArray<FCataclysmFieldSoil::FSheet> Sheets;
		Soil.MakeSheets(Sheets);
		for (const FCataclysmFieldSoil::FSheet& Sheet : Sheets)
		{
			for (const FVector3f& Point : Sheet.Points)
			{
				const float Behind = Point.X - 600.0f;
				// THE WALL, above the water at its foot and below the ground.
				if (Behind > 140.0f && Behind < 322.0f && Point.Z > 5.0f - FCataclysmFieldSoil::TrenchWaterCm && Point.Z < -5.0f)
				{
					Nearest = FMath::Min(Nearest, Behind);
					Farthest = FMath::Max(Farthest, Behind);
					InTheBoards += Behind < FarEarth ? 1 : 0;
				}
			}
		}
		for (float Y = 10.0f; Y < 2400.0f; Y += 5.0f)
		{
			++Asked;
			BoardsSeen += Soil.HeightAt(FVector2f(600.0f + NearBoards + 1.0f, Y)) < NearBoardsTop + 1.0f ? 1 : 0;
			NoBank += Soil.HeightAt(FVector2f(600.0f + Baskets, Y)) < 15.0f ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("TRENCH: its far earth lies %.0f to %.0f cm behind the near brim"), Nearest, Farthest));
	TestTrue(TEXT("places were asked"), Asked > 5000);
	TestEqual(TEXT("points of the far wall that stand in front of 262 cm, in its boards"), InTheBoards, 0);
	TestEqual(TEXT("places where the earth does not cover the top of the near boards"), BoardsSeen, 0);
	TestEqual(TEXT("places where the bank is lower than 15 cm under its baskets"), NoBank, 0);
	TestTrue(TEXT("the far wall still wanders"), Farthest - Nearest > 8.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldBrowTest, "Cataclysm.FieldSoil.BehindTheBrowNothingOfTheGroundIsSeen",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmFieldBrowTest::RunTest(const FString& Parameters)
{
	constexpr float Brow = 1200.0f, Square = FCataclysmFieldSoil::SquareCm, Steepest = 3.5f, Uneven = 60.0f;
	int32 Asked = 0, Torn = 0, Higher = 0, EndsSeen = 0, Drawn = 0, DrawnElsewhere = 0;
	float Widest = 0.0f, Nearest = 1.0e6f, Farthest = 0.0f;
	for (int32 Seed = 1; Seed <= 6; ++Seed)
	{
		FCataclysmFieldMarks Marks;
		// SIXTEEN METRES PAST THE BROW, as on a floor.
		Marks.Size = FVector2f(2800.0f, 3200.0f);
		Marks.Seed = Seed * 41;
		Marks.FallsAt = Brow;
		const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
		// WHAT IS DRAWN IS THIS GROUND: the sheets once had a level floor ten metres down, where a number for "no water" was higher than the fall.
		TArray<FCataclysmFieldSoil::FSheet> Sheets;
		Soil.MakeSheets(Sheets);
		for (const FCataclysmFieldSoil::FSheet& Sheet : Sheets)
		{
			for (const FVector3f& Point : Sheet.Points)
			{
				if (Point.X > Brow + FCataclysmFieldSoil::BrowCm + 1.0f)
				{
					++Drawn;
					DrawnElsewhere += FMath::Abs(Point.Z - Soil.HeightAt(FVector2f(Point.X, Point.Y))) > 1.0f ? 1 : 0;
				}
			}
		}
		for (float Y = Square; Y < Marks.Size.Y; Y += Square)
		{
			float Edge = 0.0f;
			for (float X = Brow; X < Marks.Size.X; X += Square)
			{
				const float Here = Soil.HeightAt(FVector2f(X, Y));
				++Asked;
				Higher += Here > FCataclysmFieldSoil::HighestWalkedCm ? 1 : 0;
				// NO SHARDS: a corner lies as far below the one before it as the fall is steep, give or take the unevenness, and never above it by more than that.
				const float Down = Here - Soil.HeightAt(FVector2f(X + Square, Y)), Aside = FMath::Abs(Here - Soil.HeightAt(FVector2f(X, Y - Square)));
				Torn += Down > Steepest * Square + Uneven || Down < -Uneven || Aside > Steepest * Square + Uneven ? 1 : 0;
				Widest = FMath::Max(Widest, Aside);
			}
			// WHERE IT HAS FALLEN by half a metre.
			for (float X = Brow; X < Brow + FCataclysmFieldSoil::BrowCm && Edge == 0.0f; X += 5.0f)
			{
				Edge = Soil.HeightAt(FVector2f(X, Y)) < -50.0f ? X - Brow : 0.0f;
			}
			Nearest = FMath::Min(Nearest, Edge);
			Farthest = FMath::Max(Farthest, Edge);
			// THE GAME'S CAMERA at its nearest, at its usual place and at its farthest from whoever stands at the very brow: 60 degrees down, and he is 90 high.
			for (const float Boom : {500.0f, 800.0f, 1200.0f})
			{
				const float From = Brow - 0.5f * Boom, High = 90.0f + 0.8660254f * Boom;
				float Skyline = -1.0e6f;
				for (float X = Brow; X < Brow + FCataclysmFieldSoil::BrowCm; X += 10.0f)
				{
					Skyline = FMath::Max(Skyline, (Soil.HeightAt(FVector2f(X, Y)) - High) / (X - From));
				}
				for (float X = Brow + FCataclysmFieldSoil::BrowCm; X <= Marks.Size.X; X += Square)
				{
					EndsSeen += (Soil.HeightAt(FVector2f(X, Y)) - High) / (X - From) > Skyline ? 1 : 0;
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("BROW: its edge lies %.0f to %.0f cm past the walked ground; neighbours along it differ by at most %.0f cm"), Nearest, Farthest, Widest));
	TestTrue(TEXT("places were asked"), Asked > 2000 && Drawn > 2000);
	TestEqual(TEXT("**points of the model that lie elsewhere than the fall**"), DrawnElsewhere, 0);
	TestEqual(TEXT("**neighbouring corners that differ by more than the fall and 60 cm**"), Torn, 0);
	TestEqual(TEXT("places past the brow that are higher than walked ground"), Higher, 0);
	TestEqual(TEXT("**places past the first three metres that the game's camera sees**"), EndsSeen, 0);
	TestTrue(TEXT("its edge wanders by more than a metre"), Farthest - Nearest > 100.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
