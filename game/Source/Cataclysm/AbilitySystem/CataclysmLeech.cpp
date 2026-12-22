// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
// For the tag that says a health top-up came from leech. Issue #1006.
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"

float UCataclysmLeech::AmountFrom(float DamageTaken, float LeechPercent)
{
	if (DamageTaken <= 0.0f || LeechPercent <= 0.0f)
	{
		return 0.0f;
	}

	return DamageTaken * LeechPercent / 100.0f;
}

const TCHAR* UCataclysmLeech::PayoutRateStat = TEXT("leech_payout_rate");

float UCataclysmLeech::PayoutSecondsFor(const UAbilitySystemComponent* Leecher)
{
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(Leecher);
	if (!Asking)
	{
		return PayoutSeconds;
	}

	// NO TAGS: how fast leech arrives is the character's and not a skill's, and
	// a retaliation's payment has no skill to speak for it. THE FALLBACK IS THE
	// BASE, so a character nothing was recorded for is paid over the normal time.
	const float Rate = Asking->StatForSkill(
		FName(PayoutRateStat), FGameplayTagContainer(), NormalPayoutRate);

	// A RATE, SO THE TIME IS DIVIDED BY IT: half the rate is twice the time.
	// FLOORED, because a rate of nought would be a payment that never arrives.
	return PayoutSeconds * NormalPayoutRate / FMath::Max(SlowestPayoutRate, Rate);
}

float UCataclysmLeech::PaidInStep(const FCataclysmLeechPayment& Payment,
								  float SecondsInStep)
{
	if (Payment.Remaining <= 0.0f || Payment.SecondsLeft <= 0.0f
		|| SecondsInStep <= 0.0f)
	{
		return 0.0f;
	}

	// THE LAST STEP PAYS THE WHOLE BALANCE. Without this a payment would be
	// multiplied by a fraction for ever and never reach zero, and a character
	// would carry a growing list of payments each owing a millionth of a point.
	if (SecondsInStep >= Payment.SecondsLeft)
	{
		return Payment.Remaining;
	}

	return Payment.Remaining * SecondsInStep / Payment.SecondsLeft;
}

void UCataclysmLeech::NoteMinionHit(UAbilitySystemComponent* Dealer, float DamageTaken, bool bArea)
{
	if (DamageTaken <= 0.0f || !Dealer)
	{
		return;
	}
	const AActor* Commander = UCataclysmCommand::CommanderOf(Dealer->GetAvatarActor());
	UCataclysmAbilitySystemComponent* Theirs =
		Commander ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander)) : nullptr;
	if (!Theirs)
	{
		return;
	}
	const float Amount = AmountFrom(
		DamageTaken, Theirs->StatForSkill(FName(MinionDamageLeechedStat), FGameplayTagContainer(), 0.0f));
	if (Amount > 0.0f)
	{
		FCataclysmLeechPayment Payment;
		Payment.Pool = ECataclysmLeechPool::Health;
		Payment.Remaining = Amount;
		Payment.SecondsLeft = PayoutSecondsFor(Theirs);
		Theirs->AddLeechPayment(Payment);
	}

	// AND THE MINION'S OWN LIFE LEECH, from its commander's `minion_life_leech` rows, PAID TO THE MINION (minion gear step
	// 2, ruled by the coordinating session 2026-12-19). Its own payment, beside the commander's Shared Leech from the same
	// figure: two stats, two receivers, neither doubled. Asked with the minion's own tags, or a thrall's.
	//
	// EVERY LIMIT A PLAYER'S LIFE LEECH HAS: the figure is what got through, so overkill does not count; the caller
	// skips converted damage; it is paid over the MINION'S OWN leech time, three seconds, because no player stat reaches
	// a minion (a judgement, ruled), and through `PayOutStep` and `TopUp` on the minion, which hold it to its maximum
	// health, refuse it to the dead and apply what cuts healing received. There is no per-hit or per-second cap to share:
	// the design took Last Epoch's model, above.
	//
	// NOT A SKILL A GADGET CASTS: that is the player's skill, its instigator the player, so it never reaches here as the
	// gadget's; your stats apply to it and minion stats do not, as for every minion stat.
	UCataclysmAbilitySystemComponent* Its = Cast<UCataclysmAbilitySystemComponent>(Dealer);
	if (!Its)
	{
		return;
	}
	const ACataclysmMinion* Minion = Cast<const ACataclysmMinion>(Dealer->GetAvatarActor());
	const FGameplayTagContainer ItsTags = Minion ? Minion->TypeTags : UCataclysmCommand::ThrallMinionTags();
	float Own = AmountFrom(DamageTaken, Theirs->StatForSkill(FName(MinionLifeLeechStat), ItsTags, 0.0f));

	// AND UNDER CONDUIT THE COMMANDER'S OWN LIFE AND ENERGY SHIELD LEECH, PAID TO THE DEALER (the owner's ruling of
	// 2026-12-20, in the header). Mana leech pays nothing: a minion has no mana.
	float OwnShield = 0.0f;
	if (UCataclysmCommand::CommanderCountedFor(Dealer->GetAvatarActor()))
	{
		FGameplayTagContainer AsTags = ItsTags;
		AsTags.AppendTags(UCataclysmCombatEvents::FollowerBlowTags(Dealer->GetAvatarActor(), bArea,
																	/*bIsMelee=*/false, /*bIsRanged=*/false));
		const UCataclysmVitalAttributeSet* TheirVitals = Theirs->GetSet<UCataclysmVitalAttributeSet>();
		Own += AmountFrom(DamageTaken, Theirs->StatForSkill(FName(TEXT("life_leech")), AsTags,
															 TheirVitals ? TheirVitals->GetLifeLeech() : 0.0f));
		if (Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute()) > 0.0f)
		{
			OwnShield = AmountFrom(DamageTaken, Theirs->StatForSkill(FName(TEXT("energy_shield_leech")), AsTags,
				TheirVitals ? TheirVitals->GetEnergyShieldLeech() : 0.0f));
		}
	}
	const float SecondsToPay = PayoutSecondsFor(Its);
	if (Own > 0.0f)
	{
		FCataclysmLeechPayment ToTheMinion;
		ToTheMinion.Pool = ECataclysmLeechPool::Health;
		ToTheMinion.Remaining = Own;
		ToTheMinion.SecondsLeft = SecondsToPay;
		Its->AddLeechPayment(ToTheMinion);
	}
	if (OwnShield > 0.0f)
	{
		FCataclysmLeechPayment ToItsShield;
		ToItsShield.Pool = ECataclysmLeechPool::EnergyShield;
		ToItsShield.Remaining = OwnShield;
		ToItsShield.SecondsLeft = SecondsToPay;
		Its->AddLeechPayment(ToItsShield);
	}
}

