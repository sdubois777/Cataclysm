// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMawPrey.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmBelly.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmEating.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

const TCHAR* UCataclysmMawPrey::PulledIsEatenSecondsStat = TEXT("pulled_enemies_are_eaten_seconds");
const TCHAR* UCataclysmMawPrey::EatsTheDeadStat = TEXT("eats_the_dead_within_metres");
const TCHAR* UCataclysmMawPrey::EatenPerReadyStat = TEXT("enemies_eaten_per_skills_ready");
const TCHAR* UCataclysmMawPrey::RefusesTheRemovedSecondsStat = TEXT("eating_removes_oldest_debuff_seconds");
const TCHAR* UCataclysmMawPrey::BossPercentPerBiteStat = TEXT("boss_health_percent_per_bite");
const TCHAR* UCataclysmMawPrey::GnawPercentStat = TEXT("gnaw_percent_of_maximum_health");
const TCHAR* UCataclysmMawPrey::HoldsTheOthersSecondsStat = TEXT("eating_an_elite_holds_others_seconds");
const TCHAR* UCataclysmMawPrey::EatsWhereAMoveEndsStat = TEXT("eats_where_a_move_ends_within_metres");
const TCHAR* UCataclysmMawPrey::WalksThroughEnemiesStat = TEXT("walks_through_enemies");
const TCHAR* UCataclysmMawPrey::EatsWhoHitsStat = TEXT("eats_who_hits_within_metres");
const TCHAR* UCataclysmMawPrey::MealStopsAHitEverySecondsStat = TEXT("meal_stops_a_large_hit_every_seconds");
const TCHAR* UCataclysmMawPrey::MouthSecondsStat = TEXT("area_skills_open_mouths_seconds");
const TCHAR* UCataclysmMawPrey::FullBarBiteStat = TEXT("full_fervour_bite_weapon_damage");
const TCHAR* UCataclysmMawPrey::SwallowedPercentStat = TEXT("hit_damage_swallowed_percent");

namespace
{
	/** One of the stats above, for a character with nothing in hand. */
	float MawPreyStat(const UCataclysmAbilitySystemComponent* Eater, const TCHAR* Stat)
	{
		return Eater ? Eater->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f) : 0.0f;
	}

	/** The enemies within this many metres of a place. */
	TArray<AActor*> MawPreyAround(AActor* Self, const FVector& Where, float Metres)
	{
		return UCataclysmTargeting::FindEnemiesInSphere(Self->GetWorld(), Self, Where,
														Metres * UCataclysmNova::CentimetresPerMetre);
	}

	/** Eat everything there that is below the limit. */
	int32 MawPreyEatAround(UCataclysmAbilitySystemComponent* Eater, const FVector& Where, float Metres, float LimitMore)
	{
		int32 Eaten = 0;
		for (AActor* Enemy : MawPreyAround(Eater->GetAvatarActor(), Where, Metres))
		{
			Eaten += UCataclysmEating::EatOutright(Eater, Enemy, LimitMore) ? 1 : 0;
		}
		return Eaten;
	}

	/** `Enemy` when it is Elite or stronger, or null. */
	const ACataclysmEnemyCharacter* MawPreyLarge(const AActor* Enemy)
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
		return Creature && Creature->RarityStep >= UCataclysmEating::EliteRung ? Creature : nullptr;
	}

	double MawPreyNow(const UCataclysmAbilitySystemComponent* Eater)
	{
		const UWorld* World = Eater ? Eater->GetWorld() : nullptr;
		return World ? World->GetTimeSeconds() : 0.0;
	}

	/** A hit of `Attacker`'s has just been turned aside. See `UCataclysmMawPrey::TurnedAHitOf`. */
	void MawPreyNoteTurned(UCataclysmAbilitySystemComponent* Struck, const AActor* Attacker)
	{
		Struck->MawPrey.TurnedHitOf = Attacker;
		Struck->MawPrey.TurnedAtSeconds = MawPreyNow(Struck);
	}
}

