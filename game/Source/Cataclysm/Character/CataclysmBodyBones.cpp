// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodyBones.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "ReferenceSkeleton.h"

namespace CataclysmBodyBonesFile
{
	/**
	 * Every part's names; `*` is the side. The unusual ones are, in this order: the Imp's; the Sentinel's, the hounds' and the
	 * Splinterer's; the Watcher's and the Angler's; the Gorge's, whose body is a front and a back between four arms. The
	 * Splinterer goes on three pairs of arms, of which the last is its feet and the first its hands; its `upperarm_bl` is raised.
	 * Then the Unburied's, which ends at its waist, and the Walking Grave's: a hill has a low, a middle and a top, and its hands are the two that tear.
	 * The Void Nexus has no legs: its trunk's lowest joint stands for its hips.
	 */
	const TCHAR* const ChestNames[] = {TEXT("spine_03"), TEXT("spine_3"), TEXT("chest"), TEXT("spine_02"), TEXT("front"), TEXT("top")};
	const TCHAR* const WaistNames[] = {TEXT("spine_01"), TEXT("spine_1"), TEXT("waist"), TEXT("mid")};
	const TCHAR* const HipsNames[] = {TEXT("pelvis"), TEXT("back"), TEXT("back_3"), TEXT("guts_1"), TEXT("low"), TEXT("trunk_1")};
	const TCHAR* const NeckNames[] = {TEXT("neck_01"), TEXT("neck"), TEXT("neck_1")};
	const TCHAR* const HeadNames[] = {TEXT("head")};
	const TCHAR* const ThighNames[] = {TEXT("thigh_*"), TEXT("upperarm_*2"), TEXT("upperarm_b*")};
	const TCHAR* const ShinNames[] = {TEXT("calf_*"), TEXT("shin_*"), TEXT("lowerarm_*2"), TEXT("lowerarm_b*")};
	const TCHAR* const FootNames[] = {TEXT("foot_*"), TEXT("hand_*2"), TEXT("hand_b*")};
	const TCHAR* const UpperArmNames[] = {TEXT("upperarm_*"), TEXT("upperarm_*0"), TEXT("upperarm_f*")};
	const TCHAR* const ForearmNames[] = {TEXT("lowerarm_*"), TEXT("forearm_*"), TEXT("lowerarm_*0"), TEXT("lowerarm_f*")};
	const TCHAR* const HandNames[] = {TEXT("hand_*"), TEXT("hand_*0"), TEXT("hand_f*")};

	TArray<TArray<FName>> EveryName()
	{
		TArray<TArray<FName>> Out;
		const auto Add = [&Out](TConstArrayView<const TCHAR*> Names, const TCHAR* Side)
		{
			TArray<FName>& Its = Out.AddDefaulted_GetRef();
			for (const TCHAR* const Name : Names)
			{
				Its.Add(FName(FString(Name).Replace(TEXT("*"), Side)));
			}
		};
		Add(ChestNames, TEXT(""));
		Add(WaistNames, TEXT(""));
		Add(HipsNames, TEXT(""));
		Add(NeckNames, TEXT(""));
		Add(HeadNames, TEXT(""));
		for (const TCHAR* const Side : {TEXT("l"), TEXT("r")})
		{
			Add(ThighNames, Side);
			Add(ShinNames, Side);
			Add(FootNames, Side);
			Add(UpperArmNames, Side);
			Add(ForearmNames, Side);
			Add(HandNames, Side);
		}
		check(Out.Num() == static_cast<int32>(ECataclysmBodyPart::Count));
		Out[static_cast<int32>(ECataclysmBodyPart::LeftHand)].Add(TEXT("arm07_c"));
		Out[static_cast<int32>(ECataclysmBodyPart::RightHand)].Add(TEXT("arm09_c"));
		return Out;
	}
}

const TArray<FName>& FCataclysmBodyBones::NamesOf(ECataclysmBodyPart Part)
{
	static const TArray<TArray<FName>> Every = CataclysmBodyBonesFile::EveryName();
	return Every[static_cast<int32>(Part)];
}

FName FCataclysmBodyBones::Find(const FReferenceSkeleton& Bones, ECataclysmBodyPart Part)
{
	for (const FName& Name : NamesOf(Part))
	{
		if (Bones.FindBoneIndex(Name) != INDEX_NONE)
		{
			return Name;
		}
	}
	return NAME_None;
}

FName FCataclysmBodyBones::Find(const USkeletalMesh* Body, ECataclysmBodyPart Part)
{
	return Body ? Find(Body->GetRefSkeleton(), Part) : NAME_None;
}

FName FCataclysmBodyBones::Find(const USkinnedMeshComponent* Skin, ECataclysmBodyPart Part)
{
	return Skin ? Find(Cast<USkeletalMesh>(Skin->GetSkinnedAsset()), Part) : NAME_None;
}

FCataclysmBodyTrunk FCataclysmBodyTrunk::Between(const FVector (&Shoulders)[2], const FVector (&Hips)[2], const FVector& Ahead)
{
	FCataclysmBodyTrunk Its;
	Its.Shoulders = 0.5 * (Shoulders[0] + Shoulders[1]);
	Its.Hips = 0.5 * (Hips[0] + Hips[1]);
	Its.Along = (Its.Shoulders - Its.Hips).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	Its.LongCm = FVector::Dist(Its.Shoulders, Its.Hips);
	Its.HalfWideCm = 0.5 * FVector::Dist(Shoulders[0], Shoulders[1]);
	Its.bLevel = FMath::Abs(Its.Along | Ahead) > 0.8;
	const FVector Looks = Its.bLevel ? FVector::UpVector : Ahead;
	Its.Front = FVector::VectorPlaneProject(Looks, Its.Along).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	return Its;
}

TOptional<FCataclysmBodyTrunk> FCataclysmBodyTrunk::Of(const AActor& Who)
{
	using EPart = ECataclysmBodyPart;
	const ACharacter* const Character = Cast<ACharacter>(&Who);
	const USkeletalMeshComponent* const Skin = Character ? Character->GetMesh() : nullptr;
	const EPart Parts[] = {EPart::LeftUpperArm, EPart::RightUpperArm, EPart::LeftThigh, EPart::RightThigh};
	FVector At[4];
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FName Bone = FCataclysmBodyBones::Find(Skin, Parts[Index]);
		if (Bone.IsNone())
		{
			return {};
		}
		At[Index] = Skin->GetSocketLocation(Bone);
	}
	return Between({At[0], At[1]}, {At[2], At[3]}, Who.GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector));
}