namespace
{
	/**
	 * What multiplies this character's life leech for one hit: its increases and its more multipliers, or nought when a
	 * row removes its life leech. One for a character with no row on it. For the leech that is not the character's own
	 * stat: Iron Will's share of overkill, and what a skill's row states.
	 */
	float WhatMultipliesLifeLeech(const UCataclysmAbilitySystemComponent& Leecher, const FGameplayTagContainer& SkillTags)
	{
		FCataclysmStatBreakdown LifeLeech;
		if (!Leecher.StatBreakdownForSkill(FName(TEXT("life_leech")), SkillTags, LifeLeech))
		{
			return 1.0f;
		}
		return LifeLeech.RemovedCount > 0
			? 0.0f
			: FMath::Max(0.0f, 1.0f + LifeLeech.SumOfIncreases / 100.0f) * LifeLeech.MoreMultiplier;
	}
}

void UCataclysmLeech::NoteHit(UAbilitySystemComponent* Attacker,
							  float DamageTaken, const FGameplayTagContainer& SkillTags, float Overkill,
							  float SkillsOwnPercent)
{
	if (DamageTaken <= 0.0f)
	{
		return;
	}

	UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<UCataclysmAbilitySystemComponent>(Attacker);
	if (!Cataclysm)
	{
		// An ability system this project did not make carries no payment list.
		// An enemy's plain melee attack goes through here too, and an enemy has
		// no leech, so this is the ordinary case rather than a fault.
		return;
	}

	const UCataclysmVitalAttributeSet* Vitals =
		Cataclysm->GetSet<UCataclysmVitalAttributeSet>();
	if (!Vitals)
	{
		return;
	}

	struct FSource
	{
		ECataclysmLeechPool Pool;
		float Percent;
	};

	// ALL THREE ARE ASKED FOR RATHER THAN READ. Issue #947. The attribute is
	// worked out with every condition refused, so two authored enchantments
	// were dropped in silence: "While below 50% HP your leech is doubled" and
	// "While moving, your leech is increased by 20%-40%".
	//
	// AND ASKED WITH THE TAGS OF THE SKILL THAT DEALT THE HIT, since 2026-10-05, the remainder of issue #947. Until
	// then an empty container was passed, because `NoteHit` was handed a damage figure and did not know which skill
	// caused the hit; a leech row scoped to a kind of skill by `RequiredTags` was therefore discarded in silence. No
	// authored row was: 17 leech rows were counted on 2026-10-04 and none carries required tags. The one caller,
	// `UCataclysmVitalAttributeSet`, has the damage effect's tags in hand, the same ones the critical strike reads use.
	//
	// TWO OF THE THREE UNBLOCK NO ROW AND ARE CHANGED FOR CONSISTENCY, which is
	// the same judgement the coordinating session ruled for the three damage
	// over time stats: three stats read the same way in one array, and leaving
	// two of them reading the attribute would leave the next reader to work out
	// whether the difference was deliberate.
	//
	// NO NULL CHECK ON `Cataclysm` HERE, BECAUSE THERE CANNOT BE ONE. The
	// function returned above if the cast failed. A ternary here would read as
	// though the pointer might be null and would be dead code saying so.
	const auto Asked = [Cataclysm, &SkillTags](const TCHAR* Stat, float FromAttribute)
	{
		return Cataclysm->StatForSkill(FName(Stat), SkillTags, FromAttribute);
	};

	// AND THE LIFE LEECH THE SKILL'S OWN ROW STATES, beside the character's (the Void Fist's Rip Away, 2026-12-21).
	const float OfTheSkill =
		SkillsOwnPercent > 0.0f ? SkillsOwnPercent * WhatMultipliesLifeLeech(*Cataclysm, SkillTags) : 0.0f;

	const FSource Sources[] = {
		{ECataclysmLeechPool::Health,
		 Asked(TEXT("life_leech"), Vitals->GetLifeLeech()) + OfTheSkill},
		{ECataclysmLeechPool::Mana,
		 Asked(TEXT("mana_leech"), Vitals->GetManaLeech())},
		{ECataclysmLeechPool::EnergyShield,
		 Asked(TEXT("energy_shield_leech"), Vitals->GetEnergyShieldLeech())},
	};

	// HOW LONG EACH PAYMENT OF THIS HIT TAKES, asked once for the three pools.
	// Ruled 2026-10-07. Read here, where the payment is made, so a payment
	// already running keeps the time it was made with.
	const float SecondsToPay = PayoutSecondsFor(Cataclysm);

	for (const FSource& Source : Sources)
	{
		const float Amount = AmountFrom(DamageTaken, Source.Percent);
		if (Amount <= 0.0f)
		{
			continue;
		}

		FCataclysmLeechPayment Payment;
		Payment.Pool = Source.Pool;
		Payment.Remaining = Amount;
		Payment.SecondsLeft = SecondsToPay;
		Cataclysm->AddLeechPayment(Payment);
	}

	// AND IRON WILL'S SHARE OF WHAT WENT PAST THE ENEMY'S LIFE, a payment of its own over the same time. Multiplied by
	// whatever multiplies this character's life leech for this hit and by none of its flat rows. See the header.
	const float OverkillShare =
		Overkill > 0.0f ? Cataclysm->StatForSkill(FName(OverkillLeechedStat), SkillTags, 0.0f) : 0.0f;
	if (OverkillShare > 0.0f)
	{
		const float Amount = AmountFrom(Overkill, OverkillShare * WhatMultipliesLifeLeech(*Cataclysm, SkillTags));
		if (Amount > 0.0f)
		{
			FCataclysmLeechPayment FromOverkill;
			FromOverkill.Pool = ECataclysmLeechPool::Health;
			FromOverkill.Remaining = Amount;
			FromOverkill.SecondsLeft = SecondsToPay;
			Cataclysm->AddLeechPayment(FromOverkill);
		}
	}
}

