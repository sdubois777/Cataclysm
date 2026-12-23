// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMadnessFear.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmTargetCandidates.h"
#include "Engine/World.h"
#include "TimerManager.h"

const TCHAR* UCataclysmMadness::FervourPerMaddenedStat = TEXT("fervour_per_enemy_maddened");
const TCHAR* UCataclysmMadness::FervourPerBlowStat = TEXT("fervour_per_blow_between_enemies");
const TCHAR* UCataclysmMadness::FervourLostPerHitStat = TEXT("fervour_lost_per_enemy_hit");
const TCHAR* UCataclysmMadness::KillMaddensWithinMetresStat = TEXT("killing_hit_maddens_nearest_within_metres");
const TCHAR* UCataclysmMadness::ChanceOnCriticalStrikesStat = TEXT("madness_chance_on_critical_strikes");
const TCHAR* UCataclysmMadness::ManaPerMaddenedStat = TEXT("mana_restored_per_enemy_maddened_percent");
const TCHAR* UCataclysmMadness::HealthPerBlowStat = TEXT("health_restored_per_blow_between_enemies_percent");
const TCHAR* UCataclysmMadness::FervourPerDeathStat = TEXT("fervour_per_death_by_an_enemys_blow");
const TCHAR* UCataclysmMadness::BlowDamageStat = TEXT("enemy_blow_damage");
const TCHAR* UCataclysmMadness::BlowWeaponPercentStat = TEXT("enemy_blow_weapon_percent");
const TCHAR* UCataclysmMadness::AttackSpeedStat = TEXT("mad_enemy_attack_speed");
const TCHAR* UCataclysmMadness::DamageTakenStat = TEXT("mad_enemy_damage_taken");
const TCHAR* UCataclysmMadness::BossStacksStat = TEXT("boss_gains_madness_stacks");
const TCHAR* UCataclysmMadness::ReliefPercentStat = TEXT("madness_end_returns_damage_percent");
const TCHAR* UCataclysmMadness::MobWithinMetresStat = TEXT("mad_blow_draws_enemies_within_metres");
const TCHAR* UCataclysmMadness::LeavesYouAloneStat = TEXT("mad_enemies_do_not_attack_you");
const TCHAR* UCataclysmMadness::CatchingChanceStat = TEXT("mad_blow_madness_chance");
const TCHAR* UCataclysmMadness::PointsWithinMetresStat = TEXT("mad_enemies_attack_your_last_hit_within_metres");
const TCHAR* UCataclysmMadness::FlailingPercentStat = TEXT("mad_blow_also_strikes_near_percent");
const TCHAR* UCataclysmMadness::TurnedInwardStat = TEXT("mad_enemies_strike_themselves");
const TCHAR* UCataclysmMadness::KillsAreYoursStat = TEXT("blows_between_enemies_are_your_kills");

namespace
{
	constexpr float MadnessOneSecond = 1.0f;
	constexpr float MadnessCmPerMetre = 100.0f;

	/** The skill whose hit is maddening now. See `FCataclysmMadnessCause`. */
	FName MadnessCausedBySkillRow;

	/** The blow whose added damage is being dealt now, so that this damage is read as a part of it. */
	const FCataclysmMadnessBlow* MadnessAddingTo = nullptr;

	/** The mad enemy whose blow is striking everybody else near it now (Flailing). */
	const AActor* MadnessFlailing = nullptr;

	/** The enemy whose stacks make it strike itself now. */
	const AActor* MadnessStrikingItself = nullptr;

	UCataclysmAbilitySystemComponent* MadnessSystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	float MadnessNow(const UCataclysmAbilitySystemComponent* System)
	{
		const UWorld* World = System ? System->GetWorld() : nullptr;
		return World ? World->GetTimeSeconds() : 0.0f;
	}

	float MadnessSecondsSince(const UCataclysmAbilitySystemComponent* System, float AtSeconds)
	{
		return AtSeconds < 0.0f || !System || !System->GetWorld() ? -1.0f
																  : FMath::Max(0.0f, MadnessNow(System) - AtSeconds);
	}

	/** An enemy, and not one that fights for somebody. */
	const ACataclysmEnemyCharacter* MadnessEnemy(const AActor* Actor)
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Actor);
		return Creature && !UCataclysmCommand::CommanderOf(Creature) ? Creature : nullptr;
	}

	/** Whose doing the madness of this enemy is, or null when it is not mad or nobody's. */
	UCataclysmAbilitySystemComponent* MadnessAuthorOf(const AActor* Enemy)
	{
		const UCataclysmAbilitySystemComponent* const Theirs =
			MadnessEnemy(Enemy) && UCataclysmTeams::IsMaddened(Enemy) ? MadnessSystemOf(Enemy) : nullptr;
		return Theirs ? Theirs->Madness.MaddenedBy.Get() : nullptr;
	}
}

FCataclysmMadnessCause::FCataclysmMadnessCause(FName SkillRow) : Before(MadnessCausedBySkillRow)
{
	MadnessCausedBySkillRow = SkillRow;
}

FCataclysmMadnessCause::~FCataclysmMadnessCause()
{
	MadnessCausedBySkillRow = Before;
}

