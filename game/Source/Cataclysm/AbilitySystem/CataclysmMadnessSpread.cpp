// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMadnessSpread.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMadnessFear.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "TimerManager.h"

const TCHAR* UCataclysmMadnessSpread::DeliriumStat = TEXT("madness_at_full_fervour_also_maddens_nearest");
const TCHAR* UCataclysmMadnessSpread::ContagiousMetresStat = TEXT("mad_enemy_death_maddens_nearest_within_metres");
const TCHAR* UCataclysmMadnessSpread::NightmarePercentStat = TEXT("hit_on_a_mad_enemy_hurts_the_others_percent");
const TCHAR* UCataclysmMadnessSpread::VoicesSecondsStat = TEXT("strongest_enemy_goes_mad_every_seconds");
const TCHAR* UCataclysmMadnessSpread::LookSecondsStat = TEXT("enemy_that_hits_you_goes_mad_every_seconds");
const TCHAR* UCataclysmMadnessSpread::FirstGlanceStat = TEXT("first_hit_maddens_the_strongest");
const TCHAR* UCataclysmMadnessSpread::SteadySecondsStat = TEXT("hit_maddens_the_strongest_every_seconds");
const TCHAR* UCataclysmMadnessSpread::PairWithinMetresStat = TEXT("madness_takes_a_second_enemy_within_metres");
const TCHAR* UCataclysmMadnessSpread::PassesOnMetresStat = TEXT("madness_passes_on_within_metres");
const TCHAR* UCataclysmMadnessSpread::StacksForAllStat = TEXT("madness_stacks_for_every_enemy_needed");

namespace
{
	/** Delirium is reaching its two now: "It does not pass on from those two." */
	bool bSpreadByDelirium = false;

	float SpreadNow(const UCataclysmAbilitySystemComponent* System)
	{
		const UWorld* World = System ? System->GetWorld() : nullptr;
		return World ? World->GetTimeSeconds() : 0.0f;
	}

	UCataclysmAbilitySystemComponent* SpreadSystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** Whose doing this enemy's madness is, dead or alive, or null when it is not mad or nobody's. */
	UCataclysmAbilitySystemComponent* SpreadAuthorOf(const AActor* Enemy)
	{
		const UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Enemy);
		return Theirs && UCataclysmTeams::IsMaddened(Enemy) ? Theirs->Madness.MaddenedBy.Get() : nullptr;
	}
}

const TArray<const TCHAR*>& UCataclysmMadnessSpread::Stats()
{
	static const TArray<const TCHAR*> All = {
		DeliriumStat,	 ContagiousMetresStat, NightmarePercentStat, VoicesSecondsStat,	 LookSecondsStat,
		FirstGlanceStat, SteadySecondsStat,	   PairWithinMetresStat, PassesOnMetresStat, StacksForAllStat};
	return All;
}

float UCataclysmMadnessSpread::StatOf(const UCataclysmAbilitySystemComponent* Author, const TCHAR* Stat, const AActor* Enemy)
{
	return UCataclysmMadness::StatOf(Author, Stat, Enemy);
}

bool UCataclysmMadnessSpread::HitsMaddenByChance(const UCataclysmAbilitySystemComponent* Author)
{
	return StatOf(Author, SteadySecondsStat) <= 0.0f;
}

int32 UCataclysmMadnessSpread::StacksNeeded(const UCataclysmAbilitySystemComponent* Author,
											const ACataclysmEnemyCharacter* Enemy)
{
	if (!Author || !Enemy)
	{
		return 0;
	}
	if (const int32 ForAll = FMath::RoundToInt(StatOf(Author, StacksForAllStat, Enemy)); ForAll > 0)
	{
		// ONE THAT NO MADNESS EVER REACHES GAINS NONE EITHER: only a Boss, and an enemy inside the 5 seconds, do.
		return Enemy->IsBoss() || !UCataclysmSkillTemplate::IsImmuneTo(Enemy, TEXT("Madness")) ? ForAll : 0;
	}
	return Enemy->IsBoss() && StatOf(Author, UCataclysmMadness::BossStacksStat, Enemy) > 0.0f
		? UCataclysmMadness::StacksToStrikeItself
		: 0;
}

