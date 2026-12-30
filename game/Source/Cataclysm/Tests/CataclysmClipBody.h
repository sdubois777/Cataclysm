// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "ReferenceSkeleton.h"

/**
 * WHAT A CLIP DOES TO THE BODY THAT PLAYS IT, read from the clip itself and not from a body on the screen: how far the
 * middle of its bones is taken from where the body was made, and how large the bones are. The two measures are the
 * ones a boss's drawn body is held to in play (`ACataclysmEnemyCharacter::BonesMiddleAwayCm`, `BonesSizePercent`).
 *
 * WHY. Greystone's `Ability_Ultimate` lifts its root bone 39 m. The Warlord played it whole as stone, his body left the
 * screen, and the owner saw on 2026-12-27: "he glitched out and went invisible". No check read a clip for that.
 */
namespace CataclysmClipBody
{
	/** One moment of a clip. */
	struct FAt
	{
		/** The middle of all bones against the pose the body was made in, in cm of the body's own space. */
		float MiddleAwayCm = 0.0f;
		/** The bones' size against that pose, in percent: the middle one of all of them. */
		float SizePercent = 100.0f;
		/** Where the root bone is, in the body's own space. */
		FVector Root = FVector::ZeroVector;
	};

	/**
	 * The clip `Seconds` in, as it was made. A BONE WITHOUT A TRACK keeps the pose it was made in: reading it would leave
	 * the transform as it was passed in. A ROOT THE CLIP LOCKS is read where the clip begins, as it is played.
	 */
	inline FAt At(const UAnimSequence& Clip, double Seconds)
	{
		FAt Found;
		const USkeleton* const Skeleton = Clip.GetSkeleton();
		const IAnimationDataModel* const Tracks = Clip.GetDataModel();
		if (!Skeleton || !Tracks)
		{
			return Found;
		}
		const FReferenceSkeleton& Bones = Skeleton->GetReferenceSkeleton();
		const TArray<FTransform>& Made = Bones.GetRefBonePose();
		TArray<FTransform> There = Made;
		TArray<int32> Parents;
		Parents.Reserve(There.Num());
		for (int32 Bone = 0; Bone < There.Num(); ++Bone)
		{
			const int32 Above = Bones.GetParentIndex(Bone);
			Parents.Add(Above);
			if (Tracks->IsValidBoneTrackName(Bones.GetBoneName(Bone)))
			{
				const double When = Above == INDEX_NONE && Clip.bForceRootLock ? 0.0 : Seconds;
				Clip.GetBoneTransform(There[Bone], FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(When), /*bUseRawData=*/true);
			}
			if (Above == INDEX_NONE)
			{
				Found.Root = There[Bone].GetLocation();
			}
			else if (There.IsValidIndex(Above))
			{
				There[Bone] = There[Bone] * There[Above];
			}
		}
		Found.MiddleAwayCm = ACataclysmEnemyCharacter::BonesMiddleAwayCm(There, Made, Parents);
		Found.SizePercent = ACataclysmEnemyCharacter::BonesSizePercent(There, Made, Parents);
		return Found;
	}

	/** The whole of a clip: where it takes its body furthest, where it draws it smallest, and when. */
	struct FWhole
	{
		float FurthestCm = 0.0f;
		float FurthestAtSeconds = 0.0f;
		float SmallestPercent = 100.0f;
		float SmallestAtSeconds = 0.0f;
	};

	/**
	 * The clip between `FromSeconds` and `ToSeconds`, read at `Steps` equal steps and at both ends. A leap or a shrinking
	 * shorter than one step can pass between two of them.
	 */
	inline FWhole Between(const UAnimSequence& Clip, float FromSeconds, float ToSeconds, int32 Steps = 60)
	{
		FWhole Found;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float Seconds = FMath::Lerp(FromSeconds, ToSeconds, static_cast<float>(Step) / FMath::Max(1, Steps));
			const FAt Now = At(Clip, Seconds);
			if (Step == 0 || Now.MiddleAwayCm > Found.FurthestCm)
			{
				Found.FurthestCm = Now.MiddleAwayCm;
				Found.FurthestAtSeconds = Seconds;
			}
			if (Step == 0 || Now.SizePercent < Found.SmallestPercent)
			{
				Found.SmallestPercent = Now.SizePercent;
				Found.SmallestAtSeconds = Seconds;
			}
		}
		return Found;
	}
}