const TArray<const TCHAR*>& UCataclysmMadness::Stats()
{
	static const TArray<const TCHAR*> All = {
		FervourPerMaddenedStat, FervourPerBlowStat,	   FervourLostPerHitStat, KillMaddensWithinMetresStat,
		ChanceOnCriticalStrikesStat, ManaPerMaddenedStat, HealthPerBlowStat,	  FervourPerDeathStat,
		BlowDamageStat,			BlowWeaponPercentStat, AttackSpeedStat,		  DamageTakenStat,
		BossStacksStat,			KillsAreYoursStat,	   ReliefPercentStat,	  MobWithinMetresStat,
		LeavesYouAloneStat,		CatchingChanceStat,	   PointsWithinMetresStat, FlailingPercentStat,
		TurnedInwardStat};
	return All;
}

float UCataclysmMadness::StatOf(const UCataclysmAbilitySystemComponent* System, const TCHAR* Stat, const AActor* Enemy)
{
	return System ? System->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f,
										 Enemy ? UCataclysmTargeting::MetresBetween(System->GetAvatarActor(), Enemy) : -1.0f,
										 UCataclysmSkillEffects::IsStaggered(Enemy), Enemy)
				  : 0.0f;
}

UCataclysmAbilitySystemComponent* UCataclysmMadness::AuthorOf(AActor* Instigator)
{
	AActor* const Commander = UCataclysmCommand::TopCommanderOf(Instigator);
	UCataclysmAbilitySystemComponent* const System = MadnessSystemOf(Commander ? Commander : Instigator);
	// NO CLASS RESOURCE MEANS NO PLAYER, which is every ordinary enemy: the Crawling Insanity of one maddens too, and pays
	// nobody.
	return System && System->GetSet<UCataclysmClassResourceAttributeSet>() ? System : nullptr;
}

bool UCataclysmMadness::IsMadOrFrightened(const AActor* Actor)
{
	return UCataclysmTeams::IsMaddened(Actor) || UCataclysmFear::IsFeared(Actor);
}

bool UCataclysmMadness::CanBeMaddened(const AActor* Enemy)
{
	return IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && !UCataclysmFear::RefusedByTheRedirectionRules(Enemy)
		&& !UCataclysmSkillTemplate::IsImmuneTo(Enemy, TEXT("Madness"));
}

int32 UCataclysmMadness::MadEnemiesNear(const AActor* Character)
{
	const ACataclysmCharacterBase* Searcher = Cast<ACataclysmCharacterBase>(Character);
	UCataclysmTargetCandidates* Candidates =
		Searcher ? UCataclysmTargetCandidates::In(Searcher->GetWorld()) : nullptr;
	if (!Candidates)
	{
		return 0;
	}
	TArray<float> Metres;
	TArray<ACataclysmCharacterBase*> Bodies;
	Candidates->HostileActorsWithinMetres(Searcher, Searcher->GetActorLocation(), MadEnemiesNearMetres, Metres, Bodies);
	int32 Mad = 0;
	for (const ACataclysmCharacterBase* Body : Bodies)
	{
		Mad += MadnessEnemy(Body) && UCataclysmTeams::IsMaddened(Body) ? 1 : 0;
	}
	return Mad;
}

FCataclysmMadnessReading UCataclysmMadness::ReadingOf(const AActor* Enemy)
{
	FCataclysmMadnessReading Reading;
	const UCataclysmAbilitySystemComponent* Theirs = MadnessSystemOf(Enemy);
	if (!Theirs)
	{
		return Reading;
	}
	Reading.bMad = UCataclysmTeams::IsMaddened(Enemy);
	Reading.bFrightened = UCataclysmFear::IsFeared(Enemy);
	Reading.SecondsSinceStruckByAnEnemy = MadnessSecondsSince(Theirs, Theirs->Madness.StruckByAnEnemyAtSeconds);
	Reading.SecondsSinceEnded = MadnessSecondsSince(Theirs, Theirs->Madness.EndedAtSeconds);
	Reading.Stacks = Theirs->Madness.Stacks;
	return Reading;
}

float UCataclysmMadness::SecondsSinceMaddened(const UCataclysmAbilitySystemComponent* System)
{
	return System ? MadnessSecondsSince(System, System->Madness.LastMaddenedAtSeconds) : -1.0f;
}

void UCataclysmMadness::WatchTheEnd(UCataclysmAbilitySystemComponent* Theirs)
{
	if (Theirs->Madness.bEndIsWatched)
	{
		return;
	}
	Theirs->Madness.bEndIsWatched = true;
	for (const FGameplayTag& Tag : {UCataclysmTeams::MadnessTag(), UCataclysmFear::FearedTag()})
	{
		if (Tag.IsValid())
		{
			Theirs->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
				.AddWeakLambda(Theirs, [Theirs](const FGameplayTag Ended, int32 Count)
				{
					if (Count <= 0)
					{
						Theirs->Madness.EndedAtSeconds = MadnessNow(Theirs);
						if (Ended == UCataclysmTeams::MadnessTag())
						{
							Relieve(Theirs);
						}
					}
				});
		}
	}
}

