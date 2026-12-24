// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEating.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBelly.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmMawPrey.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"

const TCHAR* UCataclysmEating::LimitPercentStat = TEXT("eating_limit_percent");
const TCHAR* UCataclysmEating::ReachMetresStat = TEXT("eating_reach_metres");

float UCataclysmEating::ReachMetres(const UCataclysmAbilitySystemComponent* Eater)
{
	const float Own =
		Eater ? FMath::Max(0.0f, Eater->StatForSkill(FName(ReachMetresStat), FGameplayTagContainer(), 0.0f)) : 0.0f;
	// FIRST BITE: "While your belly is empty, you can eat an enemy from up to 12 metres away."
	return Own > 0.0f && UCataclysmBelly::MealsHeld(Eater) <= 0
		? FMath::Max(Own, Eater->StatForSkill(FName(UCataclysmBelly::EmptyBellyReachStat), FGameplayTagContainer(), 0.0f))
		: Own;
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
	return Self && Reach > 0.0f && CanBeEaten(Enemy)
		&& (UCataclysmTargeting::MetresBetween(Self, Enemy) <= Reach || UCataclysmMawPrey::IsPulled(Eater, Enemy))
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

namespace
{
	/** Eat this enemy when it is below the share, and pass on what a running Appetite passes on: an enemy eaten while it runs
	 *  counts as killed by it (ruled by the coordinating session 2026-12-23). */
	bool EatAndPassTheHealthOn(UCataclysmAbilitySystemComponent& Enemy, AActor* Eater, float BelowPercent)
	{
		const AActor* Eaten = Enemy.GetAvatarActor();
		const float Left = Enemy.GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		const FVector Fell = Eaten ? Eaten->GetActorLocation() : FVector::ZeroVector;
		if (!Enemy.ExecuteWithNoRow(Eater, BelowPercent))
		{
			return false;
		}
		UCataclysmSelfBuffSkill::PassOnTheHealthOfTheEaten(UCataclysmTargeting::AbilitySystemOf(Eater), Eaten, Fell, Left);
		return true;
	}
}

bool UCataclysmEating::EatIfLeftBelow(UCataclysmAbilitySystemComponent* Enemy, const FCataclysmEatAsked& Asked)
{
	return Enemy && Asked.IsAsked() && EatAndPassTheHealthOn(*Enemy, Asked.By.Get(), Asked.BelowPercent);
}

bool UCataclysmEating::EatOutright(UCataclysmAbilitySystemComponent* Eater, AActor* Enemy, float LimitMore)
{
	AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
	const UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	if (!Self || !Theirs || !World || !CanBeEaten(Enemy))
	{
		return false;
	}
	// THE EATER IS WRITTEN DOWN AS WHO STRUCK LAST, because a death is credited to that one; put back when nothing died.
	FCataclysmLastBlow Before = Theirs->GetLastBlow();
	FCataclysmLastBlow Bite;
	Bite.Attacker = Self;
	Bite.DealtBy = Self;
	Bite.WorldSeconds = World->GetTimeSeconds();
	Theirs->RecordLastBlow(MoveTemp(Bite));
	const FCataclysmEatenIfItDies Eaten(Theirs, Self);
	const float Limit = LimitPercent(Eater, Enemy);
	if (EatAndPassTheHealthOn(*Theirs, Self, Limit > 0.0f ? FMath::Min(MostLimitPercent, Limit + LimitMore) : 0.0f))
	{
		return true;
	}
	Theirs->RecordLastBlow(MoveTemp(Before));
	return false;
}

void UCataclysmEating::MoveToWhatWasEaten(UCataclysmAbilitySystemComponent* Eater, const FVector& Where)
{
	AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	if (!Self || !World || UCataclysmSkillEffects::IsDead(Self))
	{
		return;
	}
	// AS A SKILL THAT GOES TO ITS PROJECTILE DOES (`UCataclysmProjectileSkill::GoToTheShot`): with no room there, not at all. NOR
	// WHERE A MOVE THE PLAYER DID NOT CHOOSE MAY NOT END: over a chasm, or outside the ring of a 1 On 1.
	const FVector Was = Self->GetActorLocation();
	FVector Spot(Where.X, Where.Y, Was.Z);
	if (World->FindTeleportSpot(Self, Spot, Self->GetActorRotation()) && UCataclysmMovement::AutomaticMoveMayEndAt(Self, Spot))
	{
		Self->TeleportTo(Spot, Self->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(Self, Was);
	}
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
	const bool bOnAnEmptyBelly = UCataclysmBelly::MealsHeld(Eater) <= 0;
	UCataclysmBelly::TakeIn(Eater, Enemy);
	UCataclysmMawPrey::NoteEaten(Eater, Enemy);

	FCataclysmEatenWaiting& Next = State.Waiting.AddDefaulted_GetRef();
	Next.Enemy = Enemy;
	Next.CountsAsRung = State.CountsAs.Get() == Enemy ? State.CountsAsRung : -1;
	if (SkillTags)
	{
		Next.SkillTags = *SkillTags;
	}
	// FIRST BITE: "and when you do, you move to it at once". AFTER THE HIT IS OVER, with the event, because a skill may still
	// be going through those it strikes. HOWEVER IT WAS EATEN, BUT ONLY FROM AS FAR AWAY AS THE NODE SAYS, ruled on 2026-12-22: a
	// mouth in the ground and a pull eat further away than that, and move nobody. NOR TO ONE BEHIND A WALL.
	const AActor* Self = Eater->GetAvatarActor();
	if (const float Metres = bOnAnEmptyBelly && Next.CountsAsRung < 0
			? Eater->StatForSkill(FName(UCataclysmBelly::EmptyBellyReachStat), FGameplayTagContainer(), 0.0f)
			: 0.0f;
		Metres > 0.0f && UCataclysmTargeting::MetresBetween(Self, Enemy) <= Metres && UCataclysmMovement::CanSee(Self, Enemy))
	{
		Next.MoveTo = Enemy->GetActorLocation();
	}
	Eater->DrainEnemiesEaten();
}

void UCataclysmEating::NoteEatenAs(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy, int32 Rung)
{
	if (Eater && Enemy)
	{
		const TGuardValue<TWeakObjectPtr<const AActor>> Whom(Eater->Eating.CountsAs, Enemy);
		const TGuardValue<int32> As(Eater->Eating.CountsAsRung, Rung);
		NoteEaten(Eater, Enemy);
	}
}

int32 UCataclysmEating::RungCounted(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy, int32 Own)
{
	return Eater && Eater->Eating.CountsAsRung >= 0 && Eater->Eating.CountsAs.Get() == Enemy ? Eater->Eating.CountsAsRung : Own;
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
