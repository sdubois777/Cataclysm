// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

/**
 * THE LIGHT OF DEATH'S BOSS ON WHAT IS ROUND IT: pale green and weak, from deep in its chest and from between its eyes. Two
 * small lights without shadows on the body's own sockets (`chest_light`, `eye_l` and `eye_r`), and nothing else: the glow of
 * the eyes and of the hole itself is the body's material (its number `Glow`).
 *
 * `ACataclysmAbominationBodyCharacter` hangs them on when its body is resolved and sets them wherever it sets the material's
 * `Glow`, so both fights have them. `Put` a second time does nothing. A glowing air round them is not made.
 */
struct CATACLYSM_API FCataclysmAbominationLight
{
	/**
	 * How bright each is at `Glow` 1 and the boss's first size, and how far it reaches. THE CHEST'S LIGHTS ITS HOLE AND THE LIMBS ROUND IT AND
	 * NOTHING ELSE: at 6 candelas and 4.2 m it lit the walls two metres away and the insides of the corpses, which it reaches because it has
	 * no shadows, so that one looked into green shells from behind (the engine's first stills, 2027-01-01). The eyes' lights brow and cheeks.
	 */
	static constexpr float ChestCandelas = 1.5f;
	static constexpr float ChestReachCm = 160.0f;
	static constexpr float EyesCandelas = 0.5f;
	static constexpr float EyesReachCm = 90.0f;

	/** Hangs the two lights on the body's sockets, once. Answers how many hang on it now: 2, or fewer when a socket is missing. */
	static int32 Put(USkeletalMeshComponent& Body);

	/** As bright as `Glow` says: 1 as it stands, 0 out, above 1 while its chest is open or it eats. */
	static void Set(USkeletalMeshComponent& Body, float Glow);
};
