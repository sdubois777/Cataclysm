// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmNeverLetsGo.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Engine/World.h"

const TCHAR* UCataclysmNeverLetsGo::WithinMetresStat = TEXT("enemies_with_your_cripple_dragged_within_metres");

bool UCataclysmNeverLetsGo::CarriesCrippleOf(const AActor* Enemy, const AActor* Character)
{
	const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Enemy);
	const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(Character);
	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	if (!Theirs || !Mine || !Cripple.IsValid())
	{
		return false;
	}
	const FGameplayEffectQuery Query =
		FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Cripple));
	for (const FActiveGameplayEffectHandle& Handle : Theirs->GetActiveEffects(Query))
	{
		// THE TEST `UCataclysmDebuffs::HoldAppliedNearbyStep` MAKES of who applied it.
		const FActiveGameplayEffect* Active = Theirs->GetActiveGameplayEffect(Handle);
		if (Active
			&& (Active->Spec.GetContext().GetInstigator() == Character
				|| Active->Spec.GetContext().GetInstigatorAbilitySystemComponent() == Mine))
		{
			return true;
		}
	}
	return false;
}

int32 UCataclysmNeverLetsGo::Step(AActor* Character, const FVector& Velocity, float StepSeconds)
{
	const FVector Walked(Velocity.X * StepSeconds, Velocity.Y * StepSeconds, 0.0);
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	if (!Mine || StepSeconds <= 0.0f || Walked.IsNearlyZero() || UCataclysmSkillEffects::IsDead(Character)
		|| UCataclysmMovementSkill::IsCarriedByASkill(Character))
	{
		return 0;
	}
	const float WithinCm = 100.0f * Mine->StatForSkill(FName(WithinMetresStat), FGameplayTagContainer(), 0.0f);
	if (WithinCm <= 0.0f)
	{
		return 0;
	}

	// AS NEAR AS THE SENTENCE SAYS BEFORE THE STEP, so an enemy at the edge is not lost by the step that would drag it.
	const FVector Now = Character->GetActorLocation();
	const FVector Before = Now - Walked;
	int32 Dragged = 0;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(Character->GetWorld(), Character, Before, WithinCm))
	{
		const float Added = static_cast<float>(
			FVector::Dist2D(Enemy->GetActorLocation(), Now) - FVector::Dist2D(Enemy->GetActorLocation(), Before));
		ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
		// THE SEARCH FINDS A BODY'S EDGE; the metres are measured between the two middles, as Long Hold's and Thronged's are.
		if (FVector::DistSquared(Enemy->GetActorLocation(), Before) > FMath::Square(static_cast<double>(WithinCm))
			|| Added <= 0.0f || Cast<ACataclysmFloorSourceCharacter>(Enemy) || (Creature && Creature->IsCharging())
			|| !CarriesCrippleOf(Enemy, Character))
		{
			continue;
		}
		if (ACataclysmTelegraphMarker::AnAttackOfIsMarked(Enemy)
			|| !UCataclysmSkillEffects::DrawSteadily(Character, Enemy, Now, Added))
		{
			continue;
		}

		// WHAT EVERY OTHER STEADY PULL TELLS THE CREATURE AND ITS PULLER (`ACataclysmGroundZone::PullStep`).
		if (Creature)
		{
			Creature->NoteDisplaced();
		}
		// AS A STEP OF A STEADY PULL, which the Singularity's nodes pay for by the second. IT TAKES THE ENEMY ALONG, so
		// Inversion does not turn it round (`FCataclysmPullRules::bCarriedAlong` says the same of a skill's drag).
		UCataclysmSkillEffects::NoteSteadyMove(Character, Enemy, /*bPush=*/false, /*bAgainstAWallOrAnEnemy=*/false);
		++Dragged;
	}
	return Dragged;
}
