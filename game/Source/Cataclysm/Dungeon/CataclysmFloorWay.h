// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACataclysmDungeonFloor;
struct FCataclysmFloorPlan;

/**
 * A way over one floor to its way out, for what a floor's rule moves along it by itself: Funereal Procession's coffin
 * (issue #3025) and Supply Lines' wagon.
 *
 * IT KNOWS WHERE THE WAY IS AND WHETHER A BARRIER SHUTS IT. How fast something goes along it, what it waits for and who
 * goes beside it is each rule's own.
 */
struct CATACLYSM_API FCataclysmFloorWay
{
	/**
	 * The way from `From` to the plan's exit, in cell coordinates, where a cell's middle is a whole number. Along the
	 * corners between cells wherever the four cells round a corner are open, so that what is wide goes down the middle of
	 * a corridor two cells across and not along its wall; straight across open ground. Cell by cell where no such way
	 * leads to the exit. Empty when nothing does.
	 */
	static TArray<FVector2D> ToTheExit(const FCataclysmFloorPlan& Plan, FIntPoint From);

	/**
	 * Whether what is wide still gets everywhere on `After` that it gets on `Before`, going to the exit down the middle of
	 * ways two cells across. `After` is `Before` with some cells closed. Yes where no such way leads to the exit already.
	 */
	static bool StaysWide(const FCataclysmFloorPlan& Before, const FCataclysmFloorPlan& After);

	/**
	 * This way through the world's points `InPoints`. `InMayBeShut` is the cells of `InFloor` that a barrier shuts until it
	 * opens.
	 */
	void Set(const TArray<FVector>& InPoints, const TSet<FIntPoint>& InMayBeShut, const ACataclysmDungeonFloor* InFloor);

	bool IsEmpty() const { return Points.IsEmpty(); }
	float LengthCm() const { return Length; }

	/** The point `AlongCm` of the way from its beginning, and never past its end. */
	FVector At(float AlongCm) const;

	/** How near `Where` comes to the part of the way from `FromCm` to its end, seen from above; the largest float with no way. */
	float NearestCm(const FVector& Where, float FromCm) const;

	/** Every cell that something as wide as the way was chosen for is on or beside, `AlongCm` of the way. */
	void AddCellsAt(float AlongCm, TSet<FIntPoint>& Out) const;

	/** Those cells for every part of the way from `FromCm` to `ToCm`, both ends included. */
	TSet<FIntPoint> CellsBetween(float FromCm, float ToCm) const;

	/** Whether a barrier that is shut now lies on that part of the way. */
	bool IsShutBetween(float FromCm, float ToCm) const;

private:
	TWeakObjectPtr<const ACataclysmDungeonFloor> Floor;
	TSet<FIntPoint> MayBeShut;
	TArray<FVector> Points;
	/** How far along the way each point is. */
	TArray<float> Along;
	float Length = 0.0f;
};
