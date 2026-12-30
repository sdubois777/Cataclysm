// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "HAL/PlatformTime.h"

/**
 * The up to three ways of a floor, of which Supply Lines' wagon takes one. The owner, 2026-12-24: "if it maps 3 routes at the
 * start and randomly picks one that would be good. Shortest/mid/longest type of deal". The rules are the coordinating session's.
 */
namespace CataclysmFloorWaysTest
{
	using FWays = FCataclysmFloorWay;

	/** A room at each side of the map and corridors two cells wide between them, each at its own height. */
	FCataclysmFloorPlan RoomsJoinedAt(const TArray<int32>& Heights)
	{
		FCataclysmFloorPlan Plan;
		Plan.Reset(48, 48);
		const auto Carve = [&Plan](int32 FromX, int32 FromY, int32 ToX, int32 ToY)
		{
			for (int32 Y = FMath::Min(FromY, ToY); Y <= FMath::Max(FromY, ToY); ++Y)
			{
				for (int32 X = FromX; X <= ToX; ++X)
				{
					Plan.Carve(FIntPoint(X, Y));
				}
			}
		};
		Carve(1, 20, 6, 25);
		Carve(37, 20, 42, 25);
		for (const int32 Height : Heights)
		{
			Carve(2, 22, 3, Height + 1);
			Carve(2, Height, 41, Height + 1);
			Carve(40, 22, 41, Height + 1);
		}
		Plan.Entrance = FIntPoint(3, 22);
		Plan.Exit = FIntPoint(40, 22);
		return Plan;
	}

	/** Whether something four metres wide can roll the way: every place of it is on open ground with room at its sides. */
	bool IsWide(const FCataclysmFloorPlan& Plan, const TArray<FVector2D>& Way)
	{
		for (int32 Leg = 1; Leg < Way.Num() - 1; ++Leg) // The last leg steps from a corner to the middle of the exit's cell.
		{
			const int32 Steps = FMath::CeilToInt(FVector2D::Distance(Way[Leg - 1], Way[Leg]) * 10.0);
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const FVector2D At = FMath::Lerp(Way[Leg - 1], Way[Leg], static_cast<double>(Step) / FMath::Max(1, Steps));
				for (const FVector2D& Side : {FVector2D(0.5, 0.0), FVector2D(-0.5, 0.0), FVector2D(0.0, 0.5), FVector2D(0.0, -0.5)})
				{
					if (!Plan.IsFloor(FIntPoint(FMath::RoundToInt(At.X + Side.X), FMath::RoundToInt(At.Y + Side.Y))))
					{
						return false;
					}
				}
			}
		}
		return true;
	}
}

// THREE CORRIDORS GIVE THREE WAYS, TWO GIVE TWO, ONE GIVES ONE, AND ONE MORE THAN TWICE AS LONG AS THE SHORTEST GIVES NONE.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorWaysDrawnTest,
	"Cataclysm.FloorWays.AFloorOfThreeCorridorsHasThreeWaysAndOneOfOneHasOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorWaysDrawnTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorWaysTest;
	constexpr int32 Straight = 22;
	constexpr int32 Round = 31;
	constexpr int32 FarRound = 7;
	const auto LengthBy = [](int32 Height)
	{
		const FCataclysmFloorPlan Alone = RoomsJoinedAt({Height});
		return FWays::LengthOf(FWays::ToTheExit(Alone, Alone.Entrance));
	};
	const auto WaysOf = [](const TArray<int32>& Heights)
	{
		const FCataclysmFloorPlan Plan = RoomsJoinedAt(Heights);
		return FWays::WaysToTheExit(Plan, Plan.Entrance);
	};
	TestTrue(TEXT("set-up: the far one is longer than the round one and at most twice the straight one"),
			 LengthBy(FarRound) > LengthBy(Round) + 5.0 && LengthBy(FarRound) < 2.0 * LengthBy(Straight));

	const TArray<FCataclysmWayFound> Three = WaysOf({Straight, Round, FarRound});
	if (TestEqual(TEXT("**three corridors, three ways**"), Three.Num(), 3))
	{
		TestTrue(TEXT("named"), Three[0].Which == ECataclysmWayLength::Shortest && Three[1].Which == ECataclysmWayLength::Middle
					 && Three[2].Which == ECataclysmWayLength::Longest);
		TestEqual(TEXT("the straight one"), Three[0].LengthCells, LengthBy(Straight), 0.5);
		TestEqual(TEXT("the round one"), Three[1].LengthCells, LengthBy(Round), 0.5);
		TestEqual(TEXT("the far one"), Three[2].LengthCells, LengthBy(FarRound), 0.5);
	}
	const TArray<FCataclysmWayFound> Two = WaysOf({Straight, Round});
	if (TestEqual(TEXT("**two corridors, two ways**"), Two.Num(), 2))
	{
		TestTrue(TEXT("the shortest and the longest"), Two[0].Which == ECataclysmWayLength::Shortest
					 && Two[1].Which == ECataclysmWayLength::Longest);
		TestEqual(TEXT("the round one again"), Two[1].LengthCells, LengthBy(Round), 0.5);
	}
	TestEqual(TEXT("**one corridor, one way**"), WaysOf({Straight}).Num(), 1);

	constexpr int32 TooFar = 45;
	TestTrue(TEXT("set-up: more than twice as long"), LengthBy(TooFar) > 2.0 * LengthBy(Straight));
	TestEqual(TEXT("**a corridor more than twice as long is no way for it**"), WaysOf({Straight, TooFar}).Num(), 1);

	// A SWERVE ROUND A BLOCK OF 5 BY 3 CELLS IN ONE CORRIDOR IS NO WAY OF ITS OWN.
	FCataclysmFloorPlan Swerve = RoomsJoinedAt({Straight});
	for (int32 X = 18; X <= 26; ++X)
	{
		for (int32 Y = Straight; Y <= Straight + 6; ++Y)
		{
			Swerve.Carve(FIntPoint(X, Y));
		}
	}
	for (int32 X = 20; X <= 24; ++X)
	{
		for (int32 Y = Straight + 2; Y <= Straight + 4; ++Y)
		{
			Swerve.Fill(FIntPoint(X, Y));
		}
	}
	TestEqual(TEXT("**nor is a swerve**"), FWays::WaysToTheExit(Swerve, Swerve.Entrance).Num(), 1);

	TestFalse(TEXT("a round is no place twice"), FWays::PassesAPlaceTwice({{0.0, 0.0}, {20.0, 0.0}, {20.0, 5.0}, {0.0, 5.0}}));
	TestTrue(TEXT("there and back is"), FWays::PassesAPlaceTwice({{0.0, 0.0}, {20.0, 0.0}, {20.0, 1.0}, {0.0, 1.0}}));
	return true;
}

