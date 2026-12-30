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
 * WHERE THE MOVEMENT COMES FROM: `tools/generate_kneeling.py` makes one clip for each body and names it after the body. Kinds that cannot kneel have a clip
 * under the same name in which they sag. A BODY WITHOUT A CLIP, the Lich's and the Wraith's among them, SAGS AND STANDS STILL (the coordinating session,
 * 2026-12-23): whatever it plays comes to a stop, it leans forward round its feet, and what floats or wears a robe to the floor sinks as well. That is done
 * from outside; its files stay unopened.
 *
 * A BODY MADE WITH A MOVEMENT FOR IT KNEELS BY ITSELF (`ACataclysmEnemyCharacter::ShowsItsOwnStun`): the Imp and the Corrupted Sentinel.
 */
struct CATACLYSM_API FCataclysmKneel
{
	/** Down fast, as a body gives way; up a little slower. */
	static constexpr float DownSeconds = 0.18f;
	static constexpr float UpSeconds = 0.28f;

	/** For a body without a clip: how soon what it plays stands still, how fast it leans, how far, and how far one that floats sinks. */
	static constexpr float StopsSeconds = 0.15f;
	static constexpr float SagsSeconds = 0.2f;
	static constexpr float LeansDegrees = 12.0f;
	static constexpr float SinksCm = 15.0f;

	/** Hears this enemy's stuns from now on. Called again it hears each once. */
	static void Watch(ACharacter* Enemy);

	/** Kneels or gets up, as the enemy's state says now. */
	static void Refresh(ACharacter* Enemy);

	/** It goes down no sooner than so many seconds from now, for a blow whose striker is still seen on the way (Whip Swing), or for one
	 * that lies on its back (`FCataclysmBodySlide::Tip`). One on its knee gets up for so long, once `Refresh` is asked. */
	static void NotBefore(ACharacter* Enemy, float Seconds);

	/** Whether it should be on its knee now: stunned, alive and not knocked down. */
	static bool Kneels(const ACharacter* Enemy);

	/** Whether this rule sets how fast the body's mesh plays now: a body without a clip of its own, until it stands again. */
	static bool HoldsItsPace(ACharacter* Enemy);

	/** How a body without a clip is leant and sunk by its sag now, in the space its mesh hangs in; nothing for one that does not sag. For whoever asks
	 *  where a drawn body should be (`ACataclysmEnemyCharacter::BodySeenNow`). */
	static FTransform SagNow(const ACharacter* Enemy);

	/** The paths under which a body's clip may lie: the one that git does not hold, and our own. */
	static TArray<FString> PathsFor(const FString& BodyName);

	/** The clip for this body, or null. A body that has none is looked for once. */
	static UAnimSequence* ClipFor(const USkeletalMesh* Body);
};
