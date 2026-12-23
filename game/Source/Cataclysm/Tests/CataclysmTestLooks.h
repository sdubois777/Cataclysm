// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillVisuals.h"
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
}

#endif // WITH_AUTOMATION_TESTS
