// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UAnimSequence;
class USkeletalMesh;

/**
 * THE ONE SIGN OF A STUN IN THE WHOLE GAME: the enemy drops to one knee, a fist on the floor and its head down, breathes there, and gets up when the stun
 * ends (`docs/Skill_Looks.md`, "Twelve signs"; the owner, 2026-12-23). Whoever stunned it and with what makes no difference.
 *
 * It hears the tag `State.Stunned` itself. The brain is not asked: it looks four times a second and takes a stun and a knockdown for one thing, and AN ENEMY THAT
 * IS KNOCKED DOWN DOES NOT KNEEL. One that dies on its knee falls at once, and one that is shoved slides on its knee.
 *
 * WHERE THE MOVEMENT COMES FROM: `tools/generate_kneeling.py` makes one clip for each body and names it after the body. A body without one, or a checkout
 * without the packs, shows no knee and nothing else changes. Kinds that cannot kneel have a clip under the same name in which they sag.
 */
struct CATACLYSM_API FCataclysmKneel
{
	/** Down fast, as a body gives way; up a little slower. */
	static constexpr float DownSeconds = 0.18f;
	static constexpr float UpSeconds = 0.28f;

	/** Hears this enemy's stuns from now on. Called again it hears each once. */
	static void Watch(ACharacter* Enemy);

	/** Kneels or gets up, as the enemy's state says now. */
	static void Refresh(ACharacter* Enemy);

	/** Whether it should be on its knee now: stunned, alive and not knocked down. */
	static bool Kneels(const ACharacter* Enemy);

	/** The paths under which a body's clip may lie: the one that git does not hold, and our own. */
	static TArray<FString> PathsFor(const FString& BodyName);

	/** The clip for this body, or null. A body that has none is looked for once. */
	static UAnimSequence* ClipFor(const USkeletalMesh* Body);
};