void UCataclysmMadness::Relieve(UCataclysmAbilitySystemComponent* Theirs)
{
	const float Dealt = Theirs->Madness.DealtToOthers;
	Theirs->Madness.DealtToOthers = 0.0f;
	UCataclysmAbilitySystemComponent* const Author = Theirs->Madness.MaddenedBy.Get();
	AActor* const Enemy = Theirs->GetAvatarActor();
	const float Takes = Dealt > 0.0f && Author ? Dealt * StatOf(Author, ReliefPercentStat, Enemy) / 100.0f : 0.0f;
	UWorld* const World = Theirs->GetWorld();
	if (Takes <= 0.0f || !World || !Enemy || UCataclysmSkillEffects::IsDead(Enemy))
	{
		return;
	}
	// ON THE NEXT FRAME: this is called while the madness' effect is being taken off, and the damage may kill.
	FCataclysmMadnessBlow Relief;
	Relief.By = Author;
	Relief.SkillRow = Theirs->Madness.SkillRow;
	Relief.Striker = Enemy;
	Relief.Struck = Enemy;
	Relief.bIsRelief = true;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Theirs, [Relief, Takes]()
	{
		AActor* const Relieved = Relief.Struck.Get();
		if (!Relieved || UCataclysmSkillEffects::IsDead(Relieved))
		{
			return;
		}
		// "HALF OF THE DAMAGE ITS OWN BLOWS DEALT": the figure is what the others lost, so no armour of its own takes from it.
		FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::NotAHit(FName(TEXT("Sweet Relief")));
		Delivery.bCannotBeMitigated = true;
		const TGuardValue<const FCataclysmMadnessBlow*> Adding(MadnessAddingTo, &Relief);
		UCataclysmSkillEffects::ApplyDirectDamage(Relieved, Relieved, Takes, Delivery);
	}));
}

void UCataclysmMadness::NoteEnemyHit(AActor* Striker, AActor* Struck)
{
	UCataclysmAbilitySystemComponent* const Theirs = MadnessEnemy(Struck) ? MadnessSystemOf(Striker) : nullptr;
	if (Theirs && Theirs->GetSet<UCataclysmClassResourceAttributeSet>())
	{
		Theirs->Madness.LastEnemyHit = Struck;
		if (UCataclysmAbilitySystemComponent* const Its = MadnessSystemOf(Struck))
		{
			FCataclysmMadnessState::FHitBy& Hit = Its->Madness.HitBy.FindOrAdd(Theirs);
			Hit.bWasTheFirst = Hit.LastAtSeconds < 0.0f;
			Hit.LastAtSeconds = MadnessNow(Its);
		}
	}
}

float UCataclysmMadness::SecondsSinceHitBy(const AActor* Enemy, const UCataclysmAbilitySystemComponent* By)
{
	const UCataclysmAbilitySystemComponent* const Its = MadnessSystemOf(Enemy);
	const FCataclysmMadnessState::FHitBy* const Hit = Its ? Its->Madness.HitBy.Find(By) : nullptr;
	return Hit ? MadnessSecondsSince(Its, Hit->LastAtSeconds) : -1.0f;
}

bool UCataclysmMadness::TakeTheFirstHit(AActor* Enemy, const UCataclysmAbilitySystemComponent* By)
{
	UCataclysmAbilitySystemComponent* const Its = MadnessSystemOf(Enemy);
	FCataclysmMadnessState::FHitBy* const Hit = Its ? Its->Madness.HitBy.Find(By) : nullptr;
	const bool bFirst = Hit && Hit->bWasTheFirst;
	if (Hit)
	{
		// TAKEN, so that a blow this tree calls no hit, an explosion at a death for example, cannot read it again.
		Hit->bWasTheFirst = false;
	}
	return bFirst;
}

bool UCataclysmMadness::StrikesOnlyItself(const AActor* Enemy)
{
	return StatOf(MadnessAuthorOf(Enemy), TurnedInwardStat, Enemy) > 0.0f;
}

bool UCataclysmMadness::LeavesItsAuthorAlone(const AActor* Enemy)
{
	return StatOf(MadnessAuthorOf(Enemy), LeavesYouAloneStat, Enemy) > 0.0f;
}

bool UCataclysmMadness::PassesOver(const AActor* Enemy, const AActor* Candidate)
{
	const UCataclysmAbilitySystemComponent* const Author = MadnessAuthorOf(Enemy);
	return (Author && Candidate && Author->GetAvatarActor() == Candidate && LeavesItsAuthorAlone(Enemy))
		|| UCataclysmMadnessFear::DoesNotNotice(Enemy, Candidate);
}

bool UCataclysmMadness::SetUpon(AActor* Enemy, AActor* Victim, float Seconds)
{
	const ACataclysmEnemyCharacter* const Creature = MadnessEnemy(Enemy);
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Enemy);
	// NOR THE REAPER, which attacks only the player (the owner's rule; `UCataclysmSkillTemplate::IsImmuneTo` has it for madness).
	if (!Creature || !Theirs || !IsValid(Victim) || Victim == Enemy || Seconds <= 0.0f || Creature->IsBoss()
		|| Creature->HuntsOnlyThePlayer()
		|| UCataclysmSkillEffects::IsDead(Enemy) || UCataclysmSkillEffects::IsDead(Victim) || UCataclysmTeams::IsMaddened(Enemy))
	{
		return false;
	}
	// THE NEWEST PLACE OF THE SAME SKILL WINS; WHAT ANYTHING ELSE MAKES IT DO STAYS.
	if (!VictimOf(Enemy) && TargetForcedOn(Creature))
	{
		return false;
	}
	Theirs->Madness.SetUpon = Victim;
	Theirs->Madness.SetUponUntilSeconds = static_cast<double>(MadnessNow(Theirs)) + Seconds;
	return true;
}

