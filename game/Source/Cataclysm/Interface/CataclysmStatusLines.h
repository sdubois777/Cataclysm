// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Containers/Map.h"
#include "Containers/UnrealString.h"
#include "Templates/Function.h"
#include "UObject/ObjectKey.h"

class AActor;

/**
 * THE WORDS UNDER THE CREATURES' BARS, EACH CREATURE ASKED FOR ITS OWN TEN TIMES A SECOND. Issue #3032.
 *
 * `UCataclysmCombatOverlay::StatusLineFor` asks about fifty questions of one creature, and until 2026-12-23 the display
 * asked them of every creature near the screen in every frame. The coordinating session, 2026-12-23: a word may come up
 * to a tenth of a second late, "with one exception: a stun, a knockdown and a death show at once". So those three are
 * looked at in every frame (`ShownAtOnce`), and a change of one has the whole line asked for at once.
 *
 * THE LINE IS DRAWN IN EVERY FRAME, at the creature's place in that frame. Only what it says is kept.
 *
 * NOT ALL IN ONE FRAME: creatures that come near the screen together are asked for the second time after different parts
 * of the interval, so the work is spread over its frames.
 */
class CATACLYSM_API FCataclysmStatusLines
{
public:
	/** How old a kept line may be, in seconds of real time, which neither a pause nor slowed time stretches. */
	static constexpr double SecondsBetween = 0.1;

	/** Into how many parts of `SecondsBetween` the first of a creature's intervals is divided. */
	static constexpr uint32 Parts = 8;

	/** Which of a stun, a knockdown and a death this creature has now, one bit for each. */
	static uint8 ShownAtOnce(const AActor* Creature);

	/**
	 * A creature's line: the kept one, or `Ask`'s answer when there is none, when it is `SecondsBetween` old, or when
	 * `AtOnce` is not what it was when the line was asked for.
	 *
	 * @param AtOnce     `ShownAtOnce` of this creature, in this frame
	 * @param NowSeconds the world's real time
	 */
	const FString& LineFor(const AActor* Creature, uint8 AtOnce, double NowSeconds, TFunctionRef<FString()> Ask);

	/** Drops every creature whose line was not asked for at `NowSeconds`: it is dead, gone or away from the screen. */
	void KeepOnlyThoseSeenAt(double NowSeconds);

	/** How many creatures' lines are kept. */
	int32 Num() const { return Kept.Num(); }

private:
	struct FKept
	{
		FString Line;
		double AskedAt = 0.0;
		double SeenAt = 0.0;
		uint8 AtOnce = 0;
	};

	TMap<TObjectKey<const AActor>, FKept> Kept;
};
