// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmFreefall.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"

const TCHAR* UCataclysmFreefall::MetresStat = TEXT("melee_attack_moves_to_nearest_metres");

bool UCataclysmFreefall::IsAMeleeAttack(const FGameplayTagContainer& SkillTags)
{
	const FGameplayTag Melee = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
	return Melee.IsValid() && SkillTags.HasTag(Melee);
}

AActor* UCataclysmFreefall::WhereTo(const UCataclysmAbilitySystemComponent* System, const FGameplayTagContainer& SkillTags,
									float ReachCm)
{
	AActor* const Self = System ? System->GetAvatarActor() : nullptr;
	const UWorld* const World = Self ? Self->GetWorld() : nullptr;
	if (!World || World->GetTimeSeconds() < System->FreefallReadyAtSeconds || !IsAMeleeAttack(SkillTags))
	{
		return nullptr;
	}
	const float WithinCm = System->StatForSkill(FName(MetresStat), SkillTags, 0.0f) * 100.0f;
	if (WithinCm <= 0.0f)
	{
		return nullptr;
	}
	const FVector Here = Self->GetActorLocation();
	// NEAREST FIRST, as this search answers. THE REACH IS TO THE BODY'S EDGE, as a swing from the player's own body is.
	const TArray<AActor*> Near = UCataclysmTargeting::FindEnemiesInSphere(World, Self, Here, WithinCm);
	for (const AActor* Enemy : Near)
	{
		if (UCataclysmTargeting::DistanceToTheBodyEdgeCm(FVector::Dist2D(Here, Enemy->GetActorLocation()),
														 UCataclysmTargeting::BodyRadiusOf(Enemy)) <= ReachCm)
		{
			return nullptr;
		}
	}
	for (AActor* Enemy : Near)
	{
		FVector Spot;
		if (UCataclysmMovement::MayBePlacedBesideInSight(Self, Enemy, Spot))
		{
			return Enemy;
		}
	}
	return nullptr;
}

bool UCataclysmFreefall::BasicAttackWouldMove(const UCataclysmAbilitySystemComponent* System, const AActor* Clicked)
{
	const AActor* const Self = System ? System->GetAvatarActor() : nullptr;
	if (!Self || !Clicked)
	{
		return false;
	}
	const FGameplayTagContainer Tags = UCataclysmBasicAttack::BasicAttackTagsOf(System);
	// THE CLICKED ENEMY WITHIN THE SAME DISTANCE FIRST, the cheaper question: until then the click walks toward it.
	return FVector::Dist2D(Self->GetActorLocation(), Clicked->GetActorLocation())
			<= System->StatForSkill(FName(MetresStat), Tags, 0.0f) * 100.0f
		&& WhereTo(System, Tags, UCataclysmBasicAttack::ReachCmOf(System)) != nullptr;
}

void UCataclysmFreefall::NoteMoved(UCataclysmAbilitySystemComponent* System)
{
	if (const UWorld* const World = System ? System->GetWorld() : nullptr)
	{
		System->FreefallReadyAtSeconds = static_cast<float>(World->GetTimeSeconds()) + EverySeconds;
	}
}
