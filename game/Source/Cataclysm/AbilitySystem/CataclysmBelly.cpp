// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBelly.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmEating.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "TimerManager.h"

const TCHAR* UCataclysmBelly::MealSecondsStat = TEXT("meal_seconds");
const TCHAR* UCataclysmBelly::MealsPerEnemyEatenStat = TEXT("meals_per_enemy_eaten");
const TCHAR* UCataclysmBelly::TimeRunsNearEnemiesMetresStat = TEXT("meal_time_runs_near_enemies_metres");
const TCHAR* UCataclysmBelly::DigestDamageStat = TEXT("weapon_damage_per_meal_digested");
const TCHAR* UCataclysmBelly::DigestsTwiceStat = TEXT("meals_digest_twice");
const TCHAR* UCataclysmBelly::DrawsPreyStat = TEXT("prey_drawn_metres_per_second");
const TCHAR* UCataclysmBelly::SpitDamageStat = TEXT("weapon_damage_of_a_meal_spat_by_heavy");
const TCHAR* UCataclysmBelly::EmptyBellyReachStat = TEXT("eating_reach_on_an_empty_belly_metres");
const TCHAR* UCataclysmBelly::UltimateDigestsStat = TEXT("ultimate_digests_every_meal");
const TCHAR* UCataclysmBelly::EatsWithoutAHitStat = TEXT("eats_without_a_hit_within_metres");
const TCHAR* UCataclysmBelly::SpitsAllDamageStat = TEXT("weapon_damage_of_each_meal_of_a_full_belly");

namespace
{
	/** One of the stats above, for a character with nothing in hand. */
	float BellyStat(const UCataclysmAbilitySystemComponent* Eater, const TCHAR* Stat)
	{
		return Eater ? Eater->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f) : 0.0f;
	}

	/** The enemies within this many metres of the character, the nearest first. */
	TArray<AActor*> EnemiesNear(const AActor* Self, float Metres)
	{
		TArray<AActor*> Near = UCataclysmTargeting::FindEnemiesInSphere(
			Self->GetWorld(), Self, Self->GetActorLocation(), Metres * UCataclysmNova::CentimetresPerMetre);
		const FVector Here = Self->GetActorLocation();
		Near.Sort([Here](const AActor& A, const AActor& B)
				  { return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here); });
		return Near;
	}

	/** The same without those behind a wall: whom a meal may be thrown at, because the game chooses that enemy and not the player. */
	TArray<AActor*> EnemiesSeenNear(const AActor* Self, float Metres)
	{
		TArray<AActor*> Near = EnemiesNear(Self, Metres);
		Near.RemoveAll([Self](const AActor* Enemy) { return !UCataclysmMovement::CanSee(Self, Enemy); });
		return Near;
	}

	/** This per cent of the character's weapon damage, which Withered Touch cuts as it cuts all damage of the character's own. */
	float OfWeaponDamage(const UCataclysmAbilitySystemComponent* Eater, float Percent)
	{
		return UCataclysmNova::AmountFromWeaponDamage(Percent, UCataclysmSkillEffects::WeaponDamageOf(Eater))
			* UCataclysmSkillEffects::KeptUnderWitheredTouch(Eater->GetAvatarActor());
	}

	/**
	 * A meal lands at `Where`: `Percent` of weapon damage to every enemy within two metres of it. NOT A HIT, and an enemy it
	 * kills is the character's kill and is not eaten. `Struck`, when given, counts what each enemy has had and stops at three.
	 */
	int32 Splash(UCataclysmAbilitySystemComponent* Eater, const FVector& Where, float Percent, const TCHAR* Name,
				 TMap<const AActor*, int32>* Struck = nullptr)
	{
		AActor* Self = Eater->GetAvatarActor();
		const float Amount = OfWeaponDamage(Eater, Percent);
		int32 Landed = 0;
		for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(
				 Self->GetWorld(), Self, Where, UCataclysmBelly::SpitSplashMetres * UCataclysmNova::CentimetresPerMetre))
		{
			if (Struck)
			{
				int32& Had = Struck->FindOrAdd(Enemy);
				if (Had >= UCataclysmBelly::SpitsAllMostOnOneEnemy)
				{
					continue;
				}
				++Had;
			}
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Enemy, Amount, FCataclysmHitDelivery::NotAHit(FName(Name)));
			++Landed;
		}
		return Landed;
	}

	/** Whether this enemy could be eaten where it stands, but for the distance. */
	bool IsBelowTheLimit(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy)
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Enemy);
		if (!Theirs || !UCataclysmEating::CanBeEaten(Enemy))
		{
			return false;
		}
		const float Percent = FCataclysmStatConditions::FromHealth(
			UCataclysmHealthDebt::HealthCounted(Theirs),
			Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())).HealthPercent;
		// THE MOST THE LIMIT CAN BE COMES FIRST, because Drawn Breath asks this of every enemy near in every frame.
		return Percent >= 0.0f && Percent < UCataclysmEating::MostLimitPercent
			&& Percent < UCataclysmEating::LimitPercent(Eater, Enemy);
	}
}

