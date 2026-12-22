// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmRegeneration.h"
// For asking the pipeline what a rate is worth, rather than reading the
// gameplay attribute it was folded into. Issue #1038.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// For the Necrosis tag, whose carrier is healed by nothing. Issue #920.
#include "AbilitySystem/CataclysmDebuffs.h"
// For emptying Fervour when health comes back. Issue #954.
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmWarFervour.h"
// For a patch of burning ground that heals whoever left it faster while they
// stand in it. Blood Pyre. Issue #1162.
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
// For a swing drawn back whose row says its caster cannot be healed. The
// Greatsword's The Whole Weight. Issue #1162.
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
// For a Corrupted Stalker's Necrosis, which spares a potion's heal. Issue #2580.
#include "Character/CataclysmCorruptedStalkerCharacter.h"
// For Death's Mortal Reminder's ceiling and Lingering Decay's zones, 2026-11-24.
#include "Character/CataclysmEnemyModifiers.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"

const TCHAR* UCataclysmRegeneration::HealthRegenStat = TEXT("health_regen");
const TCHAR* UCataclysmRegeneration::RelentlessRegenerationHeldStat = TEXT("relentless_regeneration_held");
const TCHAR* UCataclysmRegeneration::RegenerationOfMitigatedFromHitsStat = TEXT("regeneration_of_mitigated_from_hits");
const TCHAR* UCataclysmRegeneration::HealingReceivedStat = TEXT("healing_received");
const TCHAR* UCataclysmRegeneration::HealthRecoveredOnlyFromLeechStat = TEXT("health_recovered_only_from_leech");
const TCHAR* UCataclysmRegeneration::HealingReceivedOverTimeStat = TEXT("healing_received_over_time");
const TCHAR* UCataclysmRegeneration::EnergyShieldProtectsManaStat = TEXT("energy_shield_protects_mana");
const TCHAR* UCataclysmRegeneration::HealingSkillHealthRestoredStat =
	TEXT("healing_skill_health_restored");
const TCHAR* UCataclysmRegeneration::HealingSkillHealthAsEnergyShieldStat =
	TEXT("healing_skill_health_as_energy_shield");
const TCHAR* UCataclysmRegeneration::ShieldOnMinionDeathStat =
	TEXT("energy_shield_on_minion_death_percent");
const TCHAR* UCataclysmRegeneration::ManaRegenStat = TEXT("mana_regen");
const TCHAR* UCataclysmRegeneration::EnergyShieldRegenStat =
	TEXT("energy_shield_regen");
const TCHAR* UCataclysmRegeneration::ShieldRechargesWhileDamagedStat =
	TEXT("shield_recharges_while_damaged");
const TCHAR* UCataclysmRegeneration::ShieldRechargeHasNoDelayStat =
	TEXT("shield_recharge_has_no_delay");
const TCHAR* UCataclysmRegeneration::ManaRegenRestoresShieldStat =
	TEXT("mana_regen_restores_shield");
const TCHAR* UCataclysmRegeneration::EnergyShieldRechargeCeilingReductionStat =
	TEXT("energy_shield_recharge_ceiling_reduction");

float UCataclysmRegeneration::HealthHealingCeiling(const UAbilitySystemComponent& AbilitySystem,
												  float CeilingShare)
{
	float Ceiling = AbilitySystem.GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
		* FMath::Clamp(CeilingShare, 0.0f, 1.0f);

	// THE CEILING: "You cannot be healed above 50% of your maximum health",
	// and the enchantment rows that say the same with other shares.
	const float Reduction = FMath::Clamp(
		AbilitySystem.GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealingCeilingReductionAttribute()),
		0.0f, 100.0f);
	Ceiling *= (100.0f - Reduction) / 100.0f;

	// AND WHAT IS RESERVED STAYS UNFILLED. Issue #1833.
	if (const UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<const UCataclysmAbilitySystemComponent>(&AbilitySystem))
	{
		Ceiling = FMath::Min(Ceiling, Cataclysm->UnreservedMaximumHealth());
	}

	// AND A MORTAL REMINDER HOLDS IT WHERE THE CREATURE'S LAST HIT LEFT IT, for four seconds. Death's Mortal Reminder,
	// 2026-11-24: "prevents the player from being healed above their current HP for 4 seconds. It caps your 'recovery
	// ceiling.'" HERE, beside the other ceilings, because every heal of health asks this; a character already at or
	// above it is healed by nothing, as under any other ceiling. Negative is none.
	const float Reminded = UCataclysmEnemyModifiers::RecoveryCeilingOn(AbilitySystem);
	if (Reminded >= 0.0f)
	{
		Ceiling = FMath::Min(Ceiling, Reminded);
	}
	return FMath::Max(0.0f, Ceiling);
}

bool UCataclysmRegeneration::NecrosisSparesPotions(const UAbilitySystemComponent& AbilitySystem)
{
	const FGameplayTag Necrosis = UCataclysmDebuffs::NecrosisTag();
	if (!Necrosis.IsValid())
	{
		return false;
	}

	int32 Running = 0;
	for (const FActiveGameplayEffectHandle& Handle : AbilitySystem.GetActiveEffects(
			 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Necrosis))))
	{
		const FActiveGameplayEffect* Active = AbilitySystem.GetActiveGameplayEffect(Handle);
		if (!Active)
		{
			continue;
		}
		++Running;
		// THE INSTIGATOR THE EFFECT WAS CREDITED TO, which `UCataclysmSkillEffects::ApplyDamageOverTime` sets to the
		// character that laid it. A Necrosis laid by anything else, or by nobody, denies the potion as before.
		if (!Cast<ACataclysmCorruptedStalkerCharacter>(Active->Spec.GetContext().GetInstigator()))
		{
			return false;
		}
	}
	return Running > 0;
}