bool UCataclysmMadnessSpread::CanGainAStack(const UCataclysmAbilitySystemComponent* Author, const AActor* Enemy)
{
	const ACataclysmEnemyCharacter* const Boss = Cast<ACataclysmEnemyCharacter>(Enemy);
	const UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Enemy);
	return Boss && Theirs && Boss->IsBoss() && !UCataclysmSkillEffects::IsDead(Boss) && StacksNeeded(Author, Boss) > 0
		&& (Theirs->Madness.LastStackAtSeconds < 0.0f
			|| SpreadNow(Theirs) - Theirs->Madness.LastStackAtSeconds >= UCataclysmMadness::SecondsBetweenStacks);
}

bool UCataclysmMadnessSpread::Could(const UCataclysmAbilitySystemComponent* Author, const AActor* Enemy)
{
	return UCataclysmMadness::CanBeMaddened(Enemy) || CanGainAStack(Author, Enemy);
}

bool UCataclysmMadnessSpread::Madden(UCataclysmAbilitySystemComponent* Author, AActor* Enemy, FName SkillRow, float Seconds)
{
	const FCataclysmAilmentKind* const Madness = UCataclysmAilments::KindNamed(TEXT("Madness"));
	AActor* const Self = Author ? Author->GetAvatarActor() : nullptr;
	if (!Self || !Enemy || !Madness)
	{
		return false;
	}
	// A BOSS REFUSES IT AND GAINS ITS STACK THERE.
	const FCataclysmMadnessCause Because(SkillRow);
	return UCataclysmAilments::Apply(Self, Enemy, *Madness, /*Magnitude=*/1.0f, /*Skill=*/nullptr, NAME_None, Seconds);
}

AActor* UCataclysmMadnessSpread::Strongest(const UCataclysmAbilitySystemComponent* Author, const TArray<AActor*>& Among)
{
	const AActor* const Self = Author ? Author->GetAvatarActor() : nullptr;
	if (!Self)
	{
		return nullptr;
	}
	const auto Health = [](const AActor* Enemy)
	{
		const UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Enemy);
		return Theirs ? Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	};
	AActor* Found = nullptr;
	int32 FoundRung = -1;
	float FoundHealth = 0.0f;
	double FoundCm = 0.0;
	for (AActor* const Each : Among)
	{
		const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Each);
		if (!Creature)
		{
			continue;
		}
		// A BOSS STANDS ON THE HIGHEST RUNGS, so the order by rarity chooses it before every other enemy.
		const int32 Rung = Creature->RarityStep;
		const float Now = Health(Each);
		const double Cm = FVector::Dist2D(Self->GetActorLocation(), Each->GetActorLocation());
		if (!Found || Rung > FoundRung || (Rung == FoundRung && (Now > FoundHealth || (Now == FoundHealth && Cm < FoundCm))))
		{
			Found = Each;
			FoundRung = Rung;
			FoundHealth = Now;
			FoundCm = Cm;
		}
	}
	return Found;
}

AActor* UCataclysmMadnessSpread::NearestThatCan(const UCataclysmAbilitySystemComponent* Author, const AActor* Of, float Metres)
{
	// ONE BEHIND A WALL IS PASSED OVER, as everywhere the game picks one enemy.
	for (AActor* const Near : UCataclysmNeighbours::Around(Author->GetAvatarActor(), Of, Metres))
	{
		if (UCataclysmMadness::CanBeMaddened(Near) && UCataclysmMovement::CanSee(Of, Near))
		{
			return Near;
		}
	}
	return nullptr;
}

