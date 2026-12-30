// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWoundBurst.h"

// The killing blow's record, read by `GoreFromDying` as `UCataclysmKillFervour::PayForTheKillingBlow` reads it.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"

const UCataclysmSkillTemplate* UCataclysmWoundBurst::WoundThatBursts(const AActor* Dying)
{
	const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Dying);
	if (!Theirs)
	{
		return nullptr;
	}

	// EVERY RUNNING EFFECT, AND THE SKILL EACH NAMES. A death is rare beside a hit, so this walk is paid once a death;
	// the ordinary effect names no skill, or one stating no burst, and is passed over at the first question.
	for (const FActiveGameplayEffectHandle& Handle : Theirs->GetActiveEffects(FGameplayEffectQuery()))
	{
		const FActiveGameplayEffect* Active = Theirs->GetActiveGameplayEffect(Handle);
		if (!Active)
		{
			continue;
		}

		const FGameplayEffectContextHandle& Context = Active->Spec.GetContext();
		const UCataclysmSkillTemplate* Skill = Cast<const UCataclysmSkillTemplate>(Context.GetAbilityInstance_NotReplicated());
		if (!Skill)
		{
			continue;
		}
		// THE SKILL AS ITS OWNER'S ROWS LEAVE IT AT THIS DEATH (issue #3098): the wound outlives the use that laid it, so a
		// row gained or lost since is what decides. `OnDeath` is a list, so a Burst sits beside any other word.
		const FCataclysmSkillShapeParams Rows = Skill->CurrentParams();
		if (!UCataclysmShapeParamRows::ListHolds(Rows.OnDeath, TEXT("Burst"))
			|| Rows.BurstPercentOfMaximumHealth <= 0.0f || Rows.OnDeathRangeCm <= 0.0f)
		{
			continue;
		}

		// THE AILMENT THE ROW NAMES, AND THIS EFFECT GRANTING IT: the wound. Another effect the same skill laid -- a
		// curse beside the bleed -- is not the wound and does not burst.
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Rows.Ailment);
		const FGameplayTag Wound = Kind
			? FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false)
			: FGameplayTag();
		if (!Wound.IsValid())
		{
			continue;
		}
		FGameplayTagContainer Granted;
		Active->Spec.GetAllGrantedTags(Granted);
		if (!Granted.HasTag(Wound))
		{
			continue;
		}

		// LAID BY THE SKILL'S OWN CASTER, still here: the instigator the running effect names. One the skill's caster did
		// not lay -- a copy a spread made in another's name -- is not this caster's wound.
		const AActor* Caster = Skill->GetAvatarActorFromActorInfo();
		if (!IsValid(Caster) || Context.GetInstigator() != Caster)
		{
			continue;
		}
		return Skill;
	}
	return nullptr;
}

const TCHAR* UCataclysmWoundBurst::BurstOpensTheWoundStat = TEXT("burst_opens_the_wound");

bool UCataclysmWoundBurst::OpensTheWound(const UCataclysmSkillTemplate* Skill)
{
	// ASKED OF THE CASTER WITH THE SKILL'S OWN TAGS: the row names Gravetouch's tag set, so it reaches that skill alone.
	const UCataclysmAbilitySystemComponent* Mine = Skill
		? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Skill->GetAvatarActorFromActorInfo()))
		: nullptr;
	return Mine && Mine->StatForSkill(FName(BurstOpensTheWoundStat), Skill->SkillTags, 0.0f) > 0.0f;
}

namespace CataclysmWoundBurstLaying
{
	/**
	 * Lay `Skill`'s wound on `Near` as its caster would lay it now (`BurstOpensTheWoundStat`): the ailment its current
	 * rows name, at their magnitude and chance with the caster's own chance added, in the caster's name and the skill's.
	 * Answers whether it was laid.
	 */
	bool LayTheWoundOn(AActor* Caster, AActor* Near, const UCataclysmSkillTemplate* Skill,
					   const FCataclysmSkillShapeParams& Rows)
	{
		// A BURST IS NEVER A CRITICAL STRIKE, so "Non-critical hits cannot inflict ailments" (D2-4) refuses it.
		if (!CataclysmChanceRolls::HitMayInflictAilments(Caster, /*bCritical=*/false))
		{
			return false;
		}
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Rows.Ailment);
		if (!Kind)
		{
			return false;
		}
		// A BLEED STILL NEEDS HEALTH TO REACH, as a stated bleed does; no blow's figure yet, so the shield answers.
		if (UCataclysmAilments::IsBleed(*Kind) && !UCataclysmAilments::BlowCanCarryABleed(Near, /*DealtToHealth=*/-1.0f))
		{
			return false;
		}
		FCataclysmStatedAilment Stated;
		Stated.ChancePercent = Rows.AilmentChancePercent;
		Stated.Magnitude = Rows.AilmentMagnitude;
		Stated.SkillTags = &Skill->SkillTags;
		Stated.bOfABlow = false;
		Stated.Skill = Skill;
		return UCataclysmAilments::LayStated(Caster, Near, *Kind, Stated);
	}
}

