// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCreatureAnimInstance.h"
#include "Cataclysm.h"
#include "Character/CataclysmCurveBend.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSyncScope.h"
#include "Animation/AnimTypes.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"

const FName UCataclysmCreatureAnimInstance::SlotName(TEXT("DefaultSlot"));
const FName UCataclysmCreatureAnimInstance::HandBone(TEXT("hand_r"));
const FName UCataclysmCreatureAnimInstance::WeaponBone(TEXT("ik_hand_gun"));
int32 UCataclysmCreatureAnimInstance::AdditiveClipsRefused = 0;

/**
 * THE ROWS OF TENTACLE BONES THAT STAY BEHIND: `back_<row>_<1 to 3>`, the names `tools/models/voidling_rig.py` gives them. A
 * clip says how the tentacles are held; only the game knows how the creature turns, starts and stops. Each of the three
 * bones of a row is a spring of its own, slower the further out it is, and none is damped enough to stop at once: a quick
 * turn leaves them behind and they swing past when it ends. All rows share the three springs.
 */
struct FCataclysmTrailingBones
{
	static constexpr int32 Joints = 3;

	/** How far a turn of a degree a second leaves a bone behind, in degrees, and a push of a cm a second a second. */
	static constexpr float BehindPerTurn = 0.055f;
	static constexpr float BehindPerPush = 0.010f;
	static constexpr float MostDegrees = 32.0f;
	/** Swings a second of the first bone and of the last, and how much each swing keeps. */
	static constexpr float FirstSwings = 2.7f;
	static constexpr float LastSwings = 1.7f;
	static constexpr float Damping = 0.32f;
	/** A creature put elsewhere did not run there. */
	static constexpr float PutElsewhereCm = 200.0f;

	/** On the game thread: how the mesh turned and was pushed since the last frame, as the mesh itself sees it. */
	void Watch(const FTransform& Now, float Seconds)
	{
		if (Seconds <= UE_SMALL_NUMBER)
		{
			return;
		}
		const FVector Moved = Now.GetLocation() - Last.GetLocation();
		const FVector Velocity = Now.InverseTransformVectorNoScale(Moved / Seconds);
		if (!bWatching || Moved.Size() > PutElsewhereCm)
		{
			TurnRate = 0.0f;
			Push = 0.0f;
			LastForward = bWatching ? 0.0f : Velocity.Y;
			bWatching = true;
		}
		else
		{
			TurnRate = FMath::FindDeltaAngleDegrees(Last.Rotator().Yaw, Now.Rotator().Yaw) / Seconds;
			Push = (Velocity.Y - LastForward) / Seconds;
			LastForward = Velocity.Y;
		}
		Last = Now;
	}

	void Step(float Seconds)
	{
		const FVector2f Wanted(FMath::Clamp(-TurnRate * BehindPerTurn, -MostDegrees, MostDegrees),
							   FMath::Clamp(Push * BehindPerPush, -MostDegrees, MostDegrees));
		// IN SHORT STEPS, or a slow frame would throw the springs about.
		for (float Left = FMath::Min(Seconds, 0.1f); Left > UE_SMALL_NUMBER; Left -= 1.0f / 120.0f)
		{
			const float Step = FMath::Min(Left, 1.0f / 120.0f);
			for (int32 Joint = 0; Joint < Joints; ++Joint)
			{
				const float Swings = FMath::Lerp(FirstSwings, LastSwings, Joint / float(Joints - 1)) * UE_TWO_PI;
				Speed[Joint] += (Swings * Swings * (Wanted - Behind[Joint]) - 2.0f * Damping * Swings * Speed[Joint]) * Step;
				Behind[Joint] += Speed[Joint] * Step;
			}
		}
	}

