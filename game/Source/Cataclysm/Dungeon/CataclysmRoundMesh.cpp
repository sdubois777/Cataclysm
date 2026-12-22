// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmRoundMesh.h"

#include "Dungeon/CataclysmFloorGenerator.h"

// UNQUALIFIED `Direction` IN THE BODIES BELOW IS `CataclysmRoundMesh::Direction`: a function defined with a qualified
// name looks its other names up in its namespace first.

FVector CataclysmRoundMesh::Direction(int32 Index, int32 Sides)
{
	const double Angle = 2.0 * UE_DOUBLE_PI * static_cast<double>(Index) / static_cast<double>(Sides);
	return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
}

void CataclysmRoundMesh::AddCylinder(FCataclysmRoundMesh& Mesh, const FVector& Centre, double Radius, double Bottom,
									  double Top, int32 Sides, bool bUnderside)
{
	const FVector Up(0.0, 0.0, 1.0);
	const double UVSize = FCataclysmFloorGenerator::CellSizeCm;
	const double Round = 2.0 * UE_DOUBLE_PI * Radius;

	for (int32 Face = 0; Face < (bUnderside ? 2 : 1); ++Face)
	{
		const double Height = (Face == 0) ? Top : Bottom;
		const FVector Facing = (Face == 0) ? Up : -Up;
		const int32 Middle = Mesh.Add(Centre + FVector(0.0, 0.0, Height), Facing, FVector2D::ZeroVector);
		const int32 First = Mesh.Positions.Num();
		for (int32 Index = 0; Index <= Sides; ++Index)
		{
			const FVector Out = Direction(Index, Sides) * Radius;
			Mesh.Add(Centre + FVector(Out.X, Out.Y, Height), Facing, FVector2D(Out.X / UVSize, Out.Y / UVSize));
		}
		for (int32 Index = 0; Index < Sides; ++Index)
		{
			Mesh.AddFacing(Middle, First + Index, First + Index + 1, Facing);
		}
	}

	const int32 Edge = Mesh.Positions.Num();
	for (int32 Index = 0; Index <= Sides; ++Index)
	{
		const FVector Outward = Direction(Index, Sides);
		const FVector Out = Outward * Radius;
		const double Along = Round * Index / Sides / UVSize;
		Mesh.Add(Centre + FVector(Out.X, Out.Y, Top), Outward, FVector2D(Along, 0.0));
		Mesh.Add(Centre + FVector(Out.X, Out.Y, Bottom), Outward, FVector2D(Along, (Top - Bottom) / UVSize));
	}
	for (int32 Index = 0; Index < Sides; ++Index)
	{
		const int32 Here = Edge + Index * 2;
		const FVector Facing = Direction(Index, Sides) + Direction(Index + 1, Sides);
		Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Facing);
	}
}

FCataclysmRoundMesh CataclysmRoundMesh::Ring(double Inner, double Outer, double Bottom, double Top, int32 Sides)
{
	FCataclysmRoundMesh Mesh;
	const double UVSize = FCataclysmFloorGenerator::CellSizeCm;

	// THE TWO CURVED FACES: the inner one faces in, -1, and the outer one out, +1.
	for (int32 Face = 0; Face < 2; ++Face)
	{
		const double Radius = (Face == 0) ? Inner : Outer;
		const double Side = (Face == 0) ? -1.0 : 1.0;
		const double Round = 2.0 * UE_DOUBLE_PI * Radius;
		const int32 First = Mesh.Positions.Num();
		for (int32 Index = 0; Index <= Sides; ++Index)
		{
			const FVector Outward = Direction(Index, Sides);
			const FVector Out = Outward * Radius;
			const double Along = Round * Index / Sides / UVSize;
			Mesh.Add(FVector(Out.X, Out.Y, Top), Outward * Side, FVector2D(Along, 0.0));
			Mesh.Add(FVector(Out.X, Out.Y, Bottom), Outward * Side, FVector2D(Along, (Top - Bottom) / UVSize));
		}
		for (int32 Index = 0; Index < Sides; ++Index)
		{
			const int32 Here = First + Index * 2;
			const FVector Facing =
				(Direction(Index, Sides) + Direction(Index + 1, Sides)) * Side;
			Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Facing);
		}
	}

	// THE TOP, between the two curved faces.
	const FVector Up(0.0, 0.0, 1.0);
	const int32 First = Mesh.Positions.Num();
	for (int32 Index = 0; Index <= Sides; ++Index)
	{
		const FVector Outward = Direction(Index, Sides);
		const FVector In = Outward * Inner;
		const FVector Out = Outward * Outer;
		Mesh.Add(FVector(In.X, In.Y, Top), Up, FVector2D(In.X / UVSize, In.Y / UVSize));
		Mesh.Add(FVector(Out.X, Out.Y, Top), Up, FVector2D(Out.X / UVSize, Out.Y / UVSize));
	}
	for (int32 Index = 0; Index < Sides; ++Index)
	{
		const int32 Here = First + Index * 2;
		Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Up);
	}
	return Mesh;
}

