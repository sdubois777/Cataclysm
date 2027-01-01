// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Dungeon/CataclysmTownScreens.h"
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
		int32 Houses = 0, Twins = 0, Ruins = 0, Arms = 0, ArmsRoundHouses = 0;
		int32 Hidden = 0;
		FString FirstHidden;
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

	/** Whether an arm is between the camera and the chest or the head of anybody near it. The ray goes back along -X and up by 60 degrees, in steps of 8 cm. */
	bool HidesSomebody(const FCataclysmFloorPlan& Plan, const TArray<FCataclysmTownPiecePart>& Parts)
	{
		const FVector2D Corner(Plan.Width * Cell * 0.5, Plan.Height * Cell * 0.5);
		for (const FCataclysmTownPiecePart& Part : Parts)
		{
			const double Farthest = (Part.HighCm - 110.0) / 1.7320508;
			if (Farthest < 0.0)
			{
				continue;
			}
			const double Round = Part.Half.Size();
			for (double X = Part.Middle.X - Round; X <= Part.Middle.X + Round + Farthest; X += 40.0)
			{
				for (double Y = Part.Middle.Y - Round; Y <= Part.Middle.Y + Round; Y += 20.0)
				{
					const FIntPoint Here(FMath::FloorToInt32((X + Corner.X) / Cell), FMath::FloorToInt32((Y + Corner.Y) / Cell));
					const FVector2D In = FVector2D(X, Y) + Corner - FVector2D(Here.X + 0.5, Here.Y + 0.5) * Cell;
					// NOT IN THE STRIP AT A CELL'S EDGE: a body's middle does not come nearer to what stops it.
					if (!Plan.IsFloor(Here) || FMath::Max(FMath::Abs(In.X), FMath::Abs(In.Y)) > 130.0)
					{
						continue;
					}
					for (const double Height : {110.0, 165.0})
					{
						for (double Back = 0.0; Back < Farthest; Back += 8.0)
						{
							const double Up = Height + Back * 1.7320508;
							if (Up > Part.LowCm && Up < Part.HighCm && IsIn(FVector2D(X - Back, Y), Part.Middle, Part.Half, Part.YawDegrees, 0.0))
							{
								return true;
							}
						}
					}
				}
			}
		}
		return false;
	}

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
			const TArray<FCataclysmTownPiecePart> Parts = FCataclysmTownStanding::PartsOf(One);
			for (const FCataclysmTownPiecePart& Part : Parts)
			{
				// AN ARM IS SEEN WHERE IT LIES, not wherever its whole box reaches.
				FDrawn Length;
				Length.Middle = Part.Middle;
				Length.Half = Part.Half;
				Length.Yaw = Part.YawDegrees;
				Length.bFlat = Part.HighCm < 22.0f || Part.LowCm > 120.0f;
				Drawn.Add(Length);
			}
			Found.Hidden += Parts.IsEmpty() || !HidesSomebody(Plan, Parts) ? 0 : 1;
			Found.FirstHidden = Found.FirstHidden.IsEmpty() && Found.Hidden > 0 ? FString::Printf(TEXT("%s at cell (%d, %d)"), Row.Name, CellAt(FVector2D(At.X, At.Y)).X, CellAt(FVector2D(At.X, At.Y)).Y) : Found.FirstHidden;
			Found.ArmsRoundHouses += Row.Kind == EKind::ArmRoundHouse ? 1 : 0;
			FDrawn Box;
			const FVector2D Off = Turned((Row.Low.X + Row.High.X) * 0.5 * Scale, (Row.Low.Y + Row.High.Y) * 0.5 * Scale, Yaw);
			Box.Middle = FVector2D(At.X, At.Y) + Off;
			Box.Half = FVector2D(Row.High.X - Row.Low.X, Row.High.Y - Row.Low.Y) * (0.5 * Scale);
			Box.Yaw = Yaw;
			Box.bFlat = !Parts.IsEmpty() || Row.High.Z * One.Place.GetScale3D().Z + At.Z < 22.0 || Row.Kind == EKind::GrowthOnWall || Row.Kind == EKind::Slime || Row.Kind == EKind::Rafters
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
			if (!Box.bFlat && Row.Kind != EKind::Corner && Parts.IsEmpty() && Row.Kind != EKind::FountainEye)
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
				// THE GROUPS ON OPEN GROUND are gone round: another test asks whether one can.
				if (!Plan.IsFloor(Here + Way) || Town.Groups.Contains(Here) || Town.Groups.Contains(Here + Way))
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

	/** What is on the way of one town, and what its groups take. */
	struct FOnTheWay
	{
		int32 Screens = 0, Empty = 0, Full = 0;

		/** Empty ones on which no group may stand: all their ground is in the boss's room or within three cells of the start, the stairs or the chapel's door. */
		int32 WithoutRoom = 0;
		int32 Walked = 0, Taken = 0, Barred = 0, Nests = 0, ArmsNear = 0;

		/** Groups too near to each other or to a door, a cell of one that is no ground, a thing higher than 2.3 m. */
		int32 Wrong = 0;
		FString FirstWrong;

		/** Ways the widest creature cannot go any more, and places of a wagon that something solid stands in. */
		int32 Closed = 0, WagonWays = 0, WagonStops = 0;

		/** Cells closed for the wagon that are neither a group's nor at a column's foot, and plans on which it has no way to the stairs. */
		int32 ClosedForNothing = 0, NoWagonWay = 0;
		FString FirstStop;
	};

	FOnTheWay LookAlongTheWay(const FCataclysmFloorPlan& Plan, const FCataclysmTownStanding& Town)
	{
		FOnTheWay Found;
		const auto IsNear = [](const FIntPoint& A, const FIntPoint& B, int32 Cells) { return FMath::Abs(A.X - B.X) <= Cells && FMath::Abs(A.Y - B.Y) <= Cells; };
		const auto IsAtADoor = [&](const FIntPoint& At) { return IsNear(At, Plan.Entrance, 3) || IsNear(At, Plan.Exit, 3) || IsNear(At, Plan.Town.ChapelDoor, 3) || Plan.BossRoom.Contains(At); };
		for (const ECataclysmFloorCell One : Plan.Cells)
		{
			Found.Walked += One == ECataclysmFloorCell::Floor ? 1 : 0;
		}
		Found.Taken = Town.Groups.Num();
		for (const FCataclysmTownScreen& Screen : FCataclysmTownScreens::Of(Plan, Town.Pieces))
		{
			++Found.Screens;
			Found.Full += Screen.IsFull() ? 1 : 0;
			if (!Screen.IsEmpty())
			{
				continue;
			}
			int32 Room = 0;
			for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
			{
				const FIntPoint At = Plan.CellAt(Index);
				Room += Plan.IsFloor(At) && !IsAtADoor(At) && FCataclysmTownScreens::Shows(Screen.Player, FVector2D(At.X + 0.5, At.Y + 0.5) * Cell) ? 1 : 0;
			}
			// A GROUP IS FOUR CELLS with a way round it.
			++(Room < 12 ? Found.WithoutRoom : Found.Empty);
		}

		const auto IsWrong = [&Found](const TCHAR* What, const FIntPoint& At)
		{
			++Found.Wrong;
			Found.FirstWrong = Found.FirstWrong.IsEmpty() ? FString::Printf(TEXT("%s at cell (%d, %d)"), What, At.X, At.Y) : Found.FirstWrong;
		};
		for (const FIntPoint& At : Town.Groups)
		{
			if (!Plan.IsFloor(At) || IsAtADoor(At))
			{
				IsWrong(TEXT("no place for a group"), At);
			}
			for (const FIntPoint& Other : Town.Groups)
			{
				// CELLS OF ONE GROUP are at most one apart; those of two have two free cells between them.
				if (!IsNear(At, Other, 1) && IsNear(At, Other, 2))
				{
					IsWrong(TEXT("two groups too near"), At);
				}
			}
		}
		const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
		const FVector2D Corner(Plan.Width * Cell * 0.5, Plan.Height * Cell * 0.5);
		TSet<int32> Nests;
		for (const FCataclysmTownPlaced& One : Town.Pieces)
		{
			const FVector At = One.Place.GetLocation();
			const FIntPoint Here(FMath::FloorToInt32((At.X + Corner.X) / Cell), FMath::FloorToInt32((At.Y + Corner.Y) / Cell));
			if (!Town.Groups.Contains(Here))
			{
				continue;
			}
			if (Rows[One.Row].High.Z * One.Place.GetScale3D().Z + At.Z > 230.0)
			{
				IsWrong(Rows[One.Row].Name, Here);
			}
			if (Rows[One.Row].Kind == EKind::FountainEye)
			{
				Nests.Add(One.Group);
			}
		}
		Found.Nests = Nests.Num();

		const float Widest = FCataclysmPlacedThingRoom::WidestCreatureRadiusCm / static_cast<float>(Cell);
		TArray<FVector> Things;
		FCataclysmFloorPlan Left = Plan;
		for (const FIntPoint& At : Town.Groups)
		{
			Things.Add(FVector(At.X, At.Y, 0.5));
		}
		// AS THE GAME DOES: what is solid is closed already when the columns are asked for.
		for (const FIntPoint& At : Plan.TakenCells)
		{
			Left.Fill(At);
		}
		FCataclysmTownStanding::CloseForWhatRolls(Left);
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint At = Plan.CellAt(Index);
			bool bFor = Left.IsFloor(At) == Plan.IsFloor(At) || Town.Groups.Contains(At);
			for (int32 Solid = 0; Solid < Town.Blocked.Num() && !bFor; ++Solid)
			{
				const FCataclysmTownSolid& One = Town.Blocked[Solid];
				bFor = One.Kind == ECataclysmTownCell::Column && One.bOnWalkedGround && IsIn((FVector2D(At.X, At.Y) + FVector2D(0.5, 0.5)) * Cell, FVector2D(One.Foot.X, One.Foot.Y) + Corner, FVector2D(60.0, 60.0), 0.0, Cell * 0.5);
			}
			Found.ClosedForNothing += bFor ? 0 : 1;
		}
		Found.Closed = FCataclysmPlacedThingRoom::EveryWayStaysOpen(Plan, Things, Widest) && FCataclysmPlacedThingRoom::NoWayBesideIsClosed(Plan, Things, Widest) ? 0 : 1;
		Found.Barred = Town.CellsWithoutRoomFor(Plan, FCataclysmPlacedThingRoom::WidestCreatureRadiusCm).Num();

		// THE WAGON OF SUPPLY LINES ROLLS ITSELF and waits before what is solid: three balls of 80 cm along its 3.5 m, as `ACataclysmSupplyWagon::IsFreeAt` asks.
		const TArray<FCataclysmWayFound> WagonWays = FCataclysmFloorWay::WaysToTheExit(Left, Left.Entrance);
		Found.NoWagonWay = WagonWays.IsEmpty() ? 1 : 0;
		for (const FCataclysmWayFound& Way : WagonWays)
		{
			Found.NoWagonWay |= Way.Points.IsEmpty() || (Way.Points.Last() - FVector2D(Left.Exit.X, Left.Exit.Y)).Size() > 1.5 ? 1 : 0;
			++Found.WagonWays;
			for (int32 Index = 1; Index < Way.Points.Num(); ++Index)
			{
				const FVector2D From = (Way.Points[Index - 1] + FVector2D(0.5, 0.5)) * Cell - Corner, To = (Way.Points[Index] + FVector2D(0.5, 0.5)) * Cell - Corner;
				const double Long = (To - From).Size();
				const FVector2D Ahead = (To - From) * (1.0 / FMath::Max(Long, 1.0));
				for (double At = 0.0; At < Long; At += 50.0)
				{
					for (const double Off : {-95.0, 0.0, 135.0})
					{
						const FVector2D Ball = From + Ahead * (At + Off);
						for (const FCataclysmTownSolid& Solid : Town.Blocked)
						{
							if (Solid.Size.Z > 15.0 && IsIn(Ball, FVector2D(Solid.Foot.X, Solid.Foot.Y), FVector2D(Solid.Size.X, Solid.Size.Y) * 0.5, Solid.YawDegrees, 80.0))
							{
								++Found.WagonStops;
								Found.FirstStop = Found.FirstStop.IsEmpty() ? FString::Printf(TEXT("kind %d at cell (%d, %d)"), static_cast<int32>(Solid.Kind), FMath::FloorToInt32((Ball.X + Corner.X) / Cell), FMath::FloorToInt32((Ball.Y + Corner.Y) / Cell)) : Found.FirstStop;
							}
						}
					}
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
	int32 Made = 0, FewestArms = 99, MostArms = 0, Different = 0, WithAnArmRound = 0;
	for (int32 Seed = 1; Seed <= Towns; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		// EVERY TENTH TOWN IS A LAST FLOOR as it is played, the tenth of its dungeon; ten more of a hundred keep the chapel on a first floor.
		Request.FloorNumber = Seed % 10 == 0 ? 10 : 1;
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
		All.Hidden += One.Hidden;
		All.FirstHidden = All.FirstHidden.IsEmpty() && One.Hidden > 0 ? FString::Printf(TEXT("seed %d: %s"), Seed, *One.FirstHidden) : All.FirstHidden;
		WithAnArmRound += One.ArmsRoundHouses > 0 ? 1 : 0;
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
	TestEqual(FString::Printf(TEXT("**arms between the camera and the chest or head of somebody on walked ground** (%s)"), *All.FirstHidden), All.Hidden, 0);
	TestTrue(FString::Printf(TEXT("**eight of ten towns have a house with an arm round it (%d of %d)**"), WithAnArmRound, Made), WithAnArmRound * 10 >= Made * 8);
	TestEqual(TEXT("**the same seed gives other pieces**"), Different, 0);
	TestTrue(TEXT("**four to seven arms, or three where the edge has no more room**"), FewestArms >= 3 && MostArms <= FCataclysmTownStanding::MostArms);
	TestEqual(FString::Printf(TEXT("**places where closed ground stops one and nothing is seen within 60 cm** (%s)"), *All.FirstUnseen), All.UnseenSides, 0);
	TestTrue(TEXT("of ten houses at most one has its twin in sight"), All.Twins * 10 <= All.Houses);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownOnTheWayTest, "Cataclysm.TownStanding.WhoWalksToTheStairsHasSomethingToSeeAndEveryWayStaysOpen",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same two hundred towns, looked at from every cell of the shortest way from the start to the stairs, and what the groups on open ground may not do: close a way,
 * stand near a door, take more than 6 of 100 cells, stop the wagon of Supply Lines or a creature. A SCREEN WHERE NO GROUP MAY STAND is counted by itself: near the start,
 * the stairs, the chapel's door and in the boss's room the ground stays free. Prints "TOWN WAY".
 */
bool FCataclysmTownOnTheWayTest::RunTest(const FString&)
{
	using namespace CataclysmTownStandingTest;
	constexpr int32 Towns = 200;
	FOnTheWay All;
	int32 FewestNests = 99, Near = 0, Creatures = 0, InASolid = 0;
	double MostTaken = 0.0;
	FString FirstIn;
	for (int32 Seed = 1; Seed <= Towns; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		// EVERY TENTH TOWN IS A LAST FLOOR as it is played, the tenth of its dungeon; ten more of a hundred keep the chapel on a first floor.
		Request.FloorNumber = Seed % 10 == 0 ? 10 : 1;
		Request.Layout = ECataclysmFloorLayout::VoidTown;
		Request.bBossRoom = Seed % 5 == 0;
		const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		const FCataclysmTownStanding Town = FCataclysmTownStanding::Of(Plan);
		const FOnTheWay One = LookAlongTheWay(Plan, Town);
		All.Screens += One.Screens;
		All.Empty += One.Empty;
		All.Full += One.Full;
		All.WithoutRoom += One.WithoutRoom;
		All.Walked += One.Walked;
		All.Taken += One.Taken;
		All.Barred += One.Barred;
		All.Nests += One.Nests;
		All.Wrong += One.Wrong;
		All.Closed += One.Closed;
		All.WagonWays += One.WagonWays;
		All.WagonStops += One.WagonStops;
		All.ClosedForNothing += One.ClosedForNothing;
		All.NoWagonWay += One.NoWagonWay;
		All.FirstWrong = All.FirstWrong.IsEmpty() && One.Wrong > 0 ? FString::Printf(TEXT("seed %d: %s"), Seed, *One.FirstWrong) : All.FirstWrong;
		All.FirstStop = All.FirstStop.IsEmpty() && One.WagonStops > 0 ? FString::Printf(TEXT("seed %d: %s"), Seed, *One.FirstStop) : All.FirstStop;
		FewestNests = FMath::Min(FewestNests, One.Nests);
		MostTaken = FMath::Max(MostTaken, static_cast<double>(One.Taken) / FMath::Max(1, One.Walked));
		Near += Town.Groups.IsEmpty() ? 0 : 1;

		FCataclysmFloorBrief Brief;
		Brief.Cataclysm = ECataclysmType::Void;
		Brief.FloorNumber = Request.FloorNumber;
		Brief.bBossAtTheExit = Request.bBossRoom;
		for (const FCataclysmEnemyPlacement& Enemy : FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief).Enemies)
		{
			if (Enemy.bFloorBoss)
			{
				// IT STANDS ON THE STAIRS, with 16 m of room round them: `Cataclysm.VoidTown.` asks for that.
				continue;
			}
			++Creatures;
			const FVector2D At((Enemy.Cell.X + 0.5 - Plan.Width * 0.5) * Cell, (Enemy.Cell.Y + 0.5 - Plan.Height * 0.5) * Cell);
			for (const FCataclysmTownSolid& Solid : Town.Blocked)
			{
				const FVector2D In = Turned(At.X - Solid.Foot.X, At.Y - Solid.Foot.Y, -Solid.YawDegrees);
				const FVector2D Away(FMath::Max(0.0, FMath::Abs(In.X) - Solid.Size.X * 0.5), FMath::Max(0.0, FMath::Abs(In.Y) - Solid.Size.Y * 0.5));
				if (Away.Size() < FCataclysmPlacedThingRoom::WidestCreatureRadiusCm - 1.0)
				{
					++InASolid;
					FirstIn = FirstIn.IsEmpty() ? FString::Printf(TEXT("seed %d at cell (%d, %d)"), Seed, Enemy.Cell.X, Enemy.Cell.Y) : FirstIn;
					break;
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("TOWN WAY: %d screens from the start to the stairs, %.1f of 100 with two groups of which one is large, %d empty and %d more where no group may stand; groups on %.2f of 100 walked cells (most %.2f), "
								 "no room for the widest creature on %.1f; %.1f nests a floor, %d at least; %d creatures"),
							All.Screens, 100.0 * All.Full / FMath::Max(1, All.Screens), All.Empty, All.WithoutRoom, 100.0 * All.Taken / FMath::Max(1, All.Walked), 100.0 * MostTaken, 100.0 * All.Barred / FMath::Max(1, All.Walked),
							static_cast<double>(All.Nests) / Towns, FewestNests, Creatures));
	TestTrue(TEXT("CONTROL: there are ways, groups, wagons and creatures"), All.Screens > Towns * 20 && Near == Towns && All.WagonWays >= Towns && Creatures > Towns * 50);
	TestEqual(TEXT("**screens with nothing to see**"), All.Empty, 0);
	TestTrue(FString::Printf(TEXT("**and at most 3 of 100 where no group may stand (%d of %d)**"), All.WithoutRoom, All.Screens), All.WithoutRoom * 100 <= All.Screens * 3);
	TestTrue(FString::Printf(TEXT("**80 of 100 with two different groups, one of them large (%d of %d)**"), All.Full, All.Screens), All.Full * 100 >= All.Screens * 80);
	TestEqual(FString::Printf(TEXT("**groups too near to each other or to a door, or too high** (%s)"), *All.FirstWrong), All.Wrong, 0);
	TestTrue(FString::Printf(TEXT("**at most 6 of 100 walked cells are taken (%.3f)**"), MostTaken), MostTaken <= 0.06);
	TestTrue(FString::Printf(TEXT("**three nests on every floor (%d)**"), FewestNests), FewestNests >= 3);
	TestEqual(TEXT("**floors with a way the widest creature cannot go any more**"), All.Closed, 0);
	TestEqual(FString::Printf(TEXT("**places where the wagon would stand in something solid** (%s)"), *All.FirstStop), All.WagonStops, 0);
	TestEqual(TEXT("**cells closed for the wagon where neither a group nor a column stands**"), All.ClosedForNothing, 0);
	TestEqual(TEXT("**towns on which the wagon has no way to the stairs**"), All.NoWagonWay, 0);
	TestEqual(FString::Printf(TEXT("**creatures put down where the widest of them would stand in something solid** (%s)"), *FirstIn), InASolid, 0);
	return true;
}

#endif
