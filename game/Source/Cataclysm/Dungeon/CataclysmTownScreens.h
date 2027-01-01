// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FCataclysmFloorPlan;
struct FCataclysmTownPlaced;

/** What somebody sees standing who walks through a town. All but the last three are large. */
enum class ECataclysmTownSight : uint8
{
	House,
	Ruin,
	Chapel,
	Stall,
	Cart,
	Fountain,
	Well,
	Column,
	Tombs,
	/** Sacs on the ground and what grows round them. */
	Nest,
	Arm,
	/** The torn edge, with the depth under it. */
	Edge,
	/** Walls no higher than a knee, and heaps. */
	LowWall,
	/** A barrel, a bench. */
	Thing,
	/** The way out, which the floor puts up itself. */
	Stairs,
	Count,
	LastLarge = Edge,
};

/** One screen: where the player stands, in centimetres from the corner of the floor's first cell, and what is in it. A bit for each `ECataclysmTownSight`. */
struct FCataclysmTownScreen
{
	FVector2D Player = FVector2D::ZeroVector;
	uint32 Seen = 0;

	bool IsEmpty() const { return Seen == 0; }
	bool HasALargeOne() const { return (Seen & ((2u << static_cast<uint32>(ECataclysmTownSight::LastLarge)) - 1u)) != 0; }
	/** Two different things, one of them large. */
	bool IsFull() const { return HasALargeOne() && (Seen & (Seen - 1u)) != 0; }
};

/**
 * WHAT IS IN SIGHT ON THE SHORTEST WAY through a town, from the start to the stairs, one screen for each cell of it. The coordinating session, 2027-01-01, from the
 * walk of the turn: single pictures were full, and two of three moments between them showed nothing that stands. THE SCREEN is what the camera shows of the ground:
 * 12 m ahead and 4 m behind; 6 m to each side at its lower edge, 8 m beside the player, 12 m at its upper edge.
 */
struct CATACLYSM_API FCataclysmTownScreens
{
	static TArray<FCataclysmTownScreen> Of(const FCataclysmFloorPlan& Plan, TConstArrayView<FCataclysmTownPlaced> Pieces);

	/** Whether a place is on the screen of somebody who stands at `Player`. */
	static bool Shows(const FVector2D& Player, const FVector2D& Place);

	/** The places one goes through, a cell apart, in centimetres from the corner of the floor's first cell. */
	static TArray<FVector2D> WayOf(const FCataclysmFloorPlan& Plan);
};