void UCataclysmRegeneration::TopUp(UAbilitySystemComponent& AbilitySystem,
								   const FGameplayAttribute& Pool,
								   const FGameplayAttribute& Maximum,
								   float Gain,
								   const FGameplayTagContainer& Healing,
								   float CeilingShare,
								   bool bFromAPotion,
								   bool bDelayedPayment)
{
	// A RESTORE THAT MOVES FERVOUR, a gain to the class resource or health coming back taking Fervour with it, is named
	// for the Fervour log; a regeneration step's own name wins over this one. The Saboteur rework, slice (a), 2026-12-02.
	const FCataclysmFervourSource FervourLogSource(&AbilitySystem, bFromAPotion ? TEXT("potion") : TEXT("restored"));
	if (Gain <= 0.0f)
	{
		return;
	}

	// A CHARACTER WITH A SWING DRAWN BACK MAY BE UNABLE TO BE HEALED. The
	// Greatsword's The Whole Weight: "you cannot move, act or be healed",
	// written as `HoldForbids=Acting, Healing`. Issue #1162.
	//
	// HERE BECAUSE THIS IS THE ONE PLACE HEALTH REGENERATION AND LIFE LEECH BOTH
	// RESTORE HEALTH, which is the same argument the healing ceiling below makes
	// for sitting here rather than at each caller.
	//
	// EVERY POOL BUT THE CLASS RESOURCE (below), NOT ONLY HEALTH, and that is the row's own wording read
	// plainly: "you cannot be healed" says nothing comes back while the swing is
	// up. A held Ultimate lasts three seconds.
	//
	// THE FIST'S LIVING PYRE COMES THROUGH HERE TOO, since issue #1608, and this
	// never refuses it: The Whole Weight is a Greatsword Ultimate and Living Pyre
	// is a Fist Ultimate, and a character holds one weapon, so the two can never
	// be up at once.
	//
	// BUT NEVER THE CLASS RESOURCE: a gain of Fervour is not healing. Ruled by the coordinating session on 2026-11-26,
	// when issue #2936 sent a pool action's Fervour gain through here: the swing that forbids healing must not stop it.
	// Mana and the energy shield are refused as before.
	if (Pool != UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()
		&& UCataclysmStrikeSkill::AHeldSwingForbids(AbilitySystem.GetOwnerActor(),
													TEXT("Healing")))
	{
		return;
	}

	// AND A CURSE MAY CUT HOW MUCH OF EACH AMOUNT ARRIVES. Issue #41, slice 5.
	// The dungeon modifier Death's Embrace: "Players periodically gain stacks of
	// a debuff called Embrace of Death, which reduces healing received."
	//
	// ON THE GAIN AND NOT ON THE CEILING, which is the whole difference between
	// this stat and the ceiling reduction below, and the two are a hazard to each
	// other. This cuts how much of each amount ARRIVES; that caps how HIGH the
	// amounts may take a character. Someone at half health under a fifty per cent
	// reduction is healed half as fast and may still reach full.
	//
	// REGENERATION AND LEECH ALIKE, because both arrive here and the project
	// owner ruled on 2026-09-12 that healing received covers everything that
	// restores health. So an enchantment row reading "healing effects on you are
	// reduced" reduces regeneration too; that its words do not say so is issue
	// #1609.
	//
	// HEALTH ONLY, which is the ruling rather than the shape of the code: mana
	// and the energy shield come through this same function. Reducing THEIR
	// rates needs nothing here -- a Less multiplier on `mana_regen` reaches it
	// through the stat pipeline, the way Starvation already works on
	// `max_health`.
	//
	// BEFORE THE CEILING BELOW, so the two compose in the order the player reads
	// them: this much was offered, this much arrives, and it may not take you
	// past there. Neither touches the other's variable, so the order changes no
	// number -- it is written this way to be read.
	//
	// A FULL HUNDRED RETURNS RATHER THAN APPLYING NOTHING. Fervour is what would
	// notice: it is emptied by the health that came back, so a zero would raise a
	// healing event that healed nobody.
	if (Pool == UCataclysmVitalAttributeSet::GetHealthAttribute())
	{
		// THE TWO DRAWBACKS ON HOW HEALTH COMES BACK, FIRST AND IN THIS ORDER. The new-code drawbacks' slice 4,
		// 2026-12-18. Before every multiplier below, so nothing is offered, noted as overheal or taken from Fervour
		// for a heal that does not arrive now.
		if (UCataclysmAbilitySystemComponent* Drawn = Cast<UCataclysmAbilitySystemComponent>(&AbilitySystem))
		{
			const FGameplayTag LeechTag = UCataclysmFervour::LeechTag();
			const bool bIsLeech = LeechTag.IsValid() && Healing.HasTag(LeechTag);

			// "YOU RECOVER HEALTH ONLY THROUGH LEECH" (D1-3). Everything that is not a leech payment gives nothing,
			// a potion included (Q8). Health only.
			if (!bIsLeech
				&& Drawn->StatForSkill(FName(HealthRecoveredOnlyFromLeechStat), FGameplayTagContainer(), 0.0f) > 0.0f)
			{
				return;
			}

			// "HEALING YOU RECEIVE ARRIVES OVER 4 SECONDS INSTEAD OF AT ONCE" (D3-5). A heal that would arrive at once
			// is held back whole and paid by `PayDelayedHealsStep`, each share coming back through here. Not a leech
			// payment, a regeneration step or a potion's step, which already arrive over time (Q9); and not a share
			// already held back once.
			const FGameplayTag RegenerationTag = UCataclysmFervour::RegenerationTag();
			const bool bArrivesAtOnce = !bDelayedPayment && !bFromAPotion && !bIsLeech
				&& !(RegenerationTag.IsValid() && Healing.HasTag(RegenerationTag));
			if (bArrivesAtOnce
				&& Drawn->StatForSkill(FName(HealingReceivedOverTimeStat), FGameplayTagContainer(), 0.0f) > 0.0f)
			{
				FCataclysmDelayedHeal Held;
				Held.Remaining = Gain;
				Held.SecondsLeft = DelayedHealSeconds;
				Held.Healing = Healing;
				Drawn->AddDelayedHeal(Held);
				return;
			}
		}

		// A ROW MAY RAISE OR LOWER WHAT IS OFFERED FIRST, AS ITS OWN MULTIPLIER.
		// Ruled 2026-10-06: "You gain 10% more life from all sources". See
		// `HealingReceivedStat`. The amount offered is the base the row's
		// buckets apply to, and a character with no such row is offered what it
		// was. Never below nothing: a heal does not take health away.
		if (const UCataclysmAbilitySystemComponent* Asking =
				Cast<const UCataclysmAbilitySystemComponent>(&AbilitySystem))
		{
			Gain = FMath::Max(0.0f, Asking->StatAppliedTo(FName(HealingReceivedStat),
														  FGameplayTagContainer(), Gain));
		}

		// AND WHAT RIDES ON THE AILMENTS IT CARRIES, added and capped with it.
		// Issue #1833, ruled 2026-10-06: "Diseased enemies' healing, regeneration
		// and leech are reduced by 50%-100%" (worded "Disease effects reduce enemy
		// healing by 50%-100%" until 2026-11-17).
		//
		// AND A NECROTIC ZONE THE CHARACTER STANDS IN, added and capped with them. Death's Lingering Decay, 2026-11-24:
		// "Enemies leave behind necrotic zones that reduce healing to players standing in them." Asked of the body the
		// heal reaches, so it holds while it stands inside; added to the rest as Starving Aura's cut is (ruled
		// 2026-10-26), and the sum is capped at 100.
		const float AmountReduction = FMath::Clamp(
			AbilitySystem.GetNumericAttribute(
				UCataclysmVitalAttributeSet::GetHealingReceivedReductionAttribute())
				+ UCataclysmAbilitySystemComponent::AilmentRiderPercentOn(
					  &AbilitySystem, ECataclysmAilmentRider::HealingReceived)
				+ UCataclysmEnemyModifiers::LingeringDecayHealingLessPercentAt(AbilitySystem.GetAvatarActor()),
			0.0f, 100.0f);
		Gain *= (100.0f - AmountReduction) / 100.0f;
		if (Gain <= 0.0f)
		{
			return;
		}

		// AND A CARRIER OF NECROSIS IS HEALED BY NOTHING, AND WHAT WOULD HAVE COME BACK IS OWED AS DAMAGE. Issue #920,
		// ruled by the coordinating session 2026-10-31: "denies the affected target all healing for that time, dealing
		// the denied amount as damage over the following 5 seconds". Healing is everything that comes through here for
		// health (Q5), so regeneration, leech, potions, a creature's or a floor's heal and a healing skill alike; mana
		// and the energy shield are not healing and are untouched. The total is dealt when the Necrosis ends, by the
		// listener `UCataclysmSkillEffects::ApplyDamageOverTime` puts on it.
		//
		// WHAT IS OWED IS WHAT WOULD HAVE BEEN RESTORED, after the two multipliers above (the ruling) and held to the
		// room under the healing ceiling that was not already denied: the carrier's health as it would stand had every
		// heal denied before this one arrived. So a carrier at full health owes nothing for its regeneration, and one
		// a hundred short owes at most a hundred however many heals it is offered. A judgement by the writing session.
		//
		// BEFORE THE OVERHEAL AND FERVOUR BELOW, so a denied heal leaves no overheal and empties no Fervour: nothing
		// came back. A heal a held swing refused never reaches here and is not owed.
		if (UCataclysmAbilitySystemComponent* Necrotic = Cast<UCataclysmAbilitySystemComponent>(&AbilitySystem))
		{
			//
			// EXCEPT A POTION'S HEAL UNDER A CORRUPTED STALKER'S NECROSIS. The owner, 2026-11-17 (issue #2580): "A
			// Stalker's Necrosis spares potions. It blocks regeneration and leech, but not potions." So such a heal is
			// neither denied nor owed: it falls through to be paid as any heal is, and adds nothing to the total dealt
			// when the Necrosis ends. Every other heal under that Necrosis, and every heal under any other, is denied.
			const FGameplayTag Necrosis = UCataclysmDebuffs::NecrosisTag();
			if (Necrosis.IsValid() && Necrotic->HasMatchingGameplayTag(Necrosis)
				&& !(bFromAPotion && NecrosisSparesPotions(AbilitySystem)))
			{
				const float Room = FMath::Max(0.0f,
					HealthHealingCeiling(AbilitySystem, CeilingShare)
					- AbilitySystem.GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					- Necrotic->NecrosisDeniedHealing);
				Necrotic->NecrosisDeniedHealing += FMath::Min(Gain, Room);
				return;
			}
		}
	}

	const float Current = AbilitySystem.GetNumericAttribute(Pool);
	float Ceiling = AbilitySystem.GetNumericAttribute(Maximum);

	// A SHIELD REFILLS TO THE MAXIMUM ITS CLAMP AND ITS BAR USE. Issue #1515,
	// found while building Shared Blood: until 2026-09-24 this read the
	// attribute, which holds the unscaled figure, so a shield a scaled row
	// raised -- Hollow Crown's, issue #1973 -- showed a maximum refill could
	// never reach. `MaximumEnergyShieldAsked` is the figure the clamp in
	// `UCataclysmVitalAttributeSet::PreAttributeChange` and the bar both read.
	if (Pool == UCataclysmVitalAttributeSet::GetEnergyShieldAttribute())
	{
		if (const UCataclysmVitalAttributeSet* Vitals =
				AbilitySystem.GetSet<UCataclysmVitalAttributeSet>())
		{
			Ceiling = Vitals->MaximumEnergyShieldAsked();
		}
	}

	// AND A CALLER MAY ALLOW ONLY A SHARE OF THAT. Issue #1833, ruled
	// 2026-09-30: "Your energy shield cannot recharge above 50% of its
	// maximum" is the shield's regeneration step passing a half. A pool
	// already above the share is not drained; it simply gains nothing.
	Ceiling *= FMath::Clamp(CeilingShare, 0.0f, 1.0f);

	// AND A CHARACTER MAY BE FORBIDDEN TO BE HEALED ALL THE WAY UP. Issue
	// #988. The Masochist's Point of No Return keystone reads "You cannot be
	// healed above 50% of your maximum health, but you deal 25% more damage."
	//
	// HERE RATHER THAN AT EACH CALLER, because this is the one place health
	// regeneration and life leech both restore health, and the node says
	// "cannot be healed" rather than naming one of them.
	// The answer itself is `HealthHealingCeiling`, which Wrung Out also asks
	// before it charges for a heal. Issue #1607.
	//
	// HEALTH ONLY. The node says health, and mana and the energy shield come
	// through this same function.
	//
	// A RESPAWN IS NOT HEALING AND IS NOT CAPPED.
	// `ACataclysmPlayerCharacter::Revive` writes health back with
	// `SetNumericAttributeBase` rather than through here, so it is untouched.
	// That is the right answer -- a respawn is a new life -- and issue #956 is
	// the open question about what else that direct write should do.
	//
	// THE STAT IS A REDUCTION OF THE CEILING, so zero leaves the ceiling where
	// it was and no character without the node is changed by a single number.
	if (Pool == UCataclysmVitalAttributeSet::GetHealthAttribute())
	{
		Ceiling = HealthHealingCeiling(AbilitySystem, CeilingShare);
	}

	// AND MANA STOPS AT WHAT THE AURAS LEAVE UNRESERVED, ruled 2026-11-27 under the owner's "Reserve, don't drain": as
	// reserved health is never filled, reserved mana is never filled either. Nought reserved for a character holding no
	// aura, so it fills to the maximum as before.
	if (Pool == UCataclysmVitalAttributeSet::GetManaAttribute())
	{
		if (const UCataclysmAbilitySystemComponent* Reserving =
				Cast<const UCataclysmAbilitySystemComponent>(&AbilitySystem))
		{
			Ceiling = FMath::Min(Ceiling, Reserving->UnreservedMaximumMana());
		}
	}

	// A POOL WITH NO MAXIMUM IS NOT A POOL. A class with no energy shield is a
	// design position rather than an error state, and its shield maximum is
	// zero; adding to it would be adding to something that does not exist, and
	// the clamp would throw the value away anyway.
	//
	// IT NOW CATCHES A SECOND CASE, and both want the same answer. Issue #988. A
	// health ceiling reduced by the full hundred per cent leaves a ceiling of
	// zero, and a character already at or above a reduced ceiling is simply not
	// healed. Neither is a fault, and neither loses anything: what would have
	// been restored had nowhere to go.
	//
	// BUT WHAT HAD NOWHERE TO GO IS OVERHEAL, AND A ROW MAY KEEP IT. Ruled
	// 2026-10-07: "Overheal converts to a temporary shield absorbing up to
	// 10%-20% of your max HP". See `UCataclysmAbilitySystemComponent::NoteOverheal`.
	//
	// HERE, BEFORE THE RETURN BELOW, because a heal on a character already at
	// its ceiling is all overheal and that return is where it leaves.
	//
	// IN POINTS OF HEALTH: what is offered at this line, which is after the
	// row that raises a heal and after whatever reduces healing received,
	// less what fits under the ceiling. THE CEILING, NOT THE MAXIMUM: a heal
	// stopped by a healing ceiling or by reserved health overflows there.
	//
	// HEALTH ONLY. Mana and the energy shield come through this function too,
	// and the sentence is about healing.
	//
	// A HEAL REFUSED ABOVE, by a held swing or by a full reduction, never
	// reaches this line and leaves no overheal: nothing was offered.
	//
	// AND NOT THE CHARACTER'S OWN REGENERATION. Ruled 2026-10-07: "overheal
	// converts" is a heal the character received beyond what fitted.
	// Regeneration comes through here every step, at full health too, so
	// counting it would make the row a second shield that refills by itself,
	// which the sentence does not promise. Regeneration is known by the tag
	// `ApplyStep` hands over with it, `Keyword.Regeneration`; leech carries
	// `Keyword.Leech` and still counts.
	const FGameplayTag OwnRegeneration = UCataclysmFervour::RegenerationTag();
	const bool bIsOwnRegeneration = OwnRegeneration.IsValid() && Healing.HasTag(OwnRegeneration);
	if (Pool == UCataclysmVitalAttributeSet::GetHealthAttribute() && !bIsOwnRegeneration)
	{
		if (UCataclysmAbilitySystemComponent* Overhealed =
				Cast<UCataclysmAbilitySystemComponent>(&AbilitySystem))
		{
			const float Room = Ceiling > 0.0f ? FMath::Max(0.0f, Ceiling - Current) : 0.0f;
			const float NoRoomFor = Gain - FMath::Min(Gain, Room);
			const float Kept = Overhealed->NoteOverheal(NoRoomFor);

			// AND A LEECH PAYMENT IS NOTED, WITH WHAT DID NOT FIT AND WAS NOT KEPT ABOVE, for Open Wounds' "Life leech can
			// overheal you" (built in the War vow options' third slice, V3a, 2026-11-25). LEECH ONLY, known by the tag
			// `UCataclysmLeech` hands over; nothing for a character without the node but the payment's time, which
			// `IsLeechingLife` reads.
			const FGameplayTag Leech = UCataclysmFervour::LeechTag();
			if (Leech.IsValid() && Healing.HasTag(Leech))
			{
				Overhealed->NoteLeechHealed(NoRoomFor - Kept);
			}
		}
	}

	// THE CLASS RESOURCE THROUGH THE ONE HELPER EVERY GAIN TO IT TAKES (the Death trees' slice C4b1, 2026-11-25), AND the whole GAIN TO `RaisePool`, NOT ONLY WHAT FITS, since window death3-w1's second pass (2026-11-25, as ruled):
	// `RaisePool` holds the pool to the full bar after reserves, and what did not fit is Overflow's.
	// Before the ceiling's refusal below, so a gain to a full bar still reaches it. Nothing below this is about it.
	if (Pool == UCataclysmClassResourceAttributeSet::GetClassResourceAttribute())
	{
		if (Gain > 0.0f)
		{
			UCataclysmFervour::RaisePool(&AbilitySystem, Gain);
		}
		return;
	}

	if (Ceiling <= 0.0f || Current >= Ceiling)
	{
		return;
	}

	// EVERY OTHER POOL AS BEFORE.
	const float Restored = FMath::Min(Gain, Ceiling - Current);
	AbilitySystem.ApplyModToAttribute(Pool, EGameplayModOp::Additive, Restored);

	// AND HEALTH COMING BACK EMPTIES FERVOUR. Issue #954. The Masochist's
	// starting node states it: "healing removes Fervour at the same rate, 1 per
	// 1% of maximum health restored, so your health regeneration is what empties
	// it rather than a timer".
	//
	// HEALTH ONLY. Mana and the energy shield have nothing to do with it, and
	// the design's rule names health. AND IT STAYS HEALTH ONLY NOW THAT DAMAGE
	// TO THE SHIELD FILLS FERVOUR: the coordinating session ruled on 2026-11-24,
	// with issue #2873, that the shield recharging removes none, because the
	// recharge is automatic and would empty the bar after every fight.
	//
	// WHAT FIT, NOT WHAT WAS OFFERED. Healing that overflowed a full health bar
	// restored nothing, so it removes nothing. Without that a Masochist standing
	// at full health would have its bar drained by a regeneration rate that was
	// putting nothing anywhere.
	if (Pool == UCataclysmVitalAttributeSet::GetHealthAttribute())
	{
		UCataclysmFervour::RemoveForHealing(&AbilitySystem, Restored, Healing);

		// AND BLOOD TITHE'S LOSS, "Lose 5 Fervour for every 100 flat HP regenerated": a count of points of health
		// rather than a share of the maximum, for regeneration only, on what fit. Nought for every character without
		// `fervour_lost_to_regeneration`. The Fervour spends, 2026-11-25.
		FCataclysmWarFervour::LoseForRegeneration(&AbilitySystem, Restored, Healing);
	}
}

