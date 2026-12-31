// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * THE BODY THAT IS SEEN, for whatever is drawn ON a creature: the flash of a hit, a wound, a mark, a chain's end. The owner's 27 points, 2026-12-30:
 * the white flash of a blow hung a metre above a hound's back, so it looked as if it stood beside it.
 *
 * A creature's capsule is a rule: what can be struck, walked round and stood on. Its drawn body may be lower (a hound stands 130 cm high in a capsule
 * of 212, an Imp 112 in 176: `ACataclysmCharacterBase::SeenHeightCm`), may hang above the floor (a Psyker that flies: `SeenRisenCm`), and may be on
 * its way to where the rules have put it already (`FCataclysmBodySlide`). What is drawn on it goes by the drawn body in all three.
 *
 * ONE THAT STATES NO HEIGHT STAYS AS IT WAS: its capsule's height and its capsule's middle. Nothing here has a figure of its own for a creature.
 *
 * THE FLOOR UNDER IT IS STILL THE CAPSULE'S BOTTOM: whoever needs the floor asks the capsule, and never this height. THE CAPSULE ITSELF, and not
 * `AActor::GetSimpleCollisionHalfHeight`, which is nought for the dead: a blow that kills is drawn after the death.
 */
struct CATACLYSM_API FCataclysmSeenBody
{
	/** Whether it states how high its drawn body stands. */
	static bool KnowsItsHeight(const AActor& One);

	/** How high the drawn body stands, in the world, in cm, at the size its rank gives it. The capsule's whole height for one that states none. */
	static float HeightCm(const AActor& One);

	/** How far the middle of the drawn body lies above the capsule's, in the world, in cm: below nought for a low body, above it for one that flies. */
	static float MiddleOverTheCapsulesCm(const AActor& One);

	/**
	 * The same from the three figures, all in the world: the drawn height or nought for one that states none, half the capsule's height, and how far the
	 * body hangs above where it stands.
	 */
	static float MiddleOverTheCapsulesCm(float SeenHeightCm, float CapsuleHalfHeightCm, float RisenCm);

	/** The middle of the drawn body now, in the world: where it is seen (`FCataclysmBodySlide::SeenAt`), as low as it stands and as high as it flies. */
	static FVector MiddleAt(const AActor& One);

	/** A point that was worked out against the capsule's middle, against the drawn body's instead: as much lower or higher. */
	static FVector OnTheSeen(const AActor& One, const FVector& AgainstTheCapsule);

	/**
	 * WHERE A BLOW FROM `From` MEETS THE DRAWN BODY: on its skin, on the side the blow comes from, at the height of its middle, or of its flank or its knees
	 * where nothing of it is at that height. A hound is 2.5 m long, and struck from the side the flash belongs on its flank and not in its chest. Asked
	 * of the body's own parts (`UCataclysmBodyParts`), as a search is.
	 * THE MIDDLE for a body that has no parts, for a blow that comes from its own place, and for one that begins inside a part at every height asked.
	 */
	static FVector SkinToward(const AActor& One, const FVector& From);

	/** A blow from farther off than this is asked from this far: the parts are near the body. */
	static constexpr double AskedFromAtMostCm = 800.0;

	/** A line that meets the body within this much of its own beginning began inside it, and does not count. */
	static constexpr float BeginsInsideWithinCm = 1.0f;
};
