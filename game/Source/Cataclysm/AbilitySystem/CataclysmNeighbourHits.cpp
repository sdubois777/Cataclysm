// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmNeighbourHits.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

const TCHAR* UCataclysmNeighbourHits::HitsPassOnStat = TEXT("hits_pass_on_to_neighbours");
const TCHAR* UCataclysmNeighbourHits::LoneHitSharedPercentStat = TEXT("lone_hit_shared_with_neighbours_percent");
const TCHAR* UCataclysmNeighbourHits::CrushPercentPerNeighbourStat = TEXT("hit_crushes_percent_per_neighbour");
const TCHAR* UCataclysmNeighbourHits::CooldownPercentPerNeighbourStat = TEXT("hit_shortens_other_cooldowns_percent_per_neighbour");
const TCHAR* UCataclysmNeighbourHits::EnemyHitsStrayPercentStat = TEXT("enemy_hits_stray_percent_per_neighbour");
const TCHAR* UCataclysmNeighbourHits::ControlsPassOnStat = TEXT("controls_pass_on_to_neighbours");

static TAutoConsoleVariable<float> CVarPressedTooCloseRoll(
	TEXT("Cataclysm.PressedTooCloseRoll"), -1.0f,
	TEXT("Pins the 0-100 roll Pressed Too Close makes for an enemy's hit to strike another enemy. Negative rolls for real."),
	ECVF_Default);

namespace
{
	/** How many uses are remembered. A use that lasts for many others keeps its place, since each of its hits renews it. */
	constexpr int32 NeighbourHitsUsesKept = 32;

	/** Set while Common Fate lays a control on the enemies near one: "This does not pass on again." */
	bool bNeighbourHitsPassingAControlOn = false;

	/**
	 * How a share of a hit is dealt to an enemy: as damage that is no hit, BUT WITH THE WEAPON'S SUB-TYPE. `Sent` is the hit's
	 * figure from before that sub-type met a defender, so without it "50% of that hit's damage" was 45% from a Greataxe
	 * (2026-12-22). A share of a hit holds the bonus once.
	 */
	FCataclysmHitDelivery NeighbourHitsShareOfAHit(const TCHAR* Name)
	{
		FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::NotAHit(FName(Name));
		Delivery.bCarriesNoWeaponSubType = false;
		return Delivery;
	}
}

float UCataclysmNeighbourHits::StatOf(const UCataclysmAbilitySystemComponent* System, const TCHAR* Stat)
{
	return System ? System->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f) : 0.0f;
}

int32 UCataclysmNeighbourHits::UseOf(FCataclysmNeighbourHitState& State, const FCataclysmHitNotice& Notice)
{
	if (Notice.UseNumber != 0)
	{
		return Notice.UseNumber;
	}
	// A HIT THAT BELONGS TO NO USE, a trap's, a burning ground's or a minion's, IS TAKEN WITH THE OTHERS THE SAME ACTOR DEALT IN
	// THIS FRAME. Each on its own would pass on to all the others, and ten enemies on one ground would each be struck ten times.
	if (const int32* Given = State.OfNoUse.Find(Notice.DealtBy))
	{
		return *Given;
	}
	State.LastOfNoUse = State.LastOfNoUse <= MIN_int32 + 1 ? -1 : State.LastOfNoUse - 1;
	State.OfNoUse.Add(Notice.DealtBy, State.LastOfNoUse);
	return State.LastOfNoUse;
}

TSet<TWeakObjectPtr<const AActor>>& UCataclysmNeighbourHits::StruckBy(FCataclysmNeighbourHitState& State, int32 Use)
{
	const int32 At = State.Uses.IndexOfByPredicate(
		[Use](const FCataclysmNeighbourHitState::FUse& Each) { return Each.Number == Use; });
	FCataclysmNeighbourHitState::FUse Found;
	Found.Number = Use;
	if (At != INDEX_NONE)
	{
		Found = MoveTemp(State.Uses[At]);
		State.Uses.RemoveAt(At);
	}
	else if (State.Uses.Num() >= NeighbourHitsUsesKept)
	{
		State.Uses.RemoveAt(0);
	}
	return State.Uses.Add_GetRef(MoveTemp(Found)).Struck;
}

