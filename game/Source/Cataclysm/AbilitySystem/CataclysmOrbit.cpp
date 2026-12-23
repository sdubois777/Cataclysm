// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmOrbit.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmCharacterBase.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"

const TCHAR* UCataclysmOrbit::CaughtShotsWeaponPercentStat = TEXT("caught_projectiles_deal_weapon_percent");

namespace
{
	/** Every ability system that holds the keystone, weakly, so a shot in flight asks those few and no others. */
	TArray<TWeakObjectPtr<UCataclysmAbilitySystemComponent>>& OrbitHolders()
	{
		static TArray<TWeakObjectPtr<UCataclysmAbilitySystemComponent>> Held;
		return Held;
	}

	float OrbitPercentOf(const UCataclysmAbilitySystemComponent* Holder)
	{
		return Holder ? Holder->StatForSkill(FName(UCataclysmOrbit::CaughtShotsWeaponPercentStat), FGameplayTagContainer(), 0.0f)
					  : 0.0f;
	}
}

bool UCataclysmOrbit::Catches(ACataclysmProjectile& Shot, const FVector& From, const FVector& To)
{
	const AActor* const Firer = Shot.GetOwner();
	const UWorld* const World = Shot.GetWorld();
	// A SHOT THAT DEALS NOTHING is only seen, and there is nothing in it to catch.
	if (!Firer || !World || Shot.DamagePercentOfAHit() <= 0.0f)
	{
		return false;
	}
	for (const TWeakObjectPtr<UCataclysmAbilitySystemComponent>& One : OrbitHolders())
	{
		UCataclysmAbilitySystemComponent* const Holder = One.Get();
		AActor* const Self = Holder ? Holder->GetAvatarActor() : nullptr;
		if (!IsValid(Self) || Self->GetWorld() != World || Holder->Orbit.Circling.Num() >= MostCircling
			|| World->GetTimeSeconds() < Holder->Orbit.NextCatchAtSeconds
			|| FMath::PointDistToSegment(Self->GetActorLocation(), From, To) > CatchMetres * 100.0f
			|| OrbitPercentOf(Holder) <= 0.0f || !UCataclysmTargeting::IsHostileTo(Self, Firer)
			|| UCataclysmSkillEffects::IsDead(Self))
		{
			continue;
		}
		Holder->Orbit.NextCatchAtSeconds = static_cast<float>(World->GetTimeSeconds()) + CatchEverySeconds;
		// DRAWN WHERE IT WAS CAUGHT ABOUT ITS HOLDER, each a third of a turn from the last.
		const float Yaw = static_cast<float>((To - Self->GetActorLocation()).Rotation().Yaw);
		Holder->Orbit.Circling.Add(ACataclysmProjectile::CircleOnlySeen(Self, Shot, DrawnAtCm, DrawnTurnSeconds, Yaw));
		Shot.EndCaughtByCoils();
		return true;
	}
	return false;
}

void UCataclysmOrbit::Step(ACataclysmCharacterBase* Character)
{
	UCataclysmAbilitySystemComponent* const Holder =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	if (!Holder)
	{
		return;
	}
	const auto SpendOne = [Holder]()
	{
		if (ACataclysmProjectile* const Drawn = Holder->Orbit.Circling.Pop().Get())
		{
			Drawn->Destroy();
		}
	};

	const float Percent = UCataclysmSkillEffects::IsDead(Character) ? 0.0f : OrbitPercentOf(Holder);
	if (Percent <= 0.0f)
	{
		OrbitHolders().Remove(Holder);
		while (!Holder->Orbit.Circling.IsEmpty())
		{
			SpendOne();
		}
		return;
	}
	OrbitHolders().RemoveAll([](const TWeakObjectPtr<UCataclysmAbilitySystemComponent>& One) { return !One.IsValid(); });
	OrbitHolders().AddUnique(Holder);

	while (!Holder->Orbit.Circling.IsEmpty())
	{
		// ASKED AGAIN FOR EACH, so one that the last killed takes nothing from the next.
		const TArray<AActor*> Nearest = UCataclysmTargeting::FindEnemiesInSphere(
			Character->GetWorld(), Character, Character->GetActorLocation(), SpentWithinMetres * 100.0f, /*MaxTargets=*/1);
		if (Nearest.IsEmpty())
		{
			return;
		}
		SpendOne();
		UCataclysmSkillEffects::ApplyDirectDamage(
			Character, Nearest[0],
			UCataclysmNova::AmountFromWeaponDamage(Percent, UCataclysmSkillEffects::WeaponDamageOf(Holder))
				* UCataclysmSkillEffects::KeptUnderWitheredTouch(Character),
			FCataclysmHitDelivery::NotAHit(FName(TEXT("Orbit"))));
	}
}
