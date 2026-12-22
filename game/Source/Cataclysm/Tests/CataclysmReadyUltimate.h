// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "CoreMinimal.h"

/**
 * An Ultimate a character can use now, for the tests of what Nothing Stops It and Thronged do with one (2026-12-22).
 *
 * A SELF BUFF of six seconds in the Ultimate slot, with the mana and the Fervour an Ultimate costs. Neither needs a mesh, a
 * target or a player, so a bare actor can use it too.
 */
namespace CataclysmReadyUltimate
{
	/** The Fervour given: enough for two uses at the slot's 50. */
	inline constexpr float Fervour = 100.0f;

	/** Fill the two pools an Ultimate is paid from. Taking a node or changing gear sets their sizes again. */
	inline void FillPools(UCataclysmAbilitySystemComponent* System)
	{
		using Resource = UCataclysmClassResourceAttributeSet;
		using Vital = UCataclysmVitalAttributeSet;
		System->SetNumericAttributeBase(Resource::GetMaxClassResourceAttribute(), Fervour);
		System->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), Fervour);
		System->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 100000.0f);
		System->SetNumericAttributeBase(Vital::GetManaAttribute(), 100000.0f);
	}

	/**
	 * Give `System` the skill and what it costs. Null when it could not be granted. THE CHARACTER'S OTHER SKILLS GO FIRST:
	 * possession equips a weapon, whose own Ultimate would answer the same key.
	 */
	inline UCataclysmSelfBuffSkill* Give(UCataclysmAbilitySystemComponent* System, AActor* Owner)
	{
		using Resource = UCataclysmClassResourceAttributeSet;
		if (!System || !Owner)
		{
			return nullptr;
		}
		if (!System->GetSet<Resource>())
		{
			System->AddAttributeSetSubobject(NewObject<Resource>(Owner));
		}
		FillPools(System);
		System->ClearAllAbilities();

		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Ultimate, /*Level=*/100, Owner);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSelfBuffSkill* Ultimate = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Ultimate)
		{
			Ultimate->SkillName = TEXT("Test Ultimate");
			Ultimate->Params = UCataclysmSkillShapes::ParseParams(TEXT("Duration=6"));
		}
		return Ultimate;
	}

	/** The seconds left on the Ultimate key's cooldown, or nought. */
	inline float CooldownLeft(const UCataclysmAbilitySystemComponent* System)
	{
		float Longest = 0.0f;
		for (const float Left : System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Ultimate)))))
		{
			Longest = FMath::Max(Longest, Left);
		}
		return Longest;
	}
}

#endif // WITH_AUTOMATION_TESTS
