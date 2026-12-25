// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class USkeletalMesh;
class USkinnedMeshComponent;
struct FReferenceSkeleton;

/** A part of a body that something is hung on or drawn at. `LeftThigh` to `LeftHand` stand in the order of the right ones. */
enum class ECataclysmBodyPart : uint8
{
	Chest,
	/** The lowest joint of the back over the hips. */
	Waist,
	Hips,
	/** Where it leaves the trunk. */
	Neck,
	Head,
	LeftThigh,
	LeftShin,
	LeftFoot,
	LeftUpperArm,
	LeftForearm,
	LeftHand,
	RightThigh,
	RightShin,
	RightFoot,
	RightUpperArm,
	RightForearm,
	RightHand,
	Count,
};

/**
 * WHICH BONE OF A BODY IS ITS CHEST, whatever that body calls it. The bodies of the game come from different makers and none of
 * our own has all the usual names: the Imp's chest is `spine_3`, the Sentinel's `chest`, the Watcher's `spine_02`. What asks for
 * `spine_03` alone finds nothing on them and hangs on the capsule, where it does not move with the back.
 *
 * ONE SHORT LIST OF NAMES FOR EACH PART, the usual one first, AND NO TABLE FOR EACH CREATURE. Hind legs count as thigh, shin and
 * foot, fore legs as arm and hand. A new body whose names are in none of the lists fails
 * `Cataclysm.BodyBones.EveryBodyOfOurOwnHasAChestHipsAndTwoFeet` by its name.
 */
struct CATACLYSM_API FCataclysmBodyBones
{
	/** Its names, in the order they are asked for. */
	static const TArray<FName>& NamesOf(ECataclysmBodyPart Part);

	/** The bone of that part, or no name when the body has none. */
	static FName Find(const FReferenceSkeleton& Bones, ECataclysmBodyPart Part);
	static FName Find(const USkeletalMesh* Body, ECataclysmBodyPart Part);
	static FName Find(const USkinnedMeshComponent* Skin, ECataclysmBodyPart Part);
};

/**
 * HOW A BODY'S TRUNK LIES NOW, in the world: the line from between its hips to between its shoulders. What goes round a chest or hips goes round THIS LINE and
 * not round an upright one: a Hellhound and the Sentinel go on four legs, and an Imp leans.
 */
struct CATACLYSM_API FCataclysmBodyTrunk
{
	FVector Shoulders = FVector::ZeroVector;
	FVector Hips = FVector::ZeroVector;
	/** From the hips to the shoulders. */
	FVector Along = FVector::UpVector;
	/** Across `Along`: the way its breast looks, or for one that goes on four legs its BACK, which is what the camera sees. */
	FVector Front = FVector::ForwardVector;
	/** From hips to shoulders, and from the middle to one shoulder. */
	double LongCm = 0.0;
	double HalfWideCm = 0.0;
	/** It goes on four legs. */
	bool bLevel = false;

	/**
	 * How far the skin of a level body is over that line at the shoulders, and to its side, as a share of its length. MEASURED on the four hounds and the
	 * Sentinel, 2026-12-24: 0.34 to 0.47 at the shoulders, 0.16 to 0.41 at the hips.
	 */
	static constexpr double BackOverTheLine = 0.40;
	static constexpr double SideOfTheLine = 0.20;

	/** From the places of its two shoulders and its two hips, left and right. */
	static FCataclysmBodyTrunk Between(const FVector (&Shoulders)[2], const FVector (&Hips)[2], const FVector& Ahead);

	/** From its bones; unset for whoever has no body, or one without shoulders or hips. */
	static TOptional<FCataclysmBodyTrunk> Of(const AActor& Who);
};