int32 UCataclysmBelly::MealsHeld(const UCataclysmAbilitySystemComponent* Eater)
{
	return Eater ? Eater->Belly.Meals.Num() : 0;
}

void UCataclysmBelly::TakeIn(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy)
{
	if (!Eater || !Enemy)
	{
		return;
	}
	const float PerEnemy = Eater->StatForSkill(FName(MealsPerEnemyEatenStat), FGameplayTagContainer(), 0.0f, -1.0f,
											   FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy);
	const float Seconds = BellyStat(Eater, MealSecondsStat);
	const int32 New = FMath::Min(MostMeals, FMath::RoundToInt32(PerEnemy));
	if (New <= 0 || Seconds <= 0.0f)
	{
		return;
	}
	FCataclysmMeal Meal;
	Meal.SecondsLeft = Seconds;
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
	Meal.bOfAnElite = Creature && Creature->RarityStep >= UCataclysmEating::EliteRung;

	// ROOM FIRST: the oldest go out and the new ones in before anything is paid, so what is paid for them finds the belly as it
	// is now.
	TArray<FCataclysmMeal>& Meals = Eater->Belly.Meals;
	const int32 TooMany = FMath::Clamp(Meals.Num() + New - MostMeals, 0, Meals.Num());
	Meals.RemoveAt(0, TooMany);
	for (int32 Each = 0; Each < New; ++Each)
	{
		Meals.Add(Meal);
	}
	NoteDigested(Eater, TooMany);
}

int32 UCataclysmBelly::Step(UCataclysmAbilitySystemComponent* Eater, float SecondsInStep)
{
	const AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	if (!Self || SecondsInStep <= 0.0f || Eater->Belly.Meals.IsEmpty())
	{
		return 0;
	}
	// SLOW STOMACH: "The time of your meals runs only while an enemy is within 10 metres of you."
	if (const float Near = BellyStat(Eater, TimeRunsNearEnemiesMetresStat); Near > 0.0f
		&& UCataclysmTargeting::FindEnemiesInSphere(Self->GetWorld(), Self, Self->GetActorLocation(),
													Near * UCataclysmNova::CentimetresPerMetre).IsEmpty())
	{
		return 0;
	}

	for (FCataclysmMeal& Each : Eater->Belly.Meals)
	{
		Each.SecondsLeft -= SecondsInStep;
	}
	const int32 Digested = Eater->Belly.Meals.RemoveAll([](const FCataclysmMeal& Each)
														{ return Each.SecondsLeft <= UE_KINDA_SMALL_NUMBER; });
	NoteDigested(Eater, Digested);
	return Digested;
}

int32 UCataclysmBelly::DigestOldest(UCataclysmAbilitySystemComponent* Eater, int32 Count)
{
	const int32 Digested = FMath::Clamp(Count, 0, MealsHeld(Eater));
	if (Digested > 0)
	{
		Eater->Belly.Meals.RemoveAt(0, Digested);
		NoteDigested(Eater, Digested);
	}
	return Digested;
}

bool UCataclysmBelly::TakeNewest(UCataclysmAbilitySystemComponent* Eater, FCataclysmMeal& OutMeal)
{
	if (MealsHeld(Eater) <= 0)
	{
		return false;
	}
	OutMeal = Eater->Belly.Meals.Pop();
	return true;
}

void UCataclysmBelly::NoteDigested(UCataclysmAbilitySystemComponent* Eater, int32 Meals)
{
	const UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	if (!World || Meals <= 0)
	{
		return;
	}
	Eater->Belly.LastDigestedAtSeconds = World->GetTimeSeconds();
	Eater->Belly.DigestsWaiting += BellyStat(Eater, DigestsTwiceStat) > 0.0f ? 2 * Meals : Meals;
	Eater->DrainMealsDigested();
}

