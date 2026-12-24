// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMadnessFear.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"

const TCHAR* UCataclysmMadnessFear::ParanoiaMetresStat = TEXT("frightened_enemy_frightens_others_within_metres");
const TCHAR* UCataclysmMadnessFear::TerrorSecondsStat = TEXT("critical_strike_on_a_mad_enemy_frightens_for_seconds");
const TCHAR* UCataclysmMadnessFear::FearBecomesMadnessStat = TEXT("hit_turns_fear_into_madness");
const TCHAR* UCataclysmMadnessFear::SlipAwaySecondsStat = TEXT("movement_skill_frightens_for_seconds");
const TCHAR* UCataclysmMadnessFear::FallPerSecondStat = TEXT("full_fervour_falls_per_second");
const TCHAR* UCataclysmMadnessFear::RunWeaponPercentStat = TEXT("frightens_instead_of_maddening_weapon_percent");
const TCHAR* UCataclysmMadnessFear::UnnoticedSecondsStat = TEXT("unnoticed_near_a_mad_enemy_after_seconds");

namespace
{
	float FearNow(const UCataclysmAbilitySystemComponent* System)
	{
		const UWorld* World = System ? System->GetWorld() : nullptr;
		return World ? World->GetTimeSeconds() : 0.0f;
	}

	UCataclysmAbilitySystemComponent* FearSystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}
}

const TArray<const TCHAR*>& UCataclysmMadnessFear::Stats()
{
	static const TArray<const TCHAR*> All = {ParanoiaMetresStat, TerrorSecondsStat, FearBecomesMadnessStat, SlipAwaySecondsStat,
											 FallPerSecondStat, RunWeaponPercentStat, UnnoticedSecondsStat};
	return All;
}

float UCataclysmMadnessFear::FearLeftOn(const AActor* Enemy)
{
	float Left = 0.0f;
	if (const UCataclysmAbilitySystemComponent* const Theirs = UCataclysmFear::IsFeared(Enemy) ? FearSystemOf(Enemy) : nullptr)
	{
		for (const float Each : Theirs->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(UCataclysmFear::FearedTag()))))
		{
			Left = FMath::Max(Left, Each);
		}
	}
	return Left;
}

bool UCataclysmMadnessFear::FrightenForExactly(AActor* Self, AActor* Enemy, float Seconds, const FVector& From,
											   bool bDrawsIn, const AActor* DrawnTo)
{
	// WHAT GEAR WOULD ADD TO THE SECONDS IS TAKEN OUT BEFOREHAND.
	const float WouldLast =
		Seconds > 0.0f ? UCataclysmSkillEffects::SecondsLaidOn(Self, Enemy, UCataclysmFear::FearedTag(), Seconds) : 0.0f;
	return WouldLast > 0.0f
		&& UCataclysmFear::ApplyFear(Self, Enemy, Seconds * FMath::Min(1.0f, Seconds / WouldLast), From, bDrawsIn, DrawnTo);
}

void UCataclysmMadnessFear::NoteFrightened(UCataclysmAbilitySystemComponent* Author, AActor* Enemy)
{
	if (!Author || !Enemy)
	{
		return;
	}
	TArray<FCataclysmMadnessFearState::FFrightened>& Known = Author->MadnessFear.Frightened;
	FCataclysmMadnessFearState::FFrightened* Its =
		Known.FindByPredicate([Enemy](const FCataclysmMadnessFearState::FFrightened& Each) { return Each.Enemy == Enemy; });
	if (!Its)
	{
		Its = &Known.AddDefaulted_GetRef();
		Its->Enemy = Enemy;
	}
	Its->HurtsAgainAtSeconds = FearNow(Author) + RunHurtsFirstAfterSeconds;
}

void UCataclysmMadnessFear::NoteMovementSkill(UCataclysmAbilitySystemComponent* Author)
{
	AActor* const Self = Author ? Author->GetAvatarActor() : nullptr;
	const float Seconds = UCataclysmMadness::StatOf(Author, SlipAwaySecondsStat);
	if (!Self || Seconds <= 0.0f)
	{
		return;
	}
	const FVector Left = Self->GetActorLocation();
	for (AActor* const Each : UCataclysmDebuffs::EnemiesNearStrongestFirst(Self, Self, SlipAwayWithinMetres * 100.0f))
	{
		UCataclysmFear::ApplyFear(Self, Each, Seconds, Left);
	}
}

