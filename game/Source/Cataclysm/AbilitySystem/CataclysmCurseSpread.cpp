// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmCurseSpread.h"
// For the Fervour a death under a paying curse earns its caster. Issue #2885, N6.
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmKillFervour.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTether.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

UCataclysmCurseSpread* UCataclysmCurseSpread::MarkOn(AActor* Target,
													 AActor* Caster,
													 float RangeCm)
{
	if (!IsValid(Target) || RangeCm <= 0.0f)
	{
		return nullptr;
	}

	// REFRESHED RATHER THAN ADDED TO. A second Anathema on the same creature
	// moves the range and the caster rather than leaving two components on it,
	// which matches the one-stack rule the design states for ailments and damage
	// over time.
	UCataclysmCurseSpread* Mark = Target->FindComponentByClass<UCataclysmCurseSpread>();
	if (!Mark)
	{
		Mark = NewObject<UCataclysmCurseSpread>(Target);
		if (!Mark)
		{
			return nullptr;
		}
		Mark->RegisterComponent();
	}

	Mark->RangeCm = RangeCm;
	Mark->Caster = Caster;

	// AND NOTHING A DEATH WOULD PAY, until the caller says otherwise. Issue #2885, N6: a curse stating `KillFervour`
	// writes it back after this call (`UCataclysmSkillTemplate::ApplyNamedEffectsTo`, and `SpreadFromDying` for the
	// next holder); every other refresh -- an Anathema over a Death Warrant -- leaves a mark that pays nothing.
	Mark->KillFervour = 0.0f;
	Mark->SkillName.Reset();
	Mark->Curses.Reset();
	Mark->LaidBy.Reset();
	return Mark;
}