const TCHAR* UCataclysmLeech::MeleeHitsReturnDamageTakenStat = TEXT("melee_hits_return_damage_taken_percent");

void UCataclysmLeech::NoteHealthTakenByAnEnemysHit(UCataclysmAbilitySystemComponent& Struck, float HealthTaken)
{
	const UWorld* World = Struck.GetWorld();
	if (World && HealthTaken > 0.0f)
	{
		const float Now = World->GetTimeSeconds();
		Struck.HealthTakenByEnemyHits.RemoveAll([Now](const TPair<float, float>& Taken)
			{ return Now - Taken.Key > DamageReturnedWithinSeconds; });
		Struck.HealthTakenByEnemyHits.Emplace(Now, HealthTaken);
	}
}

float UCataclysmLeech::ReturnDamageTaken(UAbilitySystemComponent* Attacker, const FGameplayTagContainer& SkillTags)
{
	UCataclysmAbilitySystemComponent* Cataclysm = Cast<UCataclysmAbilitySystemComponent>(Attacker);
	const UWorld* World = Cataclysm ? Cataclysm->GetWorld() : nullptr;
	if (!World || Cataclysm->HealthTakenByEnemyHits.IsEmpty())
	{
		return 0.0f;
	}

	const float Now = World->GetTimeSeconds();
	float Taken = 0.0f;
	for (const TPair<float, float>& Each : Cataclysm->HealthTakenByEnemyHits)
	{
		Taken += Now - Each.Key <= DamageReturnedWithinSeconds ? Each.Value : 0.0f;
	}
	// FORGOTTEN WHETHER OR NOT ANYTHING IS OWED: the next melee hit counts from this one.
	Cataclysm->HealthTakenByEnemyHits.Reset();

	const float Owed = AmountFrom(Taken,
		Cataclysm->StatForSkill(FName(MeleeHitsReturnDamageTakenStat), FGameplayTagContainer(), 0.0f));
	FCataclysmStatBreakdown LifeLeech;
	if (Owed <= 0.0f
		|| (Cataclysm->StatBreakdownForSkill(FName(TEXT("life_leech")), SkillTags, LifeLeech) && LifeLeech.RemovedCount > 0))
	{
		return 0.0f;
	}
	FCataclysmLeechPayment Payment;
	Payment.Pool = ECataclysmLeechPool::Health;
	Payment.Remaining = Owed;
	Payment.SecondsLeft = PayoutSecondsFor(Cataclysm);
	Cataclysm->AddLeechPayment(Payment);
	return Owed;
}

