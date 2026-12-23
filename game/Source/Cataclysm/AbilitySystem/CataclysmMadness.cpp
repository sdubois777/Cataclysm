// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMadness.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmTargetCandidates.h"
#include "Engine/World.h"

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
const TCHAR* UCataclysmMadness::KillsAreYoursStat = TEXT("blows_between_enemies_are_your_kills");

namespace
{
	constexpr float MadnessOneSecond = 1.0f;
	constexpr float MadnessCmPerMetre = 100.0f;

	/** The skill whose hit is maddening now. See `FCataclysmMadnessCause`. */
	FName MadnessCausedBySkillRow;

	/** The blow whose added damage is being dealt now, so that this damage is read as a part of it. */
	const FCataclysmMadnessBlow* MadnessAddingTo = nullptr;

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
		BossStacksStat,			KillsAreYoursStat};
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
				.AddWeakLambda(Theirs, [Theirs](const FGameplayTag, int32 Count)
				{
					if (Count <= 0)
					{
						Theirs->Madness.EndedAtSeconds = MadnessNow(Theirs);
					}
				});
		}
	}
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
	// AND THE EVENT ITS CLOCK `seconds_after_enemy_maddened` IS NAMED FOR, which any row may act on.
	Author->ActOnEvent(FName(TEXT("enemy_maddened")), /*EventTags=*/nullptr, 0.0f, /*bLanded=*/true, Enemy);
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
		PayForMaddening(Author, Target);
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
	}
}

void UCataclysmMadness::NoteRefusedByABoss(AActor* Instigator, AActor* Boss)
{
	const ACataclysmEnemyCharacter* const Creature = MadnessEnemy(Boss);
	UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Boss);
	UCataclysmAbilitySystemComponent* const Author = Creature && Creature->IsBoss() ? AuthorOf(Instigator) : nullptr;
	if (!Theirs || !Author || UCataclysmSkillEffects::IsDead(Boss) || StatOf(Author, BossStacksStat, Boss) <= 0.0f)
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
	if (++State.Stacks >= StacksToStrikeItself)
	{
		State.Stacks = 0;
		++State.AttacksThatStrikeItself;
	}
	// "IT PAYS WHAT A MADNESS PAYS."
	PayForMaddening(Author, Boss);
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
		if (Hit.bIsDamageOverTime || Hit.bIsAnAurasPulse || Hit.Damage <= 0.0f || !MadnessEnemy(Struck)
			|| !MadnessEnemy(Striker))
		{
			return Blow;
		}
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
		Blow.Striker = Striker;
		Blow.Struck = Struck;
	}
	if (const UCataclysmAbilitySystemComponent* const Author = Blow.By.Get())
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
	UCataclysmAbilitySystemComponent* const Theirs = Blow.By.IsValid() ? MadnessSystemOf(Struck) : nullptr;
	if (!Theirs || Outcome.bEvaded || Outcome.bRefusedByImmunityToAttacker || Outcome.Landed() <= 0.0f)
	{
		return;
	}
	Blow.bLanded = true;
	Theirs->Madness.StruckByAnEnemyAtSeconds = MadnessNow(Theirs);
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
	if (Blow.bLanded && Author && UCataclysmSkillEffects::IsDead(Struck))
	{
		const FCataclysmFervourSource FervourLogSource(Author, TEXT("gain on a death by an enemy's blow"));
		UCataclysmFervour::GainStated(Author, StatOf(Author, FervourPerDeathStat, Struck));
	}
}

void UCataclysmMadness::AfterABlow(FCataclysmMadnessBlow& Blow, float TakenFromHealth)
{
	if (!Blow.bLanded)
	{
		return;
	}
	AActor* const Struck = Blow.Struck.Get();
	UCataclysmAbilitySystemComponent* const Author = Blow.By.Get();
	if (Blow.bAdded || !Author)
	{
		return;
	}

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

	// WHAT NODES ADD TO THE BLOW, dealt by the enemy that struck.
	AActor* const Dealer = Blow.Striker.Get();
	const float Percent = StatOf(Author, BlowWeaponPercentStat, Struck);
	if (Percent <= 0.0f || !Struck || !Dealer || UCataclysmSkillEffects::IsDead(Struck))
	{
		return;
	}
	const float Added = UCataclysmNova::AmountFromWeaponDamage(Percent, UCataclysmSkillEffects::WeaponDamageOf(Author));
	if (Blow.HealthLimit >= 0.0f)
	{
		Blow.HealthLimit = FMath::Max(0.0f, Blow.HealthLimit - TakenFromHealth);
	}
	if (Added > 0.0f && Blow.HealthLimit != 0.0f)
	{
		const TGuardValue<const FCataclysmMadnessBlow*> Adding(MadnessAddingTo, &Blow);
		// THE BLOW'S OWN RESULT IS PUT BACK AFTERWARDS: whoever dealt it reads the last one on record as its own.
		UCataclysmAbilitySystemComponent* const Theirs = MadnessSystemOf(Struck);
		const FCataclysmDamageResult OfTheBlow = Theirs ? Theirs->GetLastResolvedHit() : FCataclysmDamageResult();
		UCataclysmSkillEffects::ApplyDirectDamage(Dealer, Struck, Added,
												  FCataclysmHitDelivery::NotAHit(FName(TEXT("Lent Strength"))));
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