bool UCataclysmMadnessFear::HearsHits(const UCataclysmAbilitySystemComponent* Hitter)
{
	return UCataclysmMadness::StatOf(Hitter, FearBecomesMadnessStat) > 0.0f
		|| UCataclysmMadness::StatOf(Hitter, TerrorSecondsStat) > 0.0f;
}

void UCataclysmMadnessFear::AfterHits(UCataclysmAbilitySystemComponent* Hitter, const FCataclysmMadnessSpreadState& State)
{
	AActor* const Self = Hitter ? Hitter->GetAvatarActor() : nullptr;
	if (!Self)
	{
		return;
	}
	if (UCataclysmMadness::StatOf(Hitter, FearBecomesMadnessStat) > 0.0f)
	{
		for (const FCataclysmMadnessSpreadState::FHit& Hit : State.Hits)
		{
			AActor* const Enemy = Hit.bWasFrightened ? Hit.Struck.Get() : nullptr;
			const float Left = Enemy && !UCataclysmSkillEffects::IsDead(Enemy) ? FearLeftOn(Enemy) : 0.0f;
			// ONE THAT NO MADNESS REACHES KEEPS ITS FEAR.
			if (Left <= 0.0f || UCataclysmSkillTemplate::IsImmuneTo(Enemy, TEXT("Madness")))
			{
				continue;
			}
			UCataclysmSkillEffects::RemoveEffectsGranting(Enemy, UCataclysmFear::FearedTag());
			const FCataclysmMadnessCause Because(Hit.SkillRow);
			UCataclysmSkillEffects::MaddenPastTheWindow(Self, Enemy, Left, /*bOpensTheWindow=*/false);
		}
	}
	if (const float Seconds = UCataclysmMadness::StatOf(Hitter, TerrorSecondsStat); Seconds > 0.0f)
	{
		for (const FCataclysmMadnessSpreadState::FHit& Hit : State.Hits)
		{
			const AActor* const Struck = Hit.bWasMad && Hit.bCritical ? Hit.Struck.Get() : nullptr;
			if (!Struck)
			{
				continue;
			}
			for (AActor* const Near : UCataclysmNeighbours::Around(Self, Struck, TerrorWithinMetres))
			{
				UCataclysmFear::ApplyFear(Self, Near, Seconds, Self->GetActorLocation());
			}
		}
	}
}

void UCataclysmMadnessFear::Step(AActor* Character)
{
	UCataclysmAbilitySystemComponent* const Author = FearSystemOf(Character);
	if (!Author || !Author->GetSet<UCataclysmClassResourceAttributeSet>())
	{
		return;
	}
	FearSpreadsAndHurts(Author);
	Fall(Author);
}

