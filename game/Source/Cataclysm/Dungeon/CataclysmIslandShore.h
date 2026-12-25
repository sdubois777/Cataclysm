// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;
struct FCataclysmFloorPlan;

/** One place along a shore of the lava islands. In centimetres from the middle of the floor. */
struct FCataclysmShorePoint
{
	/** Where the walked cells end. */
	FVector2D Ground = FVector2D::ZeroVector;

	/** Where the drawn rock ends: always past `Ground`. */
	FVector2D Brink = FVector2D::ZeroVector;

	/** The way out, over the lava. Of length one. */
	FVector2D Out = FVector2D::ZeroVector;

	/** How far along its shore it lies. */
	double Along = 0.0;

	/** The plates of an iron road lie over it. */
	bool bUnderIron = false;

	/** Near a corner where two rocks touch: there the rock may end on the other one, which goes on. */
	bool bAtATouch = false;
};

/**
 * The shores of Demonic's lava islands: broken rock from the walked ground down to the lava.
 *
 * WHY IT IS ONE SHAPE FOR EACH SHORE AND NOT PIECES. The floor's cells are squares of 4 metres, and pieces along their sides
 * draw steps that nobody takes for a shore. Here the line round an island is followed, its corners are rounded, and it is
 * laid outward by an uneven amount. IT NEVER ENDS BEFORE THE WALKED GROUND DOES, so nobody stands in the air; past it
 * there is up to `MostPastTheGroundCm` of rock that nobody can walk on.
 */
struct CATACLYSM_API FCataclysmIslandShore
{
	/** Between two places along a shore. */
	static constexpr double StepCm = 25.0;
	static constexpr double LeastPastTheGroundCm = 4.0;
	static constexpr double MostPastTheGroundCm = 200.0;

	/** Every shore of the floor, islands and pools, each a closed line with the lava on its right. No world is asked. */
	static TArray<TArray<FCataclysmShorePoint>> LinesOf(const FCataclysmFloorPlan& Plan);

	/**
	 * The rock along one shore, in centimetres from the middle of the floor; null when it could not be made. `Upper` is what
	 * its level top wears: the ground's own look, so that nobody sees where the walked ground ends and the shore begins.
	 */
	static UStaticMesh* MakeModel(UObject* Owner, const TArray<FCataclysmShorePoint>& Line, float LavaBelowCm, int32 Seed,
								  UMaterialInterface* Material, UMaterialInterface* Upper);
};