	/** Turns the rows in `Pose`, whose bones hold their own turns within the bone above. */
	void Turn(FCompactPose& Pose)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		if (Bones.GetSerialNumber() != FoundIn)
		{
			FoundIn = Bones.GetSerialNumber();
			Rows.Reset();
			for (int32 Row = 1;; ++Row)
			{
				TStaticArray<FCompactPoseBoneIndex, Joints> Found(InPlace, FCompactPoseBoneIndex(INDEX_NONE));
				for (int32 Joint = 0; Joint < Joints; ++Joint)
				{
					const FName Name(*FString::Printf(TEXT("back_%d_%d"), Row, Joint + 1));
					const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
					Found[Joint] = Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
													   : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
				}
				if (Found[0] == INDEX_NONE)
				{
					break;
				}
				Rows.Add(Found);
			}
		}
		if (Rows.IsEmpty())
		{
			return;
		}
		FQuat Above = FQuat::Identity;
		for (FCompactPoseBoneIndex Bone = Pose.GetParentBoneIndex(Rows[0][0]); Bone != INDEX_NONE;
			 Bone = Pose.GetParentBoneIndex(Bone))
		{
			Above = Pose[Bone].GetRotation() * Above;
		}
		for (const TStaticArray<FCompactPoseBoneIndex, Joints>& Row : Rows)
		{
			FQuat Over = Above;
			for (int32 Joint = 0; Joint < Joints && Row[Joint] != INDEX_NONE; ++Joint)
			{
				// THE MESH'S FRONT IS +Y, so a turn about +X leans what stands up to the back.
				const FQuat More = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Behind[Joint].X))
					* FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Behind[Joint].Y));
				const FQuat Whole = (More * Over * Pose[Row[Joint]].GetRotation()).GetNormalized();
				Pose[Row[Joint]].SetRotation((Over.Inverse() * Whole).GetNormalized());
				Over = Whole;
			}
		}
	}

private:
	FTransform Last;
	bool bWatching = false;
	float LastForward = 0.0f;
	float TurnRate = 0.0f;
	float Push = 0.0f;
	TStaticArray<FVector2f, Joints> Behind{InPlace, FVector2f::ZeroVector};
	TStaticArray<FVector2f, Joints> Speed{InPlace, FVector2f::ZeroVector};
	uint16 FoundIn = 0;
	TArray<TStaticArray<FCompactPoseBoneIndex, Joints>> Rows;
};

/**
 * The worker-thread half. It does what an animation graph of "sequence player -> Slot -> output" would, with no graph:
 * `UpdateAnimationNode` keeps the slot registered and its weight current and ticks the loop; `Evaluate` evaluates the
 * loop and, while a montage plays in the slot, passes it to `SlotEvaluatePose` as the source pose.
 */
struct FCataclysmCreatureAnimInstanceProxy : public FAnimInstanceProxy
{
	explicit FCataclysmCreatureAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

