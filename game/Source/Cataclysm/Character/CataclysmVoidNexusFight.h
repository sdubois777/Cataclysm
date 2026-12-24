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
	 * HOW FAST IT TURNS, in degrees a second, ruled by the coordinating session on 2026-12-23: slowly between its attacks, so
	 * whoever dashes past it stands behind it for up to a second and a half; and while it winds one up just so fast that it
	 * looks at the marked place when the blow falls, because the blow goes there whichever way its body looks.
	 */
	static constexpr float TurnDegreesPerSecond = 120.0f;
	static constexpr float MostTurnDegreesPerSecond = 180.0f;

	/** The speed that turns it `Degrees` in the `Seconds` left of a warning, and never more than the most. */
	static float WindUpTurnDegreesPerSecond(float Degrees, float Seconds)
	{
		return Seconds > 0.0f ? FMath::Min(Degrees / Seconds, MostTurnDegreesPerSecond) : MostTurnDegreesPerSecond;
	}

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
	 * during Devour", which has the rest of the 30. It begins with the attack after the one it fell due in, so up to 3.75 s
	 * later, and the last lands before 23, when Devour's warning begins.
	 */
	static constexpr float RoundSeconds = 30.0f;
	static constexpr float FirstEraseSeconds = 1.5f;
	static constexpr float SecondsBetweenErases = 8.0f;
	static constexpr int32 ErasesInARound = 3;

	/** How many Erases have fallen due by `Seconds` into the fight. */
	static int32 ErasesDueBy(float Seconds);

	/** Which way each wedge of one Erase points: `Facing`, which is at the player, and straight across too when `bTwo`. */
	static TArray<FVector> EraseFacings(const FVector& Facing, bool bTwo);

	/**
	 * ONE LIT SEAL IS ALWAYS LEFT CLEAR BY ERASE, the page's rule, so that burning ground never covers every place a Devour
	 * can be survived in. `Clear` holds the bearings, in degrees, of the lit seals no wedge will burn at the next Devour.
	 * An Erase aimed at bearing `Aimed`, of one wedge or two, that would reach all of them is turned by this many degrees,
	 * the fewest that leave one clear; nought when it leaves one as it is, or when `Clear` is empty.
	 */
	static double TurnToLeaveASealClear(double Aimed, bool bTwo, const TArray<double>& Clear);

	/**
	 * A wedge whose middle line points fewer degrees than this from a seal's middle reaches the seal, or a player whose own
	 * middle is on its rim: about 31.6.
	 */
	static double WedgeReachesASealDegrees();

	/**
	 * DEVOUR ENDS EVERY 30 SECONDS OF THE FIGHT. For 5 seconds every lit seal flashes; for 2 more everything is dragged
	 * towards the middle, the whole floor marked; then everything that is on no lit seal is hit, and the boss rests for 3.
	 * The hit is a third of the health of the character above, 85% on a critical strike, so one does not kill a player at
	 * full health.
	 */
	static constexpr float DevourWarningSeconds = 5.0f;
	static constexpr float DevourDragSeconds = 2.0f;
	static constexpr float DevourRestSeconds = 3.0f;
	static constexpr float DevourDamagePercent = 1200.0f;

	/**
	 * How fast it drags, in the pull's place. JUDGEMENT: the speed of the Death boss's Harvest, 7 m in all. The slowest
	 * character walks at 4 m a second, so one who is late still gains ground on it.
	 */
	static constexpr float DevourDragCmPerSecond = 350.0f;

	/** The seal a Devour is survived on is dark for the next three, which is 90 seconds, so two of five are always lit. */
	static constexpr int32 DevoursASealStaysDark = 3;

	/** What a moment of the fight is to Devour. */
	enum class EDevour : uint8
	{
		/** Nothing: it attacks. */
		None,
		/** It begins no attack any more, because the longest warning would end in Devour's own. */
		Held,
		/** The lit seals flash. */
		Flash,
		/** Everything is dragged towards the middle. */
		Drag,
		/** It has hit, and rests. */
		Rest,
	};

	/** What `Seconds` into the fight is to Devour. */
	static EDevour DevourAt(float Seconds);

	/**
	 * Where a fight saved `Seconds` into it goes on after a load: there, or, when a Devour was near or under way, where the
	 * boss begins to hold back for it, so that its whole warning is given again.
	 */
	static float ResumeAt(float Seconds);

	/** How many Devours have hit by `Seconds` into the fight. */
	static int32 DevoursBy(float Seconds) { return FMath::Max(0, FMath::FloorToInt(Seconds / RoundSeconds)); }

	/** Seconds from `Seconds` into the fight to the next Devour's hit. */
	static float SecondsToDevour(float Seconds) { return (DevoursBy(Seconds) + 1) * RoundSeconds - Seconds; }

	/**
	 * AT 60% OF ITS HEALTH IT ROARS, and from there every Devour raises one voidling out of each dark seal, the seal it has
	 * just put out among them: three at most, because no more are dark at once (`DevoursASealStaysDark`).
	 */
	static constexpr float VoidlingsHealthFraction = 0.6f;

	/** AT A QUARTER it roars again, and from there every Erase marks a second wedge straight across from the first. */
	static constexpr float TwoWedgesHealthFraction = 0.25f;

	/** Each roar, during which it takes a tenth of the damage, as every boss does in a phase change. */
	static constexpr float RoarSeconds = 2.5f;

	/** The way from `From` to `To` along the floor, one long; `Fallback`'s when the two are at one place. */
	static FVector WayTo(const FVector& From, const FVector& To, const FVector& Fallback);
};