int32 UCataclysmCurseSpread::SpreadFromDying(AActor* Dying)
{
	if (!IsValid(Dying))
	{
		return 0;
	}

	const UCataclysmCurseSpread* Mark =
		Dying->FindComponentByClass<UCataclysmCurseSpread>();
	if (!Mark || Mark->RangeCm <= 0.0f)
	{
		// The ordinary case. Only Anathema and the Staff's Quarry, and the
		// holders their curses passed to, are marked this way.
		return 0;
	}

	// THE CASTER IS CREDITED, AND THE DYING CREATURE STANDS IN FOR IT WHEN IT IS
	// GONE. A player who cursed a pack and then left, or died, should not stop
	// the curse it already paid for from passing on.
	AActor* Credited = Mark->Caster.IsValid() ? Mark->Caster.Get() : Dying;

	// WHAT A PAYING CURSE CARRIES, copied before anything below can refresh this mark. Issue #2885, N6.
	const float PaysOnDeath = Mark->KillFervour;
	const FString PayingSkill = Mark->SkillName;
	const TArray<FGameplayTag> PayingCurses = Mark->Curses;
	const TWeakObjectPtr<const UCataclysmSkillTemplate> LaidBy = Mark->LaidBy;

	// AND A DEATH WHILE THE CURSE HOLDS PAYS ITS CASTER, whether or not anything is in reach to pass it to. Issue #2885,
	// the Death draft's N6, slice DS3: the Sword's Death Warrant, "if it dies while the warrant holds, you gain 10
	// Fervour". HOLDS means the dying creature still carries one of the curses that skill laid, laid by that caster, so
	// a warrant that ran out or was cleansed pays nothing. ONLY WHILE THE CASTER IS HERE: a caster gone has no pool.
	// WHOEVER KILLED IT, and said to be a kill's payment only when the kill is credited to the caster
	// (`UCataclysmKillFervour::IsCreditedTo`), so Cold Blood's "your kills give no Fervour" takes no other.
	if (PaysOnDeath > 0.0f && Mark->Caster.IsValid()
		&& UCataclysmKillFervour::CarriesACurseLaidBy(Dying, PayingCurses, Mark->Caster.Get()))
	{
		const float Paid = UCataclysmFervour::GainStated(
			UCataclysmTargeting::AbilitySystemOf(Mark->Caster.Get()), PaysOnDeath,
			/*bForAKill=*/UCataclysmKillFervour::IsCreditedTo(Dying, Mark->Caster.Get()));
		UE_LOG(LogCataclysm, Display,
			TEXT("%s died under %s's curse, which holds: %.1f Fervour paid of the %.1f its row states."),
			*GetNameSafe(Dying), *PayingSkill, Paid, PaysOnDeath);
	}

	// "THE NEAREST LIVING ENEMY" IS AN ENEMY OF THE CASTER'S SIDE, which is the
	// dying creature's own side. With the caster here, that is the caster's
	// enemies. With the caster gone, it is the dying creature's ALLIES: its
	// enemies are the player's side, and asking for them passed a curse whose
	// caster had gone to the nearest of the player's own characters. Ruled
	// 2026-10-31, when passed curses began to pass again and that fault would
	// have run from one of the player's characters to the next.
	TArray<AActor*> Nearby = Mark->Caster.IsValid()
		? UCataclysmTargeting::FindEnemiesInSphere(
			Dying->GetWorld(), Credited, Dying->GetActorLocation(), Mark->RangeCm)
		: UCataclysmTargeting::FindAlliesInSphere(
			Dying->GetWorld(), Dying, Dying->GetActorLocation(), Mark->RangeCm);

	// NOT BACK ONTO THE CORPSE. This runs before the death is recorded, so the
	// dying creature is still found by the search and has to be dropped by name.
	Nearby.Remove(Dying);
	if (Nearby.IsEmpty())
	{
		return 0;
	}

	// THE NEAREST ONE, SINGULAR, which is what the row says: "passes the curse
	// to the nearest living enemy". `FindEnemiesInSphere` answers nearest first.
	// Passing it to everything in range would clear a room from one cast.
	const TArray<AActor*> Next = {Nearby[0]};

	const int32 Applied = UCataclysmSkillEffects::CopyDebuffsTo(
		Credited, Dying, Next,
		UCataclysmSkillEffects::DamageTypeOf(Credited));

	// AND THE NEW HOLDER PASSES IT ON IN TURN. Anathema: "anything that dies while damned passes the curse to the
	// nearest living enemy", and a creature the curse passed to is damned. Quarry: "if the marked enemy dies first, the
	// mark jumps to the nearest living enemy", and the mark on its new holder is still the mark. Ruled 2026-10-31, one
	// rule for both. The same caster and the same reach go with it; each copy lasts the effect's own designed duration.
	//
	// IT CANNOT RETURN TO A HOLDER IT LEFT. The search finds only the living, and this dying creature is dropped by
	// name above, so a chain ends when no living enemy is within reach.
	if (Applied > 0)
	{
		UCataclysmCurseSpread* Passed = UCataclysmCurseSpread::MarkOn(Next[0], Mark->Caster.Get(), Mark->RangeCm);

		// AND WHAT ITS DEATH WOULD PAY GOES WITH IT, so each holder in the chain is worth the row's figure: "the warrant
		// passes to the nearest enemy". The copies `CopyDebuffsTo` laid are credited to the caster, so the next death
		// is asked "does the warrant hold" of the same curses. Issue #2885, N6.
		if (Passed && PaysOnDeath > 0.0f)
		{
			Passed->KillFervour = PaysOnDeath;
			Passed->SkillName = PayingSkill;
			Passed->Curses = PayingCurses;
		}
		UCataclysmSupportCurses::PassOn(Dying, Next[0]);
		// AND IT IS SEEN ON THE NEXT ONE AS ON THE FIRST.
		if (Passed && LaidBy.IsValid())
		{
			Passed->LaidBy = LaidBy;
			LaidBy->DrawItsCurseOn(Next[0], LaidBy->SecondsOfACopyOn(Next[0]));
			LaidBy->DrawItsOwnEffects(ECataclysmVisualMoment::TornFree, Dying->GetActorLocation(), Next[0]->GetActorLocation(), Next[0]);
		}

		UE_LOG(LogCataclysm, Verbose,
			TEXT("%s died carrying a spreading curse; %d applications passed to "
				 "%s."),
			*GetNameSafe(Dying), Applied, *GetNameSafe(Next[0]));
	}

	return Applied;
}

bool UCataclysmCursePassedOn::Holds() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < HoldsUntil;
}