		// THE GAME THREAD'S REQUEST, copied before the worker thread reads it. A new request restarts the loop's time.
		const UCataclysmCreatureAnimInstance* Instance = CastChecked<UCataclysmCreatureAnimInstance>(InAnimInstance);
		Loop = Instance->LoopClip;
		LoopRate = Instance->LoopRate;
		bLoopLooping = Instance->bLoopLooping;
		if (Held != Instance->HeldClip)
		{
			Held = Instance->HeldClip;
			HeldTime = 0.0f;
			HeldShare = 0.0f;
		}
		Jolt = Instance->JoltClip;
		bJoltStops = Instance->bJoltStops;
		if (Instance->JoltRequests != JoltRequestsSeen)
		{
			JoltRequestsSeen = Instance->JoltRequests;
			JoltFromBone = Instance->JoltFromBone;
			JoltTime = 0.0f;
			JoltShare = 1.0f;
			JoltBonesOf = INDEX_NONE;
		}
		bHeld = Instance->bHeld;
		HeldBlendSeconds = Instance->HeldBlendSeconds;
		bBonesLeaveTheirPlaces = Instance->bBonesLeaveTheirPlaces;
		bHandKeepsItsWeapon = Instance->bHandKeepsItsWeapon;
		if (Instance->LoopRequests != LoopRequestsSeen)
		{
			LoopRequestsSeen = Instance->LoopRequests;
			LoopTime = Instance->LoopStartSeconds;
			DeltaTimeRecord = FDeltaTimeRecord();
			MarkerTickRecord.Reset();
			BlendFrom = LastLoopPose;
			BlendLeft = BlendFrom.IsEmpty() ? 0.0f : Instance->LoopBlendSeconds;
		}
		BlendSeconds = Instance->LoopBlendSeconds;
		bTentaclesTrail = Instance->bTentaclesTrail;
		if (bTentaclesTrail && InAnimInstance->GetSkelMeshComponent())
		{
			Tentacles.Watch(InAnimInstance->GetSkelMeshComponent()->GetComponentTransform(), DeltaSeconds);
		}
		if ((Instance->bBendsIntoCurves || Bend.IsSeen()) && InAnimInstance->GetSkelMeshComponent())
		{
			Bend.Watch(InAnimInstance->GetSkelMeshComponent()->GetComponentRotation().Yaw, DeltaSeconds, Instance->bBendsIntoCurves);
		}
	}

	virtual void UpdateAnimationNode(const FAnimationUpdateContext& InContext) override
	{
		// THE SLOT, AS `FAnimNode_Slot` KEEPS IT: registered again whenever the instance's slot counter moves, and its
		// weight read and stored each update, which is what lets a montage played into it blend in and out.
		if (!SlotRegistration.IsSynchronized_Counter(GetSlotNodeInitializationCounter()))
		{
			SlotRegistration.SynchronizeWith(GetSlotNodeInitializationCounter());
			RegisterSlotNodeWithAnimInstance(UCataclysmCreatureAnimInstance::SlotName);
		}
		GetSlotWeight(UCataclysmCreatureAnimInstance::SlotName, SlotNodeWeight, SourceWeight, TotalNodeWeight);
		UpdateSlotNodeWeight(UCataclysmCreatureAnimInstance::SlotName, SlotNodeWeight, InContext.GetFinalBlendWeight());

		BlendLeft = FMath::Max(0.0f, BlendLeft - InContext.GetDeltaTime());
		if (bTentaclesTrail)
		{
			Tentacles.Step(InContext.GetDeltaTime());
		}

		if (Jolt && JoltShare > 0.0f)
		{
			const float Step = InContext.GetDeltaTime();
			JoltTime += Step;
			JoltShare = JoltTime >= Jolt->GetPlayLength() ? 0.0f
				: bJoltStops ? FMath::Max(0.0f, JoltShare - Step / UCataclysmCreatureAnimInstance::JoltStopsInSeconds) : JoltShare;
		}

		// THE CLIP HELD OVER ALL, on a clock of its own. It carries no notifies, so it needs no tick record.
		if (Held)
		{
			const float Step = InContext.GetDeltaTime();
			HeldShare = FMath::Clamp(HeldShare + (bHeld ? Step : -Step) / FMath::Max(HeldBlendSeconds, UE_KINDA_SMALL_NUMBER),
									 0.0f, 1.0f);
			HeldTime = HeldShare > 0.0f ? FMath::Fmod(HeldTime + Step, FMath::Max(Held->GetPlayLength(), UE_KINDA_SMALL_NUMBER))
										: 0.0f;
		}

		// THE LOOP, TICKED AS THE ENGINE'S SINGLE-NODE PLAYER TICKS A SEQUENCE: through a tick record, which advances
		// its time, wraps or holds it, and fires its notifies.
		if (Loop)
		{
			UE::Anim::FAnimSyncGroupScope& SyncScope = InContext.GetMessageChecked<UE::Anim::FAnimSyncGroupScope>();
			FAnimTickRecord TickRecord(Loop, bLoopLooping, LoopRate, /*bInIsEvaluator=*/false, /*InFinalBlendWeight=*/1.0f,
									   /*inout*/ LoopTime, MarkerTickRecord);
			TickRecord.DeltaTimeRecord = &DeltaTimeRecord;
			SyncScope.AddTickRecord(TickRecord);
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		MixWhatPlays(Output);
		LayJoltOver(Output);
		if (bTentaclesTrail)
		{
			Tentacles.Turn(Output.Pose);
		}
		if (Bend.IsSeen())
		{
			BendIntoTheCurve(Output.Pose);
		}
		if (bHandKeepsItsWeapon)
		{
			// LAST OF ALL, when nothing moves the hand any more.
			PutTheWeaponIntoTheHand(Output);
		}
		return true;
	}

	void MixWhatPlays(FPoseContext& Output)
	{
		// NO MONTAGE IN THE SLOT: the loop alone, as the slot node passes its source through.
		if (SlotNodeWeight <= ZERO_ANIMWEIGHT_THRESH)
		{
			EvaluateLoop(Output);
			LayHeldOver(Output);
			return;
		}

		FPoseContext SourceContext(Output);
		if (SourceWeight > ZERO_ANIMWEIGHT_THRESH)
		{
			EvaluateLoop(SourceContext);
		}
		else
		{
			SourceContext.ResetToRefPose();
		}
		const FAnimationPoseData SourcePoseData(SourceContext);
		FAnimationPoseData OutputPoseData(Output);
		SlotEvaluatePose(UCataclysmCreatureAnimInstance::SlotName, SourcePoseData, SourceWeight, OutputPoseData,
						 SlotNodeWeight, TotalNodeWeight);
		LayHeldOver(Output);
	}

	virtual void PostUpdate(UAnimInstance* InAnimInstance) const override
	{
		FAnimInstanceProxy::PostUpdate(InAnimInstance);
		CastChecked<UCataclysmCreatureAnimInstance>(InAnimInstance)->LoopTimeSeconds = LoopTime;
		CastChecked<UCataclysmCreatureAnimInstance>(InAnimInstance)->HeldShareNow = HeldShare;
	}

private:
	/** Turns the bones of `FCataclysmCurveBend` to the side it runs to, and leans all of it over the floor. */
	void BendIntoTheCurve(FCompactPose& Pose)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		if (BendBonesOf != Bones.GetSerialNumber())
		{
			BendBonesOf = Bones.GetSerialNumber();
			for (int32 Part = 0; Part < FCataclysmCurveBend::Count; ++Part)
			{
				const int32 Index = Bones.GetPoseBoneIndexForBoneName(FName(FCataclysmCurveBend::Parts[Part].Bone));
				BendBones[Part] = Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
													  : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
			}
		}
		for (int32 Part = 0; Part < FCataclysmCurveBend::Count; ++Part)
		{
			const FCompactPoseBoneIndex Bone = BendBones[Part];
			if (Bone == INDEX_NONE)
			{
				continue;
			}
			FQuat Above = FQuat::Identity;
			for (FCompactPoseBoneIndex Over = Pose.GetParentBoneIndex(Bone); Over != INDEX_NONE; Over = Pose.GetParentBoneIndex(Over))
			{
				Above = Pose[Over].GetRotation() * Above;
			}
			// ROUND WHAT STANDS UPRIGHT IN THE MESH, whose front is +Y: above nought is to its right, as the game's yaw.
			const FQuat More(FVector::ZAxisVector, FMath::DegreesToRadians(Bend.Degrees(Part)));
			Pose[Bone].SetRotation((Above.Inverse() * More * Above * Pose[Bone].GetRotation()).GetNormalized());
		}
		// THE LEAN IS ROUND THE LINE ALONG THE FLOOR UNDER IT, so the paws stay down. Its right is the mesh's -X.
		const FCompactPoseBoneIndex Root(0);
		Pose[Root] = Pose[Root] * FTransform(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(-Bend.LeanDegrees())));
	}

	/** Blends the held clip over what the loop and the slot made. */
	void LayHeldOver(FPoseContext& Output) const
	{
		if (!Held || HeldShare <= 0.0f)
		{
			return;
		}
		FPoseContext Over(Output);
		FAnimationPoseData OverData(Over);
		Held->GetAnimationPose(OverData, FAnimExtractContext(static_cast<double>(HeldTime), /*bInExtractRootMotion=*/false,
															 FDeltaTimeRecord(), /*bInLooping=*/true));
		const float Share = FMath::SmoothStep(0.0f, 1.0f, HeldShare);
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			Output.Pose[Bone].BlendWith(Over.Pose[Bone], Share);
		}
	}

	/** See `JoltOver`: each bone is turned on by as much as the clip has turned it since its first moment. */
	void LayJoltOver(FPoseContext& Output)
	{
		if (!Jolt || JoltShare <= 0.0f)
		{
			return;
		}
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		if (JoltBonesOf != Bones.GetSerialNumber())
		{
			// A BONE STANDS AFTER THE ONE IT HANGS FROM, so one pass finds all that hang from the first.
			JoltBonesOf = Bones.GetSerialNumber();
			JoltBones.Reset();
			TSet<int32> Below;
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				const FCompactPoseBoneIndex Above = Bones.GetParentBoneIndex(Bone);
				if ((Above.IsValid() && Below.Contains(Above.GetInt()))
					|| Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(Bone).GetInt()) == JoltFromBone)
				{
					Below.Add(Bone.GetInt());
					JoltBones.Add(Bone);
				}
			}
		}
		const auto At = [this](FPoseContext& Into, float Seconds)
		{
			FAnimationPoseData Data(Into);
			Jolt->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Seconds)));
		};
		FPoseContext First(Output);
		FPoseContext Then(Output);
		At(First, 0.0f);
		At(Then, JoltTime);
		for (const FCompactPoseBoneIndex Bone : JoltBones)
		{
			const FQuat Turns = Then.Pose[Bone].GetRotation() * First.Pose[Bone].GetRotation().Inverse();
			Output.Pose[Bone].SetRotation((FQuat::Slerp(FQuat::Identity, Turns, JoltShare) * Output.Pose[Bone].GetRotation()).GetNormalized());
		}
	}

	/** Where a bone is in the space of the mesh. */
	template <typename PoseOfBone>
	static FTransform InTheMesh(const FBoneContainer& Bones, FCompactPoseBoneIndex Bone, const PoseOfBone& Pose)
	{
		FTransform There = Pose(Bone);
		for (FCompactPoseBoneIndex Above = Bones.GetParentBoneIndex(Bone); Above.IsValid(); Above = Bones.GetParentBoneIndex(Above))
		{
			There *= Pose(Above);
		}
		return There;
	}

	/** See `LetTheHandKeepItsWeapon`. What the clips moved the weapon's bone by, from its place at rest, it is moved by in the hand. */
	void PutTheWeaponIntoTheHand(FPoseContext& Output)
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		if (BonesSeen != Bones.GetSerialNumber())
		{
			// THE ENGINE MAKES ITS LIST OF BONES ANEW, as at a change of detail, and a mesh may do without either of the two.
			BonesSeen = Bones.GetSerialNumber();
			const auto Named = [&Bones](FName Name)
			{
				const int32 InMesh = Bones.GetPoseBoneIndexForBoneName(Name);
				return InMesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(InMesh));
			};
			Hand = Named(UCataclysmCreatureAnimInstance::HandBone);
			Weapon = Named(UCataclysmCreatureAnimInstance::WeaponBone);
			if (Hand.IsValid() && Weapon.IsValid())
			{
				const auto AtRest = [&Bones](FCompactPoseBoneIndex Bone) -> const FTransform& { return Bones.GetRefPoseTransform(Bone); };
				WeaponAtRest = InTheMesh(Bones, Weapon, AtRest);
				HeldAtRest = WeaponAtRest.GetRelativeTransform(InTheMesh(Bones, Hand, AtRest));
			}
		}
		if (!Hand.IsValid() || !Weapon.IsValid())
		{
			return;
		}
		const auto Now = [&Output](FCompactPoseBoneIndex Bone) -> const FTransform& { return Output.Pose[Bone]; };
		FTransform There = InTheMesh(Bones, Weapon, Now).GetRelativeTransform(WeaponAtRest) * HeldAtRest * InTheMesh(Bones, Hand, Now);
		const FCompactPoseBoneIndex Above = Bones.GetParentBoneIndex(Weapon);
		There = Above.IsValid() ? There.GetRelativeTransform(InTheMesh(Bones, Above, Now)) : There;
		There.NormalizeRotation();
		Output.Pose[Weapon] = There;
	}

	/**
	 * Puts each bone where the clip has it, whatever the skeleton is set to take out of a clip. FROM THE PACKED CLIP, the only one that a
	 * packaged game holds: the bone container's switch against retargeting is for debugging, asks for the unpacked clip, and stopped the
	 * packaged game (2026-12-24). A bone that is set to take its place from the clip has it already, and so has the root.
	 */
	static void TakeThePlacesOutOf(const UAnimSequence& Clip, const FAnimExtractContext& Extraction, FCompactPose& Pose)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const USkeleton* const Skeleton = Clip.GetSkeleton();
		if (!Skeleton || Skeleton != Bones.GetSkeletonAsset())
		{
			return;
		}
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			const FSkeletonPoseBoneIndex InSkeleton = Bones.GetSkeletonPoseIndexFromCompactPoseIndex(Bone);
			if (InSkeleton.GetInt() >= Skeleton->GetReferenceSkeleton().GetRawBoneNum()
				|| Skeleton->GetBoneTranslationRetargetingMode(InSkeleton.GetInt()) == EBoneTranslationRetargetingMode::Animation)
			{
				continue;
			}
			// A BONE THE CLIP DOES NOT HOLD is left as it is.
			FTransform InClip = Pose[Bone];
			Clip.GetBoneTransform(InClip, InSkeleton, Extraction, /*bUseRawData=*/false);
			Pose[Bone].SetTranslation(InClip.GetTranslation());
		}
	}

	/** The loop's pose; the reference pose with none, as a creature with no clip stands. Never additive (refused). */
	void EvaluateLoop(FPoseContext& Output)
	{
		if (!Loop)
		{
			Output.ResetToRefPose();
			return;
		}
		FAnimationPoseData PoseData(Output);
		const FAnimExtractContext Extraction(static_cast<double>(LoopTime), Loop->bEnableRootMotion, DeltaTimeRecord,
											 bLoopLooping);
		Loop->GetAnimationPose(PoseData, Extraction);
		if (bBonesLeaveTheirPlaces)
		{
			TakeThePlacesOutOf(*Loop, Extraction, Output.Pose);
		}
		if (BlendSeconds <= 0.0f)
		{
			return;
		}
		// THE POSE BEFORE THE NEW LOOP BEGAN fades out of it. A mesh that changed how many bones it needs cuts instead.
		const int32 Count = Output.Pose.GetNumBones();
		if (BlendLeft > 0.0f && BlendFrom.Num() == Count)
		{
			const float Share = FMath::SmoothStep(0.0f, 1.0f, BlendLeft / BlendSeconds);
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				Output.Pose[Bone].BlendWith(BlendFrom[Bone.GetInt()], Share);
			}
		}
		LastLoopPose.SetNumUninitialized(Count);
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			LastLoopPose[Bone.GetInt()] = Output.Pose[Bone];
		}
	}

	UAnimSequence* Loop = nullptr;
	float LoopRate = 1.0f;
	bool bLoopLooping = true;
	bool bBonesLeaveTheirPlaces = false;
	bool bHandKeepsItsWeapon = false;
	int32 BonesSeen = INDEX_NONE;
	FCompactPoseBoneIndex Hand = FCompactPoseBoneIndex(INDEX_NONE);
	FCompactPoseBoneIndex Weapon = FCompactPoseBoneIndex(INDEX_NONE);
	FTransform WeaponAtRest = FTransform::Identity;
	FTransform HeldAtRest = FTransform::Identity;
	int32 LoopRequestsSeen = 0;
	float LoopTime = 0.0f;
	FDeltaTimeRecord DeltaTimeRecord;
	FMarkerTickRecord MarkerTickRecord;

	/** The loop's pose as last drawn, kept only for a creature whose loops blend, and the one a new loop fades out of. */
	TArray<FTransform> LastLoopPose;
	TArray<FTransform> BlendFrom;
	float BlendSeconds = 0.0f;
	float BlendLeft = 0.0f;

	bool bTentaclesTrail = false;
	FCataclysmTrailingBones Tentacles;
	FCataclysmCurveBend Bend;
	int32 BendBonesOf = INDEX_NONE;
	TStaticArray<FCompactPoseBoneIndex, FCataclysmCurveBend::Count> BendBones{InPlace, FCompactPoseBoneIndex(INDEX_NONE)};

	UAnimSequence* Held = nullptr;
	bool bHeld = false;
	float HeldBlendSeconds = 0.0f;
	float HeldTime = 0.0f;
	float HeldShare = 0.0f;

	UAnimSequence* Jolt = nullptr;
	FName JoltFromBone;
	bool bJoltStops = false;
	int32 JoltRequestsSeen = 0;
	float JoltTime = 0.0f;
	float JoltShare = 0.0f;
	int32 JoltBonesOf = INDEX_NONE;
	TArray<FCompactPoseBoneIndex> JoltBones;

	FGraphTraversalCounter SlotRegistration;
	float SlotNodeWeight = 0.0f;
	float SourceWeight = 1.0f;
	float TotalNodeWeight = 0.0f;
};