void UCataclysmMawPrey::NotePulled(AActor* Puller, AActor* Enemy)
{
	UCataclysmAbilitySystemComponent* Eater = Cast<UCataclysmAbilitySystemComponent>(
		UCataclysmTargeting::AbilitySystemOf(UCataclysmCombatEvents::AttackerOf(Puller)));
	const float Seconds = MawPreyStat(Eater, PulledIsEatenSecondsStat);
	if (Seconds <= 0.0f || !UCataclysmEating::CanBeEaten(Enemy))
	{
		return;
	}
	const double Until = MawPreyNow(Eater) + Seconds;
	for (FCataclysmPulledPrey& Each : Eater->MawPrey.Pulled)
	{
		if (Each.Enemy.Get() == Enemy)
		{
			Each.UntilSeconds = Until;
			return;
		}
	}
	// EATEN BY THE NEXT STEP AND NOT HERE, because the skill that pulls may still be going through those it moves.
	Eater->MawPrey.Pulled.Add({Enemy, Until});
}

bool UCataclysmMawPrey::IsPulled(const UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy)
{
	const double Now = MawPreyNow(Eater);
	return Eater && Enemy && Eater->MawPrey.Pulled.ContainsByPredicate([Enemy, Now](const FCataclysmPulledPrey& Each)
																	   { return Each.Enemy.Get() == Enemy && Each.UntilSeconds >= Now; });
}

bool UCataclysmMawPrey::EatsTheDead(const UCataclysmAbilitySystemComponent* Eater, const AActor* Dead)
{
	const float Metres = MawPreyStat(Eater, EatsTheDeadStat);
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Dead);
	const AActor* Self = Metres > 0.0f && Creature ? Eater->GetAvatarActor() : nullptr;
	return Self && !Creature->IsBoss() && UCataclysmTeams::AttitudeBetween(Self, Dead) == ETeamAttitude::Hostile
		&& UCataclysmTargeting::MetresBetween(Self, Dead) <= Metres;
}

int32 UCataclysmMawPrey::NoteHealthTaken(UCataclysmAbilitySystemComponent* Eater, const AActor* Struck, float Damage)
{
	const ACataclysmEnemyCharacter* Boss = Cast<ACataclysmEnemyCharacter>(Struck);
	const float Percent = Damage > 0.0f && Boss && Boss->IsBoss() ? MawPreyStat(Eater, BossPercentPerBiteStat) : 0.0f;
	UCataclysmAbilitySystemComponent* Theirs =
		Percent > 0.0f ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Struck)) : nullptr;
	const float PerBite = Theirs
		? Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Percent / 100.0f
		: 0.0f;
	// NO MORE THAN ITS HEALTH CAN LOSE: the Psyker is held at 31% until it falls, and what goes past that takes nothing.
	const float Taken = PerBite > 0.0f
		? FMath::Min(Damage,
					 Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) - Boss->HealthItCannotFallBelow())
		: 0.0f;
	if (Taken <= 0.0f)
	{
		return 0;
	}

	TArray<FCataclysmBossBites>& Bosses = Eater->MawPrey.Bosses;
	Bosses.RemoveAll([](const FCataclysmBossBites& Each) { return !Each.Boss.IsValid(); });
	FCataclysmBossBites* Found = Bosses.FindByPredicate([Struck](const FCataclysmBossBites& Each)
														{ return Each.Boss.Get() == Struck; });
	if (!Found)
	{
		Found = &Bosses.AddDefaulted_GetRef();
		Found->Boss = Struck;
	}
	Found->Taken += Taken;

	// TWENTY AT THE MOST FOR ONE BOSS, which is its whole health: one that heals gives no more. COUNTED BEFORE ANYTHING IS PAID,
	// because what a bite sets off may take more health from the same Boss.
	const int32 Most = FMath::RoundToInt32(100.0f / Percent);
	const int32 New =
		FMath::Max(0, FMath::Min(Most, FMath::FloorToInt32(Found->Taken / PerBite + UE_KINDA_SMALL_NUMBER)) - Found->Bites);
	Found->Bites += New;
	// THE HIT'S OWN RESULT IS PUT BACK AFTER THEM, as `NoteHit` does: a full belly digests at once, and Bile may strike this Boss.
	const FCataclysmDamageResult OfTheHit = Theirs->GetLastResolvedHit();
	ON_SCOPE_EXIT
	{
		if (New > 0)
		{
			Theirs->RecordResolvedHit(OfTheHit);
		}
	};
	for (int32 Each = 0; Each < New; ++Each)
	{
		UCataclysmEating::NoteEatenAs(Eater, Struck, UCataclysmEating::EliteRung);
	}
	return New;
}