float UCataclysmRegeneration::HealingSkillAmount(const UAbilitySystemComponent& AbilitySystem,
												 float Amount)
{
	if (Amount <= 0.0f)
	{
		return 0.0f;
	}

	// THE AMOUNT IS THE FIGURE THE ROWS APPLY TO, as `TopUp` hands
	// `HealingReceivedStat` the amount it was offered. So the stat needs no
	// base, and a character with no row is handed its amount back.
	//
	// NO TAGS. Both callers are a healing skill paying its health, so nothing
	// is left for a tag to choose between.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(&AbilitySystem);
	if (!Asking)
	{
		return Amount;
	}
	return FMath::Max(0.0f, Asking->StatAppliedTo(FName(HealingSkillHealthRestoredStat),
												  FGameplayTagContainer(), Amount));
}

float UCataclysmRegeneration::GiveHealingSkillShield(UAbilitySystemComponent& AbilitySystem,
													 float HealthArrived)
{
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(&AbilitySystem);
	if (HealthArrived <= 0.0f || !Asking
		|| !AbilitySystem.GetSet<UCataclysmVitalAttributeSet>())
	{
		return 0.0f;
	}

	// A PERCENTAGE ON A BASE OF NOUGHT, so a character with no row answers
	// nought and is given nothing. Never below nought: the row gives shield
	// and takes none away.
	const float Percent = FMath::Max(
		0.0f, Asking->StatAppliedTo(FName(HealingSkillHealthAsEnergyShieldStat),
									FGameplayTagContainer(), 0.0f));
	if (Percent <= 0.0f)
	{
		return 0.0f;
	}

	// THROUGH `TopUp`, so the shield stops at the maximum its clamp and its bar
	// use, and a character with no energy shield at all is given nothing. What
	// was added is read off the shield, because `TopUp` does not return it.
	const FGameplayAttribute Shield = UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
	const float ShieldBefore = AbilitySystem.GetNumericAttribute(Shield);
	TopUp(AbilitySystem, Shield, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(),
		  HealthArrived * Percent / 100.0f);
	return FMath::Max(0.0f, AbilitySystem.GetNumericAttribute(Shield) - ShieldBefore);
}