AActor* UCataclysmMadness::VictimOf(const AActor* Enemy)
{
	const UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Enemy);
	AActor* const Victim = Theirs ? Theirs->Madness.SetUpon.Get() : nullptr;
	return Victim && MadnessNow(Theirs) < Theirs->Madness.SetUponUntilSeconds && !UCataclysmSkillEffects::IsDead(Victim)
		? Victim
		: nullptr;
}

void UCataclysmMadness::SendTo(AActor* Enemy, const FVector& Where, float Seconds)
{
	const ACataclysmEnemyCharacter* const Creature = MadnessEnemy(Enemy);
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Enemy);
	if (Creature && Theirs && !Creature->IsBoss() && !Creature->HuntsOnlyThePlayer())
	{
		Theirs->Madness.SentTo = Where;
		Theirs->Madness.SentUntilSeconds = static_cast<double>(MadnessNow(Theirs)) + Seconds;
	}
}

bool UCataclysmMadness::WalksWhereItIsSent(const AActor* Enemy, FVector& OutWhere)
{
	const UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Enemy);
	if (!Theirs || MadnessNow(Theirs) >= Theirs->Madness.SentUntilSeconds || VictimOf(Enemy)
		|| UCataclysmTeams::IsMaddened(Enemy))
	{
		return false;
	}
	OutWhere = Theirs->Madness.SentTo;
	return true;
}

AActor* UCataclysmMadness::TargetForcedOn(const ACataclysmCharacterBase* Enemy)
{
	const UCataclysmAbilitySystemComponent* const Theirs = MadnessEnemy(Enemy) ? MadnessSystemOf(Enemy) : nullptr;
	if (!Theirs)
	{
		return nullptr;
	}
	if (AActor* const Opponent = UCataclysmMadnessSpread::OpponentOf(Enemy))
	{
		return Opponent;
	}
	if (!UCataclysmTeams::IsMaddened(Enemy))
	{
		// WHOM A SKILL HAS SET IT UPON (`SetUpon`), before the mad one Mob Rule draws it to.
		if (AActor* const Victim = VictimOf(Enemy))
		{
			return Victim;
		}
		AActor* const Mad = Theirs->Madness.DrawnTo.Get();
		const UCataclysmAbilitySystemComponent* const Its = MadnessSystemOf(Mad);
		// "FOR AS LONG AS IT IS MAD": a madness that ended since is over, though another may have begun.
		return Its && UCataclysmTeams::IsMaddened(Mad) && !UCataclysmSkillEffects::IsDead(Mad)
				&& Its->Madness.EndedAtSeconds <= Theirs->Madness.DrawnAtSeconds
			? Mad
			: nullptr;
	}
	const UCataclysmAbilitySystemComponent* const Author = Theirs->Madness.MaddenedBy.Get();
	const float Within = StatOf(Author, PointsWithinMetresStat, Enemy);
	if (Within <= 0.0f || UCataclysmTargeting::MetresBetween(Author->GetAvatarActor(), Enemy) > Within)
	{
		return nullptr;
	}
	AActor* const Pointed = Author->Madness.LastEnemyHit.Get();
	if (!Pointed || UCataclysmSkillEffects::IsDead(Pointed))
	{
		return nullptr;
	}
	if (Pointed != Enemy)
	{
		return Pointed;
	}
	for (AActor* const Near : UCataclysmNeighbours::Around(Enemy, Enemy, Enemy->NoticesFromCm() / MadnessCmPerMetre))
	{
		if (MadnessEnemy(Near))
		{
			return Near;
		}
	}
	return nullptr;
}

void UCataclysmMadness::PayForMaddening(UCataclysmAbilitySystemComponent* Author, AActor* Enemy)
{
	Author->Madness.LastMaddenedAtSeconds = MadnessNow(Author);

	// ASKED AGAINST THE ENEMY, so its rarity (Great Minds) and its fear (Taste of Fear) can pick a row.
	{
		const FCataclysmFervourSource FervourLogSource(Author, TEXT("gain on an enemy maddened"));
		UCataclysmFervour::GainStated(Author, StatOf(Author, FervourPerMaddenedStat, Enemy));
	}
	if (const float Percent = StatOf(Author, ManaPerMaddenedStat, Enemy); Percent > 0.0f)
	{
		UCataclysmRegeneration::TopUp(
			*Author, UCataclysmVitalAttributeSet::GetManaAttribute(), UCataclysmVitalAttributeSet::GetMaxManaAttribute(),
			Author->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()) * Percent / 100.0f,
			FGameplayTagContainer());
	}
}

void UCataclysmMadness::NoteMaddened(AActor* Instigator, AActor* Target)
{
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Target);
	if (!Theirs)
	{
		return;
	}
	WatchTheEnd(Theirs);
	UCataclysmAbilitySystemComponent* const Author = MadnessEnemy(Target) ? AuthorOf(Instigator) : nullptr;
	Theirs->Madness.MaddenedBy = Author;
	Theirs->Madness.SkillRow = MadnessCausedBySkillRow;
	if (Author)
	{
		// READ BEFORE THIS MADNESS PAYS: Delirium asks for a bar that was full when the enemy went mad.
		// FULL IS AS FULL AS IT CAN BE: what a thrall or an imp holds back is no part of it, as for Falling Further In.
		const UCataclysmClassResourceAttributeSet* const Resource = Author->GetSet<UCataclysmClassResourceAttributeSet>();
		const float Most = Resource ? Resource->MaximumClassResourceAsked() : 0.0f;
		const bool bAtFullFervour = Most > 0.0f && Resource->GetClassResource() >= Most - KINDA_SMALL_NUMBER;
		PayForMaddening(Author, Target);
		UCataclysmMadnessSpread::NoteMaddened(Author, Target, bAtFullFervour);
	}
}

