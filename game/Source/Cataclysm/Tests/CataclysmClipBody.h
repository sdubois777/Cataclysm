// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimEnums.h"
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
		/** Where the clip itself has the root bone, in the body's own space, whether or not it is played locked. */
		FVector Root = FVector::ZeroVector;
	};

	/** Whether the clip is played with its root held still: it gives its root's movement up as root motion, or locks it. */
	inline bool RootIsHeld(const UAnimSequence& Clip)
	{
		return Clip.bEnableRootMotion || Clip.bForceRootLock;
	}

	/** How high the body a clip is for stands in the pose it was made in, in its own cm: its highest bone over its lowest. */
	inline float StandsHighCm(const UAnimSequence& Clip)
	{
		const USkeleton* const Skeleton = Clip.GetSkeleton();
		if (!Skeleton)
		{
			return 0.0f;
		}
		const FReferenceSkeleton& Bones = Skeleton->GetReferenceSkeleton();
		TArray<int32> Parents;
		Parents.Reserve(Bones.GetNum());
		for (int32 Bone = 0; Bone < Bones.GetNum(); ++Bone)
		{
			Parents.Add(Bones.GetParentIndex(Bone));
		}
		return ACataclysmEnemyCharacter::StandsHighCm(Bones.GetRefBonePose(), Parents);
	}

	/**
	 * The clip `Seconds` in, as it is played. A BONE WITHOUT A TRACK keeps the pose it was made in: reading it would leave
	 * the transform as it was passed in.
	 *
	 * A ROOT THE CLIP HOLDS IS READ WHERE THE GAME DRAWS IT (`RootIsHeld`), which is where `RootMotionRootLock` says: as
	 * the body was made, as the clip begins, or at nought. THREE OF THE FOUR WAYS THE GAME PLAYS A CLIP DRAW IT SO: a
	 * one-shot is a montage in a slot, where the engine takes a root-motion clip's root out unless the instance is set
	 * to `NoRootMotionExtraction`, which nothing here sets (`FAnimInstanceProxy::SlotEvaluatePose`); a loop of
	 * `UCataclysmCreatureAnimInstance` is read with the clip's own `bEnableRootMotion`; a clip on the component alone
	 * likewise. THE FOURTH DOES NOT: a clip that instance holds over the others (`HoldOver`, a kneeling body) is read
	 * with its root as it is. No clip held so gives its root up: of the clips the game plays by name only the
	 * Mannequin's unarmed attacks do (164 of the 3,575 clips in the content are set so, the rest being the Mannequin's
	 * walk and jog inside the player's own blueprint and clips nothing names). Each of those attacks steps forward with
	 * its root, which the owner saw on 2026-09-01 as "it's just a slide forward" while it still moved the capsule
	 * (issue #1126).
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
				Clip.GetBoneTransform(There[Bone], FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(Seconds), /*bUseRawData=*/true);
			}
			if (Above == INDEX_NONE)
			{
				Found.Root = There[Bone].GetLocation();
				if (RootIsHeld(Clip))
				{
					There[Bone] = Made[Bone];
					if (Clip.RootMotionRootLock == ERootMotionRootLock::AnimFirstFrame && Tracks->IsValidBoneTrackName(Bones.GetBoneName(Bone)))
					{
						Clip.GetBoneTransform(There[Bone], FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(0.0), /*bUseRawData=*/true);
					}
					else if (Clip.RootMotionRootLock == ERootMotionRootLock::Zero)
					{
						There[Bone] = FTransform::Identity;
					}
				}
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
		/** The furthest the clip itself takes the root bone from where it has it as it begins, in cm, held or not. */
		float RootGoesCm = 0.0f;
	};

	/**
	 * The clip between `FromSeconds` and `ToSeconds`, read at `Steps` equal steps and at both ends. A leap or a shrinking
	 * shorter than one step can pass between two of them.
	 */
	inline FWhole Between(const UAnimSequence& Clip, float FromSeconds, float ToSeconds, int32 Steps = 60)
	{
		FWhole Found;
		FVector RootBegan = FVector::ZeroVector;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float Seconds = FMath::Lerp(FromSeconds, ToSeconds, static_cast<float>(Step) / FMath::Max(1, Steps));
			const FAt Now = At(Clip, Seconds);
			RootBegan = Step == 0 ? Now.Root : RootBegan;
			Found.RootGoesCm = FMath::Max(Found.RootGoesCm, static_cast<float>(FVector::Dist(Now.Root, RootBegan)));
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
