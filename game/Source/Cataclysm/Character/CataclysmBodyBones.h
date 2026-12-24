// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
class USkinnedMeshComponent;

/** A part of a body that something is hung on or drawn at. `LeftThigh` to `LeftHand` stand in the order of the right ones. */
enum class ECataclysmBodyPart : uint8
{
	Chest,
	Hips,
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
	static FName Find(const USkeletalMesh* Body, ECataclysmBodyPart Part);
	static FName Find(const USkinnedMeshComponent* Skin, ECataclysmBodyPart Part);
};
