// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTownScreens.h"

#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "Dungeon/CataclysmTownPieces.h"
#include "Dungeon/CataclysmTownStanding.h"

namespace CataclysmTownScreens
{
	using ESight = ECataclysmTownSight;
	using EPiece = ECataclysmTownPieceKind;

	constexpr double Cell = 400.0;
	constexpr double BehindCm = 400.0, AheadCm = 1200.0;
	constexpr double LowerCm = 600.0, BesideCm = 800.0, UpperCm = 1200.0;

	/** So much of a thing has to be on the screen, in square metres, or two fifths of what there is of it. */
	constexpr double EnoughOfIt = 1.5, ShareOfIt = 0.4;
	/** And so much of the depth. */
	constexpr double EnoughDepth = 12.0;

	/** What a piece counts as. `Count`: nothing one would call a thing, flat on the ground or far below it. */
	ESight SightOf(EPiece Kind)
	{
		switch (Kind)
		{
		case EPiece::House: return ESight::House;
		case EPiece::HouseRuin: return ESight::Ruin;
		case EPiece::Wall: case EPiece::Corner: case EPiece::Buttress: case EPiece::Door: case EPiece::Altar: return ESight::Chapel;
		case EPiece::Stall: return ESight::Stall;
		case EPiece::Wagon: return ESight::Cart;
		case EPiece::Fountain: return ESight::Fountain;
		case EPiece::Well: return ESight::Well;
		case EPiece::Column: return ESight::Column;
		case EPiece::Tomb: return ESight::Tombs;
		case EPiece::Sac: return ESight::Nest;
		case EPiece::ArmStanding: case EPiece::ArmOverEdge: case EPiece::ArmRoundHouse: return ESight::Arm;
		case EPiece::HouseLow: case EPiece::Heap: return ESight::LowWall;
		case EPiece::Drum: case EPiece::Bench: case EPiece::Small: return ESight::Thing;
		default: return ESight::Count;
		}
	}
}

bool FCataclysmTownScreens::Shows(const FVector2D& Player, const FVector2D& Place)
{
	using namespace CataclysmTownScreens;
	const double Ahead = Place.X - Player.X;
	const double Wide = Ahead < 0.0 ? FMath::Lerp(BesideCm, LowerCm, -Ahead / BehindCm) : FMath::Lerp(BesideCm, UpperCm, Ahead / AheadCm);
	return Ahead >= -BehindCm && Ahead <= AheadCm && FMath::Abs(Place.Y - Player.Y) <= Wide;
}

TArray<FVector2D> FCataclysmTownScreens::WayOf(const FCataclysmFloorPlan& Plan)
{
	using namespace CataclysmTownScreens;
	TArray<FVector2D> Out;
	const TArray<FVector2D> Points = FCataclysmFloorWay::ToTheExit(Plan, Plan.Entrance);
	double Left = 0.0;
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		const FVector2D Way = Points[Index] - Points[Index - 1];
		const double Long = Way.Size();
		double At = Left;
		for (; At < Long; At += 1.0)
		{
			Out.Add((Points[Index - 1] + Way * (At / Long) + FVector2D(0.5, 0.5)) * Cell);
		}
		Left = At - Long;
	}
	return Out;
}

