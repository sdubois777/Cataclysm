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

	// ------------------------------------------------------------------------------------------------------------------
	// OVALS: War's Cataclysm arena (`docs/Proposal_War_Cataclysm_Boss.md`, "The room: the arena"), slice W1. The circle
	// functions above are not changed by these; a circle is built by them and not as an oval with equal half-lengths.
	// ------------------------------------------------------------------------------------------------------------------

	/**
	 * The point of the ellipse with half-lengths `HalfX` and `HalfY` at side boundary `Index` of `Sides`, at parametric
	 * angle t = 2 pi Index / Sides: (HalfX cos t, HalfY sin t, 0). Every such point is ON the true ellipse, so
	 * (X / HalfX)^2 + (Y / HalfY)^2 = 1 for each.
	 */
	CATACLYSM_API FVector OvalPoint(int32 Index, int32 Sides, double HalfX, double HalfY);

	/**
	 * The unit normal out of that ellipse at the same point, in the horizontal plane: (HalfY cos t, HalfX sin t, 0)
	 * made unit, which is the direction of the gradient of (X / HalfX)^2 + (Y / HalfY)^2. On a circle it is
	 * `Direction`.
	 */
	CATACLYSM_API FVector OvalNormal(int32 Index, int32 Sides, double HalfX, double HalfY);

	/**
	 * The point `Out` beyond `OvalPoint` along `OvalNormal`. A curve made of these points stands `Out` from the ellipse
	 * everywhere, measured square to it, and its normal at each point is the ellipse's. It is not itself an ellipse.
	 */
	CATACLYSM_API FVector OvalPointOut(int32 Index, int32 Sides, double HalfX, double HalfY, double Out);

	/**
	 * A solid oval slab round `Centre`, from `Bottom` to `Top`, whose rim is `Out` beyond the ellipse of `HalfX` and
	 * `HalfY` (`OvalPointOut`): its top facing up, its underside facing down when `bUnderside`, and its rim facing out.
	 * War's arena floor is one with `Out` the wall's thickness, so it reaches exactly to the wall's outer face.
	 */
	CATACLYSM_API void AddOval(FCataclysmRoundMesh& Mesh, const FVector& Centre, double HalfX, double HalfY, double Out,
							   double Bottom, double Top, int32 Sides, bool bUnderside);

	/**
	 * A hollow oval wall from `Bottom` to `Top`: its inner face ON the ellipse of `InnerHalfX` and `InnerHalfY`, facing
	 * the centre; its outer face `Thickness` beyond, measured along the ellipse's normal, facing away; and its top
	 * facing up. So the wall is `Thickness` thick at every point, which an ellipse of half-lengths plus `Thickness`
	 * would not be. No underside: it stands on the oval floor, which reaches under all of it.
	 */
	CATACLYSM_API FCataclysmRoundMesh OvalRing(double InnerHalfX, double InnerHalfY, double Thickness, double Bottom,
											   double Top, int32 Sides);

	/**
	 * A solid box round `Centre`, `HalfExtents` from it along each axis, added to `Mesh`: six faces, each facing out and
	 * each with its own four corners, so each face is drawn flat. The War Cataclysm's colosseum's two paths are flat
	 * ones, and a gate's bars tall thin ones (slice W3). Not turned: its sides lie along the mesh's own axes.
	 */
	CATACLYSM_API void AddBox(FCataclysmRoundMesh& Mesh, const FVector& Centre, const FVector& HalfExtents);

	// ------------------------------------------------------------------------------------------------------------------
	// FLAT MARKS: faces that lie at one height and face up, with no side and no underside, for what is drawn on a floor.
	// The Void Cataclysm's Nexus room draws its floor's lines and its seals with them.
	// ------------------------------------------------------------------------------------------------------------------

	/**
	 * A flat band at `Height` between `Inner` and `Outer` from the mesh's own origin, over the bearings from `FromDegrees`
	 * to `ToDegrees`, which must be the larger, in `Steps` equal steps, added to `Mesh`. Bearings are as `Direction`'s: 0
	 * along plus X, turning towards plus Y. Over a whole turn it is a ring, and with `Inner` nought it is a disc.
	 */
	CATACLYSM_API void AddFlatArc(FCataclysmRoundMesh& Mesh, double Inner, double Outer, double FromDegrees,
								  double ToDegrees, double Height, int32 Steps);

	/** A flat straight band at `Height`, `Width` wide, from `From` to `To`, whose own heights are not read. */
	CATACLYSM_API void AddFlatLine(FCataclysmRoundMesh& Mesh, const FVector& From, const FVector& To, double Width,
								   double Height);
}