void UCataclysmMawPrey::NoteHit(UCataclysmAbilitySystemComponent* Eater, AActor* Struck, float ToHealth,
								const FGameplayTagContainer* SkillTags)
{
	const ACataclysmEnemyCharacter* Large = Eater ? MawPreyLarge(Struck) : nullptr;
	AActor* Self = Large ? Eater->GetAvatarActor() : nullptr;
	UCataclysmAbilitySystemComponent* Theirs =
		Self ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Struck)) : nullptr;
	if (!Theirs || Large->TakesNoDamage() || UCataclysmTargeting::MetresBetween(Self, Struck) > LargePreyMetres)
	{
		return;
	}
	// A SHARE OF IT IS THIS CHARACTER'S OWN DAMAGE, so Withered Touch cuts it. Gnaw's 3% of the enemy's health is not.
	const float Weapon =
		UCataclysmSkillEffects::WeaponDamageOf(Eater) * UCataclysmSkillEffects::KeptUnderWitheredTouch(Self);

	// THE HIT'S OWN RESULT IS PUT BACK AT THE END: whoever dealt it reads the last one on record as its own, and both rules below
	// deal damage to the same enemy inside the hit.
	const FCataclysmDamageResult OfTheHit = Theirs->GetLastResolvedHit();
	ON_SCOPE_EXIT { Theirs->RecordResolvedHit(OfTheHit); };

	// BITE OFF MORE: "At full Fervour your next hit on an Elite or stronger enemy within 3 metres spends all your Fervour and
	// eats that enemy, whatever its health. A Boss takes 1,000% of your weapon damage instead."
	if (const float BossPercent = MawPreyStat(Eater, FullBarBiteStat); BossPercent > 0.0f)
	{
		FCataclysmMawPreyState& State = Eater->MawPrey;
		if (State.bBiteReady || Eater->IsClassResourceFull())
		{
			// NOT READY BEFORE THE BAR IS WRITTEN, so nothing the spending sets off bites again.
			const bool bPaid = State.bBitePaid;
			State.bBiteReady = false;
			State.bBitePaid = false;
			const float Spent = UCataclysmFervour::SpendAll(Eater);
			if (Spent > 0.0f)
			{
				Eater->NoteFervourSpent(Spent, SkillTags);
				FCataclysmWarFervour::NoteFervourSpentOrDrained(Eater, Spent);
			}
			if (Spent > 0.0f || bPaid)
			{
				if (Large->IsBoss())
				{
					UCataclysmSkillEffects::ApplyDirectDamage(
						Self, Struck, UCataclysmNova::AmountFromWeaponDamage(BossPercent, Weapon),
						FCataclysmHitDelivery::NotAHit(FName(TEXT("Bite Off More"))));
				}
				else
				{
					// THE HIT EATS IT, WHATEVER IT LEAVES: the request every hit leaves, for more than all of its health.
					Theirs->Eating.Asked.By = Self;
					Theirs->Eating.Asked.BelowPercent = 101.0f;
				}
			}
		}
	}

	// GNAW: "also take 3% of its maximum health, up to 100% of your weapon damage, at most once a second". One clock for the
	// character. Not a hit. NOT WHEN THIS HIT EATS THE ENEMY ANYWAY: this is before the hit's own damage is written, so Gnaw would
	// kill it first and take the meal away.
	const float Whole = FMath::Max(1.0f, Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
	const float LeftPercent =
		100.0f * (Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) - ToHealth) / Whole;
	if (Theirs->Eating.Asked.By.Get() == Self && LeftPercent < Theirs->Eating.Asked.BelowPercent)
	{
		return;
	}
	const FName Clock(GnawPercentStat);
	if (const float Percent = MawPreyStat(Eater, GnawPercentStat); Percent > 0.0f && !Eater->TriggerCoolingDown(Clock))
	{
		Eater->StartWait(Clock, GnawEverySeconds);
		const float OfItsHealth = Whole * Percent / 100.0f;
		UCataclysmSkillEffects::ApplyDirectDamage(
			Self, Struck,
			FMath::Min(OfItsHealth, UCataclysmNova::AmountFromWeaponDamage(GnawMostWeaponPercent, Weapon)),
			FCataclysmHitDelivery::NotAHit(FName(TEXT("Gnaw"))));
	}
}