void UCataclysmLeech::NoteRetaliation(UAbilitySystemComponent* Retaliator,
									  float DamageDealt, bool bCritical)
{
	if (DamageDealt <= 0.0f)
	{
		return;
	}

	UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<UCataclysmAbilitySystemComponent>(Retaliator);
	if (!Cataclysm)
	{
		return;
	}

	const UCataclysmVitalAttributeSet* Vitals =
		Cataclysm->GetSet<UCataclysmVitalAttributeSet>();
	if (!Vitals)
	{
		return;
	}

	// THE SAME FIGURE `NoteHit` READS, AND THE SAME ARITHMETIC. The node says
	// leech "applies to your retaliation damage AS WELL AS to your attacks", so
	// the two paths have to agree on what the character's life leech is worth.
	// Reading it any other way here would make the sentence false.
	//
	// FLOORED AT ZERO for the reason `NoteHit` floors it: nothing states
	// negative life leech, and a negative figure would take health away.
	//
	// WITH NO TAGS, WHERE `NoteHit` NOW PASSES THE SKILL'S: a retaliation is not a skill and carries none, so a
	// leech row scoped to a kind of skill does not reach it. Issue #947's remainder, 2026-10-05.
	//
	// AND ASKED FOR RATHER THAN READ, FOR THE SENTENCE ABOVE TO STAY TRUE.
	// Issue #947. `NoteHit` now asks the pipeline for this stat, so a character
	// carrying "While below 50% HP your leech is doubled" would otherwise leech
	// the doubled figure from its attacks and the plain one from its
	// retaliation. That is a behavioural disagreement, not only a comment going
	// stale, and it is exactly what "the two paths have to agree" forbids.
	//
	// AS A BLOW THAT WAS CRITICAL OR WAS NOT, for Crimson Pact's "Only your critical strikes leech life" (the owner's
	// Berserker tree edit, 2026-12-21), which leaves this leech nothing unless Reciprocity let the retaliation strike
	// critically. Until that node no blow was in hand here, so a row asking "was not critical" was refused and retaliation
	// would have leeched as if the node were not taken.
	const int32 WasCritical = Cataclysm->SetHitBeingAnnouncedCritical(bCritical ? 1 : 0);
	ON_SCOPE_EXIT { Cataclysm->SetHitBeingAnnouncedCritical(WasCritical); };
	const float Amount = AmountFrom(
		DamageDealt,
		FMath::Max(0.0f, Cataclysm->StatForSkill(
							 FName(TEXT("life_leech")), FGameplayTagContainer(),
							 Vitals->GetLifeLeech())));
	if (Amount <= 0.0f)
	{
		return;
	}

	// HEALTH ONLY. See the header: the node names life leech and nothing else.
	FCataclysmLeechPayment Payment;
	Payment.Pool = ECataclysmLeechPool::Health;
	Payment.Remaining = Amount;
	// OVER THE SAME TIME A HIT'S PAYMENT TAKES. Ruled 2026-10-07.
	Payment.SecondsLeft = PayoutSecondsFor(Cataclysm);
	Cataclysm->AddLeechPayment(Payment);
}

