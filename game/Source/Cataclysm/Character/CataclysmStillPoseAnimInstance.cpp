// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmStillPoseAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

/** The half that evaluates: it writes the stored bones into the pose, and nothing else. */
struct FCataclysmStillPoseProxy : public FAnimInstanceProxy
{
	explicit FCataclysmStillPoseProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
		// THE GAME THREAD'S POSE, copied before anything evaluates, and once for each pose given.
		const UCataclysmStillPoseAnimInstance* const Instance = CastChecked<UCataclysmStillPoseAnimInstance>(InAnimInstance);
		if (Seen != Instance->Given)
		{
			Seen = Instance->Given;
			Bones = Instance->Bones;
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		Output.ResetToRefPose();
		const FBoneContainer& Required = Output.Pose.GetBoneContainer();
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			// BY THE MESH'S OWN BONE NUMBERS, as `SnapshotPose` stored them.
			if (const int32 InTheMesh = Required.MakeMeshPoseIndex(Bone).GetInt(); Bones.IsValidIndex(InTheMesh))
			{
				Output.Pose[Bone] = Bones[InTheMesh];
			}
		}
		// EVALUATED HERE: the engine asks no graph, and this class has none.
		return true;
	}

private:
	TArray<FTransform> Bones;
	uint32 Seen = 0;
};

FAnimInstanceProxy* UCataclysmStillPoseAnimInstance::CreateAnimInstanceProxy()
{
	return new FCataclysmStillPoseProxy(this);
}

void UCataclysmStillPoseAnimInstance::Holds(const FPoseSnapshot& Pose)
{
	const USkeletalMeshComponent* const Mine = GetSkelMeshComponent();
	const USkeletalMesh* const Mesh = Mine ? Mine->GetSkeletalMeshAsset() : nullptr;
	// ONLY A POSE OF THIS MESH: the bones are stored by its numbers, and another mesh counts them otherwise.
	const bool bOfThisMesh = Pose.bIsValid && Mesh && Pose.SkeletalMeshName == Mesh->GetFName() && Pose.LocalTransforms.Num() == Mesh->GetRefSkeleton().GetNum();
	Bones = bOfThisMesh ? Pose.LocalTransforms : TArray<FTransform>();
	++Given;
}

bool UCataclysmStillPoseAnimInstance::HoldsAPose() const
{
	return Bones.Num() > 0;
}

bool UCataclysmStillPoseAnimInstance::Stand(USkeletalMeshComponent& Copy, USkeletalMeshComponent& Of)
{
	if (!Copy.IsRegistered() || !Copy.GetSkeletalMeshAsset() || Copy.GetSkeletalMeshAsset() != Of.GetSkeletalMeshAsset())
	{
		return false;
	}
	// THE STANCE AND THE CLOSED HANDS ARE IN THE POSE ALREADY (`SkeletalMeshComponent.cpp`, `ShouldEvaluatePostProcessInstance`).
	Copy.SetDisablePostProcessBlueprint(true);
	Copy.bNoSkeletonUpdate = false;
	Copy.SetAnimInstanceClass(StaticClass());
	UCataclysmStillPoseAnimInstance* const Still = Cast<UCataclysmStillPoseAnimInstance>(Copy.GetAnimInstance());
	if (!Still)
	{
		return false;
	}
	FPoseSnapshot Pose;
	Of.SnapshotPose(Pose);
	Still->Holds(Pose);
	// THE ENGINE'S OWN TWO CALLS FOR "A POSE NOW" (`USkeletalMeshComponent::InitAnim`, line 1215; a tick of nought seconds
	// is what `ShouldOnlyTickMontages` names as "used when we want to force an update followed by RefreshBoneTransforms"). Without
	// a tick function the evaluation runs here, on this thread, and is over when the second call returns (`RefreshBoneTransforms`,
	// line 2931: `bDoParallelEvaluation` needs `TickFunction`).
	Copy.TickAnimation(0.0f, false);
	Copy.RefreshBoneTransforms();
	// AND NEVER AGAIN: "Skips Ticking and Bone Refresh" (`SkeletalMeshComponent.h`, line 844; `ShouldTickPose` and
	// `ShouldUpdateTransform` both end in `!bNoSkeletonUpdate`). The component still ticks, which is where its level of detail is chosen.
	Copy.bNoSkeletonUpdate = true;
	return Still->HoldsAPose();
}