FVector CataclysmRoundMesh::OvalPoint(int32 Index, int32 Sides, double HalfX, double HalfY)
{
	const FVector Unit = Direction(Index, Sides);
	return FVector(HalfX * Unit.X, HalfY * Unit.Y, 0.0);
}

FVector CataclysmRoundMesh::OvalNormal(int32 Index, int32 Sides, double HalfX, double HalfY)
{
	const FVector Unit = Direction(Index, Sides);
	return FVector(HalfY * Unit.X, HalfX * Unit.Y, 0.0).GetSafeNormal();
}

FVector CataclysmRoundMesh::OvalPointOut(int32 Index, int32 Sides, double HalfX, double HalfY, double Out)
{
	return OvalPoint(Index, Sides, HalfX, HalfY) + OvalNormal(Index, Sides, HalfX, HalfY) * Out;
}

namespace
{
	/** The length round the curve `OvalPointOut` makes, from boundary 0 to each boundary, for texture coordinates. */
	TArray<double> OvalLengthsAround(int32 Sides, double HalfX, double HalfY, double Out)
	{
		TArray<double> Lengths;
		Lengths.Reserve(Sides + 1);
		Lengths.Add(0.0);
		for (int32 Index = 1; Index <= Sides; ++Index)
		{
			Lengths.Add(Lengths.Last()
						+ FVector::Dist(CataclysmRoundMesh::OvalPointOut(Index - 1, Sides, HalfX, HalfY, Out),
										CataclysmRoundMesh::OvalPointOut(Index, Sides, HalfX, HalfY, Out)));
		}
		return Lengths;
	}
}

void CataclysmRoundMesh::AddOval(FCataclysmRoundMesh& Mesh, const FVector& Centre, double HalfX, double HalfY,
								  double Out, double Bottom, double Top, int32 Sides, bool bUnderside)
{
	const FVector Up(0.0, 0.0, 1.0);
	const double UVSize = FCataclysmFloorGenerator::CellSizeCm;

	for (int32 Face = 0; Face < (bUnderside ? 2 : 1); ++Face)
	{
		const double Height = (Face == 0) ? Top : Bottom;
		const FVector Facing = (Face == 0) ? Up : -Up;
		const int32 Middle = Mesh.Add(Centre + FVector(0.0, 0.0, Height), Facing, FVector2D::ZeroVector);
		const int32 First = Mesh.Positions.Num();
		for (int32 Index = 0; Index <= Sides; ++Index)
		{
			const FVector Rim = OvalPointOut(Index, Sides, HalfX, HalfY, Out);
			Mesh.Add(Centre + FVector(Rim.X, Rim.Y, Height), Facing, FVector2D(Rim.X / UVSize, Rim.Y / UVSize));
		}
		for (int32 Index = 0; Index < Sides; ++Index)
		{
			Mesh.AddFacing(Middle, First + Index, First + Index + 1, Facing);
		}
	}

	const TArray<double> Lengths = OvalLengthsAround(Sides, HalfX, HalfY, Out);
	const int32 Edge = Mesh.Positions.Num();
	for (int32 Index = 0; Index <= Sides; ++Index)
	{
		const FVector Outward = OvalNormal(Index, Sides, HalfX, HalfY);
		const FVector Rim = OvalPointOut(Index, Sides, HalfX, HalfY, Out);
		const double Along = Lengths[Index] / UVSize;
		Mesh.Add(Centre + FVector(Rim.X, Rim.Y, Top), Outward, FVector2D(Along, 0.0));
		Mesh.Add(Centre + FVector(Rim.X, Rim.Y, Bottom), Outward, FVector2D(Along, (Top - Bottom) / UVSize));
	}
	for (int32 Index = 0; Index < Sides; ++Index)
	{
		const int32 Here = Edge + Index * 2;
		const FVector Facing = OvalNormal(Index, Sides, HalfX, HalfY) + OvalNormal(Index + 1, Sides, HalfX, HalfY);
		Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Facing);
	}
}

