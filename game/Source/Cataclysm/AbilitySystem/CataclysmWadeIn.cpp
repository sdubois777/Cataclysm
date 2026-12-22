// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWadeIn.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmTargetCandidates.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"

const TCHAR* FCataclysmWadeIn::MetresStat = TEXT("enemies_near_damaged_within_metres");
const TCHAR* FCataclysmWadeIn::WeaponPercentStat = TEXT("enemies_near_damaged_weapon_percent");

namespace CataclysmWadeInParts
{
	/** The enemies whose middle is within `Metres` of `Holder`, nobody in a world without the lists. */
	TArray<ACataclysmCharacterBase*> EnemiesNear(const ACataclysmCharacterBase* Holder, float Metres)
	{
		TArray<ACataclysmCharacterBase*> Near;
		UCataclysmTargetCandidates* Candidates =
			Holder ? UCataclysmTargetCandidates::In(Holder->GetWorld()) : nullptr;
		if (Candidates)
		{
			TArray<float> Distances;
			Candidates->HostileActorsWithinMetres(Holder, Holder->GetActorLocation(), Metres, Distances, Near);
		}
		return Near;
	}
}

float FCataclysmWadeIn::DamageASecond(const UCataclysmAbilitySystemComponent* Holder)
{
	const float Percent =
		Holder ? Holder->StatForSkill(FName(WeaponPercentStat), FGameplayTagContainer(), 0.0f) : 0.0f;
	if (Percent <= 0.0f)
	{
		return 0.0f;
	}
	FGameplayTagContainer Tags;
	const FGameplayTag OverTime = UCataclysmDamageCalculation::DamageOverTimeTag();
	if (OverTime.IsValid())
	{
		Tags.AddTag(OverTime);
	}
	// AND WITHERED TOUCH ON THE HOLDER, as every figure priced through a player's own damage pricing takes it (#2541).
	return UCataclysmSkillEffects::DamageOverTimeWithNoTarget(Holder, Tags, Percent)
		* UCataclysmSkillEffects::KeptUnderWitheredTouch(Holder->GetAvatarActor());
}

int32 FCataclysmWadeIn::Step(ACataclysmCharacterBase* Holder, float StepSeconds)
{
	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Holder));
	if (!System)
	{
		return 0;
	}
	const float Metres = System->StatForSkill(FName(MetresStat), FGameplayTagContainer(), 0.0f);
	if (Metres <= 0.0f || UCataclysmSkillEffects::IsDead(Holder))
	{
		System->WadeInPulseSeconds = 0.0f;
		return 0;
	}

	// ONCE A SECOND, on a clock that runs whether or not anybody is near, as the Siphon's does.
	System->WadeInPulseSeconds += FMath::Max(0.0f, StepSeconds);
	if (System->WadeInPulseSeconds < 1.0f - KINDA_SMALL_NUMBER)
	{
		return 0;
	}
	System->WadeInPulseSeconds = FMath::Max(0.0f, System->WadeInPulseSeconds - 1.0f);

	// ONE FIGURE FOR THE WHOLE SECOND, worked out before anybody is struck, so an enemy this second's damage kills does
	// not make it smaller for the next one.
	const float Damage = DamageASecond(System);
	if (Damage <= 0.0f)
	{
		return 0;
	}

	// DAMAGE OVER TIME, NOT A HIT: it is never evaded, never strikes critically, rolls no ailment, is not retaliated
	// against, and sets off nothing that answers a hit. It leeches as this character's other damage over time does. AND
	// `dot_damage` ROWS ABOUT THE ENEMY IT LANDS ON ("your DoTs on them deal ...") ARE JUDGED ON IT, as on a tick of a
	// Burn: its figure was priced from this character's own stats.
	//
	// AND IT IS NOT RECORDED AS THIS CHARACTER'S FIRST BLOW ON AN ENEMY, which a tick of damage over time otherwise is: the
	// mark of a blow that a row struck and not the character's own skill. Without it, whoever comes within reach would
	// have used up "your first hit against each enemy" (Onset, in this same tree) before it was hit once.
	FCataclysmHitDelivery Delivery;
	Delivery.bIsArea = true;
	Delivery.bIsDamageOverTime = true;
	Delivery.bPricedFromItsAppliersStats = true;
	Delivery.bCannotCriticallyStrike = true;
	Delivery.bCarriesNoAilmentChance = true;
	Delivery.bCannotBeRetaliatedAgainst = true;
	Delivery.bIsARowsAnswerToAnEvent = true;
	Delivery.DamageType = FName(TEXT("Demonic"));
	Delivery.BlowName = FName(TEXT("Wade In"));

	int32 Struck = 0;
	for (ACataclysmCharacterBase* Enemy : CataclysmWadeInParts::EnemiesNear(Holder, Metres))
	{
		// ASKED AGAIN WHETHER IT LIVES, because an enemy killed a moment ago may have taken this one with it.
		if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy)
			&& UCataclysmSkillEffects::ApplyDirectDamage(Holder, Enemy, Damage, Delivery))
		{
			++Struck;
		}
	}
	return Struck;
}

FString FCataclysmWadeIn::DisplayLine(const UCataclysmAbilitySystemComponent* Holder)
{
	const float Metres = Holder ? Holder->StatForSkill(FName(MetresStat), FGameplayTagContainer(), 0.0f) : 0.0f;
	if (Metres <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(
		TEXT("Wade In: %d within %.0f m, %.0f%% a second"),
		CataclysmWadeInParts::EnemiesNear(Cast<ACataclysmCharacterBase>(Holder->GetAvatarActor()), Metres).Num(), Metres,
		Holder->StatForSkill(FName(WeaponPercentStat), FGameplayTagContainer(), 0.0f));
}