// ON GENERATED FLOORS EVERY WAY IS ONE THE WAGON CAN ROLL, AND NO TWO ARE ONE. It writes down how many floors have three.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorWaysGeneratedTest,
	"Cataclysm.FloorWays.OnGeneratedFloorsEveryWayLeadsToTheWayOutAndNoTwoAreOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorWaysGeneratedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmFloorWaysTest;
	constexpr int32 Seeds = 40;
	for (const ECataclysmFloorLayout Layout : {ECataclysmFloorLayout::Halls, ECataclysmFloorLayout::Caverns,
											   ECataclysmFloorLayout::VoidTown, ECataclysmFloorLayout::WarField,
											   ECataclysmFloorLayout::LavaIslands})
	{
		int32 WithWays[4] = {0, 0, 0, 0};
		double Metres[3] = {0.0, 0.0, 0.0};
		int32 Counted[3] = {0, 0, 0};
		double Seconds = 0.0;
		double MostSeconds = 0.0;
		// MEASURED ONLY, to be read beside them: a third in place of a quarter and squares alone, which it was at first; squares
		// alone; ways that differ by a tenth; and ways of any length.
		struct FMeasured
		{
			const TCHAR* Name;
			double Share;
			double AtMost;
			bool bByPrice;
			int32 WithWays[4] = {0, 0, 0, 0};
		};
		FMeasured Measured[] = {{TEXT("a third, squares alone"), 1.0 / 3.0, FWays::LongestIsAtMost, false},
								{TEXT("squares alone"), FWays::DiffersByShare, FWays::LongestIsAtMost, false},
								{TEXT("differing by a tenth"), 0.1, FWays::LongestIsAtMost, true},
								{TEXT("of any length"), FWays::DiffersByShare, 100.0, true}};
		for (int32 Seed = 1; Seed <= Seeds; ++Seed)
		{
			FCataclysmFloorRequest Request;
			Request.Layout = Layout;
			Request.DungeonSeed = Seed * 7919;
			Request.bExitAlongTheWalk = true; // As in play.
			Request.bBossRoom = Seed % 4 == 0;
			const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
			const double Before = FPlatformTime::Seconds();
			const TArray<FCataclysmWayFound> Ways = FWays::WaysToTheExit(Plan, Plan.Entrance);
			const double Took = FPlatformTime::Seconds() - Before;
			Seconds += Took;
			MostSeconds = FMath::Max(MostSeconds, Took);

			const FString Which = FString::Printf(TEXT("layout %d seed %d"), static_cast<int32>(Layout), Seed);
			if (!TestTrue(Which + TEXT(": one way to three"), Ways.Num() >= 1 && Ways.Num() <= 3))
			{
				continue;
			}
			++WithWays[Ways.Num()];
			for (FMeasured& One : Measured)
			{
				++One.WithWays[FWays::WaysToTheExit(Plan, Plan.Entrance, One.Share, One.AtMost, One.bByPrice).Num()];
			}
			TestTrue(Which + TEXT(": the first is the way it had"), Ways[0].Points == FWays::ToTheExit(Plan, Plan.Entrance));
			for (int32 Index = 0; Index < Ways.Num(); ++Index)
			{
				const FCataclysmWayFound& Way = Ways[Index];
				const FString Whose = FString::Printf(TEXT("%s, way %d of %d"), *Which, Index + 1, Ways.Num());
				Metres[static_cast<int32>(Way.Which)] += Way.LengthCells * FCataclysmFloorGenerator::CellSizeCm / 100.0;
				++Counted[static_cast<int32>(Way.Which)];
				TestTrue(Whose + TEXT(": begins where the player arrives"),
						 FVector2D::Distance(Way.Points[0], FVector2D(Plan.Entrance)) < 1.0);
				TestTrue(Whose + TEXT(": ends at the way out"), Way.Points.Last().Equals(FVector2D(Plan.Exit), 0.001));
				TestTrue(Whose + TEXT(": at most twice the shortest"),
						 Way.LengthCells <= FWays::LongestIsAtMost * Ways[0].LengthCells + 0.001);
				TestTrue(Whose + TEXT(": no shorter than the one before it"),
						 Index == 0 || Way.LengthCells >= Ways[Index - 1].LengthCells - 0.001);
				for (int32 Other = 0; Other < Index; ++Other)
				{
					TestTrue(Whose + TEXT(": a way of its own"), FWays::AreDifferentWays(Way.Points, Ways[Other].Points));
				}
				if (Index == 0)
				{
					continue; // The way it had, which may be one cell wide where the floor has no wider one.
				}
				TestTrue(Whose + TEXT(": two cells wide"), IsWide(Plan, Way.Points));
				TestFalse(Whose + TEXT(": passes no place twice"), FWays::PassesAPlaceTwice(Way.Points));

				// ONCE IN THE ROOM OF THE BOSS, IT STAYS THERE.
				bool bIn = false;
				bool bLeft = false;
				for (int32 Leg = 1; Plan.HasBossRoom() && Leg < Way.Points.Num(); ++Leg)
				{
					for (double Share = 0.0; Share <= 1.0; Share += 0.02)
					{
						const FVector2D At = FMath::Lerp(Way.Points[Leg - 1], Way.Points[Leg], Share);
						const bool bNow =
							Plan.IsInBossRoomOrItsWall(FIntPoint(FMath::RoundToInt(At.X), FMath::RoundToInt(At.Y)));
						bLeft |= bIn && !bNow;
						bIn |= bNow;
					}
				}
				TestFalse(Whose + TEXT(": enters the boss's room only at its end"), bLeft);
			}
		}
		const auto Mean = [&Metres, &Counted](int32 Which) { return Counted[Which] ? Metres[Which] / Counted[Which] : 0.0; };
		AddInfo(FString::Printf(
			TEXT("WAYS OF LAYOUT %d over %d floors: %d with three, %d with two, %d with one; mean lengths %.0f m shortest, "
				 "%.0f m middle, %.0f m longest; %.1f ms a floor, %.1f ms at most"),
			static_cast<int32>(Layout), Seeds, WithWays[3], WithWays[2], WithWays[1], Mean(0), Mean(1), Mean(2),
			Seconds * 1000.0 / Seeds, MostSeconds * 1000.0));
		for (const FMeasured& One : Measured)
		{
			AddInfo(FString::Printf(TEXT("WAYS OF LAYOUT %d, %s: %d with three, %d with two, %d with one"),
									static_cast<int32>(Layout), One.Name, One.WithWays[3], One.WithWays[2], One.WithWays[1]));
		}
	}
	return true;
}

