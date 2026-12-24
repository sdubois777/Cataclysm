// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;
struct FReferenceSkeleton;

/**
 * WHAT WAR LAYS OVER A SURFACE THAT IS THERE ALREADY, instead of hanging a model on it: the stripe of chalk on an enemy's body, one of the twelve signs
 * (`docs/Skill_Looks.md`), and the dents that blows leave in the player's own shield. The materials are made by `tools/generate_war_signs.py`, their numbers
 * stand in `tools/war_sign_moves.py`, and `UCataclysmBodyLayers` puts them on, so that a flash or a glow of somebody else is not lost.
 */
struct CATACLYSM_API FCataclysmWarPaint
{
	/** Where the stripe lies on a body as its model was made, in cm: how high, how far to each side, and how wide it is. */
	struct FStripe
	{
		float Middle = 128.0f;
		float Half = 19.0f;
		float WideCm = 12.0f;
	};

	/** Measured on the bones: a hand's width under the shoulders, and as wide as they are. On one that goes on four legs along its back and sides, at the height
	 *  of its backbone. Unset for a body without shoulders. */
	static TOptional<FStripe> StripeFor(const FReferenceSkeleton& Bones);

	/** THE CHALK-WHITE STRIPE: this enemy takes more damage from everyone, for so long. Put on again it stays until the later end. */
	static bool Stripe(const AActor& On, float Seconds);

	/** At most so many dents can be told apart on one shield. */
	static constexpr int32 MostDents = 6;

	/**
	 * ONE MORE DENT in the shield this character carries, up to `MostDents`, and how many it has now. 0 without a shield. They stay for as long as Braced
	 * Guard's store holds something, so a dented shield says that the next hit will be harder.
	 */
	static int32 Dent(const AActor& Bearer);

	/** What it carries in the left hand, a shield or a second weapon, or null. */
	static UStaticMeshComponent* ShieldOf(const AActor& Bearer);

	/** A shield in the left hand: its middle, the two ways it is wide, each as long as half of it, and the way it faces. In the world. */
	struct FHeldShield
	{
		UStaticMeshComponent* On = nullptr;
		FVector Middle = FVector::ZeroVector;
		FVector Across = FVector::ZeroVector;
		FVector Up = FVector::ZeroVector;
	};
	/** Unset with an empty hand, with any item in it that is no shield, and for whoever wears no items. */
	static TOptional<FHeldShield> RealShieldOf(const AActor& Bearer);

	static FString DentsFile();
	static FString StripeFile();
};
