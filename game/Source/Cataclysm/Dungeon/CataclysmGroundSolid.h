// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FCataclysmFloorPlan;

/** One solid thing on open ground: a turned box that stops bodies, and shots too where it is at least `ShotsPassBelowCm` high. */
struct CATACLYSM_API FCataclysmGroundSolid
{
	/** The middle of its foot, in centimetres from the middle of the floor. */
	FVector Foot = FVector::ZeroVector;

	/** Its length, width and height in centimetres. */
	FVector Size = FVector::ZeroVector;

	float YawDegrees = 0.0f;

	/** Whether it stands between the camera and ground one can walk on, and is therefore kept low. */
	bool bLow = false;

	/** IT STANDS ON GROUND THAT IS WALKED ON, so the navigation has to know it. Everything else stands on closed cells, and the floor's edge runs round those. */
	bool bOnWalkedGround = false;

	/** A shot passes what is lower than this. */
	static constexpr float ShotsPassBelowCm = 100.0f;

	/** And what stops a body there is this high, from the ground up: nobody steps onto a sack. */
	static constexpr float LowStopsAreCm = 120.0f;

	/** Whether it has to be put up as `ACataclysmOpenGround::PutUpTheStops` does it: a shot passes it, or the navigation has to know it. */
	bool IsAStopOfItsOwn() const { return bOnWalkedGround || Size.Z < ShotsPassBelowCm; }

	/** Adds to `Out` the walked cells in whose middle a body of this radius would stand in it. */
	void BarCells(const FCataclysmFloorPlan& Plan, float RadiusCm, TArray<FIntPoint>& Out) const;
};