void UCataclysmNeighbourHits::NoteHit(UCataclysmAbilitySystemComponent* Hitter, const FCataclysmHitNotice& Notice,
									  const FGameplayTagContainer& Tags)
{
	const UWorld* World = Hitter ? Hitter->GetWorld() : nullptr;
	if (!World || !Notice.Target)
	{
		return;
	}
	FCataclysmNeighbourHitState& State = Hitter->NeighbourHits;
	const float CriticalPercent = Notice.bCritical ? Notice.CritMultiplier : 0.0f;

	if (StatOf(Hitter, EnemyHitsStrayPercentStat) > 0.0f)
	{
		const float Now = World->GetTimeSeconds();
		for (auto Each = State.HitAtSeconds.CreateIterator(); Each; ++Each)
		{
			if (!Each.Key().IsValid() || Now - Each.Value() > PressedSeconds)
			{
				Each.RemoveCurrent();
			}
		}
		State.HitAtSeconds.Add(Notice.Target, Now);
	}

	if (StatOf(Hitter, CrushPercentPerNeighbourStat) > 0.0f)
	{
		Crush(Hitter, Notice.Target, Notice.Sent * (CriticalPercent > 0.0f ? CriticalPercent / 100.0f : 1.0f));
	}

	const bool bPassesOn = StatOf(Hitter, HitsPassOnStat) > 0.0f;
	const bool bShares = !bPassesOn && StatOf(Hitter, LoneHitSharedPercentStat) > 0.0f;
	const bool bShortens = Notice.UseNumber > 0 && StatOf(Hitter, CooldownPercentPerNeighbourStat) > 0.0f;
	if (!bPassesOn && !bShares && !bShortens)
	{
		return;
	}

	FCataclysmNeighbourHitState::FHit Hit;
	Hit.Struck = Notice.Target;
	Hit.Use = UseOf(State, Notice);
	Hit.Sent = Notice.Sent;
	Hit.CriticalPercent = CriticalPercent;
	Hit.bArea = Notice.bArea;
	Hit.bIsMelee = Notice.bIsMelee;
	Hit.bIsRanged = Notice.bIsRanged;
	Hit.bIsSpell = Notice.bIsSpell;
	Hit.bRepeats = Notice.bExtraStrike || Notice.bOnlyRepeatsAHit;
	Hit.Crowd = bShortens ? UCataclysmNeighbours::Count(Hitter, Notice.Target) : 0;
	Hit.Tags = Tags;
	Hit.SkillRowToCredit = Notice.SkillRowToCredit;
	if (bPassesOn || bShares)
	{
		for (AActor* Each : UCataclysmNeighbours::Around(Hitter->GetAvatarActor(), Notice.Target,
														 UCataclysmNeighbours::NeighbourMetres))
		{
			Hit.Near.Add(Each);
		}
	}
	if (bPassesOn)
	{
		StruckBy(State, Hit.Use).Add(Notice.Target);
	}
	State.Waiting.Add(MoveTemp(Hit));
	SettleNextFrame(Hitter);
}

int32 UCataclysmNeighbourHits::StruckTogether(const AActor* Attacker, const TArray<AActor*>& Targets, int32 Counted)
{
	if (Counted < 1 || StatOf(Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Attacker)),
							  HitsPassOnStat) <= 0.0f)
	{
		return Counted;
	}
	TSet<const AActor*> Others;
	for (const AActor* Target : Targets)
	{
		for (const AActor* Each : UCataclysmNeighbours::Around(Attacker, Target, UCataclysmNeighbours::NeighbourMetres))
		{
			if (!Targets.Contains(Each))
			{
				Others.Add(Each);
			}
		}
	}
	return Counted + Others.Num();
}

void UCataclysmNeighbourHits::SettleNextFrame(UCataclysmAbilitySystemComponent* Hitter)
{
	FCataclysmNeighbourHitState& State = Hitter->NeighbourHits;
	UWorld* World = Hitter->GetWorld();
	if (!World || State.bSettleIsDue)
	{
		return;
	}
	State.bSettleIsDue = true;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Hitter, [Hitter]() { Settle(Hitter); }));
}

