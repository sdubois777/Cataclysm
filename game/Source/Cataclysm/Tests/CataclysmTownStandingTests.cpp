// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Dungeon/CataclysmTownStanding.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace CataclysmTownStandingTest
{
	using EKind = ECataclysmTownPieceKind;
	constexpr double Cell = 400.0;

	/** What was found wrong on one floor, or is only counted. */
	struct FLooked
	{
		int32 Plots = 0, EmptyPlots = 0;
		int32 Meetings = 0;
		FString FirstMeeting;
		int32 Ways = 0, BlockedWays = 0;
		FString FirstBlocked;
		int32 OverWalked = 0;
		FString FirstOverWalked;
		double FarthestOver = 0.0;
		int32 HighBefore = 0;
		int32 Sides = 0, UnseenSides = 0;

		/** The unseen ones by what the closed cell is, `ECataclysmTownCell`. */
		int32 UnseenBy[9] = {};
		FString FirstUnseen;
		int32 Houses = 0, Twins = 0, Ruins = 0, Arms = 0;
	};

	FVector2D Turned(double X, double Y, double Yaw)
	{
		const double Turn = FMath::DegreesToRadians(Yaw), C = FMath::Cos(Turn), S = FMath::Sin(Turn);
		return FVector2D(X * C - Y * S, X * S + Y * C);
	}

	/** Whether a place lies in a turned box, made larger by `More` on every side. */
	bool IsIn(const FVector2D& Place, const FVector2D& Middle, const FVector2D& Half, double Yaw, double More)
	{
		const FVector2D In = Turned(Place.X - Middle.X, Place.Y - Middle.Y, -Yaw);
		return FMath::Abs(In.X) < Half.X + More && FMath::Abs(In.Y) < Half.Y + More;
	}

	/** One piece as it is drawn: a turned box. */
	struct FDrawn
	{
		FVector2D Middle, Half;
		double Yaw = 0.0;
		bool bFlat = false;
	};

	FLooked Look(const FCataclysmFloorPlan& Plan, const FCataclysmTownStanding& Town)
	{
		FLooked Found;
		const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
		const FVector2D Corner(-Plan.Width * Cell * 0.5, -Plan.Height * Cell * 0.5);
		const auto CellAt = [&](const FVector2D& Place) { return FIntPoint(FMath::FloorToInt32((Place.X - Corner.X) / Cell), FMath::FloorToInt32((Place.Y - Corner.Y) / Cell)); };
		const auto MiddleOf = [&](const FIntPoint& At) { return Corner + FVector2D(At.X + 0.5, At.Y + 0.5) * Cell; };

		TArray<FDrawn> Drawn;
		for (const FCataclysmTownPlaced& One : Town.Pieces)
		{
			const FCataclysmTownPieceRow& Row = Rows[One.Row];
			const double Scale = One.Place.GetScale3D().X, Yaw = One.Place.Rotator().Yaw;
			const FVector At = One.Place.GetLocation();
			FDrawn Box;
			const FVector2D Off = Turned((Row.Low.X + Row.High.X) * 0.5 * Scale, (Row.Low.Y + Row.High.Y) * 0.5 * Scale, Yaw);
			Box.Middle = FVector2D(At.X, At.Y) + Off;
			Box.Half = FVector2D(Row.High.X - Row.Low.X, Row.High.Y - Row.Low.Y) * (0.5 * Scale);
			Box.Yaw = Yaw;
			Box.bFlat = Row.High.Z * One.Place.GetScale3D().Z + At.Z < 22.0 || Row.Kind == EKind::GrowthOnWall || Row.Kind == EKind::Slime || Row.Kind == EKind::Rafters
				|| Row.Kind == EKind::City || Row.Kind == EKind::ArmToCity || Row.Kind == EKind::Sunken;
			Drawn.Add(Box);
			Found.Arms += Row.Kind == EKind::ArmStanding || Row.Kind == EKind::ArmOverEdge || Row.Kind == EKind::ArmRoundHouse ? 1 : 0;
			Found.Ruins += Row.Kind == EKind::HouseRuin ? 1 : 0;
			if (Row.Kind == EKind::House)
			{
				++Found.Houses;
				bool bTwin = false;
				for (const FCataclysmTownPlaced& Other : Town.Pieces)
				{
					bTwin |= &Other != &One && Other.Row == One.Row && FVector::Dist2D(Other.Place.GetLocation(), At) < FCataclysmTownStanding::TwinsApartCm;
				}
				Found.Twins += bTwin ? 1 : 0;
			}
			// WHAT IS HIGHER THAN A STEP AND STANDS OVER WALKED GROUND has to be in a block that stops, its own or another's. Arms hang over the edge and are looked at by their blocks, and a corner's box holds the ground between its two walls.
			if (!Box.bFlat && Row.Kind != EKind::Corner && Row.Kind != EKind::ArmRoundHouse && Row.Kind != EKind::ArmOverEdge && Row.Kind != EKind::ArmStanding)
			{
				double Farthest = 0.0;
				for (int32 Step = 0; Step < 64; ++Step)
				{
					const double Along = (Step % 16) / 8.0 - 1.0;
					const int32 Side = Step / 16;
					const FVector2D On = Turned((Side == 0 ? 1.0 : Side == 1 ? -1.0 : Along) * Box.Half.X, (Side == 2 ? 1.0 : Side == 3 ? -1.0 : Along) * Box.Half.Y, Yaw);
					const FVector2D Place = Box.Middle + On;
					const FIntPoint Here = CellAt(Place);
					if (!Plan.IsFloor(Here))
					{
						continue;
					}
					// HOW FAR FROM CLOSED GROUND, and not in a block.
					const FVector2D In = Place - MiddleOf(Here);
					double Far = 1.0e9;
					for (int32 Beside = 0; Beside < 9; ++Beside)
					{
						const FIntPoint Way(Beside % 3 - 1, Beside / 3 - 1);
						const FVector2D Away(FMath::Max(0.0, FMath::Abs(In.X - Way.X * Cell) - Cell * 0.5), FMath::Max(0.0, FMath::Abs(In.Y - Way.Y * Cell) - Cell * 0.5));
						Far = Plan.IsFloor(Here + Way) ? Far : FMath::Min(Far, Away.Size());
					}
					for (const FCataclysmTownSolid& Solid : Town.Blocked)
					{
						Far = IsIn(Place, FVector2D(Solid.Foot.X, Solid.Foot.Y), FVector2D(Solid.Size.X, Solid.Size.Y) * 0.5, Solid.YawDegrees, 45.0) ? 0.0 : Far;
					}
					Farthest = FMath::Max(Farthest, Far);
				}
				if (Farthest > 35.0)
				{
					++Found.OverWalked;
					Found.FirstOverWalked = Found.FirstOverWalked.IsEmpty() ? FString(Row.Name) : Found.FirstOverWalked;
				}
				Found.FarthestOver = FMath::Max(Found.FarthestOver, Farthest);
			}
		}

		// EVERY PLOT HAS SOMETHING ON IT.
		for (const FCataclysmTownHouse& House : Plan.Town.Houses)
		{
			++Found.Plots;
			bool bFilled = false;
			for (const FCataclysmTownPlaced& One : Town.Pieces)
			{
				const EKind Kind = Rows[One.Row].Kind;
				const FVector At = One.Place.GetLocation();
				bFilled |= (Kind == EKind::House || Kind == EKind::HouseRuin || Kind == EKind::HouseLow) && House.Cells.Contains(CellAt(FVector2D(At.X, At.Y)));
			}
			Found.EmptyPlots += bFilled ? 0 : 1;
		}

		// NO TWO THINGS STAND IN EACH OTHER, but what is built together.
		for (int32 A = 0; A < Town.Blocked.Num(); ++A)
		{
			for (int32 B = A + 1; B < Town.Blocked.Num(); ++B)
			{
				const FCataclysmTownSolid& One = Town.Blocked[A];
				const FCataclysmTownSolid& Other = Town.Blocked[B];
				if (One.Group == Other.Group || FVector::Dist2D(One.Foot, Other.Foot) > 0.5 * (One.Size.Size2D() + Other.Size.Size2D()))
				{
					continue;
				}
				bool bMeet = false;
				for (int32 Turn = 0; Turn < 2 && !bMeet; ++Turn)
				{
					const FCataclysmTownSolid& Mine = Turn ? Other : One;
					const FCataclysmTownSolid& Theirs = Turn ? One : Other;
					for (int32 Step = 0; Step < 25 * 25 && !bMeet; ++Step)
					{
						const FVector2D On = Turned((Step % 25 / 12.0 - 1.0) * Mine.Size.X * 0.5, (Step / 25 / 12.0 - 1.0) * Mine.Size.Y * 0.5, Mine.YawDegrees);
						bMeet = IsIn(FVector2D(Mine.Foot.X, Mine.Foot.Y) + On, FVector2D(Theirs.Foot.X, Theirs.Foot.Y), FVector2D(Theirs.Size.X, Theirs.Size.Y) * 0.5, Theirs.YawDegrees, -25.0);
					}
				}
				if (bMeet)
				{
					++Found.Meetings;
					if (Found.FirstMeeting.IsEmpty())
					{
						Found.FirstMeeting = FString::Printf(TEXT("kinds %d and %d at cell (%d, %d)"), static_cast<int32>(One.Kind), static_cast<int32>(Other.Kind), CellAt(FVector2D(One.Foot.X, One.Foot.Y)).X, CellAt(FVector2D(One.Foot.X, One.Foot.Y)).Y);
					}
				}
			}
			// THE CAMERA LOOKS ALONG PLUS X. A column may stand before walked ground: `docs/Void_Town_Plan.md`.
			const FCataclysmTownSolid& High = Town.Blocked[A];
			if (High.Size.Z > 105.0 && High.Kind != ECataclysmTownCell::Column && High.Kind != ECataclysmTownCell::Fountain)
			{
				const double Turn = FMath::DegreesToRadians(High.YawDegrees);
				const double Back = 0.5 * (FMath::Abs(FMath::Cos(Turn)) * High.Size.X + FMath::Abs(FMath::Sin(Turn)) * High.Size.Y);
				Found.HighBefore += Plan.IsFloor(CellAt(FVector2D(High.Foot.X + Back + 200.0, High.Foot.Y))) && !High.bOnWalkedGround ? 1 : 0;
			}
		}

		// A BODY GOES FROM THE MIDDLE OF EVERY WALKED CELL to the next.
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint Here = Plan.CellAt(Index);
			if (!Plan.IsFloor(Here))
			{
				continue;
			}
			for (const FIntPoint& Way : {FIntPoint(1, 0), FIntPoint(0, 1)})
			{
				if (!Plan.IsFloor(Here + Way))
				{
					continue;
				}
				++Found.Ways;
				bool bBlocked = false;
				for (const FCataclysmTownSolid& Solid : Town.Blocked)
				{
					if (!Solid.bOnWalkedGround || FVector2D::Distance(MiddleOf(Here), FVector2D(Solid.Foot.X, Solid.Foot.Y)) > 900.0)
					{
						continue;
					}
					for (int32 Step = 0; Step <= 10; ++Step)
					{
						const bool bHere = IsIn(MiddleOf(Here) + FVector2D(Way.X, Way.Y) * (Step * Cell * 0.1), FVector2D(Solid.Foot.X, Solid.Foot.Y), FVector2D(Solid.Size.X, Solid.Size.Y) * 0.5, Solid.YawDegrees, FCataclysmTownStanding::BodyRoundCm);
						Found.FirstBlocked = bHere && Found.FirstBlocked.IsEmpty() ? FString::Printf(TEXT("kind %d at cell (%d, %d)"), static_cast<int32>(Solid.Kind), Here.X, Here.Y) : Found.FirstBlocked;
						bBlocked |= bHere;
					}
				}
				Found.BlockedWays += bBlocked ? 1 : 0;
			}
			// WHERE ONE IS STOPPED AT CLOSED GROUND something is seen, at most 60 cm farther.
			for (const FIntPoint& Way : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				const int32 Beside = Plan.IndexOf(Here + Way);
				if (Beside == INDEX_NONE || Plan.IsFloor(Here + Way) || Plan.Town.Cells[Beside] == ECataclysmTownCell::Depth)
				{
					continue;
				}
				for (const double Along : {-120.0, 0.0, 120.0})
				{
					++Found.Sides;
					bool bSeen = false;
					for (const double Far : {5.0, 32.0, 59.0})
					{
						const FVector2D Place = MiddleOf(Here) + FVector2D(Way.X, Way.Y) * (Cell * 0.5 + Far) + FVector2D(Way.Y, Way.X) * Along;
						for (const FDrawn& Box : Drawn)
						{
							bSeen |= !Box.bFlat && IsIn(Place, Box.Middle, Box.Half, Box.Yaw, 0.0);
						}
					}
					if (!bSeen && Found.FirstUnseen.IsEmpty())
					{
						Found.FirstUnseen = FString::Printf(TEXT("kind %d beside cell (%d, %d), toward (%d, %d), %d along"), static_cast<int32>(Plan.Town.Cells[Beside]), Here.X, Here.Y, Way.X, Way.Y, static_cast<int32>(Along));
					}
					Found.UnseenSides += bSeen ? 0 : 1;
					Found.UnseenBy[static_cast<int32>(Plan.Town.Cells[Beside])] += bSeen ? 0 : 1;
				}
			}
		}
		return Found;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownStandingTest, "Cataclysm.TownStanding.EveryPlotIsFilledAndEveryWayStaysFree",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Two hundred towns, every fifth with its chapel kept for a boss: what stands on them, looked at from the plan alone. */
bool FCataclysmTownStandingTest::RunTest(const FString&)
{
	using namespace CataclysmTownStandingTest;
	constexpr int32 Towns = 200;
	FLooked All;
	int32 Made = 0, FewestArms = 99, MostArms = 0, Different = 0;
	for (int32 Seed = 1; Seed <= Towns; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::VoidTown;
		Request.bBossRoom = Seed % 5 == 0;
		const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		const FCataclysmTownStanding Town = FCataclysmTownStanding::Of(Plan), Again = FCataclysmTownStanding::Of(Plan);
		if (Plan.Town.IsEmpty())
		{
			continue;
		}
		++Made;
		bool bSame = Town.Pieces.Num() == Again.Pieces.Num() && Town.Blocked.Num() == Again.Blocked.Num();
		for (int32 Index = 0; bSame && Index < Town.Pieces.Num(); ++Index)
		{
			bSame = Town.Pieces[Index].Row == Again.Pieces[Index].Row && Town.Pieces[Index].Place.Equals(Again.Pieces[Index].Place, 0.0);
		}
		Different += bSame ? 0 : 1;
		const FLooked One = Look(Plan, Town);
		All.Plots += One.Plots;
		All.EmptyPlots += One.EmptyPlots;
		All.Meetings += One.Meetings;
		All.Ways += One.Ways;
		All.BlockedWays += One.BlockedWays;
		All.OverWalked += One.OverWalked;
		All.HighBefore += One.HighBefore;
		All.Sides += One.Sides;
		All.UnseenSides += One.UnseenSides;
		All.FirstUnseen = All.FirstUnseen.IsEmpty() ? One.FirstUnseen : All.FirstUnseen;
		All.Houses += One.Houses;
		All.Ruins += One.Ruins;
		All.Twins += One.Twins;
		FewestArms = FMath::Min(FewestArms, One.Arms);
		MostArms = FMath::Max(MostArms, One.Arms);
		if (One.Meetings > 0 && All.FirstMeeting.IsEmpty())
		{
			All.FirstMeeting = FString::Printf(TEXT("seed %d: %s"), Seed, *One.FirstMeeting);
		}
		if (One.BlockedWays > 0 && All.FirstBlocked.IsEmpty())
		{
			All.FirstBlocked = FString::Printf(TEXT("seed %d: %s"), Seed, *One.FirstBlocked);
		}
		if (One.OverWalked > 0 && All.FirstOverWalked.IsEmpty())
		{
			All.FirstOverWalked = FString::Printf(TEXT("seed %d: %s"), Seed, *One.FirstOverWalked);
		}
	}
	AddInfo(FString::Printf(TEXT("TOWN STANDING: %d towns, %.1f houses, %.1f ruins and %d to %d arms on one; %d of %d houses have their twin in sight; nothing is seen at %d of %d places where closed ground stops one"),
							Made, static_cast<double>(All.Houses) / FMath::Max(1, Made), static_cast<double>(All.Ruins) / FMath::Max(1, Made), FewestArms, MostArms, All.Twins, All.Houses, All.UnseenSides, All.Sides));
	TestEqual(TEXT("every seed gives a town"), Made, Towns);
	TestEqual(TEXT("**plots with nothing on them**"), All.EmptyPlots, 0);
	TestEqual(FString::Printf(TEXT("**things that stand in each other** (%s)"), *All.FirstMeeting), All.Meetings, 0);
	TestEqual(FString::Printf(TEXT("**ways that are not free, of %d** (%s)"), All.Ways, *All.FirstBlocked), All.BlockedWays, 0);
	TestEqual(FString::Printf(TEXT("**pieces over walked ground that stop nobody there** (%s)"), *All.FirstOverWalked), All.OverWalked, 0);
	TestEqual(TEXT("**high things with walked ground straight behind them**"), All.HighBefore, 0);
	TestEqual(TEXT("**the same seed gives other pieces**"), Different, 0);
	TestTrue(TEXT("**four to seven arms, or three where the edge has no more room**"), FewestArms >= 3 && MostArms <= FCataclysmTownStanding::MostArms);
	TestEqual(FString::Printf(TEXT("**places where closed ground stops one and nothing is seen within 60 cm** (%s)"), *All.FirstUnseen), All.UnseenSides, 0);
	TestTrue(TEXT("of ten houses at most one has its twin in sight"), All.Twins * 10 <= All.Houses);
	return true;
}

#endif
