// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"

class UWorld;

/**
 * Gives each character a first delay of its own for a repeating timer that every character starts.
 *
 * WHY. A repeating timer keeps the timing of its first firing for as long as it runs. The creatures of a floor, and those of
 * a Horde wave, are made in one frame, so with one first delay for all of them they do that work in one frame from then on,
 * four times a second. Two timers had that fault: the thinking of `ACataclysmEnemyController` (issue #1543, over 100 ms in
 * one frame), and the quarter-second step of `ACataclysmCharacterBase`, which in the frame benchmark's scene of 2026-12-21,
 * with about 220 creatures standing, put 6 ms into every fifteenth frame.
 *
 * ONLY THE FIRST DELAY DIFFERS. The timer then repeats at its own interval, the same for every character.
 *
 * ONE COUNT FOR EACH WORLD, SINCE ISSUE #2827, rather than one for the process. The process-wide count gave a creature a
 * first think that depended on how many enemies every earlier test had possessed, so a test that moved the clock with an
 * enemy alive could give one result alone and another in the whole suite. Characters of two worlds never share a timer
 * manager, so the count only ever spread the characters of one world. A new world starts at 0, whose first character waits
 * one whole interval.
 */
class CATACLYSM_API FCataclysmTimerSpread
{
public:
	/**
	 * How long the next character of `World` to start its timer waits for the first firing: above zero and at most
	 * `IntervalSeconds`. Takes the world's next count.
	 */
	float NextFirstDelaySeconds(const UWorld* World, float IntervalSeconds);

	/**
	 * The arithmetic by itself, for a character with `StartedBefore` others of its world before it. The golden ratio
	 * spreads any run of consecutive counts evenly over the interval, wherever the run starts. A random draw would bunch,
	 * and it would take numbers from the random stream that other systems draw from.
	 */
	static float FirstDelaySeconds(float IntervalSeconds, uint32 StartedBefore);

	/**
	 * FOR TESTS. While true, every character of `World` that starts its timer waits one whole interval, so a test can count
	 * firings from the moment it made a character.
	 */
	void KeepTogetherForTests(const UWorld* World, bool bTogether);

private:
	struct FStarted
	{
		/** How many characters of the world have started the timer. Unsigned, so past its largest value it is 0 again. */
		uint32 Count = 0;
		bool bTogether = false;
	};

	/**
	 * KEYED BY `TObjectKey`, which carries the object's serial number, so a world made where a destroyed one was is a new
	 * key. Entries of worlds that are gone are removed the next time any world is asked for, so the map holds only the
	 * worlds alive.
	 */
	TMap<TObjectKey<UWorld>, FStarted> StartedByWorld;

	FStarted& StartedIn(const UWorld* World);
};