int32 UCataclysmWoundBurst::BurstFromDying(AActor* Dying)
{
	if (!IsValid(Dying))
	{
		return 0;
	}

	const UCataclysmSkillTemplate* Skill = WoundThatBursts(Dying);
	if (!Skill)
	{
		// The ordinary case: every death but one carrying a wound that bursts.
		return 0;
	}
	// THE SAME ROWS `WoundThatBursts` DECIDED WITH, asked again at the same death (issue #3098).
	const FCataclysmSkillShapeParams Rows = Skill->CurrentParams();

	// THE CASTER, AND THE DYING CREATURE ITS ENEMY: asked of the teams, as a kill's Fervour asks
	// (`UCataclysmKillFervour::PayForTheKillingBlow`), since a creature being marked dead is no target to
	// `UCataclysmTargeting::IsHostileTo`.
	AActor* Caster = Skill->GetAvatarActorFromActorInfo();
	if (!IsValid(Caster) || UCataclysmTeams::AttitudeBetween(Caster, Dying) != ETeamAttitude::Hostile)
	{
		return 0;
	}

	// ITS OWN MAXIMUM, READ NOW, while it still has an ability system to read: "10% of its maximum health".
	const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Dying);
	const float Maximum = Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	const float Damage = Maximum * Rows.BurstPercentOfMaximumHealth / 100.0f;
	if (Damage <= 0.0f)
	{
		return 0;
	}

	// THE ROW'S REACH WITH THE SKILL'S AREA OF EFFECT, ruled 2026-12-23: an explosion is a circle that strikes everyone in it.
	const float WithinCm = Rows.OnDeathRangeCm * Skill->AreaOfEffectMultiplier();
	// EVERY ENEMY OF THE CASTER'S WITHIN THAT OF WHERE IT FELL, the creature itself excluded by name, as
	// the curse spread excludes it: it is not dead yet to the search.
	TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(
		Dying->GetWorld(), Caster, Dying->GetActorLocation(), WithinCm);
	Caught.Remove(Dying);

	// THE CONSEQUENCE OF A DEATH, AS THE OVERKILL EXPLOSION IS (`UCataclysmSkillEffects::ExplodeForOverkill`): area damage,
	// not retaliated, never a critical strike, no weapon sub-type, no leech, and none of the caster's on-hit rows. AND
	// THE SKILL WHOSE WOUND IT IS, by name. See the header for each.
	FCataclysmHitDelivery Delivery;
	Delivery.bIsArea = true;
	Delivery.bCannotBeRetaliatedAgainst = true;
	Delivery.bCannotCriticallyStrike = true;
	Delivery.bCarriesNoWeaponSubType = true;
	Delivery.bCannotLeech = true;
	Delivery.bIsConsequenceOfADeath = true;
	Delivery.Skill = Skill;

	// AND THE WOUND OPENED ON EACH, FIRST, when a row says so (DTH-FST-H-1, 2026-12-19): see `BurstOpensTheWoundStat`.
	const bool bOpensTheWound = OpensTheWound(Skill);
	int32 Struck = 0;
	int32 Opened = 0;
	for (AActor* Near : Caught)
	{
		// ASKED AGAIN, because a blow earlier in this loop may have killed it through a chain.
		if (!IsValid(Near) || UCataclysmSkillEffects::IsDead(Near))
		{
			continue;
		}
		if (bOpensTheWound && CataclysmWoundBurstLaying::LayTheWoundOn(Caster, Near, Skill, Rows))
		{
			++Opened;
		}
		if (UCataclysmSkillEffects::ApplyDirectDamage(Caster, Near, Damage, Delivery))
		{
			++Struck;
		}
	}

	// AND IT IS SEEN TO BURST, as far as that strikes, and the wounds it opened.
	FCataclysmVisualPlace Bursts;
	Bursts.At = Dying->GetActorLocation();
	Bursts.Toward = Bursts.At + (Bursts.At - Caster->GetActorLocation()).GetSafeNormal2D() * 100.0;
	Bursts.RadiusCm = WithinCm;
	FCataclysmSkillVisuals::Play(Caster, Skill->LooksAs(), ECataclysmVisualMoment::Rupture, Skill->TypeItsEffectsAreDrawnAs(), Bursts);
	if (const FCataclysmAilmentKind* const Kind = Opened > 0 ? UCataclysmAilments::KindNamedInASkillRow(Rows.Ailment) : nullptr)
	{
		Skill->DrawWhatARowLaid(Caught, FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));
	}

	UE_LOG(LogCataclysm, Display,
		TEXT("%s died while %s's wound still ran on it and burst for %.0f, %.1f%% of its %.0f maximum health, striking "
			 "%d within %.1f m and opening the wound on %d."),
		*GetNameSafe(Dying), *Skill->SkillName, Damage, Rows.BurstPercentOfMaximumHealth, Maximum, Struck,
		WithinCm / 100.0f, Opened);
	return Struck;
}