void UCataclysmMadnessSpread::NoteMaddened(UCataclysmAbilitySystemComponent* Author, AActor* Enemy, bool bAtFullFervour)
{
	const UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Enemy);
	if (!Author || !Theirs)
	{
		return;
	}
	const FName SkillRow = Theirs->Madness.SkillRow;
	Pair(Author, Enemy);
	if (const int32 Reaches = FMath::RoundToInt(StatOf(Author, DeliriumStat, Enemy));
		// "DELIRIUM THEN DOES NOTHING", with Falling Further In: the bar is falling from the moment it is full.
		Reaches > 0 && bAtFullFervour && !bSpreadByDelirium && !UCataclysmMadnessFear::Falls(Author))
	{
		const TGuardValue<bool> Reaching(bSpreadByDelirium, true);
		for (int32 Index = 0; Index < Reaches; ++Index)
		{
			AActor* const Near = NearestThatCan(Author, Enemy, DeliriumWithinMetres);
			if (!Near || !Madden(Author, Near, SkillRow))
			{
				break;
			}
		}
	}
	PassOnLater(Author, Enemy);
}

void UCataclysmMadnessSpread::Pair(UCataclysmAbilitySystemComponent* Author, AActor* Enemy)
{
	FCataclysmMadnessSpreadState& State = Author->MadnessSpread;
	const float Within = StatOf(Author, PairWithinMetresStat, Enemy);
	if (Within <= 0.0f || OpponentOf(State.PairOne.Get()))
	{
		return;
	}
	AActor* const Other = NearestThatCan(Author, Enemy, Within);
	if (!Other)
	{
		return;
	}
	const FName SkillRow = SpreadSystemOf(Enemy)->Madness.SkillRow;
	// THE PAIR STANDS BEFORE THE SECOND GOES MAD, so that its own madness starts no other.
	State.PairOne = Enemy;
	State.PairOther = Other;
	State.PairEndsAtSeconds = SpreadNow(Author) + PairSeconds;
	// WITH RUN THE OTHER IS FRIGHTENED INSTEAD, so there is no pair.
	if (!Madden(Author, Other, SkillRow, PairSeconds) || !UCataclysmTeams::IsMaddened(Other))
	{
		State.PairOne = nullptr;
		State.PairOther = nullptr;
		return;
	}
	// AND THE FIRST STAYS MAD AS LONG: the madness it has is lengthened, which is no second madness and pays nothing.
	UCataclysmSkillEffects::ApplyTagForDuration(Author->GetAvatarActor(), Enemy, UCataclysmTeams::MadnessTag(), PairSeconds);
}

AActor* UCataclysmMadnessSpread::OpponentOf(const AActor* Enemy)
{
	const UCataclysmAbilitySystemComponent* const Author = Enemy ? SpreadAuthorOf(Enemy) : nullptr;
	if (!Author || SpreadNow(Author) >= Author->MadnessSpread.PairEndsAtSeconds)
	{
		return nullptr;
	}
	AActor* const One = Author->MadnessSpread.PairOne.Get();
	AActor* const Other = Author->MadnessSpread.PairOther.Get();
	AActor* const Opponent = Enemy == One ? Other : Enemy == Other ? One : nullptr;
	return Opponent && !UCataclysmSkillEffects::IsDead(Opponent) && !UCataclysmSkillEffects::IsDead(Enemy) ? Opponent : nullptr;
}

void UCataclysmMadnessSpread::PassOnLater(UCataclysmAbilitySystemComponent* Author, AActor* Enemy)
{
	UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Enemy);
	UWorld* const World = Theirs ? Theirs->GetWorld() : nullptr;
	if (!World || StatOf(Author, PassesOnMetresStat, Enemy) <= 0.0f)
	{
		return;
	}
	FTimerHandle Unkept;
	const TWeakObjectPtr<UCataclysmAbilitySystemComponent> By(Author);
	World->GetTimerManager().SetTimer(Unkept, FTimerDelegate::CreateWeakLambda(Theirs, [Theirs, By]()
	{
		// "THE MADNESS PASSES": an enemy that died or came back to itself since has none to pass.
		AActor* const Mad = Theirs->GetAvatarActor();
		UCataclysmAbilitySystemComponent* const Whose = By.Get();
		if (!Whose || !Whose->GetAvatarActor() || !Mad || UCataclysmSkillEffects::IsDead(Mad) || SpreadAuthorOf(Mad) != Whose)
		{
			return;
		}
		for (AActor* const Near : UCataclysmNeighbours::Around(Whose->GetAvatarActor(), Mad,
															   StatOf(Whose, PassesOnMetresStat, Mad)))
		{
			if (UCataclysmMadness::CanBeMaddened(Near))
			{
				Madden(Whose, Near, Theirs->Madness.SkillRow);
			}
		}
	}), PassesOnAfterSeconds, /*bLoop=*/false);
}

