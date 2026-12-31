// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Animation/AnimInstance.h"
#include "Animation/PoseSnapshot.h"
#include "CoreMinimal.h"

#include "CataclysmStillPoseAnimInstance.generated.h"

/**
 * ONE STILL POSE, for the body of a copy of the player's figure (`CataclysmPlayerFigure::CopyOf`): the copy's body is a skeletal
 * mesh like the figure's own, so that its head, hair and clothes follow it and keep their morph targets, and this is what it plays.
 *
 * WHY A SKELETAL MESH AND NO POSEABLE ONE. A follower's morph targets are emptied in every update and laid on again only when its
 * leader is a `USkeletalMeshComponent` (engine 5.9, `SkeletalMeshComponent.cpp`, `USkeletalMeshComponent::UpdateFollowerComponent`,
 * lines 2495 to 2530: `ResetMorphTargetCurves()` first, then both `AppendActiveMorphTargets` inside
 * `if (USkeletalMeshComponent* LeaderSMC = Cast<USkeletalMeshComponent>(...))`). Behind a poseable leader a heavy person would be a
 * middle one, and hair made on a sex's first face would lie on that face.
 *
 * THE POSE is taken from the living body with the engine's `USkeletalMeshComponent::SnapshotPose` (same file, line 5387): each
 * bone against its parent, by the mesh's own bone numbers, the root against the component; a bone the body did not evaluate at its
 * level of detail is given as it rests. What the body's post-process blueprint did (stance, closed hands) is in it, so THE COPY'S
 * OWN POST-PROCESS BLUEPRINT IS SWITCHED OFF, or both would be laid on twice.
 *
 * NO BLUEPRINT AND NO GRAPH: the proxy writes the stored bones itself (`FAnimInstanceProxy::Evaluate`, which
 * `EvaluateAnimation_WithRoot` asks before any graph, `AnimInstanceProxy.cpp` line 1451). It is what the engine's own node does
 * for a pose of the same mesh (`FAnimNode_PoseSnapshot::ApplyPose`, `AnimNode_PoseSnapshot.cpp`, the first branch); that node
 * lies in the module AnimGraphRuntime, which this module does not name, and its eight lines are not worth a module.
 */
UCLASS()
class CATACLYSM_API UCataclysmStillPoseAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** The pose it shows from its next update on. A pose taken from another mesh than its own is not shown: it rests. */
	void Holds(const FPoseSnapshot& Pose);

	/** Whether it was given a pose of its own mesh. */
	bool HoldsAPose() const;

	/**
	 * Makes `Copy` stand as `Of` stands now, and never move in itself again: its animation is this class, its post-process
	 * blueprint is off, the pose is evaluated once, here, and from then on it neither ticks its animation nor updates its
	 * skeleton (`bNoSkeletonUpdate`). It moves only as its actor does. `Copy` must be registered and have the mesh of `Of`.
	 *
	 * @return false, and `Copy` rests, when the two have no mesh in common or the pose could not be taken
	 */
	static bool Stand(USkeletalMeshComponent& Copy, USkeletalMeshComponent& Of);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	friend struct FCataclysmStillPoseProxy;

	/** Each bone against its parent, by the mesh's bone numbers. Empty: it rests. */
	TArray<FTransform> Bones;
	/** Counted up with every pose given, so that the proxy copies it once. */
	uint32 Given = 0;
};