void UCataclysmMadness::NoteFrightened(AActor* Instigator, AActor* Target)
{
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Target);
	if (!Theirs)
	{
		return;
	}
	WatchTheEnd(Theirs);
	UCataclysmAbilitySystemComponent* const Author = MadnessEnemy(Target) ? AuthorOf(Instigator) : nullptr;
	Theirs->Madness.FrightenedBy = Author;
	if (Author)
	{
		PayForMaddening(Author, Target);
		UCataclysmMadnessFear::NoteFrightened(Author, Target);
	}
}

void UCataclysmMadness::NoteRefused(AActor* Instigator, AActor* Enemy)
{
	const ACataclysmEnemyCharacter* const Creature = MadnessEnemy(Enemy);
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Enemy);
	UCataclysmAbilitySystemComponent* const Author = Creature ? AuthorOf(Instigator) : nullptr;
	// FIVE FOR A BOSS WITH BROKEN MIND; THREE FOR EVERY ENEMY WITH LAUGHING LAST, for whoever is inside the 5 seconds.
	const int32 Needed = UCataclysmMadnessSpread::StacksNeeded(Author, Creature);
	if (!Theirs || !Author || UCataclysmSkillEffects::IsDead(Enemy) || Needed <= 0)
	{
		return;
	}
	FCataclysmMadnessState& State = Theirs->Madness;
	const float Since = MadnessSecondsSince(Theirs, State.LastStackAtSeconds);
	if (Since >= 0.0f && Since < SecondsBetweenStacks)
	{
		return;
	}
	State.LastStackAtSeconds = MadnessNow(Theirs);
	State.StacksBy = Author;
	State.StacksSkillRow = MadnessCausedBySkillRow;
	if (++State.Stacks >= Needed)
	{
		State.Stacks = 0;
		++State.AttacksThatStrikeItself;
	}
	// "IT PAYS WHAT A MADNESS PAYS."
	PayForMaddening(Author, Enemy);
}

float UCataclysmMadness::AttackSpeedMultiplierOf(const AActor* Enemy)
{
	const UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Enemy);
	const UCataclysmAbilitySystemComponent* const Author = Theirs ? Theirs->Madness.MaddenedBy.Get() : nullptr;
	return Author && UCataclysmTeams::IsMaddened(Enemy)
		? FMath::Max(0.01f, Author->MultiplierForStatAgainst(FName(AttackSpeedStat), FGameplayTagContainer(), Enemy))
		: 1.0f;
}

float UCataclysmMadness::DamageTakenMultiplierOf(const AActor* Enemy)
{
	const UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Enemy);
	if (!Theirs)
	{
		return 1.0f;
	}
	const UCataclysmAbilitySystemComponent* Author =
		UCataclysmTeams::IsMaddened(Enemy) ? Theirs->Madness.MaddenedBy.Get() : nullptr;
	if (!Author && UCataclysmFear::IsFeared(Enemy))
	{
		Author = Theirs->Madness.FrightenedBy.Get();
	}
	return Author ? Author->MultiplierForStatAgainst(FName(DamageTakenStat), FGameplayTagContainer(), Enemy) : 1.0f;
}

void UCataclysmMadness::NoteAttackConnects(AActor* Attacker, float DamagePercent)
{
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Attacker);
	if (!Theirs || DamagePercent <= 0.0f || Theirs->Madness.AttacksThatStrikeItself <= 0
		|| UCataclysmSkillEffects::IsDead(Attacker))
	{
		return;
	}
	--Theirs->Madness.AttacksThatStrikeItself;

	// A HIT OF ITS OWN ON ITSELF, through its own armour and resistance. It does not get out of its own way, and nothing that
	// answers a hit answers this one.
	FCataclysmHitDelivery Itself;
	Itself.bCannotBeEvaded = true;
	Itself.bCannotBeRetaliatedAgainst = true;
	Itself.bCarriesNoAilmentChance = true;
	Itself.bAppliesNoOnHitModifiers = true;
	Itself.BlowName = FName(TEXT("Broken Mind"));
	const TGuardValue<const AActor*> StrikingItself(MadnessStrikingItself, Attacker);
	UCataclysmSkillEffects::ApplyHit(Attacker, Attacker, DamagePercent * StrikesItselfTimes,
									 UCataclysmSkillShapes::TagsFromCell(ACataclysmEnemyCharacter::BasicAttackTags), Itself);
}

