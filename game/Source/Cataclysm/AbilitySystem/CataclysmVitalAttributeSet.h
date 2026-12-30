// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmAttributeAccessors.h"
#include "CataclysmVitalAttributeSet.generated.h"

/**
 * The three vitals, their maxima, their recovery rates, and the meta attribute
 * every source of damage routes through.
 *
 * Health, mana and energy shield all come from the same pipeline: a class base
 * plus per-level scaling plus flat values from gear, all multiplied once by the
 * sum of increases. Attributes contribute only to that sum. See the Stat
 * Calculation section of the design document.
 *
 * A maximum of zero is legitimate. Two of the three Demonic classes have no
 * energy shield at all, so MaxEnergyShield floors at zero rather than at one.
 * MaxHealth is the exception: a maximum of zero would collapse the health clamp
 * to a single point and make every percentage-of-maximum calculation divide by
 * zero, so it floors at one.
 */
UCLASS()
class CATACLYSM_API UCataclysmVitalAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UCataclysmVitalAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	/**
	 * Holds the BASE value of every vital attribute inside the same plain bounds
	 * `PreAttributeChange` holds the current value to. Issue #1096.
	 *
	 * WHY. `PreAttributeChange` clamps the CURRENT value only, and
	 * `ApplyModToAttribute` adds to the BASE. So a cost of 500 against 200 health
	 * left a base of -300 that the next 300 points of healing filled before the
	 * character gained anything, and a gain at a full pool raised a base above the
	 * maximum that the next spend came out of first. The engine's own header puts
	 * base clamping here.
	 *
	 * THE PLAIN BOUNDS ONLY. The three rules a creature's health has on top --
	 * cannot be hurt, phased out or asleep, and an Unholy Sigil's one health -- stay on the
	 * current value in `PreAttributeChange`, which is what every reader sees. A
	 * judgement, issue #1096's entry in `docs/DECISIONS.md`.
	 */
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

	/**
	 * Lowers Health to a lowered MaxHealth. Issue #2190; the reason is on the definition.
	 */
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	/**
	 * Notice a health change that no gameplay effect caused.
	 *
	 * WHY THIS EXISTS. Issues #971 and #1072. The two notifications below were
	 * reached only from `PostGameplayEffectExecute`, which a resolved gameplay
	 * effect reaches and a direct write to the attribute does not. Three routes
	 * lower a character's health and only the first is a gameplay effect:
	 *
	 *   a blow                a gameplay effect on the Damage meta attribute
	 *   a health cost         `UCataclysmSkillTemplate::TakeHealthCost`
	 *   a debt draining out   `UCataclysmHealthDebt::DrainIfDue`
	 *
	 * The last two call `UAbilitySystemComponent::ApplyModToAttribute`, so a
	 * Masochist paying health for every skill could empty its health without
	 * dying and cross every health threshold without any of them firing. The
	 * project owner played that character on 2026-08-31 and reported standing
	 * at zero health, alive, with every skill refused.
	 *
	 * WHY THIS HOOK. The engine calls it from
	 * `FActiveGameplayEffectsContainer::SetAttributeBaseValue`, which is where
	 * `ApplyModToAttribute` and `SetNumericAttributeBase` both end up, so it
	 * covers every route rather than the ones somebody remembered to wire.
	 *
	 * CONST BECAUSE THE ENGINE DECLARES IT SO, and it costs nothing: both
	 * notifications below read this set and change only things outside it, so
	 * both are const too and no cast is needed.
	 *
	 * IT FIRES FOR HEALTH AND NOT FOR MAXIMUM HEALTH, AND THAT IS A RULING.
	 * A character's share of its pool also moves when its MAXIMUM moves --
	 * taking off a large item, a passive point on maximum health, Water to
	 * Blood -- and no threshold re-asks then. Ruled on 2026-09-14 under the
	 * owner's delegation, issue #1095: a health threshold is about being
	 * hurt, so it is asked when health moves and not when the ceiling does.
	 * A character whose maximum fell below a threshold notices at its next
	 * hit or heal, which is the next time it is hurt or stops being.
	 */
	virtual void PostAttributeBaseChange(const FGameplayAttribute& Attribute,
										 float OldValue, float NewValue) const override;

