// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACataclysmDungeonFloor;
struct FCataclysmFloorPlan;

/** Which of a floor's ways to its way out one is. */
enum class ECataclysmWayLength : uint8
{
	Shortest,
	Middle,
	Longest
};

/** One of a floor's ways to its way out, in cell coordinates, as `FCataclysmFloorWay::WaysToTheExit` finds them. */
struct CATACLYSM_API FCataclysmWayFound
{
	ECataclysmWayLength Which = ECataclysmWayLength::Shortest;
	TArray<FVector2D> Points;
	double LengthCells = 0.0;
};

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
	 * Up to three ways from `From` to the plan's exit: the shortest, which is `ToTheExit`'s, then the middle one, then the
	 * longest. The owner, 2026-12-24, of Supply Lines' wagon: "if it maps 3 routes at the start and randomly picks one that
	 * would be good. Shortest/mid/longest type of deal". The figures are the coordinating session's.
	 *
	 * THE LONGEST IS AT MOST `LongestIsAtMost` TIMES THE SHORTEST, and the middle one is that whose length is nearest to the
	 * middle of the two. TWO OF THEM ARE NEVER THE SAME WAY WITH A SWERVE IN IT (`AreDifferentWays`): with only two that
	 * differ there are the shortest and the longest, and with one the shortest alone. Empty when nothing leads to the exit.
	 * Each is two cells wide and passes no place twice. Draws nothing at random. `Share` and `BeyondCells` are for a test that
	 * measures what other figures would give.
	 */
	static TArray<FCataclysmWayFound> WaysToTheExit(const FCataclysmFloorPlan& Plan, FIntPoint From,
													double Share = DiffersByShare, double BeyondCells = DiffersBeyondCells);

	static constexpr double LongestIsAtMost = 2.0;

	/** Whether at least `Share` of the longer one lies more than `BeyondCells` (12 m) from the other. */
	static constexpr double DiffersByShare = 1.0 / 3.0;
	static constexpr double DiffersBeyondCells = 3.0;
	static bool AreDifferentWays(const TArray<FVector2D>& One, const TArray<FVector2D>& Other,
								 double Share = DiffersByShare, double BeyondCells = DiffersBeyondCells);

	/** Whether a way in cell coordinates comes back to within a cell and a half of where it was 8 cells of it or more before. */
	static bool PassesAPlaceTwice(const TArray<FVector2D>& Way);

	/** How long a way in cell coordinates is. */
	static double LengthOf(const TArray<FVector2D>& Way);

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

	/** The place `FromCm` of the way and every point it turns at after that. For the floor map's line. */
	TArray<FVector> PointsFrom(float FromCm) const;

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