float UCataclysmRegeneration::GiveShieldOnMinionDeath(AActor* Commander)
{
	UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(
		UCataclysmTargeting::AbilitySystemOf(Commander));
	if (!Theirs || !Theirs->GetSet<UCataclysmVitalAttributeSet>()
		|| UCataclysmSkillEffects::IsDead(Commander))
	{
		return 0.0f;
	}

	// A PERCENTAGE ON A BASE OF NOUGHT, so a commander with no row answers nought and is given nothing. Never below
	// nought: the row gives shield and takes none away.
	const float Percent = FMath::Max(
		0.0f, Theirs->StatAppliedTo(FName(ShieldOnMinionDeathStat), FGameplayTagContainer(), 0.0f));
	if (Percent <= 0.0f)
	{
		return 0.0f;
	}

	const float Maximum = Theirs->MaximumEnergyShield();
	if (Maximum <= 0.0f)
	{
		return 0.0f;
	}

	// THROUGH `TopUp`, so the shield stops at its maximum, and what was added is read off the shield because `TopUp`
	// does not return it.
	const FGameplayAttribute Shield = UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
	const float ShieldBefore = Theirs->GetNumericAttribute(Shield);
	TopUp(*Theirs, Shield, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(),
		  Maximum * Percent / 100.0f);
	return FMath::Max(0.0f, Theirs->GetNumericAttribute(Shield) - ShieldBefore);
}

