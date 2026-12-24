// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"

namespace CataclysmTestLooks
{
	/** Whether a name in the table of effects or of movements is a designed skill's row, or a basic attack's own name. */
	inline bool IsADesignedName(const FString& Name)
	{
		// WHAT ANY TRAP OR GADGET SHOWS, AND ANY WIDENED STRIKE, is under these names and no skill's.
		if (Name == FCataclysmSkillVisuals::Device || Name.EndsWith(TEXT("_Device")) || Name.EndsWith(TEXT("_AnyStrike")))
		{
			return true;
		}
		TArray<FString> Parts;
		Name.ParseIntoArray(Parts, TEXT("_"));
		if (Parts.Num() < 3)
		{
			return false;
		}
		if (Parts.Last() != TEXT("Basic"))
		{
			FCataclysmWeaponSkill Skill;
			return UCataclysmTriggeredSkill::FindSkillRowNamed(FName(Name), Parts[0], Skill);
		}
		const FString Weapon = FString::Join(MakeArrayView(Parts).Slice(1, Parts.Num() - 2), TEXT(" "));
		const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
		return UCataclysmWeaponSlotsComponent::BasicAttackCarrying(Bases, Weapon, Parts[0]).LooksName == FName(Name);
	}

	/**
	 * Gives this body the evasion that every blow meets, area damage too. THE TEST ALSO HOLDS `CataclysmTestWorld::FScopedEvasionRoll(0.0f)`, or
	 * six in ten of them are evaded.
	 */
	inline bool MakeItEvade(AActor* Body)
	{
		UCataclysmAbilitySystemComponent* const Its = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Body));
		if (!Its)
		{
			return false;
		}
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 60.0f);
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = 100.0f;
		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.FindOrAdd(FName(UCataclysmDamageCalculation::EvasionAgainstAreaPercentStat)).Modifiers.Add(Row);
		Its->SetStatInputs(MoveTemp(Lines));
		return true;
	}
}

#endif // WITH_AUTOMATION_TESTS
