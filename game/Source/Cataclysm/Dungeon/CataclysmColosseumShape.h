// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CataclysmColosseumShape.generated.h"

/**
 * THE FOUR GATES IN THE WAR CATACLYSM'S COLOSSEUM WALL (`docs/Proposal_War_Cataclysm_Boss.md`, "The room: the arena"),
 * slice W3. East is plus X, the top of the screen; west is minus X, where the player arrives. NORTH IS MINUS Y: the
 * camera looks along plus X and does not turn, so plus Y is the right of the screen, and with east at the top, north is
 * on the left. Derived from the camera for this slice and accepted by the coordinating session, 2026-12-11; the proposal
 * names the sides and never says which sign of Y is north.
 */
UENUM(BlueprintType)
enum class ECataclysmArenaGate : uint8
{
	None,
	/** The great gate at plus X, 6 m wide. */
	East,
	/** The great gate at minus X, 6 m wide, the camera's side. */
	West,
	/** The lesser gate at minus Y, 4 m wide. */
	North,
	/** The lesser gate at plus Y, 4 m wide. */
	South,
};

/** The four quarters of the colosseum's sand, one each side of each path. Named east or west first, by X. */
UENUM(BlueprintType)
enum class ECataclysmArenaQuarter : uint8
{
	/** Plus X, minus Y. */
	EastNorth,
	/** Plus X, plus Y. */
	EastSouth,
	/** Minus X, minus Y. */
	WestNorth,
	/** Minus X, plus Y. */
	WestSouth,
};

/**
 * THE COLOSSEUM'S ANSWERS TO ITS BOSS, slice W3: its centre, its two half-lengths, where a line meets its wall, which
 * gate a point on the wall is on, and which quarter a point is in. Plain arithmetic on the wall's inner ellipse, with no
 * world: `ACataclysmDungeonFloor::ColosseumShape` makes one for a built colosseum, and a test can make one anywhere.
 *
 * THE WARLORD'S SLICE READS `WallPointAlong`, `GateAt` AND `QuarterOf` (the coordinating session, 2026-12-11): keep their
 * names and signatures. Every point is a world point; only X and Y are read, and every point returned has the Z of the
 * point it was asked about.
 */
struct CATACLYSM_API FCataclysmColosseumShape
{
	/** The middle of the sand: the floor actor's location, at the floor's top. */
	FVector Centre = FVector::ZeroVector;

	/** The wall's inner face from the centre along X (east and west) and along Y (north and south), in centimetres. */
	double HalfLengthCm = 2400.0;
	double HalfWidthCm = 1800.0;

	/** The great gates' width, east and west, and the lesser gates', north and south: the proposal's 6 m and 4 m. */
	static constexpr float GreatGateWidthCm = 600.0f;
	static constexpr float LesserGateWidthCm = 400.0f;

	/**
	 * How far from the wall's inner face a point may be and still be on a gate, in or out: a judgement of slice W3, so
	 * a point found by `WallPointAlong`, or a body stopped a capsule's radius short of the wall, is read as at the wall.
	 */
	static constexpr float GateReachCm = 50.0f;

	/**
	 * WHERE A LINE FROM `From` ALONG `Direction` FIRST MEETS THE WALL'S INNER FACE: the answer to "he runs a straight
	 * line ... to the wall". The line is the horizontal part of `Direction`. False, and `OutWallPoint` unchanged, when
	 * `From` is outside the inner ellipse or `Direction` has no horizontal part.
	 */
	bool WallPointAlong(const FVector& From, const FVector& Direction, FVector& OutWallPoint) const;

	/**
	 * WHICH GATE A POINT ON THE WALL IS ON, or `None`: the answer to "if the line ends on a gate". The point must be
	 * within `GateReachCm` of the inner face, measured along its bearing from the centre; a great gate then takes the
	 * points within half its width of the X axis on its own side, and a lesser gate those within half its width of the Y
	 * axis on its own side.
	 */
	ECataclysmArenaGate GateAt(const FVector& WallPoint) const;

	/**
	 * WHICH QUARTER OF THE SAND A POINT IS IN: the answer to "the Volley and the standards' salvos fall by quarter". By
	 * the side of each path's middle line it is on; a point exactly on a line is on its plus side. Whether standing on
	 * a path shelters the player is for the Volley's slice to rule, not this one.
	 */
	ECataclysmArenaQuarter QuarterOf(const FVector& Point) const;

	/** The middle of a gate on the wall's inner face, at the centre's height; the centre for `None`. */
	FVector GateCentre(ECataclysmArenaGate Gate) const;

	/** A gate's width: `GreatGateWidthCm` east and west, `LesserGateWidthCm` north and south, and 0 for `None`. */
	static float GateWidthCm(ECataclysmArenaGate Gate);

	/** How far the inner face is from the centre along the horizontal direction `Bearing`, which need not be unit. */
	double InnerAlong(const FVector& Bearing) const;

	/** A gate's name, for log lines: "east", "west", "north", "south" or "none". */
	static const TCHAR* GateName(ECataclysmArenaGate Gate);

	/** A quarter's name, for log lines: "east-north" and so on. */
	static const TCHAR* QuarterName(ECataclysmArenaQuarter Quarter);
};
