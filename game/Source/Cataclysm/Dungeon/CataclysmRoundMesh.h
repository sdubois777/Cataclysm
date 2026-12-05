// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * ROUND MESHES BUILT IN CODE, for `UProceduralMeshComponent`: the Cataclysm boss room's round floor and wall
 * (`ACataclysmDungeonFloor`) and its pillars (`ACataclysmBreakablePillar`). Issue #3037.
 *
 * ONE COPY, SHARED. These were the boss room's own helpers until P4 of the Psyker's fight gave each pillar an actor of
 * its own; the coordinating session asked for the pillar to be built with the same 128-sided geometry, moved here
 * rather than copied, so the two cannot drift.
 */

/** One round mesh being built, in its owner's own space: positions, normals, texture coordinates, triangles. */
struct CATACLYSM_API FCataclysmRoundMesh
{
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;

	int32 Add(const FVector& Position, const FVector& Normal, const FVector2D& UV)
	{
		Positions.Add(Position);
		Normals.Add(Normal);
		UVs.Add(UV);
		return Positions.Num() - 1;
	}

	/**
	 * A triangle whose front faces `Facing`, ordered here so no caller has to get the order right.
	 *
	 * THE ENGINE'S RULE, READ FROM ITS OWN BOX: `UKismetProceduralMeshLibrary::GenerateBoxMesh` makes its top
	 * face, normal +Z, from the triangles (0, 1, 3) and (1, 2, 3) of the corners (-X, +Y), (+X, +Y), (+X, -Y) and
	 * (-X, -Y). For (0, 1, 3), (C - A) x (B - A) points along +Z. So a triangle faces where (C - A) x (B - A)
	 * points.
	 */
	void AddFacing(int32 A, int32 B, int32 C, const FVector& Facing)
	{
		const FVector Front =
			FVector::CrossProduct(Positions[C] - Positions[A], Positions[B] - Positions[A]);
		Triangles.Add(A);
		if (FVector::DotProduct(Front, Facing) >= 0.0)
		{
			Triangles.Add(B);
			Triangles.Add(C);
		}
		else
		{
			Triangles.Add(C);
			Triangles.Add(B);
		}
	}

	/** Two triangles over four corners given in order round the quad, facing `Facing`. */
	void AddQuadFacing(int32 A, int32 B, int32 C, int32 D, const FVector& Facing)
	{
		AddFacing(A, B, C, Facing);
		AddFacing(A, C, D, Facing);
	}
};

namespace CataclysmRoundMesh
{
	/** The direction out from the centre at side boundary `Index` of `Sides`, in the horizontal plane. */
	CATACLYSM_API FVector Direction(int32 Index, int32 Sides);

	/**
	 * A solid cylinder of `Radius` round `Centre`, from `Bottom` to `Top`, added to `Mesh`: its top facing up, its
	 * underside facing down when `bUnderside`, and its side facing out. The round floor is a flat one; a pillar is a
	 * tall one with no underside, because it stands on the floor. Each ring has one vertex more than it has sides, the
	 * last at the first's place, so the texture coordinates do not jump at the seam.
	 */
	CATACLYSM_API void AddCylinder(FCataclysmRoundMesh& Mesh, const FVector& Centre, double Radius, double Bottom,
								   double Top, int32 Sides, bool bUnderside);

	/**
	 * A hollow ring from `Inner` to `Outer` and from `Bottom` to `Top`: its inner face facing the centre, its outer face
	 * facing away and its top facing up. No underside: it stands on the round floor, which reaches under all of it.
	 */
	CATACLYSM_API FCataclysmRoundMesh Ring(double Inner, double Outer, double Bottom, double Top, int32 Sides);
}
