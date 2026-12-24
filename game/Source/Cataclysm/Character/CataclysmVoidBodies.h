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
};

/** Everything of a creature that depends on the body it wears. */
struct CATACLYSM_API FCataclysmVoidBody
{
	/** Whether the body is another creature's, worn until its own is made. */
	bool bStandsIn = true;

	const TCHAR* MeshPath = nullptr;
	const TCHAR* AnimationFolder = nullptr;
	const TCHAR* Idle = nullptr;
	const TCHAR* Walk = nullptr;
	/** Its idle while it sleeps for a floor's rule, or null for the ordinary one. */
	const TCHAR* Asleep = nullptr;
	/** What it plays as it crosses a mark of its health, or null. */
	const TCHAR* PhaseChange = nullptr;
	const TCHAR* Death = nullptr;
	/** Struck from the front, from behind, from the left, from the right. */
	const TCHAR* Struck[4] = {nullptr, nullptr, nullptr, nullptr};
	TArray<FCataclysmVoidClip> Attacks;

	/** How large the mesh is worn, before its rarity grows it. */
	float MeshScale = 1.0f;
	/** The body's, before its rarity grows it. The bar over its head stands on the capsule, so this is its height as well. */
	float CapsuleRadiusCm = 48.0f;
	float CapsuleHalfHeightCm = 90.0f;
	/** From its middle, up or down: where its shots begin. */
	float ShotAboveMiddleCm = 0.0f;

	/** The bones a look is hung on. None while it stands in; a test asks the mesh for every one named here. */
	TArray<FName> EyeBones;
	TArray<FName> FeetBones;
	FName PullingHandBone;

	/** An attack's clip, or null when it has none. */
	const FCataclysmVoidClip* ClipOf(FName Attack) const;
};

/**
 * THE BODIES OF THE VOID'S BOSS AND OF THE ANGLER, IN ONE PLACE. Their own bodies are still being made (2026-12-23): each
 * wears another creature's until then. A NEW BODY FILLS ITS FUNCTION HERE AND CHANGES NO RULE of the fight.
 *
 * Functions and not constants, because another file's names are not there yet while constants are made.
 */
struct CATACLYSM_API FCataclysmVoidBodies
{
	static const FCataclysmVoidBody& Watcher();
	static const FCataclysmVoidBody& DroppedEye();
	static const FCataclysmVoidBody& Angler();
};