float UCataclysmRegeneration::WornRelentlessRatePerSecond(const UAbilitySystemComponent* AbilitySystem)
{
	// ASKED LIKE `RateOf` ASKS, with no tags, so the row's `wearing_enemy_modifier` is judged as the old flat row's was.
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Cataclysm
		|| Cataclysm->StatForSkill(FName(RelentlessRegenerationHeldStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return 0.0f;
	}
	return Cataclysm->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
		* UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare;
}

float UCataclysmRegeneration::MitigationRegenerationRatePerSecond(const UAbilitySystemComponent* AbilitySystem)
{
	// ASKED LIKE `RateOf` ASKS, with no tags.
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Cataclysm)
	{
		return 0.0f;
	}
	const float Share =
		Cataclysm->StatForSkill(FName(RegenerationOfMitigatedFromHitsStat), FGameplayTagContainer(), 0.0f);
	return Share > 0.0f ? Cataclysm->MitigatedFromHitsInWindow() * Share / 100.0f : 0.0f;
}

float UCataclysmRegeneration::GainPerStep(float RatePerSecond,
										  float SecondsInStep)
{
	if (RatePerSecond <= 0.0f || SecondsInStep <= 0.0f)
	{
		return 0.0f;
	}

	return RatePerSecond * SecondsInStep;
}

bool UCataclysmRegeneration::ShieldMayRefill(float SecondsSinceLastDamage)
{
	return SecondsSinceLastDamage >= ShieldRefillDelaySeconds;
}