void UCataclysmLeech::PayOutStep(AActor* Character, float SecondsInStep)
{
	if (SecondsInStep <= 0.0f)
	{
		return;
	}

	// NOTHING FOR THE DEAD, for the same reason regeneration refuses one:
	// ACataclysmEnemyCharacter::HandleDeath runs inside the gameplay effect
	// callback that dealt the killing blow, so there is a real window in which
	// a dead creature is still standing there with an ability system.
	if (UCataclysmSkillEffects::IsDead(Character))
	{
		return;
	}

	UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Character));
	if (!AbilitySystem
		|| !AbilitySystem->GetSet<UCataclysmVitalAttributeSet>()
		|| AbilitySystem->GetLeechPayments().IsEmpty())
	{
		return;
	}

	TArray<FCataclysmLeechPayment> StillOwing;
	StillOwing.Reserve(AbilitySystem->GetLeechPayments().Num());

	for (const FCataclysmLeechPayment& Payment : AbilitySystem->GetLeechPayments())
	{
		const float Paid = PaidInStep(Payment, SecondsInStep);
		if (Paid > 0.0f)
		{
			// THE SAME TOP-UP REGENERATION USES, shared rather than copied. A
			// second private copy of it would compile in a unity build and
			// collide the moment both files were clean, which is the fault a
			// duplicate helper caused once already.
			switch (Payment.Pool)
			{
			case ECataclysmLeechPool::Health:
			{
				// AND THE HEALTH TOP-UP SAYS IT IS LEECH. Issue #1006. It used
				// to carry no tag at all, which was enough while the only node
				// asking about the source of healing was Staunch: that one
				// requires the regeneration tag, so leech carrying nothing meant
				// the node did not apply. Wounds That Feed asks the other way
				// round -- "healing from Life Leech does not remove Fervour" --
				// and carrying nothing cannot answer that, because a future
				// healing source would carry nothing too and be caught by it.
				// That keystone reads otherwise since 2026-12-21; the overheal of
				// leech and the two drawbacks on healing read the tag still.
				//
				// HEALTH ONLY, LIKE THE FERVOUR RULE IT FEEDS. Mana and the
				// energy shield have nothing to do with Fervour, and the two
				// cases below deliberately still carry nothing.
				FGameplayTagContainer Leech;
				Leech.AddTag(UCataclysmFervour::LeechTag());

				const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
				const float Before = AbilitySystem->GetNumericAttribute(Health);
				UCataclysmRegeneration::TopUp(
					*AbilitySystem, Health,
					UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Paid,
					Leech);
				// WHAT IT RESTORED AND NOT WHAT IT OFFERED: leech with no room restores nothing. For Wounds That Feed.
				AbilitySystem->HealthLeechedThisSecond +=
					FMath::Max(0.0f, AbilitySystem->GetNumericAttribute(Health) - Before);
				break;
			}
			case ECataclysmLeechPool::Mana:
				UCataclysmRegeneration::TopUp(
					*AbilitySystem,
					UCataclysmVitalAttributeSet::GetManaAttribute(),
					UCataclysmVitalAttributeSet::GetMaxManaAttribute(), Paid);
				break;
			case ECataclysmLeechPool::EnergyShield:
				UCataclysmRegeneration::TopUp(
					*AbilitySystem,
					UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(),
					UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(),
					Paid);
				break;
			}
		}

		// KEPT ONLY WHILE SOMETHING IS STILL OWED. A payment whose time is up,
		// or whose balance has been paid, is dropped rather than left in the
		// list, so a character that stops fighting stops carrying anything.
		//
		// THE ENERGY SHIELD'S REFILL WAIT IS NOT CHECKED HERE, and that is
		// deliberate. Regeneration waits three seconds after damage before a
		// shield refills; leech is not regeneration, and a rule that stopped
		// leech while a character was being hit would stop it exactly when it
		// is meant to work.
		FCataclysmLeechPayment After = Payment;
		After.Remaining -= Paid;
		After.SecondsLeft -= SecondsInStep;
		if (After.Remaining > KINDA_SMALL_NUMBER && After.SecondsLeft > 0.0f)
		{
			StillOwing.Add(After);
		}
	}

	AbilitySystem->SetLeechPayments(MoveTemp(StillOwing));
}