void UCataclysmNeighbourHits::Settle(UCataclysmAbilitySystemComponent* Hitter)
{
	FCataclysmNeighbourHitState& State = Hitter->NeighbourHits;
	AActor* Self = Hitter->GetAvatarActor();
	// TAKEN OUT FIRST: what One Body strikes below is a hit of its own, which waits for the next frame and passes on from there.
	TArray<FCataclysmNeighbourHitState::FHit> Hits = MoveTemp(State.Waiting);
	State.Waiting.Reset();
	State.OfNoUse.Reset();
	State.bSettleIsDue = false;
	if (!Self || UCataclysmSkillEffects::IsDead(Self))
	{
		return;
	}
	// THE HITS OF A USE THAT IS NOT DONE STRIKING WAIT FOR ITS LAST: whom it strikes itself is known only then.
	for (int32 Index = 0; Index < Hits.Num();)
	{
		if (Hitter->IsUseStillStriking(Hits[Index].Use))
		{
			State.Waiting.Add(MoveTemp(Hits[Index]));
			Hits.RemoveAt(Index);
			continue;
		}
		++Index;
	}
	if (!State.Waiting.IsEmpty())
	{
		SettleNextFrame(Hitter);
	}

	ShortenCooldowns(Hitter, Hits);
	if (StatOf(Hitter, HitsPassOnStat) > 0.0f)
	{
		for (const FCataclysmNeighbourHitState::FHit& Hit : Hits)
		{
			PassOn(Hitter, Self, Hit);
		}
		return;
	}
	if (const float Percent = StatOf(Hitter, LoneHitSharedPercentStat); Percent > 0.0f)
	{
		Share(Hitter, Self, Hits, Percent);
	}
}

void UCataclysmNeighbourHits::ShortenCooldowns(UCataclysmAbilitySystemComponent* Hitter,
											   const TArray<FCataclysmNeighbourHitState::FHit>& Hits)
{
	const float PerNeighbour = StatOf(Hitter, CooldownPercentPerNeighbourStat);
	if (PerNeighbour <= 0.0f)
	{
		return;
	}
	// THE MOST CROWDED ENEMY OF EACH USE, among those it struck in its first frame.
	TMap<int32, const FCataclysmNeighbourHitState::FHit*> Most;
	for (const FCataclysmNeighbourHitState::FHit& Hit : Hits)
	{
		if (Hit.Use > 0 && !Hitter->NeighbourHits.UsesThatShortened.Contains(Hit.Use))
		{
			const FCataclysmNeighbourHitState::FHit*& Kept = Most.FindOrAdd(Hit.Use, nullptr);
			Kept = !Kept || Hit.Crowd > Kept->Crowd ? &Hit : Kept;
		}
	}
	for (const TPair<int32, const FCataclysmNeighbourHitState::FHit*>& Each : Most)
	{
		TArray<int32>& Done = Hitter->NeighbourHits.UsesThatShortened;
		Done.Add(Each.Key);
		if (Done.Num() > NeighbourHitsUsesKept)
		{
			Done.RemoveAt(0);
		}
		Hitter->ShortenOtherSkillsCooldowns(Each.Value->Tags, PerNeighbour * FMath::Min(Each.Value->Crowd, MostCounted));
	}
}

void UCataclysmNeighbourHits::PassOn(UCataclysmAbilitySystemComponent* Hitter, AActor* Self,
									 const FCataclysmNeighbourHitState::FHit& Hit)
{
	if (Hit.bRepeats || Hit.Sent <= 0.0f)
	{
		return;
	}
	for (const TWeakObjectPtr<AActor>& Each : Hit.Near)
	{
		AActor* Target = Each.Get();
		// "YOUR SKILLS HIT AT MOST ONE ENEMY PER USE" holds a hit that is passed on too, for a use that has a number.
		if (!Target || UCataclysmSkillEffects::IsDead(Target)
			|| StruckBy(Hitter->NeighbourHits, Hit.Use).Contains(Target)
			|| !Hitter->MayStrikeInThisUse(FMath::Max(0, Hit.Use), Target, Hit.Tags))
		{
			continue;
		}
		StruckBy(Hitter->NeighbourHits, Hit.Use).Add(Target);

		// THE SAME DAMAGE, AND THE SAME CRITICAL STRIKE OR NONE, as an echo copies its hit's (`StrikeDueEchoes`). A HIT IN EVERY
		// OTHER WAY: it carries the character's own chances to lay an ailment, and what answers a hit answers it.
		FCataclysmHitDelivery Strike;
		Strike.PassedOnFromUse = Hit.Use;
		Strike.bIsArea = Hit.bArea;
		Strike.bIsMelee = Hit.bIsMelee;
		Strike.bIsRanged = Hit.bIsRanged;
		Strike.bIsSpell = Hit.bIsSpell;
		Strike.bCertainCritical = Hit.CriticalPercent > 0.0f;
		Strike.CarriedCritMultiplier = Hit.CriticalPercent;
		Strike.bCannotCriticallyStrike = !Strike.bCertainCritical;
		Strike.SkillTagsWithNoSkill = &Hit.Tags;
		Strike.SkillRowToCredit = Hit.SkillRowToCredit;
		Strike.SkillElement = UCataclysmDamageCalculation::ElementTagFor(UCataclysmDamageCalculation::DamageTypeFromTags(Hit.Tags));
		Strike.BlowName = FName(TEXT("One Body"));
		Strike.AilmentChances = UCataclysmAilments::ChancesFor(Hitter, Hit.Tags, -1.0f, Target);
		UCataclysmSkillEffects::ApplyDirectDamage(Self, Target, Hit.Sent, Strike);
	}
}

