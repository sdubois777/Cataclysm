// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDoublesDamage.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmConsumptionDoubleCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameplayEffect.h"

const TCHAR* FCataclysmDoublesDamage::DataName = TEXT("Cataclysm.TheCorruptedDoubles");
const float FCataclysmDoublesDamage::OwnDebtSeconds = UCataclysmHealthDebt::DrainSeconds;

namespace
{
	/** The ability system of a player's character, or null for anybody else's. */
	UCataclysmAbilitySystemComponent* PlayersOwn(UAbilitySystemComponent* AbilitySystem)
	{
		return AbilitySystem && Cast<ACataclysmPlayerCharacter>(AbilitySystem->GetAvatarActor())
			? Cast<UCataclysmAbilitySystemComponent>(AbilitySystem)
			: nullptr;
	}
}

bool FCataclysmDoublesDamage::IsTheDoubles(const AActor* Actor)
{
	return Actor
		&& (Actor->IsA<ACataclysmConsumptionDoubleCharacter>()
			|| Cast<ACataclysmConsumptionDoubleCharacter>(UCataclysmCommand::TopCommanderOf(Actor)) != nullptr);
}

bool FCataclysmDoublesDamage::IsTheDoubles(const FGameplayEffectContextHandle& Context)
{
	// THE INSTIGATOR AND WHAT DEALT IT, because a minion's blow carries the minion as its source object and, with a row
	// that counts it as its commander's, the commander as its instigator.
	return IsTheDoubles(Context.GetInstigator()) || IsTheDoubles(Cast<AActor>(Context.GetSourceObject()));
}

bool FCataclysmDoublesDamage::IsTheDoubles(const FGameplayEffectSpec& Spec)
{
	return Spec.GetSetByCallerMagnitude(FName(DataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f
		|| IsTheDoubles(Spec.GetContext());
}

void FCataclysmDoublesDamage::Stamp(FGameplayEffectSpec& Spec)
{
	Spec.SetSetByCallerMagnitude(FName(DataName), 1.0f);
}

void FCataclysmDoublesDamage::StampIfTheDoubles(FGameplayEffectSpec& Spec, const UAbilitySystemComponent* Defender,
												bool bIsConvertedDamage)
{
	const UCataclysmAbilitySystemComponent* Player = PlayersOwn(const_cast<UAbilitySystemComponent*>(Defender));
	if (!Player)
	{
		return;
	}
	// A CONVERTED BLEED IS LAID BY THE CHARACTER ON ITSELF, from inside the blow it is made of, so it is the double's when
	// that blow is.
	if (bIsConvertedDamage ? Player->HealthTaker == ECataclysmHealthTaker::TheDouble : IsTheDoubles(Spec.GetContext()))
	{
		Stamp(Spec);
	}
}

bool FCataclysmDoublesDamage::IsKilling(const UCataclysmAbilitySystemComponent& Dying)
{
	if (Dying.HealthTaker != ECataclysmHealthTaker::Nobody)
	{
		return Dying.HealthTaker == ECataclysmHealthTaker::TheDouble;
	}
	// NOBODY ELSE IS TAKING IT: the character's own debt or cost. See the class's comment.
	const UWorld* World = Dying.GetWorld();
	return World && Dying.TheDoubleLastTookHealthAtSeconds >= 0.0
		&& World->GetTimeSeconds() - Dying.TheDoubleLastTookHealthAtSeconds <= OwnDebtSeconds;
}

FCataclysmHealthTakenBy::FCataclysmHealthTakenBy(UAbilitySystemComponent* Struck, const FGameplayEffectSpec& Spec)
	: Of(PlayersOwn(Struck))
{
	if (Of.IsValid())
	{
		Begin(FCataclysmDoublesDamage::IsTheDoubles(Spec) ? ECataclysmHealthTaker::TheDouble
														  : ECataclysmHealthTaker::SomebodyElse);
	}
}

FCataclysmHealthTakenBy::FCataclysmHealthTakenBy(UAbilitySystemComponent* Struck, const AActor* Instigator)
	: Of(PlayersOwn(Struck))
{
	if (Of.IsValid())
	{
		Begin(Instigator == Of->GetAvatarActor() ? ECataclysmHealthTaker::Nobody
			  : FCataclysmDoublesDamage::IsTheDoubles(Instigator) ? ECataclysmHealthTaker::TheDouble
																  : ECataclysmHealthTaker::SomebodyElse);
	}
}

FCataclysmHealthTakenBy::FCataclysmHealthTakenBy(UAbilitySystemComponent* Struck, ECataclysmHealthTaker Taker)
	: Of(PlayersOwn(Struck))
{
	if (Of.IsValid())
	{
		Begin(Taker);
	}
}

void FCataclysmHealthTakenBy::Begin(ECataclysmHealthTaker Taker)
{
	Before = Of->HealthTaker;
	HealthBefore = Of->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	Of->HealthTaker = Taker;
}

FCataclysmHealthTakenBy::~FCataclysmHealthTakenBy()
{
	UCataclysmAbilitySystemComponent* Player = Of.Get();
	if (!Player)
	{
		return;
	}
	const UWorld* World = Player->GetWorld();
	if (World && Player->HealthTaker == ECataclysmHealthTaker::TheDouble
		&& Player->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) < HealthBefore)
	{
		Player->TheDoubleLastTookHealthAtSeconds = World->GetTimeSeconds();
	}
	Player->HealthTaker = Before;
}