void UCataclysmMadnessFear::FearSpreadsAndHurts(UCataclysmAbilitySystemComponent* Author)
{
	TArray<FCataclysmMadnessFearState::FFrightened>& Known = Author->MadnessFear.Frightened;
	Known.RemoveAll([Author](const FCataclysmMadnessFearState::FFrightened& Each)
	{
		const AActor* const Enemy = Each.Enemy.Get();
		const UCataclysmAbilitySystemComponent* const Theirs = FearSystemOf(Enemy);
		return !Theirs || UCataclysmSkillEffects::IsDead(Enemy) || !UCataclysmFear::IsFeared(Enemy)
			|| Theirs->Madness.FrightenedBy.Get() != Author;
	});
	if (Known.IsEmpty())
	{
		return;
	}
	AActor* const Self = Author->GetAvatarActor();
	if (UCataclysmMadness::StatOf(Author, ParanoiaMetresStat) > 0.0f)
	{
		// THOSE FRIGHTENED BEFORE THIS STEP. One frightened in it passes its fear on in the next.
		const TArray<FCataclysmMadnessFearState::FFrightened> Before = Known;
		for (const FCataclysmMadnessFearState::FFrightened& Each : Before)
		{
			const AActor* const Enemy = Each.Enemy.Get();
			const float Left = FearLeftOn(Enemy);
			FVector From = Self->GetActorLocation();
			UCataclysmFear::FleeSourceOf(Enemy, From);
			// A FEAR THAT DRAWS ITS ENEMY IN IS PASSED ON AS ONE (Dread Whisper's enchantment), as `PassTheControlOn` passes it.
			const ACataclysmCharacterBase* const Feared = Cast<ACataclysmCharacterBase>(Enemy);
			const bool bDrawsIn = Feared && Feared->bFearDrawsIn;
			const AActor* const DrawnTo = bDrawsIn ? Feared->FearDrawnTo.Get() : nullptr;
			for (AActor* const Near :
				 UCataclysmNeighbours::Around(Self, Enemy, UCataclysmMadness::StatOf(Author, ParanoiaMetresStat, Enemy)))
			{
				if (!UCataclysmFear::IsFeared(Near))
				{
					FrightenForExactly(Self, Near, Left, From, bDrawsIn, DrawnTo);
				}
			}
		}
	}
	const float Now = FearNow(Author);
	TArray<AActor*> Hurt;
	for (FCataclysmMadnessFearState::FFrightened& Each : Known)
	{
		if (Now >= Each.HurtsAgainAtSeconds)
		{
			Each.HurtsAgainAtSeconds += 1.0f;
			Hurt.Add(Each.Enemy.Get());
		}
	}
	for (AActor* const Enemy : Hurt)
	{
		// A DEATH HERE MAY CHANGE THE LIST, so it is walked apart from it.
		const float Percent = UCataclysmMadness::StatOf(Author, RunWeaponPercentStat, Enemy);
		if (Percent > 0.0f && !UCataclysmSkillEffects::IsDead(Enemy))
		{
			UCataclysmSkillEffects::ApplyDirectDamage(
				Self, Enemy,
				UCataclysmNova::AmountFromWeaponDamage(Percent, UCataclysmSkillEffects::WeaponDamageOf(Author))
					* UCataclysmSkillEffects::KeptUnderWitheredTouch(Self),
				FCataclysmHitDelivery::NotAHit(FName(TEXT("Run"))));
		}
	}
}

bool UCataclysmMadnessFear::Falls(const UCataclysmAbilitySystemComponent* Author)
{
	return UCataclysmMadness::StatOf(Author, FallPerSecondStat) > 0.0f;
}

bool UCataclysmMadnessFear::IsFalling(const UAbilitySystemComponent* System)
{
	const UCataclysmAbilitySystemComponent* const Author = Cast<UCataclysmAbilitySystemComponent>(System);
	return Author && Author->MadnessFear.FallBeganAtSeconds >= 0.0f;
}

float UCataclysmMadnessFear::FallTakesIn(float PerSecond, float Seconds)
{
	// 10 IN THE FIRST SECOND, 15 IN THE SECOND, 20 IN THE THIRD: the whole seconds, and the share of the one that runs.
	const float Whole = FMath::FloorToFloat(FMath::Max(0.0f, Seconds));
	return Whole * PerSecond + FallGrowsBy * Whole * (Whole - 1.0f) / 2.0f
		+ (PerSecond + FallGrowsBy * Whole) * (FMath::Max(0.0f, Seconds) - Whole);
}

void UCataclysmMadnessFear::FallsOnceFull(UCataclysmAbilitySystemComponent* Author)
{
	const UCataclysmClassResourceAttributeSet* const Resource =
		Author && !IsFalling(Author) && Falls(Author) ? Author->GetSet<UCataclysmClassResourceAttributeSet>() : nullptr;
	const float Full = Resource ? Resource->MaximumClassResourceAsked() : 0.0f;
	if (Full > 0.0f && Resource->GetClassResource() >= Full - KINDA_SMALL_NUMBER)
	{
		Author->MadnessFear.FallBeganAtSeconds = FearNow(Author);
		Author->MadnessFear.FallHasTaken = 0.0f;
	}
}

