// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

enum class ECataclysmSiegeWeapon : uint8;

/**
 * HOW A WEAPON OF WAR'S SIEGE MOVES WHEN IT FIRES, as numbers and without a world. Time is counted from the moment its shot
 * leaves it: below 0 it begins to move, and after `OverAfterSeconds` it is at rest again and loaded.
 *
 * In the weapon's own axes, its front toward +X. A pitch below 0 lifts what points backward and throws it over to the front.
 * `tools/models/war_siege_parts.py` cuts the parts; `tools/tests/test_war_siege_parts.py` holds the places below equal to its own.
 */
struct CATACLYSM_API FCataclysmSiegePose
{
	/** The bombard: how far back it has been kicked, how far its muzzle is thrown up, and the same of the posts behind it. */
	double KickCm = 0.0;
	double KickPitch = 0.0;
	double WallCm = 0.0;
	double WallPitch = 0.0;

	/** The arm about its axle. The catapult's frame also jolts by `KickPitch`. */
	double ArmPitch = 0.0;

	/** The box of stones, and the sling from the arm's tip to the bale. */
	double WeightPitch = 0.0;
	double SlingPitch = 0.0;

	/** Whether what it throws is still, or again, on it, and whether the arm is hooked down. */
	bool bLoaded = true;
	bool bHooked = true;

	/** How long before the shot leaves it begins to move. */
	static float BeginsBefore(ECataclysmSiegeWeapon Weapon);
	static constexpr float OverAfterSeconds = 9.5f;

	static FCataclysmSiegePose At(ECataclysmSiegeWeapon Weapon, double SinceTheShotLeft);

	/** Where its shot is as it leaves, from the middle of its place on the ground. */
	static FVector Leaves(ECataclysmSiegeWeapon Weapon);

	/** The places its parts turn about, from there too. */
	static const FVector WallFoot;
	static const FVector CatapultAxle;
	static const FVector CatapultStone;
	static const FVector TrebuchetAxle;
	static const FVector TrebuchetHangs;
	static const FVector TrebuchetTip;
	static constexpr double SlingCm = 361.0;

	/** A place on a part that hangs at `Axle`, once that has turned. */
	static FVector Turned(const FVector& Axle, double Pitch, const FVector& Place);
};