void UCataclysmNeighbourHits::Share(UCataclysmAbilitySystemComponent* Hitter, AActor* Self,
									const TArray<FCataclysmNeighbourHitState::FHit>& Hits, float Percent)
{
	for (const FCataclysmNeighbourHitState::FHit& Hit : Hits)
	{
		// "WHEN A HIT OF YOURS STRIKES ONLY ONE ENEMY": nobody else was struck by the same use in the same frame.
		const bool bStruckAnother = Hits.ContainsByPredicate([&Hit](const FCataclysmNeighbourHitState::FHit& Other)
		{
			return Other.Use == Hit.Use && Other.Struck != Hit.Struck;
		});
		if (bStruckAnother)
		{
			continue;
		}
		const float Amount = Hit.Sent * (Hit.CriticalPercent > 0.0f ? Hit.CriticalPercent / 100.0f : 1.0f) * Percent / 100.0f;
		for (const TWeakObjectPtr<AActor>& Each : Hit.Near)
		{
			if (AActor* Target = Each.Get(); Target && !UCataclysmSkillEffects::IsDead(Target))
			{
				UCataclysmSkillEffects::ApplyDirectDamage(Self, Target, Amount, NeighbourHitsShareOfAHit(TEXT("Shared Burden")));
			}
		}
	}
}

void UCataclysmNeighbourHits::Crush(UCataclysmAbilitySystemComponent* Hitter, AActor* Struck, float HitDamage)
{
	const float Now = Hitter->GetWorld()->GetTimeSeconds();
	FCataclysmNeighbourHitState::FCrush* Running = Hitter->NeighbourHits.Crushed.Find(Struck);
	// "ONLY A LARGER HIT REPLACES IT." An equal one does not, and so does not make it last longer either.
	if (HitDamage <= 0.0f || (Running && HitDamage <= Running->HitDamage))
	{
		return;
	}
	FCataclysmNeighbourHitState::FCrush& Crushing = Running ? *Running : Hitter->NeighbourHits.Crushed.Add(Struck);
	// THE SECOND THAT IS RUNNING RUNS ON when a larger hit replaces the figure, or hits that grow would never let one end.
	if (!Running)
	{
		Crushing.NextAtSeconds = Now + CrushEverySeconds;
	}
	Crushing.HitDamage = HitDamage;
	Crushing.EndsAtSeconds = Now + CrushSeconds;
	WaitForTheNextCrush(Hitter);
}

void UCataclysmNeighbourHits::WaitForTheNextCrush(UCataclysmAbilitySystemComponent* Hitter)
{
	FCataclysmNeighbourHitState& State = Hitter->NeighbourHits;
	UWorld* World = Hitter->GetWorld();
	if (!World || State.Crushed.IsEmpty() || World->GetTimerManager().IsTimerActive(State.CrushTimer))
	{
		return;
	}
	float Soonest = TNumericLimits<float>::Max();
	for (const TPair<TWeakObjectPtr<AActor>, FCataclysmNeighbourHitState::FCrush>& Each : State.Crushed)
	{
		Soonest = FMath::Min(Soonest, Each.Value.NextAtSeconds);
	}
	World->GetTimerManager().SetTimer(State.CrushTimer,
									  FTimerDelegate::CreateWeakLambda(Hitter, [Hitter]() { StepCrush(Hitter); }),
									  FMath::Max(0.01f, Soonest - static_cast<float>(World->GetTimeSeconds())), /*bLoop=*/false);
}