void UCataclysmMadnessFear::Fall(UCataclysmAbilitySystemComponent* Author)
{
	FCataclysmMadnessFearState& State = Author->MadnessFear;
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const float PerSecond = UCataclysmMadness::StatOf(Author, FallPerSecondStat);
	const float Now = FearNow(Author);
	float Held = Author->GetNumericAttribute(Pool);
	if (PerSecond <= 0.0f)
	{
		State.FallBeganAtSeconds = -1.0f;
		return;
	}
	FallsOnceFull(Author);
	if (!IsFalling(Author))
	{
		return;
	}
	const float Due = FallTakesIn(PerSecond, Now - State.FallBeganAtSeconds);
	if (const float Takes = FMath::Min(Due - State.FallHasTaken, Held); Takes > 0.0f)
	{
		State.FallHasTaken = Due;
		const FCataclysmFervourSource FervourLogSource(Author, TEXT("falling further in"), /*bPerSecond=*/true);
		Author->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -Takes);
		Held = Author->GetNumericAttribute(Pool);
	}
	if (Held <= KINDA_SMALL_NUMBER)
	{
		State.FallBeganAtSeconds = -1.0f;
		return;
	}

	AActor* const Self = Author->GetAvatarActor();
	for (AActor* const Each : UCataclysmDebuffs::EnemiesNearStrongestFirst(Self, Self, FallMaddensWithinMetres * 100.0f))
	{
		const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Each);
		if (!Creature)
		{
			continue;
		}
		if (Creature->IsBoss())
		{
			// AT MOST ONE STACK A SECOND, WHICH IS ASKED THERE, and only with Broken Mind or Laughing Last.
			UCataclysmMadness::NoteRefused(Self, Each);
			continue;
		}
		if (UCataclysmFear::IsFeared(Each) && !UCataclysmSkillTemplate::IsImmuneTo(Each, TEXT("Madness")))
		{
			// "EVERY ENEMY WITHIN 10 METRES IS MAD": one that is frightened would run and attack nobody.
			UCataclysmSkillEffects::RemoveEffectsGranting(Each, UCataclysmFear::FearedTag());
		}
		if (UCataclysmTeams::IsMaddened(Each))
		{
			UCataclysmSkillEffects::ApplyTagForDuration(Self, Each, UCataclysmTeams::MadnessTag(), FallHoldsSeconds);
		}
		else
		{
			UCataclysmSkillEffects::MaddenPastTheWindow(Self, Each, FallHoldsSeconds, /*bOpensTheWindow=*/true);
		}
	}
}

bool UCataclysmMadnessFear::FrightensInstead(AActor* Instigator, AActor* Target, float Seconds, bool& bOutFrightened)
{
	const UCataclysmAbilitySystemComponent* const Author =
		Cast<ACataclysmEnemyCharacter>(Target) ? UCataclysmMadness::AuthorOf(Instigator) : nullptr;
	AActor* const Self = Author ? Author->GetAvatarActor() : nullptr;
	// "EACH ENEMY YOU WOULD MADDEN": one that no madness reaches, the Reaper for example, is not frightened either.
	if (!Self || UCataclysmMadness::StatOf(Author, RunWeaponPercentStat, Target) <= 0.0f
		|| UCataclysmSkillTemplate::IsImmuneTo(Target, TEXT("Madness")))
	{
		return false;
	}
	bOutFrightened = FrightenForExactly(Self, Target, Seconds, Self->GetActorLocation());
	return true;
}

bool UCataclysmMadnessFear::DoesNotNotice(const AActor* Enemy, const AActor* Candidate)
{
	const UCataclysmAbilitySystemComponent* const Theirs = FearSystemOf(Candidate);
	const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
	// "BOSSES STILL DO, AND SO DO MAD ENEMIES UNLESS YOU HAVE NOT YOU", which is asked beside this.
	if (!Theirs || !Creature || !Theirs->GetSet<UCataclysmClassResourceAttributeSet>() || Creature->IsBoss()
		|| UCataclysmTeams::IsMaddened(Enemy))
	{
		return false;
	}
	const float Within = UCataclysmMadness::StatOf(Theirs, UnnoticedSecondsStat, Enemy);
	const float Since = Within > 0.0f ? UCataclysmMadness::SecondsSinceHitBy(Enemy, Theirs) : 0.0f;
	return Within > 0.0f && (Since < 0.0f || Since >= Within) && UCataclysmMadness::MadEnemiesNear(Candidate) > 0;
}
