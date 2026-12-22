// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEating.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"

const TCHAR* UCataclysmEating::LimitPercentStat = TEXT("eating_limit_percent");
const TCHAR* UCataclysmEating::ReachMetresStat = TEXT("eating_reach_metres");
const TCHAR* UCataclysmEating::EnemyEatenEvent = TEXT("enemy_eaten");

float UCataclysmEating::ReachMetres(const UCataclysmAbilitySystemComponent* Eater)
{
	return Eater ? FMath::Max(0.0f, Eater->StatForSkill(FName(ReachMetresStat), FGameplayTagContainer(), 0.0f)) : 0.0f;
}

float UCataclysmEating::LimitPercent(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy)
{
	const float Own = Eater
		? Eater->StatForSkill(FName(LimitPercentStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f,
							  -1.0f, false, Enemy)
		: 0.0f;
	if (Own <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Min(MostLimitPercent, Own + UCataclysmSelfBuffSkill::ShareEveryBlowKillsBelow(Eater));
}

bool UCataclysmEating::CanBeEaten(const AActor* Enemy)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
	return Creature && !Creature->IsBoss() && !Creature->TakesNoDamage();
}

bool UCataclysmEating::WouldEat(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy)
{
	const AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	// THE REACH FIRST: nought for every character without the starting node, so nothing else is asked of them.
	const float Reach = ReachMetres(Eater);
	return Self && Reach > 0.0f && CanBeEaten(Enemy) && UCataclysmTargeting::MetresBetween(Self, Enemy) <= Reach
		&& LimitPercent(Eater, Enemy) > 0.0f;
}

void UCataclysmEating::AskToEat(const UCataclysmAbilitySystemComponent* Eater, AActor* Enemy)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
	if (!Theirs || !WouldEat(Eater, Enemy))
	{
		return;
	}
	Theirs->Eating.Asked.By = Eater->GetAvatarActor();
	Theirs->Eating.Asked.BelowPercent = LimitPercent(Eater, Enemy);
}

FCataclysmEatAsked UCataclysmEating::TakeAsked(UCataclysmAbilitySystemComponent* Enemy)
{
	const FCataclysmEatAsked Was = Enemy ? Enemy->Eating.Asked : FCataclysmEatAsked();
	if (Enemy)
	{
		Enemy->Eating.Asked = FCataclysmEatAsked();
	}
	return Was;
}

bool UCataclysmEating::EatIfLeftBelow(UCataclysmAbilitySystemComponent* Enemy, const FCataclysmEatAsked& Asked)
{
	return Enemy && Asked.IsAsked() && Enemy->ExecuteWithNoRow(Asked.By.Get(), Asked.BelowPercent);
}

bool UCataclysmEating::IsBeingEatenBy(const UCataclysmAbilitySystemComponent* Enemy, const AActor* Killer)
{
	return Enemy && Killer && Enemy->Eating.EatenByIfItDies.Get() == Killer;
}

void UCataclysmEating::NoteEaten(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy,
								 const FGameplayTagContainer* SkillTags)
{
	const UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	if (!World || !Enemy)
	{
		return;
	}
	FCataclysmEatingState& State = Eater->Eating;
	State.LastEatenAtSeconds = World->GetTimeSeconds();
	if (const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
		Creature && Creature->RarityStep >= EliteRung)
	{
		State.LastEliteEatenAtSeconds = World->GetTimeSeconds();
	}
	UCataclysmFervour::GainOnEnemyEaten(Eater, Enemy);

	FCataclysmEatenWaiting& Next = State.Waiting.AddDefaulted_GetRef();
	Next.Enemy = Enemy;
	if (SkillTags)
	{
		Next.SkillTags = *SkillTags;
	}
	Eater->DrainEnemiesEaten();
}

float UCataclysmEating::SecondsSinceEaten(const UCataclysmAbilitySystemComponent* Eater)
{
	const UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	return World && Eater->Eating.LastEatenAtSeconds >= 0.0f
		? FMath::Max(0.0f, World->GetTimeSeconds() - Eater->Eating.LastEatenAtSeconds)
		: -1.0f;
}

float UCataclysmEating::SecondsSinceEliteEaten(const UCataclysmAbilitySystemComponent* Eater)
{
	const UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	return World && Eater->Eating.LastEliteEatenAtSeconds >= 0.0f
		? FMath::Max(0.0f, World->GetTimeSeconds() - Eater->Eating.LastEliteEatenAtSeconds)
		: -1.0f;
}

FCataclysmEatenIfItDies::FCataclysmEatenIfItDies(UCataclysmAbilitySystemComponent* InEnemy, AActor* By)
	: Enemy(InEnemy)
{
	if (InEnemy)
	{
		Before = InEnemy->Eating.EatenByIfItDies;
		InEnemy->Eating.EatenByIfItDies = By;
	}
}

FCataclysmEatenIfItDies::~FCataclysmEatenIfItDies()
{
	if (UCataclysmAbilitySystemComponent* Still = Enemy.Get())
	{
		Still->Eating.EatenByIfItDies = Before;
	}
}