void UCataclysmBelly::NoteSkillUse(UCataclysmAbilitySystemComponent* Eater, const FGameplayTagContainer* SkillTags)
{
	const AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	if (!Self || !SkillTags)
	{
		return;
	}
	// ErrorIfNotFound IS FALSE: a test may run before the tag table is loaded, and an invalid tag matches nothing.
	static const FName UltimateName(TEXT("Slot.Ultimate"));
	static const FName HeavyName(TEXT("Slot.Heavy"));
	const FGameplayTag Ultimate = FGameplayTag::RequestGameplayTag(UltimateName, /*ErrorIfNotFound=*/false);
	const FGameplayTag Heavy = FGameplayTag::RequestGameplayTag(HeavyName, /*ErrorIfNotFound=*/false);

	// EVERYTHING AT ONCE: "Your Ultimate first digests every meal in your belly at once, and deals 10% more damage for each of
	// them." The count stands until the next Ultimate, because an Ultimate may deal its damage for many seconds.
	if (Ultimate.IsValid() && SkillTags->HasTag(Ultimate))
	{
		const int32 All = BellyStat(Eater, UltimateDigestsStat) > 0.0f ? MealsHeld(Eater) : 0;
		Eater->Belly.DigestedByUltimate = All;
		DigestOldest(Eater, All);
	}

	// SPIT IT OUT: "Each use of your Heavy skill spits your newest meal at the nearest enemy within 10 metres." With no enemy
	// there the meal stays.
	if (Heavy.IsValid() && SkillTags->HasTag(Heavy) && MealsHeld(Eater) > 0)
	{
		const float Percent = BellyStat(Eater, SpitDamageStat);
		if (Percent <= 0.0f)
		{
			return;
		}
		const TArray<AActor*> Near = EnemiesSeenNear(Self, SpitReachMetres);
		FCataclysmMeal Meal;
		if (!Near.IsEmpty() && TakeNewest(Eater, Meal))
		{
			Splash(Eater, Near[0]->GetActorLocation(), Percent * (Meal.bOfAnElite ? SpitEliteTimes : 1.0f),
				   TEXT("Spit It Out"));
		}
	}
}

void UCataclysmBelly::ActStep(UCataclysmAbilitySystemComponent* Eater, float SecondsInStep)
{
	// THE FIRST QUESTION REFUSES EVERY CHARACTER WITHOUT THE STARTING NODE.
	AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	if (!Self || SecondsInStep <= 0.0f || UCataclysmEating::ReachMetres(Eater) <= 0.0f
		|| UCataclysmSkillEffects::IsDead(Self))
	{
		return;
	}
	SpitAll(Eater);

	// "EACH SECOND YOU EAT": the seconds run whether or not anything is near.
	if (BellyStat(Eater, EatsWithoutAHitStat) > 0.0f)
	{
		Eater->Belly.SecondsTowardJaws += SecondsInStep;
		if (Eater->Belly.SecondsTowardJaws >= 1.0f - UE_KINDA_SMALL_NUMBER)
		{
			Eater->Belly.SecondsTowardJaws = 0.0f;
			EatAroundWithoutAHit(Eater);
		}
	}

	// DRAWN BREATH MOVES THEM EVERY FRAME, and asks for the next one for as long as there is a speed.
	DrawOnNextFrame(Eater);
}

void UCataclysmBelly::DrawOnNextFrame(UCataclysmAbilitySystemComponent* Eater)
{
	UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	if (!World || Eater->Belly.bDrawsNextFrame || MealsHeld(Eater) <= 0 || BellyStat(Eater, DrawsPreyStat) <= 0.0f)
	{
		return;
	}
	Eater->Belly.bDrawsNextFrame = true;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Eater, [Eater]
	{
		Eater->Belly.bDrawsNextFrame = false;
		const UWorld* Now = Eater->GetWorld();
		DrawPrey(Eater, Now ? Now->GetDeltaSeconds() : 0.0f);
		DrawOnNextFrame(Eater);
	}));
}

int32 UCataclysmBelly::EatAroundWithoutAHit(UCataclysmAbilitySystemComponent* Eater)
{
	const AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	const float Metres = BellyStat(Eater, EatsWithoutAHitStat);
	int32 Eaten = 0;
	if (Self && Metres > 0.0f)
	{
		for (AActor* Enemy : EnemiesNear(Self, Metres))
		{
			Eaten += UCataclysmEating::EatOutright(Eater, Enemy) ? 1 : 0;
		}
	}
	return Eaten;
}