void UCataclysmMadnessSpread::NoteHit(UCataclysmAbilitySystemComponent* Hitter, const FCataclysmHitNotice& Notice)
{
	UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Notice.Target);
	UWorld* const World = Hitter ? Hitter->GetWorld() : nullptr;
	if (!World || !Theirs || !Cast<ACataclysmEnemyCharacter>(Notice.Target))
	{
		return;
	}
	const bool bFirst = UCataclysmMadness::TakeTheFirstHit(Notice.Target, Hitter);
	// A BLOW RETURNED FOR A BLOW TAKEN IS NO HIT OF THE CHARACTER'S, unless Reciprocity makes it strike as one.
	if ((Notice.bRetaliation && !Notice.bReturnedAsAHit)
		|| (StatOf(Hitter, FirstGlanceStat) <= 0.0f && StatOf(Hitter, SteadySecondsStat) <= 0.0f
			&& StatOf(Hitter, NightmarePercentStat) <= 0.0f && !UCataclysmMadnessFear::HearsHits(Hitter)))
	{
		return;
	}
	FCataclysmMadnessSpreadState::FHit& Hit = Hitter->MadnessSpread.Hits.AddDefaulted_GetRef();
	Hit.Struck = Notice.Target;
	Hit.Use = FMath::Max(0, Notice.UseNumber);
	Hit.DealtBy = Notice.DealtBy;
	Hit.Sent = Notice.Sent * (Notice.bCritical ? Notice.CritMultiplier / 100.0f : 1.0f);
	Hit.SkillRow = Notice.SkillRowToCredit;
	Hit.bFirst = bFirst;
	Hit.bCould = Could(Hitter, Notice.Target);
	Hit.bWasMad = UCataclysmTeams::IsMaddened(Notice.Target);
	Hit.bWasFrightened = UCataclysmFear::IsFeared(Notice.Target);
	Hit.bCritical = Notice.bCritical;
	SettleNextFrame(Hitter);
}

void UCataclysmMadnessSpread::SettleNextFrame(UCataclysmAbilitySystemComponent* Hitter)
{
	UWorld* const World = Hitter->GetWorld();
	if (World && !Hitter->MadnessSpread.bSettleIsDue)
	{
		// ON THE NEXT FRAME, when it is known whom one use struck and whom it killed.
		Hitter->MadnessSpread.bSettleIsDue = true;
		World->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateWeakLambda(Hitter, [Hitter]() { Settle(Hitter); }));
	}
}