UCataclysmCursePassedOn* UCataclysmCursePassedOn::MarkOn(AActor* Target, const FCataclysmCurseOfASkill& Curse,
														 float HoldsSeconds)
{
	const UWorld* World = IsValid(Target) ? Target->GetWorld() : nullptr;
	if (!World || Curse.WithinCm <= 0.0f || Curse.Seconds <= 0.0f || HoldsSeconds <= 0.0f)
	{
		return nullptr;
	}
	UCataclysmCursePassedOn* Mark = Target->FindComponentByClass<UCataclysmCursePassedOn>();
	if (!Mark)
	{
		Mark = NewObject<UCataclysmCursePassedOn>(Target);
		Mark->RegisterComponent();
	}
	Mark->Curse = Curse;
	Mark->HoldsUntil = World->GetTimeSeconds() + HoldsSeconds;
	return Mark;
}

AActor* UCataclysmCursePassedOn::PassFromDying(AActor* Dying)
{
	const UCataclysmCursePassedOn* Mark =
		IsValid(Dying) ? Dying->FindComponentByClass<UCataclysmCursePassedOn>() : nullptr;
	AActor* Caster = Mark ? Mark->Curse.Caster.Get() : nullptr;
	if (!Caster || !Mark->Holds())
	{
		return nullptr;
	}
	// A COPY, since what is laid below may end in this same component being written.
	const FCataclysmCurseOfASkill Curse = Mark->Curse;
	for (AActor* Next : UCataclysmTargeting::FindEnemiesInSphere(Dying->GetWorld(), Caster, Dying->GetActorLocation(),
																 Curse.WithinCm))
	{
		const UCataclysmCursePassedOn* Theirs =
			IsValid(Next) ? Next->FindComponentByClass<UCataclysmCursePassedOn>() : nullptr;
		if (!IsValid(Next) || Next == Dying || UCataclysmSkillEffects::IsDead(Next)
			|| (Theirs && Theirs->Holds() && Theirs->Curse.SkillName == Curse.SkillName))
		{
			continue;
		}
		for (const FGameplayTag& Each : Curse.Lays)
		{
			UCataclysmSkillEffects::ApplyNamedEffect(Caster, Next, Each, Curse.Seconds, Curse.Magnitude, Curse.DamageType);
		}
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Next));
		if (System && Curse.DamageTakenPercent > 0.0f)
		{
			// THE KEY THE SKILL ITSELF PLACES IT UNDER (`UCataclysmSkillTemplate::ApplyStatedHitMarksTo`), so the two are one.
			System->ReceivePlacedStack(FName(*(Curse.SkillName + TEXT("_DamageTaken"))), Curse.DamageTakenPercent, Curse.Seconds,
									   /*Cap=*/1, UCataclysmAbilitySystemComponent::EPlacedStackKind::DamageTaken);
		}
		MarkOn(Next, Curse, UCataclysmSkillEffects::SecondsLaidOn(Caster, Next, Curse.Lays[0], Curse.Seconds));
		UCataclysmSupportCurses::PassOn(Dying, Next, Curse.SkillName);
		return Next;
	}
	return nullptr;
}

void UCataclysmSupportCurses::Note(AActor* Target, AActor* Caster, const FString& SkillName, const TArray<FGameplayTag>& Lays,
								   ACataclysmTether* Tie, float SecondsAdded, FName LooksAs)
{
	const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Target);
	if (!Theirs || !IsValid(Caster) || UCataclysmSkillEffects::IsDead(Target))
	{
		return;
	}
	UCataclysmSupportCurses* Held = Target->FindComponentByClass<UCataclysmSupportCurses>();
	if (!Held)
	{
		Held = NewObject<UCataclysmSupportCurses>(Target);
		Held->RegisterComponent();
	}
	FCataclysmSupportCurse* Its = Held->Laid.FindByPredicate([Caster, &SkillName](const FCataclysmSupportCurse& Each)
	{
		return Each.Caster.Get() == Caster && Each.SkillName == SkillName;
	});
	if (!Its)
	{
		Its = &Held->Laid.AddDefaulted_GetRef();
		Its->Caster = Caster;
		Its->SkillName = SkillName;
	}
	Its->Lays = Lays;
	Its->Tie = Tie;
	Its->SecondsAdded = SecondsAdded;
	Its->LooksAs = LooksAs;
	Its->Effects.Reset();
	for (const FGameplayTag& Each : Lays)
	{
		if (!Each.IsValid())
		{
			continue;
		}
		for (const FActiveGameplayEffectHandle& Handle : Theirs->GetActiveEffects(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Each))))
		{
			const FActiveGameplayEffect* Active = Theirs->GetActiveGameplayEffect(Handle);
			if (Active && Active->Spec.GetContext().GetInstigator() == Caster)
			{
				Its->Effects.AddUnique(Handle);
			}
		}
	}
}