FCataclysmMadnessBlow UCataclysmMadness::ReadABlow(AActor* Struck, const FGameplayEffectSpec& Spec, FCataclysmIncomingHit& Hit)
{
	FCataclysmMadnessBlow Blow;
	AActor* const Striker = UCataclysmCombatEvents::AttackerOf(Spec.GetContext());
	if (MadnessAddingTo && MadnessAddingTo->Struck.Get() == Struck && MadnessAddingTo->Striker.Get() == Striker)
	{
		Blow = *MadnessAddingTo;
		Blow.bAdded = true;
		Blow.bLanded = false;
	}
	else
	{
		if (Hit.bIsDamageOverTime || Hit.bIsAnAurasPulse || Hit.Damage <= 0.0f || !MadnessEnemy(Striker)
			|| UCataclysmSkillEffects::IsStampedNotAHit(Spec))
		{
			return Blow;
		}
		Blow.Striker = Striker;
		Blow.Struck = Struck;
		// WITHOUT GRAVE TOUCH, which asks each enemy's own health: those Flailing strikes are asked for themselves.
		const UCataclysmAbilitySystemComponent* const Defender = MadnessSystemOf(Struck);
		Blow.OwnDamage = Defender
			? Hit.Damage / UCataclysmEnemyModifiers::GraveTouchMultiplier(
				  UCataclysmEnemyModifiers::RowsCarriedBy(Spec.GetContext().GetEffectCauser()),
				  UCataclysmHealthDebt::HealthCounted(Defender),
				  Defender->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()))
			: Hit.Damage;
		Blow.bIsAFlail = MadnessFlailing == Striker;
		Blow.StrikersMadnessBy = Striker != Struck ? MadnessAuthorOf(Striker) : nullptr;
		if (!MadnessEnemy(Struck))
		{
			// NO BLOW BETWEEN ENEMIES. A mad enemy's blow on the character or on a minion still strikes those near it (Flailing).
			return Blow;
		}
		// AN ENEMY DOES NOT GET OUT OF ITS OWN WAY.
		Hit.bCannotBeEvaded = Hit.bCannotBeEvaded || Striker == Struck;
		const UCataclysmAbilitySystemComponent* const StrikersSystem = MadnessSystemOf(Striker);
		const UCataclysmAbilitySystemComponent* const StrucksSystem = MadnessSystemOf(Struck);
		if (!StrikersSystem || !StrucksSystem)
		{
			return Blow;
		}
		const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Striker);
		if (Striker == Struck && MadnessStrikingItself == Striker)
		{
			// WHOEVER GAVE THE STACKS HAS THE BLOW. Only a Boss has the limit.
			Blow.By = StrikersSystem->Madness.StacksBy;
			Blow.SkillRow = StrikersSystem->Madness.StacksSkillRow;
			Blow.HealthLimit = Creature->IsBoss()
				? StrikersSystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
					* StrikesItselfForAtMostPercentOfMaximumHealth / 100.0f
				: -1.0f;
		}
		else if (UCataclysmTeams::IsMaddened(Striker) && StrikersSystem->Madness.MaddenedBy.IsValid())
		{
			Blow.By = StrikersSystem->Madness.MaddenedBy;
			Blow.SkillRow = StrikersSystem->Madness.SkillRow;
		}
		else if (UCataclysmTeams::IsMaddened(Struck) && StrucksSystem->Madness.MaddenedBy.IsValid())
		{
			Blow.By = StrucksSystem->Madness.MaddenedBy;
			Blow.SkillRow = StrucksSystem->Madness.SkillRow;
		}
	}
	if (const UCataclysmAbilitySystemComponent* const Author = Blow.bIsRelief ? nullptr : Blow.By.Get())
	{
		// ASKED AGAINST THE ENEMY STRUCK, whose rarity Drag Them Down reads.
		Hit.Damage *= Author->MultiplierForStatAgainst(FName(BlowDamageStat), FGameplayTagContainer(), Struck);
	}
	return Blow;
}

void UCataclysmMadness::LimitABlow(const FCataclysmMadnessBlow& Blow, FCataclysmDamageResult& Resolved)
{
	const float Takes = Resolved.DealtToHealth + Resolved.AbsorbedByShield;
	if (!Blow.By.IsValid() || Blow.HealthLimit < 0.0f || Takes <= Blow.HealthLimit)
	{
		return;
	}
	// THE SHIELD'S PART COUNTS TOWARD THE LIMIT, so that a Boss with a shield loses no more to it than one without.
	const float Kept = Blow.HealthLimit / Takes;
	Resolved.DealtToHealth *= Kept;
	Resolved.AbsorbedByShield *= Kept;
}

void UCataclysmMadness::BeforeTheHealthIsWritten(FCataclysmMadnessBlow& Blow, const FCataclysmDamageResult& Outcome,
												  bool bKills)
{
	AActor* const Struck = Blow.Struck.Get();
	UCataclysmAbilitySystemComponent* const Theirs = Blow.Struck.IsValid() ? MadnessSystemOf(Struck) : nullptr;
	if (!Theirs || Outcome.bEvaded || Outcome.bRefusedByImmunityToAttacker || Outcome.Landed() <= 0.0f)
	{
		return;
	}
	Blow.bLanded = true;
	Blow.Took = Outcome.DealtToHealth + Outcome.AbsorbedByShield;
	if (!Blow.By.IsValid())
	{
		return;
	}
	if (!Blow.bIsRelief)
	{
		Theirs->Madness.StruckByAnEnemyAtSeconds = MadnessNow(Theirs);
	}
	if (UCataclysmAbilitySystemComponent* const StrikersSystem = MadnessSystemOf(Blow.Striker.Get());
		StrikersSystem && Blow.StrikersMadnessBy.IsValid() && !Blow.bAdded)
	{
		// WHAT SWEET RELIEF COUNTS: its own blows on other enemies, without what nodes add to them.
		StrikersSystem->Madness.DealtToOthers += Outcome.Landed();
	}
	if (Outcome.DealtToHealth > 0.0f && !Blow.SkillRow.IsNone())
	{
		CastChecked<ACataclysmEnemyCharacter>(Struck)->NoteHealthRemovedBySkill(Blow.SkillRow, Outcome.DealtToHealth);
	}
	AActor* const Yours = Blow.By->GetAvatarActor();
	if (bKills && Yours && StatOf(Blow.By.Get(), KillsAreYoursStat, Struck) > 0.0f)
	{
		FCataclysmLastBlow Killing = Theirs->GetLastBlow();
		Killing.Attacker = Yours;
		Killing.DealtBy = Yours;
		Killing.Skill.Reset();
		Killing.SkillTagsWithNoSkill.Reset();
		Killing.KillingTags.Reset();
		Killing.bIsMelee = Killing.bIsRanged = Killing.bIsSpell = Killing.bFromBoss = false;
		Killing.bKillingBlowWasCritical = false;
		Theirs->RecordLastBlow(MoveTemp(Killing));
	}
}