FCataclysmRoundMesh CataclysmRoundMesh::OvalRing(double InnerHalfX, double InnerHalfY, double Thickness, double Bottom,
												 double Top, int32 Sides)
{
	FCataclysmRoundMesh Mesh;
	const double UVSize = FCataclysmFloorGenerator::CellSizeCm;

	// THE TWO CURVED FACES: the inner one ON the ellipse, facing in, -1; the outer one `Thickness` out along the
	// ellipse's normal, facing out, +1. The outer curve's normal is the ellipse's at the same index.
	for (int32 Face = 0; Face < 2; ++Face)
	{
		const double Out = (Face == 0) ? 0.0 : Thickness;
		const double Side = (Face == 0) ? -1.0 : 1.0;
		const TArray<double> Lengths = OvalLengthsAround(Sides, InnerHalfX, InnerHalfY, Out);
		const int32 First = Mesh.Positions.Num();
		for (int32 Index = 0; Index <= Sides; ++Index)
		{
			const FVector Outward = OvalNormal(Index, Sides, InnerHalfX, InnerHalfY);
			const FVector At = OvalPointOut(Index, Sides, InnerHalfX, InnerHalfY, Out);
			const double Along = Lengths[Index] / UVSize;
			Mesh.Add(FVector(At.X, At.Y, Top), Outward * Side, FVector2D(Along, 0.0));
			Mesh.Add(FVector(At.X, At.Y, Bottom), Outward * Side, FVector2D(Along, (Top - Bottom) / UVSize));
		}
		for (int32 Index = 0; Index < Sides; ++Index)
		{
			const int32 Here = First + Index * 2;
			const FVector Facing = (OvalNormal(Index, Sides, InnerHalfX, InnerHalfY)
									+ OvalNormal(Index + 1, Sides, InnerHalfX, InnerHalfY))
				* Side;
			Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Facing);
		}
	}

	// THE TOP, between the two curved faces.
	const FVector Up(0.0, 0.0, 1.0);
	const int32 First = Mesh.Positions.Num();
	for (int32 Index = 0; Index <= Sides; ++Index)
	{
		const FVector In = OvalPoint(Index, Sides, InnerHalfX, InnerHalfY);
		const FVector Out = OvalPointOut(Index, Sides, InnerHalfX, InnerHalfY, Thickness);
		Mesh.Add(FVector(In.X, In.Y, Top), Up, FVector2D(In.X / UVSize, In.Y / UVSize));
		Mesh.Add(FVector(Out.X, Out.Y, Top), Up, FVector2D(Out.X / UVSize, Out.Y / UVSize));
	}
	for (int32 Index = 0; Index < Sides; ++Index)
	{
		const int32 Here = First + Index * 2;
		Mesh.AddQuadFacing(Here, Here + 1, Here + 3, Here + 2, Up);
	}
	return Mesh;
}