void UCataclysmMadnessSpread::Settle(UCataclysmAbilitySystemComponent* Hitter)
{
	FCataclysmMadnessSpreadState& State = Hitter->MadnessSpread;
	if (UCataclysmSkillEffects::IsDead(Hitter->GetAvatarActor()))
	{
		State.Hits.Reset();
		State.bSettleIsDue = false;
		return;
	}
	// THE HITS OF A USE THAT IS NOT DONE STRIKING WAIT FOR ITS LAST: the strongest of all it struck is known only then.
	TArray<FCataclysmMadnessSpreadState::FHit> NotYet;
	for (int32 Index = 0; Index < State.Hits.Num();)
	{
		if (Hitter->IsUseStillStriking(State.Hits[Index].Use))
		{
			NotYet.Add(State.Hits[Index]);
			State.Hits.RemoveAt(Index);
			continue;
		}
		++Index;
	}
	// FEAR FIRST (step 4): each enemy is judged by what it was as the hit landed, whatever the order of the hits.
	UCataclysmMadnessFear::AfterHits(Hitter, State);
	TArray<FCataclysmMadnessSpreadState::FHit> Hits = MoveTemp(State.Hits);
	State.Hits = MoveTemp(NotYet);
	State.bSettleIsDue = false;
	if (!State.Hits.IsEmpty())
	{
		SettleNextFrame(Hitter);
	}

	const float Nightmare = StatOf(Hitter, NightmarePercentStat);
	const bool bFirstGlance = StatOf(Hitter, FirstGlanceStat) > 0.0f;
	const float SteadySeconds = StatOf(Hitter, SteadySecondsStat);
	while (!Hits.IsEmpty())
	{
		// THE HITS OF ONE USE IN THIS FRAME. A hit of no use goes with the others the same actor dealt.
		const FCataclysmMadnessSpreadState::FHit First = Hits[0];
		TArray<AActor*> Struck;
		TArray<AActor*> StruckFirst;
		TArray<AActor*> Killed;
		for (int32 Index = 0; Index < Hits.Num();)
		{
			const FCataclysmMadnessSpreadState::FHit& Hit = Hits[Index];
			if (Hit.Use != First.Use || (Hit.Use == 0 && Hit.DealtBy != First.DealtBy))
			{
				++Index;
				continue;
			}
			if (Nightmare > 0.0f && Hit.bWasMad)
			{
				ShareTheNightmare(Hitter, Hit, Nightmare);
			}
			AActor* const Enemy = Hit.Struck.Get();
			if (Enemy && UCataclysmSkillEffects::IsDead(Enemy))
			{
				Killed.AddUnique(Enemy);
			}
			else if (Enemy && Hit.bCould)
			{
				Struck.AddUnique(Enemy);
				if (Hit.bFirst)
				{
					StruckFirst.AddUnique(Enemy);
				}
			}
			Hits.RemoveAt(Index);
		}
		// ONE THAT WENT MAD BY THIS VERY HIT'S OWN CHANCE HAS DONE WHAT THE SENTENCE SAYS, and nobody else is chosen.
		if (AActor* const Chosen = bFirstGlance ? Strongest(Hitter, StruckFirst) : nullptr;
			Chosen && Could(Hitter, Chosen))
		{
			Madden(Hitter, Chosen, First.SkillRow);
		}
		if (SteadySeconds > 0.0f && SpreadNow(Hitter) >= State.SteadyAgainAtSeconds)
		{
			if (AActor* const Chosen = Strongest(Hitter, Struck); Chosen && Could(Hitter, Chosen))
			{
				State.SteadyAgainAtSeconds = SpreadNow(Hitter) + SteadySeconds;
				Madden(Hitter, Chosen, First.SkillRow);
			}
			// AND A HIT THAT KILLED ALL IT STRUCK PASSES ON, as the first node's does: "the nearest enemy within 6 metres".
			else if (AActor* const Near = NearestToTheKilled(Hitter, Killed))
			{
				State.SteadyAgainAtSeconds = SpreadNow(Hitter) + SteadySeconds;
				Madden(Hitter, Near, First.SkillRow);
			}
		}
	}
}

AActor* UCataclysmMadnessSpread::NearestToTheKilled(const UCataclysmAbilitySystemComponent* Hitter, TArray<AActor*> Killed)
{
	const float Within = StatOf(Hitter, UCataclysmMadness::KillMaddensWithinMetresStat);
	while (AActor* const Dead = Within > 0.0f ? Strongest(Hitter, Killed) : nullptr)
	{
		if (AActor* const Near = NearestThatCan(Hitter, Dead, Within))
		{
			return Near;
		}
		Killed.Remove(Dead);
	}
	return nullptr;
}