void UCataclysmMadness::AfterTheHealthIsWritten(const FCataclysmMadnessBlow& Blow)
{
	UCataclysmAbilitySystemComponent* const Author = Blow.By.Get();
	const AActor* const Struck = Blow.Struck.Get();
	if (Blow.bLanded && !Blow.bIsRelief && Author && UCataclysmSkillEffects::IsDead(Struck))
	{
		const FCataclysmFervourSource FervourLogSource(Author, TEXT("gain on a death by an enemy's blow"));
		UCataclysmFervour::GainStated(Author, StatOf(Author, FervourPerDeathStat, Struck));
	}
}

void UCataclysmMadness::AfterABlow(FCataclysmMadnessBlow& Blow)
{
	if (!Blow.bLanded || Blow.bAdded || Blow.bIsRelief)
	{
		return;
	}
	if (Blow.By.IsValid())
	{
		PayForABlow(Blow);
		if (!Blow.bIsAFlail)
		{
			AddWeaponDamage(Blow);
		}
		if (Blow.StrikersMadnessBy.IsValid())
		{
			DrawTheMob(Blow);
			AActor* const Struck = Blow.Struck.Get();
			const float Chance = Blow.bIsAFlail ? 0.0f : StatOf(Blow.StrikersMadnessBy.Get(), CatchingChanceStat, Struck);
			if (Chance > 0.0f && Struck && !UCataclysmSkillEffects::IsDead(Struck))
			{
				// THE SKILL THAT MADDENED THE STRIKER maddened this one too, and earns by it.
				const FCataclysmMadnessCause Because(Blow.SkillRow);
				UCataclysmAilments::MaddenByChance(Blow.StrikersMadnessBy->GetAvatarActor(), Struck, Chance);
			}
		}
	}
	Flail(Blow);
}

void UCataclysmMadness::DrawTheMob(const FCataclysmMadnessBlow& Blow)
{
	AActor* const Mad = Blow.Striker.Get();
	AActor* const Struck = Blow.Struck.Get();
	const float Within = StatOf(Blow.StrikersMadnessBy.Get(), MobWithinMetresStat, Mad);
	if (Within <= 0.0f || !Mad || !Struck || UCataclysmSkillEffects::IsDead(Mad))
	{
		return;
	}
	TArray<AActor*> Mob = UCataclysmNeighbours::Around(Mad, Struck, Within);
	Mob.Add(Struck);
	for (AActor* const Each : Mob)
	{
		const ACataclysmEnemyCharacter* const Creature = MadnessEnemy(Each);
		UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Each);
		// THE FIRST THAT DREW IT KEEPS IT until its madness is over, so two mad enemies do not pull it to and fro.
		if (Creature && Theirs && Each != Mad && !Creature->IsBoss() && !UCataclysmTeams::IsMaddened(Each)
			&& !TargetForcedOn(Creature))
		{
			Theirs->Madness.DrawnTo = Mad;
			Theirs->Madness.DrawnAtSeconds = MadnessNow(Theirs);
		}
	}
}

void UCataclysmMadness::Flail(const FCataclysmMadnessBlow& Blow)
{
	AActor* const Mad = Blow.Striker.Get();
	const UCataclysmAbilitySystemComponent* const Author = Blow.StrikersMadnessBy.Get();
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Mad);
	const float Percent = Blow.bIsAFlail || !Theirs ? 0.0f : StatOf(Author, FlailingPercentStat, Mad);
	if (Percent <= 0.0f || UCataclysmSkillEffects::IsDead(Mad))
	{
		return;
	}
	// ONE ATTACK IS ONE BLOW, however many it hits at the same moment: an attack over an area strikes those near once more.
	const float Now = MadnessNow(Theirs);
	if (Theirs->Madness.LastFlailedAtSeconds >= 0.0f && Now <= Theirs->Madness.LastFlailedAtSeconds)
	{
		return;
	}
	Theirs->Madness.LastFlailedAtSeconds = Now;

	FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::Area();
	Delivery.bCarriesNoAilmentChance = true;
	Delivery.bAppliesNoOnHitModifiers = true;
	Delivery.BlowName = FName(TEXT("Flailing"));
	const TGuardValue<const AActor*> Flailing(MadnessFlailing, Mad);
	for (AActor* const Near : UCataclysmNeighbours::Around(Mad, Mad, FlailsWithinMetres))
	{
		if (Near != Blow.Struck.Get())
		{
			UCataclysmSkillEffects::ApplyDirectDamage(Mad, Near, Blow.OwnDamage * Percent / 100.0f, Delivery);
		}
	}
}

