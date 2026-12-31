// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** One attack's clip: `Attack` is its name in `EnemyAbilities()`. */
struct FCataclysmVoidClip
{
	const TCHAR* Attack = nullptr;
	const TCHAR* Clip = nullptr;
	/** How far into the clip its blow is, in seconds. */
	float StrikeSeconds = 0.0f;
	/** Where its blow falls, in degrees from straight ahead, to the right positive: an attack with a clip for each side. */
	float TowardDegrees = 0.0f;
};

/** One eye of the Watcher's as its Stare strikes: at the size it has at the Boss rung, from its middle on the floor, in cm. */
struct FCataclysmVoidEye
{
	float AheadCm = 0.0f;
	float RightCm = 0.0f;
	float HighCm = 0.0f;
};

/**
 * The violet light of a Void creature's own skin (`Glow` and `DiedAt` of its material): it grows evenly to `BrightestTimes`
 * while an attack warns, stays for a moment and falls back. Drawing only; nothing on a skin without those names.
 */
struct CATACLYSM_API FCataclysmVoidLight
{
	static constexpr float BrightestTimes = 2.5f;
	static constexpr float FallsWithinSeconds = 0.4f;

	void Grow(float Seconds, float ThenStaysSeconds);
	void Fall() { bGrows = false; }
	void Step(class USkeletalMeshComponent* Body, float Seconds);
	/** At its death, once: the material counts from this moment, for the creature's own Tick has ended. */
	static void GoOut(class USkeletalMeshComponent* Body);

	/** How many times its light at rest. */
	float Times = 1.0f;

private:
	bool bGrows = false;
	float GrowsSeconds = 1.0f;
	float StaysSeconds = 0.0f;
	float GrownSeconds = 0.0f;
	float ShownTimes = 1.0f;
	float AtRest = 0.0f;
	TWeakObjectPtr<class UMaterialInstanceDynamic> Skin;
};

/** Everything of a creature that depends on the body it wears. */
struct CATACLYSM_API FCataclysmVoidBody
{
	/** Whether the body is another creature's, worn until its own is made. */
	bool bStandsIn = false;

	const TCHAR* MeshPath = nullptr;
	const TCHAR* AnimationFolder = nullptr;
	const TCHAR* Idle = nullptr;
	const TCHAR* Walk = nullptr;
	/** Its idle while it sleeps for a floor's rule, or null for the ordinary one. */
	const TCHAR* Asleep = nullptr;
	/** What it plays as it crosses a mark of its health, or null. */
	const TCHAR* PhaseChange = nullptr;
	const TCHAR* Death = nullptr;
	/** Another way to die, or null. One of the two is drawn by lot. */
	const TCHAR* OtherDeath = nullptr;
	/** Held (`FCataclysmHeldMovements`): going down as it is stunned, or null; staying down; falling as it is knocked over, lying,
	 *  getting up. A body without `Stunned` has none of them. */
	const TCHAR* Stun = nullptr;
	const TCHAR* Stunned = nullptr;
	const TCHAR* Falls = nullptr;
	const TCHAR* Lies = nullptr;
	const TCHAR* GetsUp = nullptr;
	/** Running away from what frightens it, or null for its ordinary walk; and how fast that carries it. */
	const TCHAR* Afraid = nullptr;
	float AfraidSpeedCmPerSecond = 0.0f;
	/** Struck from the front, from behind, from the left, from the right. */
	const TCHAR* Struck[4] = {nullptr, nullptr, nullptr, nullptr};
	TArray<FCataclysmVoidClip> Attacks;
	/** Its ordinary blows, played in turn; `Clip` may be null, and the blow then falls at the same moment unseen. */
	TArray<FCataclysmVoidClip> Swings;

	/** Turning on the spot, or null for the idle. */
	const TCHAR* TurnLeft = nullptr;
	const TCHAR* TurnRight = nullptr;
	/** Waking up for a floor's rule, or null. */
	const TCHAR* Rise = nullptr;
	/** What every clip's name ends in once `PhaseChange` has opened more of its eyes, or null when it has one set of clips. */
	const TCHAR* OpenedEnding = nullptr;
	/** How fast it walks in `Walk` at the authored rate, in cm a second as it is seen in the game; 0 for not measured. */
	float WalkSpeedCmPerSecond = 0.0f;
	/** How long one loop takes to come up out of the one before. */
	float LoopBlendSeconds = 0.0f;

	/** How large the mesh is worn, before its rarity grows it. */
	float MeshScale = 1.0f;
	/** The body's, before its rarity grows it. The bar over its head stands on the capsule, so this is its height as well. */
	float CapsuleRadiusCm = 48.0f;
	float CapsuleHalfHeightCm = 90.0f;
	/** From its middle, up or down: where its shots begin. */
	float ShotAboveMiddleCm = 0.0f;
	float ShotAheadCm = 0.0f;

	/** Where its Stares leave: the one straight ahead, the right one, the left one. */
	TArray<FCataclysmVoidEye> Eyes;

	/** The clip in which it spits an eye, and the moment the eye leaves; no `Clip` when it has none. */
	FCataclysmVoidClip Spit;
	/** The mouth's eyes it can spit, the first the one the clip was made for, and where each leaves. */
	TArray<FName> SpitBones;
	TArray<FCataclysmVoidEye> SpitFrom;

	/** The bones a look is hung on. A test asks the mesh for every one named here. */
	TArray<FName> EyeBones;
	TArray<FName> FeetBones;
	/** The right hand and the left. */
	TArray<FName> FistBones;
	FName PullingHandBone;

	/** An attack's clip, or null when it has none. */
	const FCataclysmVoidClip* ClipOf(FName Attack) const;

	/** The attack's clip whose blow falls nearest to that side, in degrees from straight ahead, to the right positive. */
	const FCataclysmVoidClip* ClipToward(FName Attack, float Degrees) const;

	/** The name of every clip it can play, without `OpenedEnding`. */
	TArray<const TCHAR*> EveryClip() const;

	/** Whether a clip of its is never played with `OpenedEnding`: it does not sleep, wake or open its eyes with them open. */
	bool HasNoOpenedClip(const TCHAR* Name) const { return Name == Asleep || Name == Rise || Name == PhaseChange; }
};

/**
 * THE BODIES OF THE VOID'S BOSS AND OF SEVEN CREATURES, IN ONE PLACE. Six wear their own, made by the scripts in `tools/models`
 * and brought in by `void_creature_import.py`; the eye the boss drops still wears half a Voidling, and the Unburied and the
 * Walking Grave two of the player's own dead. The measures are those of the hand-over pages, 2026-12-24 and 2026-12-30. A NEW BODY FILLS ITS FUNCTION HERE AND CHANGES NO RULE of the fight.
 *
 * Functions and not constants, because another file's names are not there yet while constants are made.
 */
struct CATACLYSM_API FCataclysmVoidBodies
{
	static const FCataclysmVoidBody& Watcher();
	static const FCataclysmVoidBody& DroppedEye();
	static const FCataclysmVoidBody& Angler();
	static const FCataclysmVoidBody& Gorge();
	static const FCataclysmVoidBody& Splinterer();
	/** Death's, and here because one table is enough. */
	static const FCataclysmVoidBody& Pallbearer();
	static const FCataclysmVoidBody& Nailer();
	/** Both wear another's body until theirs are made, and no floor holds them before. */
	static const FCataclysmVoidBody& Unburied();
	static const FCataclysmVoidBody& WalkingGrave();
};
