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