FAnimInstanceProxy* UCataclysmCreatureAnimInstance::CreateAnimInstanceProxy()
{
	return new FCataclysmCreatureAnimInstanceProxy(this);
}

void UCataclysmCreatureAnimInstance::LetTheHandKeepItsWeapon(USkeletalMeshComponent* Mesh)
{
	if (UCataclysmCreatureAnimInstance* const Instance = On(Mesh))
	{
		Instance->bHandKeepsItsWeapon = true;
	}
}

void UCataclysmCreatureAnimInstance::LetBonesLeaveTheirPlaces(USkeletalMeshComponent* Mesh)
{
	if (UCataclysmCreatureAnimInstance* const Instance = On(Mesh))
	{
		Instance->bBonesLeaveTheirPlaces = true;
	}
}

void UCataclysmCreatureAnimInstance::ShowTheFirstMoment(USkeletalMeshComponent* Mesh)
{
	if (On(Mesh))
	{
		Mesh->TickAnimation(0.0f, /*bNeedsValidRootMotion=*/false);
		Mesh->RefreshBoneTransforms();
	}
}

UCataclysmCreatureAnimInstance* UCataclysmCreatureAnimInstance::UseOn(USkeletalMeshComponent* Mesh)
{
	if (!Mesh || !Mesh->GetSkeletalMeshAsset())
	{
		return nullptr;
	}
	if (UCataclysmCreatureAnimInstance* Already = On(Mesh))
	{
		return Already;
	}
	Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Mesh->SetAnimInstanceClass(StaticClass());
	return On(Mesh);
}