TArray<FCataclysmTownScreen> FCataclysmTownScreens::Of(const FCataclysmFloorPlan& Plan, TConstArrayView<FCataclysmTownPlaced> Pieces)
{
	using namespace CataclysmTownScreens;
	TArray<FCataclysmTownScreen> Out;
	for (const FVector2D& Player : WayOf(Plan))
	{
		Out.AddDefaulted_GetRef().Player = Player;
	}

	/** A box of something, its places five by five. */
	struct FBox
	{
		ESight What = ESight::Count;
		FVector2D Middle = FVector2D::ZeroVector, Half = FVector2D::ZeroVector;
		double Cos = 1.0, Sin = 0.0;
	};
	TArray<FBox> Boxes;
	const TConstArrayView<FCataclysmTownPieceRow> Rows = CataclysmTownPieces::All();
	const FVector2D Corner(Plan.Width * Cell * 0.5, Plan.Height * Cell * 0.5);
	for (const FCataclysmTownPlaced& One : Pieces)
	{
		const FCataclysmTownPieceRow& Row = Rows[One.Row];
		const ESight What = SightOf(Row.Kind);
		if (What == ESight::Count)
		{
			continue;
		}
		const FVector At = One.Place.GetLocation();
		const double Scale = One.Place.GetScale3D().X, Yaw = One.Place.Rotator().Yaw;
		const auto Add = [&](const FVector2D& Middle, const FVector2D& Half, double Own)
		{
			const double Turn = FMath::DegreesToRadians(Yaw), C = FMath::Cos(Turn), S = FMath::Sin(Turn), All = FMath::DegreesToRadians(Yaw + Own);
			FBox& Box = Boxes.AddDefaulted_GetRef();
			Box.What = What;
			Box.Middle = Corner + FVector2D(At.X, At.Y) + FVector2D(Middle.X * C - Middle.Y * S, Middle.X * S + Middle.Y * C) * Scale;
			Box.Half = Half * Scale;
			Box.Cos = FMath::Cos(All);
			Box.Sin = FMath::Sin(All);
		};
		for (const FCataclysmTownPiecePart& Part : Row.Parts)
		{
			// ONLY WHAT HAS COME UP.
			if (Part.HighCm * Scale + At.Z > 20.0)
			{
				Add(Part.Middle, Part.Half, Part.YawDegrees);
			}
		}
		if (Row.Parts.IsEmpty())
		{
			Add(FVector2D(Row.Low.X + Row.High.X, Row.Low.Y + Row.High.Y) * 0.5, FVector2D(Row.High.X - Row.Low.X, Row.High.Y - Row.Low.Y) * 0.5, 0.0);
		}
	}

	for (FCataclysmTownScreen& Screen : Out)
	{
		double Arms = 0.0;
		for (const FBox& Box : Boxes)
		{
			const FVector2D Off = Box.Middle - Screen.Player;
			const uint32 Bit = 1u << static_cast<uint32>(Box.What);
			if ((Screen.Seen & Bit) != 0 || FMath::Abs(Off.X) > 2200.0 || FMath::Abs(Off.Y) > 2200.0)
			{
				continue;
			}
			int32 On = 0;
			for (int32 Step = 0; Step < 25; ++Step)
			{
				const double X = (Step % 5 - 2) * 0.4 * Box.Half.X, Y = (Step / 5 - 2) * 0.4 * Box.Half.Y;
				On += Shows(Screen.Player, Box.Middle + FVector2D(X * Box.Cos - Y * Box.Sin, X * Box.Sin + Y * Box.Cos)) ? 1 : 0;
			}
			const double Share = On / 25.0, Metres = Share * 4.0e-4 * Box.Half.X * Box.Half.Y;
			if (Box.What == ESight::Arm)
			{
				// AN ARM IS MANY LENGTHS: together they have to be enough.
				Arms += Metres;
				Screen.Seen |= Arms >= EnoughOfIt ? Bit : 0u;
			}
			else
			{
				Screen.Seen |= Metres >= EnoughOfIt || Share >= ShareOfIt ? Bit : 0u;
			}
		}
		Screen.Seen |= Shows(Screen.Player, FVector2D(Plan.Exit.X + 0.5, Plan.Exit.Y + 0.5) * Cell) ? 1u << static_cast<uint32>(ESight::Stairs) : 0u;
		double Deep = 0.0;
		for (double X = -350.0; X < AheadCm; X += 100.0)
		{
			for (double Y = -1150.0; Y < UpperCm; Y += 100.0)
			{
				const FVector2D Place = Screen.Player + FVector2D(X, Y);
				const int32 Index = Plan.IndexOf(FIntPoint(FMath::FloorToInt32(Place.X / Cell), FMath::FloorToInt32(Place.Y / Cell)));
				Deep += Shows(Screen.Player, Place) && (Index == INDEX_NONE || Plan.Town.Cells[Index] == ECataclysmTownCell::Depth) ? 1.0 : 0.0;
			}
		}
		Screen.Seen |= Deep >= EnoughDepth ? 1u << static_cast<uint32>(ESight::Edge) : 0u;
	}
	return Out;
}
