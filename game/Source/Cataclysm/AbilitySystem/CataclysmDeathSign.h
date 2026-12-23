// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmModelLook.h"

class ACharacter;
class USkeletalMeshComponent;

/** THOSE OF DEATH'S TWELVE SIGNS THAT ARE MODELS, each with one meaning (`docs/Skill_Looks.md`, "Twelve signs"; approved by the owner on
 *  2026-12-23). */
enum class ECataclysmDeathSign : uint8
{
	/** Cracked old bones out of the floor, joint after joint: it pierces along the ground. */
	Bones,
	/** Torn grey strips that hang from an arm: this enemy deals less damage. */
	Linen,
	Count
};

/** One sign at one place. Everything it can be told, so that a skill, an enchantment, a trap and a gadget all ask in the same way. */
struct FCataclysmDeathSignAsk
{
	ECataclysmDeathSign Sign = ECataclysmDeathSign::Bones;

	/** Where bones leave the floor; the middle of the arm that linen hangs from. */
	FVector At = FVector::ZeroVector;

	/** A PLACE and not a direction: where bones run to, the end of the arm. */
	FVector Toward = FVector::ZeroVector;

	/** How long a strip of linen is. Bones take the way between their two places. */
	float LengthCm = 60.0f;

	/** How thick a bone is at its joints, how wide a strip of linen is. */
	float SizeCm = 13.0f;

	/** How high the point of the last bone stands over the floor. */
	float HighCm = 90.0f;

	/** From its first moment to its last. NOUGHT STAYS UNTIL `Close`. */
	float Seconds = 0.0f;

	/** How much later it comes, so that many do not come at once. */
	float LateSeconds = 0.0f;

	/** From 0 to 1: how much of it is dissolved in fine dots, where it stands before a warning or an enemy. */
	float SeeThrough = 0.0f;
};

/**
 * DEATH'S SIGNS: which files each has, and where and which way round it stands. What a sign of models can do while it lives, and when it
 * ends, is `ACataclysmModelLook`'s. RIME AND GREY ROT are no models but a second material on the enemy's own body, put on through
 * `UCataclysmBodyLayers`; one material holds both, because a body shows only one. Made by `tools/generate_death_signs.py`.
 */
struct CATACLYSM_API FCataclysmDeathSigns
{
	/**
	 * THE ONE FUNCTION THAT SHOWS THE MODELS. Null, and nothing drawn, when none of their files is here yet; a sign that is not there is left
	 * out and the others are drawn.
	 *
	 * @param User   whose skill it is, or the trap or gadget that casts it
	 * @param Holds  what they move with; without it they stay where they are
	 */
	static ACataclysmModelLook* Show(const AActor& User, TConstArrayView<FCataclysmDeathSignAsk> Asks, const FCataclysmModelHold& Holds = {});

	/** Linen on both arms of an enemy, each moving with its own; at the sides of a body that has none. One look for each arm. */
	static TArray<ACataclysmModelLook*> LinenOnTheArmsOf(const AActor& User, const ACharacter& Enemy, float Seconds);

	/** How far up rime climbs, as a share of the body's height: the ankles for a slow by less than 30%, the knees by less than 50%, else
	 *  the hips. Nought for none. */
	static float RimeFor(float SlowPercent);

	/**
	 * Rime climbs the legs to this share of the body's height, from where it already is, and cracks off at its end. Nought seconds stays
	 * until `EndRime`. Asked again it takes the new height and the new time.
	 */
	static void Rime(USkeletalMeshComponent& Body, float Share, float Seconds);
	static void EndRime(USkeletalMeshComponent& Body);

	/** Grey rot creeps out from a wound at this place in the world, this far, and falls to dust at its end. A newer wound takes its place. */
	static void Rot(USkeletalMeshComponent& Body, const FVector& WoundAt, float ReachesCm, float Seconds);
	static void EndRot(USkeletalMeshComponent& Body);

	/** Under which name both lie on a body (`UCataclysmBodyLayers`). */
	static const FName OnTheBody;
	/** The material of both. */
	static const TCHAR* const BodyMaterial;

	/** The files these signs are drawn with, for `FCataclysmReadyAssets`. Rime and rot need `BodyMaterial`. */
	static TArray<FString> FilesOf(TConstArrayView<ECataclysmDeathSign> Signs);

	/** The model of a sign, or null for none. */
	static const TCHAR* ModelOf(ECataclysmDeathSign Sign);

	/** How long rime takes to climb, and how long rime and rot take to go. The material holds the same numbers. */
	static constexpr float RimeClimbsSeconds = 0.35f;
	static constexpr float RimeGoesSeconds = 0.45f;
	static constexpr float RotGoesSeconds = 0.5f;
};