UCataclysmCreatureAnimInstance* UCataclysmCreatureAnimInstance::On(const USkeletalMeshComponent* Mesh)
{
	return Mesh && Mesh->GetAnimationMode() == EAnimationMode::AnimationBlueprint
		? Cast<UCataclysmCreatureAnimInstance>(Mesh->GetAnimInstance())
		: nullptr;
}

bool UCataclysmCreatureAnimInstance::RefuseAdditiveOnSingleNode(const USkeletalMeshComponent* Mesh,
																const UAnimSequenceBase* Clip)
{
	if (!Clip || !Clip->IsValidAdditive())
	{
		return false;
	}
	++AdditiveClipsRefused;

	// ONCE PER CLIP NAME, so a creature flinching all fight long logs one line and not hundreds.
	static TSet<FName> Said;
	bool bAlready = false;
	Said.Add(Clip->GetFName(), &bAlready);
	if (!bAlready)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("%s is an additive clip and %s plays in single-node mode, which would show it on the reference pose; "
					"it is not played. Put the mesh on UCataclysmCreatureAnimInstance to play it over a pose."),
			   *Clip->GetName(), Mesh && Mesh->GetOwner() ? *Mesh->GetOwner()->GetName() : TEXT("a mesh"));
	}
	return true;
}

bool UCataclysmCreatureAnimInstance::PlayLoop(USkeletalMeshComponent* Mesh, UAnimSequence* Clip, bool bLooping,
											  float PlayRate, float StartSeconds)
{
	if (!Mesh || !Clip)
	{
		return false;
	}
	if (Clip->IsValidAdditive())
	{
		RefuseAdditiveOnSingleNode(Mesh, Clip); // Counted and logged on either path: a loop needs a pose of its own.
		return false;
	}
	if (UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		Instance->LoopClip = Clip;
		Instance->LoopRate = PlayRate;
		Instance->bLoopLooping = bLooping;
		Instance->LoopStartSeconds = StartSeconds;
		++Instance->LoopRequests;
		return true;
	}

	// THE ONE SINGLE-NODE CALL FOR LOOPS. `tools/tests/test_creature_clips_go_through_one_helper.py` holds it here.
	Mesh->PlayAnimation(Clip, bLooping);
	Mesh->SetPlayRate(PlayRate);
	if (StartSeconds > 0.0f)
	{
		Mesh->SetPosition(StartSeconds, /*bFireNotifies=*/false);
	}
	return true;
}

