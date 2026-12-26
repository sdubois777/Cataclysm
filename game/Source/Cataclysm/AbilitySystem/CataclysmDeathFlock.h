// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACataclysmDeathShown;

/**
 * THE CROWS OF DEATH'S CARRION CROWS (`docs/Skill_Looks.md`, "Death"; approved by the owner on 2026-12-23). Six of them circle over the enemy they hunt, within three metres of it, and over the user while there is none, each at a height, a distance and a speed of its
 * own and two the other way round, so that they are no ring. They go along with the user and DO NOT TURN WITH THEM. Only the look: whom a crow strikes and for how much is the skill's own rule.
 *
 * WHO HOLDS A FLOCK carries it, frame by frame, and it goes with that. The next look of the same user takes it over where it flies.
 */
struct CATACLYSM_API FCataclysmDeathFlock
{
	static constexpr int32 HowMany = 6;
	/** THE BLOW HAS FALLEN ALREADY as a crow leaves for it: the damage is dealt in the moment of the critical strike. */
	static constexpr float DivesSeconds = 0.28f;
	/** A flock that goes is out of the picture after so long. */
	static constexpr float GoesSeconds = 1.4f;

	/** They come down from above, one after another, and circle. */
	static void Circles(const AActor& User, ACataclysmDeathShown& Shown);

	/** The nearest one that is free drops on the enemy with open wings and climbs back. With no flock over the user, as when a trap called them, one comes down for it and flies on. */
	static void Dives(const AActor& User, const AActor& Enemy, FName SkillRow, ACataclysmDeathShown& Shown);

	/** They fly up and away. Nothing when there is no flock, or when it already does its last wheel. */
	static void Leaves(const AActor& User, ACataclysmDeathShown& Shown);

	/** All of them sweep once round the user low over the floor, no farther out than this, and then fly away. */
	static void Wheels(const AActor& User, float RadiusCm, ACataclysmDeathShown& Shown);

	/** Where the crows over this user are now. Read by tests. */
	static TArray<FVector> CrowsOf(const AActor& User);
};