void UCataclysmNeighbourHits::StepCrush(UCataclysmAbilitySystemComponent* Hitter)
{
	FCataclysmNeighbourHitState& State = Hitter->NeighbourHits;
	// THE TIMER THAT CALLED THIS STILL COUNTS AS ACTIVE, so its handle is let go before the next one is asked for.
	State.CrushTimer.Invalidate();
	AActor* Self = Hitter->GetAvatarActor();
	const float Now = Hitter->GetWorld()->GetTimeSeconds();
	const float PerNeighbour = StatOf(Hitter, CrushPercentPerNeighbourStat);

	// THE LIST IS GONE THROUGH BEFORE ANY DAMAGE IS DEALT: a kill may set off a hit, which writes to it.
	TArray<TPair<TWeakObjectPtr<AActor>, float>> Due;
	for (auto Each = State.Crushed.CreateIterator(); Each; ++Each)
	{
		AActor* Enemy = Each.Key().Get();
		FCataclysmNeighbourHitState::FCrush& Crushing = Each.Value();
		if (!Self || !Enemy || PerNeighbour <= 0.0f || UCataclysmSkillEffects::IsDead(Enemy))
		{
			Each.RemoveCurrent();
			continue;
		}
		if (Crushing.NextAtSeconds > Now + UE_KINDA_SMALL_NUMBER)
		{
			continue;
		}
		const int32 Near = FMath::Min(UCataclysmNeighbours::Count(Hitter, Enemy), MostCounted);
		if (Near > 0)
		{
			Due.Emplace(Enemy, Crushing.HitDamage * PerNeighbour * Near / 100.0f);
		}
		Crushing.NextAtSeconds += CrushEverySeconds;
		if (Crushing.NextAtSeconds > Crushing.EndsAtSeconds + UE_KINDA_SMALL_NUMBER)
		{
			Each.RemoveCurrent();
		}
	}
	for (const TPair<TWeakObjectPtr<AActor>, float>& Each : Due)
	{
		if (AActor* Enemy = Each.Key.Get(); Enemy && !UCataclysmSkillEffects::IsDead(Enemy))
		{
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Enemy, Each.Value, NeighbourHitsShareOfAHit(TEXT("Slow Crush")));
		}
	}
	WaitForTheNextCrush(Hitter);
}

AActor* UCataclysmNeighbourHits::WhoIsStruckInstead(const UCataclysmAbilitySystemComponent* Holder, const AActor* Attacker)
{
	const UWorld* World = Holder ? Holder->GetWorld() : nullptr;
	const float PerNeighbour = World && Attacker ? StatOf(Holder, EnemyHitsStrayPercentStat) : 0.0f;
	if (PerNeighbour <= 0.0f)
	{
		return nullptr;
	}
	const float* HitAt = Holder->NeighbourHits.HitAtSeconds.Find(Attacker);
	if (!HitAt || World->GetTimeSeconds() - *HitAt > PressedSeconds)
	{
		return nullptr;
	}
	// THE REAL ENEMIES ONLY: A Crowd of One adds nobody whom the hit could strike.
	const TArray<AActor*> Near =
		UCataclysmNeighbours::Around(Holder->GetAvatarActor(), Attacker, UCataclysmNeighbours::NeighbourMetres);
	const float Chance = PerNeighbour * FMath::Min(Near.Num(), MostCounted);
	const float Pinned = CVarPressedTooCloseRoll.GetValueOnAnyThread();
	return Chance > 0.0f && (Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f)) < Chance ? Near[0] : nullptr;
}

void UCataclysmNeighbourHits::PassTheControlOn(AActor* Instigator, const AActor* Target,
											   TFunctionRef<void(AActor*)> LayOn)
{
	const AActor* Holder = UCataclysmCombatEvents::AttackerOf(Instigator);
	if (bNeighbourHitsPassingAControlOn || !Holder || !Target || !UCataclysmTargeting::IsHostileTo(Target, Holder)
		|| StatOf(Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Holder)), ControlsPassOnStat) <= 0.0f)
	{
		return;
	}
	const TGuardValue<bool> Passing(bNeighbourHitsPassingAControlOn, true);
	for (AActor* Each : UCataclysmNeighbours::Around(Holder, Target, UCataclysmNeighbours::NeighbourMetres))
	{
		if (!UCataclysmSkillEffects::IsDead(Each))
		{
			LayOn(Each);
		}
	}
}
