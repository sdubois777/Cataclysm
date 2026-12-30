// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FCataclysmFloorPlan;
struct FCataclysmColosseumShape;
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
 *
 * A SECOND SCENE, `-CataclysmBenchmark=boss` (2026-12-30), plays the owner's fight of 2026-12-27 against War's last boss
 * and measures no frames: see "THE SCENE boss" below.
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

	// -----------------------------------------------------------------------------------------------------------------
	// THE SCENE `boss`: `-CataclysmBenchmark=boss`.
	//
	// The owner, 2026-12-27, of the fight against War's last boss in tier 4: "he glitched out and went invisible and the
	// telegraph textures were tearing and weird looking." Reading the code did not find why he went invisible, so the
	// fight is played by itself, for as long as is asked, until the log or a picture shows it.
	//
	// WHAT IT PLAYS. The practice fight `Cataclysm.PracticeBoss War 4` opens, with a level 50 character that holds a
	// Void whip and a Demonic axe and has the owner's skills of that fight on the same keys (the fight's own log:
	// Snatch on Heavy, Blood and Iron on Special, Conflagration on Support, Feeding Dark on Aura, Many Arms on Ultimate,
	// Emberhaul on Movement). The three auras are turned on once; the other three keys are held, so each skill is used
	// as soon as it is ready, and the basic attack is swung on a beat. The player walks by the movement keys: toward
	// the boss, away from him, across the centre stone and round him, a leg every `BossWalkLegFrames`; and to the
	// edge of the centre stone while he leaps there and is stone, where the camera has him. It cannot die: its health
	// is made far too much for any blow.
	//
	// THE BOSS'S HEALTH IS HELD BY THE SCENE, so he lives for the whole length and changes life when the owner's did:
	// `BossHealthShareAt`. A ROUND lasts `BossRoundSeconds`; then the practice fight is begun again, with a new boss, so
	// each round brings Reforged twice.
	//
	// WHAT IT WRITES. Pictures with the game's camera into `-CataclysmBenchmarkOut=`: every Reforged from the leap on,
	// the first Volley, and the first `BossOutOfPlaceFilms` lines `BOSS BODY (out of place)`. And one last line,
	// `FRAME BENCHMARK DONE: ...`, by `BossFightSummary`.
	//
	// ITS VALUES: `-CataclysmBenchmarkSeconds=` (game seconds, `BossFightSeconds`), `-CataclysmBenchmarkRound=`
	// (`BossRoundSeconds`), `-CataclysmBenchmarkPictures=` (`BossMostPictures`) and `-CataclysmBenchmarkDrawEvery=`.
	// THE GAME'S CLOCK IS FIXED AS IN `fight` and the frame rate is not held, so the fight already runs as fast as
	// frames are drawn. `DrawEvery=N` draws the world in one frame of N only, at most `BossMostDrawEvery`, and in every
	// frame while pictures are taken: what happens is the same frames of the same clock, and fewer of them are drawn.
	// -----------------------------------------------------------------------------------------------------------------

	/** How long the fight lasts and how long one boss, in game seconds. */
	constexpr int32 BossFightSeconds = 300;
	constexpr int32 BossRoundSeconds = 90;

	/** When in a round his second and third life begin: 18 and 63 s, which is when Reforged began in the owner's fight
	 *  (06:48:05 and 06:48:50 of one that began 06:47:47). And what his health is put to then, a little under his own
	 *  thresholds of 66% and 33% (`ACataclysmWarlordCharacter`). */
	constexpr float BossSecondLifeAtSeconds = 18.0f;
	constexpr float BossThirdLifeAtSeconds = 63.0f;
	constexpr float BossSecondLifeHealthShare = 0.65f;
	constexpr float BossThirdLifeHealthShare = 0.32f;

	/** The player's hits take his health down from there, and it is filled again once it is this far under: a tenth
	 *  of his maximum, which keeps every life above the next one's threshold and him alive. */
	constexpr float BossHealthBandShare = 0.1f;

	/** The share of his maximum his health is held at, so long into a round. */
	CATACLYSM_API float BossHealthShareAt(float SecondsIntoTheRound);

	/** A leg of the player's walk lasts this long, or until it is walked: 2.5 s. */
	constexpr int32 BossWalkLegFrames = 150;
	constexpr int32 BossWalkLegs = 4;

	/**
	 * Where leg `Leg` of the walk goes, from where the player and the boss stand as it begins: 0 toward him, to 2.5 m
	 * from him; 1 away from him, to 10 m; 2 across the centre stone, to 7 m beyond the centre; 3 round him, a quarter
	 * turn at 6 m. Never nearer the wall than a fifth of the way from the centre to it.
	 */
	CATACLYSM_API FVector BossWalkGoal(int32 Leg, const FVector& Player, const FVector& Boss,
									   const FCataclysmColosseumShape& Shape);

	/**
	 * Whether `Slot`'s key is down on `Frame` of the boss fight. The three aura keys go down once each, half a second
	 * apart, because a second press puts an aura out. Heavy, Ultimate and Movement are held, which uses a skill as soon
	 * as it is ready, and let go for two frames every ten seconds, each at another moment, as a hand does.
	 */
	CATACLYSM_API bool IsBossKeyDown(ECataclysmAbilitySlot Slot, int32 Frame);

	/** Whether `Line` of the log says a boss began an ability (`FCataclysmHitLog`'s "ABILITY: ... (Boss) began X on",
	 *  and "(Cataclysm Boss)" for a last boss, which the played fight of 2026-12-30 did not count), and which. */
	CATACLYSM_API bool BossAbilityBegun(const FString& Line, FString& OutAbility);

	/** A round that has not begun so long after the practice fight was asked for fails the run, in real seconds. */
	constexpr float BossRoundWaitSeconds = 30.0f;

	/**
	 * What a round still waits for, in words for the failure, or nothing when it can begin. A NEW ROUND IS KNOWN BY ITS
	 * BOSS, another one than the round before fought. Until the played fight of 2026-12-30 it was known by its floor,
	 * and a practice fight begun again is built on the same floor: the second round never began and the game stood.
	 */
	CATACLYSM_API FString BossRoundWaitsFor(bool bFloorBuilt, bool bColosseum, bool bLivingBoss, bool bTheBossOfTheRoundBefore);

	/** The boss not drawn for longer than this, though he has stood within the screen for as long, ends the run as a
	 *  failure, in game seconds. */
	constexpr float BossLostSeconds = 2.0f;

	/** Whether that is so. A body hidden on purpose is not lost. */
	CATACLYSM_API bool IsBossLostFromSight(float NotDrawnForSeconds, float WithinTheScreenForSeconds, bool bHidden);

	/** Pictures are taken 15 a second: every fourth frame. */
	constexpr int32 BossFramesPerPicture = 4;

	/** The first so many out-of-place lines are filmed, each for so long from the line on. */
	constexpr int32 BossOutOfPlaceFilms = 3;
	constexpr float BossOutOfPlaceFilmSeconds = 2.0f;

	/** A Volley is filmed once, for so long from its warning on. Its marks are the two quarters it falls on, which
	 *  meet at the centre, so they always lie over the centre stone. */
	constexpr float BossVolleyFilmSeconds = 10.0f;

	/** Reforged is filmed from the leap to after the break-out: 1.267 s of leap, 4.4 s of stone, and the rest after. The
	 *  first so many of a run at 15 pictures a second, every later one at 2 a second. */
	constexpr float BossReforgedFilmSeconds = 7.0f;
	constexpr int32 BossReforgedFilmsInFull = 4;
	constexpr int32 BossFramesPerLaterPicture = 30;

	/** No more pictures than this in one run, so a long one does not fill the disk: about 3 MB each. */
	constexpr int32 BossMostPictures = 1500;

	/** The most frames of which one is drawn: 8, so the boss is still drawn 7 times a second and never "not drawn". */
	constexpr int32 BossMostDrawEvery = 8;

	/** What the last line says. */
	struct FBossFightCount
	{
		float GameSeconds = 0.0f;
		float RealSeconds = 0.0f;
		int32 Rounds = 0;
		int32 Reforged = 0;
		/** How often the boss began each ability, and the player each skill, by name. */
		TMap<FString, int32> BossAbilities;
		TMap<FString, int32> PlayerSkills;
		int32 OutOfPlaceLines = 0;
		/** The first five of them. */
		TArray<FString> FirstOutOfPlace;
		int32 Pictures = 0;
		/** Lines of the side finding of 2026-12-30: a material refused for a missing usage flag. */
		int32 UsageFlagLines = 0;
		FString FirstUsageFlagLine;
	};

	/**
	 * The last line: how long it ran, how often the boss began each ability and the player each skill (Snatch always
	 * named, also at 0), how many lines `BOSS BODY (out of place)` there were, and the first five. The side finding is
	 * named only when it showed.
	 */
	CATACLYSM_API FString BossFightSummary(const FBossFightCount& Count);
}