void UCataclysmRegeneration::ApplyStep(AActor* Character, float SecondsInStep,
									   float SecondsSinceLastDamage)
{
	if (!Character || SecondsInStep <= 0.0f)
	{
		return;
	}

	// A CORPSE DOES NOT HEAL. An enemy is destroyed on the tick AFTER it dies,
	// because ACataclysmEnemyCharacter::HandleDeath runs inside the gameplay
	// effect callback that dealt the killing blow, so there is a real window in
	// which a dead creature is still standing there with an ability system.
	if (UCataclysmSkillEffects::IsDead(Character))
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Character);
	if (!AbilitySystem
		|| !AbilitySystem->GetSet<UCataclysmVitalAttributeSet>())
	{
		return;
	}

	// EVERY CHANGE THIS STEP MAKES TO THE CLASS RESOURCE IS SUMMED INTO THE FERVOUR LOG'S LINE A SECOND, health
	// regenerating taking Fervour with it included. The Saboteur rework, slice (a), 2026-12-02.
	const FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("regeneration"), /*bPerSecond=*/true);

	// THE LIVE MAXIMUM FIRST, so the pool below fills to it. Issue #1815: "Each
	// active minion reduces your maximum HP by 3%-6%" moves with a count no event
	// announces, so every step asks. Only a character with such a row pays more
	// than one look at its own `max_health` line.
	if (UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		if (Cataclysm->MaximumHealthMovesWithState())
		{
			Cataclysm->RefreshLiveMaximumHealth();
		}

		// AND A RESERVATION THAT GREW TAKES ITS SHARE. Issue #1833. "Each minion
		// reserves 100-500 hp" grows with a count no event announces, like the
		// live maximum above, so every step asks. Here rather than inside
		// `RefreshLiveMaximumHealth`, which runs only for a character whose
		// maximum moves with its state and would miss one whose reservation does.
		//
		// THE AURAS FIRST, ruled 2026-11-27: each held aura's reservation is asked again (a row whose figure moves with
		// the character's state moves it, and since issue #3021 so does the maximum it is a percentage of), an aura that
		// no longer fits the whole maximum is let go, newest first, and mana above the unreserved maximum comes down to
		// it, as health's does below. Nothing changes for a character holding no aura. BEFORE THE HEALTH HOLD, which
		// counts what auras hold under Water to Blood and would otherwise count the share of the maximum before.
		Cataclysm->RepriceAuraReservations();
		Cataclysm->HoldHealthToUnreserved();

		// AND ETERNAL HUNGER'S PART OF THE ABSORB DECAYS while its wearer is not leeching (V3a, 2026-11-25). Nothing
		// for a character holding none of it.
		Cataclysm->DecayLeechAbsorb(SecondsInStep);
	}

	// THE HEALTH STEP SAYS IT IS REGENERATION, and the other two do not bother
	// because Fervour reads health alone. The Masochist's Staunch node reduces
	// "the Fervour removed by your own health regeneration" specifically, which
	// is narrower than healing, so the source has to travel with the amount.
	// Leech pays through the same function and carries nothing, which is what
	// keeps that node off it. Issue #954.
	FGameplayTagContainer Regeneration;
	Regeneration.AddTag(UCataclysmFervour::RegenerationTag());

	// EACH RATE IS ASKED FOR RATHER THAN READ OFF ITS ATTRIBUTE. Issue #1038.
	// A bonus carrying a condition or a scale is never folded into a gameplay
	// attribute -- it would be stale the moment the character's state moved --
	// so reading the attribute answered the base rate for ever and nothing
	// reported it. The Masochist's Stigmatic capstone option, "each debuff on
	// you grants 4% increased health regeneration", is the first node to need
	// this and would have done nothing without it.
	//
	// THE ATTRIBUTE IS THE FALLBACK, NOT ZERO, and that difference matters.
	// `UCataclysmFervour::GainPerSecondStep` passes zero because nothing else
	// supplies its stat; all three rates here have a real base from the class
	// stat line, and `StatForSkill` returns the fallback whenever the pipeline
	// recorded nothing for the stat -- which is every enemy and every player
	// before its first refresh. Passing zero would delete their regeneration.
	//
	// NO TAGS, because nothing is happening. This is a pool coming back on its
	// own rather than a skill being used, so there is no event whose tags could
	// scope a modifier.
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const auto RateOf = [&](const TCHAR* Stat,
							const FGameplayAttribute& Attribute) -> float
	{
		const float Stored = AbilitySystem->GetNumericAttribute(Attribute);
		return Cataclysm ? Cataclysm->StatForSkill(FName(Stat),
												   FGameplayTagContainer(),
												   Stored)
						 : Stored;
	};

	// AND STANDING IN A PATCH OF GROUND YOU LEFT MAY HEAL YOU FASTER. The Fist's
	// Blood Pyre: "standing in your own pyre does you no harm and DOUBLES YOUR
	// HEALTH REGENERATION." One in the ordinary case, which is every character
	// in the game not standing in its own Blood Pyre. Issue #1162.
	//
	// ON THE RATE AND NOT ON THE GAIN, so it composes with everything else that
	// touches the rate rather than being applied after them. The two give the
	// same number today; they would not once a second scale existed.
	//
	// HEALTH ONLY. The row says "health regeneration", and mana and the energy
	// shield below are deliberately untouched.
	const float FromOwnGround =
		ACataclysmGroundZone::RegenerationScaleFor(Character);

	// THE RATE IN TWO PARTS: what the character regenerates anywhere, and the
	// extra its own pyre adds. With a scale of 2 the extra is the rate once
	// more, so the two parts add up to the doubled rate this step always paid.
	// With a scale of 1, which is every character not standing in its own
	// Blood Pyre, the extra is nought.
	//
	// A CHARACTER WITH NO HEALTH REGENERATION HAS NO EXTRA EITHER. The pyre
	// multiplies a rate, and nought multiplied is nought. A rate below nought is
	// treated as none, as `GainPerStep` treats it.
	// AND A BORROWED RELENTLESS, a share of the live maximum, the creature's own constant. 2026-12-16.
	// AND FLESH OATH, a share of what armour and damage reduction removed from hits in the last 10 seconds. 2026-12-21.
	const float HealthRate =
		RateOf(HealthRegenStat, UCataclysmVitalAttributeSet::GetHealthRegenAttribute())
		+ WornRelentlessRatePerSecond(AbilitySystem) + MitigationRegenerationRatePerSecond(AbilitySystem);
	const float ExtraRateFromOwnGround = FMath::Max(0.0f, HealthRate) * (FromOwnGround - 1.0f);

	// AND A ROW MAY MAKE A HEALING SKILL RESTORE MORE. Ruled 2026-10-09:
	// "Healing skills restore 30%-60% more HP", and Blood Pyre is a healing
	// skill. THE EXTRA ONLY: what the pyre adds is the health the skill
	// restores, and the character's base regeneration is not the skill's. With
	// a scale of 2 and 50% more, the whole rate is `rate * (1 + (2 - 1) * 1.5)`.
	// The stat is asked of this character, who is the patch's owner:
	// `RegenerationScaleFor` counts only patches this character left.
	const float ExtraRateWithRows = ExtraRateFromOwnGround > 0.0f
		? HealingSkillAmount(*AbilitySystem, ExtraRateFromOwnGround)
		: 0.0f;
	const float BaseGain = GainPerStep(HealthRate, SecondsInStep);
	const float ExtraGain = GainPerStep(ExtraRateWithRows, SecondsInStep);

	const float HealthBeforeStep = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	TopUp(*AbilitySystem, UCataclysmVitalAttributeSet::GetHealthAttribute(),
		  UCataclysmVitalAttributeSet::GetMaxHealthAttribute(),
		  GainPerStep(HealthRate + ExtraRateWithRows, SecondsInStep),
		  Regeneration);

	// AND A SHARE OF THE HEALTH THE PYRE RESTORED ARRIVES AS ENERGY SHIELD.
	// Ruled 2026-10-09: "Healing skills also restore 10%-20% of the healed
	// amount as energy shield".
	//
	// OF WHAT ARRIVED, read off health, because `TopUp` does not return it. A
	// character at full health gained nothing in this step and is given no
	// shield.
	//
	// ONE `TopUp` PAID THE BASE AND THE EXTRA TOGETHER, so the extra's part of
	// what arrived is worked out: the same share of what arrived as the extra
	// was of what was offered. A labelled judgement of 2026-10-09. Every rule
	// `TopUp` applies between the offer and the arrival treats the offer as one
	// amount, so none of them says which part it cut.
	if (ExtraGain > 0.0f)
	{
		const float HealthArrived = AbilitySystem->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetHealthAttribute()) - HealthBeforeStep;
		if (HealthArrived > 0.0f)
		{
			GiveHealingSkillShield(*AbilitySystem,
								   HealthArrived * ExtraGain / (BaseGain + ExtraGain));
		}
	}

	// THE MANA RATE IS KEPT, BECAUSE A KEYSTONE BELOW READS IT. Issue #1515.
	// The Long Game puts half of it into the energy shield, and asking for it a
	// second time down there would run the whole stat pipeline twice for one
	// number.
	const float ManaRate =
		RateOf(ManaRegenStat,
			   UCataclysmVitalAttributeSet::GetManaRegenAttribute());

	TopUp(*AbilitySystem, UCataclysmVitalAttributeSet::GetManaAttribute(),
		  UCataclysmVitalAttributeSet::GetMaxManaAttribute(),
		  GainPerStep(ManaRate, SecondsInStep));

	// WHETHER THIS CHARACTER HOLDS EITHER OF THE TWO KEYSTONES THAT CHANGE HOW
	// THE SHIELD RECHARGES. Issue #1515. Both are flags and both read zero for
	// every character that has not bought the node, so everything below behaves
	// exactly as it did for all of them.
	const auto HoldsFlag = [&](const TCHAR* Stat,
							   const FGameplayAttribute& Attribute) -> bool
	{
		// THE ATTRIBUTE-SET CHECK IS NOT OPTIONAL. Reading an attribute whose
		// set the component does not hold raises an engine ensure rather than
		// answering zero, and a creature carries no combat set at all.
		if (!Cataclysm || !Cataclysm->HasAttributeSetForAttribute(Attribute))
		{
			return false;
		}
		return Cataclysm->StatForSkill(FName(Stat), FGameplayTagContainer(),
									   AbilitySystem->GetNumericAttribute(
										   Attribute)) > 0.0f;
	};

	// THE SHIELD WAITS AND THE OTHER TWO DO NOT. Three seconds since the
	// character last took damage, restarted by taking damage again inside the
	// window, and damage over time restarts it as well. All three rules are
	// stated in the Energy Shield section of docs/Cataclysm_GDD_v2.md.
	//
	// ABLATIVE SUPPLIES A RATE INSIDE THAT WAIT RATHER THAN SHORTENING IT.
	// `Ritualist_keystone_c_kB`: "Your Energy Shield recharges while you are
	// taking damage, at half its usual rate." A shorter wait would recharge at
	// the FULL rate sooner, which is a different and stronger thing than the row
	// says. So the wait is untouched, `ShieldMayRefill` still answers the
	// question it always answered -- five assertions call it directly -- and
	// this scale decides what the character gets inside the window.
	//
	// ZERO IN THE DEFAULT BRANCH IS EXACTLY TODAY'S BEHAVIOUR, so the old `if`
	// is subsumed rather than removed.
	//
	// AND NO WAIT AT ALL IS THE FULL RATE INSIDE IT. Issue #1833, the small
	// engine halves: "Energy shield regeneration begins immediately after
	// taking damage with no delay" is the stronger thing Ablative is not, so it
	// is asked first and wins over Ablative's half.
	const float RechargeScale =
		(ShieldMayRefill(SecondsSinceLastDamage)
		 || HoldsFlag(ShieldRechargeHasNoDelayStat,
					  UCataclysmCombatAttributeSet::GetShieldRechargeHasNoDelayAttribute()))
			? 1.0f
			: (HoldsFlag(ShieldRechargesWhileDamagedStat,
						 UCataclysmCombatAttributeSet::GetShieldRechargesWhileDamagedAttribute())
				   ? AblativeRechargeFraction
				   : 0.0f);

	// AND THE LONG GAME ADDS A SECOND SOURCE, OUTSIDE THE WAIT ENTIRELY.
	// `Ritualist_keystone_d_kA`: "Your Mana Regeneration also restores your
	// Energy Shield, at half its rate." Mana regeneration is itself ungated, and
	// the row makes mana regeneration the thing that acts.
	//
	// INSIDE THE WAIT IT WOULD ONLY ADD RATE AT MOMENTS THE SHIELD IS ALREADY
	// RECHARGING, which is "increased Energy Shield Regeneration" -- and that is
	// `Ritualist_basic_spine_008` Warded Mind, a BASIC node in the same tree. A
	// keystone that duplicates a basic node beside it is not a keystone.
	// `docs/DECISIONS.md` carries that ruling and this sentence.
	const float FromMana =
		HoldsFlag(ManaRegenRestoresShieldStat,
				  UCataclysmCombatAttributeSet::GetManaRegenRestoresShieldAttribute())
			? ManaRate * ManaRegenToShieldFraction
			: 0.0f;

	const float ShieldRate =
		RateOf(EnergyShieldRegenStat,
			   UCataclysmVitalAttributeSet::GetEnergyShieldRegenAttribute())
			* RechargeScale
		+ FromMana;

	// AND ONLY UP TO THE RECHARGE CEILING: what is left of 100 after the
	// reduction the character carries. Issue #1833, ruled 2026-09-30: "Your
	// energy shield cannot recharge above 50% of its maximum" is
	// `energy_shield_recharge_ceiling_reduction` flat 50, the shape the healing
	// ceiling has (`healing_ceiling_reduction`). Regeneration only, a labelled
	// judgement of the same ruling: "recharge" is not leech or any other
	// restoration.
	const UCataclysmAbilitySystemComponent* Ceilinged =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const float RechargeCeilingShare = Ceilinged
		? 1.0f - FMath::Clamp(Ceilinged->StatAppliedTo(
								  FName(EnergyShieldRechargeCeilingReductionStat),
								  FGameplayTagContainer(), 0.0f),
							  0.0f, 100.0f) / 100.0f
		: 1.0f;
	// AND WHETHER THIS STEP FILLS IT. Issue #1833 group E part 2: "When your
	// energy shield fully recharges, release a nova". Below its maximum before
	// the step and at it after; a ceiling below the maximum means the shield
	// never fully recharges, a labelled judgement of 2026-10-02. A recharge only
	// runs after the wait with no damage taken, so one fill is one event.
	const float ShieldMaximum = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
	const float ShieldBefore = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
	TopUp(*AbilitySystem,
		  UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(),
		  UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(),
		  GainPerStep(ShieldRate, SecondsInStep), FGameplayTagContainer(),
		  RechargeCeilingShare);
	if (ShieldMaximum > 0.0f && ShieldBefore < ShieldMaximum
		&& AbilitySystem->GetNumericAttribute(
			   UCataclysmVitalAttributeSet::GetEnergyShieldAttribute()) >= ShieldMaximum)
	{
		if (UCataclysmAbilitySystemComponent* Recharged =
				Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			Recharged->NoteEnergyShieldRecharged();
		}
	}

	// AND THE RATE IS KEPT, for the minions sharing this shield. Issue #1515,
	// Shared Blood: their shields refill at the same share of their maximum.
	if (UCataclysmAbilitySystemComponent* Keeps =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		Keeps->NoteShieldRechargeRate(ShieldRate);
	}

	SharedBloodStep(Character, SecondsInStep, /*bFill=*/false);
	BoundBonesStep(Character);

	// AND THE SHADOW'S MARKS ARE KEPT UP: the Death trees' slice C6e (2026-11-25).
	if (UCataclysmAbilitySystemComponent* Marker = Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		Marker->MaintainShadowMarks();
	}

	// AND THE NECROMANCER'S ARMY: a permanent minion's live health, Mending Dead and Master's Edge on a thrall (the Death
	// line's finishing slice B, 2026-11-26). After Bound Bones, whose figure it leaves where it is.
	UCataclysmNecromancerArmy::Step(Character, SecondsInStep);
}

