// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FCataclysmDungeon;

/**
 * The clock of a Timed dungeon. `docs/Cataclysm_GDD_v2.md`, Dungeon Sub-Types: "Failing the time limit is treated as
 * dying. Killing enemies adds time. Rewards scale with clear speed."
 *
 * Each floor reached gives its seconds, the first twice as many and the last some more, each kill gives one, what is left
 * carries over to the next floor, and there is no upper limit. At nought the character dies. `ACataclysmDungeonGameMode` holds one, steps
 * it every frame of play, and saves it.
 *
 * EVERY FIGURE IS A FIRST GUESS, ruled by the coordinating session on 2026-12-21 from floors timed in tiers 1 and 2 alone,
 * for the owner to tune after playing. `docs/DECISIONS.md` has what was measured. They are all in this struct.
 *
 * IT READS NO CLOCK OF ITS OWN: it is stepped by the game's time, which stands still while the game is paused, and every
 * menu screen pauses the game in a dungeon.
 */
struct CATACLYSM_API FCataclysmTimedClock
{
	/** Seconds each floor gives, at difficulty tiers 1 to 8. */
	static constexpr float FloorSecondsByTier[] = {180.0f, 165.0f, 150.0f, 135.0f, 120.0f, 105.0f, 90.0f, 75.0f};

	/** How many times its tier's seconds the first floor gives, at every tier: a new character is slowest there. */
	static constexpr float TimesOnTheFirstFloor = 2.0f;

	/** Seconds the last floor gives besides its own, for its boss. */
	static constexpr float SecondsMoreOnTheLastFloor = 60.0f;

	/** Seconds a kill gives, at every tier. */
	static constexpr float SecondsAKill = 1.0f;

	/** With this many seconds left or fewer the clock is drawn in red. */
	static constexpr float SecondsThatWarn = 30.0f;

	/** The seconds a floor gives at a difficulty tier, held inside tiers 1 to 8. */
	static float SecondsAFloor(int32 DifficultyTier);

	/** Whether a dungeon has a clock: a Timed one, and not a Cataclysm's boss dungeon, whose floors are arenas. */
	static bool HasOne(const FCataclysmDungeon& Dungeon);

	/** A walk into a dungeon with a clock begins, with nothing on it: the first floor reached gives its seconds. */
	void Begin();

	/** The walk ended, or the last boss died: nothing runs and nothing is shown. */
	void Stop();

	/** A floor is reached. Nothing while no clock runs. */
	void ReachFloor(int32 DifficultyTier, bool bFirstFloor, bool bLastFloor);

	/** An enemy whose death pays loot and experience was killed by the player or by anything of theirs. */
	void NoteKill();

	/**
	 * `Seconds` of play passed. True on every step that ends with nothing left, not on the first alone: a character that
	 * something kept alive at 0:00 is asked to die again, so nothing a player wears outlasts the clock.
	 */
	bool Step(float Seconds);

	bool IsRunning() const { return bRunning; }
	float SecondsLeft() const { return Left; }
	float SecondsGiven() const { return Given; }

	/** What a save puts back. */
	void Restore(bool bWasRunning, float LeftThen, float GivenThen);

	/** "4:05", rounded up to the second, so it reads 0:00 only when nothing is left. */
	static FString Shown(float Seconds);

	/** How the clock works, for the player to read before entering: on the empire map and on the city screen. */
	static FString HowItWorks(int32 DifficultyTier);

private:
	bool bRunning = false;
	float Left = 0.0f;

	/** Every second given so far, the kills' among them. */
	float Given = 0.0f;
};