protected:
	/**
	 * Tell the owning character its health has reached zero, once.
	 *
	 * HERE RATHER THAN IN THE CHARACTER, because this is the only place in the
	 * project that sees a hit land and what it left behind. Nothing watched
	 * health before issue #517, so a creature at zero health kept chasing and
	 * kept swinging.
	 */
	void NotifyIfHealthReachedZero() const;

public:
	/**
	 * The stat Eternal Army states on the commander: a follower of its does not die while the commander's health is
	 * above this per cent of its maximum, and is left at 1 health instead. The Death trees' slice C6d2 (2026-11-25).
	 * Read in `NotifyIfHealthReachedZero`.
	 */
	static constexpr const TCHAR* MinionCannotDieAboveHealthPercentStat = TEXT("minion_cannot_die_above_health_percent");

	/**
	 * Unbreaking's limit (`Ravager_keystone_a_kA`, the owner's Ravager tree edit of 2026-12-21): "While three or more
	 * enemies are within 4 metres of you, no single hit can take more than a quarter of your maximum health. A Boss's
	 * hits are not limited." The most one hit takes from health, in per cent of maximum health. Nought means no limit.
	 * Read in `PostGameplayEffectExecute`, where what a hit takes from health is settled.
	 */
	static constexpr const TCHAR* SingleHitCapPercentStat = TEXT("single_hit_cap_percent_of_maximum_health");

protected:

	/** Tell the character its health moved, so a health-triggered phase can
	 *  begin. Called from `PostGameplayEffectExecute` for a blow and from
	 *  `PostAttributeBaseChange` above for every other route. */
	void NotifyHealthChanged() const;

	/**
	 * Play the hit effect where the blow landed.
	 *
	 * HERE FOR THE SAME REASON NotifyIfHealthReachedZero IS: this is the one
	 * place in the project that sees a hit land, knows its damage type and knows
	 * who took it. Every blow from either side arrives through the Damage meta
	 * attribute, so one call covers player and enemy attacks alike.
	 *
	 * Draws nothing for a blow that was evaded or wholly mitigated, which is
	 * what makes the effect mean "that connected".
	 */
	void PlayImpactEffect(const FGameplayEffectModCallbackData& Data,
						  const struct FCataclysmIncomingHit& Hit,
						  const struct FCataclysmDamageResult& Outcome);