const TCHAR* UCataclysmRegeneration::SharedBloodStat =
	TEXT("minion_energy_shield_percent_of_yours");

const TCHAR* UCataclysmRegeneration::BoundBonesStat =
	TEXT("minion_health_percent_of_yours_per_other_minion");

void UCataclysmRegeneration::BoundBonesStep(AActor* Character)
{
	const AActor* Commander = UCataclysmCommand::CommanderOf(Character);
	const ACataclysmMinion* AsMinion = Cast<ACataclysmMinion>(Character);
	if (!Commander || (AsMinion && AsMinion->IsDeployable()) || UCataclysmSkillEffects::IsDead(Character))
	{
		return;
	}
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander));
	UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	if (!Theirs || !Mine || !Mine->GetSet<UCataclysmVitalAttributeSet>())
	{
		return;
	}

	// THE OTHER FOLLOWERS ALIVE, gadgets and traps left out; `ThingsCommandedBy` leaves out the dead and this one.
	int32 Others = 0;
	for (const AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Commander))
	{
		const ACataclysmMinion* Machine = Cast<ACataclysmMinion>(Follower);
		Others += (Follower != Character && (!Machine || !Machine->IsDeployable())) ? 1 : 0;
	}
	const float Percent = Theirs->StatForSkill(FName(BoundBonesStat), FGameplayTagContainer(), 0.0f);
	const float TheirMaximum = Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Added = FMath::Max(0.0f, TheirMaximum * FMath::Max(0.0f, Percent) / 100.0f * Others);
	const float Change = Added - Mine->BoundBonesHealthAdded;
	if (FMath::IsNearlyZero(Change))
	{
		return;
	}

	const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const float NewMaximum = FMath::Max(1.0f, Mine->GetNumericAttribute(MaxHealth) + Change);
	Mine->BoundBonesHealthAdded = Added;
	Mine->SetNumericAttributeBase(MaxHealth, NewMaximum);
	// A RISE IS GAINED AS HEALTH TOO, so "gains 5% of your maximum health" is health the minion has; a fall is held at
	// the new maximum and never kills.
	const float NewHealth = Change > 0.0f
		? Mine->GetNumericAttribute(Health) + Change
		: FMath::Min(Mine->GetNumericAttribute(Health), NewMaximum);
	Mine->SetNumericAttributeBase(Health, FMath::Clamp(NewHealth, 1.0f, NewMaximum));
}