void UCataclysmMawPrey::NoteEaten(UCataclysmAbilitySystemComponent* Eater, const AActor* Enemy)
{
	AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	if (!Self)
	{
		return;
	}
	// SWALLOWED PAIN: "Each enemy you eat removes what is left of it." Only what that choice put off.
	Eater->ForgetSwallowedDamage();

	// IRON STOMACH.
	if (const float Seconds = MawPreyStat(Eater, RefusesTheRemovedSecondsStat); Seconds > 0.0f)
	{
		FGameplayTagContainer Removed;
		if (UCataclysmDebuffs::RemoveTheOldest(Eater, &Removed))
		{
			TArray<FCataclysmRefusedEffect>& Refused = Eater->MawPrey.Refused;
			const double Now = MawPreyNow(Eater);
			Refused.RemoveAll([Now](const FCataclysmRefusedEffect& Each) { return Each.UntilSeconds <= Now; });
			for (const FGameplayTag& Each : Removed)
			{
				Refused.Add({Each, Now + Seconds});
			}
		}
	}

	// THEY WATCHED.
	const float Held = MawPreyLarge(Enemy) ? MawPreyStat(Eater, HoldsTheOthersSecondsStat) : 0.0f;
	if (Held > 0.0f)
	{
		for (AActor* Other : MawPreyAround(Self, Self->GetActorLocation(), HoldsTheOthersMetres))
		{
			const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Other);
			if (Other != Enemy && !(Creature && Creature->IsBoss()))
			{
				UCataclysmSkillEffects::ApplyPin(Self, Other, Held);
			}
		}
	}

	// FIVE COURSES.
	if (const int32 Every = FMath::RoundToInt32(MawPreyStat(Eater, EatenPerReadyStat)); Every > 0)
	{
		if (++Eater->MawPrey.EatenTowardReady >= Every)
		{
			Eater->MawPrey.EatenTowardReady = 0;
			Eater->MakeSkillsReadyButTheUltimate();
		}
	}
}

int32 UCataclysmMawPrey::NoteMovementSkillEnded(UCataclysmAbilitySystemComponent* Eater)
{
	const AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	const float Metres = Self ? MawPreyStat(Eater, EatsWhereAMoveEndsStat) : 0.0f;
	return Metres > 0.0f ? MawPreyEatAround(Eater, Self->GetActorLocation(), Metres, MoveEndLimitMore) : 0;
}