public:

	UPROPERTY(BlueprintReadOnly, Category = "Vitals", ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals", ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals", ReplicatedUsing = OnRep_Mana)
	FGameplayAttributeData Mana;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, Mana)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals", ReplicatedUsing = OnRep_MaxMana)
	FGameplayAttributeData MaxMana;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, MaxMana)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals", ReplicatedUsing = OnRep_EnergyShield)
	FGameplayAttributeData EnergyShield;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, EnergyShield)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals", ReplicatedUsing = OnRep_MaxEnergyShield)
	FGameplayAttributeData MaxEnergyShield;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, MaxEnergyShield)

	/**
	 * The maximum this set clamps the held shield against.
	 *
	 * NOT `GetMaxEnergyShield()`, AND THE DIFFERENCE IS A WHOLE CAPSTONE. Issue
	 * #1973. A row that SCALES `max_energy_shield` -- Hollow Crown grants 4%
	 * more for each minion held -- is never folded into the attribute, so the
	 * attribute holds the unscaled figure and clamping against it would refuse
	 * the shield the row grants. This forwards to
	 * `UCataclysmAbilitySystemComponent::MaximumEnergyShield`, which asks for
	 * the stat, and that one function is what the overlay drawing the bar asks
	 * too, so the bar and the clamp cannot disagree.
	 *
	 * IT FORWARDS RATHER THAN ANSWERING, so there is one place that decides and
	 * this is only how the attribute set reaches it.
	 *
	 * THE ATTRIBUTE IS THE ANSWER FOR AN ABILITY SYSTEM THAT IS NOT THIS
	 * PROJECT'S, which a test may build and which has no stat lines to ask.
	 */
	float MaximumEnergyShieldAsked() const;

	/**
	 * The plain bounds of each vital attribute, shared by `PreAttributeChange`
	 * for the current value and `PreAttributeBaseChange` for the base, so the
	 * two lists cannot drift apart. Issue #1096. An attribute with no bound here
	 * is left as it is.
	 */
	void ClampToPlainBounds(const FGameplayAttribute& Attribute, float& NewValue) const;

	/** Points of health restored per second, before increases. */
	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_HealthRegen)
	FGameplayAttributeData HealthRegen;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, HealthRegen)

	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_ManaRegen)
	FGameplayAttributeData ManaRegen;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, ManaRegen)

	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_EnergyShieldRegen)
	FGameplayAttributeData EnergyShieldRegen;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, EnergyShieldRegen)

	/**
	 * Percentage of damage dealt returned as health.
	 *
	 * The damage counted is what the target really took, after its mitigation
	 * and capped at the health it had left, and the amount is paid out over
	 * three seconds rather than at once. See the Leech section of
	 * docs/Cataclysm_GDD_v2.md.
	 *
	 * THIS COMMENT USED TO SAY "NOTHING READS THESE THREE YET" AND THAT HAD BEEN
	 * FALSE SINCE ISSUE #895, which built leech. `UCataclysmLeech::NoteHit`
	 * reads all three where a hit lands and `UCataclysmLeech::PayOutStep` pays
	 * them out. It is the same fault issue #900 recorded elsewhere for the blunt
	 * weapon stun roll, and it does the same harm: a comment saying a capability
	 * is missing is read as a reason not to look for it, and the handoff written
	 * on 2026-08-27 told the next session to check whether leech existed at all
	 * before building on it. Issue #1048.
	 *
	 * LIFE LEECH IS READ IN A SECOND PLACE SINCE ISSUE #1048.
	 * `UCataclysmLeech::NoteRetaliation` reads it where retaliation is paid, for
	 * a character holding the Masochist's Feeding Wound. Retaliation is not a
	 * hit, so it never reaches `NoteHit`, and that capstone option is what buys
	 * the exception. Mana leech and energy shield leech stay on attacks alone.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_LifeLeech)
	FGameplayAttributeData LifeLeech;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, LifeLeech)

	/** Percentage of damage dealt returned as mana. */
	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_ManaLeech)
	FGameplayAttributeData ManaLeech;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, ManaLeech)

	/** Percentage of damage dealt returned as energy shield. */
	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_EnergyShieldLeech)
	FGameplayAttributeData EnergyShieldLeech;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, EnergyShieldLeech)

	/**
	 * How many percentage points to take off the ceiling healing may reach,
	 * as a share of maximum health. Issue #988.
	 *
	 * The Masochist's Point of No Return keystone is its only source: "You
	 * cannot be healed above 50% of your maximum health, but you deal 25% more
	 * damage." A reduction of 50 puts the ceiling at half of maximum health.
	 *
	 *     ceiling = maximum * (100 - clamp(this, 0, 100)) / 100
	 *
	 * A REDUCTION RATHER THAN THE CEILING ITSELF, and the difference is not
	 * cosmetic. A stat holding the ceiling would need 0 to mean "no cap",
	 * which reads as "cannot be healed at all", and two sources of it would
	 * SUM in the flat bucket to 100 and remove the cap entirely. Written as a
	 * reduction the default of 0 means no cap with no sentinel, and two
	 * sources stack in the restrictive direction, which is the direction a
	 * player would expect two such nodes to stack in.
	 *
	 * IT REACHES ONLY `UCataclysmRegeneration::TopUp`, which is the one place
	 * health regeneration and life leech both restore health.
	 * `ACataclysmPlayerCharacter::Revive` writes health back directly rather
	 * than healing, so a respawn is not capped -- a respawn is a new life
	 * rather than healing. What else a respawn does was decided afterwards: it
	 * empties the class resource (issue #956) and clears everything temporary
	 * on the character (issues #1535 and #1013).
	 *
	 * HEALTH ONLY. The node says health, and mana and the energy shield go
	 * through the same function.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_HealingCeilingReduction)
	FGameplayAttributeData HealingCeilingReduction;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, HealingCeilingReduction)

	/**
	 * How many percentage points to take off the health that healing restores.
	 * Issue #41, slice 5.
	 *
	 *     restored = offered * (100 - clamp(this, 0, 100)) / 100
	 *
	 * NOT THE SAME THING AS THE CEILING ABOVE, and the two are easy to confuse.
	 * The ceiling says how HIGH healing may take a character; this says how much
	 * of each amount arrives. A character at half health with a 50% reduction is
	 * healed half as fast and may still reach full.
	 *
	 * IT COVERS EVERY ROUTE THAT RESTORES HEALTH -- regeneration, life leech and
	 * direct healing alike -- which the project owner ruled on 2026-09-12 from
	 * three options. So the rows that say "healing effects are reduced" reduce
	 * regeneration too, and the enchantment rows that name regeneration or leech
	 * ALONE are narrower modifiers that stack with this one. That difference
	 * between what a broad row says and what it now does is issue #1609.
	 *
	 * HEALTH ONLY, like the ceiling, and for its reason: mana and the energy
	 * shield come through the same function, and a stat named for healing that
	 * silently cut mana would make one word mean two things ten lines apart.
	 * Reducing the regeneration RATES of the other pools needs nothing new -- a
	 * Less multiplier on `mana_regen` reaches it through the stat pipeline.
	 *
	 * A REDUCTION RATHER THAN A MULTIPLIER, which is the ceiling's argument
	 * repeated because it holds here too. A stat holding the multiplier would
	 * need 0 to mean "no change", which reads as "no healing at all", and two
	 * sources of it would sum in the flat bucket to remove the effect. Written
	 * as a reduction, the default of 0 means no change with no sentinel, and two
	 * curses stack in the restrictive direction -- which is what a player
	 * expects two curses to do.
	 *
	 * IT IS READ IN `UCataclysmRegeneration::TopUp`, WHERE A PLAYER'S HEALTH
	 * ARRIVES. Health regeneration, life leech and, since issue #1608, the Fist
	 * Ultimate Living Pyre's returned health all go through it, for any
	 * character. Until #1608 the Pyre had its own route and read this stat
	 * itself.
	 *
	 * A THIRD ROUTE IS NOT REDUCED, AND THAT IS KNOWN RATHER THAN MISSED. The
	 * enemy modifier Sacrifice restores a quarter of a creature's maximum health
	 * when it devours a nearby ally, and reads neither this stat nor the
	 * ceiling. It writes a BASE value where the other two modify the current
	 * one, which is a decision of its own rather than a line to add. Issue
	 * #1611. THE COUNT IN THIS COMMENT SAID TWO UNTIL THAT WAS FILED: the
	 * sentence "the one place regeneration and leech both restore health" is
	 * exactly true and had been read twice as "the one place health is
	 * restored".
	 *
	 * ISSUES #1607 AND #1608 ARE CLOSED: Living Pyre's heal goes through `TopUp`,
	 * so the ceiling and this reduction reach it from one place. Ruled
	 * 2026-09-30.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Recovery", ReplicatedUsing = OnRep_HealingReceivedReduction)
	FGameplayAttributeData HealingReceivedReduction;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, HealingReceivedReduction)

	/**
	 * Meta attribute. Not replicated, and zeroed after every execution.
	 *
	 * Exists so that mitigation is resolved in exactly one place instead of
	 * being scattered across every effect that deals damage.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals|Meta")
	FGameplayAttributeData Damage;
	ATTRIBUTE_ACCESSORS(UCataclysmVitalAttributeSet, Damage)

	static TArray<FGameplayAttribute> GetAllAttributes();

protected:
	UFUNCTION() void OnRep_Health(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Mana(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxMana(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_EnergyShield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxEnergyShield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealthRegen(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ManaRegen(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_EnergyShieldRegen(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_LifeLeech(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ManaLeech(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_EnergyShieldLeech(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealingCeilingReduction(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealingReceivedReduction(const FGameplayAttributeData& OldValue);
};