void UCataclysmSupportCurses::PassOn(const AActor* Dying, AActor* Next, const FString& OnlySkill)
{
	const UCataclysmSupportCurses* Held = IsValid(Dying) ? Dying->FindComponentByClass<UCataclysmSupportCurses>() : nullptr;
	if (!Held || !IsValid(Next))
	{
		return;
	}
	const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Dying);
	for (const FCataclysmSupportCurse& Each : Held->Laid)
	{
		const bool bStillThere = Theirs && Each.Effects.ContainsByPredicate([Theirs](const FActiveGameplayEffectHandle& Handle)
		{
			return Theirs->GetActiveGameplayEffect(Handle) != nullptr;
		});
		if (bStillThere && (OnlySkill.IsEmpty() || Each.SkillName == OnlySkill))
		{
			Note(Next, Each.Caster.Get(), Each.SkillName, Each.Lays, nullptr, Each.SecondsAdded, Each.LooksAs);
		}
	}
}

void UCataclysmSupportCurses::LengthenAllOf(const AActor* Caster, float Seconds, float MostSeconds)
{
	UWorld* World = IsValid(Caster) ? Caster->GetWorld() : nullptr;
	if (!World || Seconds <= 0.0f)
	{
		return;
	}
	for (TActorIterator<ACataclysmCharacterBase> It(World); It; ++It)
	{
		AActor* Enemy = *It;
		UCataclysmSupportCurses* Held = IsValid(Enemy) ? Enemy->FindComponentByClass<UCataclysmSupportCurses>() : nullptr;
		UCataclysmAbilitySystemComponent* Theirs =
			Held ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy)) : nullptr;
		if (!Theirs || UCataclysmSkillEffects::IsDead(Enemy))
		{
			continue;
		}
		for (int32 Index = Held->Laid.Num() - 1; Index >= 0; --Index)
		{
			FCataclysmSupportCurse& Each = Held->Laid[Index];
			const float Adds = FMath::Min(Seconds, MostSeconds - Each.SecondsAdded);
			if (Each.Caster.Get() != Caster || Adds <= KINDA_SMALL_NUMBER)
			{
				continue;
			}
			// BY MOVING ITS START, as `UCataclysmSkillEffects` refreshes a running effect.
			bool bStillThere = false;
			for (const FActiveGameplayEffectHandle& Handle : Each.Effects)
			{
				if (Theirs->GetActiveGameplayEffect(Handle))
				{
					Theirs->ModifyActiveEffectStartTime(Handle, Adds);
					bStillThere = true;
				}
			}
			// THE KEYS `UCataclysmSkillTemplate::ApplyStatedHitMarksTo` PLACES THEM UNDER.
			bStillThere |= Theirs->LengthenPlacedStack(FName(*(Each.SkillName + TEXT("_DamageTaken"))), Adds);
			bStillThere |= Theirs->LengthenPlacedStack(FName(*(Each.SkillName + TEXT("_ArmourRemoved"))), Adds);
			if (!bStillThere)
			{
				Held->Laid.RemoveAt(Index);
				continue;
			}
			Each.SecondsAdded += Adds;
			FCataclysmSkillVisuals::LengthenMarks(*Caster, *Enemy, Each.LooksAs, Adds);
			Theirs->LengthenHexThatSplashesBurnTicks(Caster, Each.Lays, Adds);
			UCataclysmCursePassedOn* Mark = Enemy->FindComponentByClass<UCataclysmCursePassedOn>();
			if (Mark && Mark->Holds() && Mark->Curse.Caster.Get() == Caster && Mark->Curse.SkillName == Each.SkillName)
			{
				Mark->HoldsUntil += Adds;
			}
			if (ACataclysmTether* Tie = Each.Tie.Get(); IsValid(Tie) && Tie->GetLifeSpan() > 0.0f)
			{
				Tie->SetLifeSpan(Tie->GetLifeSpan() + Adds);
			}
		}
	}
}
