// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FCataclysmFloorPlan;
enum class ECataclysmAbilitySlot : uint8;

/**
 * A fight the game plays by itself and records, so two builds can be compared frame for frame. Issue #3032.
 *
 * STARTED BY A COMMAND-LINE SWITCH AND NOTHING ELSE: `-CataclysmBenchmark=fight`. There is no console command and no
 * key, so nobody reaches it in play, and a Shipping build does not contain it. `tools/frame_benchmark.py` starts it,
 * reads what it records and prints the figures; run that rather than typing the switch.
 *
 * WHAT IT PLAYS. Floor seed 547 with the Halls layout, which is the floor issue #825 measured on 2026-08-22, with the
 * designed number of creatures on it. A level 100 character with a Death staff (or the weapon
 * `-CataclysmBenchmarkWeapon=<type>_<weapon>` names, since 2026-12-22), worn gear and spent passive points
 * stands where the most creatures are. `PackSize` creatures fight it. One dies on a fixed beat, through its own death
 * and with its own drops, and once `GroupSize` have died a group of that many comes in together. `MinionCount` minions fight beside the character, every skill key
 * but the movement one is pressed on a fixed beat, and dropped items lie on the floor under the ordinary interface.
 *
 * `-CataclysmBenchmarkFloor=town` plays the same fight on a floor of the Void's town (2026-12-23), and `=field` on
 * War's battlefield, to price those floors.
 *
 * WHY THE GAME'S CLOCK IS FIXED. Every frame advances the game by one sixtieth of a second however long it took, so
 * frame 1,000 is the same moment of the same fight on a fast build and a slow one. What is recorded is the real time
 * each frame took. Without this a slower build would play fewer frames of the fight and be compared on another scene.
 *
 * WHAT RECORDS IT is the engine's own CSV profiler, not a timer of this project's.
 */
namespace CataclysmFrameBenchmark
{
	/** Game time each frame advances. */
	constexpr double SecondsPerFrame = 1.0 / 60.0;

	/** Recorded but reported apart: the first time each effect, sound and creature is seen is in these. 15 seconds. */
	constexpr int32 WarmUpFrames = 900;

	/** What the figures are taken from. 75 seconds, so one garbage collection, about every 61, falls inside. */
	constexpr int32 MeasuredFrames = 4500;

	constexpr int32 PackSize = 24;

	/** `-CataclysmBenchmarkPack=<count>` fights another number of them, at least one group and at most this many. */
	constexpr int32 MostInThePack = 120;
	constexpr int32 MinionCount = 8;
	constexpr int32 DropsToStartWith = 20;

	/** The oldest go once there are more, so the floor does not grow heavier through the run. */
	constexpr int32 MostDrops = 40;

	/** One creature dies this often. */
	constexpr int32 FramesPerDeath = 30;

	/** And this many come in together once as many have died, one a frame. A real pack notices the player within a few
	 *  frames of each other, and each of them that does can make the game save, so one at a time would hide that. */
	constexpr int32 GroupSize = 8;
	constexpr int32 FramesPerGroup = FramesPerDeath * GroupSize;

	/** A skill key goes down at the start of each beat and comes up `KeyHeldFrames` later. */
	constexpr int32 FramesPerKeyBeat = 60;
	constexpr int32 KeyHeldFrames = 45;

	/**
	 * `-CataclysmBenchmarkChangeTo=Demonic_Dagger` puts that weapon into the hand on this frame, in the middle of the
	 * fight, and `-CataclysmBenchmarkRest=<frames>` leaves its skills alone for so long afterwards. For what a change of
	 * weapon costs and for whether the first use of its skills stops the game. The frame is measured and on a key beat.
	 */
	constexpr int32 ChangeFrame = WarmUpFrames + 600;

	/** Whether the player strikes on `Frame`, when the weapon changes and `RestFrames` follow. */
	CATACLYSM_API bool StrikesOn(int32 Frame, bool bChanges, int32 RestFrames);

	/**
	 * Whether `CommandLine` asks for a benchmark, and which scene. False for every command line without the switch,
	 * which is every ordinary start of the game.
	 */
	CATACLYSM_API bool IsAskedFor(const TCHAR* CommandLine, FString& OutScene);

	/** Whether a creature of a new group comes in on `Frame` of the fight. */
	CATACLYSM_API bool ArrivesOn(int32 Frame);

	/** Whether `Slot`'s key is down on `Frame` of the fight. Never the movement key, which would leave the pack. The
	 *  aura key goes down once only, because a second press puts the aura out. */
	CATACLYSM_API bool IsKeyDown(ECataclysmAbilitySlot Slot, int32 Frame);

	/**
	 * The floor cell with the most of `Creatures` within `RadiusCells` of it, among cells whose eight neighbours are
	 * all floor. The first in the plan's order when several tie. (-1, -1) when no cell qualifies.
	 */
	CATACLYSM_API FIntPoint MostCrowdedCell(const FCataclysmFloorPlan& Plan, const TArray<FIntPoint>& Creatures,
											int32 RadiusCells);
}