void UCataclysmMadnessSpread::ShareTheNightmare(UCataclysmAbilitySystemComponent* Hitter,
												const FCataclysmMadnessSpreadState::FHit& Hit, float Percent)
{
	AActor* const Self = Hitter->GetAvatarActor();
	const AActor* const Struck = Hit.Struck.Get();
	if (!Self || !Struck || Hit.Sent <= 0.0f)
	{
		return;
	}
	const float Now = SpreadNow(Hitter);
	for (AActor* const Near : UCataclysmNeighbours::Around(Self, Struck, NightmareWithinMetres))
	{
		UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Near);
		if (!Theirs || !UCataclysmTeams::IsMaddened(Near) || UCataclysmSkillEffects::IsDead(Near)
			|| Now < Theirs->Madness.NightmareAgainAtSeconds)
		{
			continue;
		}
		Theirs->Madness.NightmareAgainAtSeconds = Now + NightmareEverySeconds;
		// PRICED AS SHARED BURDEN OF THE SINGULARITY IS: what the hit sent, through each one's own defences.
		FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::NotAHit(FName(TEXT("Shared Nightmare")));
		Delivery.bCarriesNoWeaponSubType = false;
		UCataclysmSkillEffects::ApplyDirectDamage(Self, Near, Hit.Sent * Percent / 100.0f, Delivery);
	}
}

void UCataclysmMadnessSpread::NoteHitTaken(UCataclysmAbilitySystemComponent* Struck, AActor* Striker)
{
	const float Every = StatOf(Struck, LookSecondsStat, Striker);
	if (Every <= 0.0f || !Cast<ACataclysmEnemyCharacter>(Striker) || SpreadNow(Struck) < Struck->MadnessSpread.LookAgainAtSeconds
		|| !UCataclysmTargeting::IsHostileTo(Struck->GetAvatarActor(), Striker) || !Could(Struck, Striker))
	{
		return;
	}
	Struck->MadnessSpread.LookAgainAtSeconds = SpreadNow(Struck) + Every;
	Madden(Struck, Striker, NAME_None);
}

void UCataclysmMadnessSpread::NoteDeath(AActor* Enemy)
{
	const UCataclysmAbilitySystemComponent* const Theirs = SpreadSystemOf(Enemy);
	UCataclysmAbilitySystemComponent* const Author = SpreadAuthorOf(Enemy);
	if (!Theirs || !Author || !Author->GetAvatarActor())
	{
		return;
	}
	// FOLIE À DEUX: "until one of them dies". The other's madness ends with the pair.
	FCataclysmMadnessSpreadState& State = Author->MadnessSpread;
	if (SpreadNow(Author) < State.PairEndsAtSeconds && (Enemy == State.PairOne.Get() || Enemy == State.PairOther.Get()))
	{
		AActor* const Left = Enemy == State.PairOne.Get() ? State.PairOther.Get() : State.PairOne.Get();
		State.PairOne = nullptr;
		State.PairOther = nullptr;
		State.PairEndsAtSeconds = -1.0f;
		if (Left && !UCataclysmSkillEffects::IsDead(Left))
		{
			UCataclysmSkillEffects::RemoveEffectsGranting(Left, UCataclysmTeams::MadnessTag());
		}
	}
	if (const float Within = StatOf(Author, ContagiousMetresStat, Enemy); Within > 0.0f)
	{
		if (AActor* const Near = NearestThatCan(Author, Enemy, Within))
		{
			Madden(Author, Near, Theirs->Madness.SkillRow);
		}
	}
}

void UCataclysmMadnessSpread::Step(AActor* Character)
{
	UCataclysmAbilitySystemComponent* const Author = SpreadSystemOf(Character);
	const float Every =
		Author && Author->GetSet<UCataclysmClassResourceAttributeSet>() ? StatOf(Author, VoicesSecondsStat) : 0.0f;
	if (Every <= 0.0f || UCataclysmSkillEffects::IsDead(Character)
		|| SpreadNow(Author) < Author->MadnessSpread.VoicesAgainAtSeconds)
	{
		return;
	}
	Author->MadnessSpread.VoicesAgainAtSeconds = SpreadNow(Author) + Every;
	TArray<AActor*> Can;
	for (AActor* const Each : UCataclysmDebuffs::EnemiesNearStrongestFirst(Character, Character, VoicesWithinMetres * 100.0f))
	{
		if (Could(Author, Each) && UCataclysmMovement::CanSee(Character, Each))
		{
			Can.Add(Each);
		}
	}
	Madden(Author, Strongest(Author, Can), NAME_None);
}