void UCataclysmRegeneration::SharedBloodStep(AActor* Character, float SecondsInStep,
											  bool bFill)
{
	const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Character);
	if (!Minion)
	{
		return;
	}
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Minion->Summoner));
	UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(Character);
	if (!Theirs || !Mine || !Mine->GetSet<UCataclysmVitalAttributeSet>())
	{
		return;
	}

	const float Percent =
		Theirs->StatForSkill(FName(SharedBloodStat), FGameplayTagContainer(), 0.0f);
	if (Percent <= 0.0f)
	{
		return;
	}

	const float TheirMaximum = Theirs->MaximumEnergyShield();
	const float Maximum = FMath::Max(0.0f, TheirMaximum * Percent / 100.0f);
	Mine->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), Maximum);

	const FGameplayAttribute Shield = UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
	if (bFill || Mine->GetNumericAttribute(Shield) > Maximum)
	{
		Mine->SetNumericAttributeBase(Shield, Maximum);
		return;
	}

	const float TheirRate = Theirs->LastShieldRechargeRate();
	if (TheirRate <= 0.0f || TheirMaximum <= 0.0f || SecondsInStep <= 0.0f)
	{
		return;
	}
	TopUp(*Mine, Shield, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(),
		  Maximum * (TheirRate / TheirMaximum) * SecondsInStep);
}

bool UCataclysmRegeneration::EnergyShieldProtectsMana(const UAbilitySystemComponent* AbilitySystem)
{
	const UCataclysmAbilitySystemComponent* Asking = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	return Asking
		&& Asking->StatForSkill(FName(EnergyShieldProtectsManaStat), FGameplayTagContainer(), 0.0f) > 0.0f;
}

float UCataclysmRegeneration::LoseMana(UAbilitySystemComponent& AbilitySystem, float Loss, float* OutFromShield)
{
	if (OutFromShield)
	{
		*OutFromShield = 0.0f;
	}
	if (Loss <= 0.0f)
	{
		return 0.0f;
	}

	// THE SHIELD PAYS WHAT IT HOLDS FIRST, for a character whose shield protects its mana (D1-5, H1 and H2 ruled by
	// the coordinating session 2026-12-18): "the shield pays what it holds, mana the rest".
	float Left = Loss;
	const FGameplayAttribute Shield = UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
	if (EnergyShieldProtectsMana(&AbilitySystem) && AbilitySystem.HasAttributeSetForAttribute(Shield))
	{
		const float FromShield = FMath::Min(Left, FMath::Max(0.0f, AbilitySystem.GetNumericAttribute(Shield)));
		if (FromShield > 0.0f)
		{
			AbilitySystem.ApplyModToAttribute(Shield, EGameplayModOp::Additive, -FromShield);
			Left -= FromShield;
			if (OutFromShield)
			{
				*OutFromShield = FromShield;
			}
		}
	}

	// AND MANA THE REST, never below nought.
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	if (Left <= 0.0f || !AbilitySystem.HasAttributeSetForAttribute(Mana))
	{
		return 0.0f;
	}
	const float FromMana = FMath::Min(Left, FMath::Max(0.0f, AbilitySystem.GetNumericAttribute(Mana)));
	if (FromMana > 0.0f)
	{
		AbilitySystem.ApplyModToAttribute(Mana, EGameplayModOp::Additive, -FromMana);
	}
	return FromMana;
}

void UCataclysmRegeneration::PayDelayedHealsStep(AActor* Character, float SecondsInStep)
{
	if (SecondsInStep <= 0.0f || UCataclysmSkillEffects::IsDead(Character))
	{
		return;
	}
	UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	if (!AbilitySystem || AbilitySystem->GetDelayedHeals().IsEmpty())
	{
		return;
	}

	// TAKEN OUT OF THE COMPONENT BEFORE ANY IS PAID, so a share that comes back through `TopUp` cannot change the
	// list being walked. A share is marked as a delayed payment and is never held back again, so nothing is added
	// to the list during the walk; anything that were would be kept.
	TArray<FCataclysmDelayedHeal> Owed = AbilitySystem->GetDelayedHeals();
	AbilitySystem->SetDelayedHeals(TArray<FCataclysmDelayedHeal>());

	TArray<FCataclysmDelayedHeal> StillOwed;
	for (FCataclysmDelayedHeal& Heal : Owed)
	{
		// EVENLY OVER ITS TIME, AND THE LAST STEP PAYS THE WHOLE BALANCE, as a leech payment's does, so a heal never
		// lingers owing a fraction of a point.
		const float Paid = SecondsInStep >= Heal.SecondsLeft
			? Heal.Remaining
			: Heal.Remaining * SecondsInStep / Heal.SecondsLeft;
		if (Paid > 0.0f)
		{
			TopUp(*AbilitySystem, UCataclysmVitalAttributeSet::GetHealthAttribute(),
				  UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Paid, Heal.Healing,
				  /*CeilingShare=*/1.0f, /*bFromAPotion=*/false, /*bDelayedPayment=*/true);
		}
		Heal.Remaining -= Paid;
		Heal.SecondsLeft -= SecondsInStep;
		if (Heal.Remaining > 0.0f && Heal.SecondsLeft > 0.0f)
		{
			StillOwed.Add(Heal);
		}
	}
	StillOwed.Append(AbilitySystem->GetDelayedHeals());
	AbilitySystem->SetDelayedHeals(MoveTemp(StillOwed));
}
