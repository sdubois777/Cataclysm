// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmColosseumShape.h"

bool FCataclysmColosseumShape::WallPointAlong(const FVector& From, const FVector& Direction, FVector& OutWallPoint) const
{
	const double A = HalfLengthCm;
	const double B = HalfWidthCm;
	const double Px = From.X - Centre.X;
	const double Py = From.Y - Centre.Y;
	const FVector2D Along(Direction.X, Direction.Y);
	if (A <= 0.0 || B <= 0.0 || Along.IsNearlyZero() || FMath::Square(Px / A) + FMath::Square(Py / B) > 1.0)
	{
		return false;
	}
	const FVector2D D = Along.GetSafeNormal();

	// ((Px + t Dx) / A)^2 + ((Py + t Dy) / B)^2 = 1, a quadratic in t. From a point on or inside the ellipse the larger
	// root is the one ahead, at or past 0.
	const double QA = FMath::Square(D.X / A) + FMath::Square(D.Y / B);
	const double QB = 2.0 * (Px * D.X / (A * A) + Py * D.Y / (B * B));
	const double QC = FMath::Square(Px / A) + FMath::Square(Py / B) - 1.0;
	const double Discriminant = QB * QB - 4.0 * QA * QC;
	if (Discriminant < 0.0)
	{
		return false;
	}
	const double T = (-QB + FMath::Sqrt(Discriminant)) / (2.0 * QA);
	if (T < 0.0)
	{
		return false;
	}
	OutWallPoint = FVector(From.X + T * D.X, From.Y + T * D.Y, From.Z);
	return true;
}

double FCataclysmColosseumShape::InnerAlong(const FVector& Bearing) const
{
	const FVector2D D = FVector2D(Bearing.X, Bearing.Y).GetSafeNormal();
	if (D.IsNearlyZero())
	{
		return 0.0;
	}
	return 1.0 / FMath::Sqrt(FMath::Square(D.X / HalfLengthCm) + FMath::Square(D.Y / HalfWidthCm));
}

ECataclysmArenaGate FCataclysmColosseumShape::GateAt(const FVector& WallPoint) const
{
	const FVector Local(WallPoint.X - Centre.X, WallPoint.Y - Centre.Y, 0.0);
	const double Out = Local.Size2D();
	if (FMath::Abs(Out - InnerAlong(Local)) > GateReachCm)
	{
		return ECataclysmArenaGate::None;
	}
	if (FMath::Abs(Local.Y) <= GreatGateWidthCm * 0.5)
	{
		return Local.X >= 0.0 ? ECataclysmArenaGate::East : ECataclysmArenaGate::West;
	}
	if (FMath::Abs(Local.X) <= LesserGateWidthCm * 0.5)
	{
		return Local.Y < 0.0 ? ECataclysmArenaGate::North : ECataclysmArenaGate::South;
	}
	return ECataclysmArenaGate::None;
}

ECataclysmArenaQuarter FCataclysmColosseumShape::QuarterOf(const FVector& Point) const
{
	const bool bEast = Point.X - Centre.X >= 0.0;
	const bool bSouth = Point.Y - Centre.Y >= 0.0;
	if (bEast)
	{
		return bSouth ? ECataclysmArenaQuarter::EastSouth : ECataclysmArenaQuarter::EastNorth;
	}
	return bSouth ? ECataclysmArenaQuarter::WestSouth : ECataclysmArenaQuarter::WestNorth;
}

FVector FCataclysmColosseumShape::GateCentre(ECataclysmArenaGate Gate) const
{
	switch (Gate)
	{
	case ECataclysmArenaGate::East:
		return Centre + FVector(HalfLengthCm, 0.0, 0.0);
	case ECataclysmArenaGate::West:
		return Centre + FVector(-HalfLengthCm, 0.0, 0.0);
	case ECataclysmArenaGate::North:
		return Centre + FVector(0.0, -HalfWidthCm, 0.0);
	case ECataclysmArenaGate::South:
		return Centre + FVector(0.0, HalfWidthCm, 0.0);
	default:
		return Centre;
	}
}

float FCataclysmColosseumShape::GateWidthCm(ECataclysmArenaGate Gate)
{
	switch (Gate)
	{
	case ECataclysmArenaGate::East:
	case ECataclysmArenaGate::West:
		return GreatGateWidthCm;
	case ECataclysmArenaGate::North:
	case ECataclysmArenaGate::South:
		return LesserGateWidthCm;
	default:
		return 0.0f;
	}
}

const TCHAR* FCataclysmColosseumShape::GateName(ECataclysmArenaGate Gate)
{
	switch (Gate)
	{
	case ECataclysmArenaGate::East:
		return TEXT("east");
	case ECataclysmArenaGate::West:
		return TEXT("west");
	case ECataclysmArenaGate::North:
		return TEXT("north");
	case ECataclysmArenaGate::South:
		return TEXT("south");
	default:
		return TEXT("none");
	}
}

const TCHAR* FCataclysmColosseumShape::QuarterName(ECataclysmArenaQuarter Quarter)
{
	switch (Quarter)
	{
	case ECataclysmArenaQuarter::EastNorth:
		return TEXT("east-north");
	case ECataclysmArenaQuarter::EastSouth:
		return TEXT("east-south");
	case ECataclysmArenaQuarter::WestNorth:
		return TEXT("west-north");
	default:
		return TEXT("west-south");
	}
}