// EACH WAY HAS THE SAME CHANCE, and the same floor always gives the same one.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFloorWaysDrawTest,
	"Cataclysm.FloorWays.TheWagonTakesEachWayWithTheSameChance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFloorWaysDrawTest::RunTest(const FString& Parameters)
{
	for (int32 Ways = 1; Ways <= 3; ++Ways)
	{
		constexpr int32 Floors = 3000;
		int32 Taken[3] = {0, 0, 0};
		for (int32 Floor = 1; Floor <= Floors; ++Floor)
		{
			const int32 Seed = FCataclysmFloorGenerator::SeedForFloor(/*DungeonSeed=*/4711, Floor);
			const int32 Index = ACataclysmDungeonGameMode::SupplyWagonWayIndex(Seed, Ways);
			if (!TestTrue(TEXT("one of them"), Index >= 0 && Index < Ways)
				|| !TestEqual(TEXT("the same again"), ACataclysmDungeonGameMode::SupplyWagonWayIndex(Seed, Ways), Index))
			{
				return false;
			}
			++Taken[Index];
		}
		for (int32 Index = 0; Index < Ways; ++Index)
		{
			TestTrue(FString::Printf(TEXT("**%d of %d: %d of %d floors, a like share**"), Index + 1, Ways, Taken[Index], Floors),
					 FMath::Abs(Taken[Index] - Floors / Ways) < Floors / 20);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