float UCataclysmCreatureAnimInstance::PlayOneShot(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Clip, float PlayRate,
												  float BlendInSeconds, float BlendOutSeconds, float StartSeconds,
												  bool bThenItsBeginning)
{
	if (!Mesh || !Clip || PlayRate <= 0.0f)
	{
		return 0.0f;
	}
	const float Length = Clip->GetPlayLength();
	if (Length <= 0.0f)
	{
		return 0.0f;
	}

	if (UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		// INTO THE SLOT, as the Brute plays its swings and flinches. A montage that cannot be made plays nothing. BEGUN IN ITS
		// MIDDLE, the clip stands twice in the montage, and it blends out as the second reaches where the first was begun.
		const bool bFromItsMiddle = StartSeconds > 0.0f && StartSeconds < Length;
		const UAnimMontage* Montage = Instance->PlaySlotAnimationAsDynamicMontage(
			Clip, SlotName, BlendInSeconds, BlendOutSeconds, PlayRate, /*LoopCount=*/bFromItsMiddle && bThenItsBeginning ? 2 : 1,
			/*BlendOutTriggerTime=*/bFromItsMiddle && bThenItsBeginning ? (Length - StartSeconds) / PlayRate : -1.0f,
			/*InTimeToStartMontageAt=*/bFromItsMiddle ? StartSeconds : 0.0f);
		return Montage ? Length / PlayRate : 0.0f;
	}

	if (RefuseAdditiveOnSingleNode(Mesh, Clip))
	{
		return 0.0f;
	}

	// THE ONE SINGLE-NODE CALL FOR ONE-SHOTS. It plays once and holds its last frame, as it always has.
	Mesh->PlayAnimation(Clip, /*bLooping=*/false);
	Mesh->SetPlayRate(PlayRate);
	if (StartSeconds > 0.0f && StartSeconds < Length)
	{
		Mesh->SetPosition(StartSeconds, /*bFireNotifies=*/false);
	}
	return Length / PlayRate;
}

