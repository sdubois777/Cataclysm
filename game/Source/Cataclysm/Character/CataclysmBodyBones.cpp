// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodyBones.h"

#include "Components/SkinnedMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

namespace CataclysmBodyBonesFile
{
	/**
	 * Every part's names; `*` is the side. The unusual ones are, in this order: the Imp's; the Sentinel's, the hounds' and the
	 * Splinterer's; the Watcher's and the Angler's; the Gorge's, whose body is a front and a back between four arms. The
	 * Splinterer goes on three pairs of arms, of which the last is its feet and the first its hands; its `upperarm_bl` is raised.
	 */
	const TCHAR* const ChestNames[] = {TEXT("spine_03"), TEXT("spine_3"), TEXT("chest"), TEXT("spine_02"), TEXT("front")};
	const TCHAR* const HipsNames[] = {TEXT("pelvis"), TEXT("back"), TEXT("back_3")};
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
		Add(HipsNames, TEXT(""));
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
		return Out;
	}
}

const TArray<FName>& FCataclysmBodyBones::NamesOf(ECataclysmBodyPart Part)
{
	static const TArray<TArray<FName>> Every = CataclysmBodyBonesFile::EveryName();
	return Every[static_cast<int32>(Part)];
}

FName FCataclysmBodyBones::Find(const USkeletalMesh* Body, ECataclysmBodyPart Part)
{
	if (Body)
	{
		for (const FName& Name : NamesOf(Part))
		{
			if (Body->GetRefSkeleton().FindBoneIndex(Name) != INDEX_NONE)
			{
				return Name;
			}
		}
	}
	return NAME_None;
}

FName FCataclysmBodyBones::Find(const USkinnedMeshComponent* Skin, ECataclysmBodyPart Part)
{
	return Skin ? Find(Cast<USkeletalMesh>(Skin->GetSkinnedAsset()), Part) : NAME_None;
}