int32 UCataclysmBelly::SpitAll(UCataclysmAbilitySystemComponent* Eater)
{
	const AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	const float Percent = Self && MealsHeld(Eater) >= MostMeals ? BellyStat(Eater, SpitsAllDamageStat) : 0.0f;
	if (Percent <= 0.0f)
	{
		return 0;
	}
	const TArray<AActor*> Near = EnemiesSeenNear(Self, SpitsAllReachMetres);
	if (Near.IsEmpty())
	{
		return 0;
	}
	// WHERE EACH LANDS, SETTLED BEFORE THE FIRST DOES: one on each of the nearest in turn, and round again.
	TArray<FVector> Landing;
	for (int32 Each = 0; Each < MostMeals; ++Each)
	{
		Landing.Add(Near[Each % Near.Num()]->GetActorLocation());
	}
	Eater->Belly.Meals.Reset();
	TMap<const AActor*, int32> Struck;
	int32 Landed = 0;
	for (const FVector& Where : Landing)
	{
		Landed += Splash(Eater, Where, Percent, TEXT("All of It"), &Struck);
	}
	return Landed;
}

int32 UCataclysmBelly::DrawPrey(UCataclysmAbilitySystemComponent* Eater, float Seconds)
{
	AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	const float PerSecond = Self && Seconds > 0.0f ? BellyStat(Eater, DrawsPreyStat) : 0.0f;
	if (PerSecond <= 0.0f)
	{
		return 0;
	}
	// A STEADY PULL LIKE THAT OF GROUND THAT DRAWS ENEMIES (`ACataclysmGroundZone::PullStep`), so Inversion turns it round and
	// it counts as moving an enemy.
	const bool bAway = UCataclysmEnemyMoves::TurnsPullsRound(Self);
	int32 Moved = 0;
	for (AActor* Enemy : EnemiesNear(Self, DrawsPreyWithinMetres))
	{
		bool bStopped = false;
		const FVector Stood = Enemy->GetActorLocation();
		if (!IsBelowTheLimit(Eater, Enemy)
			|| !UCataclysmSkillEffects::MoveSteadily(Self, Enemy, Self->GetActorLocation(),
													 PerSecond * Seconds * UCataclysmNova::CentimetresPerMetre, bAway, bStopped))
		{
			continue;
		}
		if (FVector::Dist2D(Stood, Enemy->GetActorLocation()) > 0.0)
		{
			if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy))
			{
				Creature->NoteDisplaced();
			}
			++Moved;
		}
		UCataclysmSkillEffects::NoteSteadyMove(Self, Enemy, bAway, bStopped);
	}
	return Moved;
}

void UCataclysmBelly::NoteHungerTookHealth(UCataclysmAbilitySystemComponent* Eater, float Seconds)
{
	if (!Eater || Seconds <= 0.0f)
	{
		return;
	}
	Eater->Belly.SecondsTowardHungerDigest += Seconds;
	if (Eater->Belly.SecondsTowardHungerDigest >= 1.0f - UE_KINDA_SMALL_NUMBER)
	{
		Eater->Belly.SecondsTowardHungerDigest = 0.0f;
		NoteDigested(Eater, 1);
	}
}

void UCataclysmBelly::DealDigestDamage(const UCataclysmAbilitySystemComponent* Eater)
{
	const float Percent = BellyStat(Eater, DigestDamageStat);
	if (Percent > 0.0f)
	{
		UCataclysmNova::ReleaseAround(
			Eater->GetAvatarActor(),
			OfWeaponDamage(Eater, Percent),
			DigestDamageMetres, TEXT("Bile"));
	}
}

float UCataclysmBelly::SecondsSinceDigested(const UCataclysmAbilitySystemComponent* Eater)
{
	const UWorld* World = Eater ? Eater->GetWorld() : nullptr;
	return World && Eater->Belly.LastDigestedAtSeconds >= 0.0
		? static_cast<float>(FMath::Max(0.0, World->GetTimeSeconds() - Eater->Belly.LastDigestedAtSeconds))
		: -1.0f;
}

FString UCataclysmBelly::DisplayLine(const UCataclysmAbilitySystemComponent* Holder)
{
	if (BellyStat(Holder, MealSecondsStat) <= 0.0f)
	{
		return FString();
	}
	const TArray<FCataclysmMeal>& Meals = Holder->Belly.Meals;
	if (Meals.IsEmpty())
	{
		return FString::Printf(TEXT("Belly: 0 of %d"), MostMeals);
	}
	float Next = Meals[0].SecondsLeft;
	for (const FCataclysmMeal& Each : Meals)
	{
		Next = FMath::Min(Next, Each.SecondsLeft);
	}
	return FString::Printf(TEXT("Belly: %d of %d, next digested in %.1f s"), Meals.Num(), MostMeals, FMath::Max(0.0f, Next));
}