void UCataclysmMadness::PayForABlow(const FCataclysmMadnessBlow& Blow)
{
	AActor* const Struck = Blow.Struck.Get();
	UCataclysmAbilitySystemComponent* const Author = Blow.By.Get();
	const float Now = MadnessNow(Author);
	TMap<TWeakObjectPtr<const AActor>, FCataclysmMadnessState::FPaysAgain>& Known = Author->Madness.PaysAgain;
	for (auto Each = Known.CreateIterator(); Each; ++Each)
	{
		if (Now >= Each.Value().FervourAtSeconds && Now >= Each.Value().HealthAtSeconds)
		{
			Each.RemoveCurrent();
		}
	}
	const TWeakObjectPtr<const AActor> Striker(Blow.Striker);
	if (const float Fervour = StatOf(Author, FervourPerBlowStat, Struck); Fervour > 0.0f)
	{
		FCataclysmMadnessState::FPaysAgain& Again = Known.FindOrAdd(Striker);
		if (Now >= Again.FervourAtSeconds)
		{
			Again.FervourAtSeconds = Now + MadnessOneSecond;
			const FCataclysmFervourSource FervourLogSource(Author, TEXT("gain on a blow between enemies"), /*bPerSecond=*/true);
			UCataclysmFervour::GainStated(Author, Fervour);
		}
	}
	const AActor* const Self = Author->GetAvatarActor();
	if (const float Percent = StatOf(Author, HealthPerBlowStat, Struck);
		Percent > 0.0f && Self && Struck && !UCataclysmSkillEffects::IsDead(Self)
		&& FVector::Dist2D(Self->GetActorLocation(), Struck->GetActorLocation())
			<= BlowRestoresHealthWithinMetres * MadnessCmPerMetre)
	{
		FCataclysmMadnessState::FPaysAgain& Again = Known.FindOrAdd(Striker);
		if (Now >= Again.HealthAtSeconds)
		{
			Again.HealthAtSeconds = Now + MadnessOneSecond;
			UCataclysmRegeneration::TopUp(
				*Author, UCataclysmVitalAttributeSet::GetHealthAttribute(),
				UCataclysmVitalAttributeSet::GetMaxHealthAttribute(),
				Author->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Percent / 100.0f,
				FGameplayTagContainer());
		}
	}
}

void UCataclysmMadness::AddWeaponDamage(FCataclysmMadnessBlow& Blow)
{
	// WHAT LENT STRENGTH AND EVERY HAND ADD TO THE BLOW, dealt by the enemy that struck.
	AActor* const Struck = Blow.Struck.Get();
	const UCataclysmAbilitySystemComponent* const Author = Blow.By.Get();
	AActor* const Dealer = Blow.Striker.Get();
	const float Percent = StatOf(Author, BlowWeaponPercentStat, Struck);
	if (Percent <= 0.0f || !Struck || !Dealer || UCataclysmSkillEffects::IsDead(Struck))
	{
		return;
	}
	// LOWERED WHILE THE CHARACTER WHOSE WEAPON IT IS CARRIES WITHERED TOUCH, though the enemy deals it. Ruled 2026-12-23.
	const float Added = UCataclysmNova::AmountFromWeaponDamage(Percent, UCataclysmSkillEffects::WeaponDamageOf(Author))
		* UCataclysmSkillEffects::KeptUnderWitheredTouch(Author->GetAvatarActor());
	if (Blow.HealthLimit >= 0.0f)
	{
		Blow.HealthLimit = FMath::Max(0.0f, Blow.HealthLimit - Blow.Took);
	}
	if (Added > 0.0f && Blow.HealthLimit != 0.0f)
	{
		const TGuardValue<const FCataclysmMadnessBlow*> Adding(MadnessAddingTo, &Blow);
		// THE BLOW'S OWN RESULT IS PUT BACK AFTERWARDS: whoever dealt it reads the last one on record as its own.
		UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Struck);
		const FCataclysmDamageResult OfTheBlow = Theirs ? Theirs->GetLastResolvedHit() : FCataclysmDamageResult();
		UCataclysmSkillEffects::ApplyDirectDamage(Dealer, Struck, Added,
												  FCataclysmHitDelivery::NotAHit(FName(TEXT("your weapon damage"))));
		if (Theirs)
		{
			Theirs->RecordResolvedHit(OfTheBlow);
		}
	}
}

void UCataclysmMadness::NoteHitTaken(UCataclysmAbilitySystemComponent* Struck, const AActor* Striker)
{
	const AActor* const Self = Struck ? Struck->GetAvatarActor() : nullptr;
	if (!Self || !Striker || Striker == Self || !UCataclysmTargeting::IsHostileTo(Self, Striker)
		|| MadnessNow(Struck) < Struck->Madness.FervourTakenAgainAtSeconds)
	{
		return;
	}
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const float Takes = Struck->HasAttributeSetForAttribute(Pool)
		? FMath::Min(StatOf(Struck, FervourLostPerHitStat), Struck->GetNumericAttribute(Pool))
		: 0.0f;
	if (Takes <= 0.0f)
	{
		return;
	}
	Struck->Madness.FervourTakenAgainAtSeconds = MadnessNow(Struck) + MadnessOneSecond;
	const FCataclysmFervourSource FervourLogSource(Struck, TEXT("lost to an enemy's hit"));
	Struck->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -Takes);
}