int32 UCataclysmWoundBurst::GoreFromDying(AActor* Dying)
{
	const UCataclysmAbilitySystemComponent* Theirs =
		IsValid(Dying) ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Dying)) : nullptr;
	if (!Theirs)
	{
		return 0;
	}

	// THE BLOW THAT KILLED, AND A BLOW RATHER THAN A TICK, read as the kill's Fervour reads it. A TICK IS PASSED OVER, so
	// a creature the gore's own bleed kills -- the bleed names this skill -- sets off no second gore (slice WS4c, P9).
	const FCataclysmLastBlow& Blow = Theirs->GetLastBlow();
	if (!Blow.IsOnRecord() || Blow.KillingBlowDamage <= 0.0f || Blow.bDamageOverTime || Blow.bAreaSkillShareOnAnAlly)
	{
		return 0;
	}
	const UCataclysmSkillTemplate* Skill = Cast<const UCataclysmSkillTemplate>(Blow.Skill.Get());
	// AS ITS OWNER'S ROWS LEAVE IT AT THIS DEATH (issue #3098), which may be after the blow's use ended.
	const FCataclysmSkillShapeParams Rows = Skill ? Skill->CurrentParams() : FCataclysmSkillShapeParams();
	if (!Skill || !UCataclysmShapeParamRows::ListHolds(Rows.OnDeath, TEXT("Gore"))
		|| Rows.OnDeathRangeCm <= 0.0f)
	{
		// The ordinary case: every death but one a stating skill's blow dealt.
		return 0;
	}
	const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Rows.OnDeathAilment);
	if (!Kind)
	{
		UE_LOG(LogCataclysm, Warning, TEXT("'%s' states OnDeath=Gore and OnDeathAilment=%s, which names no ailment, so "
										   "its gore lays nothing."), *Skill->SkillName, *Rows.OnDeathAilment);
		return 0;
	}

	// ITS CASTER, STILL HERE, AND THE DYING CREATURE'S ENEMY: asked of the teams, since a creature being marked dead is no
	// target to `UCataclysmTargeting::IsHostileTo`.
	AActor* Caster = Skill->GetAvatarActorFromActorInfo();
	if (!IsValid(Caster) || UCataclysmTeams::AttitudeBetween(Caster, Dying) != ETeamAttitude::Hostile)
	{
		return 0;
	}

	// THE ROW'S REACH WITH THE SKILL'S AREA OF EFFECT, ruled 2026-12-23: an explosion is a circle that strikes everyone in it.
	const float WithinCm = Rows.OnDeathRangeCm * Skill->AreaOfEffectMultiplier();
	// EVERY ENEMY OF THE CASTER'S WITHIN THAT OF WHERE IT FELL, THE DYING CREATURE EXCLUDED BY NAME: it is
	// not dead yet to the search. "All enemies within 5 meters" are those around it, not it.
	TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(
		Dying->GetWorld(), Caster, Dying->GetActorLocation(), WithinCm);
	Caught.Remove(Dying);

	// AT THE ROW'S MAGNITUDE, the ailment's normal damage where it states none, IN THE CASTER'S NAME AND THE SKILL'S, so
	// every tick names Skull Splitter. No damage of the explosion's own: the sentence gives it only the bleed.
	// AND THE CASTER'S OWN CHANCE ADDED, as every stated ailment takes it.
	const float Magnitude =
		Rows.OnDeathAilmentMagnitude > 0.0f ? Rows.OnDeathAilmentMagnitude : 1.0f;
	FCataclysmStatedAilment Stated;
	Stated.Magnitude = Magnitude;
	Stated.SkillTags = &Skill->SkillTags;
	Stated.bOfABlow = false;
	Stated.Skill = Skill;
	int32 Laid = 0;
	for (AActor* Near : Caught)
	{
		if (!IsValid(Near) || UCataclysmSkillEffects::IsDead(Near))
		{
			continue;
		}
		if (UCataclysmAilments::LayStated(Caster, Near, *Kind, Stated))
		{
			++Laid;
		}
	}

	// AND IT IS SEEN TO BURST, as far as that reaches, away from whoever struck it, and the wounds it cut.
	FCataclysmVisualPlace Bursts;
	Bursts.At = Dying->GetActorLocation();
	Bursts.Toward = Bursts.At + (Bursts.At - Caster->GetActorLocation()).GetSafeNormal2D() * 100.0;
	Bursts.RadiusCm = WithinCm;
	FCataclysmSkillVisuals::Play(Caster, Skill->LooksAs(), ECataclysmVisualMoment::Gore, Skill->TypeItsEffectsAreDrawnAs(), Bursts);
	Skill->DrawWhatARowLaid(Caught, FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));

	UE_LOG(LogCataclysm, Display,
		TEXT("%s's blow killed %s, which exploded in gore: %s at %.1f times laid on %d within %.1f m."),
		*Skill->SkillName, *GetNameSafe(Dying), *Rows.OnDeathAilment, Magnitude, Laid,
		WithinCm / 100.0f);
	return Laid;
}
