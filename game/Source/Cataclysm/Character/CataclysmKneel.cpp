// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmKneel.h"

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "Misc/PackageName.h"

TArray<FString> FCataclysmKneel::PathsFor(const FString& BodyName)
{
	const FString Name = TEXT("Kneel_") + BodyName;
	return {FString::Printf(TEXT("/Game/EnemyMovementsFromPacks/%s.%s"), *Name, *Name),
			FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Skills/%s.%s"), *Name, *Name)};
}

UAnimSequence* FCataclysmKneel::ClipFor(const USkeletalMesh* Body)
{
	if (!Body)
	{
		return nullptr;
	}
	// A BODY WITHOUT A CLIP IS LOOKED FOR ONCE, and a clip that is in memory is found without a look at the disk.
	static TSet<FName> WithoutOne;
	if (WithoutOne.Contains(Body->GetFName()))
	{
		return nullptr;
	}
	for (const FString& Path : PathsFor(Body->GetName()))
	{
		if (UAnimSequence* Known = FindObject<UAnimSequence>(nullptr, *Path))
		{
			return Known;
		}
		if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)))
		{
			if (UAnimSequence* Loaded = LoadObject<UAnimSequence>(nullptr, *Path))
			{
				return Loaded;
			}
		}
	}
	WithoutOne.Add(Body->GetFName());
	return nullptr;
}

bool FCataclysmKneel::Kneels(const ACharacter* Enemy)
{
	return Enemy && UCataclysmSkillEffects::IsStunned(Enemy) && !UCataclysmSkillEffects::IsKnockedDown(Enemy)
		&& !UCataclysmSkillEffects::IsDead(Enemy);
}

void FCataclysmKneel::Watch(ACharacter* Enemy)
{
	UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Enemy);
	if (!AbilitySystem)
	{
		return;
	}
	for (const FGameplayTag& Tag : {UCataclysmSkillEffects::StunnedTag(), UCataclysmSkillEffects::KnockedDownTag()})
	{
		if (Tag.IsValid())
		{
			FOnGameplayEffectTagCountChanged& Changed = AbilitySystem->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved);
			Changed.RemoveAll(Enemy);
			Changed.AddWeakLambda(Enemy, [Enemy](const FGameplayTag, int32) { Refresh(Enemy); });
		}
	}
}

void FCataclysmKneel::Refresh(ACharacter* Enemy)
{
	USkeletalMeshComponent* Mesh = Enemy ? Enemy->GetMesh() : nullptr;
	if (!Mesh || !Mesh->GetSkeletalMeshAsset())
	{
		return;
	}
	const bool bDown = Kneels(Enemy);
	UAnimSequence* Clip = bDown ? ClipFor(Mesh->GetSkeletalMeshAsset()) : nullptr;

	if (UCataclysmCreatureAnimInstance::On(Mesh))
	{
		if (Clip)
		{
			UCataclysmCreatureAnimInstance::HoldOver(Mesh, Clip, DownSeconds);
		}
		else
		{
			UCataclysmCreatureAnimInstance::LetGo(Mesh, UpSeconds);
		}
		return;
	}

	// A BODY WITH AN ANIMATION GRAPH OF ITS OWN, the Brute's and the player's: in the graph's slot. Nothing else is played there while it is stunned, because a
	// stunned enemy neither strikes nor flinches (`FCataclysmFlinchFacts::bCannotAct`).
	UAnimInstance* Graph = Mesh->GetAnimInstance();
	if (!Graph || Mesh->GetAnimationMode() != EAnimationMode::AnimationBlueprint)
	{
		return;
	}
	const FName Slot = UCataclysmCreatureAnimInstance::SlotName;
	if (Clip)
	{
		constexpr int32 LongerThanAnyStun = 1000;
		Graph->PlaySlotAnimationAsDynamicMontage(Clip, Slot, DownSeconds, UpSeconds, /*InPlayRate=*/1.0f, LongerThanAnyStun);
	}
	else if (UAnimMontage* Playing = Graph->GetCurrentActiveMontage())
	{
		// ONLY THE KNEE IS STOPPED, never what else the slot plays.
		const TArray<FSlotAnimationTrack>& Tracks = Playing->SlotAnimTracks;
		const UAnimSequenceBase* Plays = !Tracks.IsEmpty() && !Tracks[0].AnimTrack.AnimSegments.IsEmpty()
			? Tracks[0].AnimTrack.AnimSegments[0].GetAnimReference().Get() : nullptr;
		if (Plays && PathsFor(Mesh->GetSkeletalMeshAsset()->GetName()).Contains(Plays->GetPathName()))
		{
			Graph->Montage_Stop(UpSeconds, Playing);
		}
	}
}
