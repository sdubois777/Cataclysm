// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * THE VOID NEXUS'S FIGHT, AS FIGURES AND RULES WITH NO WORLD. `ACataclysmVoidNexusCharacter` fights it.
 *
 * THE FIGURES ARE THE OWNER'S PAGE about the fight, read and approved on 2026-12-21 and recorded in
 * `docs/DECISIONS.md`. A figure the page does not give says that it is a judgement.
 *
 * EVERY DAMAGE FIGURE IS A SHARE OF ONE ORDINARY HIT. At tier 1, for a character with 708 health at the end of that tier,
 * 100% lands 20, and 50 on a critical strike.
 */
struct CATACLYSM_API FCataclysmVoidNexusFight
{
	/**
	 * THE PULL: the player slides towards the middle at 1 m a second, the owner's figure, from their first action to the
	 * end of the fight, and only a seal stops it. The slowest character walks at 4 m a second.
	 */
	static constexpr float PullCmPerSecond = 100.0f;

	/** Seconds from one blow landing to the next warning, so a Smash lands about 3 s after the one before it. */
	static constexpr float SecondsBetweenAttacks = 1.9f;

	/**
	 * SMASH, at a player within 6 m: a third of a circle in front of it, and every third one all the way round, which is
	 * warned for longer because a player beside the boss has 6 m to walk.
	 */
	static constexpr float SmashReachCm = 600.0f;
	static constexpr float SmashAngleDegrees = 120.0f;
	static constexpr float SmashWarningSeconds = 1.1f;
	static constexpr float RoundSmashWarningSeconds = 1.6f;
	static constexpr int32 RoundSmashEvery = 3;
	static constexpr float SmashDamagePercent = 300.0f;

	/** Whether the Smash after `Landed` of them goes all the way round. */
	static bool IsRoundSmash(int32 Landed) { return Landed % RoundSmashEvery == RoundSmashEvery - 1; }

	/** THE BLACK SHOT, at a player further away: one slow ball down a marked lane to the wall. */
	static constexpr float ShotWarningSeconds = 1.0f;
	static constexpr float ShotRadiusCm = 100.0f;
	static constexpr float ShotSpeedCmPerSecond = 1000.0f;
	static constexpr float ShotDamagePercent = 150.0f;

	/**
	 * How high above the floor its middle flies: the height of the player's own middle, which is 96 cm up. A shot keeps the
	 * height it is fired at, and the Nexus's own middle is 3.6 m up, so a ball fired from there would pass over everybody.
	 */
	static constexpr float ShotHeightCm = 100.0f;

	/** More bodies than its lane can hold, so only the wall stops it. A shot that pierces nobody is also only 40 cm wide. */
	static constexpr int32 ShotPierce = 99;

	/** ERASE: a tenth of the room, from the middle to the wall, marked on the player, that then burns who stands on it. */
	static constexpr float EraseWarningSeconds = 1.5f;
	static constexpr float EraseAngleDegrees = 36.0f;
	static constexpr float EraseBurnSeconds = 30.0f;
	/** Each second, and once a second however many wedges a body stands in. */
	static constexpr float EraseBurnPercent = 200.0f;

	/** The wall's distance from the middle, which the wedge and the ball both reach. */
	static constexpr float RoomReachCm = 1800.0f;

	/**
	 * WHEN AN ERASE FALLS DUE: 1.5, 9.5 and 17.5 seconds into every 30 of the fight. The page's "every 8 seconds, never
	 * during Devour": the rest of the 30 is where Devour goes, which the next slice builds. It begins with the attack after
	 * the one it fell due in, so up to 3.75 s later, and the last lands before 23, when Devour's warning will begin.
	 */
	static constexpr float RoundSeconds = 30.0f;
	static constexpr float FirstEraseSeconds = 1.5f;
	static constexpr float SecondsBetweenErases = 8.0f;
	static constexpr int32 ErasesInARound = 3;

	/** How many Erases have fallen due by `Seconds` into the fight. */
	static int32 ErasesDueBy(float Seconds);

	/** BELOW A QUARTER OF ITS HEALTH every Erase marks a second wedge straight across the room from the first. */
	static constexpr float TwoWedgesHealthFraction = 0.25f;

	/** The roar as it crosses that, during which it takes a tenth of the damage, as every boss does in a phase change. */
	static constexpr float RoarSeconds = 2.5f;

	/** Which way each wedge of one Erase points: `Facing`, which is at the player, and straight across too when `bTwo`. */
	static TArray<FVector> EraseFacings(const FVector& Facing, bool bTwo);

	/** The way from `From` to `To` along the floor, one long; `Fallback`'s when the two are at one place. */
	static FVector WayTo(const FVector& From, const FVector& To, const FVector& Fallback);
};