void UCataclysmMawPrey::OpenMouths(AActor* Striker, const TArray<FVector>& Centres, const FGameplayTagContainer& SkillTags)
{
	UCataclysmAbilitySystemComponent* Eater =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Striker));
	const float Seconds = Eater ? UCataclysmAreaStrikes::StatOf(Striker, MouthSecondsStat, SkillTags) : 0.0f;
	if (Seconds <= 0.0f)
	{
		return;
	}
	const double Now = MawPreyNow(Eater);
	for (const FVector& Centre : Centres)
	{
		// ONE THAT IS OPEN THERE ALREADY STAYS OPEN LONGER, so a skill that strikes one place many times leaves one.
		FCataclysmGroundMouth* Mouth = Eater->MawPrey.Mouths.FindByPredicate(
			[&Centre](const FCataclysmGroundMouth& Each) { return FVector::Dist2D(Each.Centre, Centre) <= 50.0; });
		if (!Mouth)
		{
			Mouth = &Eater->MawPrey.Mouths.AddDefaulted_GetRef();
			Mouth->Centre = Centre;
		}
		Mouth->UntilSeconds = Now + Seconds;
		if (Mouth->DrawnUntilSeconds <= Now + Seconds / 2.0)
		{
			Mouth->DrawnUntilSeconds = Now + Seconds;
			ACataclysmGroundZone::SpawnSeen(Striker, Centre, MouthMetres * UCataclysmNova::CentimetresPerMetre, Seconds,
											FName(TEXT("Void")));
		}
	}
}

void UCataclysmMawPrey::Step(UCataclysmAbilitySystemComponent* Eater)
{
	AActor* Self = Eater ? Eater->GetAvatarActor() : nullptr;
	if (!Self)
	{
		return;
	}
	FCataclysmMawPreyState& State = Eater->MawPrey;
	const double Now = MawPreyNow(Eater);

	// LEAN: "While your belly is empty you pass through enemies." When it ends inside an enemy's body the character walks out of
	// it first, so nobody is caught in one.
	if (ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(Self))
	{
		const bool bWalks = MawPreyStat(Eater, WalksThroughEnemiesStat) > 0.0f
			|| (State.bWalksThrough
				&& !UCataclysmTargeting::FindEnemiesInSphere(Self->GetWorld(), Self, Self->GetActorLocation(),
															 Self->GetSimpleCollisionRadius()).IsEmpty());
		if (bWalks != State.bWalksThrough)
		{
			State.bWalksThrough = bWalks;
			Body->SetWalksThroughHostiles(bWalks);
		}
	}

	// LONG TONGUE. FROM A COPY, because eating one may set off a pull.
	if (!State.Pulled.IsEmpty())
	{
		State.Pulled.RemoveAll([Now](const FCataclysmPulledPrey& Each)
							   { return !Each.Enemy.IsValid() || Each.UntilSeconds < Now; });
		for (const FCataclysmPulledPrey& Each : TArray<FCataclysmPulledPrey>(State.Pulled))
		{
			UCataclysmEating::EatOutright(Eater, Each.Enemy.Get());
		}
	}

	// MOUTH IN THE GROUND, the same way.
	if (!State.Mouths.IsEmpty())
	{
		State.Mouths.RemoveAll([Now](const FCataclysmGroundMouth& Each) { return Each.UntilSeconds < Now; });
		for (const FCataclysmGroundMouth& Each : TArray<FCataclysmGroundMouth>(State.Mouths))
		{
			MawPreyEatAround(Eater, Each.Centre, MouthMetres, 0.0f);
		}
	}
}