void CataclysmRoundMesh::AddBox(FCataclysmRoundMesh& Mesh, const FVector& Centre, const FVector& HalfExtents)
{
	// EACH FACE: its outward normal and two directions along it, so its four corners go round it in order.
	struct FFace
	{
		FVector Normal;
		FVector U;
		FVector V;
	};
	const FFace Faces[] = {
		{FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(0.0, 0.0, 1.0)},
		{FVector(-1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(0.0, 0.0, 1.0)},
		{FVector(0.0, 1.0, 0.0), FVector(1.0, 0.0, 0.0), FVector(0.0, 0.0, 1.0)},
		{FVector(0.0, -1.0, 0.0), FVector(1.0, 0.0, 0.0), FVector(0.0, 0.0, 1.0)},
		{FVector(0.0, 0.0, 1.0), FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0)},
		{FVector(0.0, 0.0, -1.0), FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0)},
	};
	for (const FFace& Face : Faces)
	{
		const FVector Middle = Centre + Face.Normal * HalfExtents;
		const FVector U = Face.U * HalfExtents;
		const FVector V = Face.V * HalfExtents;
		const int32 A = Mesh.Add(Middle - U - V, Face.Normal, FVector2D(0.0, 0.0));
		const int32 B = Mesh.Add(Middle + U - V, Face.Normal, FVector2D(1.0, 0.0));
		const int32 C = Mesh.Add(Middle + U + V, Face.Normal, FVector2D(1.0, 1.0));
		const int32 D = Mesh.Add(Middle - U + V, Face.Normal, FVector2D(0.0, 1.0));
		Mesh.AddQuadFacing(A, B, C, D, Face.Normal);
	}
}

void CataclysmRoundMesh::AddFlatArc(FCataclysmRoundMesh& Mesh, double Inner, double Outer, double FromDegrees,
									 double ToDegrees, double Height, int32 Steps)
{
	const FVector Up(0.0, 0.0, 1.0);
	const double UVSize = FCataclysmFloorGenerator::CellSizeCm;
	const int32 First = Mesh.Positions.Num();
	for (int32 Index = 0; Index <= Steps; ++Index)
	{
		const double Share = static_cast<double>(Index) / Steps;
		const double Bearing = FMath::DegreesToRadians(FMath::Lerp(FromDegrees, ToDegrees, Share));
		const FVector Outward(FMath::Cos(Bearing), FMath::Sin(Bearing), 0.0);
		for (const double Radius : {Inner, Outer})
		{
			const FVector At = Outward * Radius;
			Mesh.Add(FVector(At.X, At.Y, Height), Up, FVector2D(At.X / UVSize, At.Y / UVSize));
		}
	}
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		// A DISC'S INNER CORNERS ARE ONE POINT, so each of its steps is one triangle and not two.
		const int32 Here = First + Index * 2;
		Mesh.AddFacing(Here, Here + 1, Here + 3, Up);
		if (Inner > 0.0)
		{
			Mesh.AddFacing(Here, Here + 3, Here + 2, Up);
		}
	}
}

void CataclysmRoundMesh::AddFlatLine(FCataclysmRoundMesh& Mesh, const FVector& From, const FVector& To, double Width,
									  double Height)
{
	const FVector Up(0.0, 0.0, 1.0);
	const double UVSize = FCataclysmFloorGenerator::CellSizeCm;
	const FVector Across = FVector::CrossProduct(Up, (To - From).GetSafeNormal2D()) * (Width * 0.5);
	const auto Corner = [&Mesh, &Up, UVSize, Height](const FVector& At)
	{
		return Mesh.Add(FVector(At.X, At.Y, Height), Up, FVector2D(At.X / UVSize, At.Y / UVSize));
	};
	const int32 A = Corner(From - Across);
	const int32 B = Corner(To - Across);
	const int32 C = Corner(To + Across);
	const int32 D = Corner(From + Across);
	Mesh.AddQuadFacing(A, B, C, D, Up);
}