void UCataclysmCreatureAnimInstance::StopOneShots(USkeletalMeshComponent* Mesh, float BlendOutSeconds)
{
	if (UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		Instance->StopSlotAnimation(BlendOutSeconds, SlotName);
	}
}

bool UCataclysmCreatureAnimInstance::HoldOver(USkeletalMeshComponent* Mesh, UAnimSequence* Clip, float BlendSeconds)
{
	UCataclysmCreatureAnimInstance* Instance = On(Mesh);
	if (!Instance || !Clip || Clip->IsValidAdditive())
	{
		return false;
	}
	Instance->HeldClip = Clip;
	Instance->HeldBlendSeconds = BlendSeconds;
	Instance->bHeld = true;
	return true;
}

void UCataclysmCreatureAnimInstance::LetGo(USkeletalMeshComponent* Mesh, float BlendSeconds)
{
	if (UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		Instance->HeldBlendSeconds = BlendSeconds;
		Instance->bHeld = false;
	}
}

float UCataclysmCreatureAnimInstance::JoltOver(USkeletalMeshComponent* Mesh, UAnimSequence* Clip, FName FromBone)
{
	UCataclysmCreatureAnimInstance* Instance = On(Mesh);
	if (!Instance || !Clip || Clip->IsValidAdditive())
	{
		return 0.0f;
	}
	Instance->JoltClip = Clip;
	Instance->JoltFromBone = FromBone;
	Instance->bJoltStops = false;
	++Instance->JoltRequests;
	return Clip->GetPlayLength();
}

