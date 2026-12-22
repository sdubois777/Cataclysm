// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

const TCHAR* UCataclysmNova::WeaponDamageStat = TEXT("nova_damage_of_weapon_damage");

float UCataclysmNova::AmountFromWeaponDamage(float SharePercent, float WeaponDamage)
{
	// NOTHING FOR NO SHARE, AND NOTHING NEGATIVE. A weapon damage below nought
	// is unreachable, and a negative nova would heal what it struck.
	if (SharePercent <= 0.0f || WeaponDamage <= 0.0f)
	{
		return 0.0f;
	}
	return WeaponDamage * SharePercent / 100.0f;
}

int32 UCataclysmNova::ReleaseAround(AActor* Character, float Amount, float Metres, const TCHAR* Name)
{
	if (!Character || Amount <= 0.0f)
	{
		return 0;
	}

	// THE CHARACTER'S OWN LOCATION AND ITS OWN SIDE. `FindEnemiesInSphere`
	// decides who counts as an enemy from the actor passed to it, refuses
	// scenery and the dead, and never returns that actor itself.
	//
	// THE AVATAR IS ALREADY IN HAND HERE, unlike at the retaliation site, because
	// the caller is `ACataclysmCharacterBase::RegenerationStep` and that IS the
	// character rather than the ability system's owner.
	int32 Reached = 0;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(
			 Character->GetWorld(), Character, Character->GetActorLocation(),
			 Metres * CentimetresPerMetre))
	{
		// NOT A HIT, by the sentence of every node that reaches this. The target's
		// armour, resistance and pools still apply, so what lands is smaller than
		// what was sent. `FCataclysmHitDelivery::NotAHit` says the rest.
		UCataclysmSkillEffects::ApplyDirectDamage(Character, Enemy, Amount, FCataclysmHitDelivery::NotAHit(FName(Name)));
		++Reached;
	}
	return Reached;
}

float UCataclysmNova::Step(AActor* Character)
{
	// NOTHING FOR THE DEAD, for the reason `UCataclysmLeech::PayOutStep` gives:
	// a creature is destroyed on the step after it dies, so there is a real
	// window in which a corpse is still standing there with an ability system.
	if (UCataclysmSkillEffects::IsDead(Character))
	{
		return 0.0f;
	}

	UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Character));
	if (!AbilitySystem)
	{
		// An ability system this project did not make records no interval. Every
		// enemy in the game goes through here on its own step.
		return 0.0f;
	}

	// ASKED BEFORE THE CLOCK IS. A character with no point in the node answers
	// zero here and never touches the timestamp, which is nearly every character
	// in the game; asking the other way round would run the stat pipeline several
	// times a second for everybody.
	//
	// NO SKILL TAGS. Nothing is being cast: this is damage arriving because time
	// passed and health is low, so there is no skill whose tags could scope it.
	//
	// A FALLBACK OF ZERO. The stat has no gameplay attribute at all, and its row
	// carries a health condition.
	const float SharePercent = AbilitySystem->StatForSkill(
		FName(WeaponDamageStat), FGameplayTagContainer(), 0.0f);

	// AND WITHERED TOUCH ON THE CHARACTER, ruled 2026-10-26 (#2541): "Reduces the
	// player's damage by 20%". `Character` is the one releasing it, which the
	// curse lands on; a minion releases none and carries no curse.
	const float Amount =
		AmountFromWeaponDamage(SharePercent, UCataclysmSkillEffects::WeaponDamageOf(AbilitySystem))
		* UCataclysmSkillEffects::KeptUnderWitheredTouch(Character);
	if (Amount <= 0.0f)
	{
		// EVERY CHARACTER WITHOUT THE NODE, and every character holding it that is
		// not hurt enough for its condition.
		return 0.0f;
	}

	if (!AbilitySystem->MayReleaseNova())
	{
		// RELEASED ONE LESS THAN ITS INTERVAL AGO. This step runs several times
		// a second, so this is the usual answer for a character standing at low
		// health with the node.
		return 0.0f;
	}

	ReleaseAround(Character, Amount, RadiusMetres, TEXT("Unstable Aura"));

	// AND THE INTERVAL RESTARTS WHETHER OR NOT ANYTHING WAS STANDING IN IT. See
	// the header: "you release a nova every 3 seconds" does not make the release
	// depend on there being a target.
	AbilitySystem->NoteNovaReleased(IntervalSeconds);

	return Amount;
}