bool UCataclysmMawPrey::TurnsTheHitAside(UCataclysmAbilitySystemComponent* Struck, AActor* Attacker, float WouldTake,
										 float MaximumHealth)
{
	const AActor* Self = Struck ? Struck->GetAvatarActor() : nullptr;
	if (!Self)
	{
		return false;
	}
	// EAT THE HAND FIRST, which costs no meal: "When an enemy below your eating limit hits you from within 3 metres, the hit does
	// nothing and you eat that enemy."
	if (const float Metres = MawPreyStat(Struck, EatsWhoHitsStat); Metres > 0.0f && Attacker
		&& UCataclysmTargeting::MetresBetween(Self, Attacker) <= Metres && UCataclysmEating::EatOutright(Struck, Attacker))
	{
		MawPreyNoteTurned(Struck, Attacker);
		return true;
	}

	// SOMETHING IN THE WAY: "A hit that would take more than 10% of your maximum health destroys your newest meal instead and does
	// nothing to you, at most once every 4 seconds." A meal destroyed is not digested.
	const FName Clock(MealStopsAHitEverySecondsStat);
	const float Every = MaximumHealth > 0.0f && WouldTake > MaximumHealth * StoppedHitMostHealthPercent / 100.0f
			&& UCataclysmBelly::MealsHeld(Struck) > 0
		? MawPreyStat(Struck, MealStopsAHitEverySecondsStat)
		: 0.0f;
	FCataclysmMeal Destroyed;
	if (Every <= 0.0f || Struck->TriggerCoolingDown(Clock) || !UCataclysmBelly::TakeNewest(Struck, Destroyed))
	{
		return false;
	}
	Struck->StartWait(Clock, Every);
	MawPreyNoteTurned(Struck, Attacker);
	return true;
}

bool UCataclysmMawPrey::TurnedAHitOf(const AActor* Who, const AActor* Attacker)
{
	const UCataclysmAbilitySystemComponent* Holder =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
	return Holder && Attacker && Holder->MawPrey.TurnedAtSeconds >= 0.0 && Holder->MawPrey.TurnedHitOf == Attacker
		&& Holder->MawPrey.TurnedAtSeconds == MawPreyNow(Holder);
}

bool UCataclysmMawPrey::RefusesTheEffect(const AActor* Who, const FGameplayTag& Effect)
{
	const UCataclysmAbilitySystemComponent* Holder =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
	if (!Holder || Holder->MawPrey.Refused.IsEmpty())
	{
		return false;
	}
	const double Now = MawPreyNow(Holder);
	return Holder->MawPrey.Refused.ContainsByPredicate([&Effect, Now](const FCataclysmRefusedEffect& Each)
													   { return Each.Effect == Effect && Each.UntilSeconds > Now; });
}

float UCataclysmMawPrey::ShareSwallowed(const UCataclysmAbilitySystemComponent* Struck, float ToHealth)
{
	return ToHealth > 0.0f
		? ToHealth * FMath::Clamp(MawPreyStat(Struck, SwallowedPercentStat), 0.0f, 100.0f) / 100.0f
		: 0.0f;
}

void UCataclysmMawPrey::NoteFervourFull(UCataclysmAbilitySystemComponent* Eater)
{
	if (MawPreyStat(Eater, FullBarBiteStat) > 0.0f)
	{
		Eater->MawPrey.bBiteReady = true;
	}
}

void UCataclysmMawPrey::NoteFervourSpentByTheAttack(UCataclysmAbilitySystemComponent* Eater, float Spent)
{
	if (Eater && Spent > 0.0f && Eater->MawPrey.bBiteReady)
	{
		Eater->MawPrey.bBitePaid = true;
	}
}

void UCataclysmMawPrey::NoteAttackEnded(UCataclysmAbilitySystemComponent* Eater)
{
	if (Eater && Eater->MawPrey.bBitePaid)
	{
		Eater->MawPrey.bBitePaid = false;
		Eater->MawPrey.bBiteReady = false;
	}
}

FString UCataclysmMawPrey::DisplayLine(const UCataclysmAbilitySystemComponent* Holder)
{
	return Holder && Holder->MawPrey.bBiteReady && MawPreyStat(Holder, FullBarBiteStat) > 0.0f
		? FString(TEXT("Bite ready"))
		: FString();
}

void UCataclysmMawPrey::Clear(UCataclysmAbilitySystemComponent* Eater)
{
	if (!Eater)
	{
		return;
	}
	if (ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(Eater->GetAvatarActor());
		Body && Eater->MawPrey.bWalksThrough)
	{
		Body->SetWalksThroughHostiles(false);
	}
	Eater->MawPrey = FCataclysmMawPreyState();
}