void UCataclysmCreatureAnimInstance::StopJolt(USkeletalMeshComponent* Mesh)
{
	if (UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		Instance->bJoltStops = true;
	}
}

bool UCataclysmCreatureAnimInstance::PlaysAOneShot(const USkeletalMeshComponent* Mesh)
{
	const UCataclysmCreatureAnimInstance* Instance = On(Mesh);
	return Instance && Instance->IsAnyMontagePlaying();
}

void UCataclysmCreatureAnimInstance::SetLoopPlayRate(USkeletalMeshComponent* Mesh, float PlayRate)
{
	if (UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		Instance->LoopRate = PlayRate;
		return;
	}
	if (Mesh)
	{
		Mesh->SetPlayRate(PlayRate);
	}
}

float UCataclysmCreatureAnimInstance::LoopPlayRate(const USkeletalMeshComponent* Mesh)
{
	if (const UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		return Instance->LoopRate;
	}
	return Mesh && Mesh->GetSingleNodeInstance() ? Mesh->GetPlayRate() : 0.0f;
}

float UCataclysmCreatureAnimInstance::OneShotPlayRate(const USkeletalMeshComponent* Mesh)
{
	if (const UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		const UAnimMontage* Playing = Instance->GetCurrentActiveMontage();
		return Playing ? Instance->Montage_GetPlayRate(Playing) : 0.0f;
	}
	return Mesh && Mesh->GetSingleNodeInstance() ? Mesh->GetPlayRate() : 0.0f;
}

float UCataclysmCreatureAnimInstance::LoopPosition(const USkeletalMeshComponent* Mesh)
{
	if (const UCataclysmCreatureAnimInstance* Instance = On(Mesh))
	{
		return Instance->LoopTimeSeconds;
	}
	return Mesh && Mesh->GetSingleNodeInstance() ? Mesh->GetPosition() : 0.0f;
}
