// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "Engine/TimerHandle.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
// For what a blow resolved to, which this component records for the caller that
// applied it. Issue #1156.
#include "AbilitySystem/CataclysmDamageCalculation.h"
// For the last blow this character took, which a death reads to say who
// dealt it. Issue #41, slice 4.
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDoublesDamage.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmRegeneration.h"
// For the kinds of stack this component keeps a count of. Issue #1002. The
// header carries the enumerator and forward-declares this class, so including
// it here does not make a circle.
#include "AbilitySystem/CataclysmStacks.h"
// For the casts of a gadget's volley, kept by their use numbers (2026-12-21).
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmBelly.h"
#include "AbilitySystem/CataclysmEating.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMadnessFear.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"
#include "AbilitySystem/CataclysmMawPrey.h"
#include "AbilitySystem/CataclysmNeighbourHits.h"
#include "AbilitySystem/CataclysmOrbit.h"
#include "AbilitySystem/CataclysmStruckArea.h"
#include "AbilitySystem/CataclysmStruckOnce.h"
// For the potion heal this component carries. Issue #806. Its header
// forward-declares this class, so including it here does not make a circle.
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
// For the row a summoner's gadgets copy, kept as it was used. Ruled 2026-10-14.
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "CataclysmAbilitySystemComponent.generated.h"

struct FGameplayTag;
struct FCataclysmEnchantmentEffectRow;
// LIGHTNING ROD'S DEVICE, V5a: a pointer only, so the minion's header is not included here.
class ACataclysmMinion;
// CAT'S CRADLE'S SEEN WIRES, V5b2: pointers only.
class ACataclysmDeviceWire;

/**
 * An eye a skill has opened, which looses bolts until it closes: Null Bolt's skill enchantment (VOI-WND-H-2, 2026-12-23). See
 * `UCataclysmProjectileSkill::ProjectileOpensAnEyeSecondsStat`.
 */
struct FCataclysmOpenEye
{
	FVector At = FVector::ZeroVector;
	double ClosesAtSeconds = 0.0;

	/** How many bolts it has loosed. Read by tests. */
	int32 Bolts = 0;
};

/**
 * What `UCataclysmAbilitySystemComponent::ClearWhatDeathEnds` took away when a
 * player stood back up after dying. Issue #1535.
 *
 * READ FOR ONE LOG LINE, which is what lets somebody reading a play session see
 * what a death cleared without having to reproduce it.
 */
struct FCataclysmWhatDeathEnded
{
	/** Timed gameplay effects removed, a skill's cooldown among them. */
	int32 TimedEffects = 0;

	/** How many of those were a skill's cooldown. */
	int32 Cooldowns = 0;

	/** Stacks that were standing, every kind added together. */
	int32 Stacks = 0;

	/** Health that was owed and is not any more. */
	float HealthOwed = 0.0f;

	/**
	 * Delayed damage that was still to be drained and is not any more. Ruled 2026-10-12, for "25%-50% of damage
	 * taken is dealt over 4-8 seconds": a death clears the store. Not on the log line; a test reads it.
	 */
	float DelayedDamageOwed = 0.0f;

	/**
	 * Self buffs that were still running and were ended. A death leaves running auras alone: until issue #3201
	 * (2026-12-09) the stat `auras_end_at_death` ended them too, and was counted here as `AurasEnded`.
	 */
	int32 BuffsEnded = 0;
};

/**
 * One copy of a buff this character has given an ally, held so it can be taken
 * back. Issue #1833 group E part 4a: `UCataclysmSharedBuffs::Step` keeps the
 * list on the giver's component.
 *
 * KEYED BY A WEAK POINTER TO THE ALLY, so an ally that has gone leaves an entry
 * the next step drops rather than a pointer to freed memory.
 */
struct FCataclysmSharedBuffCopy
{
	/** Who carries it. */
	TWeakObjectPtr<AActor> Ally;

	/** The running self buff it copies, or none for the nearby-allies row. */
	TWeakObjectPtr<const UObject> Buff;

	/** True for "Nearby allies gain 10-20% more damage", which copies no buff. */
	bool bNearbyRow = false;

	/** The buff's scope, or an invalid tag for a copy that reaches everything. */
	FGameplayTag Scope;

	/** The handle the ally's `AddStatModifier` returned. */
	int32 Handle = 0;

	/** The More damage it grants, so a moved value is noticed. */
	float Value = 0.0f;
};

/**
 * One crowd-control immunity another character's skill has granted this one.
 * Issue #1833 group E part 4c: an aura that makes its caster immune gives the
 * same immunities to the allies inside it. `UCataclysmSkillTemplate::IsImmuneTo`
 * reads the list, so every question about immunity sees it.
 */
struct FCataclysmGrantedImmunity
{
	/** The effect's name as a skill row writes it: `Stun`, `Slow`, `Displacement`. */
	FName Kind;

	/** What granted it, so that one giver can take back exactly its own. */
	TWeakObjectPtr<const UObject> From;

	/** World time it lapses at when nothing takes it back or renews it. */
	float UntilSeconds = 0.0f;
};

/** What an aura's share on a character changes. War's Blood and Iron, 2026-11-25. */
enum class ECataclysmAuraShareKind : uint8
{
	/** Percent of armour removed, in the sum `ArmourRemovedPercentNow` reads. */
	ArmourRemoved,
	/** Percent slower the character moves. A slow: an actor immune to Slow ignores it. */
	MovementReduced,
	/** Percent faster the character moves. */
	MovementRaised,
};

/**
 * A share an aura holds on a character for as long as it keeps renewing it, as `FCataclysmGrantedImmunity` is held:
 * renewed every pulse, lapsing two pulses after the character leaves the ring. War's Blood and Iron, the owner's
 * ruling of 2026-11-25 and the coordinating session's of the same day (two pulses, no new linger).
 */
struct FCataclysmAuraShare
{
	ECataclysmAuraShareKind Kind = ECataclysmAuraShareKind::ArmourRemoved;

	/** What holds it, so that one aura renews and takes back exactly its own. */
	TWeakObjectPtr<const UObject> From;

	float Percent = 0.0f;

	/** World time it lapses at when nothing renews it. */
	float UntilSeconds = 0.0f;
};

/**
 * One step of a character's travel, as `UCataclysmAbilitySystemComponent::NoteTravelSampleAt` recorded it: when it
 * ended, in world seconds, how far it went, in flat centimetres, and how long it took, in seconds. Issue #3039.
 */
struct FCataclysmTravelStep
{
	double EndedAtSeconds = 0.0;
	float Cm = 0.0f;
	float Seconds = 0.0f;
};

/**
 * Raised by `UCataclysmAbilitySystemComponent::ActOnEvent` for every event, with
 * the event's name. Issue #1821.
 */
DECLARE_MULTICAST_DELEGATE_OneParam(FCataclysmOnActionEvent, FName);

/**
 * Raised by `UCataclysmAbilitySystemComponent` when its character begins
 * channelling and when it stops, with whether it is channelling now. Ruled
 * 2026-10-08.
 */
DECLARE_MULTICAST_DELEGATE_OneParam(FCataclysmOnChannellingChanged, bool);

/**
 * Raised by `UCataclysmAbilitySystemComponent` when its character's skill-use slow begins and when it ends, with
 * whether it is slowed now. The owner's ruling of 2026-12-06: 30% less movement speed while a skill is in use.
 */
DECLARE_MULTICAST_DELEGATE_OneParam(FCataclysmOnSkillUseSlowChanged, bool);

/**
 * The state the Berserker's Wrath or Frenzy holds a character in, or none. The Berserker's states,
 * `plan_death_and_war.md` slice B29, 2026-11-25. `FCataclysmBerserkerStates` decides when one begins and ends; the
 * ability system component only holds it, so `CurrentConditions` can read it for `in_wrath` and `in_frenzy`.
 *
 * NOT A UENUM: nothing reflected reads it, and it is never saved. A state is a thing that happens in a fight.
 */
enum class ECataclysmBerserkerState : uint8
{
	None,
	Wrath,
	Frenzy,
};

/**
 * The project's ability system component.
 *
 * Exists as a subclass from the start so that behaviour common to every actor
 * with abilities has somewhere to live without a later refactor touching every
 * character class.
 *
 * It also owns the input side of the ability system. A key press does not name
 * an ability; it names a SLOT, as a Slot.* gameplay tag. Whichever granted
 * ability carries that tag is the one that runs. See CataclysmAbilitySlots in
 * CataclysmGameplayAbility.h for where the slot list and the tag list meet.
 */
UCLASS()
class CATACLYSM_API UCataclysmAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UCataclysmAbilitySystemComponent();

	/**
	 * The share of a stated knockback distance the NEXT displacement of this
	 * target actually moves it, recording that displacement as happening now.
	 *
	 * THE RULE, from "Stun and the Anti-Stun-Lock Rule" in
	 * docs/Cataclysm_GDD_v2.md and decided on issue #302: each displacement
	 * applied to a target already displaced within the last 5 seconds moves it
	 * HALF AS FAR as the one before -- the full distance, then half, then a
	 * quarter. The count resets once 5 seconds pass in which that target is not
	 * displaced at all.
	 *
	 * SO REPEATED SHOVES CANNOT HOLD A TARGET AT THE FAR END OF A ROOM. Four
	 * metres, then two, then one is seven metres in total and nothing worth
	 * measuring after that. That is the failure the rule was written for.
	 *
	 * WHY THE COUNT LIVES ON THIS COMPONENT. It belongs to the TARGET and has to
	 * outlive the skill that caused it, because the second shove is usually a
	 * different skill and often a different actor. This component is what every
	 * hittable thing has: being hit goes through
	 * UCataclysmSkillEffects::ApplyHit, which requires one. So it covers the
	 * player, every enemy and every minion in both directions, which issue #310
	 * settled the design needs. The shared character base was the first choice
	 * and was wrong, because a thing can be hit without being one.
	 *
	 * NO DAMAGE THRESHOLD, NO IMMUNITY FLAG AND NO BOSS EXEMPTION, unlike the
	 * stun rule. A boss is pushed under the same halving as anything else,
	 * because a boss pushed four metres is still fighting while a boss held still
	 * is not a fight.
	 *
	 * @return 1.0 for the first displacement in a window, then 0.5, 0.25, and so
	 *         on. Never zero, so a shove always visibly shoves. Issue #628.
	 */
	float TakeNextDisplacementShare();

	/**
	 * How many times this has been displaced inside the current window, without
	 * counting a new one or resetting anything. Read by tests.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Abilities")
	int32 DisplacementsInWindow() const;

	/**
	 * Records that the key for this slot went down. Does not activate anything yet. `AimAt` is the point under the cursor,
	 * for a key an item turned into a gadget or a trap; null for a press that points nowhere.
	 */
	void AbilityInputTagPressed(const FGameplayTag& InputTag, const FVector* AimAt = nullptr);

	/** Records that the key for this slot came up. */
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

	/**
	 * Activates whatever the presses recorded this frame asked for, then clears
	 * the record. Called once per frame from the player controller.
	 *
	 * WHY THIS IS DEFERRED RATHER THAN ACTIVATING ON THE KEY PRESS ITSELF.
	 * Enhanced Input fires its delegates part-way through the frame, and more
	 * than one can fire before the frame's input is complete. Doing the work at
	 * one known point means every ability activated in a frame sees the same
	 * state, rather than a result that depends on the order the engine happened
	 * to deliver two key presses in.
	 */
	void ProcessAbilityInput();

	/**
	 * Forgets every press and release not yet processed, and tells every running
	 * ability its input was released.
	 *
	 * Needed when input stops arriving for a reason the ability cannot see: the
	 * pawn is unpossessed, the player opens a menu, the game pauses. Without it
	 * an ability waiting on a key release waits for one that will never come.
	 *
	 * IT DOES NOT FORGET WHICH KEYS HAVE SAID WHY THEY WERE REFUSED (`SlotKeysRefusalSaid`): the player controller
	 * calls it on every paused and every stunned frame, and a key held across those is still the same press.
	 */
	void ClearAbilityInput();

	/**
	 * Forgets which slot keys are down and which of them have already said why a press was refused, so each one's next
	 * refused press says why again. For the pawn being let go, when no release will arrive for a key held at that moment. Called by
	 * `ACataclysmPlayerController::OnUnPossess`.
	 */
	void ForgetHeldSlotKeys();

	/**
	 * End every use that nothing is left to end (`EndAUseNothingWillEnd`): the skill of `Asked`, when that is valid, and every
	 * skill whose whole run keeps others waiting. Asked as a key asks for a skill, the basic attack's included, so no player has
	 * to take a weapon off to have a key back, whatever left the use open. 2026-12-24.
	 */
	void EndUsesNothingWillEnd(FGameplayAbilitySpecHandle Asked = FGameplayAbilitySpecHandle());

	/** How many "PRESS UNANSWERED" lines this component has written. Read by tests. */
	int32 PressesUnansweredCount() const
	{
		return PressesUnanswered;
	}

	/** How many "PRESS REFUSED" lines this component has written. Read by tests. */
	int32 PressRefusalsSaidCount() const
	{
		return PressRefusalsSaid;
	}

	/**
	 * Grants an ability into a slot the CALLER names, rather than the slot the
	 * ability class declares.
	 *
	 * WHY THIS EXISTS ALONGSIDE UCataclysmAbilitySet. An ability set reads each
	 * ability's own declared slot, which is right for a starting kit where every
	 * ability knows where it belongs. It cannot express what a weapon does: the
	 * equipped weapon decides which skill sits in each of the six slots, so the
	 * slot is a property of the pairing and not of the ability. It is also what
	 * lets one placeholder class stand in for six different slots while the real
	 * skills are undesigned.
	 *
	 * @return the granted spec's handle, or an invalid handle if nothing was
	 *         granted, which happens on a client, with no ability class, or with
	 *         a slot of None.
	 */
	FGameplayAbilitySpecHandle GiveAbilityInSlot(
		TSubclassOf<UGameplayAbility> AbilityClass,
		ECataclysmAbilitySlot Slot,
		int32 Level = 1,
		UObject* SourceObject = nullptr);

	// -- The three-bucket stat pipeline's modifiers -------------------------
	//
	// WHY THESE LIVE HERE AND NOT AS ATTRIBUTES. UCataclysmStatPipeline scopes
	// every modifier by the tags of the SKILL IN HAND, so a character's
	// increased fire damage has no single value: it is one number for a skill
	// tagged Element.Demonic and another for one that is not. A gameplay
	// attribute is one number per character, so it cannot express that. This
	// list is what an aggregated attribute would be if the engine could scope by
	// the ability being used.
	//
	// WHAT PUTS THINGS IN IT. Two kinds of skill, and each takes back what it put
	// in: a self buff adds to its own caster while it runs, and an aura adds to
	// the allies standing inside it. Issue #166 is the first thing that needed a
	// route into it at all. Gear and spent passive points do not use it; they
	// reach a character through the stat line, which is `StatInputs` below.

	/**
	 * Add a modifier and get a handle that takes it away again.
	 *
	 * @return a handle, always positive, or 0 if the modifier was refused.
	 *         UCataclysmStatPipeline::ValidateModifier decides; a More
	 *         multiplier from a source that may not grant one is refused here
	 *         rather than silently ignored at evaluation time.
	 */
	int32 AddStatModifier(const FCataclysmStatModifier& Modifier);

	/** Take a modifier away. False when the handle is unknown or already gone. */
	bool RemoveStatModifier(int32 Handle);

	/** Change a live modifier's magnitude. False when the handle is unknown. */
	bool SetStatModifierValue(int32 Handle, float NewValue);

	/** A live modifier's magnitude, or zero when the handle is unknown. */
	float GetStatModifierValue(int32 Handle) const;

	/**
	 * Every modifier this character currently carries, for the pipeline.
	 *
	 * Returned by reference and not by value because a hit evaluates this on
	 * every target it touches.
	 */
	const TArray<FCataclysmStatModifier>& GetStatModifiers() const
	{
		return StatModifiers;
	}

	/**
	 * Leech this character has been promised and not yet been paid. Issue #895.
	 *
	 * A LIST RATHER THAN A RUNNING TOTAL, because the design gives every hit its
	 * own payout, 3 seconds by default and longer under `leech_payout_rate`
	 * (`UCataclysmLeech::PayoutSecondsFor`, #1618), and says they run alongside
	 * one another: "A character hitting continuously therefore reaches a steady
	 * state of roughly three hits' worth of leech in flight." One total could
	 * not express three payments with three different deadlines.
	 *
	 * IT EMPTIES ITSELF. UCataclysmLeech::PayOutStep drops a payment as soon as
	 * its balance or its time is gone, so a character that stops fighting stops
	 * carrying anything within the time its last payment was made with: three
	 * seconds by default, six under "Your leech pays out 50% more slowly".
	 */
	const TArray<FCataclysmLeechPayment>& GetLeechPayments() const
	{
		return LeechPayments;
	}

	/**
	 * The charges in one of the four potion slots. Issue #806.
	 *
	 * STORED HERE AND RULED IN `UCataclysmPotions`, as the stacks are: this
	 * component keeps the numbers and that library decides what changes them.
	 * Every character has the four counts; only a player character is ever
	 * credited a kill or given a drink.
	 *
	 * @return 0 for a slot outside the four
	 */
	float GetPotionCharges(int32 Slot) const
	{
		return Slot >= 0 && Slot < UCataclysmPotions::SlotCount ? PotionCharges[Slot] : 0.0f;
	}

	/** Set one slot's charges, held between 0 and the maximum. */
	void SetPotionCharges(int32 Slot, float Charges)
	{
		if (Slot >= 0 && Slot < UCataclysmPotions::SlotCount)
		{
			PotionCharges[Slot] = FMath::Clamp(Charges, 0.0f, UCataclysmPotions::MaxCharges);
		}
	}

	/** The potion heal being paid out, if any. */
	const FCataclysmPotionHeal& GetPotionHeal() const { return PotionHeal; }

	/** Replace the potion heal: a drink starts one, a step pays it down. */
	void SetPotionHeal(const FCataclysmPotionHeal& Heal) { PotionHeal = Heal; }

	/**
	 * Potions drunk since entering this dungeon, which Diminishing Returns
	 * counts. Back to 0 when `UCataclysmPotions::RefillAll` fills the slots.
	 */
	int32 GetPotionsDrunk() const { return PotionsDrunk; }
	void SetPotionsDrunk(int32 Drunk) { PotionsDrunk = FMath::Max(0, Drunk); }

	/**
	 * The sum of increases that produced this character's attack damage.
	 *
	 * WHY A FINISHED ATTRIBUTE IS NOT ENOUGH. `AttackDamage` is
	 * `(base + flat) x (1 + increases)` with the increases already applied and
	 * no longer visible. A CONDITIONAL increase -- increased damage against
	 * Demonic enemies -- has to join that same bracket rather than becoming a
	 * second multiplier, and the design says so outright: "a conditional
	 * increase joins the increases bracket rather than becoming a third
	 * multiplier. That is what Diablo 4 and Last Epoch both do." Knowing the
	 * bracket is what lets a hit reopen it.
	 *
	 * THE DIFFERENCE IS LARGE. A character at +125% increased damage striking a
	 * matching enemy with a top-tier +400% affix deals 6.25 times its base if the
	 * two add and 11.25 times if they multiply.
	 *
	 * A FRACTION, NOT A PERCENTAGE. 1.25 for +125%.
	 *
	 * AND THE PIPELINE DOES NOT REPORT IT THAT WAY, which is what issue #963
	 * was: `FCataclysmStatBreakdown::SumOfIncreases` is in percentage points,
	 * this field is a fraction, and the one writer passed the first straight
	 * into the second. Every reader here treats it as a fraction, so the
	 * conversion belongs at the writer and `SetAttackDamageIncreases` says so.
	 * The error cancelled whenever the conditional part was zero, which is why
	 * it went unnoticed: the damage is
	 * `weapon x percent x (1 + I + C) / (1 + I)`, and with C at zero that
	 * last factor is one for any I at all, right or wrong.
	 */
	float GetAttackDamageIncreases() const
	{
		return AttackDamageIncreases;
	}

	/**
	 * Written by UCataclysmPlayerClassStats::ApplyTo when it writes the stat.
	 *
	 * A FRACTION. `Breakdown.SumOfIncreases` is in percentage points, so the
	 * caller divides by 100. Issue #963.
	 */
	void SetAttackDamageIncreases(float Increases)
	{
		AttackDamageIncreases = Increases;
	}

	/**
	 * The same sum, worked out again for one skill and this character's state.
	 *
	 * A FRACTION, like `GetAttackDamageIncreases`, and it differs from that one
	 * by exactly the modifiers that could not be judged when the attribute was
	 * written: those scoped to a skill's tags and those carrying a condition.
	 * A hit needs both -- the stored one to take the attribute apart, this one
	 * to put it back together -- because otherwise a bonus that depends on the
	 * character's health would be divided straight back out again. Issue #958.
	 *
	 * ASKED FRESH EVERY TIME, for the reason `CurrentConditions` gives: the
	 * answer is true at this instant and may be false at the next.
	 *
	 * IT ANSWERS THE STORED FIGURE when nothing was recorded for attack damage,
	 * which is the ordinary case for an enemy and for a player before its first
	 * stat refresh.
	 */
	float AttackDamageIncreasesForSkill(
		const FGameplayTagContainer& SkillTags,
		float SkillHealthCostPercent = -1.0f,
		float MetresMovedBeforeBlow = -1.0f,
		float TargetDistanceMetres = -1.0f,
		bool bTargetIsStaggered = false,
		const AActor* Target = nullptr,
		int32 EnemiesStruckTogether = -1,
		float MetresCharged = -1.0f,
		float ChargeRangeMetres = -1.0f) const;

	/**
	 * The increases this character carries for a named stat, as a fraction.
	 * 0.25 means twenty-five per cent. Issue #898.
	 *
	 * THE INCREASES AND NOT THE VALUE, AND THAT IS THE WHOLE REASON IT EXISTS.
	 * `StatForSkill` returns `(base + flat) * (1 + increases)`, so a stat with
	 * no base returns ZERO however large its increases are. The three minion
	 * stats have no base and can have none: no class line names them, and a
	 * minion's damage, health and attack interval come from its own type row
	 * rather than from its summoner's character sheet.
	 *
	 * So the caller supplies the figure. A minion asks what its summoner's gear
	 * adds and applies it to its own number.
	 * `test_every_stat_is_one_the_game_supplies` in
	 * `tools/tests/test_passive_effects_match_the_node_text.py` records the same
	 * trap for authored rows: "an increase multiplies a base, so a stat nothing
	 * supplies is worth zero. That failure is silent."
	 *
	 * `SumOfIncreases` IS SAFE WHERE THE VALUE IS NOT, because it is accumulated
	 * from the modifiers alone and never multiplied by the base.
	 *
	 * NOTHING RECORDED MEANS NOTHING ADDED, which is ordinary rather than a
	 * fault: an enemy is never given a character stat line, and a player has
	 * none until its first refresh.
	 *
	 * @param Stat  the stat name, as the data file spells it
	 * @param Tags  what to test a scoped modifier against. A minion passes its
	 *              own tags, so a modifier naming minions applies and one naming
	 *              a skill does not
	 * @param AskingMinion  the minion the figure is for, or none. A GADGET'S OWN
	 *              READINGS ARE JUDGED WITH IT (`ACataclysmMinion::FillGadgetReadings`:
	 *              the Fervour Overclock holds on it, its health, the fall below a
	 *              quarter), so Overclock, Last Stand Protocol and Jury Rigged reach
	 *              the firing time of a Bolt Turret and a Ballista. Until 2026-12-21
	 *              nobody named the machine here, and those rows gave it nothing.
	 */
	float IncreasesForStat(FName Stat, const FGameplayTagContainer& Tags,
						   const AActor* AskingMinion = nullptr) const;

	/**
	 * Spell damage for one spell's blow, in the two parts `UCataclysmSkillEffects::ApplyHit` prices a spell from.
	 * Issue #3019, ruled by the coordinating session on 2026-12-02: "'increased spell damage' raises the WHOLE spell hit
	 * wherever it stands ALONE". Until then every increase on the stat multiplied the flat spell damage alone -- which
	 * only the Ritualist's class line supplies, so for every other class the Wand's implicit was worth nothing.
	 *
	 * `OutAdded` is the spell damage added to the hit beside the weapon's part: the line's figure, asked as
	 * `StatForSkill` asks it with the same facts, with the rows that raise the whole hit left out of it.
	 * `OutWholeHitIncreases` is those rows' increases, A FRACTION, which join the blow's increases bucket, so they raise
	 * the weapon's part and the added spell damage both, once.
	 *
	 * THE ROWS THAT RAISE THE WHOLE HIT ARE THE INCREASES THAT STAND ALONE (`RaisesAWholeSpellHit`, reading
	 * `FCataclysmStatModifier::bStandsAlone`): the Wand's and the Staff's implicits, the rolled affix "Increased spell
	 * damage", the Ritualist's spell damage nodes, and an enchantment or random buff stating spell damage alone. NOT THE
	 * SPELL HALF OF A PAIR. "Increased damage" on a passive node, an enchantment, the empire tree or a buff is written as
	 * two rows, one on `attack_damage` and one on `spell_damage` (ruled 2026-08-25), and the `attack_damage` one already
	 * reaches the whole hit; taking the `spell_damage` one there too would count the sentence twice on every spell, so
	 * it keeps multiplying the added spell damage alone.
	 *
	 * NOTHING RECORDED MEANS THE CALLER'S FIGURE AND NO WHOLE-HIT INCREASE, for the reason `StatForSkill` returns its
	 * fallback. A REMOVED STAT ADDS NOTHING AND RAISES NOTHING.
	 */
	void SpellDamagePartsForSkill(const FGameplayTagContainer& SkillTags, float Fallback,
								  float SkillHealthCostPercent, float TargetDistanceMetres, bool bTargetIsStaggered,
								  const AActor* Target, int32 EnemiesStruckTogether, float MetresCharged,
								  float ChargeRangeMetres, float& OutAdded, float& OutWholeHitIncreases) const;

	/**
	 * Whether a `spell_damage` row raises a spell's whole hit rather than its added spell damage: an increase whose
	 * writer marked it as standing alone. See above.
	 */
	static bool RaisesAWholeSpellHit(const FCataclysmStatModifier& Row);

	/**
	 * A stat's whole multiplier, `(1 + increases) * more`, judged against the
	 * character being struck. Issue #1515, for minion damage.
	 *
	 * `IncreasesForStat` ABOVE, WITH A TARGET AND WITH THE "MORE" BUCKET. Set
	 * Upon asks for an increase and Set the Pack On for a "more", both "against
	 * enemies you have damaged in the last 2 seconds", which is a question about
	 * the enemy a minion is swinging at. `IncreasesForStat` builds its state
	 * with no target, so a row asking about one refuses there.
	 *
	 * THE SAME STATE OTHERWISE, built by `CurrentConditions` on THIS component.
	 * Called on the summoner's, a row such as `seconds_after_summon` reads the
	 * summoner's clock here exactly as it does through `IncreasesForStat`.
	 *
	 * NOTHING RECORDED MEANS ONE. The increases' half is floored at zero, as
	 * the minion's multiplier always was, so a reduction past -100% deals
	 * nothing rather than negative damage.
	 *
	 * `SharedConditions`, WHEN GIVEN, STANDS IN FOR `CurrentConditions()` with no target: the state the army's live
	 * re-read builds once for all of one commander's minions (`UCataclysmNecromancerArmy::Step`, the minions-update-live
	 * slice, step 3, 2026-12-20), since building it walks every character in the world. A target given with it is
	 * still judged.
	 */
	float MultiplierForStatAgainst(FName Stat, const FGameplayTagContainer& Tags,
								   const AActor* Target, const AActor* AskingMinion = nullptr,
								   const FCataclysmStatConditions* SharedConditions = nullptr) const;

	/**
	 * A count that rises whenever something its minions' live figures are read from may have moved: its stat line
	 * (`SetStatInputs`: gear, passives, tree nodes, and a level's refresh) and a skill's level
	 * (`ACataclysmPlayerState`). `UCataclysmNecromancerArmy::Step` re-reads a minion whose last read saw a different
	 * count, and skips one that saw this one until its once-a-second re-read. The coordinating session's ruling of
	 * 2026-12-20 (the minions-update-live slice, step 3), after the re-read on every step measured 1,468 microseconds
	 * added to a step for 30 minions.
	 */
	uint32 GetMinionFiguresCount() const { return MinionFiguresCount; }

	/** Raises `GetMinionFiguresCount`. Defined in the .cpp. */
	void NoteMinionFiguresMayHaveMoved();

	/**
	 * A figure with only this character's modifiers on `Stat` that NAME
	 * `Named` among their required tags applied to it, asked with `Tags` and
	 * against `Target`. Issue #1833, deployable Part 1: a deployable's blow reads
	 * its summoner's `attack_damage` rows scoped to `Type.Deployable`, and only
	 * those, because a minion takes nothing else of its summoner's
	 * ("everything else is blocked unless a modifier names minions", and the
	 * coordinating session's ruling of 2026-09-25 that a modifier naming gadgets
	 * reaches a gadget's blow).
	 *
	 * The figure is the base: the answer is (figure + flat) x (1 + increases) x
	 * more, over the naming modifiers alone, floored at nothing. With none, the
	 * figure comes back unchanged.
	 *
	 * `AskingMinion`, WHEN GIVEN, IS THE MACHINE STRIKING, and a gadget's own readings are judged with it, as
	 * `IncreasesForStat` says: the Saboteur's Overcharge, Last Stand Protocol and Jury Rigged on a Bolt Turret's blow
	 * (2026-12-21).
	 */
	float StatNamingTagAppliedTo(FName Stat, const FGameplayTag& Named, float Figure,
								 const FGameplayTagContainer& Tags,
								 const AActor* Target,
								 float MinionSecondsActive = -1.0f,
								 const AActor* AskingMinion = nullptr) const;

	/**
	 * `StatNamingTagAppliedTo` over the rows that name ANY of `Named`, each row once. For a machine's own blow, which
	 * reads the rows naming `Type.Deployable` or `Type.Gadget` (the coordinating session's ruling of 2026-11-25: `Type.Gadget` on every machine that is not a trap, so a row
	 * meaning gadgets alone can say so; a row naming `Type.Deployable` still reaches gadgets and traps both).
	 */
	float StatNamingTagAppliedTo(FName Stat, const FGameplayTagContainer& Named, float Figure,
								 const FGameplayTagContainer& Tags,
								 const AActor* Target,
								 float MinionSecondsActive = -1.0f,
								 const AActor* AskingMinion = nullptr) const;

	/**
	 * Whether a removal reaches this stat, for these tags, right now. Issue #1791.
	 *
	 * FOR A CONSUMER THAT DOES NOT GET THE STAT'S VALUE FROM THE PIPELINE. A
	 * reader that asks `StatForSkill`, or reads an attribute
	 * `UCataclysmPlayerClassStats::ApplyTo` wrote, already gets nothing for a
	 * removed stat, because `UCataclysmStatPipeline::Evaluate` multiplies the
	 * finished figure by nothing. Two things are not read that way. The basic
	 * attack's mana on hit is its slot's own figure rather than a stat, and the
	 * mana a character is standing on is a current value that nothing lowers
	 * when its maximum goes. `UCataclysmSkillTemplate::ApplyManaOnHit` and
	 * `ApplyTo` ask here for those two.
	 *
	 * JUDGED WITH THE CONDITIONS `IncreasesForStat` USES, so a removal that holds
	 * only in some state is honoured here as it is in the value.
	 *
	 * THE COUNT AND NOT THE FIGURE. A stat can resolve to zero without being
	 * removed -- a base of nothing does it -- and a consumer asking this is
	 * asking which of the two it is.
	 *
	 * FALSE WHEN NOTHING WAS RECORDED, for the reason `StatForSkill` returns its
	 * fallback: an enemy is never given a character stat line, and a player has
	 * none until its first refresh.
	 *
	 * @param Stat  the stat name, as the data file spells it
	 * @param Tags  what to test a scoped removal against
	 */
	bool IsStatRemoved(FName Stat, const FGameplayTagContainer& Tags) const;

	/**
	 * How much larger one skill's hit should be than the attack-damage
	 * attribute already makes it, from "more" multipliers alone.
	 *
	 * A MULTIPLIER, AND 1 MEANS NO CHANGE. It is the product of every "more"
	 * modifier on attack damage worked out for this skill and this character's
	 * state, divided by the same product worked out the way the attribute was:
	 * with no skill in hand and nothing known about the character. The two
	 * differ by exactly the "more" modifiers that carry a condition, a scale or
	 * a required tag.
	 *
	 * THE HALF `AttackDamageIncreasesForSkill` NEVER HAD. That one lets a hit
	 * count an increase the attribute could not carry, and nothing did the same
	 * for a "more" multiplier, so an attack-damage "more" that depended on the
	 * skill or the character's state reached no hit at all. Four Masochist nodes
	 * and capstone options carry one: The Reckoning, Carnage, Carnivore and
	 * Vessel Unbroken. Their spell-damage rows were never affected, because spell
	 * damage is asked for in full.
	 *
	 * BOTH PRODUCTS COME FROM ONE RECORDED LIST, so a character whose "more"
	 * modifiers are all unconditional gets exactly 1 and hits for what it did
	 * before this existed.
	 *
	 * 1 WHEN NOTHING WAS RECORDED for attack damage, which is every enemy and a
	 * player before its first stat refresh.
	 */
	float AttackDamageMoreForSkill(
		const FGameplayTagContainer& SkillTags,
		float SkillHealthCostPercent = -1.0f,
		float MetresMovedBeforeBlow = -1.0f,
		float TargetDistanceMetres = -1.0f,
		bool bTargetIsStaggered = false,
		const AActor* Target = nullptr,
		int32 EnemiesStruckTogether = -1,
		float MetresCharged = -1.0f,
		float ChargeRangeMetres = -1.0f) const;

	/**
	 * What one stat was worked out from, or null for a stat nothing recorded.
	 *
	 * FOR A CALLER THAT WANTS THE WHOLE BREAKDOWN. Most callers want a number
	 * and should use `StatForSkill` below instead.
	 */
	const FCataclysmStatInputs* GetStatInputs(FName Stat) const
	{
		return StatInputs.Find(Stat);
	}

	/**
	 * Written by UCataclysmPlayerClassStats::ApplyTo, once for every refresh.
	 *
	 * @param bRepriceAuras  false only for `ApplyTo`, which stores the line BEFORE it writes the last of the maxima and
	 *        asks the auras again itself afterwards. An aura reserves a percentage of a maximum (issue #3021), so asked
	 *        in between, one held from health under Water to Blood read a maximum without the mana that option adds,
	 *        and `HoldHealthToUnreserved` cut current health to it on every refresh.
	 */
	void SetStatInputs(TMap<FName, FCataclysmStatInputs>&& Inputs, bool bRepriceAuras = true)
	{
		StatInputs = MoveTemp(Inputs);
		// AND EVERY MINION OF ITS RE-READS ITS FIGURES AT ITS NEXT STEP (the minions-update-live slice, step 3).
		NoteMinionFiguresMayHaveMoved();
		// AND WHETHER ANY ROW ASKS FOR THE INCREASED MAXIMUM HEALTH, so `CurrentConditions` sums it only then. The War
		// trees' slice E1 (2026-11-27).
		NoteWhatTheRowsAsk();
		// AND A HELD AURA'S RESERVATION FOLLOWS THE NEW LINE AT ONCE, ruled 2026-11-27 ("reprice auras LIVE"). Nothing
		// for a component holding no aura.
		if (bRepriceAuras)
		{
			RepriceAuraReservations();
		}
	}

	/**
	 * What the worn items DO when an event happens, as opposed to what they
	 * change. Issue #1815.
	 *
	 * WRITTEN WHOLESALE, for the reason `SetStatInputs` is: a row that came off
	 * with the gear must stop firing rather than go on firing.
	 *
	 * AND A RESISTANCE A ROW WAS HOLDING AT NOUGHT IS RELEASED WHEN THAT ROW IS
	 * NOT AMONG THE NEW ACTIONS. Ruled 2026-10-12. The row is what would have
	 * moved the hold at its next firing, so without it the hold would never end.
	 *
	 * AND A KEPT STACK IS FORGOTTEN WHEN NO NEW ACTION CARRIES ITS KEY. Ruled
	 * 2026-10-12. See `GainKeptStack`.
	 */
	void SetPoolActions(TArray<FCataclysmPoolAction>&& Actions)
	{
		PoolActions = MoveTemp(Actions);
		ReleaseHeldResistanceUnlessARowHoldsIt();
		ForgetKeptStacksNoWornActionCarries();
	}

	/** What this character would do on an event. For a test or a character sheet. */
	const TArray<FCataclysmPoolAction>& GetPoolActions() const
	{
		return PoolActions;
	}

	/**
	 * What the worn TAG ROWS do to the skills' tags. Ruled by the owner 2026-12-09: "an enchantment can add or remove a
	 * skill's tags". WRITTEN WHOLESALE, for the reason `SetPoolActions` is.
	 *
	 * WHEN THE LIST CHANGES, EVERY GRANTED SKILL'S TAGS ARE MADE AGAIN from its row tags
	 * (`UCataclysmSkillTemplate::ApplySkillTagChanges`), so the skill's own `SkillTags`, which about a hundred readers
	 * read directly, are the effective tags. A list equal to the one held changes nothing, so an equipment refresh with no
	 * tag row worn never touches a skill's tags.
	 */
	void SetSkillTagChanges(TArray<FCataclysmSkillTagChange>&& Changes);

	/** The tag rows this character wears. Empty when none. */
	const TArray<FCataclysmSkillTagChange>& GetSkillTagChanges() const
	{
		return SkillTagChanges;
	}

	/**
	 * A skill's EFFECTIVE tags for the character holding it, from its ROW tags: for a reader that holds the skill's row
	 * (`FCataclysmWeaponSkill`) rather than its granted template. The row tags as they are for a holder with no Cataclysm
	 * ability system, or none worn.
	 */
	static FGameplayTagContainer EffectiveTagsFor(const FGameplayTagContainer& RowTags, const AActor* Holder);

	/** `EffectiveTagsFor`, for a reader that holds the ability system rather than the character. */
	static FGameplayTagContainer EffectiveTagsIn(const FGameplayTagContainer& RowTags, const UAbilitySystemComponent* System);

	/**
	 * Fire every worn action hung on this event, now.
	 *
	 * CALLED BY EACH `NoteX()` FOR THE EVENTS THAT HAVE A CLOCK, because those
	 * are already called at the event's own site on the right character. The five
	 * events with no clock are things the character DID rather than had done to
	 * it, so they arrive from the combat announcements instead and the player
	 * character calls this from those.
	 *
	 * @param EventTags  the tags of whatever caused the event, usually a skill's,
	 *                   or null when the event has none. A row scoped to tags
	 *                   cannot fire on an event that carries none, which is the
	 *                   right answer rather than a missing one.
	 * @param EventAmount what the event carried, for a row taking a fraction of
	 *                   that rather than of a pool. Zero when it carried nothing.
	 * @param EventTarget whoever the event was done to, for a row counting hits
	 *                   in a row on one enemy. Issue #1833, phase 2. Null when
	 *                   the event names nobody, and such a row then counts
	 *                   nothing.
	 * @param OnlyRowsWhoseKeyBegins  null for every row; otherwise only the rows whose
	 *                   trigger key begins with this, which is a row's enchantment
	 *                   name (`Passive_<node>` for a passive row). The Death trees'
	 *                   slice C4b2 (2026-11-25): Death's Toll raises `kill` for a
	 *                   follower's kill to the Soul Collector's own rows alone, as
	 *                   ruled, read from what each row already holds.
	 */
	void ActOnEvent(FName Event, const FGameplayTagContainer* EventTags = nullptr,
					float EventAmount = 0.0f, bool bLanded = true,
					const AActor* EventTarget = nullptr,
					const TCHAR* OnlyRowsWhoseKeyBegins = nullptr);

	/** Whether this character's worn rows are acting on an event now. See `PoolActionDepth`. Issue #2482. */
	bool IsActingOnAnEvent() const { return PoolActionDepth > 0; }

	/**
	 * The `skill_use` event, with the skill it is about. Mechanism B2.
	 *
	 * `ActOnEvent` IS HANDED AN EVENT AND TAGS AND NOTHING ELSE, and a row that repeats the skill just used has to
	 * know which skill that was and where it was aimed. This holds both for the length of the call, so a repeat row
	 * can read them, and lets go of them after it. Any repeat a row asked for is left as the pending repeat.
	 *
	 * ONE REPEAT FOR ONE USE, ruled 2026-10-05: every row that passes its roll is counted, and one repeat is kept, at
	 * the highest share among them. The caller makes it on the next tick
	 * (`UCataclysmTriggeredSkill::MakePendingRepeat`), because this is called from inside the used skill's activation.
	 *
	 * AND THE `attack_use` EVENT, RAISED AFTER IT FOR THE SAME USE. Ruled 2026-10-06, for "Your melee attacks have a
	 * 12%-15% chance to trigger twice": `skill_use` leaves the basic attack out (ruled 2026-09-14) and stays as it
	 * is, so `attack_use` is the event for EVERY paid use, the basic attack included. With `bBasicAttack` only
	 * `attack_use` is raised. Both events of one use share the one pending repeat, so one use still gives one repeat.
	 *
	 * AND THE `healing_skill_use` EVENT, RAISED BETWEEN THE TWO, only when `SkillTags` holds a tag under
	 * `Stat.Recovery`. Ruled 2026-10-10, for "Using a healing skill grants 10%-20% increased damage for 5 seconds".
	 * It follows `skill_use`: not raised for the basic attack, and not raised when `SkillTags` is null.
	 *
	 * AND THE `melee_attack_use` EVENT, RAISED AFTER `attack_use`, only when `SkillTags` holds `Type.Melee`, THE BASIC
	 * ATTACK INCLUDED: an attack event, as `attack_use` is, and not a skill event. Ruled 2026-10-17 for Spellblade's
	 * Will's six-piece bonus, "When you use a melee attack, you gain a stack of Spellslinger". Not raised when
	 * `SkillTags` is null.
	 */
	void ActOnSkillUse(FName SkillName, const FGameplayTagContainer* SkillTags, const FVector& Aim,
					   bool bBasicAttack = false, bool bHasCooldown = false);

	/**
	 * What the rows rolled for the use in hand, taken by that use as it is paid for. Ruled 2026-10-06.
	 *
	 * `ActOnSkillUse` IS REACHED FROM INSIDE `UCataclysmSkillTemplate::CommitAndBegin`, through the skill-used
	 * notice, a few lines before that function writes what the use's damage reads. So a row rolls there, the answer
	 * is kept here, and the same call of `CommitAndBegin` takes it. Each is read once and cleared. A new use
	 * begins with neither.
	 *
	 * NO DAMAGE WINS OVER AN INCREASE. Several increase rows that pass on one use add, as increases do.
	 */
	bool TakePendingUseNoDamage()
	{
		const bool bWas = bPendingUseNoDamage;
		bPendingUseNoDamage = false;
		return bWas;
	}
	float TakePendingUseIncreasePercent()
	{
		const float Was = PendingUseIncreasePercent;
		PendingUseIncreasePercent = 0.0f;
		return Was;
	}
	/** How far the use in hand hits every enemy, in centimetres, when a row rolled that; nought otherwise. */
	float TakePendingUseHitsAllCm()
	{
		const float Was = PendingUseHitsAllCm;
		PendingUseHitsAllCm = 0.0f;
		return Was;
	}
	float PendingUseHitsAll() const { return PendingUseHitsAllCm; }

	/**
	 * The share of its priced hit the use in hand deals ITS OWN USER, in per cent, when a row rolled that; nought
	 * otherwise. The largest of the rows that passed. Taken by the use as the others are.
	 */
	float TakePendingUseSelfHitSharePercent()
	{
		const float Was = PendingUseSelfHitSharePercent;
		PendingUseSelfHitSharePercent = 0.0f;
		return Was;
	}
	float PendingUseSelfHitShare() const { return PendingUseSelfHitSharePercent; }
	bool PendingUseNoDamage() const { return bPendingUseNoDamage; }
	float PendingUseIncrease() const { return PendingUseIncreasePercent; }

	/**
	 * The share of its overkill the enemy just killed explodes for, in per cent, when a worn row says so; nought
	 * otherwise. Read once and cleared. Ruled 2026-10-07, for "Enemies killed by you explode for the overkill
	 * amount". See `FCataclysmPoolAction::bExplodeVictimForOverkill`.
	 *
	 * WHY THE ROW DOES NOT EXPLODE ANYTHING ITSELF. `ActOnEvent` runs its rows one level deep and no deeper, so a
	 * kill made from inside it reaches no row. An enemy the explosion kills is a kill of its own and must explode
	 * in turn, so the explosion is made AFTER the loop has returned. The loop keeps the share here, the largest
	 * of the rows that asked, and the caller takes it.
	 *
	 * THE SECOND PART IS BUILT, at the one place the wearer raises `kill`: `ACataclysmPlayerCharacter::OnSomethingDied`
	 * raises the event, then takes this share and `TakePendingOverkillExplosionRadiusCm`, and hands
	 * `UCataclysmSkillEffects::ExplodeForOverkill` the death notice's overkill. (This said "NOT BUILT YET" until the
	 * Death trees' slice C4c1, 2026-11-25, long after it was built.)
	 * Taken before the explosion and not after, so an enemy the explosion kills finds nothing left over from the
	 * kill before it and records its own.
	 *
	 * NOUGHT, AND NOTHING CLEARED, WHILE THE EVENT LOOP IS RUNNING. A judgement by the writing session. A row
	 * that acts inside the loop can kill, and that death reaches the kill site while the rows of the first kill
	 * are still being read. Its `kill` event reaches no row, as the one level rules, so it explodes nothing; and
	 * what the first kill recorded stays here for the first kill to take.
	 */
	float TakePendingOverkillExplosionSharePercent()
	{
		if (PoolActionDepth > 0)
		{
			return 0.0f;
		}
		const float Was = PendingOverkillExplosionSharePercent;
		PendingOverkillExplosionSharePercent = 0.0f;
		return Was;
	}
	float PendingOverkillExplosionShare() const { return PendingOverkillExplosionSharePercent; }

	/**
	 * The radius the overkill explosion of the kill in hand reaches, in centimetres: the largest any row that asked
	 * gives (see `OverkillExplosionRadiusMetresStat`). Read once and cleared, with the share; the old
	 * `UCataclysmSkillEffects::OverkillExplosionRadiusCm` when no row recorded one, and while the event loop runs. The
	 * Death trees' slice C4c1 (2026-11-25).
	 */
	float TakePendingOverkillExplosionRadiusCm();

	/**
	 * The share of its maximum health the enemy just killed bursts for, in per cent, when a worn row says so: The
	 * Ferryman. Read once and cleared; nought while the event loop runs. The Death trees' slice C4c1 (2026-11-25). See
	 * `FCataclysmPoolAction::bBurstSlainForMaximumHealth`.
	 */
	float TakePendingSlainBurstSharePercent(bool* OutLaysBleedAndPoison = nullptr)
	{
		// AND WHETHER A ROW THAT ASKED FOR IT LAYS A BLEED AND A POISON ON WHAT IT LANDS ON, Relentless (the Shadow
		// tree's slice S6, 2026-12-20). Taken and cleared with the share, so every caller clears it.
		if (OutLaysBleedAndPoison)
		{
			*OutLaysBleedAndPoison = false;
		}
		if (PoolActionDepth > 0)
		{
			return 0.0f;
		}
		const float Was = PendingSlainBurstSharePercent;
		PendingSlainBurstSharePercent = 0.0f;
		if (OutLaysBleedAndPoison)
		{
			*OutLaysBleedAndPoison = bPendingSlainBurstLaysBleedAndPoison;
		}
		bPendingSlainBurstLaysBleedAndPoison = false;
		return Was;
	}

	/**
	 * Mark, around the rows a kill raises, whether that kill was made by a hit: Passed On's
	 * `ECataclysmStatCondition::KillingBlowWasAHit` reads it. Set by the player's kill handler from the death notice
	 * (`!bByDamageOverTime`) and cleared when the rows have acted. The Death trees' slice C4c1 (2026-11-25).
	 */
	void SetActingOnAKillByAHit(bool bByAHit) { bActingOnAKillByAHit = bByAHit; }
	bool IsActingOnAKillByAHit() const { return bActingOnAKillByAHit; }

	/**
	 * Mark, around the rows a kill raises, whether that kill was made by a tick of a Bleed or a Poison: Relentless's
	 * `ECataclysmStatCondition::KillingBlowWasBleedOrPoison` reads it. Set by the player's kill handler from the death
	 * notice and cleared when the rows have acted. The Shadow tree's slice S6 (2026-12-20).
	 */
	void SetActingOnAKillByBleedOrPoison(bool bByBleedOrPoison) { bActingOnAKillByBleedOrPoison = bByBleedOrPoison; }

	/** Whether this death notice's killing blow was a tick of a Bleed or a Poison: what the kill handler marks. */
	static bool KilledByBleedOrPoison(const struct FCataclysmDeathNotice& Notice);

	/**
	 * Record, on THIS character, that it stood near an enemy `Killer` killed, now. Grim Wake's record, kept on the
	 * character marked and keyed by the killer, as `NoteStruckBy`'s is. The Death trees' slice C4c2 (2026-11-25).
	 */
	void NoteNearKillBy(const UAbilitySystemComponent* Killer);

	/** How long ago this character stood near a kill of `Killer`'s, in seconds, or -1 if it never has. */
	float SecondsSinceNearKillBy(const UAbilitySystemComponent* Killer) const;

	/**
	 * Record, on THIS character, that `Striker`'s movement skill has just struck it. Glancing Cuts' record, kept on the
	 * character struck and keyed by the striker, as `NoteNearKillBy`'s is. The Death trees' slice C6b2 (2026-11-25).
	 * Written by `UCataclysmSkillEffects::ApplyHit`.
	 */
	void NoteStruckByMovementSkillOf(const UAbilitySystemComponent* Striker);

	/** How long ago `Striker`'s movement skill struck this character, in seconds, or -1 if it never has. */
	float SecondsSinceStruckByMovementSkillOf(const UAbilitySystemComponent* Striker) const;

	/**
	 * The widest `ReachMetres` of this character's stat rows under `Condition` (in either condition column), or nought
	 * when none carries one. Grim Wake's marking reads it at the kill, as ruled: the 3 metres are the rows' own. The
	 * Death trees' slice C4c2 (2026-11-25).
	 */
	float WidestReachOfCondition(ECataclysmStatCondition Condition) const;

	/**
	 * Mark, around the payment and the rows of a kill, whether that kill was an execute: Reaper's Edge's
	 * `ECataclysmStatCondition::KillWasAnExecute` reads it. Set by the player's kill handler from the death notice
	 * (`bByAnExecute`) and cleared when the rows have acted. The Death trees' slice C4d1 (2026-11-25).
	 */
	void SetActingOnAKillByAnExecute(bool bByAnExecute) { bActingOnAKillByAnExecute = bByAnExecute; }

	/**
	 * Whether THIS character is being killed by an execute right now: true only while `ExecuteIfLeftBelow` kills it, so
	 * the death notice built inside that kill says so (`FCataclysmDeathNotice::bByAnExecute`). A set bonus's cull, which
	 * shares `KillIfLeftBelow`, does not set it. The Death trees' slice C4d1 (2026-11-25).
	 */
	bool IsBeingExecuted() const { return bBeingExecuted; }

	/**
	 * Whether this character's next hit is to be a critical strike: a charge granted by an evasion (Slip) or a full bar
	 * (Brim), on a kill by Chain Execution until the Shadow tree's slice S4, 2026-12-20, and not yet run out or used.
	 * Read by the defender's attribute set when it builds the hit; a landed critical strike made with it uses it
	 * (`SpendNextHitCritical`). The Death trees' slice C4d1 (2026-11-25).
	 */
	bool HoldsNextHitCritical() const;

	/**
	 * Use up one critical strike of the charge, so the hit after is rolled as usual once none is left. The charge holds
	 * two after an evasion Twice Answered doubled (the Death trees' slice C6b4, 2026-11-25), and one otherwise.
	 */
	void SpendNextHitCritical()
	{
		NextHitCriticalCharges = FMath::Max(0, NextHitCriticalCharges - 1);
		if (NextHitCriticalCharges == 0)
		{
			NextHitCriticalUntilSeconds = -1.0f;
		}
	}

	/** How many critical strikes the charge holds now: 0, 1 or 2. Read by tests. */
	int32 NextHitCriticalChargesHeld() const { return HoldsNextHitCritical() ? NextHitCriticalCharges : 0; }

	/**
	 * Record, on THIS character, that `Applier`'s Poison has just begun on it after a time carrying none of it.
	 * Festering's record, kept on the character poisoned and keyed by the applier, as Grim Wake's is. The Death trees'
	 * slice C6b4 (2026-11-25). Written by `UCataclysmSkillEffects::ApplyDamageOverTime` when it lays a Poison of
	 * `Applier`'s on a character carrying none: a Poison laid while one is running continues the time, so a break is
	 * a time with none of the applier's Poison on the character.
	 */
	void NotePoisonBeganBy(const AActor* Applier);

	/**
	 * How long `Applier`'s Poison has run on this character without a break, in seconds, or -1 when it carries none of
	 * it. See `NotePoisonBeganBy`.
	 */
	float SecondsPoisonedBy(const AActor* Applier) const;

	/**
	 * `SecondsPoisonedBy` of the character `Carrier`, for the Poison of the avatar of `Asker`: the reading
	 * `ECataclysmStatScale::PerSecondPoisonedByYou` takes. -1 when either is missing.
	 */
	static float SecondsPoisonedByAsker(const UAbilitySystemComponent* Asker, const AActor* Carrier);

	/**
	 * Mark, around a hit whose skill counts every hit as from behind (`RearHits=1`), that this character is striking from
	 * behind by that rule, so `target_struck_from_behind` holds for it whatever the geometry says. Set and cleared by
	 * `UCataclysmSkillTemplate` around the strike. The Death trees' slice C6b1 (2026-11-25), From Behind's "hits a skill
	 * counts as struck from behind".
	 */
	void SetStrikingFromBehindByRule(bool bByRule) { bStrikingFromBehindByRule = bByRule; }
	bool IsStrikingFromBehindByRule() const { return bStrikingFromBehindByRule; }

	/**
	 * The place the hit now being priced is struck from, when that is not this character's own: what
	 * `target_struck_from_behind` then measures from. Set around each hit by `UCataclysmSkillEffects::ApplyHit`, from
	 * `FCataclysmHitDelivery::bStruckFromAPoint`.
	 */
	void SetStrikingFrom(const TOptional<FVector>& Place) { StrikingFromPlace = Place; }
	const TOptional<FVector>& StrikingFrom() const { return StrikingFromPlace; }

	/**
	 * The area the hit now being priced strikes, unset for a hit that strikes none: what `target_in_inner_half_of_area`
	 * measures in. Set around each hit by `UCataclysmSkillEffects::ApplyHit`, from `FCataclysmHitDelivery::StruckArea`.
	 */
	void SetStrikingArea(const TOptional<FCataclysmStruckArea>& Area) { AreaBeingStruck = Area; }
	const TOptional<FCataclysmStruckArea>& StrikingArea() const { return AreaBeingStruck; }

	/** Patient Blade's clock: record a payment for a Boss tick now. The Death trees' slice C4d2 (2026-11-25). */
	void NoteBossTickPaid();

	/** How long ago the last payment for a Boss tick was made, in seconds, or -1 if none has been. */
	float SecondsSinceBossTickPaid() const;

	/**
	 * Death by Inches' count: add one landed hit on `Boss` and answer the count, kept per creature and never reset, as
	 * ruled. The Death trees' slice C4d2 (2026-11-25).
	 */
	int32 CountBossHit(const AActor* Boss);

	/**
	 * Wearer of the Dead's record: the enemy modifier at `Place` of `UCataclysmFervour::WornEnemyModifierRows` (counted
	 * from 1) is worn for `Seconds` from now. A second record of the same place sets it to the full seconds again; it
	 * never stacks, as ruled. The Death trees' slice C4d3 (2026-11-25).
	 */
	void NoteWornEnemyModifier(int32 Place, float Seconds);

	/** The seconds the modifier at `Place` has left to be worn, or nought when it is not worn. */
	float WornEnemyModifierSecondsLeft(int32 Place) const;

	/** The places of the modifiers worn now, as `FCataclysmStatConditions::WornEnemyModifierPlaces` holds them. */
	TArray<int32> WornEnemyModifierPlacesNow() const;

	/**
	 * Whether this character holds a stat row under `wearing_enemy_modifier` at `Place`, in either condition column:
	 * only such a modifier is recorded, so a character without the vow wears nothing and shows nothing.
	 */
	bool HoldsARowWearing(int32 Place) const;

	/**
	 * Whether this character holds a stat row under `wearing_enemy_modifier` at any place: it holds Wearer of the Dead,
	 * whose option 1 is those rows. What lends a modifier that is no figure on a stat (`UCataclysmFervour::
	 * LentEnemyModifierRows`), which has no row of its own to hold. Issue #2899 (2026-11-26).
	 */
	bool HoldsAnyRowWearing() const;

	/**
	 * Wearer of the Dead's record of a modifier lent as itself and not as a figure: the enemy modifier row `Row`, one of
	 * `UCataclysmFervour::LentEnemyModifierRows`, is worn for `Seconds` from now, and `UCataclysmEnemyModifiers::
	 * CarriedBy` answers yes for it on this character's body until then. A second record sets the full seconds again
	 * and never stacks, as `NoteWornEnemyModifier` does. Issue #2899 (2026-11-26).
	 */
	void NoteLentModifier(FName Row, float Seconds);

	/** The seconds the lent modifier `Row` has left, or nought when it is not lent. */
	float LentModifierSecondsLeft(FName Row) const;

	/**
	 * A request, left on THE CHARACTER STRUCK, that it be executed if the hit now resolving leaves it below a share
	 * of its maximum health. Ruled 2026-10-12 under the owner's delegation, for "Strike skills have a 10%-20% chance
	 * to execute enemies below 15% HP". See `FCataclysmPoolAction::bExecuteTarget`.
	 */
	struct FExecuteAsked
	{
		/** The character whose worn row asked, and whose kill it is. None means nothing is asked. */
		TWeakObjectPtr<AActor> By;

		/** The share of maximum health the hit must leave this character below, in per cent. */
		float BelowPercent = 0.0f;

		/** The asking row's trigger key and its trigger cooldown, started on `By` when the execute kills. */
		FName TriggerKey;
		float TriggerCooldownSeconds = 0.0f;

		bool IsAsked() const { return By.IsValid() && BelowPercent > 0.0f; }
	};

	/**
	 * Leave a request on this character, the one a hit has struck. Called by the striking character's row loop on
	 * `hit_dealt`, for a row whose roll came up.
	 *
	 * WHY THE ROW DOES NOT KILL ANYTHING ITSELF. `hit_dealt` is raised from `UCataclysmCombatEvents::NoteBlow`, which
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` calls BEFORE it writes the hit's damage to health. So
	 * while the row loop runs, this character still holds the health it held before the hit, and "below 15%" is to
	 * be judged on the health the hit leaves. The row therefore leaves the request here, and the attribute set takes
	 * it when `NoteBlow` has returned and acts on it once the damage is written: see `ExecuteIfLeftBelow`. By then
	 * the striking character's row loop has returned, so the kill reaches its `kill` rows.
	 *
	 * THE LARGEST SHARE OF THE ROWS THAT ASKED IS KEPT, with that row's trigger. A character below the largest share
	 * is below at least one row's share, and a character at or above it is below none.
	 */
	void AskToBeExecuted(AActor* By, float BelowPercent, FName TriggerKey, float TriggerCooldownSeconds);

	/** What was asked of this character, read once and cleared. Nothing asked when none was. */
	FExecuteAsked TakeExecuteAsked()
	{
		const FExecuteAsked Was = ExecuteAsked;
		ExecuteAsked = FExecuteAsked();
		return Was;
	}

	/** What is asked of this character now, without clearing it. For tests. */
	const FExecuteAsked& ExecuteAskedNow() const { return ExecuteAsked; }

	/**
	 * Put back a request taken with `TakeExecuteAsked`. The attribute set takes what was asked before it announces
	 * a hit and puts it back afterwards, so that it acts only on what THAT hit's announcement asked: a hit dealt to
	 * this character from inside another hit's announcement does not take the outer hit's request.
	 */
	void PutBackExecuteAsked(const FExecuteAsked& Earlier) { ExecuteAsked = Earlier; }

	/**
	 * Whether a character may be executed at all: it is alive, it is not a Boss or a Cataclysm Boss, and damage
	 * reaches it. Ruled 2026-10-12, and by the ruling of 2026-09-11 that an execute never kills a Boss or a Cataclysm
	 * Boss. HERE AND NOT A CONDITION ON THE ROW, because an action carries one condition and the row's is the share
	 * of health. A character that is not an enemy character is not a boss and is not refused by this.
	 */
	static bool CanBeExecuted(const AActor* Target);

	/**
	 * Act on a request taken from this character: if it may be executed, the last blow on its record is `Asked.By`'s
	 * and its health is above nought and STRICTLY below the asked share of its maximum, take the health it has left
	 * with `UCataclysmSkillEffects::ReduceHealthDirectly`, sent by `Asked.By`. Called by the attribute set after it
	 * has written a hit's damage to health.
	 *
	 * A DIRECT LOSS OF THE HEALTH LEFT AND NOT A HIT. No damage formula, no evasion, block, armour or resistance, no
	 * critical strike, no leech and no retaliation, and no `hit_dealt` of its own: nothing is announced as a blow.
	 *
	 * CREDITED BY THE RECORD THE HIT LEFT. The death is announced by `UCataclysmCombatEvents::NoteDeath`, which names
	 * as the killer the attacker of the last blow on this character's record. That is the hit that asked, so the
	 * death notice is the one a death by that hit would have carried, with two differences: its killing tags are
	 * empty and its overkill is nought, because the hit itself was not lethal and a direct loss records no blow.
	 * WHEN THE LAST BLOW ON RECORD IS NOT `Asked.By`'s, NOTHING IS DONE, so no execute is ever credited to another.
	 *
	 * AN ENEMY IN A FRIENDLY UNHOLY SIGIL IS HELD AT ONE HEALTH, as it is against every loss of health; it is not
	 * killed and no cooldown starts.
	 *
	 * @return whether this character died of it. The asking row's trigger cooldown is started then, on `Asked.By`.
	 */
	bool ExecuteIfLeftBelow(const FExecuteAsked& Asked);

	/**
	 * The same execution with no row behind it, so no cooldown to start: `KillIfLeftBelow`, marked as an execute while it
	 * kills. `ExecuteIfLeftBelow` makes its own through this, and so does The Maw's eating (`UCataclysmEating`).
	 */
	bool ExecuteWithNoRow(AActor* By, float BelowPercent);

	/**
	 * Start a row's trigger cooldown on this character, the wearer, because an execute its row asked for killed.
	 * As `NoteTriggerFired` starts any row's, and only for a row that has one.
	 */
	void NoteExecuteMade(FName TriggerKey, float TriggerCooldownSeconds);

	/**
	 * THE EXECUTION BOTH AN EXECUTE AND A CULL MAKE, factored out of `ExecuteIfLeftBelow` for Reaper's Embrace's
	 * ten-piece, ruled 2026-10-19 (C1): if this character may be executed (`CanBeExecuted`), the last blow on its
	 * record is `By`'s and its health is above nought and STRICTLY below `BelowPercent` of its maximum, take the health
	 * it has left with `UCataclysmSkillEffects::ReduceHealthDirectly`, sent by `By`. Everything `ExecuteIfLeftBelow`
	 * says of the kill (a direct loss and not a hit, credited by the record the hit left, held by a friendly Unholy
	 * Sigil) is said of this. It starts no trigger cooldown: `ExecuteIfLeftBelow` does that for an execute row.
	 *
	 * @return whether this character died of it
	 */
	bool KillIfLeftBelow(AActor* By, float BelowPercent);

	/**
	 * Reaper's Embrace's ten-piece, "For each stack of Soul Strike you gain 5% cull on hit". The owner's ruling #9 of
	 * 2026-10-17 and the coordinating session's rulings C1-C8 of 2026-10-19: a THRESHOLD of the row's figure times the
	 * Soul Strike stacks held, of maximum health, capped by the struck character's rarity, never a boss. Read off the
	 * wearer with no tags; a flat 5. No gameplay attribute. `tools/generate_datatables.py` holds the same name in
	 * `REAPER_CULL_STAT`.
	 */
	static const TCHAR* CullPercentPerSoulStrikeStackStat;

	/** The event a Soul taken raises, which Soul Strike's own-stack rows grant on. See `ACataclysmReaperSoul`. */
	static const TCHAR* SoulPickedUpEvent;

	/**
	 * How near an enemy's death must be for `nearby_death`, in metres: a row's Event Value when it states one, and this
	 * when it does not. "When an enemy dies near you" was 3 metres before rows could say (issue #1815), and every row
	 * stating none keeps it. `ACataclysmPlayerCharacter::NearbyDeathRadiusCm` is the same figure and asserts it.
	 */
	static constexpr float NearbyDeathDefaultMetres = 3.0f;

	/**
	 * The farthest a row's Event Value may put `nearby_death`, and so the farthest the player character raises it: the
	 * Soul Collector's Gathered Souls, "Each enemy that dies within 6 metres of you", the Siphon's own radius (issue
	 * #2951, ruled 2026-11-27). `tools/generate_datatables.py` holds the same bound. The event carries the death's
	 * distance in metres as its amount, and `EventThresholdCrossed` lets each row through only within its own radius.
	 */
	static constexpr float NearbyDeathFarthestMetres = 6.0f;

	/**
	 * The event raised once for each `FervourDecayedPerEvent` Fervour a decay takes: the Soul Collector's Unquiet Souls,
	 * "Every 5 Fervour you lose to decay strikes ...", and Grave Patience, "Every 5 Fervour you lose to decay restores
	 * ..." (issue #2951, the keystone rework of 2026-11-27). Raised by `NoteFervourDecayed`, which each decay calls, with
	 * no tags, no character and the 5 as its amount. `tools/generate_datatables.py` holds the same name.
	 */
	static const TCHAR* FervourDecayedEvent;

	/** How much Fervour a decay takes for each `FervourDecayedEvent`: the sentences' "every 5". */
	static constexpr float FervourDecayedPerEvent = 5.0f;

	/**
	 * The event raised when the Fervour rises to a threshold the character has opened: the Soul Collector's Tolling
	 * Count, "Each time your Fervour rises to a threshold you have opened, you release a blast ..." (issue #2951, the
	 * keystone rework of 2026-11-27). Raised by `FervourThresholdStep`, with no tags and no character, once for each
	 * threshold newly reached since the last step, and for one threshold at most once every
	 * `FervourThresholdReachedEverySeconds`. `tools/generate_datatables.py` holds the same name.
	 */
	static const TCHAR* FervourThresholdReachedEvent;

	/** The fewest seconds between two `FervourThresholdReachedEvent`s for one threshold: "once every 5 seconds". */
	static constexpr float FervourThresholdReachedEverySeconds = 5.0f;

	/**
	 * The stacks of Soul Strike this character holds now: the most own stacks held, by `OwnStacksHeld`, under the key of
	 * any worn row that grants its own stacks on `SoulPickedUpEvent`. Ruled 2026-10-19 (C1): the six-piece's rows' own
	 * stack keys, found by the event that grants them and not by the six-piece's name, so a row of another name on the
	 * same event counts too. Nought for none worn, and once the window has passed.
	 */
	int32 SoulStrikeStacksHeld() const;

	/**
	 * The largest share of maximum health a cull may leave `Struck` below, by its rarity, in per cent. The owner's
	 * ruling #9 of 2026-10-17 and C3 of 2026-10-19: Common 50, Elite 25, Legendary 25, Herald 10, a Boss and a
	 * Cataclysm Boss nought. A CHARACTER WITH NO RARITY, one that is not an enemy character, IS COMMON (C3).
	 */
	static float CullCapPercentFor(const AActor* Struck);

	/** The ruled caps: the owner's numbers (#9). */
	static constexpr float CommonCullCapPercent = 50.0f;
	static constexpr float EliteCullCapPercent = 25.0f;
	static constexpr float LegendaryCullCapPercent = 25.0f;
	static constexpr float HeraldCullCapPercent = 10.0f;

	/**
	 * The share of its maximum health `Struck` is culled below by a hit of this character's now: the row's figure
	 * times `SoulStrikeStacksHeld`, no more than `CullCapPercentFor`, and nought for a character `CanBeExecuted`
	 * refuses or for this character itself. C1 and C3 of 2026-10-19.
	 */
	float CullSharePercentAgainst(const AActor* Struck) const;

	/**
	 * Leave a cull's request on `Struck` for the hit now resolving, when `CullSharePercentAgainst` is above nought.
	 * Called by `ACataclysmPlayerCharacter::OnSomethingWasHit` for exactly the hits that raise this character's own
	 * `hit_dealt`, and not for a minion's own blow (C2). THE REQUEST AND NOT A KILL, for the reason
	 * `AskToBeExecuted` gives: the hit's damage is not yet written, and the cull is judged on the health the hit
	 * leaves (C4). The struck character's attribute set acts on it with `CullIfLeftBelow` once the damage is written.
	 *
	 * @return the share asked, or nought for none
	 */
	float AskToCullOnHit(AActor* Struck);

	/**
	 * Keep a cull's request on this character, the one a hit has struck. A REQUEST OF ITS OWN, BESIDE AN EXECUTE'S
	 * AND NOT MERGED WITH IT, so every execute row acts exactly as before (C1): an execute asked for the same hit is
	 * acted on first and starts its own row's trigger cooldown, and the cull then finds a dead character and does
	 * nothing. Of two culls asked for one hit, the larger share is kept.
	 */
	void AskToBeCulled(AActor* By, float BelowPercent);

	/** What a cull asked of this character, read once and cleared; and put back, as `PutBackExecuteAsked` does. */
	FExecuteAsked TakeCullAsked()
	{
		const FExecuteAsked Was = CullAsked;
		CullAsked = FExecuteAsked();
		return Was;
	}
	void PutBackCullAsked(const FExecuteAsked& Earlier) { CullAsked = Earlier; }

	/** What a cull asks of this character now, without clearing it. For tests. */
	const FExecuteAsked& CullAskedNow() const { return CullAsked; }

	/**
	 * Act on a cull's request taken from this character: `KillIfLeftBelow` with the request's asker and share. Called
	 * by the attribute set after it has written a hit's damage to health, after any execute that hit asked for.
	 *
	 * @return whether this character died of it
	 */
	bool CullIfLeftBelow(const FExecuteAsked& Asked);

	/** The skill a row asked to repeat and that has not been made yet, or none. */
	FName PendingRepeatSkill() const { return PendingRepeatName; }
	FVector PendingRepeatAim() const { return PendingRepeatAimPoint; }

	/** The share of its damage the pending repeat deals: 1 is all of it. */
	float PendingRepeatShare() const { return PendingRepeatDamageShare; }
	void ClearPendingRepeat()
	{
		PendingRepeatName = NAME_None;
		PendingRepeatDamageShare = 0.0f;
	}

	/** One skill that follows a use of this character's own: a repeat, a copy or a triggered skill. See `CastAfterTheUse`. */
	struct FFollowsTheUse
	{
		FCataclysmWeaponSkill Skill;
		/** The point it is aimed at; with `bWithoutTheBody`, the way from the character's place to that point. */
		FVector Aim = FVector::ZeroVector;
		float DamageShare = 1.0f;
		bool bPaysCost = false;
		/** Cast from the character's place without turning or moving its body: Echo Chamber's copy. */
		bool bWithoutTheBody = false;
		/** Let go when the one before it in the list did not start: the later casts one row's kept stacks buy. */
		bool bOnlyAfterTheOneBefore = false;
		/** It makes the use before it a second time ("applies its effect twice"), which only its look reads. */
		bool bRepeatsTheUse = false;
		/** Told once whether it started: false when it refused itself, or when the blow it waited behind was given up. */
		TFunction<void(bool bStarted)> Then;
	};

	/**
	 * Cast a skill as what follows the use under way. Ruled by the coordinating session 2026-12-23, "a skill that goes off
	 * twice is seen twice": it starts when the blow of this character's own body that still waits has landed, and several
	 * follow one another. UNTIL THEN ALL OF THEM STARTED ON THE TICK AFTER THE PRESS, so their movements took each other's
	 * place and their effects lay on one another.
	 *
	 * EACH TAKES HALF THE TIME ITS SKILL TAKES, and several share that half, each at least
	 * `UCataclysmSkillTemplate::LeastSecondsOfARepeat`. The next press never waits for them. DAMAGE AND COSTS ARE THE CALLER'S.
	 *
	 * WITH NO BLOW WAITING IT STARTS HERE AND NOW: a use that lands at once, a character with no animation. A character that
	 * cannot act is refused here and now, and not when the blow has landed.
	 * A BLOW GIVEN UP TAKES WHAT WAITS BEHIND IT ALONG (`DropWhatFollowsTheUse`): a movement skill or a hit that ends the use.
	 * A HELD USE IS WAITED FOR TOO, until it is let go (`UCataclysmSkillTemplate::HoldsItsBlowBack`).
	 *
	 * @return whether it started, or waits
	 */
	bool CastAfterTheUse(FFollowsTheUse&& Next);

	/** Start what follows, in order, until a blow waits again. Called when a blow has landed. */
	void StartWhatFollowsTheUse();

	/** Let go of everything that still waits. Called when a blow is given up, and at the character's death. */
	void DropWhatFollowsTheUse();

	/** How many skills wait for a blow to land. */
	int32 WhatFollowsTheUseCount() const { return WhatFollows.Num(); }

	/**
	 * The trigger of a different held skill that a row asked for on the use in hand and nobody has made yet.
	 * Ruled 2026-10-06. `UsedSkill` is the skill that was used, which is never the one triggered; none means
	 * nothing is pending. ONE TRIGGER FOR ONE USE: every row that passes its roll is counted, as a spell row or as
	 * a cooldown row, and `UCataclysmTriggeredSkill::MakePendingHeldTrigger` makes one.
	 */
	FName PendingHeldTriggerUsedSkill() const { return PendingHeldTriggerUsedName; }
	FVector PendingHeldTriggerAim() const { return PendingHeldTriggerAimPoint; }
	bool PendingHeldTriggerWantsASpell() const { return bPendingHeldTriggerSpell; }
	bool PendingHeldTriggerWantsACooldownSkill() const { return bPendingHeldTriggerCooldownSkill; }
	void ClearPendingHeldTrigger()
	{
		PendingHeldTriggerUsedName = NAME_None;
		bPendingHeldTriggerSpell = false;
		bPendingHeldTriggerCooldownSkill = false;
	}

	/** One worn row that asked, on the use in hand, to spend its kept stacks and cast the used skill again. */
	struct FPendingKeptStackCast
	{
		/** The row's `FCataclysmPoolAction::KeptStackKey`. */
		FName Key;

		/** The share of its damage each extra cast deals: 1 is all of it. */
		float DamageShare = 1.0f;
	};

	/**
	 * The casts a row asked for on the use in hand by spending its kept stacks, which nobody has made yet. Ruled
	 * 2026-10-12 under the owner's delegation, for "Shard of Anarchy (10-Piece Bonus): Every 30 seconds, you gain a
	 * stack of 'Temporal Flux.' When you use a skill, you consume all stacks of 'Temporal Flux' and your skill is cast
	 * a random number of times. The bonus is permanent for the rest of the dungeon".
	 *
	 * `ActOnEvent` ONLY RECORDS THE REQUEST: the skill used, where it was aimed, and each row that asked while it
	 * held a stack. NOTHING IS SPENT AND NOTHING IS DRAWN THERE. `UCataclysmTriggeredSkill::MakePendingKeptStackCasts`
	 * takes the request on the tick after the use, for the reason `MakePendingRepeat` waits a tick, and is where the
	 * stacks are spent, the number is drawn and the casts are started.
	 *
	 * KEPT APART FROM THE PENDING REPEAT ABOVE. A `repeat_skill` row's one repeat and these casts are counted
	 * separately and both are made: see `MakePendingKeptStackCasts`.
	 *
	 * A NEW USE BEGINS WITH NONE, as it begins with no pending repeat. The stacks of a request nobody made are still
	 * held, because nothing was spent when it was recorded.
	 */
	FName PendingKeptStackCastSkill() const { return PendingKeptStackCastName; }
	FVector PendingKeptStackCastAim() const { return PendingKeptStackCastAimPoint; }
	const TArray<FPendingKeptStackCast>& PendingKeptStackCasts() const { return PendingKeptStackCastRows; }
	void ClearPendingKeptStackCasts()
	{
		PendingKeptStackCastName = NAME_None;
		PendingKeptStackCastRows.Reset();
	}

	/**
	 * How many kept stacks this character holds under one row's key now. Ruled 2026-10-12.
	 *
	 * NOUGHT FOR STACKS GAINED IN ANOTHER DUNGEON, or gained in a dungeon when none is being walked now, or gained
	 * outside one when one is being walked now: each stack remembers `DungeonBeingWalked` as it was gained, and
	 * this compares it with the answer now. That comparison is what "cleared when the dungeon is left" is. See
	 * `GainKeptStack`.
	 */
	int32 KeptStacksHeld(FName Key) const;

	/**
	 * Gain one kept stack under a row's key, to at most `Cap`. Ruled 2026-10-12 under the owner's delegation. A key
	 * of none or a cap of nought or less gains nothing.
	 *
	 * WHEN ONE IS GAINED. `StepKeptStackClocks` counts the seconds the wearer spends in combat, for each row, and
	 * calls this once for each whole period counted. THE SECONDS ARE CARRIED FROM ONE FIGHT TO THE NEXT, ruled
	 * 2026-10-12: two fights of 20 seconds give a row of 30 one stack, with 10 seconds kept towards the next.
	 * Every other timed row counts whole periods of one combat and starts again with each combat; that is not
	 * changed. The seconds are cleared by the last three of the four things below, and not by a use that spends.
	 * OR ON AN EVENT, with no clock, for a row of `KeptStacksFreeNextAbilityAction`: `ActOnEvent` calls this once for
	 * each landed event the row is allowed. Ruled 2026-10-17.
	 *
	 * A KEPT STACK HAS NO LIFETIME. It is not ended by time, by leaving combat or by a new floor of the same
	 * dungeon. FOUR THINGS END IT:
	 *   - A use that spends it (`SpendKeptStacks`).
	 *   - THE DUNGEON BEING LEFT, OR ANOTHER ENTERED. Nothing calls this component when that happens, and
	 *     `ACataclysmDungeonGameMode::LeaveEmpireDungeon` was not edited for it. Instead each stack remembers
	 *     `DungeonBeingWalked` as it was gained, `KeptStacksHeld` answers nought for a stack whose dungeon is not the
	 *     one walked now, and `StepTimedGrants` removes such a stack at the character's next step.
	 *   - A DEATH. `ClearWhatDeathEnds` empties them, as it empties every row's own stacks.
	 *   - THE GEAR COMING OFF. `SetPoolActions` forgets every kept stack whose key no worn action carries.
	 *
	 * A STACK GAINED WHILE THE ONES HELD BELONG TO ANOTHER DUNGEON STARTS AGAIN AT ONE, because those read as nought.
	 */
	void GainKeptStack(FName Key, int32 Cap);

	/** Spend every kept stack held under a row's key. @return how many were held, by `KeptStacksHeld`. */
	int32 SpendKeptStacks(FName Key);

	/**
	 * Which dungeon of the empire this character's world is walking, or `INDEX_NONE`:
	 * `ACataclysmDungeonGameMode::EmpireDungeonId` of the dungeon game mode found by
	 * `ACataclysmDungeonGameMode::InWorld`, and `INDEX_NONE` in a world with no dungeon game mode.
	 */
	int32 DungeonBeingWalked() const;

	/**
	 * The seconds of combat counted towards a row's next kept stack, from nought to under its period. Nought for a
	 * key with no clock and for a clock of another dungeon, as `KeptStacksHeld` is.
	 */
	float KeptStackSecondsTowardsNext(FName Key) const;

	/** One worn row's kept stacks, for an interface to show. `UCataclysmCombatOverlay::KeptStacksTextFor` reads it. */
	struct FHeldKeptStacks
	{
		FName Key;

		/** What the row calls its stacks, `FCataclysmPoolAction::StatusName`, or empty when it states no name. */
		FString Name;
		int32 Held = 0;
		int32 Cap = 0;

		/** Whether at their cap they make the next ability free: `FCataclysmPoolAction::bKeptStacksFreeNextAbility`. */
		bool bFreeNextAbility = false;

		/** What that ability deals more, in per cent, the row's value: 100 is twice. Nought for any other row. */
		float MorePercent = 0.0f;
	};

	/** Every worn action that gains kept stacks, one entry a key, in the order worn, with what it holds now. */
	TArray<FHeldKeptStacks> KeptStacksForDisplay() const;

	/**
	 * Whether the next ability but the basic attack is free: some worn row of `KeptStacksFreeNextAbilityAction` holds
	 * its cap of kept stacks now. Ruled 2026-10-17 (O7 c, O8), for "At 10 stacks, your next ability costs no mana".
	 * Asked by `UCataclysmGameplayAbility::ManaCostFor`, which the cost check and the payment both read.
	 *
	 * READ FROM THE COUNT AND FROM NOTHING ELSE, so it cannot outlast the count: the stacks of a dungeon left, of a
	 * death and of gear taken off read as nought, and so the next ability is not free. See `GainKeptStack`.
	 */
	bool NextAbilityIsFree() const;

	/**
	 * Spend every such row's kept stacks that hold their cap, and answer what the use spending them multiplies its
	 * damage by: one and the largest row's value over a hundred, so 2 for "100% more"; 1 when none was at its cap.
	 * Ruled 2026-10-17 (O7 c, O8): the next ability spends all of them. Called by
	 * `UCataclysmSkillTemplate::CommitAndBegin` once a use that is not the basic attack has been paid for, and by
	 * nothing else.
	 */
	float SpendFreeNextAbility();

	/**
	 * The most kept stacks any worn row that calls them `Name` holds now, by `KeptStacksHeld`, or nought. Ruled
	 * 2026-10-17, for the Null Emperor's ten-piece bonus, which asks "while you have at least 10 stacks of Void" of
	 * stacks another row gains: it knows them by their name and not by that row's key. Case does not matter.
	 */
	int32 KeptStacksHeldNamed(const FString& Name) const;

	/**
	 * The row of the last skill this character used that its gadgets may copy, AS IT WAS WHEN USED, or null. Ruled
	 * 2026-10-14 by the coordinating session, for "Gadgets copy the last skill you used and fire it at their target
	 * once every 2 seconds". Written by `NoteSkillGadgetsCopy` and read by `ACataclysmMinion::CopySummonersLastSkill`.
	 *
	 * THE ROW AND NOT A NAME TO FIND AGAIN, the coordinating session's ruling of 2026-10-14 (option B), so a skill
	 * used with one weapon is still copied after the character has changed to another. A copy casts the row with the
	 * character's numbers AT THE COPY: the weapon held then, its damage and stats.
	 *
	 * A LASTING RECORD, kept whether or not the character holds the row, so a row put on later finds the skill used
	 * before it. THE LAST SKILL WHOSE USE SENT THE SKILL-USED NOTICE AND THAT
	 * `UCataclysmTriggeredSkill::RepeatsFromARow` ACCEPTS: `ACataclysmPlayerCharacter::OnSkillWasUsed` decides,
	 * and a use of a skill it does not accept leaves the record as it was. A free cast sends no notice, so a repeat,
	 * a trigger, Wild Magic, Echo Chamber, Follow Through, a kept-stack cast and a gadget's copy never change it.
	 *
	 * WHAT ENDS IT. A DEATH: `ClearWhatDeathEnds` empties it, and a gadget copies nothing for a summoner that is
	 * dead. THE DUNGEON BEING LEFT, OR ANOTHER ENTERED, as a kept stack's: the record remembers `DungeonBeingWalked`
	 * as it was written, and this answers none for a record of another. A NEW FLOOR of the same dungeon changes
	 * nothing. NOT REPLICATED: only the authority's gadgets read it.
	 */
	const FCataclysmWeaponSkill* SkillGadgetsCopy() const;

	/** Write the record `SkillGadgetsCopy` reads: this row, in the dungeon being walked now. */
	void NoteSkillGadgetsCopy(const FCataclysmWeaponSkill& Skill);

	/**
	 * How many times the mana cost of this character's Ultimate is doubled now: the paid uses of a skill in the
	 * Ultimate slot counted while Mana Weaver's ten-piece bonus was held, in the dungeon being walked. Ruled
	 * 2026-10-14 by the coordinating session, for "Instead, its mana cost is doubled every time you use it. This cost
	 * resets at the beginning of every dungeon". Read by `UCataclysmGameplayAbility::UltimateCostDoublingFactor`.
	 *
	 * NOUGHT FOR A COUNT OF ANOTHER DUNGEON, the comparison a kept stack and the gadgets' record make: the count
	 * remembers `DungeonBeingWalked` as it was advanced. That comparison is what "resets at the beginning of every
	 * dungeon" is, and nothing in the dungeon game mode calls this component for it. A NEW FLOOR of the same dungeon
	 * changes nothing. A DEATH clears it: `ClearWhatDeathEnds`. NOT REPLICATED: the authority pays every cost.
	 */
	int32 UltimateCostDoublingsHeld() const;

	/**
	 * Count one paid use of the Ultimate, to at most `MostUltimateCostDoublings`, in the dungeon being walked now. A
	 * count of another dungeon starts again at one. Called by `UCataclysmSkillTemplate::CommitAndBegin` after the
	 * use was paid for, and only for a use that was not a free start.
	 */
	void NoteUltimateCostDoubled();

	/** The most times the Ultimate's cost is doubled: 30, a cost of about a thousand million times its own. Ruled. */
	static constexpr int32 MostUltimateCostDoublings = 30;

	/**
	 * How many stacks of one row's own this character holds now: nought once
	 * the row's window has passed since the last grant. Issue #1833.
	 */
	int32 OwnStacksHeld(FName StackKey) const;

	/**
	 * How many hits in a row one row has counted on this target: nought for
	 * any other target, out of combat, and for a count begun before the
	 * current combat. Issue #1833, phase 2.
	 */
	int32 ConsecutiveHitsOn(FName StackKey, const AActor* Target) const;

	/**
	 * Count one landed hit on this target for one row, up to its cap. A hit on
	 * a different target, or the first in a new combat, starts the count again
	 * at one. Issue #1833, phase 2, ruled 2026-09-24.
	 */
	void GrantConsecutiveHit(FName StackKey, const AActor* Target, int32 Cap);

	/**
	 * Receive one stack another character's row places on this one, up to its
	 * cap (0 is none), restarting its window. Issue #1833, phase 2. Keyed by
	 * the row; each stack is worth `PercentPerStack`.
	 */
	void ReceivePlacedStack(FName Key, float PercentPerStack, float WindowSeconds,
							int32 Cap, bool bCutsDamage);

	/** The three things a placed stack does. The War vow options' third slice, V3a, 2026-11-25, added the third. */
	enum class EPlacedStackKind : uint8
	{
		ArmourRemoved,
		DamageCut,
		RetaliationTaken,
		// THE WAR TREES' ENGINE SLICE E2 (2026-11-27): issue #964's mark, "the target takes +3% increased damage per
		// point from all sources" (Gash, Marked Territory), read at the damage taken step with the Deathmark;
		DamageTaken,
		// and Rend's "reduces the target's damage reduction by 1% per point", taken from its damage reduction.
		DamageReductionRemoved,
		// THE WAR WEAPON SKILLS' SLICE WS4b (issue #2972, the WS4 plan's P7): what a self buff lays on the allies near its
		// caster at the cast, because a minion has no stat line: War Shout's share of "your armor by 15%", read at the
		// armour step as a multiplier on the armour the defender has (`ArmourIncreasedPercentNow`);
		ArmourIncreased,
		// and Fortress's "nearby allies within 6 meters take 30% less damage", a "less" of its own for every defender
		// (`DamageTakenLessPercentNow`, step 6a3 of `UCataclysmDamageCalculation`).
		DamageTakenLess,
	};

	/** The same, saying which of the three the stack does. The form above places `ArmourRemoved` or `DamageCut`. */
	void ReceivePlacedStack(FName Key, float PercentPerStack, float WindowSeconds, int32 Cap, EPlacedStackKind Kind);

	/** Make the stacks held under `Key` last `Seconds` longer, and say whether any stand. */
	bool LengthenPlacedStack(FName Key, float Seconds);

	/**
	 * Take one row's placed stacks off this character at once, whatever their window has left; nothing when none is
	 * held under `Key`. The War weapon skills' slice WS4b (issue #2972): a self buff takes back what it laid on its allies
	 * at the cast when it ends, however it ends, as it takes back the damage modifier it laid beside them.
	 */
	void RemovePlacedStack(FName Key);

	/** How many stacks one row has on this character now, by the key they were placed under; nought once its window is over. */
	int32 PlacedStacksNow(FName Key) const;

	/**
	 * How much more armour this character has now from the `ArmourIncreased` stacks placed on it, in per cent, summed;
	 * nought with none. A multiplier of its own on the armour it meets a blow with (`UCataclysmDamageCalculation`, step
	 * 3). Slice WS4b, War Shout's allies.
	 */
	float ArmourIncreasedPercentNow() const;

	/**
	 * How much less damage this character takes now from the `DamageTakenLess` stacks placed on it, in per cent, summed
	 * and held between nought and 99, as every "less" is held short of all of it. Slice WS4b, Fortress's allies.
	 */
	float DamageTakenLessPercentNow() const;

	/** `ArmourIncreasedPercentNow` of `Carrier`'s component, or nought for any other component. For the armour step. */
	static float PlacedArmourIncreasedPercentOn(const UAbilitySystemComponent* Carrier);

	/** `DamageTakenLessPercentNow` of `Carrier`'s component, or nought for any other component. For step 6a3. */
	static float PlacedDamageTakenLessPercentOn(const UAbilitySystemComponent* Carrier);

	/**
	 * How much more retaliation this character takes now, in per cent, from the Thornwall stacks placed on it, summed;
	 * nought with none. Read per target by `UCataclysmRetaliation`, as a multiplier of its own on the receiving side
	 * (ruled 2026-11-25). V3a.
	 */
	float RetaliationTakenPercentNow() const;

	/**
	 * The share of this character's damage the stacks placed on it take away
	 * now, 0 to 100. Issue #1833, phase 2. Read by `ApplyHit` on the attacker.
	 */
	float DamageCutPercentNow() const;

	/**
	 * What the hit about to be resolved takes on top, as a percentage, when it
	 * is the Nth of a worn "every Nth hit you take" row, or 0. Issue #1833,
	 * phase 2. Asked BEFORE the hit is resolved, because the event that counts
	 * it fires after.
	 */
	float NthHitTakenBonusPercent() const;

	/**
	 * What the attack about to be made deals more, in per cent, when it is the Nth of a worn "every Nth attack deals
	 * more" row, or 0: Flurry (R11). Asked before the attack is counted, as `NextAttackIsNth` is. The War trees' engine
	 * slice E2 (2026-11-27).
	 */
	float NthAttackMorePercent() const;

	/**
	 * The share of the mana held that the spell about to be paid for adds to
	 * its cost, as a percentage, when it is the Nth of a worn "every Nth spell"
	 * row, or 0. Issue #1833, phase 2: its normal cost PLUS this, ruled
	 * 2026-09-24.
	 */
	float NthSpellExtraManaPercent() const;

	/** Whether the attack about to be paid for is the Nth of a worn row. */
	bool NextAttackIsNth() const;

	/**
	 * Count one event of this kind for every worn "every Nth" row of it. The
	 * Nth starts the count again. Issue #1833, phase 2. A count ends at death,
	 * and when the character leaves a combat it was counted in.
	 */
	void NoteNthEvent(ECataclysmEveryNth Kind);

	/** One worn "every Nth" row's count, as the line above the skill bar shows it. */
	struct FHeldNthCount
	{
		ECataclysmEveryNth Kind = ECataclysmEveryNth::None;
		int32 Count = 0;
		int32 EveryNth = 0;
	};

	/** Every worn "every Nth" row with a count above nought, in the order worn. */
	TArray<FHeldNthCount> NthCountsForDisplay() const;

	/**
	 * Grant one stack of a row's own, up to its cap, and restart its window.
	 * Issue #1833. A cap or window of nothing grants nothing.
	 */
	void GrantOwnStack(FName StackKey, float WindowSeconds, int32 Cap);

	/**
	 * Remove every own stack whose key belongs to `Node`: the key is `Node` followed by `:`, `_From` or `_Row`. Both kinds
	 * of own stack, the ones that lapse together and the ones that lapse alone. The War trees' engine slice E2
	 * (2026-11-27), for `own_stacks_removed`.
	 */
	void RemoveOwnStacksOf(const FString& Node);

	/** The name of the node a passive row's copy belongs to: its own name less `_From<N>` and `_Row<N>`. War trees E2. */
	static FString NodeOfRowName(const FString& RowName);

	/**
	 * The two action names a row uses to grant a charge the next use spends.
	 * Issue #1833, phase 2. `tools/generate_datatables.py` holds the same two in
	 * `NEXT_USE_ACTIONS`.
	 */
	static const TCHAR* NextSkillDamageAction;
	static const TCHAR* NextAttackDamageAction;

	/**
	 * "Every 30 seconds your next skill is cast at 300%-500% effectiveness".
	 * Issue #1833, timed grants: a skill charge that multiplies the spending
	 * use's damage. In `NEXT_USE_ACTIONS` too.
	 */
	static const TCHAR* NextSkillEffectivenessAction;

	/**
	 * The two action names a row uses to place stacks on the other character of
	 * its event. Issue #1833, phase 2. `tools/generate_datatables.py` holds the
	 * same two in `PLACED_ACTIONS`. The first takes a share of the enemy
	 * struck's armour, the second a share of the attacker's damage.
	 */
	static const TCHAR* EnemyArmorRemovedAction;
	static const TCHAR* AttackerDamageRemovedAction;

	/**
	 * Thornwall's stack, placed on the attacker of a landed hit that is not a tick: `hit_taken` names the attacker
	 * since the War vow options' third slice, V3a, 2026-11-25 ("any hit: pass the attacker on hit taken"). Each stack
	 * raises the retaliation that character takes, read per target by `UCataclysmRetaliation::Pay` and `PayPulse`
	 * through `RetaliationTakenPercentNow`. In `PLACED_ACTIONS` too.
	 */
	static const TCHAR* AttackerRetaliationTakenAction;
	/** `enemy_damage_taken`: a stack on the enemy of the event raising the damage it takes. War trees E2 (#964). */
	static const TCHAR* EnemyDamageTakenAction;
	/** `enemy_damage_reduction_removed`: a stack on the enemy of the event lowering its damage reduction. Rend. */
	static const TCHAR* EnemyDamageReductionRemovedAction;

	/**
	 * The armour stack of `EnemyArmorRemovedAction` placed on every enemy within `NearbyActionRadiusCm` of the
	 * wearer. The War vow options' second slice, V2b, 2026-11-25: Warlord. In `PLACED_ACTIONS` too.
	 */
	static const TCHAR* EnemyArmorRemovedNearbyAction;

	/**
	 * The three "every Nth" action names. Issue #1833, phase 2.
	 * `tools/generate_datatables.py` holds the same three in `NTH_ACTIONS`.
	 */
	static const TCHAR* NthHitTakenDamageAction;
	static const TCHAR* NthSpellManaCostAction;
	static const TCHAR* NthAttackNoDamageAction;
	/** `nth_attack_more_damage`. The War trees' engine slice E2 (2026-11-27). */
	static const TCHAR* NthAttackMoreDamageAction;

	/**
	 * The six cooldown reset action names. Issue #1833, the cooldown reset
	 * action. `tools/generate_datatables.py` holds the same six in
	 * `COOLDOWN_RESET_ACTIONS`.
	 */
	static const TCHAR* CooldownResetAllAction;
	static const TCHAR* CooldownResetOthersAction;
	static const TCHAR* CooldownResetHeavyAction;
	static const TCHAR* CooldownResetSpecialAction;
	static const TCHAR* CooldownResetMovementAction;
	static const TCHAR* CooldownResetEventSkillAction;

	/**
	 * Roll a cooldown reset action's chance and, on a success, clear the
	 * cooldowns it names. Issue #1833, the cooldown reset action.
	 *
	 * THE ROLL IS 0 TO 100 AND A ROLL BELOW THE CHANCE SUCCEEDS, the rule the
	 * cooldown skip already follows. A CHANCE OF 100 ALWAYS SUCCEEDS BECAUSE IT
	 * IS COMPARED AND NOT ROLLED, since issue #2201: the roll can be 100 itself,
	 * and a roll equal to the chance fails. The console variable
	 * `Cataclysm.CooldownResetRoll` pins it for tests.
	 *
	 * A cooldown is a duration effect granting its slot's `Cooldown.*` tag
	 * (`UCataclysmGameplayAbility::ApplyCooldown`), so clearing one is removing
	 * every effect granting that tag, which is what `RefundCooldown` does too.
	 *
	 * @param EventTags  the event's skill tags, whose `Slot.*` tag says which
	 *                   slot fired. Read only by `Others` and `EventSkill`; with
	 *                   no slot named, those clear nothing
	 * @return how many cooldown effects were cleared
	 */
	int32 RollAndResetCooldowns(const FCataclysmPoolAction& Action,
								const FGameplayTagContainer* EventTags,
								bool* bOutRollSucceeded = nullptr,
								const AActor* HitOf = nullptr);

	/**
	 * The three cooldown reduction action names and the next-spell cooldown
	 * charge. Issue #1833, the cooldown reduction action; `others` is the Death
	 * trees' slice C3b, for Turn of the Wheel.
	 * `tools/generate_datatables.py` holds the first three in
	 * `COOLDOWN_REDUCE_ACTIONS` and the fourth in `NEXT_USE_ACTIONS`.
	 */
	static const TCHAR* CooldownReduceAllAction;
	static const TCHAR* CooldownReduceHeavyAction;
	static const TCHAR* CooldownReduceOthersAction;
	static const TCHAR* NextSpellCooldownReducedAction;

	/**
	 * The cleanse action name: a row whose Action is this cleanses its wearer, `UCataclysmDebuffs::Cleanse`. Ruled
	 * 2026-09-26, for "You are cleansed every 5 seconds". The enchantment row and the name in
	 * `tools/generate_datatables.py`'s action vocabulary, `CLEANSE_ACTION`, were written on 2026-10-05, issue #1833.
	 */
	static const TCHAR* CleanseAction;

	/**
	 * The action that applies a random damage over time to the other character
	 * of its event. Issue #1833 group D, ruled 2026-09-30. `tools/generate_datatables.py`
	 * holds the same name in `RANDOM_DOT_ACTION`. See
	 * `FCataclysmPoolAction::bRandomDamageOverTime`.
	 */
	static const TCHAR* ApplyRandomDotAction;

	/**
	 * Whether the action row kept under this key is waiting out its trigger
	 * cooldown now. Issue #1833 group D. False for a key that has never fired.
	 */
	bool TriggerCoolingDown(FName TriggerKey) const;

	/** Let nothing kept under this key act for this many seconds, as `TriggerCoolingDown` answers. */
	void StartWait(FName TriggerKey, float Seconds);

	/**
	 * The action that lowers health to a share of its maximum and never raises
	 * it. Issue #1833 group D part 2, ruled 2026-09-30.
	 * `tools/generate_datatables.py` holds the same name in `HEALTH_CAP_ACTION`.
	 * See `FCataclysmPoolAction::bHealthCap`.
	 */
	static const TCHAR* HealthCappedAtAction;

	/**
	 * The two actions on the characters near the wearer. Issue #1833 group D
	 * part 3, ruled 2026-10-01. `tools/generate_datatables.py` holds the same
	 * names in `NEARBY_ACTIONS`. See `ECataclysmNearbyAction`.
	 */
	static const TCHAR* SmiteNearbyAction;
	static const TCHAR* HealNearbyEnemiesAction;

	/**
	 * The two actions that deal the remaining damage of the wearer's own damage
	 * over time effects. Issue #1833 group D part 4, ruled 2026-10-01.
	 * `tools/generate_datatables.py` holds the same names in
	 * `REMAINING_DAMAGE_ACTIONS`. See `ECataclysmRemainingDamage`.
	 */
	static const TCHAR* RemainingDamageNearbyAction;
	static const TCHAR* RemainingDamageTargetAction;

	/**
	 * The two actions that apply a status to the other character of their event.
	 * Issue #1833 group E part 1, ruled 2026-10-01. `tools/generate_datatables.py`
	 * holds the same names in `APPLY_STATUS_ACTIONS`. See `ECataclysmApplyStatus`.
	 */
	static const TCHAR* ApplyStatusAction;
	static const TCHAR* ApplyStatusSecondsAction;

	/**
	 * The two statuses a status action may name that are not ailments: a
	 * stagger, through `UCataclysmSkillEffects::ApplyStagger`, and one debuff
	 * from `UCataclysmAilments::RandomDebuffPool`. `tools/generate_datatables.py`
	 * holds the same names in `APPLY_STATUSES`.
	 */
	static const TCHAR* StaggerStatus;
	static const TCHAR* RandomDebuffStatus;

	/**
	 * A third status name that is not one ailment: EACH OF THE FIVE DAMAGE OVER
	 * TIME AILMENTS, Bleed, Poison, Disease, Necrosis and Burn, applied in turn.
	 * The owner, 2026-10-08, for "Your first hit against each enemy applies all
	 * your active DoTs instantly". Not Void Splinter. The five are
	 * `UCataclysmAilments::RandomDamageOverTimePool`, the one list of them the
	 * engine holds. `ApplyStatusAction` alone may name it; the generator holds
	 * the same name in `ALL_DOTS_STATUS` and refuses it on every other action.
	 */
	static const TCHAR* AllDotsStatus;

	/**
	 * A fourth status name that is not an ailment: A SILENCE, through `UCataclysmSilence::ApplySilence`, for
	 * `UCataclysmSilence::SilenceSeconds`. Ruled 2026-10-17, for "Null Emperor (2-Piece Bonus): Your attacks have a
	 * 25% chance to silence an enemy for 1 second". `ApplyStatusAction` alone may name it; the generator holds the
	 * same name in `SILENCE_STATUS` and refuses it on every other action.
	 */
	static const TCHAR* SilenceStatus;

	/**
	 * The three actions that lay a status on THE WEARER. Ruled 2026-10-06. The first two are `ApplyStatusAction`
	 * and `ApplyStatusSecondsAction` with the wearer as the character the status is laid on; the third applies it
	 * once at the value's multiple of its ordinary size. `tools/generate_datatables.py` holds the same names in
	 * `APPLY_STATUS_TO_SELF_ACTIONS`.
	 */
	static const TCHAR* ApplyStatusToSelfAction;
	static const TCHAR* ApplyStatusToSelfSecondsAction;
	static const TCHAR* ApplyStatusToSelfSizedAction;

	/**
	 * Two more statuses. `StunStatus` is a stun for the row's seconds: on the wearer, or on the event's other character by
	 * `ApplyStatusSecondsAction` (Riposte, ruled 2026-11-25; Nothing Moves You, 2026-12-21). `AppliedDotStatus`, which only
	 * an action that lays a status on the wearer may name, is the ailment the wearer has just applied to another
	 * character, which `NoteDotApplied` records before the `dot_applied` event is raised.
	 */
	static const TCHAR* StunStatus;
	static const TCHAR* AppliedDotStatus;

	/**
	 * One more status, which only `ApplyStatusToSelfAction` may name: ONE OF THE WEARER'S PER-TYPE RESISTANCES, DRAWN
	 * AND HELD AT NOUGHT until the row fires again. Ruled 2026-10-12 under the owner's delegation, for "Every 5
	 * seconds, one of your resistances is reduced to 0 until this triggers again". `tools/generate_datatables.py`
	 * holds the same name in `RANDOM_RESISTANCE_AT_NOUGHT_STATUS`. See `HoldARandomResistanceAtNought`.
	 */
	static const TCHAR* RandomResistanceAtNoughtStatus;

	/**
	 * Draw one of this character's per-type resistances and hold it at nought, in place of the one held before.
	 * Ruled 2026-10-12 under the owner's delegation.
	 *
	 * THE DRAW IS OVER EVERY PER-TYPE RESISTANCE THE CHARACTER HOLDS, the eight of
	 * `UCataclysmItemModifiers::DamageTypeNames` for a player, each equally likely, whatever each one reads. A PLAIN
	 * DRAW: the one held before may be drawn again. `Cataclysm.RandomResistancePick` pins the draw for tests, by the
	 * resistance's place in that list.
	 *
	 * NOTHING IS WRITTEN TO AN ATTRIBUTE. The damage type drawn is kept on this component, and
	 * `UCataclysmDamageCalculation::TypedResistanceOf` reads it wherever a per-type resistance is read. So a gear
	 * refresh, which writes the whole stat line again, neither erases the hold nor has to know about it; and the
	 * figure the gear gives is still there when the hold moves to another resistance.
	 *
	 * A CHARACTER WITH NO PER-TYPE RESISTANCE DRAWS NOTHING. An enemy holds one all-resistance figure and none of the
	 * eight, so this holds nothing on it and returns false.
	 *
	 * @return whether a resistance is now held
	 */
	bool HoldARandomResistanceAtNought();

	/**
	 * The damage type whose resistance this character is holding at nought, or none.
	 *
	 * RELEASED WHEN NO WORN ACTION NAMES `RandomResistanceAtNoughtStatus` ANY MORE (`SetPoolActions`), and by
	 * `ClearWhatDeathEnds`. Not released by time, by leaving combat or by a new dungeon floor: the sentence holds it
	 * "until this triggers again".
	 */
	FName ResistanceHeldAtNought() const { return ResistanceHeldAtNoughtType; }

	/**
	 * And one more status only `ApplyStatusToSelfAction` may name: A RANDOM BUFF OR DEBUFF, laid on the wearer.
	 * Ruled 2026-10-12 under the owner's delegation, for "Shard of Anarchy (2-Piece Bonus): Every 30 seconds, a
	 * random buff or debuff is applied to you". `tools/generate_datatables.py` holds the same name in
	 * `RANDOM_BUFF_OR_DEBUFF_STATUS`. See `ApplyRandomBuffOrDebuff`.
	 */
	static const TCHAR* RandomBuffOrDebuffStatus;

	/**
	 * And one more status only `ApplyStatusToSelfAction` may name: A RANDOM BUFF, NEVER CHAOTIC BARRIER, laid on the
	 * wearer in place of the buff held. Ruled 2026-10-26 for the random buff Chaotic Barrier (issue #2538, batch 4):
	 * "when hit, at most once per 10 s, draw another random buff other than itself, which replaces it". ONLY THE ROW
	 * WRITTEN IN CODE FOR THAT BUFF NAMES IT, so `tools/generate_datatables.py` holds no twin and refuses it in a sheet.
	 * See `HoldARandomBuff`.
	 */
	static const TCHAR* RandomBuffStatus;

	/** How long a buff drawn from `RandomBuffTable` is held, in seconds. Ruled 2026-10-12. Not the row's period. */
	static constexpr float RandomBuffSeconds = 30.0f;

	/**
	 * One buff a row may draw: the name of its row in `game/Data/StatusEffects.csv`, and the stat lines it lays on
	 * its holder, each a stat's name and a modifier on it.
	 *
	 * AND, SINCE BATCH 2 OF ISSUE #2538 (2026-10-26), EFFECT ROWS IT WEARS WHILE IT IS HELD, and kept stacks it lays
	 * when it is drawn. See `HeldRandomBuffEffectRows` and `HoldARandomBuff`.
	 */
	struct FRandomBuff
	{
		const TCHAR* Name = nullptr;
		TArray<TPair<FName, FCataclysmStatModifier>> Lines;

		/** Rows of `game/Data/EnchantmentEffects.csv`, by row name, worn while the buff is held. */
		TArray<FName> WornRows;

		/** How many kept stacks each worn row that keeps them gains at the draw, to its own cap. Nought for none. */
		int32 KeptStacksAtDraw = 0;
	};

	/**
	 * The enchantment name a buff's worn rows are renamed under, "RandomBuff:" and the buff's name. Every key a row
	 * keeps begins with its enchantment name, so the buff's stacks, windows and trigger cooldowns are its own: a
	 * wearer of the set the row belongs to keeps the set's apart from the buff's. Issue #2538, batch 2.
	 */
	static FString RandomBuffEnchantmentName(const TCHAR* BuffName);

	/**
	 * The buffs a random buff is drawn from, in the order `Cataclysm.RandomBuffPick` counts in. Ruled 2026-10-12.
	 *
	 * A TABLE, SO THAT THE OWNER'S ANSWER CHANGES THE TABLE AND NOT THE MECHANISM. The owner answered on 2026-10-26,
	 * "Add everything": every Buff row of the status table joins the pool once it is built as a standalone buff
	 * (issue #2538), appended at the end so that the places before it keep their buffs. It holds seventeen, every Buff
	 * row: Mana Surge, Tactical Advantage, Famished, Commander, Divine Aegis and Spellslinger, each the stat line its own
	 * description states; Dervish and Warhound (2026-10-26, batch 1), each the stat lines of the set row that builds
	 * it; Sanctified Power, Demonic Rage, Temporal Flux and Void (2026-10-26, batch 2), each wearing the set rows that
	 * build it, by name (`FRandomBuff::WornRows`); and Death, Feasting and The Ascended (2026-10-26, batch 3), and
	 * Plague and Chaotic Barrier (2026-10-26, batch 4), each wearing rows of its own written in code, in the `.cpp`, so
	 * this header need not know the row.
	 *
	 * NONE IS LEFT OUT, since batch 4.
	 *
	 * `tools/tests/test_the_random_buff_table_names_buff_rows.py` reads the names out of this function's body and
	 * holds the list. Keep each entry's name on a line of the shape `Buff.Name = TEXT("...");`, which is what that
	 * test reads.
	 */
	static const TArray<FRandomBuff>& RandomBuffTable();

	/**
	 * Lay a random buff or a random debuff on this character, at even odds. Ruled 2026-10-12.
	 *
	 * A DEBUFF IS THE MERGED DRAW: `UCataclysmAilments::ApplyRandomDebuff`, called as `RandomDebuffStatus` calls it
	 * for a wearer. It lasts what that debuff lasts. A BUFF IS `HoldARandomBuff`. Neither ends the other.
	 * `Cataclysm.RandomBuffOrDebuffPick` pins which for tests: 0 a buff, 1 a debuff.
	 *
	 * @return whether anything was laid
	 */
	bool ApplyRandomBuffOrDebuff();

	/**
	 * Draw one buff from `RandomBuffTable` and hold it for `RandomBuffSeconds`, in place of the one held before.
	 * Ruled 2026-10-12. Each entry equally likely; `Cataclysm.RandomBuffPick` pins the draw for tests, by the
	 * entry's place in the table.
	 *
	 * THE NAME AND THE TIME IT ENDS ARE KEPT HERE, AND THE GEAR REFRESH READS THE LINES. A gear refresh writes the
	 * character's whole stat line from its sources, so a line that is not from gear has to be one of the sources it
	 * gathers. `UCataclysmEquipmentComponent::RefreshAttributes` asks `HeldRandomBuffStatModifiers` beside the
	 * dungeon floor's modifiers, and this function runs that refresh once the buff is held.
	 *
	 * A CHARACTER WITH NO EQUIPMENT COMPONENT HOLDS THE NAME AND GETS NO LINE, because nothing writes it a stat
	 * line. That is every enemy.
	 *
	 * AND THE ROWS IT WEARS ARE BUILT BY THE SAME REFRESH, and then each worn row that keeps stacks gains
	 * `FRandomBuff::KeptStacksAtDraw` of them, to its own cap. Issue #2538, batch 2. A character with no equipment
	 * component wears no row and so gains none.
	 *
	 * AND A BUFF MAY BE LEFT OUT OF THE DRAW, by name, since batch 4 (2026-10-26): Chaotic Barrier's draw leaves out
	 * Chaotic Barrier. The others are drawn as before, each equally likely; a pin naming the one left out draws among
	 * the others.
	 *
	 * AND FOR A STATED NUMBER OF SECONDS, since 2026-11-17: a self buff writing `Effect=RandomBuff` holds what it drew
	 * for its own duration (issue #2580, [N5]). Nought or less is `RandomBuffSeconds`, as before.
	 *
	 * @return whether a buff is now held
	 */
	bool HoldARandomBuff(FName Excluded = NAME_None, float Seconds = 0.0f);

	/** The name of the buff held, or none: none once its seconds have passed, whether or not anything has noticed. */
	FName HeldRandomBuff() const;

	/** How many seconds the held buff has left, or nought when none is held. */
	float HeldRandomBuffSecondsLeft() const;

	/** The held buff's lines, keyed by stat as every modifier map is. Empty when none is held. */
	TMap<FName, TArray<FCataclysmStatModifier>> HeldRandomBuffStatModifiers() const;

	/**
	 * Copies of the effect rows the held buff wears, each renamed under `RandomBuffEnchantmentName`. Empty when none
	 * is held. Issue #2538, batch 2. `UCataclysmEquipmentComponent::RefreshAttributes` builds them with the worn
	 * rows' builder, so their actions reach `PoolActions` and their lines the stat line.
	 *
	 * THEY END WITH THE BUFF: once it is replaced or its seconds pass, the refresh that follows builds none of them,
	 * and `SetPoolActions` forgets every kept stack no action carries. A named row the loaded table does not hold is
	 * left out, with the table's own warning.
	 *
	 * AND, SINCE BATCH 3 (2026-10-26), THE ROWS OF ITS OWN that the `.cpp` writes for Death, Feasting and The
	 * Ascended, and since batch 4 for Plague and Chaotic Barrier, after the worn rows and renamed the same way.
	 */
	TArray<FCataclysmEnchantmentEffectRow> HeldRandomBuffEffectRows() const;

	/** The event raised when a skill's ability ends without being cancelled, with the skill's tags. */
	static const TCHAR* SkillEndEvent;

	/**
	 * Record which ailment this character has just applied to another, by its name, for a row that lays "the
	 * same" on the wearer. Called by `UCataclysmSkillEffects::ApplyDamageOverTime` before it raises `dot_applied`.
	 */
	void NoteDotApplied(const FString& Ailment) { LastAppliedDotAilment = Ailment; }

	/**
	 * Lay a status action's status on the wearer, by the wearer. Ruled 2026-10-06.
	 *
	 * THE AILMENT RULE IS NOT ASKED. The owner's rule of 2026-09-02 (issue #917; a tenth of maximum health until the
	 * ruling of 2026-11-26, more than nought dealt since) is about what a BLOW may lay on its target. These rows state their status without condition and most have no blow at all. THE STUN'S
	 * IMMUNITY WINDOW IS KEPT, so a wearer is not stunned back to back.
	 *
	 * @return whether anything was applied
	 */
	bool ApplyStatusToTheWearer(const FCataclysmPoolAction& Action);

	/**
	 * The action that opens the wearer's no-damage window for its value in
	 * seconds. Issue #1833 group E part 2, ruled 2026-10-02.
	 * `tools/generate_datatables.py` holds the same name in
	 * `DAMAGE_IMMUNITY_ACTION`. See `FCataclysmPoolAction::bDamageImmunity`.
	 */
	static const TCHAR* DamageImmunityAction;

	/**
	 * The action that MOVES ITS WEARER TO A RANDOM REACHABLE POINT within its value in metres. Ruled 2026-10-12 by
	 * the coordinating session under the owner's delegation, for "Teleport to a random location within 4 meters when
	 * hit". `tools/generate_datatables.py` holds the same name in `TELEPORT_RANDOMLY_ACTION`. See
	 * `FCataclysmPoolAction::bTeleportRandomly` and `TeleportTheWearerRandomly`.
	 */
	static const TCHAR* TeleportRandomlyAction;

	/**
	 * How many points `TeleportTheWearerRandomly` asks the navigation system for before it gives up and leaves the
	 * wearer where it stands. A JUDGEMENT OF THE WRITING SESSION and not a ruled number.
	 *
	 * MORE THAN ONE BECAUSE THE NAVIGATION SYSTEM'S ANSWER IS NOT HELD TO THE RADIUS ASKED. It picks a point in a
	 * navigation polygon the circle reaches, and that point can lie outside the circle. A point further than the
	 * row's metres is thrown away and another is asked for. SINCE 2026-12-21 SO IS A POINT THAT FAILS ANY OTHER CHECK:
	 * one the character does not fit at, one in a chasm, and one outside a 1 On 1 arena the character is inside.
	 */
	static constexpr int32 TeleportRandomlyDraws = 8;

	/**
	 * The share of maximum health, in per cent, that the hit being announced as `hit_taken` took from health, for
	 * `HitTookAtLeastPercentOfMaxHealth`; -1 at every other moment. The Death trees' slice C6d2 (2026-11-25). WRITTEN BY
	 * `NoteHitTaken` ONLY, for the length of its announcement. `hit_taken` carries the same share as its amount, as
	 * ruled; the condition reads this because an action's condition is judged without the amount in hand.
	 */
	float HitBeingAnnouncedPercentOfMaxHealth = -1.0f;

	/**
	 * True while `CurrentConditions` is counting what followers hold back of the class resource. Window death3-w2 found
	 * the cycle: `UCataclysmCommand::ReservedFervourAmong` asks `UCataclysmSecondSelf::Chosen`, which asks a stat, which
	 * asks `CurrentConditions` again, without end, and the editor stopped on a stack overflow. A reading made inside
	 * that count leaves the reserve at nought; the Second Self's flag is no full-bar row, so nothing it reads changes.
	 */
	mutable bool bCountingFervourReserve = false;

	/** See `SetKillChainStackKeys`. */
	TSet<FName> KillChainStackKeys;

	/**
	 * Move this character to a random reachable point within this many metres of where it stands, or leave it where
	 * it stands. Ruled 2026-10-12, for "Teleport to a random location within 4 meters when hit".
	 *
	 * WHERE IT MAY LAND. A point the navigation system says a path exists to from where the character stands
	 * (`UNavigationSystemV1::GetRandomReachablePointInRadius`, the call an enemy's roaming makes), no further along
	 * the ground than the metres given, and where `UWorld::FindTeleportSpot` says the character's collision fits
	 * without overlapping anything that blocks it. A point that fails either is not used. So the character is never
	 * put inside a wall, inside another character or off the navigation mesh. THE METRES ARE HELD TO WITHIN 0.01
	 * CENTIMETRES, a tenth of a millimetre, after the fit: the function's comment at that comparison says why. NOR IS IT
	 * PUT IN A CHASM OR OUTSIDE A 1 ON 1 ARENA IT IS INSIDE (`UCataclysmMovement::AutomaticMoveMayEndAt`), ruled by the
	 * coordinating session on 2026-12-21, since the player did not choose the move. A point that fails any of these is
	 * thrown away and another is drawn, `TeleportRandomlyDraws` in all.
	 *
	 * IT STAYS PUT, and this returns false, when: the character is dead; the metres are nought or less; a movement
	 * skill of the character's is running (a lasting charge or a Flicker between arrivals), because that skill
	 * measures its own walk from where the character was; the world has no navigation system, or that system finds no
	 * reachable point; or no draw passes, a point within one centimetre of where the character already stands failing too.
	 *
	 * IT IS NOT MOVEMENT. No distance is added to `MetresMovedSinceMeleeAttack` or `MetresWalkedTotal`, and the character
	 * is not marked as moving. The place the movement sampler last saw the character is moved by exactly what the
	 * character was moved by, so the sampler's next step measures only what the character walked. The standing-still
	 * clock starts again, as for every instant relocation (`NoteRelocatedInstantly`, issue #2388).
	 *
	 * NOTHING ELSE IS MOVED OR ENDED. Followers and minions stay where they are. No skill is cancelled.
	 *
	 * FOR TESTS, `Cataclysm.TeleportRandomlyDegrees` at nought or above pins the direction, in degrees from the
	 * world's X axis towards its Y axis, and `Cataclysm.TeleportRandomlyShare` then gives the distance as a share of
	 * the metres, from 0 to 1. A PINNED POINT IS TAKEN AS REACHABLE and the navigation system is not asked, because
	 * a world made for an automation test has none. Every other check is still made. Every draw is that same point unless
	 * `Cataclysm.TeleportRandomlyTurnDegrees` turns each one from the one before.
	 *
	 * @param Metres  the furthest the character may be moved, along the ground
	 * @return whether the character was moved
	 */
	bool TeleportTheWearerRandomly(float Metres);

	/**
	 * The action that FIRES EVERY GADGET THE WEARER COMMANDS, ONCE, AT ONCE, on `player_death`. Ruled 2026-10-19 by
	 * the coordinating session (C1), for "When you die, all your active traps and gadgets immediately trigger
	 * simultaneously": the sentence's gadget half; its trap half joins when traps are built. SINCE TRAPS LAYER 5
	 * (2026-10-22) THE TRAP HALF IS BUILT, as `trigger_traps_nearby` on `player_death` (`TriggerTrapsNearbyAction`).
	 * `tools/generate_datatables.py` holds the same name in `GADGETS_CAST_NOW_ACTION`. See
	 * `FCataclysmPoolAction::bGadgetsCastNow` and `ACataclysmMinion::FireEveryGadgetAtTheDeathOf`. SINCE ISSUE #3201
	 * (2026-12-09) the one row using it, and the trap half beside it, hang on `health_falls_below` at 25% with a trigger
	 * cooldown of 60 seconds, and no row hangs on `player_death`.
	 */
	static const TCHAR* GadgetsCastNowAction;

	/**
	 * The action that ENDS THE WEARER'S RUNNING BUFFS: `EndRunningBuffs`. Issue #3201 (2026-12-09), for "When your
	 * health falls below 50%, all your buffs are removed. (1 minute cd)". `tools/generate_datatables.py` holds the same
	 * name in `END_BUFFS_ACTION`. See `FCataclysmPoolAction::bEndBuffs`.
	 */
	static const TCHAR* EndBuffsAction;

	/**
	 * The action that reflects a share of the damage a block removed, and the
	 * nearby action scaled by armour. Issue #1833 group E part 3, ruled
	 * 2026-10-02. `tools/generate_datatables.py` holds the same names in
	 * `REFLECT_BLOCKED_ACTION` and `NEARBY_ACTIONS`.
	 */
	static const TCHAR* ReflectBlockedAction;

	/**
	 * The action that blasts and afflicts every enemy near an enemy that died.
	 * Ruled 2026-10-07. `tools/generate_datatables.py` holds the same name in
	 * `BLAST_FROM_THE_DYING_ACTION`.
	 */
	static const TCHAR* BlastFromTheDyingAction;

	/**
	 * The action that stuns every enemy near an enemy that died carrying the
	 * wearer's damage over time ailment. Ruled 2026-10-08, for "Chronomancer's
	 * Time-Lock (6-Piece Bonus)". The row's value is the chance, rolled once
	 * for the death, and its Stack Seconds is how long the stun lasts.
	 * `tools/generate_datatables.py` holds the same name in
	 * `STUN_NEAR_THE_DYING_ACTION`. See `UCataclysmContagion::StunNearTheDying`.
	 */
	static const TCHAR* StunNearTheDyingAction;

	/**
	 * The six ailment rider action names, one per `ECataclysmAilmentRider` but
	 * None. Issue #1833, ruled 2026-10-06. `AILMENT_RIDER_ACTIONS` in
	 * `tools/generate_datatables.py` holds the same six.
	 */
	static const TCHAR* AilmentDamageTakenAction;
	static const TCHAR* AilmentArmorRiderAction;
	static const TCHAR* AilmentDamageDealtAction;
	static const TCHAR* AilmentHealingReceivedAction;
	static const TCHAR* AilmentSpeedAction;
	static const TCHAR* AilmentMovementSpeedAction;
	static const TCHAR* AilmentSpreadOnDeathAction;
	static const TCHAR* AilmentDetonatesWhenReappliedAction;
	static const TCHAR* AilmentSpreadOnApplicationAction;

	/**
	 * `ailment_max_health_removed`, the rider that lowers its carrier's maximum
	 * health while it carries the ailment. Ruled 2026-10-08: "Enemies with
	 * Necrosis have 1%-2% less maximum health". `AILMENT_MAX_HEALTH_ACTION` in
	 * `tools/generate_datatables.py` holds the same name. See
	 * `RewriteMaximumHealthForAilments`.
	 */
	static const TCHAR* AilmentMaxHealthRiderAction;

	/**
	 * The most of its maximum health a carrier may have removed by its
	 * ailments' riders, in percent, however many ailments carry one.
	 * `MAX_AILMENT_MAX_HEALTH_REMOVED` in `tools/generate_datatables.py` refuses
	 * a row above it. Half, so a lowered maximum is never nought and nothing
	 * dies of it. A sanity bound, a judgement of the writing session.
	 */
	static constexpr float MaxAilmentMaxHealthRemovedPercent = 50.0f;

	/**
	 * The share of this character's maximum health its ailments' riders hold
	 * off it at this moment, in percent, or 0 when none does. What
	 * `RewriteMaximumHealthForAilments` last wrote, not a fresh sum.
	 */
	float AilmentMaxHealthRemovedPercentInForce() const
	{
		return AilmentMaxHealthRemovedInForce;
	}

	/** Which rider an action name is, or None. */
	static ECataclysmAilmentRider AilmentRiderNamed(const FString& Action);
	static const TCHAR* SmiteNearbyByArmourAction;

	/**
	 * A blow of a share of what the event's hit took from health on every enemy within the row's Event Value in metres.
	 * The War vow options' second slice, V2b, 2026-11-25: Pure Carnage and Ragnarok's shockwaves. In `NEARBY_ACTIONS`
	 * too.
	 */
	static const TCHAR* SmiteNearbyByHitAction;
	/** `smite_nearby_of_max_health`. The War trees' engine slice E2 (2026-11-27). */
	static const TCHAR* SmiteNearbyOfMaximumHealthAction;
	/** `smite_nearby_of_recent_damage_taken`. The War trees' engine slice E3 (2026-11-27), Wrathful Presence. */
	static const TCHAR* SmiteNearbyOfRecentDamageTakenAction;
	/** `smite_line_by_hit`. The War trees' engine slice E2 (2026-11-27), Seismic Slam (Berserker). */
	static const TCHAR* SmiteLineByHitAction;

	/** How far back `DamageTakenRecently` looks, in seconds: Wrathful Presence's "in the last 5 seconds". */
	static constexpr float RecentDamageTakenSeconds = 5.0f;

	/**
	 * Note damage this character took: what reached health, the energy shield, mana and the temporary absorb, from a hit
	 * only -- not a damage-over-time tick, not an aura's pulse, not an evaded blow (ticks were noted until 2026-12-21; the
	 * owner's ruling of 2026-12-16, hits only). Called by `UCataclysmVitalAttributeSet`. The War trees' engine slice E3.
	 */
	void NoteDamageTakenAmount(float Amount);

	/** All the damage noted by `NoteDamageTakenAmount` in the last `RecentDamageTakenSeconds`. Nought with no world. */
	float DamageTakenRecently() const;
	/** `strike_target_of_max_health`. The same slice. */
	static const TCHAR* StrikeTargetOfMaximumHealthAction;
	/** `next_attack_bonus_of_armor`. The same slice. */
	static const TCHAR* NextAttackBonusOfArmourAction;
	/** `cooldown_reduce_all_percent`. The War trees' engine slice E2 (2026-11-27). */
	static const TCHAR* CooldownReduceAllPercentAction;
	/** `strike_target_of_target_missing_health`. The same slice. */
	static const TCHAR* StrikeTargetOfTargetMissingHealthAction;
	/** `knock_back_target`. The same slice. */
	static const TCHAR* KnockBackTargetAction;
	/** `own_stacks_removed`. The War trees' engine slice E2 (2026-11-27). */
	static const TCHAR* OwnStacksRemovedAction;
	/** `next_retaliation_more`. The War trees' engine slice E2 (2026-11-27). */
	static const TCHAR* NextRetaliationMoreAction;
	/** `fervour_per_percent_of_max_health_leeched`. The War trees' engine slice E2 (2026-11-27), Vampiric Fury. */
	static const TCHAR* FervourPerPercentOfMaxHealthLeechedAction;
	/** The riders of 2026-11-27: Carnage, Spreading Thorns, Phantom Blades and Unbreakable Will. */
	static const TCHAR* FervourOfFrenzyDrainSecondsAction;
	static const TCHAR* RetaliationBurstOnKillAction;
	static const TCHAR* EchoStrikeLaterAction;
	/** `echo_hit_later`. Flaying Lash's second crack, WAR-WHP-H-4 (2026-12-10): a share of what the hit sent. */
	static const TCHAR* EchoHitLaterAction;
	/** `gadgets_pulled_to_placed`. Forward Operating Base, the War trees' window 2 (2026-11-28). */
	static const TCHAR* GadgetsPulledToPlacedAction;
	/** `gadget_empowered` and `gadget_overclocked`. Overcharge and Overclock, window 2 (2026-11-28). */
	static const TCHAR* GadgetEmpoweredAction;
	static const TCHAR* GadgetOverclockedAction;
	/** Volatile Construction, Coordinated Strike and Scrap and Rebuild's cooldown, window 2 (2026-11-28). */
	static const TCHAR* GadgetExplodesAction;
	static const TCHAR* GadgetsAttackHitEnemyAction;
	static const TCHAR* GadgetMoveCooldownCutAction;
	/** `cast_earthquake_by_fervour`, Colossus (the War weapon skills' slice WS1, issue #2972). */
	static const TCHAR* CastEarthquakeByFervourAction;
	/** The row Colossus casts. */
	static const TCHAR* ColossusSkillRow;

	/**
	 * Colossus's cast: Earthquake where the wearer stands, on the next tick (an event raised as a movement skill ends may
	 * come inside an ability's activation, where a grant is deferred and refused), its share read NOW, "at the moment
	 * of landing": `EmptySharePercent` at an empty pool, 100 at a full one, in a straight line. Whether it was queued.
	 */
	bool CastEarthquakeByFervour(float EmptySharePercent);

	/** The share `CastEarthquakeByFervour` reads, 0 to 1, from the Fervour held now. 1 with no pool. */
	float ColossusShare(float EmptySharePercent) const;

	/**
	 * Cut the gadget move cooldown that runs by `Seconds`, or, with none running, the next one the same amount. Scrap and
	 * Rebuild's "your next gadget move is ready 2 seconds sooner per point" (ruled 2026-11-28). A MOVE MADE WITH A SKILL
	 * THAT PLACES MACHINES (a Bolt Turret's, a Ballista's, Iron Fortress's) runs on that skill's own cooldown, and since
	 * 2026-12-21 it is cut too, while it is one that a move began (`NoteGadgetMoveBeganCooldown`). A cooldown that placing
	 * a gadget began is not a move's and is not shortened, a judgement.
	 */
	void CutNextGadgetMoveCooldown(float Seconds);

	/** What `CutNextGadgetMoveCooldown` holds for the next move's cooldown, taken by that move. */
	float PendingGadgetMoveCooldownCut = 0.0f;

	/**
	 * A gadget move has just begun the cooldown that runs on `Slot`'s key: remember it as one, and take off it what
	 * `CutNextGadgetMoveCooldown` held for the next move. Nothing with no cooldown running there, so a move whose cooldown
	 * was skipped leaves the cut held. Called by `UCataclysmDeployableSkill::ActivateAbility`. 2026-12-21.
	 */
	void NoteGadgetMoveBeganCooldown(ECataclysmAbilitySlot Slot);

	/**
	 * Whether this placing's empowerment of `Gadget` is free (Rapid Deployment, window 2), deciding it on the first ask
	 * for that gadget. Public for its probe.
	 */
	bool IsEmpowermentFree(const AActor* Gadget);

	/**
	 * THE LAST SURPRISE (ruled 2026-11-28), window 2: "the last trap's own blow deals, to each enemy it hits, the total
	 * every trap dealt in the last 10 s (its own trigger not counted), at most once every 30 s". Every trap blow's damage
	 * is noted (`NoteTrapDamageDealt`); the trigger of the only trap standing arms the surprise (`ArmLastSurprise`) with
	 * that total before its cast starts; each enemy a blow of that trigger reaches within `LastSurpriseBlowSeconds` takes
	 * it once (`TakeLastSurpriseFor`), as a hit of its own, unscaled.
	 */
	static const TCHAR* TrapLastSurpriseStat;
	static constexpr float LastSurpriseWindowSeconds = 10.0f;
	static constexpr float LastSurpriseEverySeconds = 30.0f;
	static constexpr float LastSurpriseBlowSeconds = 3.0f;
	void NoteTrapDamageDealt(float Amount);
	float TrapDamageDealtWithin(float Seconds) const;
	bool ArmLastSurprise(const AActor* Trap);
	void DisarmLastSurprise();
	float TakeLastSurpriseFor(TWeakObjectPtr<const AActor> Trap, const AActor* Target);
	TArray<TPair<float, float>> RecentTrapDamage;
	TWeakObjectPtr<const AActor> LastSurpriseTrap;
	float LastSurpriseTotal = 0.0f;
	float LastSurpriseEndsAtSeconds = -1.0f;
	float LastSurpriseReadyAtSeconds = -1.0f;
	float LastSurpriseReadyBefore = -1.0f;
	TSet<TWeakObjectPtr<const AActor>> LastSurpriseStruck;

	/** Precision Placement's reading, taken at each skill trap's placing. -1 before any. */
	float TrapsMaximumFervourCouldHoldAtPlacing = -1.0f;
	static const TCHAR* NextAttackBonusOfBlockedDamageAction;
	/**
	 * Blood Oath (`Bulwark_capstone_25`, option 3), the owner's Bulwark tree edit of 2026-12-21: "Each attack you make
	 * also deals, to its target, all the retaliation damage you have dealt since your previous attack." On
	 * `retaliation_dealt`, the retaliation dealt added to `NextAttackBonusStore` as Unbreakable Will's blocked damage
	 * is (`FCataclysmPoolAction::NextAttackBonusOf` 3), and paid whole on the next attack by
	 * `SpendStoredAbsorbedDamage`.
	 */
	static const TCHAR* NextAttackBonusOfRetaliationDealtAction;

	/**
	 * Blood for Blood (`Bulwark_keystone_tw_final`), ruled 2026-11-27: "50% of all damage you take is reflected back to
	 * the attacker. This reflection ignores resistances and cannot be blocked or evaded. The reflection percentage
	 * increases by 1% for every 2% of your maximum Fervour currently held, up to 100% at full Fervour." The stat is the
	 * 50. Its own function, `ReflectBloodForBlood`, called by `UCataclysmVitalAttributeSet` for every hit taken: not a
	 * damage-over-time tick and not an aura's pulse, since 2026-12-21 (the owner's ruling of 2026-12-16, hits only).
	 */
	static const TCHAR* BloodForBloodReflectPercentStat;

	/**
	 * Send `Taken` back to `Attacker` at Blood for Blood's share: the stat plus 1 for every 2% of the maximum class
	 * resource held, at most 100. A blow that cannot be mitigated or evaded, marked retaliation. Nothing without the stat,
	 * an attacker, or anything taken.
	 */
	void ReflectBloodForBlood(float Taken, AActor* Attacker);

	/** Whether a Phantom Blades echo is being struck now: the hit notice pays no Fervour for it. */
	bool IsStrikingAnEcho() const { return bStrikingAnEcho; }
	/** `execute_nearby_below`. The War trees' engine slice E2 (2026-11-27). */
	static const TCHAR* ExecuteNearbyBelowAction;

	/**
	 * What the next retaliation payment deals more, in per cent, spent by reading it: nought when none is held. Called
	 * by `UCataclysmRetaliation::Pay` for a payment that sends something. The War trees' engine slice E2 (Spiteful).
	 */
	float SpendNextRetaliationMorePercent()
	{
		const float Was = NextRetaliationMorePercent;
		NextRetaliationMorePercent = 0.0f;
		return Was;
	}

	/** What the next retaliation payment will deal more, or nought. For a test and the overlay. */
	float NextRetaliationMoreHeld() const { return NextRetaliationMorePercent; }

	/**
	 * Wrath Incarnate's pulse. The War vow options' third slice, V3a, 2026-11-25: "When a single hit takes more than 10%
	 * of your Maximum HP, you retaliate against every enemy within 4 metres for 200% of your retaliation damage". On
	 * `big_hit_taken` only: the row's value is the share of the retaliation the big hit earns, and its Event Value the
	 * radius in metres. Paid by `UCataclysmRetaliation::PayPulseFor`. In `tools/generate_datatables.py` as
	 * `RETALIATION_PULSE_ACTION`.
	 */
	static const TCHAR* RetaliationPulseAction;

	/**
	 * Thousand Deaths' chain. The War vow options' third slice, second half, V3b, 2026-11-25: "Dual wield only. While in
	 * Frenzy, your attacks chain to one additional nearby enemy for 60% damage. Each kill during Frenzy permanently adds
	 * one additional chain target for the remainder of the Frenzy duration." On `hit_dealt` only: the row's value is the
	 * share of what the hit sent before defences, its Event Value the radius in metres around the enemy struck, and the
	 * number of enemies chained to is one plus `FrenzyKillsHeld`. See `ChainFromStruck`. In `tools/generate_datatables.py`
	 * as `FRENZY_CHAIN_ACTION`.
	 */
	static const TCHAR* FrenzyChainAction;

	/**
	 * Baited's taunt. The War vow options' fourth slice, V4a, 2026-11-25: "When one of your traps arms, every enemy
	 * within 8 metres of it is drawn to it ... for 4 seconds or until the trap goes off". On `trap_armed` only: every
	 * enemy within the row's Event Value in metres of the trap is taunted by the trap for the row's value in seconds,
	 * through `UCataclysmTaunt::ApplyTaunt` with all its refusals. See `TauntEnemiesNearTrap`.
	 */
	static const TCHAR* TauntEnemiesNearTrapAction;

	/**
	 * Counterfire. The War vow options' fourth slice, second half, V4b, 2026-11-25: "Each hit you evade is answered by
	 * one of your traps or gadgets for every 2 you have on the battlefield, nearest the attacker first: a gadget fires
	 * at it, a trap goes off. No more than once a second." On `dodge` only. The row's Event Value is the devices for each
	 * answer (2), its value the share of a gadget's ordinary shot (100), and its Trigger Cooldown the second. See
	 * `QueueCounterfire`.
	 */
	static const TCHAR* CounterfireAction;

	/**
	 * THE COPIES OF "THE LAST TRAP YOU PLACED", one action for three nodes of the Saboteur's since the owner's approval of
	 * 2026-12-21 (lines 1, 6 and 7), the row's value the copy's seconds:
	 * - Saturation, on `dodge`: "Each hit you evade leaves at your feet an armed copy of the last trap you placed, no more
	 *   than once a second", the second its Trigger Cooldown;
	 * - Trail of Wire, on `movement_skill`: "an armed copy of the last trap you placed appears where the movement began";
	 * - Where They Fall, on `kill`, the player's own kills (ruled W1): "An enemy killed within 10 metres of your traps or
	 *   gadgets leaves an armed copy of the last trap you placed", the metres its Event Value.
	 * "The copy reserves 1 Fervour and lasts 4 seconds; with no room, none appears." Until then Trail of Wire placed the
	 * trap again for its whole reserve (V4a, 2026-11-25). See `QueueLastTrapCopy`.
	 */
	static const TCHAR* CopyLastTrapAction;

	/** The Fervour a copy reserves: "The copy reserves 1 Fervour". */
	static constexpr float TrapCopyReserve = 1.0f;

	/**
	 * Crossfire. V5a, 2026-11-25: "Every hit you land is repeated from each of your traps and gadgets within 15 metres
	 * of the enemy, up to 15 of them, at 10% of its damage. A trap that repeats a hit does not go off." On `hit_dealt`
	 * only. The row's value is the share and its Event Value the metres; the most devices is `CrossfireMostDevices`.
	 * See `RepeatFromDevices`.
	 */
	static const TCHAR* CrossfireAction;

	/**
	 * Scrap Mines (V5b1, 2026-11-25): on `gadget_destroyed` and `gadget_expired`, the gone gadget leaves a scrap trap
	 * (`ACataclysmMinion::LeaveScrapTrapOf`). The row's value is the shot's per cent (200, "double damage") and its Event
	 * Value the trigger radius in metres (3).
	 */
	static const TCHAR* ScrapMineAction;

	/**
	 * The Bulwark's Titanfall, 2026-11-25, the sentence R6: "When a single hit takes more than 20% of your Maximum HP,
	 * you cannot be killed for 2 seconds and your next attack deals bonus damage equal to that hit. Can only happen once
	 * every 30 seconds." On `big_hit_taken` only. See `TryTitanfall`.
	 */
	static const TCHAR* TitanfallAction;

	/** Crossfire's "up to 15 of them". */
	static constexpr int32 CrossfireMostDevices = 15;

	/**
	 * Lightning Rod. V5a, 2026-11-25: "A hit that would strike you has a 3% chance for each trap and gadget you have on
	 * the battlefield, up to 30%, to strike the nearest of them within 10 metres of you instead. A trap struck this way
	 * goes off." A flat stat, the chance for each device, with no gameplay attribute. See `DeviceToTakeABlow`.
	 */
	static const TCHAR* BlowToDeviceChancePerDeviceStat;
	static constexpr float BlowToDeviceMostChancePercent = 30.0f;
	static constexpr float BlowToDeviceReachCm = 1000.0f;

	/**
	 * The action that repeats the skill just used, free, with its value as the chance. Mechanism B2, ruled
	 * 2026-10-05. `tools/generate_datatables.py` holds the same name in `REPEAT_SKILL_ACTION`. See
	 * `FCataclysmPoolAction::bRepeatSkill`.
	 */
	static const TCHAR* RepeatSkillAction;

	/**
	 * The action that gains a kept stack on a clock and, on a use of a skill, spends them all to cast that skill
	 * again a drawn number of times, with its value as the share of its damage each extra cast deals, in per cent.
	 * Ruled 2026-10-12 under the owner's delegation, for Shard of Anarchy's ten-piece bonus.
	 * `tools/generate_datatables.py` holds the same name in `KEPT_STACKS_REPEAT_SKILL_ACTION`. See
	 * `FCataclysmPoolAction::KeptStackKey` and `FCataclysmPoolAction::bKeptStacksRepeatSkill`.
	 */
	static const TCHAR* KeptStacksRepeatSkillAction;

	/**
	 * The action that gains a kept stack on its event and, while the stacks are at their cap, makes the wearer's next
	 * ability but the basic attack cost no mana and deal more damage, spending them all; its value is that "more", in
	 * per cent. Ruled 2026-10-17 (O7, O8), for the Null Emperor 6-piece. `tools/generate_datatables.py` holds the same
	 * name in `KEPT_STACKS_FREE_NEXT_ABILITY_ACTION`. See `FCataclysmPoolAction::bKeptStacksFreeNextAbility`.
	 */
	static const TCHAR* KeptStacksFreeNextAbilityAction;

	/**
	 * The action that gains a kept stack on its event and, while the stacks are at their cap, makes the wearer's next
	 * damage over time application spread every damage over time of the wearer's on its target to the enemies near it,
	 * spending them all. Ruled 2026-10-26 for the random buff Plague (issue #2538, batch 4). ONLY THE ROW WRITTEN IN
	 * CODE FOR THAT BUFF NAMES IT, so `tools/generate_datatables.py` holds no twin and refuses it in a sheet. See
	 * `FCataclysmPoolAction::bKeptStacksSpreadDots`.
	 */
	static const TCHAR* KeptStacksSpreadDotsAction;

	/**
	 * The two actions that trigger a different held skill, with the value as the chance: one with a cooldown, free;
	 * and one spell, which pays its cost. Ruled 2026-10-06. `tools/generate_datatables.py` holds the same names in
	 * `TRIGGER_HELD_SKILL_ACTION` and `TRIGGER_HELD_SPELL_ACTION`. See `FCataclysmPoolAction::bTriggerHeldSkill`.
	 */
	static const TCHAR* TriggerHeldSkillAction;
	static const TCHAR* TriggerHeldSpellAction;

	/**
	 * The four actions that roll for the use in hand, with the value as the chance: the use deals no damage, or
	 * deals increased damage; each for every skill the row's tags allow, or for a skill with a cooldown only. Ruled
	 * 2026-10-06. `tools/generate_datatables.py` holds the same names. See
	 * `FCataclysmPoolAction::bUseDealsNoDamage`.
	 */
	static const TCHAR* UseNoDamageAction;
	static const TCHAR* CooldownUseNoDamageAction;
	static const TCHAR* UseIncreasedDamageAction;
	static const TCHAR* CooldownUseIncreasedDamageAction;

	/** The action that rolls for a strike to hit every enemy nearby. Ruled 2026-10-06. See `bUseHitsAllNearby`. */
	static const TCHAR* UseHitsAllNearbyAction;

	/**
	 * The two actions that roll for a use to hit its own user: the whole of its hit, and half of it. The owner's
	 * decision of 2026-10-06 allows it where a row's sentence says so. See `FCataclysmPoolAction::bUseHitsItsUser`.
	 */
	static const TCHAR* UseHitsItsUserAction;
	static const TCHAR* UseBackfiresAction;

	/**
	 * The action that makes an enemy the wearer kills explode for its overkill, with the value as the share in
	 * per cent. Ruled 2026-10-07. `tools/generate_datatables.py` holds the same name as
	 * `OVERKILL_EXPLOSION_ACTION`. See `FCataclysmPoolAction::bExplodeVictimForOverkill`.
	 */
	static const TCHAR* ExplodeVictimForOverkillAction;

	/**
	 * The action that makes an enemy the wearer kills burst for a share of its maximum health: The Ferryman. The Death
	 * trees' slice C4c1 (2026-11-25). `tools/generate_datatables.py` holds the same name as `SLAIN_BURST_ACTION`. See
	 * `FCataclysmPoolAction::bBurstSlainForMaximumHealth`.
	 */
	static const TCHAR* BurstSlainForMaximumHealthAction;

	/**
	 * The same burst, laying a Bleed and a Poison on every enemy it lands on: Relentless. The Shadow tree's slice S6
	 * (2026-12-20). `SLAIN_BURST_LAYING_BLEED_AND_POISON_ACTION` in `tools/generate_datatables.py`. See
	 * `FCataclysmPoolAction::bBurstSlainLayingBleedAndPoison`.
	 */
	static const TCHAR* BurstSlainLayingBleedAndPoisonAction;

	/**
	 * The radius, in metres, a passive node's overkill explosion reaches: Passed On's "within 3 metres of it". The Death
	 * trees' slice C4c1 (2026-11-25). Read only for a row whose trigger key begins `Passive_`; an item's row keeps
	 * `UCataclysmSkillEffects::OverkillExplosionRadiusCm`, and the explosion takes the largest radius any row that asked
	 * gives, as ruled. No attribute and no base.
	 */
	static const TCHAR* OverkillExplosionRadiusMetresStat;

	/**
	 * The action that passes the wearer's Bleed left on an enemy that died to the strongest enemy near it: Blood Debt.
	 * The Death trees' slice C4c2 (2026-11-25). `tools/generate_datatables.py` holds the same name as
	 * `BLEED_LEFT_TO_STRONGEST_ACTION`. See `FCataclysmPoolAction::bPassBleedLeftToStrongest`.
	 */
	static const TCHAR* PassBleedLeftToStrongestAction;

	/**
	 * The action that makes the wearer's next landed hit within its seconds a critical strike: Slip and Brim, and Chain
	 * Execution until the Shadow tree's slice S4, 2026-12-20. The Death trees' slice C4d1 (2026-11-25).
	 * `tools/generate_datatables.py` holds the same name as `NEXT_HIT_CRITICAL_ACTION`.
	 */
	static const TCHAR* CriticalNextHitAction;

	/**
	 * The action that takes seconds off the movement skill's running cooldown: the Shadow's Find the Rhythm, and
	 * Sidestep until the Shadow tree's slice S3 (2026-12-20) removed it. The Death trees' slice C6a (2026-11-25).
	 * `tools/generate_datatables.py` holds the same name in `COOLDOWN_REDUCE_ACTIONS`.
	 */
	static const TCHAR* CooldownReduceMovementAction;

	/**
	 * The action that starts the wearer's energy shield recharge at once: the Shadow's Quick Ward, the Shadow tree's
	 * slice S3 (2026-12-20). `tools/generate_datatables.py` holds the same name as `SHIELD_RECHARGE_STARTS_ACTION`. See
	 * `FCataclysmPoolAction::bStartShieldRecharge`.
	 */
	static const TCHAR* ShieldRechargeStartsAction;

	/**
	 * The action that makes the critical strike charge an evasion grants hold two, on a roll of its Chance Percent:
	 * the Shadow's Twice Answered. The Death trees' slice C6b4 (2026-11-25). `tools/generate_datatables.py` holds the
	 * same name as `NEXT_HIT_CRITICAL_TWICE_ACTION`. NOT NAMED WITH "Next" FIRST, because
	 * `tools/tests/test_charge_and_placed_action_names_match_the_engine.py` reads such names as next-use actions.
	 */
	static const TCHAR* CriticalTwiceOnEvasionAction;

	/**
	 * The two kill actions of the Shadow's 50 and 200 vows, the Death trees' slice C6e (2026-11-25): Blade Echo's hit on
	 * the strongest enemy near, and Thousand Cuts' move beside it and hit. The same names as
	 * `STRIKE_STRONGEST_NEAR_ACTION` and `DASH_TO_STRONGEST_AND_STRIKE_ACTION` in `tools/generate_datatables.py`.
	 */
	static const TCHAR* StrikeStrongestNearAction;
	/** `strike_nearest_near`. The War trees' engine slice E2 (2026-11-27). */
	static const TCHAR* StrikeNearestNearAction;
	/**
	 * The Lunge enchantment's since the Shadow tree's slice S5 (2026-12-20), which gave Thousand Cuts its own. Where each
	 * may take the wearer: `MoveBesideTheStrongestNear`.
	 */
	static const TCHAR* DashToStrongestAndStrikeAction;
	/**
	 * Thousand Cuts' since the Shadow tree's slice S5 (2026-12-20): a move beside the strongest enemy it can see within
	 * 10 metres on every kill, and a hit only if this character's own mark is on it. `DASH_TO_STRONGEST_STRIKE_IF_MARKED_ACTION`
	 * in `tools/generate_datatables.py`.
	 */
	static const TCHAR* DashToStrongestStrikeIfMarkedAction;

	/**
	 * Cut and Run's, the owner's Berserker tree edit of 2026-12-21: a move beside the living enemy it can see nearest to the one
	 * slain, within the row's value in metres of it, and no hit. `MOVE_TO_NEAREST_OF_THE_SLAIN_ACTION` in
	 * `tools/generate_datatables.py`. See `FCataclysmPoolAction::bMoveToNearestOfTheSlain`.
	 */
	static const TCHAR* MoveToNearestOfTheSlainAction;

	/**
	 * Thick Skin's, the same edit: a critical strike adds to the wearer's barrier. `CRITICAL_STRIKE_BARRIER_ACTION` in
	 * `tools/generate_datatables.py`. See `FCataclysmPoolAction::bCriticalStrikeBarrier`.
	 */
	static const TCHAR* CriticalStrikeBarrierAction;

	/** "The strongest enemy within 10 metres": Blade Echo's and Thousand Cuts' reach. */
	static constexpr float StrongestNearReachCm = 1000.0f;

	/** Blade Echo's "100% chance to bleed" on an enemy this character has marked (the Shadow tree's slice S5). */
	static constexpr float BladeEchoBleedChancePercent = 100.0f;

	/**
	 * The move of Thousand Cuts and of the Lunge enchantment (`dash_to_strongest_and_strike`): `Self`, this character's
	 * body, is put beside the strongest enemy within `StrongestNearReachCm` that a move it did not choose may go to: one
	 * it can see, with room beside it, where it would neither fall into a chasm nor leave a 1 On 1 arena it is inside
	 * (`UCataclysmMovement::PlaceBesideInSight`, Cut and Run's checks). One that fails is passed over for the next
	 * strongest; `Slain` and the dead are never chosen. Answers that enemy, which is the one the row then strikes, or
	 * null when none passes, and then nothing has moved. Ruled by the coordinating session on 2026-12-21.
	 *
	 * `bOwnMarkFirst` TRIES THE ENEMIES THIS CHARACTER HAS MARKED BEFORE THE REST. Only the Lunge enchantment asks for it:
	 * its sentence still says "(the enemy Deathmark marked, if you have Deathmark)", and Blade Echo's and Thousand Cuts'
	 * no longer do since the Shadow tree's slice S5 (2026-12-20).
	 */
	AActor* MoveBesideTheStrongestNear(AActor* Self, const AActor* Slain, bool bOwnMarkFirst);

	/**
	 * The action that deals a direct hit to the other character of its event, with the value as a percentage of
	 * the wearer's attack damage. Ruled 2026-10-07. `tools/generate_datatables.py` holds the same name as
	 * `STRIKE_TARGET_ACTION`. See `FCataclysmPoolAction::bStrikeTarget`.
	 */
	static const TCHAR* StrikeTargetAction;

	/**
	 * The action that executes the enemy a hit leaves below a share of its maximum health, with the value as the
	 * chance and the row's Condition Value as the share. Ruled 2026-10-12. `tools/generate_datatables.py` holds the
	 * same name as `EXECUTE_TARGET_ACTION`. See `FCataclysmPoolAction::bExecuteTarget`.
	 */
	static const TCHAR* ExecuteTargetAction;

	/**
	 * The action that grants its wearer a temporary absorb, with the value as a percentage of the wearer's maximum
	 * health. The project owner, 2026-10-07: it is separate from the energy shield. `tools/generate_datatables.py`
	 * holds the same name as `TEMPORARY_ABSORB_ACTION`. See `FCataclysmPoolAction::bTemporaryAbsorb`.
	 */
	static const TCHAR* TemporaryAbsorbAction;

	/** The share a backfire deals its user, in per cent: "dealing half damage to you". */
	static constexpr float BackfireSharePercent = 50.0f;

	/**
	 * How far "nearby" reaches for those two actions, five metres. A judgement
	 * of 2026-09-11 under the owner's delegation, recorded in
	 * `docs/DECISIONS.md`: "nearby" or "close range" with no number is 5 m. Ruled
	 * again for these two on 2026-10-01: one radius, shared by both kinds.
	 */
	static constexpr float NearbyActionRadiusCm = 500.0f;

	/** How wide the burst is drawn when an enemy pays all its damage over time at once, in cm: about its body. */
	static constexpr float PaidAtOnceSeenCm = 150.0f;

	/**
	 * Raise `energy_shield_broken`: a blow has just taken the energy shield from
	 * something to nothing. Issue #1833 group D part 3. Called from the damage
	 * branch of `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` and
	 * nowhere else, so only a blow breaks a shield; a drain or a reservation
	 * that empties it does not.
	 */
	void NoteEnergyShieldBroken();

	/**
	 * Raise `energy_shield_recharged`: regeneration has just taken the energy
	 * shield from below its maximum to its maximum. Issue #1833 group E part 2:
	 * "When your energy shield fully recharges, release a nova". Called from
	 * `UCataclysmRegeneration::ApplyStep` and nowhere else, so leech, a potion
	 * or a heal that fills the shield is no recharge.
	 */
	void NoteEnergyShieldRecharged();

	/**
	 * Raise `player_death`. Issue #1833 group D part 3. Called once per death
	 * from `ACataclysmPlayerCharacter::HandleDeath`, after the death is marked
	 * and before the respawn clears what death ends.
	 */
	void NotePlayerDeath();

	/**
	 * Raise `gadget_destroyed` on this, the summoner's, component, naming the
	 * gadget and carrying its type tags. Issue #1833 group D part 5, ruled
	 * 2026-10-01: "destroyed" means killed. Called from
	 * `ACataclysmMinion::HandleDeath` for a minion that `IsDeployable`, traps
	 * included; a gadget whose lifespan runs out, or one destroyed without being
	 * killed, never reaches that function and raises nothing.
	 */
	void NoteGadgetDestroyed(const AActor* Gadget, const FGameplayTagContainer& GadgetTags);

	/**
	 * One of this, the summoner's, gadgets took a landed blow. The Saboteur's device conditions, 2026-11-25: stamps the
	 * clock `seconds_after_gadget_struck` reads, for Overcautious, "+4% evasion chance per point while any of your
	 * gadgets are under attack" (2 seconds, the coordinating session's ruling). Called by the gadget's own
	 * `NoteHitTaken` for a landed blow that is not a tick.
	 */
	void NoteGadgetStruck();

	/** Seconds since one of this character's gadgets took a landed blow, or -1 if none has. */
	float SecondsSinceGadgetStruck() const;

	/**
	 * Lay a Deathmark on this character, or refresh the one it carries, for `Seconds`, adding `Percent` to the damage it
	 * takes from every source (`UCataclysmDamageCalculation::Resolve`, beside an ailment's damage-taken rider). One mark
	 * at a time: a new one replaces the old. A percent of nought is a mark that adds nothing, which Deathmark lays when
	 * its cost could not be paid. The Berserker's Deathmark, 2026-11-25.
	 */
	void MarkWithDeathmark(float Percent, float Seconds);

	/** Whether a Deathmark lasts on this character now. */
	bool IsDeathmarked() const;

	/** What the Deathmark this character carries adds to the damage it takes, in per cent, or nought with none. */
	float DeathmarkPercentNow() const;

	/** `DeathmarkPercentNow` of `Carrier`'s component, or nought for any other component. For the damage step. */
	static float DeathmarkPercentOn(const UAbilitySystemComponent* Carrier);

	/**
	 * The increased damage the `enemy_damage_taken` stacks placed on `Carrier` add now, in per cent, summed; nought for
	 * none or a carrier that is not a Cataclysm ability system. Read at the damage taken step beside the Deathmark: from
	 * every attacker, as issue #964's "from all sources" says. The War trees' engine slice E2 (2026-11-27).
	 */
	static float PlacedDamageTakenPercentOn(const UAbilitySystemComponent* Carrier);

	/**
	 * The damage reduction the `enemy_damage_reduction_removed` stacks placed on `Carrier` take away now, in points,
	 * summed; nought for none. Taken from its damage reduction before the cap (Rend). The War trees' engine slice E2.
	 */
	static float PlacedDamageReductionRemovedOn(const UAbilitySystemComponent* Carrier);

	/**
	 * Hold Blood Price's damage for `Seconds`: the first melee blow of this character's own that lands in that time adds
	 * it before the increases (`UCataclysmSkillEffects::ApplyHit`) and spends it. A later emptying replaces it. The
	 * Berserker's Blood Price, 2026-11-25.
	 */
	void HoldBloodPrice(float Damage, float Seconds);

	/** The Blood Price damage held now, or nought once spent or past its seconds. */
	float BloodPriceHeldNow() const;

	/** The seconds the held Blood Price damage has left, or nought with none. For the effects line. */
	float BloodPriceSecondsLeft() const;

	/** Spend the held Blood Price damage: a melee blow carrying it landed. */
	void SpendBloodPrice();

	/**
	 * Raise `resource_consumed` `Times` times. Issue #1833 group D part 5, ruled
	 * 2026-10-01: a class-resource cost paid, once per payment, or a next-use
	 * charge spent, once per charge. MANA IS NOT A RESOURCE HERE, and the Fervour
	 * mechanics' own spends, `RemoveForHealing` among them, never call this: the
	 * row that heals on this event removes a Masochist's Fervour through `TopUp`,
	 * and if that removal raised it the heal would raise it again.
	 */
	void NoteResourceConsumed(float Amount, const FGameplayTagContainer* Tags = nullptr,
							  int32 Times = 1);

	/**
	 * Note this character's health now, and raise `health_falls_below` when it
	 * has dropped, carrying the share of maximum health it held before, in
	 * percent. A row on that event fires only when that share was at or above
	 * its `EventValue` and the share now is below it. Issue #1833 group D part 2.
	 * `UCataclysmVitalAttributeSet::NotifyHealthChanged` calls it on every
	 * health write, the way it calls the two hard-coded crossers.
	 */
	void NoteHealthForCrossing();

	/**
	 * Whether a blow that would empty health is cut to leave one point instead,
	 * because a row on `health_falls_below` would heal this character as health
	 * crosses its threshold. Ruled 2026-09-30 for Archon's Aegis, "When your
	 * health falls below 10%, you are instantly healed to 100%": 0 is below 10%.
	 *
	 * TWO LABELLED JUDGEMENTS. Only a row that HEALS saves a blow, so the Demon
	 * King's Regalia, which grants damage and immunity below 25%, does not cheat
	 * death. And only a blow that CROSSES the threshold from at or above it is
	 * saved: a wearer already below it has nothing left to fall below. The row
	 * must also be off its trigger cooldown.
	 *
	 * @param HealthPercentBefore the share of maximum health held before the blow
	 */
	bool SavesLethalBlowByCrossing(float HealthPercentBefore) const;

	/**
	 * Take a reduction action's seconds off every running cooldown it names.
	 * Issue #1833, the cooldown reduction action.
	 *
	 * BY MOVING EACH COOLDOWN'S START EARLIER, which shortens what is left by
	 * exactly that much (`ModifyActiveEffectStartTime`). A cooldown with no
	 * more than that left is removed: an overflow ends it and nothing carries
	 * over, ruled 2026-09-25. A slot not cooling down is untouched.
	 *
	 * @param EventTags the event's tags, which name the slot of the skill that
	 *        raised it; read only by a reduction of every other skill's cooldown
	 * @return how many cooldowns were shortened or ended
	 */
	int32 ReduceCooldowns(const FCataclysmPoolAction& Action,
						  const FGameplayTagContainer* EventTags = nullptr);

	/**
	 * How many times an action row acts for one event: the whole units of the
	 * event's amount for `ForEachOfEventAmount`, its whole tens for
	 * `ForEachTenOfEventAmount`, and once for every other base. The Death trees'
	 * slice C3b. `ActOnEvent` multiplies the row's value by it.
	 *
	 * ROUNDED DOWN, with a ten-thousandth's allowance so a figure the arithmetic
	 * left at 2.9999998 is the three it was meant to be: 19 is one ten, 3.75 is
	 * three, 9 is no ten and the row does nothing.
	 */
	static float TimesSizedByEventAmount(ECataclysmPoolActionBase Base, float EventAmount);

	/**
	 * The slot of the skill an event names, read off its `Slot.*` tag, or None
	 * when it names none. What a reset of every other cooldown and a reduction
	 * of every other cooldown leave out.
	 */
	static ECataclysmAbilitySlot SlotOfTheEventsSkill(const FGameplayTagContainer* EventTags);

	/**
	 * Spend every held next-spell cooldown charge and answer the seconds they
	 * take off, for `UCataclysmGameplayAbility::ApplyCooldown` on a spell.
	 * Issue #1833, the cooldown reduction action.
	 */
	float SpendNextSpellCooldownSeconds();

	/** What the held next-spell cooldown charges are worth, in seconds, for the line above the skill bar. */
	float NextSpellCooldownSecondsHeld() const;

	/**
	 * The stat that adds uses to a skill with a cooldown. Issue #1833, skill
	 * charges: "Ultimate has 1-3 additional charges" and five more. Flat, and
	 * scoped by the skill's own tags, so a row naming `Slot.Heavy` adds uses to
	 * the heavy attack alone. It has no gameplay attribute: this class reads it.
	 */
	static const TCHAR* SkillChargesBonusStat;

	/**
	 * The most uses a skill with these tags holds: one, plus the stat above
	 * rounded to a whole use, and never fewer than one.
	 */
	int32 SkillChargesMaximum(const FGameplayTagContainer& SkillTags) const;

	/**
	 * The uses a slot's skill holds now, out of `SkillChargesMaximum`. What
	 * `UCataclysmGameplayAbility::CheckCooldown` refuses on, at nought.
	 *
	 * A MAXIMUM THAT FELL CLAMPS WHAT IS HELD: a row whose condition lapsed
	 * takes its uses with it. A running cooldown with no charge recorded, which
	 * something other than a cast applied, counts as one use spent.
	 */
	int32 SkillChargesHeld(ECataclysmAbilitySlot Slot,
						   const FGameplayTagContainer& SkillTags) const;

	/**
	 * Spend one use of a slot's skill, and start its recharge of `Seconds` if
	 * none is running. Called by `UCataclysmGameplayAbility::ApplyCooldown`.
	 *
	 * CHARGES RECOVER ONE AT A TIME, ruled 2026-09-25 under the owner's
	 * delegation: each recharge that ends returns one use and, while any are
	 * still spent, starts the next at the length the last use worked out. So
	 * anything that shortens or ends the running cooldown -- a reduction, a
	 * refund -- acts on the charge recharging now.
	 */
	/**
	 * The least time between two uses of a skill holding more than one charge, held key or fresh press. The owner,
	 * 2026-12-12: "there should be some kind of internal delay between presses for things with multiple charges".
	 */
	static const float SkillChargeUseDelaySeconds;

	/**
	 * Record that a use of a slot's skill was made that the next must wait `SkillChargeUseDelaySeconds` after: a use of
	 * a skill holding more than one charge, or a use borrowed on Fervour. Called by
	 * `UCataclysmGameplayAbility::ApplyCooldown`.
	 */
	void NoteSkillChargeUsed(ECataclysmAbilitySlot Slot);

	/**
	 * The seconds left before the slot's skill may be used again after its last use noted by `NoteSkillChargeUsed`, or
	 * nought. Read by `ProcessAbilityInput`, which refuses a key's press while it is above nought, and by the
	 * "PRESS REFUSED" line. By the world's clock. A use no key made is not held to it.
	 */
	float SkillChargeDelaySecondsLeft(ECataclysmAbilitySlot Slot) const;

	void SpendSkillCharge(ECataclysmAbilitySlot Slot,
						  const FGameplayTagContainer& SkillTags, float Seconds);

	/**
	 * Return every spent use of the slots whose cooldown tags are named, so
	 * that removing their cooldown effects next starts no further recharge. A
	 * reset and a death refill; a reduction and a refund return one use.
	 */
	void RefillSkillCharges(const FGameplayTagContainer& CooldownTags);

	/**
	 * Forget the cooldown kept for every skill a choice took off the keys (`CooldownsOffTheKeys`), so a reset or a
	 * death that ends every running cooldown ends theirs too. Issue #2528. NOT CALLED FROM `RefillSkillCharges`, which
	 * `CarryCooldownsToNewKeys` calls just after it writes a record.
	 */
	void ForgetCooldownsOffTheKeys();

	/**
	 * Take `Seconds` off the cooldown kept for every skill off the keys, as a reduction of every cooldown takes them
	 * off the running ones. Issue #2528.
	 */
	void ShortenCooldownsOffTheKeys(float Seconds);

	/**
	 * The cooldown tags of the skills MADE for `Designed`, whichever keys they sit on. Issue #837 layer 3.
	 *
	 * A COOLDOWN IS KEPT BY THE KEY A SKILL SITS ON, its length by the slot it was made for: the owner, 2026-10-25,
	 * "Each skill its own cooldown", and a key holds one skill. So a row that names a slot's cooldown -- "reset your
	 * heavy attack's cooldown", Follow Through's Movement refund -- reaches that slot's skills through this, as every
	 * other rule follows the designed slot (O1). Each granted ability made for `Designed` gives its key's tag; and the
	 * slot's own tag is added unless an ability made for another slot sits on that key, so a character nothing moved,
	 * or a cooldown applied with no ability behind it, reads exactly `CooldownTag(Designed)` as before.
	 */
	FGameplayTagContainer CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot Designed) const;

	/**
	 * Take `SharePercent` of what is left off the running cooldown of every skill but the one these tags are of: Quick in the
	 * Press, the Singularity's tree (2026-12-22). NOTHING FOR THE BASIC ATTACK, nor for tags that name no skill's slot.
	 */
	void ShortenOtherSkillsCooldowns(const FGameplayTagContainer& SkillTags, float SharePercent);

	/**
	 * A skill that moved to another key takes its running cooldown and its spent charges with it. Issue #837 layer 4,
	 * ruled Q3a 2026-10-25: "carry the running cooldown and charges with the skill", because the owner ruled "Each
	 * skill its own cooldown". Called by `ACataclysmPlayerCharacter::RefillAbilitySlots`, the refill a choice makes.
	 *
	 * `KeysBefore` and `KeysAfter` give the row on each key before and after the refill. EVERY KEY WHOSE ROW CHANGED
	 * ENDS WHAT RAN UNDER ITS TAG; then the key a skill landed on starts the time that was left on the key it came
	 * from. A key left empty takes nothing. A skill a choice takes OFF the keys keeps the time it had left, and a skill
	 * that returns from off the keys waits whatever of it remains (issue #2524, `CooldownsOffTheKeys`).
	 */
	void CarryCooldownsToNewKeys(const TMap<ECataclysmAbilitySlot, FName>& KeysBefore,
								 const TMap<ECataclysmAbilitySlot, FName>& KeysAfter);

	/**
	 * The event a row grants on when it grants on a clock. Issue #1833, timed
	 * grants. `TIMED_EVENT` in `tools/generate_datatables.py`. Never raised
	 * through `ActOnEvent`: `StepTimedGrants` fires each such action itself.
	 */
	static const TCHAR* TimedEvent;

	/**
	 * Grant every action on `TimedEvent` that is due. Issue #1833, timed
	 * grants. Called from `ACataclysmCharacterBase::RegenerationStep`.
	 *
	 * ONLY WHILE IN COMBAT, ruled 2026-09-24: an action with a period of N is
	 * granted once for every whole N seconds of the current combat, N seconds
	 * in first. Out of combat, or in a new combat, the count starts again. It
	 * counts periods of the combat rather than steps, so it does not depend on
	 * how often the step runs.
	 *
	 * A PERIOD THAT ENDS WHILE THE ROW'S CONDITION REFUSES IS NOT OWED LATER.
	 * Ruled 2026-10-07 with the first timed row to carry a condition, "After 10
	 * seconds in combat you begin losing 2%-4% of your maximum HP per second":
	 * the ten periods of its first ten seconds are passed over, not paid
	 * together in the eleventh.
	 */
	void StepTimedGrants();

	/**
	 * Grant one charge of a row's next-use bonus, up to its cap. Issue #1833,
	 * phase 2. A cap of one is "your next skill deals ...": a second trigger
	 * while one is unspent changes nothing. No duration, ruled 2026-09-24: an
	 * unspent charge waits until a use spends it, and death clears it.
	 *
	 * @param bAttack  true for "your next attack", which a spell does not spend
	 * @param Percent  what one charge is worth, as increased damage
	 */
	void GrantNextUseCharge(FName Key, bool bAttack, float Percent, int32 Cap,
							bool bEffectiveness = false,
							bool bSpellCooldown = false);

	/**
	 * Spend every charge this use takes, and answer what they were worth in
	 * total, as increased damage. Issue #1833, phase 2.
	 *
	 * EVERY "NEXT SKILL" CHARGE, AND EVERY "NEXT ATTACK" CHARGE UNLESS THE USE IS
	 * A SPELL. Ruled 2026-09-24: attack against spell is the genre's split.
	 * Called by `UCataclysmSkillTemplate::SpendHeldNextUseCharges` for a use that
	 * delivers damage itself, and by nothing else.
	 */
	//
	// @param OutMoreMultiplier  if given, what the effectiveness charges spent
	//                           multiply the use's damage by; 1 for none.
	float SpendNextUseCharges(bool bUseIsSpell, float* OutMoreMultiplier = nullptr);

	/**
	 * Nothing Wasted, the Ravager's `Ravager_capstone_50` option 2. Issue #1515:
	 * "Damage your Armor and Damage Reduction remove is added to your next melee
	 * attack, up to 100% of that attack's damage." The row will carry the 100
	 * on this stat; above zero means the option is held.
	 */
	static const TCHAR* MitigatedAddedCapStat;

	/**
	 * Add what armour and damage reduction removed from a blow on THIS
	 * character to its store, if it holds Nothing Wasted. Ticks count (ruled
	 * 2026-09-24). No time limit and no ceiling on the store: the spend's cap
	 * is the only bound. Death clears it.
	 */
	void NoteMitigatedDamage(float Removed);

	/**
	 * Spend the store on a melee blow about to be sent for `HitDamage`, and
	 * answer what is added to it: the store, up to the stat's share of
	 * `HitDamage`. The store is emptied either way, so anything above the cap is
	 * lost and the next target of the same use gets nothing (ruled 2026-09-24).
	 *
	 * SPENT WHEN SENT, before the target's evasion is known, so an evaded first
	 * blow uses it up, as a next-use charge is spent per use. Ruled 2026-09-24.
	 */
	float SpendStoredMitigatedDamage(float HitDamage);

	/** What Nothing Wasted holds now, for the line above the skill bar. */
	float StoredMitigatedDamageNow() const { return StoredMitigatedDamage; }

	/**
	 * Record what armour and damage reduction removed from a HIT on THIS character, for Flesh Oath (the owner's Bulwark
	 * tree edit, 2026-12-21), if it holds `UCataclysmRegeneration::RegenerationOfMitigatedFromHitsStat`. Called for a
	 * hit and never a tick: the sentence says "from hits". Entries older than
	 * `UCataclysmRegeneration::MitigatedFromHitsWindowSeconds` are dropped. Death clears it.
	 */
	void NoteMitigatedFromHit(float Removed);

	/** What armour and damage reduction removed from hits in the last `MitigatedFromHitsWindowSeconds`. */
	float MitigatedFromHitsInWindow() const;

	/**
	 * Add what a block removed from a blow on THIS character to Spiteful Guard's store, if it holds
	 * `UCataclysmRetaliation::BlockedDamageAddedStat`. The War vow options' second slice, V2b, 2026-11-25. Called by
	 * `NoteBlocked`. No ceiling and no time limit, as the sentence states none; death clears it.
	 */
	void NoteBlockedDamageForRetaliation(float DamageBlocked);

	/** Answer the whole of Spiteful Guard's store and empty it. `UCataclysmRetaliation::Pay` spends it. */
	float SpendStoredBlockedDamage();

	/** What Spiteful Guard holds now. */
	float StoredBlockedDamageNow() const { return StoredBlockedDamage; }

	/**
	 * Two more stores of the same shape as Nothing Wasted's, each under its own
	 * cap stat with no attribute. Ruled 2026-10-07 under the owner's delegation.
	 *
	 * "Damage absorbed by your energy shield is converted to bonus damage on
	 * your next attack" is the first, and "Absorbed spell damage is converted to
	 * bonus damage on your next attack" the second. A row states the stat flat
	 * 100; above nought means the row is worn, and the value is the most the
	 * store may add as a share of the hit it is added to.
	 *
	 * SEPARATE FROM EACH OTHER AND FROM NOTHING WASTED'S. The shield was left
	 * out of that store on 2026-09-24 and still is: it fills this one instead.
	 */
	static const TCHAR* ShieldAbsorbedAddedCapStat;
	static const TCHAR* SpellAbsorbedAddedCapStat;

	/**
	 * Add what the energy shield absorbed from a blow on THIS character to its
	 * store, if it wears the first row. Every blow the shield absorbs from,
	 * ticks included. No time limit and no ceiling on the store: the spend's
	 * cap is the only bound. Death clears it.
	 */
	void NoteShieldAbsorbedDamage(float Absorbed);

	/**
	 * Add what an absorbed spell would have dealt to THIS character, after its
	 * own defences, to its store, if it wears the second row. Called only for
	 * a spell `spell_absorb_chance` turned aside; not for immunity and not for
	 * a reflected hit.
	 */
	void NoteSpellAbsorbedDamage(float WouldHaveDealt);

	/**
	 * Spend both stores on a blow about to be sent for `HitDamage`, and answer
	 * what is added to it: each store, up to its own stat's share of
	 * `HitDamage`. Each cap is measured against `HitDamage` itself, never
	 * against a figure another store has already been added to. A store whose
	 * row is worn is emptied either way, so anything above its cap is lost and
	 * the next target of the same use gets nothing.
	 *
	 * THE CALLER DECIDES WHICH BLOW: any hit that is not a spell and not a
	 * tick, the basic attack included. SPENT WHEN SENT, as Nothing Wasted's is.
	 *
	 * `StruckByIt` is whom the blow is sent to, when there is one: Braced Guard's store is seen being spent on it.
	 */
	float SpendStoredAbsorbedDamage(float HitDamage, const AActor* StruckByIt = nullptr);

	/** What each store holds now, for the line above the skill bar. */
	float StoredShieldAbsorbedDamageNow() const { return StoredShieldAbsorbedDamage; }
	float StoredSpellAbsorbedDamageNow() const { return StoredSpellAbsorbedDamage; }

	/**
	 * Give this character a TEMPORARY ABSORB of `Amount`: damage it takes before the mana, the energy shield and
	 * health. The project owner, 2026-10-07: it is separate from the energy shield and is not the energy shield.
	 *
	 * A GRANT REFRESHES AND NEVER ADDS, ruled 2026-10-07: holding less than `Amount`, the character then holds
	 * `Amount`. HOLDING AS MUCH OR MORE, NOTHING CHANGES, a judgement by the writing session: a grant never lowers
	 * what is held.
	 *
	 * NO DURATION, ruled the same day. It lasts until damage removes it. `ClearWhatDeathEnds` empties it at the
	 * respawn. Nothing regenerates it, nothing leeches into it, and it has no maximum of its own.
	 *
	 * A PLAIN NUMBER HERE AND NOT AN ATTRIBUTE, as the two stores of absorbed damage above are. It is not replicated.
	 */
	void GrantTemporaryAbsorb(float Amount);

	/**
	 * Add `Amount` to the temporary absorb, to no more than `Cap` in all, and never lowering what is held. Called by
	 * `NoteOverheal` below, and by nothing else outside a test.
	 */
	void AddTemporaryAbsorbUpTo(float Amount, float Cap);

	/**
	 * `overheal_absorb_percent_of_maximum_health`: the MOST the temporary absorb can hold from overheal, as a
	 * percentage of maximum health. Ruled 2026-10-07 for "Overheal converts to a temporary shield absorbing up to
	 * 10%-20% of your max HP", which is a `flat` line of 10 to 20 on it.
	 *
	 * NO GAMEPLAY ATTRIBUTE AND NO BASE. `NoteOverheal` asks it with no tags, at each heal of health that did not
	 * all fit. At nought, which is every character with no such row, nothing happens.
	 */
	static const TCHAR* OverhealAbsorbCapStat;

	/** `OverhealAbsorbCapStat` as this character holds it now, or nought without a row. */
	float OverhealAbsorbCapPercent() const;

	/**
	 * A heal of this character's HEALTH offered `Overheal` points more than fitted. Adds them to the temporary
	 * absorb through `AddTemporaryAbsorbUpTo`, to no more than `OverhealAbsorbCapStat` per cent of maximum health.
	 * What that leaves over fills the barrier while `HealingOverflowBarrierCapStat` is held (Glutton, 2026-12-21).
	 *
	 * CALLED FROM ONE PLACE: `UCataclysmRegeneration::TopUp`, for the health pool only, with what was offered after
	 * everything that changes a heal's size, less what fitted under the heal's ceiling. So every heal that goes
	 * through the top-up counts: regeneration, leech, a potion and a row's restore alike. Ruled 2026-10-07. A heal
	 * that does not go through the top-up does not reach here, and a respawn's refill is one of those.
	 *
	 * ONE AMOUNT WITH THE CLOCK'S GRANT, ruled the same day. Each source raises the absorb to its own cap and never
	 * lowers it, so a character already holding this cap or more, from either source, gains nothing here.
	 *
	 * NO DURATION, ruled the same day. What is added lasts until damage removes it or a respawn clears it. What goes
	 * into the barrier is kept as `DecayLeechAbsorb` says.
	 *
	 * @return how much of `Overheal` was added, so that a leech payment is not counted a second time
	 */
	float NoteOverheal(float Overheal);

	/** Take `Taken` from the temporary absorb, to no less than nothing. Called where a resolved blow is written. */
	void SpendTemporaryAbsorb(float Taken);

	/** What the temporary absorb holds now. */
	float TemporaryAbsorbHeld() const { return TemporaryAbsorb; }

	/**
	 * Open Wounds, "Life leech can overheal you up to 30% above your Maximum HP": what a leech payment offers beyond what
	 * fits is held in the temporary absorb, which damage already removes first, up to this stat's per cent of maximum
	 * health. Built for Eternal Hunger (V3a, 2026-11-25), which the owner's Berserker tree edit of 2026-12-21 gave
	 * another sentence. LEECH ONLY: regeneration and every other heal do not overflow into it.
	 *
	 * A FLAT STAT WITH NO GAMEPLAY ATTRIBUTE AND NO BASE, asked with no tags. Nought, which is every character without
	 * the node, adds nothing.
	 */
	static const TCHAR* LeechOverhealAbsorbCapStat;

	/**
	 * The per cent of maximum health a second the barrier loses while its wearer is not leeching: Open Wounds' 1. V3a,
	 * 2026-11-25, "a judgement, play-test". A flat stat with no gameplay attribute, asked with no tags.
	 */
	static const TCHAR* LeechOverhealAbsorbDecayStat;

	/**
	 * Glutton, the Masochist's Third Vow (the owner's Masochist tree edit of 2026-12-21): "Healing you have no room for,
	 * except health regeneration, fills a barrier of up to 1% of your maximum health for every 5 Fervour you hold; the
	 * limit falls with your Fervour. It takes damage before your health and is lost 4 seconds after such healing stops."
	 * THE LIMIT, in per cent of maximum health: a flat 1 scaled by the Fervour held. Above nought means it is held and
	 * some Fervour with it. No gameplay attribute and no base, asked with no tags.
	 */
	static const TCHAR* HealingOverflowBarrierCapStat;

	/** How long healing without room keeps the barrier: Glutton's "4 seconds after such healing stops". */
	static constexpr float HealingBarrierKeptSeconds = 4.0f;

	/**
	 * The LARGEST of one stat's rows, each judged alone with this character's state, rather than their sum; nought with
	 * none. The War trees' engine slice E3 (2026-11-27), for the two overleech stats: R14 says two rows allow the larger
	 * and never the sum. (It was ruled for Open Wounds beside Eternal Hunger, whose rows went on 2026-12-21.)
	 */
	float LargestOfItsRows(FName Stat) const;

	/**
	 * The same, each row judged with `SkillTags`, so a row scoped to one skill reaches it: the split of a buried weapon
	 * (`UCataclysmBuriedWeapon::SplitHostsStat` and its siblings, ruled 2026-12-10), read where the skill throws it.
	 */
	float LargestOfItsRows(FName Stat, const FGameplayTagContainer& SkillTags) const;

	/**
	 * A leech payment healed this character's health and offered `Overheal` points more than fitted under the heal's
	 * ceiling and `NoteOverheal` added (nought when none is left). Notes the payment's time, which `IsLeechingLife`
	 * reads, and, for a character
	 * holding `LeechOverhealAbsorbCapStat` (Open Wounds), adds the overheal to the barrier, to no more than
	 * `BarrierCapPercent` of maximum health. Called from `UCataclysmRegeneration::TopUp` for a heal of health carrying the
	 * leech tag, and from nowhere else outside a test.
	 */
	void NoteLeechHealed(float Overheal);

	/**
	 * What time does to the barrier, for `Seconds`. Called at each regeneration step. ONLY THE BARRIER: a shield another
	 * source granted is not drained (ruled 2026-11-25).
	 *
	 * ONE BARRIER WITH THREE SOURCES: Thick Skin's critical strikes and Open Wounds' overleech (the owner's answer of
	 * 2026-12-21, Berserker tree edit), and Glutton's healing without room (the Masochist tree edit of the same day). They
	 * fill one store, and it is kept while any source keeps it.
	 * - What stands above its limit is lost first, at once: a source was taken off, or Glutton's Fervour fell.
	 * - Within the Thick Skin row's seconds of its last critical strike, nothing is lost. Nor within
	 *   `HealingBarrierKeptSeconds` of the last healing without room, for Glutton.
	 * - After that, with no row letting leech fill it, all of it is lost at once: "The barrier is lost 4 seconds after
	 *   your last critical strike."
	 * - After that, with Open Wounds, it loses `LeechOverhealAbsorbDecayStat` per cent of maximum health a second while
	 *   this character is not leeching life (`IsLeechingLife`), ruled 2026-11-25.
	 */
	void DecayLeechAbsorb(float Seconds);

	/** The barrier's part of the temporary absorb now. Never more than the whole absorb. */
	float LeechAbsorbHeld() const { return LeechAbsorb; }

	/**
	 * A critical strike of this character's landed while it holds Thick Skin's row, `Row`: adds the row's per cent of
	 * maximum health to the barrier, up to `BarrierCapPercent`, and stamps the time, which `DecayLeechAbsorb` reads. The
	 * time is stamped at the cap too, since the barrier is kept by striking and not by filling it. The owner's Berserker
	 * tree edit, 2026-12-21. Called by `ApplyPoolAction`.
	 */
	void AddCriticalStrikeBarrier(const FCataclysmPoolAction& Row);

	/**
	 * The most the barrier may hold, in per cent of maximum health: THE LARGEST of its sources' caps, never their sum
	 * (the owner's answer of 2026-12-21). Open Wounds' is the largest `LeechOverhealAbsorbCapStat` row; Thick Skin's is
	 * its row's Event Value; Glutton's is `HealingOverflowBarrierCapStat`. AND THE OVERHEAL ENCHANTMENT'S
	 * (`OverhealAbsorbCapStat`), whose shield takes up room in it (`BarrierRoom`), so holding both gives the larger limit.
	 * Whichever source is adding, it may fill the barrier to this.
	 */
	float BarrierCapPercent() const;

	/** How long a critical strike keeps the barrier, in seconds: the held Thick Skin row's, or nought without one. */
	float CriticalStrikeBarrierSeconds() const;

	/** How long healing without room keeps the barrier, in seconds: Glutton's, or nought while its limit is nought. */
	float HealingBarrierSeconds() const;

	/**
	 * Whether this character is LEECHING LIFE: a leech payment of life arrived in the last second, whether or not it
	 * fitted (ruled 2026-11-25 for Open Wounds' "when you are not leeching"; Iron Will's "While you are leeching life"
	 * reads the same since 2026-12-21).
	 */
	bool IsLeechingLife() const;

	/**
	 * Unstoppable, the owner's Berserker tree edit of 2026-12-21: "After an attack at maximum Fervour, your next attacks
	 * also count as attacks at maximum Fervour: one for every 25 maximum Fervour you have. Attacks counted this way do
	 * not add more." HOW MANY, whole ones; nought is no such row. Asked with the attack's tags at an attack that began
	 * with a full pool. No gameplay attribute and no base.
	 */
	static const TCHAR* AttacksCountedAtFullFervourStat;

	/**
	 * An attack that struck somebody began with the pool really full: SETS how many attacks after it count as at maximum
	 * Fervour. Set and never added to, so attacks at a full pool one after another never store more than the row gives.
	 * Called by `UCataclysmSkillTemplate::BeginAttackOn`, after its own attack was judged.
	 */
	void GrantAttacksCountedAtFullFervour(const FGameplayTagContainer& SkillTags);

	/**
	 * Take one counted attack for an attack beginning WITHOUT a full pool. True when it now counts as at maximum Fervour.
	 * An attack the row does not reach (its two-handed weapon put away) loses the rest instead.
	 */
	bool TakeAttackCountedAtFullFervour(const FGameplayTagContainer& SkillTags);

	/**
	 * How many attacks still to come count as at maximum Fervour: nought when the row no longer reaches this character
	 * (its two-handed weapon put away). Shown in the player's list of effects.
	 */
	int32 AttacksCountedAtFullFervourLeft(const FGameplayTagContainer& SkillTags = FGameplayTagContainer()) const;

	/**
	 * Vital Strikes' flag, the same edit: above nought, every blow of this character's able to be a critical strike is
	 * one. Its row stands under `attack_at_full_fervour`, so it holds for the blows of such an attack alone. Read where a
	 * blow's critical strike chance is taken (`UCataclysmVitalAttributeSet`), which raises the chance to its ceiling as a
	 * held charge does and spends no charge. No gameplay attribute and no base.
	 */
	static const TCHAR* EveryBlowIsCriticalStat;

	/** The shield rate this character's last regeneration step gave it, per
	 *  second, which Shared Blood's minions share. Issue #1515. */
	void NoteShieldRechargeRate(float PerSecond) { LastShieldRate = PerSecond; }
	float LastShieldRechargeRate() const { return LastShieldRate; }

	/** How many charges one row holds now. Issue #1833, phase 2. */
	int32 NextUseChargesHeld(FName Key) const;

	/**
	 * What the held charges are worth, by kind, for the line above the skill
	 * bar. Issue #1833, phase 2.
	 */
	void NextUseChargesByKind(float& OutSkillPercent, int32& OutSkillCount,
							  float& OutAttackPercent, int32& OutAttackCount) const;

	/**
	 * What held effectiveness charges multiply the next use by, as a
	 * percentage (300 for three times), or 0 when none is held. Issue #1833.
	 */
	float NextUseEffectivenessHeld() const;

	/** One enchantment's own stacks, as the line above the skill bar shows them. */
	struct FHeldOwnStacks
	{
		TArray<FName> Stats;
		int32 Held = 0;
		int32 Cap = 0;
		/** A count of hits in a row on one enemy, rather than stacks. */
		bool bConsecutiveHits = false;
	};

	/**
	 * Every enchantment holding own stacks now, ONE ENTRY PER ENCHANTMENT, with
	 * the stats its stacks raise, how many are held and the cap. Issue #1833:
	 * "Every 10 seconds gain a stack of momentum" is two rows, on attack and
	 * spell damage, granted together, so it is one entry. The cap is the grant
	 * action's. Ruled 2026-09-24: the owner's rule that every system has a
	 * basic interface, which the own stacks of #2083 shipped without.
	 */
	TArray<FHeldOwnStacks> OwnStacksByEnchantment() const;

	/**
	 * Raised at the top of every `ActOnEvent`, whether or not any worn action
	 * is hung on the event. Issue #1821.
	 *
	 * WHAT IT IS FOR. Every clock a `seconds_after_*` condition reads is stamped
	 * by a `NoteX()` that calls `ActOnEvent` straight after the stamp, so this
	 * is the moment a window opens, in one place. `ACataclysmPlayerCharacter`
	 * binds it to ask for its movement speed again, so a speed row under such a
	 * window takes effect on the frame of its event rather than at the next
	 * quarter-second step.
	 *
	 * RAISED BEFORE THE EARLY RETURN FOR A CHARACTER WITH NO ACTIONS, which is
	 * nearly every character; raising it after would mean it never fired.
	 */
	FCataclysmOnActionEvent OnActionEvent;

	/**
	 * What the dungeon floor this character is standing on does to its stat
	 * line. Issue #41.
	 *
	 * HELD HERE AND NOT ON THE DUNGEON, because
	 * `UCataclysmEquipmentComponent::RefreshAttributes` is the one place every
	 * source of a character's stats is gathered, and it is run from several
	 * places -- a helmet changed, a level gained, a point spent -- none of which
	 * knows a dungeon exists. Holding the floor's modifiers where that function
	 * already looks is what stops each of those refreshes quietly dropping them.
	 *
	 * WRITTEN BY `UCataclysmDungeonModifierEffects::ApplyToCharacter` when a
	 * floor begins, and emptied when the player leaves the dungeon. Keyed by the
	 * character-sheet stat name, like every other modifier map.
	 */
	void SetDungeonStatModifiers(TMap<FName, TArray<FCataclysmStatModifier>>&& Modifiers)
	{
		DungeonStatModifiers = MoveTemp(Modifiers);
	}

	/** What `SetDungeonStatModifiers` last wrote. Empty outside a dungeon. */
	const TMap<FName, TArray<FCataclysmStatModifier>>& GetDungeonStatModifiers() const
	{
		return DungeonStatModifiers;
	}

	/**
	 * Replaces the empire upgrade tree's lines on this character: the bought player nodes, worked out for the dungeon
	 * and floor being walked. Issue #2741 slice 5a.
	 *
	 * BESIDE THE FLOOR'S LINES AND NOT AMONG THEM, for the same reason the floor's are kept here --
	 * `UCataclysmEquipmentComponent::RefreshAttributes` gathers both, so no refresh made for another reason drops them
	 * -- and so a line says it is the tree's (`ECataclysmModifierSource::EmpireTree`) rather than a dungeon rule's.
	 *
	 * WRITTEN BY `ACataclysmDungeonGameMode::ApplyFloorRulesTo` at every floor, and empty once the player has left.
	 */
	void SetEmpireTreeStatModifiers(TMap<FName, TArray<FCataclysmStatModifier>>&& Modifiers)
	{
		EmpireTreeStatModifiers = MoveTemp(Modifiers);
	}

	/** What `SetEmpireTreeStatModifiers` last wrote. Empty outside a dungeon. */
	const TMap<FName, TArray<FCataclysmStatModifier>>& GetEmpireTreeStatModifiers() const
	{
		return EmpireTreeStatModifiers;
	}

	/**
	 * Lay one line a running self buff grants on a stat by name, and write the stat line with it. The War weapon skills'
	 * W6 (issue #2972): Battle Rage's `attack_speed:increased:20`, and every `Grants` entry naming an attribute's stat.
	 *
	 * A FOURTH KEYED SOURCE BESIDE THE FLOOR'S, THE TREE'S AND A HELD RANDOM BUFF'S, gathered where they are, by
	 * `UCataclysmEquipmentComponent::RefreshAttributes`, for their reason: that refresh writes the character's whole line
	 * from its sources and is run from many places, so a line kept anywhere else would be dropped by the next helmet
	 * changed. `StatModifiers` (`AddStatModifier`) cannot carry it: it names no stat and serves damage alone.
	 *
	 * BY HANDLE, NOT WHOLESALE, unlike the floor's and the tree's, because two buffs may run at once and each takes back
	 * only its own lines. Adding and removing each run the refresh (`RefreshWornStatLine`), as holding and ending a random
	 * buff do, so a character wearing no equipment component keeps the line and no attribute changes: every enemy.
	 *
	 * @return a handle, always positive, or 0 when the modifier was refused (`UCataclysmStatPipeline::ValidateModifier`)
	 */
	int32 AddSkillBuffStatLine(FName Stat, const FCataclysmStatModifier& Modifier);

	/** Take a line `AddSkillBuffStatLine` laid off again, and write the stat line without it. False for an unknown handle. */
	bool RemoveSkillBuffStatLine(int32 Handle);

	/** The lines running self buffs lay, keyed by stat as every modifier map is. Empty when none runs. */
	TMap<FName, TArray<FCataclysmStatModifier>> SkillBuffStatModifiers() const;

	/**
	 * What one stat is worth to a skill carrying these tags. Issue #943.
	 *
	 * WHY A SKILL HAS TO ASK RATHER THAN READ THE ATTRIBUTE. The gameplay
	 * attribute holds the value with no skill in hand, so every modifier naming
	 * a required tag is missing from it. `UCataclysmStatPipeline` says why in its
	 * own header: "a character's area of effect has no single value -- it is one
	 * number for an area skill and another for a single-target one".
	 *
	 * `Fallback` IS RETURNED WHEN NOTHING WAS RECORDED FOR THE STAT, and that is
	 * the ordinary case rather than a fault: an enemy's ability system is never
	 * given a character stat line, and a player's has none until the first
	 * refresh. Pass the attribute's own value, so the answer is unchanged from
	 * what it was before this existed.
	 *
	 * IT ALSO JUDGES A CONDITIONAL BONUS, since issue #959. A modifier that
	 * applies only "while at or below 20% health" is tested against this
	 * character's health at the moment of the call, which is why the answer can
	 * differ between two calls with the same arguments and why such a bonus is
	 * never written onto the gameplay attribute.
	 *
	 * IT ALSO JUDGES A CONDITION ABOUT THE SKILL'S COST, since issue #983, and
	 * that one cannot be built from the character at all. `SkillHealthCostPercent`
	 * is what the skill in hand cost, as a share of maximum health; -1 means
	 * there is no skill in hand, which is the right answer for the character
	 * sheet and for any caller that does not have one, and it refuses the
	 * condition. Every caller that existed before that issue passes nothing and
	 * gets exactly what it got before.
	 *
	 * AND A CONDITION ABOUT THE BLOW BEING TAKEN, since issue #666. `Blow` says
	 * whether the hit is melee, ranged or a spell and whether the attacker is a
	 * boss. Only the damage taken lookup in `UCataclysmDamageCalculation::Resolve`
	 * has a hit in hand and passes one. Every other caller passes nothing, every
	 * fact is false, and it gets exactly what it got before.
	 */
	float StatForSkill(FName Stat, const FGameplayTagContainer& SkillTags,
					   float Fallback,
					   float SkillHealthCostPercent = -1.0f,
					   const FCataclysmBlowContext& Blow =
						   FCataclysmBlowContext(),
					   float MetresMovedBeforeBlow = -1.0f,
					   float TargetDistanceMetres = -1.0f,
					   bool bTargetIsStaggered = false,
					   const AActor* Target = nullptr,
					   int32 EnemiesStruckTogether = -1,
					   float MetresCharged = -1.0f,
					   float ChargeRangeMetres = -1.0f) const;

	/**
	 * The same pipeline pass as `StatForSkill` with no state handed over, but
	 * every bucket rather than only the result. False, and `Out` untouched,
	 * when nothing was recorded for the stat, which is where `StatForSkill`
	 * answers its fallback. Issue #2057: a reader that must treat the
	 * increases differently from the rest of the formula needs the parts.
	 *
	 * NO STATE IS HANDED OVER, as in a three-argument `StatForSkill` call: no
	 * skill cost, no blow, no target. A caller that needs a conditioned row
	 * judged against any of those must not use this.
	 */
	bool StatBreakdownForSkill(FName Stat, const FGameplayTagContainer& SkillTags,
							   FCataclysmStatBreakdown& Out) const;

	/**
	 * This stat's modifiers applied to a figure THE CALLER SUPPLIES, with the
	 * character's current conditions in hand. Issue #1815.
	 *
	 * WHY IT EXISTS BESIDE `StatForSkill`, AND THE TRAP IT REPLACES. That one
	 * answers a stat the CHARACTER has: the pipeline runs on the recorded line's
	 * own base, and `Fallback` is used only when nothing was recorded for the
	 * stat at all. A skill's mana cost is not a figure the character has --
	 * every skill states its own -- so
	 * `StatForSkill("mana_cost", tags, the skill's cost)` reads like "apply this
	 * stat to this cost" and is not. The moment one row is recorded the pipeline
	 * runs on the RECORDED base, which for a stat with no gameplay attribute is
	 * zero, so every cost comes out zero. Measured 2026-09-17: it failed four
	 * tests and a probe at once, and the one test it did not fail passed for the
	 * wrong reason, because its row was a removal and zero was the right answer
	 * either way.
	 *
	 * THE RECORDED BASE IS IGNORED ON PURPOSE: the figure handed in IS the base.
	 * A flat row still adds to it, increases still sum and multiply once, and a
	 * removal still takes the result to nothing.
	 *
	 * @param Figure  what the stat applies to, such as the cost this skill
	 *                states at this level. Handed straight back when the
	 *                character has no row for the stat.
	 */
	float StatAppliedTo(FName Stat, const FGameplayTagContainer& SkillTags,
						float Figure) const;

	/**
	 * This character's maximum energy shield, asked for rather than read.
	 *
	 * WHY THIS EXISTS. Issue #1973. `Ritualist_capstone_200#3`, the third row of
	 * Hollow Crown -- "Each minion you have, not counting traps and gadgets,
	 * grants you 4% more damage and 4% increased Maximum Energy Shield" -- scales
	 * `max_energy_shield` by the minions held (`minions_held_besides_devices`
	 * since 2026-12-21), and a SCALED row is deliberately not folded into its
	 * gameplay attribute: it is worked out when something asks for it.
	 * `UCataclysmPlayerClassStats` says so in its own words. Nothing asked, so
	 * the attribute held the unscaled figure and a Ritualist taking that capstone
	 * got no shield from it however many minions it held. Its two sibling rows,
	 * on attack damage and spell damage, work because their stats have per-skill
	 * lookups.
	 *
	 * THE ATTRIBUTE IS THE FIGURE THE STAT IS APPLIED TO, which is the difference
	 * between this and `StatForSkill`. That one takes a FALLBACK used only when
	 * the character has no line for the stat, so a Ritualist -- which does have a
	 * `max_energy_shield` class line -- would get the line's own base and lose
	 * everything written straight to the attribute: a restored save, an enemy
	 * archetype's shield, a dungeon modifier that lessens it. This starts from
	 * what the attribute holds, so nothing is dropped.
	 *
	 * AND IT ADDS ONLY WHAT THE ATTRIBUTE LACKS. Until 2026-09-23 it ran every
	 * row on the stat over the attribute through `StatAppliedTo`, and the
	 * attribute already held every unconditioned row, so a flat shield row or an
	 * increase counted twice. `AttributePlusWhatWasNotFolded` says how it is
	 * done now. Issue #1515, which found it.
	 *
	 * WHO ASKS: the three places `UCataclysmVitalAttributeSet` clamps the held
	 * shield against its maximum, and the overlay that draws the bar. They have
	 * to agree, or a bar longer than the clamp allows could never be filled.
	 *
	 * WHO DELIBERATELY DOES NOT: `CurrentConditions` below, which reads the
	 * attribute. It cannot call this, because this calls
	 * `AttributePlusWhatWasNotFolded`, which calls `CurrentConditions` -- that
	 * is recursion rather than a slow path.
	 * What it costs is that a row conditioned on the shield being full compares
	 * against the unscaled maximum. One shipped row does: `Ritualist_basic_c_a2`
	 * Cold Reading, "+2% increased Spell Damage per point while your Energy
	 * Shield is full", which under Hollow Crown with minions out reads full a
	 * little before the bar is.
	 *
	 * ZERO WHEN THERE IS NO SHIELD ATTRIBUTE AT ALL, which is every ability
	 * system built without a vital attribute set.
	 */
	float MaximumEnergyShield() const;

	/**
	 * The stats a row reserves health through. Issue #1833, ruled 2026-09-30
	 * under the owner's delegation. `health_reserved` is a number of points,
	 * "Each minion reserves 100-500 hp" scaled by the minions held;
	 * `health_reserved_percent` is a share of maximum health, "80%-99% of your
	 * health is reserved". Neither has an attribute: both are asked by name.
	 */
	static const TCHAR* HealthReservedStat;
	static const TCHAR* HealthReservedPercentStat;

	/**
	 * How much of maximum health is reserved: the points plus the share, held
	 * so that at least 1 point stays unreserved. Issue #1833.
	 *
	 * RESERVATION AS THE GENRE HAS IT, not a lower maximum. Path of Exile's
	 * reserved life stays part of maximum life and cannot be filled, and
	 * reserving half of it counts as low life (poedb.tw, Pain Attunement). So
	 * the maximum attribute is untouched, every condition reading health against
	 * the maximum keeps reading the whole of it, and only how far health may be
	 * filled changes. See `UnreservedMaximumHealth`.
	 *
	 * ZERO WHEN THERE IS NO HEALTH ATTRIBUTE, and for every character with no
	 * row naming either stat.
	 */
	float HealthReserved() const;

	/**
	 * The part of `HealthReserved` that worn rows ask for: the points summed and the percentage of maximum health,
	 * before the point that always stays unreserved is held back. Nothing an aura holds is in it.
	 * `ReleaseAurasThatNoLongerFit` takes it off the room auras have under Water to Blood. 2026-12-21.
	 */
	float HealthReservedByRows() const;

	/**
	 * The most health this character may hold: maximum health less what is
	 * reserved. Issue #1833. Every heal stops here -- `UCataclysmRegeneration::TopUp`
	 * holds its ceiling to it -- and `HoldHealthToUnreserved` brings health
	 * down to it when the reservation grows or something writes health to full.
	 */
	float UnreservedMaximumHealth() const;

	/**
	 * Bring current health down to the unreserved maximum when it stands above
	 * it, and do nothing otherwise. Issue #1833. Called by the regeneration step
	 * each second, so a minion summoned takes its reserve within one, and after
	 * each write of health to full: arriving in the world, a respawn, a save
	 * loaded, and the health a blow taken returns.
	 *
	 * NOT A CLAMP IN `PreAttributeChange`, ruled 2026-09-30: a clamp there cannot
	 * be guard-proved from an automation test (issue #1623), and one here can.
	 */
	void HoldHealthToUnreserved();

	/**
	 * Hold `Amount` of maximum mana -- or of maximum health, when `bFromHealth` -- for the aura `Holder`, replacing
	 * any hold it already has. Ruled 2026-11-27 under the owner's choice "Reserve, don't drain": an aura switched on
	 * reserves rather than drains. Current mana (or health) above what is left unreserved is lost at once, as a
	 * Fervour reserve takes its excess (`UCataclysmCommand::ClampFervourToSpendable`).
	 *
	 * IN THE ORDER SWITCHED ON, so `ReleaseAurasThatNoLongerFit` lets the newest go first.
	 *
	 * @param Handle  the aura's spec handle, which is what `ReleaseAurasThatNoLongerFit` cancels
	 */
	void HoldAuraReservation(const UObject* Holder, FGameplayAbilitySpecHandle Handle, float Amount, bool bFromHealth);

	/** Give back whatever `Holder` holds. Nothing for a holder with no hold. Ruled 2026-11-27. */
	void ReleaseAuraReservation(const UObject* Holder);

	/** Whether `Holder` holds a reservation now. */
	bool HoldsAuraReservation(const UObject* Holder) const;

	/** Everything holding a reservation now: the auras switched on. Issue #3030. */
	TArray<const UObject*> AuraReservationHolders() const;

	/** What `Holder` holds now, after any reprice; nought for a holder with no hold. */
	float AuraReservationOf(const UObject* Holder) const;

	/**
	 * Mana the held auras reserve, summed, held between nought and the maximum. Ruled 2026-11-27.
	 *
	 * RESERVATION AS `HealthReserved` HAS IT: the maximum attribute is untouched, and only how far mana may be filled
	 * changes. See `UnreservedMaximumMana`.
	 */
	float ManaReserved() const;

	/** Health the held auras reserve under Water to Blood, which `HealthReserved` adds to its rows'. Ruled 2026-11-27. */
	float HealthReservedByAuras() const;

	/**
	 * The most mana this character may hold: maximum mana less what its auras reserve. Ruled 2026-11-27. Regeneration
	 * stops here (`UCataclysmRegeneration::TopUp`), `HoldManaToUnreserved` brings mana down to it, a condition reading a
	 * mana percentage reads against it, and an aura switching on asks it for room.
	 */
	float UnreservedMaximumMana() const;

	/**
	 * Bring current mana down to the unreserved maximum when it stands above it, and do nothing otherwise. Ruled
	 * 2026-11-27. Called when an aura's hold is taken and by the regeneration step each second, as
	 * `HoldHealthToUnreserved` is, and for the same reason it is not a clamp in `PreAttributeChange` (issue #1623).
	 */
	void HoldManaToUnreserved();

	/**
	 * When the held auras reserve more than the maximum now holds -- a reduction taken off, an increase put on --
	 * cancel the most recently switched on until the rest fit. The design's draft, section 3 item 5, accepted
	 * 2026-11-27. NOT WHEN THE MAXIMUM FALLS, since 2026-12-21: each hold is a percentage of it and falls with it.
	 * UNDER WATER TO BLOOD WHAT WORN ROWS RESERVE OF HEALTH COMES OFF THE ROOM, since 2026-12-21, as it does when an
	 * aura switches on: so an aura and "80%-99% of your health is reserved" give one result in either order.
	 * Called by `RepriceAuraReservations` only, once every hold is asked again. Answers how many it cancelled.
	 */
	int32 ReleaseAurasThatNoLongerFit();

	/**
	 * Ask every held aura its reservation again (`UCataclysmGameplayAbility::ManaReservationFor`), then let go of any
	 * that no longer fit the whole maximum (`ReleaseAurasThatNoLongerFit`), then hold mana and health to what is left
	 * unreserved. Ruled 2026-11-27 by the coordinating session: "reprice auras LIVE, as Fervour reserves are". A skill
	 * level gained and a change to the reduction stats, up or down, move a held aura's reservation at once, and so does
	 * a change to the maximum it is a percentage of (issue #3021), within the second the regeneration step takes. An
	 * aura stays on while its reservation fits the whole maximum, with current mana held to the new ceiling; one that
	 * would exceed it switches off, with a log line. A hold whose holder is no ability keeps its amount. Answers how many were let go.
	 */
	int32 RepriceAuraReservations();

	/**
	 * The character's maximum class resource, with any row that scales it.
	 *
	 * THE SAME SHAPE AS `MaximumEnergyShield` ABOVE AND FOR THE SAME REASON.
	 * Issue #1515. `Ritualist_keystone_d_kC` Vessel reads "Your Maximum Mana also
	 * grants maximum Fervour: 1 Fervour for every 20 maximum mana you have", and
	 * a scaled row is never folded into a gameplay attribute -- so until this
	 * existed nothing asked for `class_resource` through the pipeline and the row
	 * would have been accepted, built, imported and dead.
	 *
	 * EVERY READER OF THE MAXIMUM SHOULD ASK THIS RATHER THAN THE ATTRIBUTE,
	 * WITH ONE EXCEPTION. `UCataclysmAbilitySystemComponent::CurrentConditions`
	 * fills `ClassResourceMaximum` and may NOT call this: the lookup asks
	 * `AttributePlusWhatWasNotFolded`, which asks `CurrentConditions` for the
	 * readings a conditional row needs, so the call would not return. Since the
	 * War vow options' second slice (V2b, 2026-11-25) it works out the same
	 * figure itself, once, with the state it has built; the comment near its end
	 * says how, and the one case where the two differ.
	 *
	 * ZERO WHEN THERE IS NO CLASS RESOURCE ATTRIBUTE SET, which is every enemy in
	 * the game. Reading an attribute whose set the component does not hold raises
	 * an engine ensure rather than answering zero.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Stats")
	float MaximumClassResource() const;

	/**
	 * An attribute's figure plus what the stat refresh could not fold into it,
	 * for a reader outside this class. Ruled 2026-10-18: the public wrapper of
	 * the protected `AttributePlusWhatWasNotFolded`, which says how it is worked
	 * out, and nothing more.
	 *
	 * A WRAPPER AND NOT THE HELPER MADE PUBLIC, as ruled. The helper stays where
	 * `MaximumEnergyShield` and `MaximumClassResource` reach it, and this is the
	 * one door other classes come through, so a later reader is found by
	 * searching for this name.
	 *
	 * WHO ASKS: `UCataclysmDamageCalculation::TypedResistanceOf`, for a damage
	 * type's resistance (`UCataclysmItemModifiers::ResistanceStatFor`), so a
	 * resistance row under a condition reaches a blow, a minion's share, the
	 * character sheet and `Cataclysm.ShowResistances`. And, since issue #2183,
	 * the character sheet's every other attribute-backed line, through its
	 * `ReadStat`, so a row scaled by the character's state reaches the sheet.
	 *
	 * NOT FROM `CurrentConditions`, for the reason the two maxima give: the
	 * helper asks it for the character's readings.
	 */
	float AttributeWithWhatWasNotFolded(FName Stat, float Attribute) const;

	/**
	 * What is true of this character right now, for a conditional bonus.
	 *
	 * PUBLIC SO A CALLER THAT RUNS THE PIPELINE ITSELF CAN ASK, rather than
	 * building its own and getting a different answer. `StatForSkill` above uses
	 * it and most callers should use that instead.
	 *
	 * @param SkillHealthCostPercent  what the skill in hand cost, as a share of
	 *        maximum health, or -1 for no skill in hand. Like `Blow`, it is not
	 *        a property of the character, which is why it is passed in rather
	 *        than read. Issue #983.
	 * @param Blow  what the blow being taken is, for the four conditions that
	 *        ask about it. Only the damage taken lookup has one. Issue #666.
	 * @param MetresMovedBeforeBlow  how far the character moved on foot since its
	 *        own last melee attack, measured when the skill in hand was paid for, or -1
	 *        for no blow in hand. Not a property of the character either, for
	 *        the reason the two above are not. Issue #41, slice 2.
	 * @param TargetDistanceMetres  how far away the character being HIT stood,
	 *        or -1 for no target in hand. The mirror of `Blow`'s own distance,
	 *        read from the other end of the same blow, and passed in for the same
	 *        reason. Issue #1596.
	 * @param EnemiesStruckTogether  how many enemies the attack the blow in
	 *        hand belongs to struck together, counted before any of its blows
	 *        resolved, or -1 for no group of blows in hand. Passed in for the
	 *        reason `MetresMovedBeforeBlow` is. Issue #1515.
	 * @param MetresCharged  how far the charge dealing the blow in hand had
	 *        gone when that blow landed, or -1 for a blow that is not a
	 *        charge's own. NOT `MetresMovedBeforeBlow`, which is the walk before
	 *        the press. Ruled 2026-10-08.
	 * @param ChargeRangeMetres  the range that charge used, or -1. The scale
	 *        `share_of_range_moved` divides the one above by this.
	 */
	FCataclysmStatConditions CurrentConditions(
		float SkillHealthCostPercent = -1.0f,
		const FCataclysmBlowContext& Blow = FCataclysmBlowContext(),
		float MetresMovedBeforeBlow = -1.0f,
		float TargetDistanceMetres = -1.0f,
		bool bTargetIsStaggered = false,
		int32 EnemiesStruckTogether = -1,
		float MetresCharged = -1.0f,
		float ChargeRangeMetres = -1.0f) const;

	/**
	 * The same conditions with the nearby enemies' distances filled in, when a
	 * row in the list actually asks for them. Issue #1597.
	 *
	 * BESIDE `CurrentConditions` ABOVE RATHER THAN INSIDE IT, because the
	 * answer depends on the rows being evaluated and not only on the character.
	 * Two lookups on the same character in the same instant ask for different
	 * radii, or one asks and the other does not, so there is no one answer for
	 * a character to carry.
	 *
	 * NOTHING IS WALKED UNLESS A ROW ASKS. A lookup whose rows carry no
	 * enemies-in-reach condition and no per-enemy scale leaves the list empty
	 * and touches no character. That is almost every lookup in the game, and
	 * some of them run on every hit, so the cost of the ones that ask must not
	 * be paid by the ones that do not.
	 *
	 * ONE WALK, FOR THE WIDEST REACH ASKED FOR.
	 * `UCataclysmTargetCandidates::HostileDistancesWithinMetres` returns
	 * distances rather than a count for this reason: a character whose rows ask
	 * about 3, 4 and 8 metres is walked once at 8 metres, and each row counts
	 * the entries inside its own reach.
	 *
	 * @param Modifiers  the rows about to be evaluated, read only to find
	 *        whether any of them asks and how far the widest one reaches
	 * @param State  the conditions to fill in, taken by value and returned, so
	 *        that a caller can write `WithEnemiesInReach(Rows,
	 *        CurrentConditions(...))` in one expression
	 */
	FCataclysmStatConditions WithEnemiesInReach(
		const TArray<FCataclysmStatModifier>& Modifiers,
		FCataclysmStatConditions State) const;

	/**
	 * Fill in what is true of the character being HIT -- which debuffs it is
	 * carrying and how much health it has left -- but only what the rows about
	 * to be evaluated actually ask for. Issue #1515.
	 *
	 * IT WAS `WithTargetAilments` AND ANSWERED ONE QUESTION. The health reading
	 * was added here rather than in a second wrapper beside it because **one
	 * pass over the modifier list answers both**, and a second wrapper would
	 * walk the same list again for every lookup in the game. The name follows
	 * `FCataclysmHitDelivery::bCarriesNoTargetState`, the flag that already
	 * withholds all of this from a minion's blow.
	 *
	 * EACH FACT IS GATED SEPARATELY. A row asking only about health does not
	 * make anything walk the target's tags, and a row asking only about ailments
	 * does not make anything read its health.
	 *
	 * THE SAME SHAPE AS `WithEnemiesInReach` ABOVE AND FOR THE SAME REASON. The
	 * answer depends on the rows being evaluated as well as on the target, and
	 * the walk must not be paid for by the lookups that do not ask.
	 * `UCataclysmDebuffs::DamageAgainstSharedDebuff` names that cost in its own
	 * words -- "asking the other way round would walk two tag containers on every
	 * blow anybody strikes" -- and this would be a third walk on every blow.
	 *
	 * STATIC, UNLIKE `WithEnemiesInReach`, because it reads nothing about this
	 * component. That one measures from the avatar and needs the world's target
	 * lists; this one asks the target actor about itself.
	 *
	 * IT ANSWERS ONLY THE ATTACKER'S SIDE. `OpponentCarriesWeaken` reads
	 * `FCataclysmBlowContext::OpponentDebuffs`, which describes whoever struck
	 * this character and is filled where the incoming hit is built. Filling it
	 * here would answer a question about one character with facts about another.
	 *
	 * THE HEALTH READING USES `FCataclysmStatConditions::FromHealth`, the same
	 * arithmetic the character's own share is computed with, so the two ends of a
	 * blow cannot disagree about what a share of maximum health means. A target
	 * with no ability system leaves it negative, which the condition refuses on.
	 *
	 * @param Modifiers  the rows about to be evaluated, read only to find which
	 *        of the two facts, if either, is asked for
	 * @param Target  the character being hit, or null for a lookup with no target
	 *        in hand -- a character sheet, or any of the four callers that price
	 *        a blow with no single target
	 * @param State  the conditions to fill in, taken by value and returned, so a
	 *        caller can nest it inside `WithEnemiesInReach(...)` in one
	 *        expression
	 */
	static FCataclysmStatConditions WithTargetState(
		const TArray<FCataclysmStatModifier>& Modifiers, const AActor* Target,
		FCataclysmStatConditions State);

	/**
	 * Record that this character has just paid a health cost. Issue #962.
	 *
	 * WHAT IT IS FOR. A passive node can grant a bonus "for 2 seconds after you
	 * pay a health cost", and nothing on the character remembered that anything
	 * had happened. `CurrentConditions` turns this timestamp into the seconds
	 * since, and the pipeline compares that against the node's window.
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::TakeHealthCost` AND NOWHERE ELSE,
	 * because that is the one place a health cost is taken. If a second place
	 * ever charges health it has to call this too, and a bonus that silently
	 * never opened its window is what would otherwise happen.
	 *
	 * A COST OF NOTHING IS NOT A PAYMENT. The caller only reaches this when it
	 * actually took health, so a skill with no health cost does not open a
	 * window every time it is used.
	 */
	/**
	 * @param HealthSpent how much the cost took, which a row restoring "that
	 *                    amount" as something else reads. Zero is allowed and
	 *                    means such a row moves nothing.
	 * @param PaidFor     the slot the paying skill was designed for, whose
	 *                    cooldown Blood Tithe leaves alone.
	 */
	void NoteHealthCostPaid(float HealthSpent = 0.0f, ECataclysmAbilitySlot PaidFor = ECataclysmAbilitySlot::None);

	/**
	 * The stat naming what share of weapon damage each 1% of maximum health a skill cost deals, as a percentage:
	 * Exsanguinate's 15. "When a skill costs health, paid or owed, it also strikes the three enemies nearest to you within
	 * 8 metres, each for 15% of your weapon damage for every 1% of your maximum health it cost, up to 100%. These are hits,
	 * but not melee hits." The owner's Masochist tree edit of 2026-12-21, as is the one below.
	 */
	static const TCHAR* HealthCostStrikeStat;
	static constexpr float HealthCostStrikeMostPercent = 100.0f;
	static constexpr float HealthCostStrikeReachCm = 800.0f;
	static constexpr int32 HealthCostStrikeEnemies = 3;

	/**
	 * The stat naming how many seconds come off the cooldown of every other skill each time skills have cost
	 * `HealthCostPerCooldownCutPercent` of maximum health: Blood Tithe's 1. "Each time your skills have cost 10% of your
	 * maximum health in total, paid or owed, 1 second is taken off the cooldown of every skill except the one you just used."
	 */
	static const TCHAR* HealthCostCooldownSecondsStat;
	static constexpr float HealthCostPerCooldownCutPercent = 10.0f;

	/**
	 * How long ago that was, in seconds, or -1 if it has never happened.
	 *
	 * -1 ALSO ANSWERS "THERE IS NO WORLD TO ASK", which a component built in a
	 * test without one can be. Both mean the window is shut.
	 */
	float SecondsSinceHealthCostPaid() const;

	/**
	 * Record that this character moved, and how far. Issue #41, slice 2.
	 *
	 * CALLED BY THE 0.25-SECOND STEP ON `ACataclysmCharacterBase` AND NOWHERE
	 * ELSE. That step measures the distance since its own last sample, so the
	 * caller says how far rather than this working it out.
	 *
	 * IT DOES THREE THINGS: stamps the clock the stationary conditions read, adds
	 * the distance to the tally since this character's own last melee attack, and
	 * marks the character as moving until a sample says otherwise.
	 *
	 * @param bOnFoot  whether the tally takes the metres too. The sampler passes false, because it counts the metres moved on
	 *        foot apart (`CountStepsTo`, 2026-12-22): a leap, a charge and a shove are movement and are not on foot. The
	 *        total walked counts them all the same.
	 */
	void NoteMovedMetres(float Metres, bool bOnFoot = true);

	/**
	 * Add the way from where this character's steps were last counted to `Location` to the metres moved on foot, and count
	 * from `Location` on. With `bOnFoot` false nothing is added: a skill or somebody else brought it there. The first call
	 * only remembers the place. Headlong, "moved on foot" (2026-12-22); `UCataclysmMovement` calls it.
	 */
	void CountStepsTo(const FVector& Location, bool bOnFoot);

	/** Whether steps are being counted: `CountStepsTo` has been told a place. */
	bool AreStepsCounted() const { return StepsCountedTo.IsSet(); }

	/**
	 * Record that the last sample saw this character in the same place.
	 * Issue #41, slice 2.
	 *
	 * THE OTHER HALF OF THE SAMPLE, and it exists because "moving" has to stop
	 * being true without anything else happening.
	 *
	 * IT STARTS THE CLOCK IF NOTHING HAS YET, which is how a character that has
	 * never moved comes to read a real number of seconds rather than "never". A
	 * character is watched from its first sample, so that is when standing still
	 * begins to be measured.
	 */
	void NoteDidNotMove();

	/**
	 * Record that this character was put somewhere else at once, by `Displacement`. Issues #41 and #2388.
	 *
	 * A BLINK, A RECALL, A POSITION SWAP, A FLICKER, A RANDOM TELEPORT WHEN HIT, THE PHASEWALKER MODIFIER, A
	 * REALITY RIFT, A RESPAWN, A SAVE'S PLACEMENT, A SKILL GADGET MOVED, OR THE PLACEMENT OF A CHARACTER AT A
	 * FLOOR'S START. `UCataclysmMovement::NoteRelocatedInstantly` is how each of them calls this.
	 *
	 * NOT GROUND WALKED: the place the sampler last saw the character moves by `Displacement` with it, so the
	 * sampler's next step measures only what was walked since its last, adds none of the relocation to the distance
	 * walked or to the metres since the character's own attack, and does not mark the character as moving for it.
	 *
	 * AND THE STANDING-STILL CLOCK STARTS AGAIN, ruled by the coordinating session on 2026-10-24 for issue #2388:
	 * a bonus that builds while standing still does not survive a relocation. `docs/DECISIONS.md` has the entry.
	 *
	 * CALLED AT EACH PLACE THAT RELOCATES A CHARACTER RATHER THAN INFERRED. The sampler cannot tell a blink from a
	 * very fast walk, so a new instant move that forgets to call this is counted as walking.
	 *
	 * @param Displacement where the character now stands, less where it stood before the relocation
	 */
	void NoteRelocatedInstantly(const FVector& Displacement);

	/**
	 * Record that this character attacked. Issue #41, slice 2.
	 *
	 * ITS OWN ATTACK: a skill being paid for, a creature's ability, a creature's
	 * or a minion's swing. Every attack a character makes resets its own clocks,
	 * creatures and minions included, so a condition means the same thing on both
	 * sides of a fight. That is a judgement recorded in `docs/DECISIONS.md`.
	 *
	 * THE METRES MOVED ON FOOT ARE NOT CLEARED HERE: only a melee attack clears them, `NoteMeleeAttackBegan`.
	 */
	void NoteOwnAttack();

	/**
	 * Record that this character began a melee attack, so the metres moved on foot are counted from here. Headlong, "for
	 * every 2 metres you have moved on foot since your last one" (2026-12-22). A spell, a thrown attack and a Movement
	 * skill do not call it and leave the count as it is.
	 */
	void NoteMeleeAttackBegan() { MetresMovedSinceMeleeAttackSoFar = 0.0f; }

	/**
	 * Whether a Movement skill was carrying this character when the sampler last looked, for `UCataclysmMovement::
	 * CountStepsHere`: the step in which a carried move ends is left out of the metres moved on foot too.
	 */
	bool bCarriedAtTheLastSample = false;

	/**
	 * Whether something other than walking moved this character since the sampler last looked. An instant relocation reads
	 * it: the way it reports may hold such a move, which must not be counted as steps.
	 */
	bool bMovedNotOnFootSinceTheLastSample = false;

	/**
	 * How long ago this character moved, in seconds, or -1 if it has never been
	 * sampled. Issue #41, slice 2.
	 *
	 * -1 ALSO ANSWERS "THERE IS NO WORLD TO ASK", the way
	 * `SecondsSinceHealthCostPaid` does, and the stationary conditions refuse on
	 * it rather than treating an unknown as a long wait.
	 */
	float SecondsSinceMoved() const;

	/**
	 * How long ago this character attacked, in seconds, or -1 if it has not
	 * attacked since it spawned. Issue #41, slice 2.
	 */
	float SecondsSinceOwnAttack() const;

	/** Whether the last sample saw this character moving. Issue #41, slice 2. */
	bool IsMoving() const { return bMovedInLastSample; }

	/**
	 * The health the Necrosis this character carries has denied it so far, owed as damage. Issue #920, ruled by the
	 * coordinating session 2026-10-31: a carrier of Necrosis is healed by nothing, and the total denied while the
	 * Necrosis held is dealt over the 5 seconds after it ends, for any reason it ends. Added to by
	 * `UCataclysmRegeneration::TopUp` in place of each heal of health it refuses; emptied by
	 * `UCataclysmSkillEffects`' listener on the Necrosis's removal, which lays the total as damage over time unless the
	 * carrier is dead. A Necrosis only replaced by a stronger one has not ended, and the total stays. One Necrosis at a
	 * time, so the total belongs to the carrier. Not written to a save.
	 */
	float NecrosisDeniedHealing = 0.0f;

	/**
	 * Death's Mortal Reminder on this character: the health no heal may take it above, and the world time that ends.
	 * "Attacks apply a debuff that prevents the player from being healed above their current HP for 4 seconds." Written
	 * 2026-11-24, ahead of its window, by `UCataclysmEnemyModifiers::MortalReminderOnHit`, and read through
	 * `UCataclysmEnemyModifiers::RecoveryCeilingOn` by `UCataclysmRegeneration::HealthHealingCeiling`, which every heal
	 * of health asks. Negative ceiling for none. ON THE ABILITY SYSTEM AND NOT ONLY AS A STATUS EFFECT because a tag
	 * carries no figure and the ceiling is the health the hit left. Until 2026-11-25 there was no tag at all, the
	 * Debuffs sheet having no Mortal Reminder row; the row was added then, on the owner's acceptance of 2026-11-24, and
	 * `Status.Debuff.MortalReminder` is laid beside this for the same four seconds so the player's effects list names
	 * it. Not written to a save: four seconds.
	 */
	float MortalReminderCeiling = -1.0f;
	double MortalReminderEndsAtSeconds = -1.0;

	/**
	 * Whether a movement sample has looked at this character yet.
	 * Issue #41, slice 2.
	 */
	bool HasSampledLocation() const { return bHasSampledLocation; }

	/** Where the last movement sample saw this character. Issue #41, slice 2. */
	FVector SampledLocation() const { return LastSampledLocation; }

	/**
	 * Record where a movement sample has just seen this character.
	 * Issue #41, slice 2.
	 *
	 * HERE RATHER THAN ON THE CHARACTER, so that every reading the movement
	 * conditions use sits in one place. The clocks this position is compared
	 * against are on this component, and splitting the two would make two places
	 * that can disagree.
	 */
	void NoteSampledAt(const FVector& Where);

	/**
	 * Record where a movement sample has just seen this character, for its travel speed. Issue #3039.
	 *
	 * THE PATH AS THE SAMPLES SAW IT, A BLINK INCLUDED. The flat distance from where the previous call saw the
	 * character is kept with the world time and the seconds since that call. Unlike `NoteSampledAt`'s position, the
	 * place remembered here is NOT moved by `NoteRelocatedInstantly`, so a blink, a dash or a leap is counted in full:
	 * the leash asks how fast the character is getting away, not how far it walked. The first call only remembers the
	 * place, and so does a call with no world. Called by `UCataclysmMovement::SampleStep`, on the 0.25-second step.
	 */
	void NoteTravelSampleAt(const FVector& Where);

	/**
	 * How fast this character has travelled over the last `WindowSeconds`, in centimetres a second. Issue #3039.
	 *
	 * THE SUM OF THE DISTANCES `NoteTravelSampleAt` RECORDED in the steps that ended less than `WindowSeconds` ago,
	 * divided by the sum of those steps' own seconds. A step is counted whole or not at all. Nought with no such step,
	 * or no world. `WindowSeconds` is held to at most `LongestTravelWindowSeconds`, which is as long as steps are kept.
	 */
	float TravelSpeedCmPerSecond(float WindowSeconds) const;

	/** How long `NoteTravelSampleAt`'s steps are kept, in seconds, and so the longest window that can be asked. #3039. */
	static constexpr float LongestTravelWindowSeconds = 10.0f;

	/**
	 * How far this character has moved ON FOOT since its own last melee attack, in
	 * metres. Issue #41, slice 2, and Headlong (2026-12-22).
	 *
	 * ZERO IS A REAL READING and means it has not moved since then, which is why
	 * this is not -1 for a character that has never moved.
	 */
	float MetresMovedSinceMeleeAttack() const
	{
		return MetresMovedSinceMeleeAttackSoFar;
	}

	/**
	 * How far this character has walked in total, in metres. Issue #41, slice 2.
	 *
	 * NEVER RESET, which is what the tally above cannot be: that one goes back to
	 * nothing at every melee attack, because Headlong asks about the walk since
	 * the last one. A floor rule that takes something
	 * away until a kill gives it back needs a number no attack disturbs, and
	 * remembers for itself where the count stood when it last gave it back.
	 *
	 * AN INSTANT RELOCATION ADDS NOTHING HERE EITHER, for the reason it adds
	 * nothing to the tally: a teleport is not walking.
	 */
	float MetresWalkedTotal() const { return MetresWalkedTotalSoFar; }

	/**
	 * Record that health owed falls due this many seconds from now.
	 * Issue #991.
	 *
	 * NO WORLD MEANS NO CLOCK, so nothing is recorded and the debt never
	 * falls due. That is the safe direction: a debt whose due time cannot be
	 * timed must not be taken at an arbitrary moment.
	 */
	void NoteHealthDebtDueIn(float Seconds);

	/** Whether health owed has fallen due. False when nothing is owed. */
	bool IsHealthDebtDue() const;

	/**
	 * When the debt falls due, in world seconds, or negative when nothing is
	 * owed. Issue #1120.
	 *
	 * READ RATHER THAN ONLY TESTED, because a debt is no longer taken in one
	 * write the moment it falls due. `UCataclysmHealthDebt::DrainIfDue` takes it
	 * out over several seconds and needs to know how far through that it is,
	 * which is the time now less this. Keeping the answer here rather than
	 * storing a second countdown means there is one record of when the debt came
	 * due and no way for two to disagree.
	 *
	 * THE SAME SHAPE AS `LowHealthReliefAllowedAt` BELOW, which exists for the
	 * same reason: a rule outside this class needs the timestamp itself and not
	 * only the yes or no that `IsHealthDebtDue` gives.
	 */
	float HealthDebtDueAt() const
	{
		return HealthDebtDueAtSeconds;
	}

	/** Forget when the debt falls due, for a debt that has been settled. */
	void ClearHealthDebtDue();

	/**
	 * What is owed exceeds this character's health now, or does not. Answers for how many seconds it has without a break,
	 * and nought while it does not. Rolling Debt delays The Reckoning's bleeding by it; called at each regeneration step
	 * by `UCataclysmHealthDebt::DrainWhileDebtExceedsHealth`. The owner's Masochist tree edit, 2026-12-21.
	 */
	float NoteHealthDebtExceedsHealth(bool bExceeds);

	/**
	 * Whether health owed counts as missing for this character. `UCataclysmHealthDebt::HealthCounted` is what asks, and
	 * every rule about how low health is asks that. Deficit, 2026-12-21.
	 */
	bool HealthOwedCountsAsMissing() const { return bHealthOwedCountsAsMissing; }

	/**
	 * How much of the debt the health write now running pays, 0 outside `UCataclysmHealthDebt::DrainIfDue`. The health
	 * and the debt fall in two writes, and what counts as missing is the same before and after both.
	 */
	void NoteHealthDebtBeingPaid(float Amount) { HealthDebtPaidByThisWrite = FMath::Max(0.0f, Amount); }
	float HealthDebtBeingPaid() const { return HealthDebtPaidByThisWrite; }

	/**
	 * Push the debt's due time later by `Seconds`, but never further than
	 * `MostAltogether` seconds past where it started. Issue #995.
	 *
	 * THE RUNNING TOTAL IS WHY THIS IS A METHOD RATHER THAN A SECOND CALL TO
	 * `NoteHealthDebtDueIn`. The Masochist's Rolling Debt node extends a debt
	 * once per payment, and the design caps how far one debt may be pushed
	 * ALTOGETHER rather than how far one payment may push it; without a total
	 * kept here, a character paying health costs continuously could hold a debt
	 * off for ever. `ClearHealthDebtDue` resets the total, so the next debt
	 * starts with its whole allowance.
	 *
	 * NOTHING HAPPENS WITH NO DEBT OUTSTANDING, with no world, or once the
	 * allowance is used up. Each is a case where there is nothing to move.
	 *
	 * @return how many seconds the due time really moved, which is zero in
	 *         every case above
	 */
	float ExtendHealthDebtDueBy(float Seconds, float MostAltogether);

	/** How far the current debt has already been pushed out. For tests. */
	float HealthDebtExtensionApplied() const
	{
		return HealthDebtExtensionAppliedSeconds;
	}

	/**
	 * Whether damage this character takes is being turned into Bleeding right
	 * now. Issue #985, the Masochist's The Breaking Point.
	 *
	 * A WINDOW READ WHEN IT IS ASKED FOR, not a timer that fires. The same shape
	 * the stack count beside it uses, and for the same reason: asking is cheap,
	 * a timer per character is one more thing to cancel when one dies, and a
	 * window that has quietly expired answers correctly with no bookkeeping.
	 */
	bool IsConvertingDamageToBleeding() const;

	/**
	 * Whether a new turn of that conversion is allowed to start.
	 *
	 * SEPARATE FROM THE WINDOW ABOVE BECAUSE THE COOLDOWN OUTLASTS IT. The node
	 * says the conversion "cannot happen more than once every 10 seconds" while
	 * one turn of it lasts 3 to 4.2 seconds, so there is a stretch where the
	 * conversion is over and another may not yet begin.
	 */
	bool MayStartDamageConversion() const;

	/**
	 * Begin a turn of the conversion: it runs for `WindowSeconds` and no other
	 * may begin for `CooldownSeconds` from now.
	 *
	 * THE COOLDOWN IS MEASURED FROM THE START AND NOT FROM THE END, which is a
	 * reading of "cannot happen more than once every 10 seconds" rather than
	 * something the sentence settles outright. One occurrence per ten second
	 * period is what that phrase says in ordinary English. At eight points the
	 * window is 4.2 seconds, so it leaves a gap of 5.8.
	 *
	 * NO WORLD MEANS NO CLOCK, so nothing is recorded and no conversion begins.
	 * That is the safe direction, and the same refusal `NoteHealthDebtDueIn`
	 * makes: a window that cannot be timed must not be opened for ever.
	 */
	void NoteDamageConversionStarted(float WindowSeconds, float CooldownSeconds);

	/** When the current conversion ends, in world seconds. For tests. */
	float DamageConversionEndsAt() const
	{
		return DamageToBleedingUntilSeconds;
	}

	/**
	 * Whether this character's health was above half the last time it moved.
	 *
	 * WHAT MAKES A CROSSING TELLABLE FROM A STATE. The Breaking Point triggers on
	 * "dropping below 50% health", which happens once; without a memory of where
	 * health was, every hit taken at 40% would look like the same drop.
	 *
	 * TRUE TO BEGIN WITH, because a character is created at full health and has
	 * therefore not dropped anywhere yet.
	 */
	bool WasAboveHalfHealth() const
	{
		return bWasAboveHalfHealth;
	}

	/** Record where health is now, for the next comparison. */
	void NoteAboveHalfHealth(bool bAbove)
	{
		bWasAboveHalfHealth = bAbove;
	}

	/**
	 * Whether this character's health was above the low threshold the last time
	 * it moved. Issue #1069.
	 *
	 * A SECOND MEMORY AND NOT A REUSE OF THE ONE ABOVE, because the two nodes
	 * watch different lines. The Breaking Point watches half health and Rock
	 * Bottom watches a fifth of it, so a character holding both crosses them at
	 * different moments; one shared record would report the second crossing at
	 * the wrong time or not at all. `UCataclysmLowHealthRelief::HealthShare`
	 * says where this line is.
	 *
	 * TRUE TO BEGIN WITH, for the reason the memory above is: a character is
	 * created at full health and has not dropped anywhere yet.
	 */
	bool WasAboveLowHealth() const
	{
		return bWasAboveLowHealth;
	}

	/** Record where health is now, for the next comparison. */
	void NoteAboveLowHealth(bool bAbove)
	{
		bWasAboveLowHealth = bAbove;
	}

	/**
	 * Whether this character may be given the low health relief now.
	 * Issue #1069.
	 *
	 * ROCK BOTTOM'S "no more than once every 30 seconds", and this is the whole
	 * of what enforces it. The shape is `MayReleaseNova`'s beside it: a
	 * timestamp read when it is asked about rather than a timer that fires.
	 *
	 * NEVER TAKEN IS ALLOWED, so the first crossing of a fight is honoured.
	 * NO WORLD MEANS NO CLOCK AND SO NO RELIEF, which is the safe direction and
	 * the same refusal every other window in this file makes.
	 */
	bool MayTakeLowHealthRelief() const;

	/** Record that it was taken, so the next waits `CooldownSeconds`. */
	void NoteLowHealthReliefTaken(float CooldownSeconds);

	/** When the next one may come, in world seconds. For tests. */
	float LowHealthReliefAllowedAt() const
	{
		return LowHealthReliefNextAllowedSeconds;
	}

	/**
	 * Whether this character may release a nova now. Issue #1050.
	 *
	 * THE MASOCHIST'S Unstable Aura RELEASES ONE "every 5 seconds", and this
	 * is the whole of what enforces the interval. Whether the character is
	 * hurt enough is a condition on the node's own row and is judged by the
	 * stat pipeline instead.
	 *
	 * NEVER RELEASED ONE IS ALLOWED, so the first nova comes as soon as the
	 * character is hurt enough. NO WORLD MEANS NO CLOCK AND SO NO NOVA, which
	 * is the safe direction and the same refusal `MayStartDamageConversion`
	 * makes.
	 */
	bool MayReleaseNova() const;

	/** Record that one was released, so the next waits `IntervalSeconds`. */
	void NoteNovaReleased(float IntervalSeconds);

	/** When the next nova may come, in world seconds. For tests. */
	float NovaAllowedAt() const
	{
		return NovaNextAllowedSeconds;
	}

	/**
	 * Whether Rekindled may keep a minion of this character's whose time has run out, now. The demonic tree rework of
	 * 2026-11-24: "no more than once every 5 seconds". The shape `MayReleaseNova` has: never renewed is allowed, and no
	 * world means no clock and so no renewal.
	 */
	bool MayRenewMinionLifetime() const;

	/** Record that a minion's lifetime was renewed, so the next waits `IntervalSeconds`. */
	void NoteMinionLifetimeRenewed(float IntervalSeconds);

	/**
	 * The waits running for minions this character lost and will summon again.
	 * Issue #1833 group E part 4b. Written by
	 * `UCataclysmSummonSkill::ScheduleResummon`, and public so tests can count
	 * them. A handle whose wait has ended is dropped the next time one is added.
	 */
	TArray<FTimerHandle> PendingResummons;

	/**
	 * The stat saying this character's aura gives the allies inside it the
	 * immunities it gives its caster. Issue #1833 group E part 4c: "Your aura
	 * also applies its effect to all allies within range". A flag: above zero or
	 * not. No gameplay attribute.
	 */
	static const TCHAR* AuraSharesImmunitiesStat;

	/**
	 * `ally_buffs_refused`, a flag held by the character that RECEIVES: above
	 * nought, no buff another character's code gives it reaches it. Ruled
	 * 2026-10-19 (Q3 option a, A1 to A5), for "You cannot benefit from buffs
	 * applied by allies". No gameplay attribute and no base.
	 */
	static const TCHAR* AllyBuffsRefusedStat;

	/**
	 * Whether `Receiver` refuses buffs from allies: it holds
	 * `AllyBuffsRefusedStat` above nought. False for no actor and for one whose
	 * ability system is not this project's.
	 *
	 * THE ONE QUESTION, ASKED OF EACH ALLY BEFORE IT IS GIVEN A BUFF, by every
	 * route that gives another character one: `UCataclysmSharedBuffs::Step`'s
	 * copies, `UCataclysmAuraSkill::HelpAlliesInside` and
	 * `UCataclysmAuraSkill::ShareImmunitiesWithAlliesInside`. Each leaves a
	 * refusing ally out of who should carry the buff, so its own take-back
	 * removes one already held at its next pass. A FUTURE ROUTE GIVING AN ALLY
	 * A BUFF -- A MINION'S, A THRALL'S OR ANY OTHER -- ASKS THIS TOO, ruled
	 * 2026-10-19. A character's own buffs never ask it.
	 */
	static bool RefusesBuffsFromAllies(const AActor* Receiver);

	/**
	 * The immunities other characters' skills have granted this one. Public so
	 * tests can count them. A character with no abilities of its own -- a minion
	 * -- can be immune only through this list.
	 */
	TArray<FCataclysmGrantedImmunity> GrantedImmunities;

	/**
	 * Grant `Kind` from `From` for `Seconds`, or renew it when `From` already
	 * granted it. Lapsed entries are dropped here.
	 */
	void GrantImmunity(FName Kind, const UObject* From, float Seconds);

	/** Take back everything `From` granted. @return how many were taken back. */
	int32 RevokeImmunitiesFrom(const UObject* From);

	/**
	 * Whether a granted immunity that has not lapsed covers `Effect`. An entry
	 * naming `CrowdControl` covers every effect, as it does in a skill's row.
	 */
	bool HasGrantedImmunityTo(const FString& Effect) const;

	/**
	 * The shares auras hold on this character (`FCataclysmAuraShare`). Public so tests can count them. Lapsed entries
	 * stay until the next `HoldAuraShare` or `PruneLapsedAuraShares`, so a character's speed is worked out once more
	 * after its last share lapses (`HoldsAnyAuraShare`).
	 */
	TArray<FCataclysmAuraShare> AuraShares;

	/** Hold `Percent` of `Kind` from `From` for `Seconds`, or renew it when `From` already holds that kind. */
	void HoldAuraShare(ECataclysmAuraShareKind Kind, const UObject* From, float Percent, float Seconds);

	/**
	 * Take back every running share `From` holds: each LAPSES NOW and is pruned at the next refresh, so the
	 * character's speed is worked out once more after it. @return how many were taken back.
	 */
	int32 ReleaseAuraSharesFrom(const UObject* From);

	/**
	 * The largest running share of `Kind`, 0 when none runs. THE LARGEST, NOT THE SUM: two auras of the same kind do
	 * not stack, as a removal of armour takes the larger share (ruled 2026-09-24).
	 */
	float AuraSharePercentNow(ECataclysmAuraShareKind Kind) const;

	/** Whether any share is held, running or lapsed and not yet pruned. */
	bool HoldsAnyAuraShare() const { return AuraShares.Num() > 0; }

	/** Drop the lapsed shares. */
	void PruneLapsedAuraShares();

	/**
	 * End every wait above without summoning anything. This character's death
	 * calls it: ruled 2026-10-02, a death clears the waits, so a summoner that
	 * stands back up gets nothing back from before it fell.
	 *
	 * @return how many waits were still running
	 */
	int32 ClearPendingResummons();

	/**
	 * Nothing Stops It, the Ravager's third choice at 200 points, 2026-12-22: "If your Ultimate is ready and you can pay
	 * for it, a single hit that would kill you uses it at once instead: you are left at 1 health and take no damage for 3
	 * seconds." The first is the flag; the second, below, the 3. Flat, no gameplay attribute and no base.
	 *
	 * THE SAVE IS MADE AT THE HIT, in `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`, AND THE ULTIMATE IS USED
	 * AT THE START OF THE NEXT FRAME, by `ACataclysmPlayerController::UseWhatUsesItselfWhenReady`: a skill started inside
	 * the blow would run while the blow is still being written. It has no clock of its own. The Ultimate's cooldown and
	 * cost are what it waits for.
	 */
	static const TCHAR* LethalHitUsesUltimateStat;

	/**
	 * Colossus Eternal's save, V3b, 2026-11-25: "While above 50% health, a hit that would kill you leaves you at 1 HP
	 * instead." The stat's value is the share of maximum health, in per cent, that health must be above before the blow;
	 * a lethal hit that is not a tick then leaves 1 HP. NO COOLDOWN AND NO WINDOW OF IMMUNITY (ruled 2026-11-25: at 1 HP
	 * the condition no longer holds), and judged BEFORE Nothing Stops It (`LethalHitUsesUltimateStat`), so it never
	 * spends the Ultimate. It raises no event, as that save raises none. A flat stat with no gameplay
	 * attribute, asked with no tags.
	 */
	static const TCHAR* LethalHitSurvivedAboveHealthStat;

	/**
	 * Colossus Eternal's "your increases to Maximum HP count twice", V3b, 2026-11-25: a flag. While it holds, every
	 * increase on `max_health` is entered twice in the list the character's maximum health is worked out from, so 40%
	 * increased becomes 80%; flat additions and "more" multipliers are entered once. Read by
	 * `UCataclysmPlayerClassStats::ApplyTo`, unconditioned and with no tags. No gameplay attribute.
	 */
	static const TCHAR* MaxHealthIncreasesCountTwiceStat;
	static const TCHAR* ImmuneAfterLethalHitSecondsStat;

	/**
	 * The key whose skill is this character's Ultimate and is ready to answer a lethal hit, or `None`. "Your Ultimate" is a
	 * skill made for the Ultimate slot, on whichever key it sits. READY AS `IsReadyToUse` SAYS, WITH THREE DIFFERENCES,
	 * since the use follows a hit and not a press: another skill in use does not matter, because it is ended first; nor do a
	 * stun, a knockdown and a fear, because the sentence has no exception for them; and it is asked as if the character had
	 * 1 health, which is what it has when the Ultimate is used. AN ULTIMATE THAT IS STILL RUNNING IS NOT READY.
	 */
	ECataclysmAbilitySlot UltimateReadyForALethalHit() const;

	/** A lethal hit was stopped by the Ultimate on `Key`: no damage for `ImmuneSeconds`, and the use is owed. */
	void NoteLethalHitStoppedByUltimate(ECataclysmAbilitySlot Key, float ImmuneSeconds);

	/** The key whose Ultimate is still to be used for a hit it stopped, or `None`. */
	ECataclysmAbilitySlot UltimateOwedForALethalHit() const { return UltimateOwedOnKey; }

	/**
	 * Use the owed Ultimate: whatever skill is in use is ended, and the key is pressed by code, so a slot made into a trap
	 * or a gadget does what its press does. The use is paid as every use is. @return whether a press was made
	 */
	bool UseTheUltimateOwed(const FVector* AimAt = nullptr);

	/** Whether the Ultimate is being asked about, or used, for a lethal hit now. An Ultimate reads it as it starts. */
	bool IsUltimateForALethalHit() const { return bAskedForALethalHit || bUsedForALethalHit; }

	/** Whether it is being used for one now. Its cost was asked at the hit and is not asked again. */
	bool IsUltimateUsedForALethalHit() const { return bUsedForALethalHit; }

	/** End every skill in use: a swing as `CancelTheSwingInUse` does, and each skill whose whole run keeps others waiting. */
	void EndSkillsInUse();

	/**
	 * The Last Bastion's three figures, the War trees' engine slice E3 (2026-11-27): "When you block an attack that would
	 * have killed you, instead survive at 1 HP, gain 100 Fervour, and become immune to damage for 2 seconds. Can only
	 * trigger once every 120 seconds." The first is the 120, and above zero means the save is held; the second is the 2;
	 * the third the 100. A blocked blow, not a tick, judged before Nothing Stops It, with a clock of its own.
	 */
	static const TCHAR* BlockedLethalHitSurvivedEverySecondsStat;
	static const TCHAR* ImmuneAfterBlockedLethalHitSecondsStat;
	static const TCHAR* FervourOnBlockedLethalHitSurvivedStat;

	/** Whether a blocked lethal hit may be survived now. Never survived one is allowed; no world means no. */
	bool MaySurviveBlockedLethalHit() const;

	/** Record that a blocked lethal hit was survived: the next waits `IntervalSeconds`, immune for `ImmuneSeconds`. */
	void NoteBlockedLethalHitSurvived(float IntervalSeconds, float ImmuneSeconds);

	/**
	 * Whether this character's no-damage window is open: all damage, ticks
	 * included, emptied in `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`.
	 * Opened by a survived lethal hit and, since issue #1833 group E part 2, by
	 * `GrantDamageImmunity`. Named `IsImmuneAfterLethalHit` until then.
	 */
	bool IsDamageImmune() const;

	/**
	 * Open the no-damage window for `Seconds` from now, or keep it open to its
	 * later end if it already runs longer. Issue #1833 group E part 2, ruled
	 * 2026-10-02: "Archon's Aegis (6-Piece Bonus): When you block an attack, you
	 * become immune to all damage for 3 seconds. (10s cd)". The same window a
	 * survived lethal hit opens, because the two mean the same thing: all
	 * damage, until a time.
	 */
	void GrantDamageImmunity(float Seconds);

	/**
	 * The three figures of A REPRIEVE FROM A LETHAL BLOW THAT ENDS IN DEATH UNLESS A KILL IS MADE. Ruled 2026-10-17
	 * and 2026-10-18 by the coordinating session, for "Demon King's Regalia (10-Piece Bonus): If you would be killed
	 * during Demonic Rage, instead gain 100% crit chance and crit multiplier and become immune to all damage for 3
	 * seconds. Killing a Rare or higher enemy instanly heals you to full, failing to results in your death".
	 *
	 * - `LethalHitReprieveEverySecondsStat`: above nought, a lethal blow may be reprieved, and the next reprieve waits
	 *   this long. Its row is scaled by its own stacks on the Demonic Rage's event and length, so it is held only while
	 *   the Rage is, and at the Rage's length it reprieves at most once a Rage (Q2).
	 * - `LethalHitReprieveSecondsStat`: the seconds of the no-damage window a reprieve opens, which are also the
	 *   seconds the wearer has to make the kill.
	 * - `LethalHitReprieveKillRarityStat`: at one or more, the reprieve ends in death at those seconds' end unless the
	 *   wearer has killed an enemy whose rarity rung (`game/Data/EnemyRarities.csv`, Elite is 1) is at least this.
	 *   Rounded to a whole rung. At nought there is no sentence, so a wearer without the row is never sentenced.
	 *
	 * A SEPARATE PAIR FROM NOTHING STOPS IT'S, ruled 2026-10-18 (Q6): a row on its stat would add to its figure. Asked by
	 * `PostGameplayEffectExecute` after Nothing Stops It, so that save, which risks no death, is spent first. All three flat, with no gameplay attribute and no base, on
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. `tools/generate_datatables.py` holds the same names in
	 * `LETHAL_HIT_REPRIEVE_STATS`.
	 */
	static const TCHAR* LethalHitReprieveEverySecondsStat;
	static const TCHAR* LethalHitReprieveSecondsStat;
	static const TCHAR* LethalHitReprieveKillRarityStat;

	/** One of the three figures above, asked with no tags and the character's state now. Nought when none is held. */
	float LethalHitReprieveFigure(const TCHAR* Stat) const;

	/**
	 * Whether a blow that would kill this character may be reprieved now: the interval above is held, and its clock
	 * allows. Never reprieved is allowed. No world means no reprieve.
	 */
	bool MayReprieveLethalHit() const;

	/**
	 * Record a reprieve just given: the clock waits the interval, the no-damage window opens for the seconds (or
	 * stays open to a later end), the death sentence begins when the rarity figure asks for one, and
	 * `lethal_hit_reprieved` is raised, the event rows granting the critical strike for those seconds hang on.
	 *
	 * THE EVENT IS AN ORDINARY `ActOnEvent`, SO IT IS DROPPED WHEN THIS CHARACTER IS ALREADY INSIDE ONE: a blow its
	 * own row deals it while that row acts is reprieved with no critical strike rows granted.
	 */
	void NoteLethalHitReprieved();

	/** Whether a death sentence is running: a reprieve's seconds have not ended and no qualifying kill has lifted it. */
	bool IsUnderDeathSentence() const;

	/** The rung a kill must reach to lift the running sentence, or nought when none runs. For tests. */
	int32 DeathSentenceLiftedByRarity() const;

	/**
	 * A kill credited to this character, heard while a sentence runs. When `Slain` is an enemy creature whose rarity
	 * rung is at least the sentence's, the sentence is lifted and health is healed to full through
	 * `UCataclysmRegeneration::TopUp`, the ordinary heal, so a healing ceiling still holds. The no-damage window and
	 * any critical strike stacks run on to their own end (Q4). Called by `ACataclysmPlayerCharacter::OnSomethingDied`
	 * for exactly the kills that raise `kill`.
	 *
	 * @return whether this kill lifted a sentence
	 */
	bool NoteKillUnderDeathSentence(const AActor* Slain);

	/**
	 * Carry out a sentence whose seconds have ended: health written to nought, a write whose own death notice
	 * (`UCataclysmVitalAttributeSet::PostAttributeBaseChange`) runs the avatar's `HandleDeath`, once. No blow is dealt, so no save in
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` is asked (Q3, "the death is final"). Called from
	 * `ACataclysmCharacterBase::RegenerationStep`, so the death lands up to a quarter of a second after the window
	 * ends. A test moves the world's clock and calls this directly.
	 *
	 * @return whether a sentence fell due and the death was made
	 */
	bool CarryOutDueDeathSentence();

	/**
	 * The two figures of a worn row by which A HIT MAY MAKE ITS WEARER IMMUNE TO THAT HIT'S DAMAGE TYPE FOR A TIME.
	 * Ruled 2026-10-12 under the owner's delegation, for "Shard of Anarchy (6-Piece Bonus): When you take damage,
	 * you have a 10% chance to become immune to the damage type that hit you for 5 seconds". The first is the
	 * chance in percent, the 10; the second is the seconds, the 5. Both flat, neither with a gameplay attribute or
	 * a base, and both on `UCataclysmPlayerClassStats::StatsWithNoAttribute()`. A character holding only one of the
	 * two opens nothing. `tools/generate_datatables.py` holds the same names in
	 * `DAMAGE_TYPE_IMMUNITY_ON_HIT_STATS`. See `RollDamageTypeImmunityOnHit`.
	 */
	static const TCHAR* DamageTypeImmunityOnHitChanceStat;
	static const TCHAR* DamageTypeImmunityOnHitSecondsStat;

	/**
	 * Roll this character's chance to become immune to `DamageType`, and open that type's window when the roll
	 * succeeds. Ruled 2026-10-12. Asks the two stats above with no tags; a chance or a time of nought or less opens
	 * nothing, and so does no type.
	 *
	 * CALLED FOR A HIT THAT HAS ALREADY BEEN TAKEN, by `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` once
	 * the blow's health is written: a hit and not a damage over time tick, not evaded, of a type, that dealt
	 * something to health or to a pool that absorbs, and left its wearer alive. So the hit that rolls is taken in
	 * full, and the window covers what comes after it.
	 *
	 * A CHANCE OF 100 OR MORE IS NOT ROLLED, so a stated 100 never fails. Issue #2201: the roll is drawn from 0 to
	 * 100 and can be exactly 100. A chance below 100 succeeds on a roll strictly below it.
	 * `Cataclysm.DamageTypeImmunityRoll` pins the roll for tests.
	 *
	 * @return whether a window was opened or kept open
	 */
	bool RollDamageTypeImmunityOnHit(FName DamageType);

	/**
	 * Open the window against `DamageType` for `Seconds` from now, or keep it open to its later end if it already
	 * runs longer. Ruled 2026-10-12: one window a type, never shortened, and windows for different types run side
	 * by side. No type, or no seconds, opens nothing. Lapsed windows are dropped here.
	 */
	void GrantDamageTypeImmunity(FName DamageType, float Seconds);

	/**
	 * Whether this character's window against `DamageType` is open. Read by
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` at the three places `IsDamageImmune` is read, so a
	 * blow or a tick of that type is emptied exactly as the no-damage window empties one. False for no type: a blow
	 * with no type is never refused by this.
	 *
	 * ENDED BY TIME AND BY `ClearWhatDeathEnds`, as the no-damage window is. Not ended by the gear coming off, by
	 * leaving combat or by a new dungeon floor.
	 */
	bool IsImmuneToDamageType(FName DamageType) const;

	/** The seconds left of the window against `DamageType`, or nought. For an interface and for tests. */
	float DamageTypeImmunitySecondsLeft(FName DamageType) const;

	/**
	 * The damage types whose window is open now. For `UCataclysmCombatOverlay::DamageTypeImmunityTextFor`, which
	 * names each above the player's bars, and for tests. Ruled 2026-10-12.
	 *
	 * IN THE ORDER OF `UCataclysmItemModifiers::DamageTypeNames`, War first and Void last, which is the order the
	 * character sheet lists the resistances in. A map's own order is the order its entries were added in, so a text
	 * built from it would change places as windows opened and ended. A type that is not one of those eight comes
	 * after them, in the order of its name; no blow carries such a type today.
	 */
	TArray<FName> DamageTypesImmuneTo() const;

	/**
	 * Follow Through's clock, and the one repeat it is waiting to make. Issue
	 * #1515, `Ravager_keystone_b_kB`: "Killing an enemy with a melee attack
	 * immediately repeats that attack at no cost, no more than once every 3
	 * seconds." `UCataclysmFollowThrough` is what reads and writes these.
	 *
	 * The clock's shape is `MayReleaseNova`'s: never repeated is allowed,
	 * and no world means no clock and so no repeat.
	 */
	bool MayFollowThrough() const;

	/** Record a repeat about to be made, so the next waits `IntervalSeconds`.
	 *  Answers what the clock held before, so a repeat that then fails to start
	 *  can put it back: the clock is spent only by a repeat that happens. */
	float NoteFollowedThrough(float IntervalSeconds);

	/** Put the clock back to a value `NoteFollowedThrough` answered. */
	void RestoreFollowThroughClock(float NextAllowedSeconds)
	{
		FollowThroughNextAllowedSeconds = NextAllowedSeconds;
	}

	/** Seconds until another repeat is allowed; 0 when one is allowed now. */
	float FollowThroughSecondsLeft() const;

	/** The killing skill a repeat waits to make, and the world time it gives up
	 *  at. Set by a melee kill, taken when the killing use has ended. */
	void NotePendingFollowThrough(FGameplayAbilitySpecHandle Handle, float UntilSeconds)
	{
		PendingFollowThroughHandle = Handle;
		PendingFollowThroughUntilSeconds = UntilSeconds;
	}
	FGameplayAbilitySpecHandle PendingFollowThrough() const
	{
		return PendingFollowThroughHandle;
	}
	float PendingFollowThroughUntil() const { return PendingFollowThroughUntilSeconds; }
	void ClearPendingFollowThrough()
	{
		PendingFollowThroughHandle = FGameplayAbilitySpecHandle();
		PendingFollowThroughUntilSeconds = -1.0f;
	}

	/**
	 * Shoulder Through's once-a-second-per-enemy limit. Issue #1515, ruled
	 * 2026-09-25: walking into a crowd must not push and strike on every frame.
	 * Each enemy is kept by a weak pointer, so one that died leaves nothing
	 * behind, and entries for enemies that are gone are dropped when a new one
	 * is noted.
	 */
	bool MayShoulderThrough(const AActor* Enemy) const;
	void NoteShoulderedThrough(const AActor* Enemy, float UntilSeconds);

	/**
	 * Sacrificial Ward's figure: the seconds between wards, above zero meaning
	 * the keystone is held. Issue #1515, `Ritualist_keystone_c_kC`: "Damage that
	 * would break your Energy Shield instead destroys the minion with the least
	 * health remaining, no more than once every 3 seconds."
	 */
	static const TCHAR* ShieldBreakDestroysMinionEverySecondsStat;

	/**
	 * Whether a minion may be spent for the shield now. The shape is
	 * `MayReleaseNova`'s: never spent one is allowed, and no world means no
	 * clock and so no ward.
	 */
	bool MaySpendMinionForShield() const;

	/** Record that one was spent, so the next waits `IntervalSeconds`. */
	void NoteMinionSpentForShield(float IntervalSeconds);

	/** When a minion may next be spent for the shield, in world seconds. For tests. */
	float ShieldWardAllowedAt() const
	{
		return ShieldWardNextAllowedSeconds;
	}

	/**
	 * Record that an enemy is standing inside this character's Fervour decay
	 * radius right now. Issue #1515.
	 *
	 * THE OTHER TIMESTAMPS IN THIS FILE ANSWER "MAY I ACT AGAIN YET"; THIS ONE
	 * ANSWERS "WHEN WAS I LAST IN CONTACT". `Ravager_basic_spine_000` reads
	 * "Fervour decays at 5 per second after 3 seconds with no enemy within 4
	 * metres, so losing contact is what empties it rather than a timer" -- so
	 * what has to be remembered is the last moment contact HELD, not the last
	 * moment something fired.
	 *
	 * RECORDED EVERY STEP CONTACT HOLDS, so the three seconds are counted from
	 * the last such moment and an enemy re-entering the radius resets them
	 * rather than shortening them. A character that keeps stepping in and out
	 * of reach never decays, which is what "losing contact is what empties it"
	 * means.
	 */
	void NoteEnemyInReach();

	/**
	 * Whether this character has been out of contact for at least that long.
	 * Issue #1515.
	 *
	 * NEVER IN CONTACT COUNTS AS OUT OF CONTACT, which is the opposite choice
	 * from `MayReleaseNova` above and is deliberate. That one asks whether an
	 * interval has elapsed since an event, so never having had the event means
	 * nothing to wait for. This asks whether contact has lapsed, and a
	 * character that never had contact has no contact now. The node's sentence
	 * is about holding contact rather than about an event recurring.
	 *
	 * NO WORLD MEANS NO CLOCK AND SO NO DECAY, the safe direction and the same
	 * refusal every other window in this file makes.
	 */
	bool OutOfContactFor(float Seconds) const;

	/** When contact last held, in world seconds; negative if never. For tests. */
	float EnemyLastInReachAt() const
	{
		return EnemyLastInReachSeconds;
	}

	/**
	 * Whether this character's aura may apply again now. Issue #1057.
	 *
	 * THE MASOCHIST'S Beacon of Despair APPLIES A DEBUFF "every 3 seconds", and
	 * this is the whole of what enforces the interval. Whether the character
	 * holds the node at all is decided by its stat being above zero, which
	 * `UCataclysmContagion::AuraStep` asks first.
	 *
	 * SEPARATE FROM THE NOVA'S CLOCK, because the two intervals differ and one
	 * character may hold both nodes. Everything else about it is the same,
	 * including that never having pulsed is allowed and that no world means no
	 * clock and so no pulse.
	 */
	bool MayApplyAura() const;

	/** Record that it applied, so the next waits `IntervalSeconds`. */
	void NoteAuraApplied(float IntervalSeconds);

	/** When the next aura pulse may come, in world seconds. For tests. */
	float AuraAllowedAt() const
	{
		return AuraNextAllowedSeconds;
	}

	/**
	 * How many stacks of a kind this character is holding. Issue #1002.
	 *
	 * THE WINDOW IS APPLIED WHEN THE COUNT IS ASKED FOR rather than when it
	 * would expire, which is why a stack needs no timer at all. The same shape
	 * `DisplacementsInWindow` above uses and for the same reason: asking does
	 * not reset anything, and nothing has to be cancelled when a character dies.
	 *
	 * `UCataclysmStacks::Held` IS WHAT CALLERS SHOULD USE. It knows each kind's
	 * own window; this takes the window as an argument so that the component
	 * does not have to.
	 */
	int32 StacksHeld(ECataclysmStackKind Kind, float WindowSeconds) const;

	/**
	 * Grant one stack of a kind, capped, and refresh the whole lot's expiry.
	 *
	 * ONE EXPIRY FOR ALL STACKS OF A KIND, NOT ONE PER STACK. Path of Exile's
	 * charges work this way -- gaining one resets the duration of all of them --
	 * and the design states no rule, so it is read off the genre. It is also far
	 * easier for a player to reason about than a queue.
	 *
	 * A LAPSED COUNT RESTARTS AT ONE rather than continuing. A character that
	 * let its stacks run out and then earned another has one, not six.
	 *
	 * A CAP OF ZERO OR LESS GRANTS NOTHING, REMOVES NOTHING, AND LOGS A WARNING.
	 * Issue #1534. Infernal Brand once passed a cap of zero meaning "clear the
	 * count"; this function read it as "grant nothing", as it always had, and
	 * returned without a word. The count stayed at five and the brand exploded
	 * on every hit after the fifth. The warning is what stops the two readings
	 * disagreeing in silence again. To remove stacks, call `ClearStacks`.
	 *
	 * @param ExtraWindowSeconds  how much longer than `WindowSeconds` the whole
	 *        count lasts from this grant, decided at the grant and kept with it
	 *        until the next one. Nought for every kind but one: Carnivore's
	 *        Carnage, whose "each stack lasts 1 second longer for every 10
	 *        Fervour you hold" (approved by the project owner on 2026-11-24) is
	 *        read when a stack arrives, by `UCataclysmStacks::CarnageExtraSeconds`.
	 *        Decided here rather than when the count is asked, because the
	 *        count is asked from inside `CurrentConditions`, where asking the
	 *        pipeline again would re-enter it.
	 */
	void GrantStack(ECataclysmStackKind Kind, float WindowSeconds, int32 Cap,
					float ExtraWindowSeconds = 0.0f);

	/**
	 * Remove every stack of a kind, as if none had ever been granted.
	 * Issue #1534.
	 *
	 * REMOVES EVERY STACK, AND `SpendStack` BELOW REMOVES ONE. Those two are
	 * the whole of removal: `GrantStack` never removes anything, whatever it
	 * is passed, and otherwise a stack leaves only when its window runs out.
	 *
	 * THIS COMMENT READ "THE ONLY WAY TO REMOVE STACKS" UNTIL ISSUE #1720,
	 * and it was true when written. It is recorded rather than deleted because
	 * the sentence is quoted in the pull request that added the other one.
	 *
	 * A FUNCTION OF ITS OWN RATHER THAN A CAP OF ZERO MEANING "CLEAR". That
	 * would have made the one wrong call right, but every grant passes
	 * `UCataclysmStacks::CapFor` or `CapForOn`, and `CapFor` answers zero for a
	 * kind it does not know, on purpose, so that such a kind "grants nothing
	 * rather than growing without bound". Under that reading every grant of such
	 * a kind would silently empty it instead: the same disagreement between a
	 * caller and this component, moved somewhere else.
	 *
	 * NEEDS NO CLOCK, unlike a grant. The count and its timestamp go back to the
	 * zeros every character starts with.
	 */
	void ClearStacks(ECataclysmStackKind Kind);

	/**
	 * Remove ONE stack of a kind, leaving the rest and their expiry alone.
	 *
	 * THE SECOND WAY TO REMOVE STACKS, AND THE FIRST THAT LEAVES ANY. Issue
	 * #1720. `ClearStacks` above is all or nothing, and its own comment calls
	 * itself "THE ONLY WAY TO REMOVE STACKS" because until now it was. A row in
	 * `game/Data/StatusEffects.csv` wants the other half: Touch of Nothing says
	 * "When a player gains a buff, a stack of this debuff is consumed to negate
	 * that buff completely", which spends one and keeps the others.
	 *
	 * IT DOES NOT MOVE THE EXPIRY, AND THAT IS THE DECISION IN IT. `GrantStack`
	 * refreshes the whole lot because gaining one does; spending one is not
	 * gaining one, so the stacks that remain go on expiring when they always
	 * would have. Read off the genre for the same reason the refresh rule was:
	 * Path of Exile refreshes a charge's duration when a charge is GAINED and
	 * not when one is spent, so spending cannot be used to hold a count open for
	 * ever. `docs/DECISIONS.md` carries the source for the refresh half.
	 *
	 * IT TAKES THE WINDOW FOR THE REASON `StacksHeld` DOES: this component does
	 * not know any kind's window, and spending from a count that has already
	 * lapsed must take nothing rather than take one off a number nobody can
	 * still see. `UCataclysmStacks::Spend` is what callers should use; it knows
	 * the kind's own window.
	 *
	 * SPENDING FROM NOTHING IS AN ORDINARY ANSWER AND NOT A MISTAKE, so it is
	 * reported and not warned about. A cap of zero makes `GrantStack` log a
	 * warning because only a caller error produces one; a debuff whose stacks
	 * ran out before the player gained a buff is the mechanic working. A warning
	 * there would fire on ordinary play.
	 *
	 * @param WindowSeconds  how long this kind's stacks last, so that a lapsed
	 *                       count is spent from rather than a stale field
	 * @return whether a stack was actually taken. False when the character held
	 *         none, when the count had already lapsed, and when there is no
	 *         world to time it against. **A caller that ignores this will treat
	 *         a debuff that has run out as though it had just absorbed
	 *         something**, which is exactly the silent disagreement between a
	 *         caller and this component that issue #1534 was.
	 */
	bool SpendStack(ECataclysmStackKind Kind, float WindowSeconds);

	/** Notes that Touch of Nothing refused a buff just now, for the "Negated" line. Issue #1722. */
	void NoteBuffNegated();

	/**
	 * Whether Touch of Nothing refuses this worn or set row's timed grant: never for a drawback's
	 * (`FCataclysmPoolAction::bFromADrawback`), and otherwise when a stack is held, which is then spent.
	 * Asked just before each grant the project owner's "Buffs + gear procs" names. Issue #1722.
	 */
	bool RefusedByTouchOfNothing(const FCataclysmPoolAction& Action);

	/** Seconds since Touch of Nothing last refused a buff here, or negative if it never has. Issue #1722. */
	float SecondsSinceBuffNegated() const;


	/**
	 * Clear everything temporary on this character, because it died and is
	 * standing back up. Issues #1535 and #1013.
	 *
	 * THE PROJECT OWNER'S RULING OF 2026-09-10, which `docs/DECISIONS.md`
	 * records: the passive tree, equipment, and anything that says it is
	 * permanent keep working, and every temporary buff, debuff and stack is
	 * cleared. Stacks earned through a passive node go with the rest -- the node
	 * stays and they build again from zero -- and so does the health debt, for
	 * every character, The Reckoning included.
	 *
	 * ALL OF IT IS HELD ON THIS COMPONENT, which for a player is on the player
	 * state and so survives the death. That is why none of it went away before.
	 *
	 * WHAT IT CLEARS:
	 *
	 *   running self buffs    ended through their own `EndAbility`, which takes
	 *                         the bonus back and stops their repeating timers
	 *   timed effects         every gameplay effect with a duration: damage over
	 *                         time, curses, a stun and the stun immunity after
	 *                         it, a pin, a resistance cut, the untargetable
	 *                         window, and a skill's cooldown
	 *   stacks                every kind, through `ClearStacks`, so a kind added
	 *                         later is cleared with no change here
	 *   the health debt       what is owed and when it falls due
	 *   recent-event windows  the seconds after a health cost, The Breaking
	 *                         Point's conversion, and the
	 *                         count that halves a second knockback
	 *   a node's own wait     The Breaking Point's and Rock Bottom's cooldowns
	 *                         and the intervals of the Unstable Aura's nova and
	 *                         Beacon of Despair
	 *   leech not yet paid    it would otherwise pay out after the respawn
	 *
	 * BOTH KINDS OF COOLDOWN ARE THE PROJECT OWNER'S ANSWER OF 2026-09-10, which
	 * `docs/DECISIONS.md` records beside the ruling above.
	 *
	 * WHAT IT KEEPS, AND WHY:
	 *
	 *   the stat line         class, gear, and spent passive and attribute
	 *                         points. None of it is a gameplay effect: it is
	 *                         written as attribute values and `StatInputs`,
	 *                         which nothing here touches
	 *   running auras         the owner's answer of the same day. An aura's
	 *                         damage bonus goes to allies and never to the one
	 *                         casting it; an aura whose row states
	 *                         `HealthFromHitTaken` also gives its caster health
	 *                         when the caster is hit, and is kept like the rest
	 *   every other skill     one that is not a self buff leaves nothing on its
	 *                         caster for a respawn to clear. A sword Buried Fire
	 *                         left in the ground is not handled here: it comes
	 *                         back at the moment of death, in
	 *                         `UCataclysmSkillEffects::MarkDead`, and its burning
	 *                         ground stays
	 *
	 * NOTHING THAT LASTS ONLY FOR A DUNGEON IS CLEARED HERE, AND THE REASON HAS
	 * CHANGED. This said "BECAUSE NONE OF IT IS BUILT ... all five exist only as
	 * rows in `game/Data/`", which was true when it was written and is not now.
	 * The ruling of 2026-09-10 ends five such effects at a death -- Blood Price,
	 * Wasting Sickness, The Nihil's Embrace and two 10-piece set bonuses -- and
	 * two of the five have since been built.
	 *
	 * NEITHER IS BUILT AS A TIMED EFFECT, WHICH IS WHY NEITHER IS CLEARED HERE.
	 * The rule this function states still holds: one built as a timed effect is
	 * cleared here with no change, and one built any other way has to be added.
	 * Both of these are the second kind. Their reductions are recorded stat
	 * modifiers held by `ACataclysmDungeonGameMode` and written through
	 * `SetDungeonStatModifiers`, which this function does not touch.
	 *
	 * BOTH CLEAR AT THE PLAYER'S DEATH, EACH IN ITS OWN DEATH LISTENER ON
	 * `ACataclysmDungeonGameMode`, at the moment of death rather than here.
	 * `NoteDeathForWastingSickness` empties that row's stacks, and
	 * `NoteDeathForNihilsEmbrace` gives back every point of resistance the walk
	 * has cost and ends a boss kill's timed reward, since issue #1795. Both apply
	 * at once rather than on the next beat, because
	 * `ACataclysmPlayerCharacter::Revive` refills the vitals by reading the
	 * maximums, and so nothing of either is still on the player when this runs.
	 *
	 * THE ROW NAMED "WITHERING TOUCH" HERE UNTIL 2026-09-13 IS NOW WASTING
	 * SICKNESS, on the dungeon side only. `game/Data/EnemyModifiers.csv` still
	 * holds an enemy modifier called Withering Touch, describing a different
	 * effect, so the old name now points at the wrong table.
	 *
	 * `ACataclysmPlayerCharacter::Revive` IS THE ONE CALLER, and it calls this
	 * before it refills the vitals, so an effect that lowered a maximum is gone
	 * before the maximum is read.
	 */
	FCataclysmWhatDeathEnded ClearWhatDeathEnds();

	/**
	 * Ends every running timed self buff (`UCataclysmSelfBuffSkill`) and every running aura (`UCataclysmAuraSkill`) this
	 * character has, each cancelled so that its own `EndAbility` runs: a self buff takes its bonus back and stops its
	 * timers, and an aura gives back the mana or health it reserves. Issue #3201 (2026-12-09), the action `end_buffs`,
	 * for "When your health falls below 50%, all your buffs are removed. (1 minute cd)"; the owner said "time self
	 * buffs too".
	 *
	 * NOTHING ELSE. Skill cooldowns and charges, every other timed gameplay effect, a row's own stacks (the Demon King's
	 * Regalia's among them), ailments and statuses on the character, its minions, gadgets and traps, and anything on
	 * another character are left as they were.
	 *
	 * @return how many were ended, self buffs and auras together
	 */
	int32 EndRunningBuffs();

	/**
	 * Cancels every running ability whose instance is a `SkillClass`, collected first and cancelled after, because
	 * cancelling changes the list being walked. `ClearWhatDeathEnds` and `EndRunningBuffs` share it.
	 *
	 * @return how many were cancelled
	 */
	int32 EndRunningAbilitiesOf(const UClass* SkillClass);

	/**
	 * `class_resource_generation`: how fast this character's class resource is GAINED, as a percent of normal,
	 * based at 100. Ruled 2026-10-07 for two sentences: "Your class resource generates 20%-40% faster" and "Your
	 * class resource generates 30%-50% slower", each an `increased` line on it.
	 *
	 * NO GAMEPLAY ATTRIBUTE. It is asked at the moment of each gain, by `ClassResourceGainScaled`, with no tags:
	 * a generation rate is the character's and not a skill's. Its base is put on a player by
	 * `UCataclysmPlayerClassStats::EngineSuppliedBases`; both rows are `increased`, so with no base under them the
	 * stat would resolve to nought and nothing would ever be gained.
	 */
	static const TCHAR* ClassResourceGenerationStat;

	/** `ClassResourceGenerationStat`'s base: a class resource is gained at its stated rate. */
	static constexpr float NormalClassResourceGeneration = 100.0f;

	/**
	 * A change to the class resource pool, scaled by `ClassResourceGenerationStat` WHEN IT IS A GAIN.
	 *
	 * A positive change answers change x stat / 100, never below nought. A change of nought or less is answered
	 * as it came: a loss, a spend and a decay are not generation, and neither sentence speaks of them.
	 *
	 * BEFORE THE CALLER'S CLAMP TO THE MAXIMUM, never after it, so a faster gain still stops at the maximum.
	 *
	 * CALLED WHERE THE POOL IS FILLED: the seven writes in `UCataclysmFervour` that gain, and `ApplyPoolAction`
	 * for a row that grants class resource. It lives here, and not on `UCataclysmFervour`, because this
	 * component's own .cpp calls it and does not include that header, while `CataclysmFervour.cpp` already
	 * includes this one.
	 *
	 * A null component, or one that is not this project's subclass, answers the change as it came.
	 */
	static float ClassResourceGainScaled(const UAbilitySystemComponent* AbilitySystem, float Change);

	/**
	 * The three stats that give allies this character's damage buffs. Issue
	 * #1833 group E part 4a, ruled 2026-10-02. Read by
	 * `UCataclysmSharedBuffs::Step`; none has a gameplay attribute. Two are a
	 * reach in metres, the third a More damage in points.
	 */
	static const TCHAR* SelfBuffSharedWithinMetresStat;
	static const TCHAR* SupportBuffSharedWithinMetresStat;
	static const TCHAR* NearbyAlliesMoreDamageStat;

	/**
	 * The copies of this character's buffs its allies carry now. Written only by
	 * `UCataclysmSharedBuffs`, and public so tests can count them.
	 */
	TArray<FCataclysmSharedBuffCopy> SharedBuffCopies;

	/**
	 * Record that this character has just used a skill carrying
	 * `Keyword.Charge`. Issue #1826.
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::CommitAndBegin` AND NOWHERE ELSE,
	 * which is where every one of the eight skill shapes and the basic attack
	 * pass through, and where the skill's own tags are in hand. Whether the
	 * tag is present is decided there, because that is where it can be read.
	 *
	 * AFTER THE COST AND THE COOLDOWN HAVE BEEN PAID, because that is where
	 * the caller sits. A press the cost refused opens no window, which is what
	 * "after using a charge skill" means.
	 */
	void NoteChargeSkillUsed();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceChargeSkillUsed() const;

	/**
	 * Record that this character has just used its basic attack. Issue #1826.
	 *
	 * CALLED FROM THE SAME PLACE AS THE STAMP ABOVE, and the slot rather than
	 * a tag is what decides: the basic attack is built from the weapon base by
	 * `UCataclysmWeaponSkills::BasicAttackFor` rather than authored as a row,
	 * so it carries no designed tag to read.
	 */
	void NoteBasicAttackUsed();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceBasicAttackUsed() const;

	/**
	 * Record that this character has just blocked a blow. Issue #1826.
	 *
	 * CALLED FROM THE DAMAGE BRANCH OF
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`, which is where a
	 * resolved hit's outcome is in hand.
	 *
	 * A BLOCK THAT LEFT NOTHING TO TAKE STILL COUNTS: a block that reduced the
	 * blow to nothing opens this window, because the row says "blocking an
	 * attack" and says nothing about what got through.
	 *
	 * This form carries nobody and nothing; the one below is what a resolved blow
	 * calls.
	 */
	void NoteBlocked();

	/**
	 * The same, naming the attacker whose blow was blocked and what the block
	 * removed from it, which `block` then carries as its other character and its
	 * amount. Issue #1833 group E part 3: "Reflect 20%-100% of damage blocked
	 * back at attackers".
	 */
	void NoteBlocked(const AActor* Attacker, float DamageBlocked);

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceBlocked() const;

	/**
	 * The largest amount a block of this character's took off an attack in the last `Seconds`, or nought. Shield Bash's
	 * bonus (`FCataclysmSkillShapeParams::BlockedDamageWithinSeconds`, ruled 2026-12-23): THE LARGEST and not the last, so an
	 * imp's scratch does not wipe out the slam blocked just before it, and not the sum, which among twenty enemies would be
	 * more than the bash itself. The bash does not use it up.
	 */
	float DamageBlockedWithin(float Seconds) const;

	/**
	 * Record that this character has just used a skill carrying `Type.Summon`.
	 * Issue #1815.
	 *
	 * CALLED FROM `UCataclysmSkillTemplate::CommitAndBegin`, beside the
	 * charge-skill stamp and for the same reasons: it is where every skill
	 * shape passes and where the skill's own tags are in hand, and it is past
	 * the commit, so a press the cost refused records nothing.
	 *
	 * `Type.Summon` RATHER THAN `Keyword.Summon`, which is the ruling issue
	 * #1824 records: three of the five skills carrying the keyword command
	 * creatures that already exist rather than creating one.
	 */
	void NoteSummonUsed();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceSummonUsed() const;

	/**
	 * Record that this character has just evaded a blow. Issue #1815.
	 *
	 * CALLED FROM THE SAME BRANCH AS THE BLOCK STAMP, which is where a
	 * resolved hit's outcome is in hand.
	 *
	 * AN EVADED BLOW DEALS NOTHING, and still opens this window.
	 *
	 * This form carries nobody and no tags, so a `dodge` row with Required Tags
	 * does not act on it; the one below is what a resolved blow calls.
	 */
	void NoteEvaded();

	/**
	 * The same, naming the attacker whose blow was evaded and saying whether
	 * that blow was melee. Ruled 2026-10-07 for "When you evade a ranged attack,
	 * throw an attack dealing 20-70% of your attack damage at that enemy".
	 *
	 * `dodge` THEN CARRIES THE ATTACKER AS ITS OTHER CHARACTER AND ONE TAG:
	 * `Type.Melee` when the blow was melee and `Type.Ranged` when it was not.
	 * The ruling is that "ranged" is any attack that is not melee, spells
	 * included, so there is no third answer and a blow never carries both. A
	 * row says which it wants with Required Tags; a row that states none acts on
	 * every evaded blow, as it did before the event carried tags.
	 *
	 * @param Attacker  whoever `UCataclysmCombatEvents::AttackerOf` names for
	 *                  the blow: its instigator, or for a minion's blow the
	 *                  minion, or the summoner when it holds Conduit. May be
	 *                  null, and the event then carries no character.
	 * @param bMelee    whether the evaded blow carried `Type.Melee`
	 */
	void NoteEvaded(const AActor* Attacker, bool bMelee);

	/**
	 * A gadget of this player's evaded a blow with the player's own evasion, so the player evaded it: Mechanical Familiar,
	 * "A hit that one of them evades counts as one you evaded, no more than once a second" (2026-12-21). `NoteEvaded` for it,
	 * so everything that answers an evaded hit answers this one, the drawbacks that answer one included.
	 *
	 * ONE SECOND FOR ALL OF THIS PLAYER'S GADGETS TOGETHER, a judgement: the sentence counts what the player evaded. THE
	 * PLAYER'S OWN EVADES ARE NOT HELD BACK BY IT AND DO NOT START IT. Returns whether it was counted.
	 */
	bool NoteEvadedByAGadget(const AActor* Attacker, bool bMelee);
	static constexpr float GadgetEvadeCountsEverySeconds = 1.0f;

	/**
	 * Strike `Target` for `Damage`, a figure already priced, SETTING OFF NO OTHER EFFECT: no row of this character's answers
	 * the hit or a kill it makes, it earns no Fervour, leeches nothing, lays no ailment and is not retaliated against, and it
	 * is never a critical strike. The Army of One's strike (2026-12-21). It is otherwise a hit of this character's: the enemy
	 * may evade and block it, its armour and resistance meet it, this character's penetration counts, and an enemy it kills
	 * is this character's kill for experience and loot. `BlowName` is what the hit log calls it.
	 */
	void StrikeSettingOffNothing(AActor* Target, float Damage, FName BlowName);

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceEvaded() const;

	/**
	 * Seconds since a blow that LANDED on this character, a tick of damage over time included, or -1 if none has: what
	 * `NoteHitTaken` stamps when its blow landed, so an evaded blow is not one. "Taking damage", as Thin Air's sentence
	 * said it (the Saboteur's Thin Air, 2026-11-25). NOTHING IN THE GAME READS IT since the Saboteur rework of 2026-12-02
	 * took that clause out of Thin Air; it is kept as the one clock of a landed blow, for the next reader.
	 */
	float SecondsSinceLandedHitTaken() const;

	/**
	 * The character that last landed a hit on this one, or null: "the enemy that last hit you" (Searing Hook's skill
	 * enchantment, DEM-FST-H-1, 2026-12-21). A blocked hit landed and an evaded one did not. NEVER A DAMAGE-OVER-TIME TICK
	 * OR AN AURA'S PULSE, which are no hits (the owner, 2026-12-21), nor this character's own blow. Whoever
	 * `UCataclysmCombatEvents::AttackerOf` names, so a minion's hit names the minion. No time limit: the caller asks
	 * whether it still lives and where it stands. Forgotten at this character's death. Set by `NoteHitTaken`.
	 */
	AActor* LastToLandAHit() const { return LastToLandAHitOnThis.Get(); }

	/**
	 * THIN AIR (`Saboteur_basic_trunk_013`), as the Saboteur rework of 2026-12-02 rewrote it on the owner's ruling 4:
	 * "While moving, +15% evasion chance and enemies more than 10 metres away cannot target you." The metres beyond which
	 * this character cannot be chosen as a target now: `CannotBeTargetedBeyondMetresWhileMovingStat` while it is moving
	 * (`IsMoving`), and 0 -- hidden at no distance -- while it stands still or holds none. Its evasion is an ordinary
	 * `evasion` row under `while_moving` and is not read here. Read by the effects line, which shows "Thin Air" while it
	 * is above 0. It replaced the C5 plan's flag broken for 2 seconds by a landed blow (2026-11-25).
	 */
	float ThinAirHidesBeyondMetres() const;

	/**
	 * Whether Thin Air hides this character from a searcher `DistanceSquaredCm` away, in square centimetres: further
	 * than `ThinAirHidesBeyondMetres`, when that is above 0. Read for a player candidate by
	 * `UCataclysmTargetCandidates::NearestHostile`, which then passes it over. CHOOSING A TARGET ONLY, as the old rule
	 * was: a creature already attacking keeps its target.
	 */
	bool IsHiddenByThinAirFrom(double DistanceSquaredCm) const;

	static const TCHAR* CannotBeTargetedBeyondMetresWhileMovingStat;

	/**
	 * Record that this character has just been hit, whatever became of the
	 * blow. Issue #1815.
	 *
	 * THE ONE WINDOW HERE THAT DELIBERATELY OVERLAPS ITS NEIGHBOURS. A blocked
	 * hit is still a hit; an evaded hit is still a hit. So this opens together
	 * with those and must not be described, or tested, as exclusive.
	 */
	void NoteHitTaken(bool bLanded);

	/**
	 * `hit_taken_cancels_skills`: a hit landing on this character cuts short the
	 * skills it is using. Ruled 2026-10-08 for two sentences: "Taking a hit
	 * interrupts any skill currently being used", a row with no Required Tags,
	 * and "Taking damage while channeling interrupts the channel immediately",
	 * a row requiring `Type.Channel`.
	 *
	 * A FLAG: a row writes 1 and above nought is yes. No gameplay attribute; it
	 * is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 *
	 * ASKED ONCE FOR EACH RUNNING SKILL, WITH THAT SKILL'S OWN TAGS, which is how
	 * one stat serves both sentences: the row with no tags answers for every
	 * skill and the row requiring `Type.Channel` only for a channelled one.
	 * Asked in one place, the form of `NoteHitTaken` below.
	 */
	static const TCHAR* HitTakenCancelsSkillsStat;

	/**
	 * The same, saying who threw the blow and whether it was a hit. Ruled
	 * 2026-10-08. This is the form a resolved blow calls, and the one that does
	 * the work; the two beside it hand it nobody and a hit.
	 *
	 * A BLOW THAT IS NOT A HIT -- a damage-over-time tick or an aura's pulse --
	 * marks the character in combat and moves Thin Air's landed-blow clock, and
	 * NOTHING ELSE: no `hit_taken` event, no `seconds_after_hit_taken` window,
	 * and none of the readers below. The owner, 2026-12-21: "yes, ignore dot".
	 *
	 * IT CUTS SHORT THE SKILLS THIS CHARACTER IS USING, for a character holding
	 * `HitTakenCancelsSkillsStat`, when the blow LANDED, was NOT A TICK, and was
	 * NOT THE CHARACTER'S OWN. An evaded blow is not a hit. A burn's tick is not
	 * a hit, as above. A blocked blow landed,
	 * and so did one the energy shield or the temporary absorb took whole.
	 * Each skill is asked `UCataclysmSkillTemplate::CanBeInterruptedByAHit`
	 * first, so a self buff, an aura and a planted weapon are left alone.
	 *
	 * A CANCEL GIVES NOTHING BACK. The cost was paid and the cooldown started
	 * when the skill was used, and neither is touched here.
	 *
	 * BEFORE THE `hit_taken` EVENT'S ROWS ACT, a judgement of the enchantment
	 * session: a row that answers a hit by starting something must not have it
	 * cut short by the hit that started it. The skills running when the hit
	 * landed are collected and cancelled first, and only then is the event
	 * raised.
	 *
	 * @param bLanded          false for an evaded blow
	 * @param Attacker         whoever `UCataclysmCombatEvents::AttackerOf` names
	 *                         for the blow. Null when nobody is named, and such
	 *                         a blow interrupts: only this character's own does
	 *                         not.
	 * @param bNotAHit         a damage-over-time tick or an aura's pulse
	 */
	void NoteHitTaken(bool bLanded, const AActor* Attacker, bool bNotAHit,
					  float PercentOfMaxHealthLost = -1.0f, bool bBlocked = false);

	/**
	 * The same, for a blow that landed. Kept as a form of its own rather than
	 * a default argument, because a default does not change a function's type:
	 * `CataclysmDeathTests.cpp` stores this one's address as a pointer to a
	 * member taking no arguments, in its table of event windows. Issue #1833.
	 */
	void NoteHitTaken() { NoteHitTaken(true); }

	/**
	 * The share of maximum health, in per cent, that one hit must take after defences to be a big hit. The War vow
	 * options' third slice, V3a, 2026-11-25, ruled "the 10% fixed in the engine": Wrath Incarnate's "When a single hit
	 * takes more than 10% of your Maximum HP" and Absorb and Return's "hits that deal more than 10% of your max HP".
	 */
	static constexpr float BigHitShareOfMaximumHealthPercent = 10.0f;

	/**
	 * Whether a hit that took `GotThrough` from a character whose maximum health is `MaximumHealth` is a big hit: more
	 * than `BigHitShareOfMaximumHealthPercent` of it. `GotThrough` is what reached health, the energy shield, mana and
	 * the temporary absorb together, the figure leech reads (ruled 2026-11-25: "damage your energy shield took was
	 * still dealt to you"). False for a maximum of nought or less.
	 */
	static bool IsBigHit(float GotThrough, float MaximumHealth);

	/**
	 * Raise `big_hit_taken` for a landed big hit that was not a tick, carrying what it took (`GotThrough`) and naming
	 * `Attacker`. `BlowWorth` is what the blow was worth before this character's defences, the figure retaliation is
	 * paid on; `RetaliationPulseAction` reads it while the event's rows act, with `IsPayingForABigHit` true. Called by
	 * `UCataclysmVitalAttributeSet` after `NoteHitTaken`. V3a, 2026-11-25.
	 */
	void NoteBigHitTaken(float GotThrough, float BlowWorth, const AActor* Attacker);

	/**
	 * Whether the retaliation being paid now is paid for a big hit: true while `UCataclysmVitalAttributeSet` pays for
	 * one and while `big_hit_taken`'s rows act. `UCataclysmRetaliation::AmountFor` reads it to add
	 * `retaliation_for_big_hits` (Absorb and Return) to the share. V3a, 2026-11-25.
	 */
	bool IsPayingForABigHit() const { return bPayingForABigHit; }

	/** Set what `IsPayingForABigHit` answers; returns what it answered before, for the caller to put back. */
	bool SetPayingForABigHit(bool bBig)
	{
		const bool bWas = bPayingForABigHit;
		bPayingForABigHit = bBig;
		return bWas;
	}

	/**
	 * The kills this character has made in the Frenzy it is in, for Thousand Deaths' chain (V3b, 2026-11-25). Counted by
	 * `NoteKillInFrenzy` and cleared whenever the Berserker's state changes, so a Frenzy begins at nought and its count
	 * ends with it. Nought outside Frenzy.
	 */
	int32 FrenzyKillsHeld() const { return FrenzyKills; }

	/** One more kill, counted only while in Frenzy. Called for each of this character's kills. */
	void NoteKillInFrenzy()
	{
		if (HeldBerserkerState == ECataclysmBerserkerState::Frenzy)
		{
			++FrenzyKills;
		}
	}

	/**
	 * What the attack being announced as `hit_dealt` sent before the struck enemy's defences, for Thousand Deaths' chain;
	 * nought for a hit that may not chain (a spell, a tick, a retaliation, a minion's blow). Set by
	 * `ACataclysmPlayerCharacter` while `hit_dealt` is raised; returns what it held before, for the caller to put back.
	 */
	float SetAttackBeingAnnouncedSent(float Sent)
	{
		const float Was = AttackBeingAnnouncedSent;
		AttackBeingAnnouncedSent = Sent;
		return Was;
	}

	/**
	 * Thousand Deaths' chain from `Struck`: a blow of `Action.Percent` per cent of what the attack being announced sent,
	 * meeting each enemy's defences, on the nearest enemies within `Action.EventValue` metres of `Struck`, `Struck` and
	 * the dead left out, one plus `FrenzyKillsHeld` of them. A CHAINED BLOW DOES NOT CHAIN AGAIN: it is dealt while this
	 * character's rows act, and `ActOnEvent` acts at depth one. Returns how many enemies it struck.
	 */
	int32 ChainFromStruck(const FCataclysmPoolAction& Action, const AActor* Struck);

	/**
	 * Baited's taunt from `Trap`: every enemy within `Action.EventValue` metres of it taunted by it for `Action.Percent`
	 * seconds, through `UCataclysmTaunt::ApplyTaunt`, which keeps its refusals (bosses, a running taunt by another,
	 * `Immune=Taunt`, the health ceiling, crowd-control resistance). Returns how many were taunted. V4a, 2026-11-25.
	 */
	int32 TauntEnemiesNearTrap(const FCataclysmPoolAction& Action, AActor* Trap);

	/**
	 * `Trap` is the last trap this character placed. Called at each placing of one that counts, by a converted slot's press
	 * or by a skill (`ACataclysmMinion::TellOfATrapPlaced`), never for a copy, a spike trap or a trap Scrap Mines leaves.
	 */
	void NoteTrapPlaced(const FCataclysmPlacedTrap& Trap) { LastTrap = Trap; }

	/** The last trap placed that counts, or one not set before any and after a death. Not saved (as until 2026-12-21). */
	const FCataclysmPlacedTrap& LastTrapPlaced() const { return LastTrap; }

	/**
	 * Precision Placement's reading, "for every 4 traps your maximum Fervour could hold, counting everything that lowers
	 * what a trap reserves": whole traps that reserve `ReserveOfOne` each, as one is placed (ruled 2026-11-28).
	 */
	void NoteTrapsMaximumFervourCouldHold(float ReserveOfOne);

	/**
	 * Counterfire's answers to an evaded blow from `Attacker`. Of every living trap and gadget this character commands,
	 * skill and War alike (ruled 2026-11-25, Q7), one for every `Action.EventValue` of them answers, rounded down, the
	 * nearest `Attacker` first. A trap still waiting after a trigger (`ACataclysmMinion::WaitsAfterATrigger`, 2026-12-21)
	 * is counted among them and does not answer:
	 * - a skill trap goes off through the forced set-off (`QueueSkillTrapSetOff`), at its own forced enemy (Q9);
	 * - a skill gadget fires its shot at `Attacker` (`ACataclysmMinion::FireSkillGadgetAtTrapEnemy`), at the row's share;
	 * - a machine, gadget or trap, deals its own blow at `Attacker`, at the row's share
	 *   (`ACataclysmMinion::AnswerWithItsOwnBlow`, Q8).
	 * All are queued and made at depth nought, after the event, as the gadget shots at a trap's enemy are. Returns how
	 * many answers were queued.
	 */
	int32 QueueCounterfire(const FCataclysmPoolAction& Action, const AActor* Attacker);

	/**
	 * `CopyLastTrapAction`: a copy of the last trap placed (`ACataclysmMinion::PlaceSkillTrapCopy`), lasting
	 * `Action.Percent` seconds and reserving `TrapCopyReserve`, laid ON THE NEXT TICK, since a row's action raises no
	 * event and an armed trap announces itself. WHERE: for an `Action.EventValue` above nought, where `Struck` fell, when a
	 * device of this character's stands within that many metres of it; otherwise where the avatar stands now, which for
	 * `movement_skill` is where the movement begins, as the event is raised before the dash moves it.
	 *
	 * Returns whether a copy was queued. NOT BEFORE ANY TRAP WAS PLACED, AND NOT WITH NO ROOM FOR IT NOW, so the row's own
	 * wait does not begin for a copy that does not appear (a judgement).
	 */
	bool QueueLastTrapCopy(const FCataclysmPoolAction& Action, const AActor* Struck);

	/**
	 * Crossfire's repeats of the hit being announced on `Struck`: a blow of `Action.Percent` per cent of what the hit sent
	 * before defences, by this character, struck from each device's place (`FCataclysmHitDelivery::StruckFromPoint`), from
	 * the nearest `CrossfireMostDevices` devices within `Action.EventValue` metres of `Struck`. A trap repeating a hit does
	 * not go off. Act On Event is depth one, so a repeat is not repeated. Returns how many repeats were dealt.
	 */
	int32 RepeatFromDevices(const FCataclysmPoolAction& Action, const AActor* Struck);

	/**
	 * What the hit being announced as `hit_dealt` sent before defences, for Crossfire: every hit of this character's own,
	 * spells included, and nought for a tick, a retaliation payment and a minion's own blow (ruled X1). Set by
	 * `ACataclysmPlayerCharacter` while `hit_dealt` is raised; returns what it held before, for the caller to put back.
	 */
	float SetHitBeingAnnouncedSent(float Sent)
	{
		const float Was = HitBeingAnnouncedSent;
		HitBeingAnnouncedSent = Sent;
		return Was;
	}

	/**
	 * Everything the hit being announced dealt, its energy shield's part included (`FCataclysmDamageResult::Landed`),
	 * for the row actions that lay an ailment: they ask it to be above nought, where the event's amount is only what
	 * reached health. The owner's ruling of 2026-11-26. Set beside `SetHitBeingAnnouncedSent` by whoever announces a hit;
	 * returns what it held before, for the caller to put back. Nought when no hit is being announced, and then the
	 * event's own amount answers.
	 */
	float SetHitBeingAnnouncedLanded(float Landed)
	{
		const float Was = HitBeingAnnouncedLanded;
		HitBeingAnnouncedLanded = Landed;
		return Was;
	}

	/**
	 * Whether the hit being announced, or whose leech is being paid, was a critical strike: 1 yes, 0 no, -1 no hit in
	 * hand. For the conditions `blow_was_critical` and `blow_was_not_critical`. The War trees' slice E1 (2026-11-27). Set by
	 * whoever announces the hit (`ACataclysmPlayerCharacter::OnSomethingWasHit`, around the Fervour a blow gains) and
	 * whoever pays its leech (`UCataclysmVitalAttributeSet`, around `UCataclysmLeech::NoteHit`); returns what it held
	 * before, for the caller to put back.
	 */
	int32 SetHitBeingAnnouncedCritical(int32 Critical)
	{
		const int32 Was = HitBeingAnnouncedCritical;
		HitBeingAnnouncedCritical = Critical;
		return Was;
	}

	/** See `SetHitBeingAnnouncedCritical`. */
	int32 HitBeingAnnouncedCriticalNow() const { return HitBeingAnnouncedCritical; }

	/**
	 * Whether the hit being announced is a blow THE WEARER dealt, for the two drawbacks that change the chance rolls
	 * made for a hit (`CataclysmChanceRolls`): 1 a critical strike of the wearer's, 0 a non-critical blow of the
	 * wearer's, -1 no such hit in hand. The wearer's means not a minion's and not a blow returned for a blow taken, as
	 * the coordinating session ruled on 2026-12-18 (R3), but for the retaliation of a holder of Reciprocity
	 * (`FCataclysmHitNotice::bReturnedAsAHit`). Set by `ACataclysmPlayerCharacter::OnSomethingWasHit` around
	 * every event it raises for the hit, `striking_a_boss` included; returns what it held before, for the caller to put
	 * back. The new-code drawbacks' slice 5.
	 *
	 * A SEPARATE FLAG FROM `HitBeingAnnouncedCritical`, which is held only around `hit_dealt` and is read by the
	 * conditions `blow_was_critical` and `blow_was_not_critical`; widening that one would change what those
	 * conditions answer on `first_hit_dealt`.
	 */
	int32 SetHitBeingAnnouncedAsTheWearers(int32 WearersAndCritical)
	{
		const int32 Was = HitBeingAnnouncedAsTheWearers;
		HitBeingAnnouncedAsTheWearers = WearersAndCritical;
		return Was;
	}

	/**
	 * The wearer's avatar when `Event` is a hit of the wearer's as ruled -- `hit_dealt`, `first_hit_dealt`,
	 * `critical_strike` or `striking_a_boss`, while `SetHitBeingAnnouncedAsTheWearers` holds 0 or 1 -- and null for
	 * every other event. What `ActOnEvent` hands `CataclysmChanceRolls`, so a roll on any other event is unchanged.
	 */
	const AActor* HitOfTheWearerFor(FName Event) const;

	/**
	 * The critical strike multiplier, in per cent, of the hit being announced when it was critical
	 * (`FCataclysmHitNotice::CritMultiplier`); nought otherwise and when no hit is in hand. Issue #3258 (2026-12-11):
	 * an `echo_hit_later` echo of a critical hit keeps it and is struck at it. Set beside `SetHitBeingAnnouncedCritical`
	 * by `ACataclysmPlayerCharacter::OnSomethingWasHit`; returns what it held before, for the caller to put back.
	 */
	float SetHitBeingAnnouncedCritMultiplier(float Multiplier)
	{
		const float Was = HitBeingAnnouncedCritMultiplier;
		HitBeingAnnouncedCritMultiplier = Multiplier;
		return Was;
	}

	/**
	 * HOLLOW EDGE (the Void Dagger, 2026-12-22): "every hit you land lands on the same enemy again a moment later, for
	 * part of its damage". While a self buff stating `HitsAgainPercent` and `HitsAgainAfter` runs, the hit being
	 * announced is held to be struck again as `echo_hit_later`'s is (`StrikeDueEchoes`): the same critical strike, no
	 * ailment, no leech, and never repeated itself, since an echo's hit is not announced. A hit made while the buff
	 * runs comes again after it has ended. Called by `ACataclysmPlayerCharacter::OnSomethingWasHit` beside `hit_dealt`.
	 */
	void RepeatThisHitLater(const AActor* Target, const FGameplayTagContainer* EventTags);

	/** Enemies this character has bound to one another: each takes `Percent` of what its hits deal to the others. */
	struct FBoundTogether
	{
		TArray<TWeakObjectPtr<AActor>> Members;
		double EndsAtSeconds = 0.0;
		float Percent = 0.0f;
		/** What the hit log calls the damage passed on. */
		FName Named;
		/** The skill that bound them and its damage type, for what shows the bond. */
		FName LooksAs;
		FName DrawnAsType;
		/** What each wears of it, until it is bound no longer (`ShowTheBonds`). */
		TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>> Shown;
		/** When damage passed on to each was last shown. */
		TMap<TWeakObjectPtr<AActor>, double> LitAtSeconds;
	};

	/**
	 * Bind `Members` to one another for `Seconds`: Crack Together's skill enchantment, VOI-WHP-H-1, approved by the owner
	 * 2026-12-23 (`UCataclysmStrikeSkill::StrikeBindsSecondsStat`). ONE BOND AN ENEMY, the newest. Nothing for fewer than two.
	 * EACH WEARS THE LOOK `LooksAs` HAS FOR `ECataclysmVisualMoment::Cursed` for as long as it is bound to another that lives.
	 */
	void BindTogether(const TArray<AActor*>& Members, float Seconds, float Percent, FName Named, FName LooksAs, FName DrawnAsType);

	/** Ends what shows the bonds that hold no longer, and forgets those. Asked five times a second while any is shown. */
	void ShowTheBonds();
	FTimerHandle BondsShownTimer;

	/** How often at most damage passed on to one enemy is shown (`ECataclysmVisualMoment::HandedOn`), in seconds: a fast weapon strikes oftener. */
	static constexpr double PassedOnIsShownEverySeconds = 0.2;

	/**
	 * Deal those bound to `Struck` their share of a hit of this character's that dealt it `Damage`, a critical strike's
	 * multiplier in it and the struck one's defences not: each meets its own. "DAMAGE PASSED ON IS NOT A HIT AND IS NOT PASSED ON
	 * AGAIN" (`FCataclysmHitDelivery::NotAHit`). Called by `ACataclysmPlayerCharacter::OnSomethingWasHit`.
	 */
	void PassOnToTheBound(const AActor* Struck, float Damage);

	/** The bonds that still hold. Read by tests. */
	TArray<FBoundTogether> Bonds;

	/**
	 * Whether the attack in hand began at a full Fervour pool, for the condition `attack_at_full_fervour`. The War trees'
	 * slice E1 (2026-11-27). Set by `UCataclysmSkillTemplate::BeginAttackOn` before anything that attack spends, and
	 * cleared by `EndAttack`.
	 */
	void SetAttackBeganAtFullFervour(bool bFull) { bAttackBeganAtFullFervour = bFull; }

	/** See `SetAttackBeganAtFullFervour`. */
	bool AttackBeganAtFullFervour() const { return bAttackBeganAtFullFervour; }

	/**
	 * Whether the attack in hand has yet to announce its first landed blow, for the event `first_hit_of_an_attack`:
	 * Seismic Slam's "When you attack at maximum Fervour", ruled 2026-12-18 as every attack at maximum Fervour, and the
	 * four line enchantments' "the swing's first hit". Set by `UCataclysmSkillTemplate::BeginAttackOn` when it begins an
	 * attack, cleared by `EndAttack`, and cleared by `TakeAttacksFirstHit` the first time it answers true. So the event
	 * is raised once per attack, on its first landed blow, whatever that attack or an earlier one struck before.
	 */
	void SetAttacksFirstHitPending(bool bPending) { bAttacksFirstHitPending = bPending; }

	/**
	 * True once per attack: the first call while the flag is set clears it. Asked by
	 * `ACataclysmPlayerCharacter::OnSomethingWasHit` BEFORE it raises `hit_dealt`, so a blow dealt by a row answering
	 * that event finds the flag already cleared. See `SetAttacksFirstHitPending`.
	 */
	bool TakeAttacksFirstHit()
	{
		const bool bWas = bAttacksFirstHitPending;
		bAttacksFirstHitPending = false;
		return bWas;
	}

	/**
	 * Whether the pool is full now, by the full-bar judgement `ClassResourceAtMaximum` makes: held at or above the
	 * maximum less what an army reserves, with a maximum above nothing. False with no class resource attribute set.
	 * The War trees' slice E1 (2026-11-27), for `BeginAttackOn`'s snapshot.
	 */
	bool IsClassResourceFull() const;

	/** What an ailment-laying row action asks to be above nought: the hit's whole landed figure, or the event's amount
	 *  when no hit is being announced. */
	float DealtForAnAilment(float EventAmount) const { return FMath::Max(EventAmount, HitBeingAnnouncedLanded); }

	/**
	 * Lightning Rod's device for a blow about to strike this character, or null: rolled against
	 * `BlowToDeviceChancePerDeviceStat` times this character's devices, at most `BlowToDeviceMostChancePercent`, and
	 * only when a device stands within `BlowToDeviceReachCm`, which is the nearest one (ruled L2). The console variable
	 * `Cataclysm.LightningRodRoll` pins the 0-100 roll for a test.
	 */
	ACataclysmMinion* DeviceToTakeABlow() const;

	/** Lightning Rod's chance for `Player` with `Devices` devices, in per cent: the stat times the count, at most 30. */
	static float BlowToDeviceChanceFor(const AActor* Player, int32 Devices);

	/**
	 * Lightning Rod: `Device` takes a blow of `Damage` from `Attacker` in this character's place, meeting the device's own
	 * defences; a skill trap struck goes off, and a War trap deals its ordinary blow at the attacker (ruled L3).
	 */
	void SendBlowToDevice(ACataclysmMinion* Device, AActor* Attacker, float Damage);

	/**
	 * Titanfall, on the coordinating session's rulings T1-T4 of 2026-11-25. When this character wears a `titanfall` row
	 * and `GotThrough` (what a hit took after defences, of health, energy shield, mana and the temporary absorb) is
	 * above the row's Event Value in per cent of its maximum health, and the row's own Trigger Cooldown has passed since
	 * it last fired: this character cannot be killed for the row's value in seconds, and `GotThrough` is stored for its
	 * next attack, replacing what was stored. Returns whether it fired.
	 *
	 * CALLED FROM TWO PLACES, and its own clock stops the second firing for one hit: from the lethal-blow branch of
	 * `UCataclysmVitalAttributeSet` with the whole blow, overkill included, so a hit that would kill is survived (T2);
	 * and from `ActOnEvent` on `big_hit_taken` for every other big hit (T1).
	 */
	bool TryTitanfall(float GotThrough);

	/** Whether Titanfall's window is open now: every blow and tick leaves at least 1 health (T3). */
	bool IsTitanfallUnkillable() const;

	/** The seconds Titanfall's window has left, or nought when it is shut. */
	float TitanfallUnkillableSecondsLeft() const;

	/** What Titanfall stored for the next attack, or nought (T4). */
	float TitanfallStoredDamage() const { return TitanfallStore; }

	/** What a `next_attack_bonus_of_*` row stored for the next attack, or nought. The War trees' engine slice E2. */
	float NextAttackBonusStored() const { return NextAttackBonusStore; }

	/**
	 * Add `DamageBlocked` to the store a self buff stating `StoresBlockedDamage` fills, held at `Ceiling`, for the next
	 * attack: the War Shield's Braced Guard (the War weapon skills' slice WS4b, issue #2972, P5), "Damage blocked during
	 * this time is stored and added to your next attack as bonus damage up to a cap of 200% weapon damage". Called by
	 * `UCataclysmSelfBuffSkill::NoteBlockedByHolder` while such a buff runs. Paid WHOLE by `SpendStoredAbsorbedDamage` on
	 * the next hit that is not a spell and not a tick, whether or not the buff still runs; death clears it. A store
	 * already at or above the ceiling is not lowered. A store begun from empty with `SpreadOverHits` above one is paid
	 * over that many such hits instead (Braced Guard's skill enchantment, WAR-SHD-P-2): see `BlockedDamageHitsLeftNow`.
	 *
	 * `StoringSkill` and `StoringType` are the row and the damage type the store is drawn as when it is spent, which may be long
	 * after the buff is over. None draws nothing.
	 */
	void StoreBlockedDamageForNextAttack(float DamageBlocked, float Ceiling, int32 SpreadOverHits = 1,
										 FName StoringSkill = NAME_None, FName StoringType = NAME_None);

	/** What Braced Guard's store holds for the next attack, or nought. Slice WS4b. Read by tests and the skill bar. */
	float BlockedDamageForNextAttackStored() const { return BlockedDamageForNextAttack; }

	/**
	 * How many hits Braced Guard's store is still to be paid over: 1 for a store paid whole, as with no row; up to the
	 * figure of `buff_store_spread_over_hits` (Braced Guard's skill enchantment, WAR-SHD-P-2, approved by the coordinating
	 * session 2026-12-19) when the store filled under it; nought with nothing stored. Read by tests.
	 */
	int32 BlockedDamageHitsLeftNow() const { return BlockedDamageHitsLeft; }

	/** The wearer's maximum health now, or nought with no vital attribute set. The War trees' engine slice E2. */
	float MaximumHealthNow() const;

	/**
	 * How a device of this character's answers `Enemy`, queued and made at depth nought as Counterfire's answers are: a
	 * skill trap goes off through the forced set-off; a skill gadget fires its shot at `Enemy` at `DamageMultiplier`; a
	 * machine deals its own blow at `Enemy` at `DamageMultiplier`, and a scrap trap its one shot. Counterfire's
	 * answer, out of `QueueCounterfire` for Cat's Cradle (V5b2, ruled C1: "through Counterfire's path").
	 */
	void QueueDeviceAnswer(ACataclysmMinion* Device, AActor* Enemy, float DamageMultiplier);

	/**
	 * Cat's Cradle's step, V5b2, 2026-11-25, on the coordinating session's rulings C1 and C2. Called on this character's
	 * quarter-second step (`ACataclysmCharacterBase`).
	 * - THE WIRES: every pair of this character's devices (`ACataclysmMinion::DevicesOf`) no further apart along the
	 *   floor than `ACataclysmMinion::DeviceWireReachCmFor`. Nought reach, or a dead character, is no wires.
	 * - SEEN (C2): one `ACataclysmDeviceWire` for each pair, re-stretched here; the rest taken down.
	 * - CROSSING (C1): an enemy whose centre is within `DeviceWireCrossingCm` of a wire at this step. Each enemy is
	 *   caught once a step, by the first wire found, the earliest placed pair first, and not again until
	 *   `DeviceWireRepinSecondsFor` seconds have passed since it was last caught.
	 * - A CAUGHT ENEMY is pinned through `UCataclysmSkillEffects::ApplyPin` for `DeviceWirePinSecondsFor` seconds, with
	 *   its refusals, and the device at the wire's nearer end answers (`QueueDeviceAnswer`, at 100%), the earlier placed
	 *   of two at one distance. A refused pin still counts as caught and is still answered (a judgement: the crossing is
	 *   what the sentence answers).
	 * Returns how many enemies were caught.
	 */
	int32 StepCatsCradle();

	/** How close an enemy's centre must come to a wire to cross it, in centimetres. Ruled C1; the 50 is a judgement. */
	static constexpr float DeviceWireCrossingCm = 50.0f;

	/** The wires seen now, one for each pair, for tests and the interface. */
	const TArray<TObjectPtr<ACataclysmDeviceWire>>& GetDeviceWires() const { return DeviceWires; }

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceHitTaken() const;

	/**
	 * Record that this character's class resource has just BECOME full.
	 * Issue #1815.
	 *
	 * CALLED ON A CROSSING, NOT ON A STATE, from
	 * `ACataclysmPlayerCharacter::OnClassResourceChanged`. A pool sitting at
	 * its maximum must not re-stamp, or the window never ages.
	 *
	 * AND THE MAXIMUM FALLING TO MEET A STATIC POOL COUNTS, because
	 * `ClassResourceAtMaximum` compares the two readings rather than watching
	 * one of them.
	 */
	void NoteClassResourceFull();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceClassResourceFull() const;

	/**
	 * Record that this character's class resource has just REACHED zero.
	 * Issue #1815. A crossing, as above, and only ever the pool: a maximum of
	 * zero is a character with no pool rather than an empty one.
	 */
	void NoteClassResourceEmptied();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceClassResourceEmptied() const;

	/**
	 * Record that this character has just landed a blow on a Boss enemy.
	 *
	 * CALLED FROM `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`, in
	 * the branch that runs when a blow got through -- health, energy shield or
	 * mana -- so a blow that was evaded, or that armour and resistance stopped
	 * completely, opens nothing. That is the same line the energy shield's
	 * refill wait draws a few lines above it.
	 *
	 * ON THE CHARACTER THE BLOW BELONGS TO, WHICH IS NOT ALWAYS THE INSTIGATOR.
	 * The caller asks `UCataclysmCombatEvents::AttackerOf`, so a minion's blow
	 * opens the minion's own window and opens its summoner's only while the
	 * summoner holds the Ritualist keystone Conduit. Asking a second time here
	 * is how those two would come to disagree.
	 *
	 * WHAT THE WINDOW IS FOR. "Your cooldowns reset 50%-100% faster when
	 * fighting Boss enemies, for 4 seconds after you strike one" -- a cooldown
	 * counts down with nobody being struck, so the per-blow condition
	 * `target_is_boss` cannot reach it and a clock can. The project owner chose
	 * the clock over a proximity check on 2026-09-18.
	 */
	void NoteStruckABoss();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceStruckABoss() const;

	/**
	 * Record that this character has just killed an enemy, and that the Death classes' decay after a kill waits
	 * `GraceSeconds` from now. The Death trees of 2026-11-24.
	 *
	 * CALLED BY `UCataclysmFervour::NoteOwnKill`, from `ACataclysmPlayerCharacter::OnSomethingDied` for a death credited
	 * to this character, so the clock `seconds_after_kill` reads and the decay's grace are stamped by the same kill.
	 *
	 * THE HOLD NEVER SHORTENS. A Soul Collector's Elite kill holds the decay off for 8 seconds; a common kill a second
	 * later gives 4 from then, which ends sooner, so the hold stays where the Elite kill put it. A judgement: "holds off
	 * the decay for 8 seconds rather than 4" would be broken by the next ordinary kill otherwise.
	 */
	void NoteOwnKill(float GraceSeconds);

	/** How long ago this character last killed an enemy, in seconds, or -1 if it never has. */
	float SecondsSinceOwnKill() const;

	/**
	 * Record that this character has just spent `Amount` Fervour, and raise `fervour_spent` with that amount and the
	 * spending skill's tags. The Death trees' slice C3a (2026-11-25): the clock `seconds_after_fervour_spent` reads,
	 * and an action row on `fervour_spent` whose `EventValue` is N acts only when N or more was spent at once ("after
	 * you spend 10 or more Fervour at once").
	 *
	 * CALLED WHERE A SKILL PAYS ITS FERVOUR COST (`UCataclysmGameplayAbility::ApplyCost`), beside `resource_consumed`,
	 * which also fires for a next-use charge spent and so cannot stand for Fervour. The Fervour mechanics' own spends
	 * (Wrung Out, Bought With Ruin) raise nothing, by the rule `NoteResourceConsumed` states. Nothing for an amount
	 * of nothing or less.
	 *
	 * @param bTakenFromThePool false for Fervour only COUNTED as spent, which nothing took from the pool: Bound
	 *        Offering's share of a reserve held (`UCataclysmCommand::HoldReserve`). Every row reading a spend reads it
	 *        alike; only Cinders Kept's return asks, because there is nothing to return of Fervour never taken. Ruled
	 *        by the coordinating session on 2026-11-25 (the Death trees' slice C3c).
	 */
	void NoteFervourSpent(float Amount, const FGameplayTagContainer* SpendingTags = nullptr,
						  bool bTakenFromThePool = true);

	/** How long ago this character last spent Fervour, in seconds, or -1 if it never has. */
	float SecondsSinceFervourSpent() const;

	/**
	 * The stat holding the share of each spend of Fervour that returns `FervourReturnedAfterSeconds` later, in per
	 * cent: Cinders Kept, "3% per point of the Fervour you spend returns to you 4 seconds later". The Death trees' slice
	 * C3c (2026-11-25). Read by `NoteFervourSpent` with the spending skill's tags; no gameplay attribute and no base.
	 */
	static const TCHAR* FervourSpentReturnedPercentStat;

	/**
	 * The stat holding the chance, in per cent, that a spend of Fervour is regained in full at once: the Soul Collector's
	 * Unspent, "When you spend Fervour there is a 15% chance to regain the full amount". The Soul Collector tree's slice 3
	 * (2026-12-20). Read by `NoteFervourSpent` with the spending skill's tags, ONLY FOR FERVOUR TAKEN FROM THE POOL, as
	 * Cinders Kept's share is (Bound Offering's reserve share is only counted as spent: nothing was taken). Rolled by the
	 * same pinned roll as every class resource chance. A REGAINED SPEND RETURNS NOTHING THROUGH CINDERS KEPT: it cost
	 * nothing, so there is nothing left to return (ruled by the coordinating session on 2026-12-20; otherwise a refunded
	 * spend would give back 130% at Cinders Kept's full points). No gameplay attribute and no base.
	 */
	static const TCHAR* FervourSpentRegainedChancePercentStat;

	/**
	 * The stat holding how many husks rise for each whole 10 Fervour spent: the Soul Collector's Spent Souls Rise, "Every
	 * 10 fervour you spend creates a Risen minion". The Soul Collector tree's slice 8b (2026-12-20); 1 in its row. Read
	 * by `NoteFervourSpent` with the spending skill's tags, ONLY FOR FERVOUR TAKEN FROM THE POOL, as Unspent and Cinders
	 * Kept are: a reserve is not a spend. A SPEND UNSPENT REGAINS STILL COUNTS: the Fervour was spent, and the husks
	 * cost their reserves. EACH SPEND ON ITS OWN, THE REMAINDER DROPPED (ruled 2026-12-20, J5): 25 raises 2 and 9 none,
	 * as the three "per 10 Fervour spent" rows count. Each husk is `UCataclysmDetonation::RaiseHuskAt`'s (owner answer
	 * 3: reserves 3 Fervour, lasts `SpentSoulsRiseHuskSeconds`), stands within `SpentSoulsRiseWithinCm` of the player
	 * (J6), and none rises when the pool has no room for its reserve. A HUSK'S OWN RESERVE NEVER RAISES ANOTHER: it is
	 * noted as a spend only through Bound Offering's share and never as taken from the pool. No gameplay attribute and
	 * no base.
	 */
	static const TCHAR* HusksPerTenFervourSpentStat;

	/** How long a husk Spent Souls Rise raises lasts, in seconds: 8 (owner answer 3, 2026-12-19). */
	static constexpr float SpentSoulsRiseHuskSeconds = 8.0f;

	/** How far from the player a husk Spent Souls Rise raises stands, at most, in centimetres: 2 m (ruled J6). */
	static constexpr float SpentSoulsRiseWithinCm = 200.0f;

	/**
	 * Raise `Count` of Spent Souls Rise's husks around the player, evenly spaced from a random first direction, each
	 * 1.5 m out, or short of the first wall on the way there. Answers how many rose.
	 */
	int32 RaiseSpentSoulsHusks(int32 Count);

	/**
	 * The stat holding the Fervour Wearer of the Dead needs STRICTLY MORE THAN for a kill to lend its modifiers: "While
	 * above 100 Fervour, killing an Elite or stronger creature gives you its modifiers for 20 seconds". The Soul Collector
	 * tree's slice 3 (2026-12-20). A character holding no row under it is not gated, so the number lives in the data and
	 * not here. Read by `HoldsTheFervourToWearModifiers`. No gameplay attribute and no base.
	 */
	static const TCHAR* WearModifiersAboveFervourPointsStat;

	/**
	 * Whether a kill may lend Wearer of the Dead's modifiers now: no row under `WearModifiersAboveFervourPointsStat`, or
	 * strictly more Fervour counted as held (`UCataclysmStatPipeline::FervourHeldCounted`, Chained Souls' share
	 * included) than it states. THE GATE IS ON THE KILL: a modifier already worn lasts its 20 seconds whatever happens to
	 * the Fervour afterwards (ruled 2026-12-20).
	 */
	bool HoldsTheFervourToWearModifiers() const;

	/** How long after a spend its returned share arrives: Cinders Kept's "4 seconds later". */
	static constexpr float FervourReturnedAfterSeconds = 4.0f;

	/**
	 * Add to the pool every returned share of a spend that is due by now, as far as the Fervour that may be held
	 * allows, and forget it. Run on the regeneration step, so a share lands up to one step after it is due. Not scaled
	 * by how fast the class resource generates: it is Fervour coming back, not Fervour made. Returns what was added.
	 */
	float ReturnFervourDue();

	/** The Fervour still waiting to return, every share due or not, for tests and the death that forgets it. */
	float FervourWaitingToReturn() const;

	/**
	 * The stat holding Phylactery, the Third Vow's first option (the Soul Collector tree's slice 8a, 2026-12-20): "While
	 * at maximum fervour, if you would be killed you are immediately revived 6 meters in a random direction and your
	 * maximum health/energy shield/mana values are set to 50% for the remainder of the dungeon." Once per dungeon. ITS
	 * VALUE IS THE PERCENT TAKEN OFF THE THREE MAXIMA, 50, and above nought means it is held. Read by
	 * `ACataclysmDungeonGameMode::RevivePlayerThroughPhylactery`. It replaces the Death trees' slice C3c save
	 * (`fervour_lethal_save_every_seconds`: spend all Fervour, at least 50, once every 60 seconds), deleted here. No
	 * gameplay attribute and no base.
	 */
	static const TCHAR* PhylacteryStat;

	/**
	 * The stat holding how much less Fervour every Fervour threshold needs, in per cent of its figure: Generous Count,
	 * "You require 10% less Fervour per point to reach each of your Fervour related thresholds". The Soul Collector
	 * tree's slice 4 (2026-12-20), replacing the Death trees' slice C3d's flat `fervour_threshold_reduction`. Held from
	 * 0 to 100. The four vow thresholds only, as C3d ruled. No gameplay attribute and no base. READ WITH NO READING
	 * (`StatWithNoReading`), because it is asked while the conditions are filled; so the generator refuses a condition
	 * or a scale on it, as it does for any stat not on its asker lists.
	 */
	static const TCHAR* FervourThresholdReductionPercentStat;

	/**
	 * The stat holding how much faster running cooldowns recover, in per cent: the fourth vow's clause, "while you hold
	 * 100 or more Fervour ... your skill cooldowns recover twice as fast", is 100. The Death trees' slice C3d. A RATE, as
	 * the coordinating session ruled on 2026-11-25: `FervourThresholdStep` takes that share of each regeneration step's
	 * seconds off every running cooldown, so crossing 100 speeds a cooldown already running and falling below slows it
	 * again. Asked through the pipeline with the character's state, so its row's condition is judged. No attribute.
	 */
	static const TCHAR* CooldownsRecoverFasterPercentStat;

	/**
	 * The stat holding the share, in per cent, of what this character's minions, gadgets and traps hold back that counts
	 * as Fervour held: Chained Souls, "8% per point", and Full Lantern's 100 ("Fervour reserved counts as Fervour
	 * held", the Soul Collector tree's slice 5). The Death trees' slice C3e (2026-11-25). Read with no reading
	 * (`StatWithNoReading`), because it is asked while the conditions are filled. No attribute and no base.
	 */
	static const TCHAR* ReservedFervourCountsAsHeldPercentStat;

	/**
	 * The share of `Reserved` Fervour held back that counts as held: `ReservedFervourCountsAsHeldPercentStat`, AT MOST
	 * 100%, so Chained Souls beside Full Lantern counts the reserve once and not 148% of it (the Soul Collector tree's
	 * slice 5, 2026-12-20). Nought without either node.
	 */
	float ReservedFervourCountedAsHeld(float Reserved) const;

	/**
	 * Low Life (the owner's Masochist tree edit of 2026-12-21): "While you are at or below 35% health, the first 100
	 * Fervour you hold count twice for everything that counts the Fervour you hold. What you can spend, and when your
	 * Fervour is full, do not change." The stat is the 100. Read while the conditions are filled, on the readings filled
	 * before it, so its own condition may ask health and not the Fervour counted as held. No attribute and no base.
	 */
	static const TCHAR* FervourCountsTwiceStat;

	/**
	 * The Fervour this character counts as holding: the pool, and what counts beside it (Low Life, Chained Souls, Full
	 * Lantern). Nought with no pool. EVERY RULE THAT COUNTS THE FERVOUR HELD asks this or the conditions' own reading of
	 * it; what is spent, and whether the bar is full, reads the pool.
	 */
	float FervourCountedAsHeld() const;

	/**
	 * The stat holding what Full Lantern adds to each of the eight attributes while the Fervour bar is full: "+10 to all
	 * attributes when at maximum Fervour" (the First Vow's first option, the Soul Collector tree's slice 5, 2026-12-20).
	 * Flat, 10 from its one row. Read where the stat line is built (`UCataclysmPlayerClassStats::ApplyTo`), which adds
	 * it to each attribute as a flat modifier when the bar is full by the `class_resource_at_maximum` test; the line is
	 * built again when the bar becomes full or stops being full
	 * (`ACataclysmPlayerCharacter::OnClassResourceChanged`). No attribute.
	 */
	static const TCHAR* AttributesAtFullFervourStat;

	/**
	 * Whether this character's Fervour bar is full by the test `class_resource_at_maximum` and the full-bar crossing in
	 * `ACataclysmPlayerCharacter::OnClassResourceChanged` both make: held at least the maximum less what its minions,
	 * gadgets and traps hold back, with a maximum above nought and something left to fill. False with no class resource
	 * set. Read by Full Lantern where the stat line is built (the Soul Collector tree's slice 5, 2026-12-20).
	 */
	bool FervourBarIsFull() const;

	/**
	 * Which of the four Fervour thresholds are reached by a character holding `Held` Fervour with `PointsSpent` passive
	 * points spent: one bit each, bit 0 the threshold at 20. A threshold is reached when it is OPEN (its points spent)
	 * and `Held` reaches its figure less `FervourThresholdReductionPercentStat`'s share of it. -1 when `Held` or `PointsSpent` is unknown
	 * (negative). `CurrentConditions` asks it once a fill; public for tests.
	 */
	int32 FervourThresholdsReachedFor(float Held, int32 PointsSpent) const;

	/**
	 * The regeneration step's work for the Fervour thresholds: raise `FervourThresholdReachedEvent` for a threshold
	 * reached since the last step, send Tolling Count's spirits (`SendFervourThresholdSpirits`), and take
	 * `CooldownsRecoverFasterPercentStat`'s share of `StepSeconds` off every running cooldown (the fourth vow). Returns
	 * the seconds taken off, nought when none. The Death trees' slice C3d.
	 */
	float FervourThresholdStep(float StepSeconds);

	/**
	 * Thronged, the Ravager's `Ravager_capstone_100` option 2: "Your Ultimate's cooldown no longer runs down by itself. Once
	 * the Ultimate has ended, every enemy within 4 metres of you takes half a second off it each second, up to 3 seconds for
	 * six enemies or more" (the owner, 2026-12-21). The first is a flag; the second is flat, seconds taken off each second,
	 * and its row is scaled by the enemies near. No attribute, no base.
	 */
	static const TCHAR* UltimateCooldownStandsStillStat;
	static const TCHAR* UltimateCooldownTakenOffPerSecondStat;

	/**
	 * Thronged's step: every cooldown of a skill made for the Ultimate slot is moved on by the time since the last call, so
	 * it stands still, and is then shortened by what the enemies near take off in that time, unless an Ultimate is running.
	 * One kept off the keys is held and shortened alike. Every other thing that shortens or resets a cooldown works on it
	 * as on any other.
	 *
	 * IT MEASURES THE TIME ITSELF, so it may be called from the regeneration step and from the player's frame both: the
	 * frame's call is what keeps the skill bar's tenths from moving to and fro.
	 *
	 * @return the seconds taken off
	 */
	float StepUltimateCooldown();

	/** Whether a skill made for the Ultimate slot is running now. */
	bool IsAnUltimateRunning() const;

	/**
	 * The stat holding the percent of weapon damage each of Tolling Count's spirits deals: "Every second while you have
	 * reached a Fervour threshold, you send a spirit to attack the nearest enemy for 30% of your weapon damage. This
	 * happens for each unique threshold." The Soul Collector tree's slice 4 (2026-12-20). Read with no skill's tags. No
	 * attribute.
	 */
	static const TCHAR* FervourThresholdSpiritWeaponPercentStat;

	/** How often each threshold held sends a spirit, in seconds: "every second". */
	static constexpr float FervourThresholdSpiritEverySeconds = 1.0f;

	/**
	 * Tolling Count's spirits, for this regeneration step. EACH THRESHOLD REACHED KEEPS ITS OWN CLOCK, started when it is
	 * reached: its first spirit goes `FervourThresholdSpiritEverySeconds` later, then one each period while it stays
	 * reached, so two thresholds held send two a second. A threshold no longer reached stops its clock, and starts again
	 * from the beginning when it is reached again. A threshold counts once it is reached, held at or past its figure, the
	 * test every vow clause makes; the node's sentence says "reached" and not "above", which means strictly above in the
	 * trees since slice 3. The coordinator's ruling in the Soul Collector tree's slice 4 (2026-12-20).
	 *
	 * Each spirit is the character's own hit on the nearest living enemy within `StrongestNearReachCm`, the reach
	 * `strike_nearest_near` gives "the nearest enemy", for `FervourThresholdSpiritWeaponPercentStat` percent of weapon
	 * damage, typed Death with no skill's tags, as Spirit Volley's spirits are. So its kill is the character's. A spirit
	 * with no enemy that near strikes nothing. Returns how many spirits struck; nought without the stat.
	 */
	int32 SendFervourThresholdSpirits();

	/**
	 * Raise `FervourThresholdReachedEvent` for each Fervour threshold reached now and not at the last call, each at most
	 * once every `FervourThresholdReachedEverySeconds`, and remember what is reached now. `FervourThresholdStep` calls it
	 * every regeneration step; the first call records and raises nothing. Built for Tolling Count's old blast, issue
	 * #2951; since the Soul Collector tree's slice 4 (2026-12-20) Tolling Count sends spirits instead
	 * (`SendFervourThresholdSpirits`) and no row hangs on this event, which is kept for one that may. Returns how many
	 * it raised.
	 */
	int32 RaiseFervourThresholdsReached();

	/**
	 * A stat evaluated from this character's recorded line with NO READING of its state: no skill tags and default
	 * conditions, as `AttributePlusWhatWasNotFolded` evaluates what the refresh folded. For a stat asked while the
	 * conditions themselves are being filled, which could not ask them without asking itself. Nought with no line.
	 */
	float StatWithNoReading(FName Stat) const;

	/**
	 * Whether the decay after the last kill is still held off: true until the time the last kill's grace ran to, and
	 * false for a character that has never killed, whose Fervour came from somewhere else and decays at once.
	 */
	bool KillDecayIsHeld() const;

	/**
	 * The seconds Unbroken Chain adds to a chain of kills: the `kill_chain_seconds` line, worked out with no condition
	 * judged (its rows state none, and asking through `StatForSkill` would ask `CurrentConditions`, which asks this).
	 * 0 for a character without the node. The Death trees' slice C6c (2026-11-25).
	 */
	float KillChainSecondsHeld() const;

	/**
	 * The own-stack keys of the passive rows whose stacks Unbroken Chain lengthens: the rows marked `kill_chain_seconds`
	 * in their Stack Seconds From column, handed over wholesale by the equipment refresh beside the pool actions. A stack
	 * granted on a kill under one of these lasts `KillChainSecondsHeld` longer; any other stack keeps its window. The
	 * Soul Collector tree's slice 5 (2026-12-20), ruled B. Before it every passive row's kill stack was lengthened,
	 * Trophy of the Strong's included.
	 */
	void SetKillChainStackKeys(const TArray<FName>& Keys) { KillChainStackKeys = TSet<FName>(Keys); }
	const TSet<FName>& GetKillChainStackKeys() const { return KillChainStackKeys; }

	/**
	 * Record that a gain could not fit `Overflow` Fervour above the full bar: one overflow stack for each whole Fervour,
	 * and the shared window restarted at `WindowSeconds`. The fraction is lost. Overflow, the Death trees' slice C6c
	 * (2026-11-25), as ruled. Called by `UCataclysmFervour::RaisePool`.
	 */
	void NoteFervourOverflow(float Overflow, float WindowSeconds);

	/** The overflow stacks held now, 0 once their window has run out. See `NoteFervourOverflow`. */
	int32 FervourOverflowStacksHeld() const;


	/**
	 * A hex on this character whose burn ticks splash: Hex of Cinders' skill enchantment
	 * (`UCataclysmDebuffSkill::DebuffBurnTicksSplashPercentStat`, 2026-12-21). WHAT THE SPLASH NEEDS OF THE SKILL AND NOT
	 * THE SKILL ALONE: a cast made by a gadget or a free start is a skill object that is removed when its use ends
	 * (`UCataclysmTriggeredSkill::Trigger`), and its hex lasts on.
	 */
	struct FSplashingHex
	{
		/** Whose hex it is: the splash is dealt in this character's name, and its rows say how large it is. */
		TWeakObjectPtr<AActor> Hexer;

		/** The skill that laid it, so a kill names it while it is still there, and its tags and levelling row for after. */
		TWeakObjectPtr<const UGameplayAbility> Skill;
		FGameplayTagContainer SkillTags;
		FName SkillRow;

		/** The effect the hex is on this character, and the world second it ends at (`NoteHexThatSplashesBurnTicks`). */
		FGameplayTag HexTag;
		double UntilSeconds = 0.0;

		/** How far a splash reaches, in centimetres, with the area of effect the hex was laid with (2026-12-23). */
		float WithinCm = 0.0f;
	};

	/**
	 * Record that `Hex` is on this character until its effect ends, and that burn ticks on it splash. The later of two
	 * hexes is the one kept. How long it holds is read from the effect as it was laid, so what lengthened or shortened the
	 * hex on this character does the same here.
	 */
	void NoteHexThatSplashesBurnTicks(const FSplashingHex& Hex);

	/** The hex above while it still holds: null once its time is up or its effect was taken off. */
	const FSplashingHex* HexThatSplashesBurnTicks() const;

	/** Make that hex splash for `Seconds` longer, when it is `Hexer`'s and one of `Curses`, whose effect was lengthened. */
	void LengthenHexThatSplashesBurnTicks(const AActor* Hexer, const TArray<FGameplayTag>& Curses, float Seconds);

	/**
	 * Mark the start and the end of paying a kill's Fervour (`UCataclysmFervour::GainOnOwnKill`). The Death trees' slice
	 * C4b1 (2026-11-25). While one is open, a gain is a kill's payment. COUNTED
	 * RATHER THAN A FLAG, so a payment made inside another leaves the outer one marked. A skill's own kill Fervour must
	 * open one too when it lands, as the coordinating session ruled.
	 */
	void BeginKillPayment() { ++KillPaymentsOpen; }
	void EndKillPayment() { KillPaymentsOpen = FMath::Max(0, KillPaymentsOpen - 1); }

	/** Whether a kill's Fervour is being paid now. See `BeginKillPayment`. */
	bool IsPayingForAKill() const { return KillPaymentsOpen > 0; }

	/**
	 * Note Fervour a decay just took. Each class's decay calls this: the Ravager's out of contact, the Death classes'
	 * after a kill, the Singularity's after a move and, since 2026-12-21, the War classes' out of combat.
	 * It raises `FervourDecayedEvent` once for each whole `FervourDecayedPerEvent` taken, counting across steps, so a
	 * decay of 1.25 a step raises it on every fourth (issue #2951). Nothing for an amount of nought or less.
	 */
	void NoteFervourDecayed(float Amount);

	/**
	 * Fervour Frenzy's drain took: raises `frenzy_drained` once for each 10 taken, counted across the steps that took
	 * them, as `NoteFervourDecayed` counts its 5. The War trees' engine slice E2 (2026-11-27), for Frenetic's "for every 10
	 * Fervour drained by the Frenzy state, automatically trigger a bonus strike" and Knife Dance. Called by
	 * `FCataclysmBerserkerStates::DrainStep` while the state is Frenzy.
	 */
	void NoteFrenzyDrained(float Amount);

	/** How much Frenzy's drain must take for one `frenzy_drained`: 10, Frenetic's sentence. */
	static constexpr float FrenzyDrainedPerEvent = 10.0f;

	/**
	 * One enemy in this character's Siphon (the Death trees' slice C2, 2026-11-25): when it entered, and when it was
	 * last within the Siphon's radius, both in world seconds. Kept by `FCataclysmSiphon::Step`.
	 */
	struct FSiphonMember
	{
		float EnteredAtSeconds = 0.0f;
		float LastInsideAtSeconds = 0.0f;
	};

	/** Who is in this character's Siphon now, kept by `FCataclysmSiphon::Step`. Empty for a character with none. */
	TMap<TWeakObjectPtr<AActor>, FSiphonMember>& SiphonMembers() { return SiphonMemberRecord; }
	const TMap<TWeakObjectPtr<AActor>, FSiphonMember>& SiphonMembers() const { return SiphonMemberRecord; }

	/** How many enemies are in this character's Siphon: the ones in the record that are still in the world. */
	int32 EnemiesInSiphon() const;

	/** Whether `Target` is in this character's Siphon. */
	bool HasInSiphon(const AActor* Target) const;

	/**
	 * The seconds counted toward this character's next Siphon pulse. Its effects that say "each second" are paid once
	 * a second (ruled 2026-11-25), so `FCataclysmSiphon::Step` adds each step's seconds here and pays at one.
	 */
	float SiphonPulseSeconds = 0.0f;

	/** The seconds counted toward Wade In's next payment, kept by `FCataclysmWadeIn::Step`. */
	float WadeInPulseSeconds = 0.0f;

	/**
	 * Count one step toward the next whole second, and answer whether that second has now passed. One clock for all a
	 * character does "every second" because time passed, so that several such effects act in the same moment and in one
	 * order (the owner's Masochist tree edit of 2026-12-21). What is left of a step is kept, as `SiphonPulseSeconds` is.
	 */
	bool CountTowardTheNextSecond(float StepSeconds);

	/**
	 * The Fervour gained above the maximum since the last whole second, and the health Life Leech restored in it.
	 * `UCataclysmFervour::RaisePool` and `UCataclysmLeech::PayOutStep` add to them; `UCataclysmNova::EachSecond` takes
	 * both to nought, whatever it does with them.
	 */
	float FervourOverflowedThisSecond = 0.0f;
	float HealthLeechedThisSecond = 0.0f;

	/**
	 * When and how much health each hit of an enemy's took since this character's last melee hit, oldest first. Written and
	 * emptied by `UCataclysmLeech`, for Flesh Craver.
	 */
	TArray<TPair<float, float>> HealthTakenByEnemyHits;

	/**
	 * On a character in somebody's Siphon: record that it deals `Percent` less until `UntilSeconds` (the Death trees'
	 * slice C2: Sapping Cold and Enfeeble). The largest of several Siphons holds, as one Siphon's effects do not stack
	 * with another's. Read by `UCataclysmDebuffs::DealLessPercentOn` through `SiphonDamageCutPercentNow`.
	 */
	void NoteSiphonDamageCut(float Percent, float UntilSeconds);

	/** The percent less this character deals now for the Siphons it is in, 0 to 100. */
	float SiphonDamageCutPercentNow() const;

	/**
	 * Record that a blow of `Striker`'s got through to THIS character, and
	 * whether it was a critical strike. Issue #1815, "your first hit against
	 * each enemy".
	 *
	 * KEPT ON THE CHARACTER STRUCK, so each enemy holds its own answer and an
	 * enemy that dies takes it with it. KEYED ON THE STRIKER'S ABILITY SYSTEM,
	 * not its actor: a player's ability system lives on its player state, and
	 * the lookup that asks later knows itself by its ability system.
	 *
	 * CALLED FROM `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`
	 * beside the Boss clock, where a blow has got through, on
	 * `UCataclysmCombatEvents::AttackerOf`.
	 *
	 * @param bAHit  whether it is a hit, as what sets off `Striker`'s on-hit rows is one: no tick and no blow returned
	 *         (`FCataclysmHitDelivery::IsAHitOfItsDealer`). ONLY A HIT IS A FIRST HIT, ruled 2026-12-23 in place of the
	 *         ruling of 2026-10-12 that a tick is one too. What is no hit is still written down as a blow that got through,
	 *         for what asks whom `Striker` damaged a moment ago.
	 *
	 * @return whether this was the first HIT of `Striker`'s to get through to
	 *         this character, which the hit's announcement carries as
	 *         `FCataclysmHitNotice::bFirstFromAttacker`. Issue #1833 group E
	 *         part 1: the record is written before the blow is announced, so
	 *         by `hit_dealt` it already holds this blow.
	 */
	bool NoteStruckBy(const UAbilitySystemComponent* Striker, bool bCritical, bool bAHit = true);

	/** Whether a hit of `Striker`'s has got through to this character: the first hit on it is used up. */
	bool WasHitBy(const UAbilitySystemComponent* Striker) const;

	/**
	 * While one lives, a blow of `Dealer`'s is being priced, and `Dealer` knows whether that blow is a hit. A row about "your
	 * first hit against each enemy" gives a blow that is no hit nothing: a tick never uses the first hit up, so without this
	 * every tick on an enemy never hit would have had the first hit's bonus. Asked by `WithTargetState`. 2026-12-23.
	 */
	struct CATACLYSM_API FPricingABlow
	{
		FPricingABlow(UCataclysmAbilitySystemComponent* InDealer, bool bAHit) : Dealer(InDealer)
		{
			if (Dealer)
			{
				bWas = Dealer->bBlowInHandIsNoHit;
				Dealer->bBlowInHandIsNoHit = !bAHit;
			}
		}
		~FPricingABlow()
		{
			if (Dealer)
			{
				Dealer->bBlowInHandIsNoHit = bWas;
			}
		}
		UE_NONCOPYABLE(FPricingABlow);

	private:
		UCataclysmAbilitySystemComponent* Dealer = nullptr;
		bool bWas = false;
	};

	/**
	 * This character set off `Trap`, a skill trap of the player whose ability system is `TrapsPlayer`, for the
	 * `Triggering`th time that trap has gone off (`ACataclysmMinion::SkillTrapTriggersMade`). The Saboteur's device
	 * conditions, 2026-11-25, for Ambush: "+5% trap damage per point against enemies that have not yet triggered one of
	 * your traps". ONLY THE FIRST IS KEPT, per player, and nothing clears it. Called by
	 * `ACataclysmMinion::TriggerSkillTrap` for the enemy that set the trap off, once its cast has started.
	 */
	void NoteTriggeredATrapOf(const UAbilitySystemComponent* TrapsPlayer, const AActor* Trap, int32 Triggering);

	/**
	 * Whether this character has set off a skill trap of `TrapsPlayer`'s before the triggering whose blow it is taking:
	 * `Trap`'s `Triggering`th. False with no record, and false when the first triggering it set off is that one, so all
	 * of that triggering's blows on it, a late one included, find it "not yet triggered". THE TRIGGERING AND NOT THE
	 * TRAP, the coordinating session's ruling of 2026-11-25: a trap that rearms and is set off again by the same enemy is
	 * not that enemy's first, because by then it has triggered one of your traps.
	 */
	bool TriggeredATrapOfOtherThan(const UAbilitySystemComponent* TrapsPlayer, const TWeakObjectPtr<const AActor>& Trap,
								   int32 Triggering) const;

	/**
	 * Rendering Blows, the Ravager's `Ravager_capstone_50` option 1. Issue
	 * #1515: "Every third melee hit on the same enemy removes half its Armor for 6
	 * seconds, and for those 6 seconds you have that Armor yourself" (the owner,
	 * 2026-12-21). The rows carry the 50 and the 6 on these two stats; the third
	 * is `RendEveryHits`; the armour taken is `ArmourTakenNow`.
	 */
	static const TCHAR* RendPercentStat;
	static const TCHAR* RendSecondsStat;
	static constexpr int32 RendEveryHits = 3;

	/**
	 * Count a landed melee hit of `Striker`'s on THIS character, and on every
	 * third one remove the striker's share of this character's armour for the
	 * striker's seconds.
	 *
	 * KEPT ON THE CHARACTER STRUCK and keyed by the striker, like `StruckBy`, so
	 * each enemy counts each attacker apart and a sweep counts once on every
	 * enemy it hits: a sweep is one blow per enemy. Only a striker holding the
	 * stat is counted. The count has no time limit and outlives the removal.
	 *
	 * THE THIRD HIT IS NOT ITSELF REDUCED. This is called after the blow is
	 * resolved, so the removal meets the fourth.
	 *
	 * IT REFRESHES AND DOES NOT STACK: a new removal starts the seconds again,
	 * and the share is the larger of the running one and the new one, never the
	 * two combined. Ruled 2026-09-24.
	 *
	 * CALLED FROM `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` for a
	 * melee blow that is not damage over time and was not evaded.
	 */
	void NoteLandedMeleeHitFrom(UCataclysmAbilitySystemComponent* Striker);

	/**
	 * Record that this character has `Amount` of `Enemy`'s armour for `Seconds`. ONE ENTRY AN ENEMY: a new one from the same
	 * enemy replaces the last, as the removal on that enemy is refreshed and never added to. The entry outlives the enemy,
	 * because the sentence states the seconds and nothing else.
	 */
	void TakeArmourFrom(const UAbilitySystemComponent* Enemy, float Amount, float Seconds);

	/** The armour taken from enemies that this character has now, summed over the enemies, and the seconds the last of it
	 *  has left. Nought for both when it has none. */
	float ArmourTakenNow() const;
	float ArmourTakenSecondsLeft() const;

	/**
	 * The share of this character's armour removed right now, 0 to 100, or 0
	 * when none is. Read where armour reduces a blow, and by the heads-up
	 * display. NOT A DEBUFF: no tag, so nothing that counts or copies debuffs
	 * sees it.
	 *
	 * RENDING BLOWS AND THE STACKS PLACED ON IT SUM, clamped at 100. Issue
	 * #1833, phase 2, ruled 2026-09-24. Rending Blows keeps its own rule
	 * against itself: a new removal takes the larger share, never the sum.
	 */
	float ArmourRemovedPercentNow() const;

	/**
	 * `Applier` has just applied `Ailment` to this character, as a new effect or
	 * as a refresh of one already running: take what `Applier`'s worn rows hang
	 * on that ailment. Issue #1833, ruled 2026-10-06.
	 *
	 * THE RIDERS ARE THE CARRIER'S RECORD OF ONE APPLIER, PER AILMENT, and they
	 * count only while the carrier holds the ailment's tag, which is asked when
	 * they are read. So they end when the ailment ends, by time, by a cleanse or
	 * by death, with nothing here to take them back.
	 *
	 * AN APPLIER WITH NOTHING TO HANG TAKES DOWN ONLY ITS OWN. Its application
	 * leaves another character's riders standing, and removes its own: an item
	 * taken off stops paying at the wearer's next application, and until then
	 * the riders last the rest of the ailment, as ruled.
	 *
	 * NOT ON THE AILMENT'S OWN EFFECT, which is where a pin carries its
	 * increase. A damage over time effect is periodic, and a periodic effect
	 * EXECUTES its modifiers every tick rather than holding them, so a modifier
	 * beside the damage would be added again each tick and never taken back.
	 */
	void ReceiveAilmentRiders(const FGameplayTag& Ailment,
							  const UCataclysmAbilitySystemComponent* Applier);

	/**
	 * What the riders this character carries move one of its numbers by now, in
	 * percent, summed over the ailments it holds at this moment.
	 */
	float AilmentRiderPercentNow(ECataclysmAilmentRider Kind) const;

	/** The same for any ability system: nought for one that is not this class. */
	static float AilmentRiderPercentOn(const UAbilitySystemComponent* Carrier,
									   ECataclysmAilmentRider Kind);

	/**
	 * What rides on ONE ailment this character carries, for one kind: nought
	 * when it does not hold that ailment now. The carrier's side of a rider,
	 * for a reader that asks about one ailment, as the spread at a death does.
	 */
	float AilmentRiderPercentCarriedOn(const FGameplayTag& Ailment,
									   ECataclysmAilmentRider Kind) const;

	/** What this character's worn rows hang on `Ailment`, for one kind, summed. */
	float AilmentRiderPercentFor(const FGameplayTag& Ailment,
								 ECataclysmAilmentRider Kind) const;

	/**
	 * `Applier` is applying `Debuff` to this character, as a new effect or as a
	 * refresh of one already running, and its row states `Percent` less damage
	 * dealt by an enemy carrying a debuff of its. Ruled 2026-10-13. Called by
	 * `UCataclysmDebuffs::NoteLaid`, BEFORE the debuff's tag is put on.
	 *
	 * THE CARRIER'S RECORD OF ONE APPLIER, PER DEBUFF, as `ReceiveAilmentRiders`
	 * keeps one for an ailment, and it counts only while the carrier holds the
	 * debuff's tag, which is asked when it is read. So it ends when the debuff
	 * ends, by time, by a cleanse or by death, and a refresh keeps it.
	 *
	 * A FRESH APPLICATION STARTS WITH NOTHING: the record of a debuff that has
	 * ended is still here, and is removed before anything else.
	 *
	 * AN APPLIER WITH NOTHING TO HANG TAKES DOWN ONLY ITS OWN, and nobody
	 * (`Applier` null: a spread's copy, a minion's or a zone's without Conduit)
	 * takes down nothing. Another character's application leaves the record
	 * standing for as long as the debuff is carried.
	 */
	void ReceiveDebuffDamageCut(const FGameplayTag& Debuff,
								const UCataclysmAbilitySystemComponent* Applier, float Percent);

	/**
	 * The percent less this character deals now for the debuffs it carries, 0
	 * to 100. ONE CUT HOWEVER MANY DEBUFFS: the largest of the records whose
	 * debuff it holds at this moment, and never their sum.
	 */
	float DebuffDamageCutPercentNow() const;

	/**
	 * Every cut on what this character deals now, one by one, and what a blow of its sends of its attack damage's base
	 * after them all; empty when it carries none. The text of a boss's fight-log line
	 * (`ACataclysmEnemyCharacter::NoteDamageCutsIfChanged`), added after the owner's seventh play of the Psyker's fight,
	 * 2026-12-06, when every blow it sent was 0.8 of its designed share and nothing in the log said why.
	 *
	 * Each cut is named by what it is and its percent: a debuff's (its tag, the stat that set it, and who laid it), a
	 * Siphon's (its stat), an ailment's damage-dealt rider (the ailment's tag and who laid it), and the attack damage
	 * held below its base, which is where Weaken works. THE ROW IS NOT NAMED: a stat's modifiers record only the kind
	 * of source they came from, so the stat and the character who laid the cut are the most this can say.
	 */
	FString DamageCutsDescription() const;

	/** Whether a critical strike of `Striker`'s has got through to it. */
	bool WasCriticallyStruckBy(const UAbilitySystemComponent* Striker) const;

	/**
	 * How long after its last hit, dealt or taken, a character stays in combat.
	 * Issue #1815.
	 *
	 * ONE MEANING OF "IN COMBAT" FOR THE WHOLE GAME. The design document
	 * already says "after 3 seconds out of combat" for the Berserker's Fervour,
	 * and the genre's windows run from 3 to 5 seconds (Path of Exile's
	 * "recently" is 4, Diablo IV's Fortify decays "after five seconds out of
	 * combat"). Ruled under the owner's delegation on 2026-09-23.
	 *
	 * THE BERSERKER'S FERVOUR DECAY SHOULD READ THIS when the Berserker is
	 * built, rather than a 3 of its own.
	 */
	static constexpr float CombatLapseSeconds = 3.0f;

	/**
	 * Record that a blow of this character's has just reached another, whatever
	 * became of it. Issue #1815. Stamped beside the struck character's
	 * `NoteHitTaken`, on `AttackerOf`, so both sides of one blow enter combat
	 * together, evaded and blocked blows included.
	 */
	void NoteHitDealt();

	/**
	 * How long the current combat has lasted, in seconds, or -1 when the
	 * character is out of combat or there is no world. Issue #1815.
	 */
	float SecondsInCombat() const;

	/**
	 * Seconds of combat held, for `combat_seconds_held` (Grinding Advance, the War trees' engine slice E3, 2026-11-27):
	 * what was carried into this combat plus how long it has lasted while in combat; out of combat, what was held when it
	 * lapsed less a second for each second since -- half a second under `combat_seconds_fall_slower` -- and never below
	 * nought. Nought for a character never in combat, -1 with no world.
	 */
	float CombatSecondsHeld() const;

	/** `combat_seconds_fall_slower`, Grinding Advance's 5-point flag. Read unconditioned, with no tags. War trees E3. */
	static const TCHAR* CombatSecondsFallSlowerStat;

	/**
	 * How long the character has been out of combat, in seconds, or -1 when it
	 * is in combat or cannot be read. Issue #1815. With no combat event since
	 * its spawn or revival, it counts from that.
	 */
	float SecondsOutOfCombat() const;

	/**
	 * Write maximum health from its whole stat line with the character's state
	 * now, plus any health Water to Blood converted. Issue #1815: "Each active
	 * minion reduces your maximum HP by 3%-6%".
	 *
	 * WHY IT EXISTS. `UCataclysmPlayerClassStats::ApplyTo` folds every stat with
	 * no character state, so a conditioned or scaled `max_health` row is worth
	 * nothing in the fold. This asks the pipeline with `CurrentConditions`, so
	 * every bucket and every condition reaches the attribute.
	 *
	 * CALLED AT THE END OF `ApplyTo` AND FROM EACH REGENERATION STEP, because no
	 * event marks a minion arriving or leaving. Nothing is recorded for
	 * `max_health` on a character with no row for it, and then this does
	 * nothing, which is every creature and minion in the game.
	 *
	 * CURRENT HEALTH IS NOT MOVED, ruled under the owner's delegation on
	 * 2026-09-23: a lowered maximum does not take health away, as for every
	 * pool (issue #1757), and a raised one does not refill it.
	 */
	void RefreshLiveMaximumHealth();

	/**
	 * Whether any `max_health` row is conditioned or scaled, which is when the
	 * regeneration step has to refresh it. Issue #1815.
	 */
	bool MaximumHealthMovesWithState() const;

	/** What Water to Blood added to maximum health at the last stat refresh. */
	void SetConvertedManaToHealth(float Converted) { ConvertedManaToHealth = Converted; }

	/**
	 * How long ago `Striker`'s most recent blow got through to this character,
	 * in seconds, or -1 if none has. Issue #1515, Set Upon and Set the Pack On:
	 * "enemies you have damaged in the last 2 seconds".
	 *
	 * THE RECORD `NoteStruckBy` WRITES FOR EVERY BLOW, WITH THE TIME KEPT, rather than a second
	 * record beside it, ruled on 2026-09-23 under the owner's delegation: one
	 * record means "struck by you" and "damaged by you" cannot disagree about
	 * one blow. Each striker's entry is overwritten by its next blow, and the
	 * record is cleared on revival, so nothing needs to prune it.
	 */
	float SecondsSinceStruckBy(const UAbilitySystemComponent* Striker) const;

	/**
	 * How long ago `Striker`'s FIRST blow got through to this character, in
	 * seconds, or -1 if none has. Ruled 2026-10-12 under the owner's delegation,
	 * for "Enemies that survive more than 5 seconds after first being hit gain
	 * 20%-40% increased damage".
	 *
	 * A SECOND RECORD BESIDE `StruckBy`, WRITTEN ONCE. `StruckBy` holds each
	 * striker's most recent blow and is overwritten by the next, so the time of
	 * the first cannot be read from it. `NoteStruckBy` writes this one only on
	 * the call that returns true.
	 *
	 * SO ONLY A HIT STARTS IT, as it alone uses the first hit up (`WasHitBy`): no
	 * tick, no blow returned, no row's answer to an event and no consequence of a
	 * death. Cleared where `StruckBy` is cleared, on revival, and nowhere else:
	 * leaving combat does not clear it.
	 *
	 * READ BY `UCataclysmVitalAttributeSet::PostGameplayEffectExecute` ON THE
	 * CHARACTER THAT THREW A BLOW, asked about the character taking it, into
	 * `FCataclysmIncomingHit::SecondsSinceDefenderFirstStruckAttacker`.
	 */
	float SecondsSinceFirstStruckBy(const UAbilitySystemComponent* Striker) const;

	/**
	 * `enemies_immune_to_you_after_seconds`: how many seconds after this
	 * character's first hit on an enemy that enemy becomes immune to this
	 * character's damage. Ruled 2026-10-12 under the owner's delegation, for
	 * "Enemies that have been alive for more than 15 seconds become immune to
	 * your damage until you disengage for 3 seconds". The row states the 15,
	 * flat. Nought or less is no such rule, which is every character without
	 * the row. No gameplay attribute and no base; on
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 *
	 * THE 3 SECONDS ARE NOT A STAT. "Disengage for 3 seconds" is this
	 * character out of combat, and `CombatLapseSeconds` is how long that takes.
	 *
	 * `tools/generate_datatables.py` holds the same name in
	 * `ENEMIES_IMMUNE_AFTER_SECONDS_STAT`. See `IsImmuneToDamageOf`.
	 */
	static const TCHAR* EnemiesImmuneAfterSecondsStat;

	/**
	 * Whether THIS character has become immune to the damage of `Attacker`.
	 * Ruled 2026-10-12, for the sentence quoted above.
	 *
	 * TRUE WHEN ALL OF THESE HOLD. `Attacker` is another character, and holds
	 * `EnemiesImmuneAfterSecondsStat` above nought. This character holds an
	 * engagement time for `Attacker` that still stands (see
	 * `SecondsSinceEngagedBy`). And that time is at least the stat's seconds
	 * ago: AT LEAST, the comparison `OpponentFirstStruckByYouSecondsAgo` makes.
	 *
	 * SO A CHARACTER `Attacker` HAS NEVER STRUCK IS NEVER IMMUNE TO IT, and the
	 * moment `Attacker`'s combat lapses every character is open to it again:
	 * nothing is cleared then, the time simply no longer stands.
	 *
	 * READ WHERE A BLOW IS RESOLVED, beside the other immunities in
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`, on
	 * `UCataclysmCombatEvents::AttackerOf`; by
	 * `UCataclysmSkillEffects::ReduceHealthDirectly`, which is how an execute
	 * takes health; and by the heads-up display for the word under a
	 * creature's health bar.
	 */
	bool IsImmuneToDamageOf(const UAbilitySystemComponent* Attacker) const;

	/**
	 * This character has just refused a blow as immune to its attacker: write its maximum health again from the
	 * ailment riders that still count. Ruled 2026-10-12: "on an enemy that is immune to the wearer, the wearer's
	 * ailments and their riders take nothing either, the 'maximum health removed' rider included".
	 *
	 * `RewriteMaximumHealthForAilments` LEAVES OUT THE RIDER OF AN APPLIER THIS CHARACTER IS IMMUNE TO, so a
	 * maximum such a rider was holding down returns here. Health is not raised with it: what the lowering took
	 * before the immunity began stays taken.
	 *
	 * WHY HERE. Nothing announces the moment a character becomes immune; it happens by time passing. A refused
	 * blow is the first thing that shows it, and an ailment's own tick is such a blow.
	 *
	 * NOTHING ANNOUNCES THE END OF THE IMMUNITY EITHER, AND NOTHING IS WRITTEN THEN. The rider counts again from
	 * the next time the maximum is written: its applier's next application or refresh of that ailment
	 * (`ReceiveAilmentRiders`), that ailment's tag arriving or leaving, or the next blow this character refuses
	 * from anyone. `docs/DECISIONS.md`, 2026-10-12, states the option not taken.
	 */
	void NoteBlowRefusedAsImmune();

	/**
	 * How long ago `Striker`'s first blow of ITS CURRENT COMBAT got through to
	 * this character, in seconds, or -1 when no such time stands. Ruled
	 * 2026-10-12.
	 *
	 * A THIRD RECORD BESIDE `StruckBy` AND `FirstStruckBy`, because neither is
	 * this: the first is overwritten by every blow, and the second is never
	 * written again, so it cannot give an enemy "a fresh 15 seconds" after the
	 * striker has disengaged.
	 *
	 * A TIME STANDS WHILE THE STRIKER HAS BEEN IN COMBAT WITHOUT A BREAK SINCE
	 * IT WAS WRITTEN: the striker is in combat now, and the time is not older
	 * than the start of that combat. `NoteStruckBy` writes the time when none
	 * stands, and leaves a standing one alone. ONLY A HIT WRITES IT, as only a
	 * hit writes `FirstStruckBy` (2026-12-23).
	 *
	 * NOTHING IS CLEARED WHEN THE STRIKER'S COMBAT LAPSES. The time stops
	 * standing at that moment and is overwritten by the striker's next blow to
	 * get through. The whole record is cleared with `StruckBy`, on this
	 * character's revival.
	 */
	float SecondsSinceEngagedBy(const UAbilitySystemComponent* Striker) const;

	/**
	 * Hold a parcel of delayed damage: `Amount` of health this character is to lose evenly over `Seconds`, counted
	 * from now. Ruled 2026-10-12, for "25%-50% of damage taken is dealt over 4-8 seconds". Called by
	 * `UCataclysmDelayedDamage::DelayShare` with the share it took off a blow.
	 *
	 * EACH PARCEL KEEPS ITS OWN AMOUNT, ITS OWN SECONDS AND THE TIME IT WAS TAKEN. So parcels add up and overlap,
	 * a later blow changes nothing of what an earlier one owes, and a parcel keeps the seconds it was taken with
	 * when the row's figure changes or the gear comes off.
	 *
	 * AND `DungeonBeingWalked` AS IT WAS TAKEN, as a kept stack does. That comparison is what "leaving the dungeon
	 * clears it" is: nothing calls this component when a dungeon is left, and
	 * `ACataclysmDungeonGameMode::LeaveEmpireDungeon` was not edited for it. `DelayedDamageOwed` answers nought
	 * for a parcel of another dungeon and `TakeDelayedDamageDue` removes it. A new floor of the same dungeon
	 * changes nothing.
	 *
	 * NOT AN AILMENT AND NOT A GAMEPLAY EFFECT, so nothing that counts, cleanses, shortens or lengthens debuffs
	 * sees it.
	 *
	 * @param bSwallowed whether The Maw's Swallowed Pain put it off, which `ForgetSwallowedDamage` asks
	 * @return false, holding nothing, for an amount or seconds of nought or less and for a component with no world
	 */
	bool HoldDelayedDamage(float Amount, float Seconds, bool bSwallowed = false);

	/**
	 * What this character still owes of its delayed damage, as of the last time it was drained: every parcel's
	 * amount less what has been taken of it. Parcels taken in a dungeon that is not the one walked now count for
	 * nothing. `UCataclysmCombatOverlay::OwedTextFor` shows it.
	 */
	float DelayedDamageOwed() const;

	/**
	 * Work out what every parcel owes for the time since it was last drained, mark it taken, and answer the sum.
	 * `UCataclysmDelayedDamage::DrainStep` writes the answer to health. Parcels of a dungeon that is not the one
	 * walked now are removed and owe nothing, and a parcel is removed when its last part is taken.
	 *
	 * @param bOutTheDoubles whether any of what is due was taken from a blow of the player's corrupted double (#2693)
	 *
	 * BY THE WORLD'S CLOCK AND NOT BY THE LENGTH OF A STEP, through `DelayedDamageOwedBy`. So a step that arrives
	 * late takes what the late time owes, and a parcel is empty at the first step at or after its seconds.
	 */
	float TakeDelayedDamageDue(bool* bOutTheDoubles = nullptr);

	/**
	 * Empty the store, and the damage held back with it. A death does this.
	 *
	 * @return what was still owed, every dungeon's parcels and the held-back damage counted
	 */
	float ClearDelayedDamage();

	/**
	 * Long Hold, the Ravager's third choice at 50 points, 2026-12-22: "While an enemy is within 4 metres of you, half of
	 * what each hit would take from your health is held back, up to half your maximum health. Each kill removes held-back
	 * damage worth 2% of your maximum health for every enemy within 4 metres. Once no enemy is that close, the rest is
	 * taken from you over 4 seconds, and that can kill you."
	 *
	 * The share of a hit, in percent; how near an enemy must be, in metres; the most that is held, in percent of maximum
	 * health; the seconds the rest is taken over; and what a kill removes for each enemy near, in percent of maximum
	 * health. Flat, asked with no tags, no gameplay attribute and no base.
	 */
	static const TCHAR* DamageHeldWhileEnemiesNearPercentStat;
	static const TCHAR* DamageHeldWithinMetresStat;
	static const TCHAR* DamageHeldMostHealthPercentStat;
	static const TCHAR* DamageHeldReleasedSecondsStat;
	static const TCHAR* DamageHeldRemovedOnKillHealthPercentStat;

	/**
	 * How many living enemies stand within `Metres` of this character, measured as every row that counts enemies in reach
	 * measures: from its place to theirs. `Slain`, when given, is counted too if it fell within that distance, and once
	 * only, whether or not it already reads as dead.
	 */
	int32 LivingEnemiesWithinMetres(float Metres, const AActor* Slain = nullptr) const;

	/** How much of a hit that would take `ToHealth` Long Hold would hold back now. Nothing is held by asking. */
	float DamageThatWouldBeHeldBack(float ToHealth) const;

	/**
	 * Hold `Amount` back. The seconds and the metres are remembered as the rows state them now, so what is held is taken
	 * the same way when the choice is taken back. @return false, holding nothing, without a world or an amount
	 */
	bool HoldBackDamage(float Amount);

	/** What is held back now. Damage held in a dungeon that is not the one walked now counts for nothing. */
	float DamageHeldBack() const;

	/**
	 * What of the held-back damage falls due since the last call, marked as taken. `UCataclysmDelayedDamage::DrainStep`
	 * writes the answer to health.
	 *
	 * NOTHING WHILE A LIVING ENEMY IS WITHIN THE METRES. When none is, what is held then is spread evenly over the
	 * seconds. An enemy that comes that close stops it, and the next time none is there the rest is spread over the whole
	 * seconds again. NOTHING EITHER WHILE THE CHARACTER TAKES NO DAMAGE: it waits and goes on at the same rate.
	 */
	float TakeHeldBackDamageDue(bool* bOutTheDoubles = nullptr);

	/** Remove what a kill of `Slain` removes from the held-back damage. @return how much was removed */
	float RemoveHeldBackDamageForAKill(const AActor* Slain);

	/**
	 * How much of a parcel of `Amount` over `Seconds` has fallen due `SecondsSinceTaken` after it was taken.
	 *
	 * PURE ARITHMETIC. Evenly: `Amount` times the share of the seconds that has passed. Nought at or before the
	 * moment it was taken, and the whole amount at its seconds and after, and for seconds of nought or less.
	 */
	static float DelayedDamageOwedBy(float Amount, float SecondsSinceTaken, float Seconds);

	/**
	 * Record that this character has just used the skill in its Support slot. Issue #1815, for the
	 * movement rows issue #1821 unblocked.
	 *
	 * THE ROW IS "Using your support ability grants you 10%-20% increased movement speed for 3 seconds". Raises the action event `support_skill`, which
	 * `action_events()` in `tools/generate_datatables.py` derives from the
	 * condition `seconds_after_support_skill`, and which asks the player's movement speed again on
	 * the frame of the event.
	 */
	void NoteSupportSkillUsed();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceSupportSkillUsed() const;

	/**
	 * Record that this character has just used the skill in its Movement slot. Issue #1815, for the
	 * movement rows issue #1821 unblocked.
	 *
	 * THE ROW IS "After you use a movement ability you lose 50% movespeed for 3 seconds". Raises the action event `movement_skill`, which
	 * `action_events()` in `tools/generate_datatables.py` derives from the
	 * condition `seconds_after_movement_skill`, and which asks the player's movement speed again on
	 * the frame of the event.
	 */
	void NoteMovementSkillUsed();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceMovementSkillUsed() const;

	/**
	 * Record that this character's movement skill has just ENDED, a use that was paid for. The Death trees' slice C6b2
	 * (2026-11-25), for Arrival's `seconds_after_movement_skill_ends`. Called by `UCataclysmMovementSkill::EndAbility`.
	 * Raises the action event `movement_skill_ends`, which `action_events()` in `tools/generate_datatables.py` derives
	 * from that condition.
	 */
	void NoteMovementSkillEnded();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceMovementSkillEnded() const;

	/**
	 * One of this character's own followers was killed: a minion, an imp or a thrall, not a gadget or a trap, which
	 * raise `gadget_destroyed` or nothing. The Death trees' slice C6d2 (2026-11-25), as ruled (P1). Records when, for
	 * `seconds_after_minion_death`, and raises the action event `minion_death` with the follower's tags and the body,
	 * which is still standing, so a row may ask how far away it fell. Called by
	 * `UCataclysmVitalAttributeSet` before the follower's own `HandleDeath`, beside the Fervour for losing it, AND by
	 * `UCataclysmSkillTemplate::DetonateOwnMinionsWhere` for each minion a skill detonates, before it explodes: Marrow
	 * Feast's "dies or is detonated" (the Death skills merge, a judgement that a detonation is one way a minion dies).
	 */
	void NoteMinionDied(const AActor* Body, const FGameplayTagContainer& FollowerTags);

	/** Seconds since `NoteMinionDied` last ran, or -1 for never. */
	float SecondsSinceMinionDied() const;

	/**
	 * Fervour kept free for a follower about to be taken or raised, while the followers released to make its room go
	 * off. The Necromancer tree edit's change 7, 2026-12-21. `UCataclysmCommand::HasRoomToReserve` counts it beside what
	 * the followers hold back, so nothing a release sets off -- a husk Living Bombs raises, a skeleton risen from a kill
	 * -- takes the room the release made. Set only by `UCataclysmCommand::ReleaseOldestUntil`, around each release, and
	 * nought at every other moment.
	 */
	float FervourKeptForAComingFollower = 0.0f;

	/**
	 * The world's time when one of this character's minions last took a hit for it (Bone Armour, the Necromancer tree edit of
	 * 2026-12-21, `UCataclysmNecromancerArmy::LeftAfterAMinionTakes`); below nought for never.
	 */
	double MinionTookAHitAtSeconds = -1.0;

	/**
	 * The enemies this character has hit since its minions last struck with it (Strength in Numbers, the same edit), for
	 * `UCataclysmNecromancerArmy::StrikeWithYou`.
	 */
	TArray<TWeakObjectPtr<AActor>> StruckForItsMinions;

	/** A hit on one of this character's minions whose parts wait to be sent: who dealt it, whom it struck, how much. */
	struct FDividedHit
	{
		TWeakObjectPtr<AActor> Attacker;
		TWeakObjectPtr<AActor> Struck;
		/** The share of its maximum health each of the other minions loses to it. */
		float Share = 0.0f;
	};

	/** Bound Bones (the same edit): this frame's hits on this character's minions, for `SendDividedHits` to send on. */
	TArray<FDividedHit> DividedHits;

	/**
	 * THE SHADOW'S DEATHMARK AND TWO MARKS, the Death trees' slice C6e (2026-11-25), as ruled (Q5): "The strongest enemy
	 * within 15 metres is marked ... When it dies, the mark moves to the strongest enemy within 10 metres." A mark of
	 * this character's own, kept on it, separate from War's Deathmark (which marks whatever War crits, for everyone).
	 *
	 * STICKY: a mark is chosen only while this character holds fewer than its count (`ShadowMarksStat`, 1 for Deathmark
	 * and 1 more for Two Marks), and is kept until its creature dies. Called at every regeneration step: marks on the
	 * dead or the gone are dropped, any over the count are dropped, and each empty one is given the strongest enemy
	 * within 15 metres (`UCataclysmDebuffs::StrongestEnemyNear`) not already marked. With no count, every mark is lifted.
	 */
	void MaintainShadowMarks();

	/** A creature this character marked is dying: its mark moves to the strongest unmarked enemy within 10 metres of it, or is lifted for the next step to fill. */
	void MoveShadowMarkFrom(const AActor* Dying);

	/** Every character that marked `Dying` moves its mark, as `MoveShadowMarkFrom` says. Called where a death begins. */
	static void MoveShadowMarksOff(const AActor* Dying);

	/** Whether this character holds a mark on `Creature`: the condition `target_marked_by_you`. */
	bool HoldsShadowMarkOn(const AActor* Creature) const;

	/** How many marks this character holds now. */
	int32 ShadowMarksHeld() const;

	/** Whether some character's Shadow mark is on this one: the "Marked" label under its health bar. */
	bool IsShadowMarked() const;

	/** The stat naming how many marks a character holds: Deathmark's 1, and Two Marks' 1 more. */
	static const TCHAR* ShadowMarksStat;

	/**
	 * LETHAL DOSE, the Death trees' slice C6e (2026-11-25), as ruled (Q8): the per cent of this character's critical
	 * strike multiplier's INCREASED bucket a Poison or Bleed its critical strike applies takes as increased damage over
	 * time (50, "at half their value"). Read by `UCataclysmAilments::RollOnLandedBlow`.
	 */
	static const TCHAR* CritIncreasesToAilmentsStat;

	/**
	 * While a Poison or Bleed of a critical strike of this character's is being applied: the increased damage over time,
	 * in percentage points, Lethal Dose lends it. Nought at every other moment. Set by
	 * `UCataclysmAilments::RollOnLandedBlow` around the application, read by
	 * `UCataclysmSkillEffects::DamageOverTimeNumbers`, which adds it to `dot_damage`'s increased bucket.
	 */
	float AilmentIncreasePercentLentByCritical = 0.0f;

	/**
	 * The increased damage over time, in percentage points, Lethal Dose lends a Poison or Bleed of `Lender`'s critical
	 * strike: `CritIncreasesToAilmentsStat`'s share of the critical strike multiplier's increases, nought without the
	 * stat. `UCataclysmAilments::RollOnLandedBlow` asks this; public so the stat exemption probe reads the same answer
	 * (window death3-w3).
	 */
	static float LethalDoseLentBy(const UCataclysmAbilitySystemComponent* Lender);

	/**
	 * INTERPOSE, the Death trees' slice C6e (2026-11-25), as ruled (Q9): the chance in per cent that a hit aimed at
	 * this character is taken instead by its nearest minion within 3 metres. Read by
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`.
	 */
	static const TCHAR* InterposeChanceStat;
	static constexpr float InterposeReachCm = 300.0f;

	/** "The strongest enemy within 15 metres", and "the strongest enemy within 10 metres" of the one that died. */
	static constexpr float ShadowMarkReachCm = 1500.0f;
	static constexpr float ShadowMarkMoveCm = 1000.0f;

protected:
	/** The creatures this character has marked, in the order marked. */
	TArray<TWeakObjectPtr<AActor>> ShadowMarks;

	/** On a marked creature: every character whose mark is on it. */
	TArray<TWeakObjectPtr<UCataclysmAbilitySystemComponent>> ShadowMarkedBy;

	/** Put a mark on `Creature` and tell it who marked it, or lift it. */
	void AddShadowMark(AActor* Creature);
	void LiftShadowMark(AActor* Creature);

public:

	/**
	 * Record that this character has just used a skill carrying `Type.Spell`. Issue #1815, for the
	 * movement rows issue #1821 unblocked.
	 *
	 * THE ROW IS "Casting a spell grants 5%-10% increased movement speed for 3 seconds". Raises the action event `spell`, which
	 * `action_events()` in `tools/generate_datatables.py` derives from the
	 * condition `seconds_after_spell`, and which asks the player's movement speed again on
	 * the frame of the event.
	 */
	void NoteSpellCast();

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceSpellCast() const;

	/**
	 * Record that this character has just was hit by a melee attack. Issue #1815, for the
	 * movement rows issue #1821 unblocked.
	 *
	 * THE ROW IS "After being hit by a melee attack you gain 10%-20% increased movement speed for 2 seconds". Raises the action event `melee_hit_taken`, which
	 * `action_events()` in `tools/generate_datatables.py` derives from the
	 * condition `seconds_after_melee_hit_taken`, and which asks the player's movement speed again on
	 * the frame of the event.
	 */
	void NoteMeleeHitTaken(bool bLanded);

	/**
	 * The same, for a blow that landed. Kept as a form of its own rather than
	 * a default argument, because a default does not change a function's type:
	 * `CataclysmDeathTests.cpp` stores this one's address as a pointer to a
	 * member taking no arguments, in its table of event windows. Issue #1833.
	 */
	void NoteMeleeHitTaken() { NoteMeleeHitTaken(true); }

	/**
	 * The same, naming the attacker, for a row placing stacks on it. Issue
	 * #1833, phase 2: "Each melee hit you take reduces the attacker's damage by
	 * 3%-5% for 3 seconds". Null for a blow that is damage over time, which is
	 * not a hit (ruled 2026-09-24), so a tick places nothing.
	 */
	void NoteMeleeHitTaken(bool bLanded, const AActor* Attacker);

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceMeleeHitTaken() const;

	/**
	 * Record that this character has just stunned, knocked down or displaced a character. Issue #1815, for the
	 * movement rows issue #1821 unblocked.
	 *
	 * THE ROW IS "Applying a CC effect grants 10%-20% increased movement speed for 3 seconds". Raises the action event `crowd_control`, which
	 * `action_events()` in `tools/generate_datatables.py` derives from the
	 * condition `seconds_after_crowd_control`, and which asks the player's movement speed again on
	 * the frame of the event.
	 */
	void NoteCrowdControlApplied();

	/**
	 * A crowd control effect landed on this character, or was refused by its immunity: raises `crowd_control_taken` or
	 * `crowd_control_refused`, with `From` -- whose act it was -- as the event's own character, so a row may strike it
	 * back. The War trees' slice E1 (2026-11-27). See `UCataclysmSkillEffects::NoteCrowdControlReceived`.
	 */
	void NoteCrowdControlReceived(AActor* From, bool bRefused);

	/** How long ago that was, in seconds, or -1 if it has never happened. */
	float SecondsSinceCrowdControlApplied() const;

	/**
	 * Record that this character has just moved `Enemy`. The Singularity's tree (2026-12-21): "each enemy you move (pull,
	 * push or knock down, steady pulls included)".
	 *
	 * WHETHER IT WAS A MOVE IS NOT ASKED HERE. `UCataclysmSkillEffects::NoteEnemyMoved` decides it, and is what a skill,
	 * an area and a chain call.
	 *
	 * EVERY MOVE STARTS BOTH CLOCKS AGAIN: the one `seconds_after_enemy_moved` reads, and the wait before Fervour decays
	 * (`NoteMoveDecayRestarted`). A steady pull calls this every frame, so both stay at nought while it draws somebody.
	 *
	 * WHAT A MOVE PAYS COMES AT MOST ONCE A SECOND FOR EACH ENEMY, however many pulls, pushes and knockdowns reach it: the
	 * Fervour (`UCataclysmFervour::GainOnEnemyMoved`), and the event `enemy_moved` that action rows answer, which names
	 * the enemy. `action_events()` in `tools/generate_datatables.py` derives the event from the condition's name.
	 */
	void NoteEnemyMoved(AActor* Enemy);

	/** What the Singularity's nodes about moves remember between two of them. Kept by `UCataclysmEnemyMoves`. */
	FCataclysmEnemyMoveState EnemyMoves;

	/** The skill that holds this creature under the floor, while it does. See `UCataclysmMovementSkill::BlinkHeldUnderSecondsStat`. */
	TWeakObjectPtr<const UObject> HeldUnderTheFloorBy;

	/** The eyes this character has open, the oldest first. Kept by `UCataclysmProjectileSkill::OpenAnEyeAt`. */
	TArray<TSharedPtr<FCataclysmOpenEye>> OpenEyes;

	/** What the Avatar of Madness' tree remembers of an enemy, and of the character. Kept by `UCataclysmMadness`. */
	FCataclysmMadnessState Madness;
	FCataclysmMadnessSpreadState MadnessSpread;

	/** What `UCataclysmMadnessFear` remembers of this character: whom it frightened, and Falling Further In. */
	FCataclysmMadnessFearState MadnessFear;

	/** What its nodes about the enemies near a struck one remember between hits. Kept by `UCataclysmNeighbourHits`. */
	FCataclysmNeighbourHitState NeighbourHits;

	/** What The Maw's rules remember, of what this character ate and of who is eating it. Kept by `UCataclysmEating`. */
	FCataclysmEatingState Eating;

	/** The meals in The Maw's belly. Kept by `UCataclysmBelly`. */
	FCataclysmBellyState Belly;

	/** What the rest of The Maw's keystones and choices remember. Kept by `UCataclysmMawPrey`. */
	FCataclysmMawPreyState MawPrey;

	/**
	 * Raise `enemy_eaten` for each enemy eaten and not told yet, in the order eaten, unless this character is acting on an
	 * event: that one's end calls this again. One that a row answering it kills and eats joins the end of the queue, and
	 * that ends because each enemy dies once. Dropped whole if this character has no avatar.
	 */
	void DrainEnemiesEaten();

	/** Pay for each meal digested that waits: Bile's damage and then the event `meal_digested`. The same shape. */
	void DrainMealsDigested();

	/**
	 * End every running cooldown but an Ultimate's, on whichever key it sits, one kept off the keys included: Five Courses of
	 * The Maw's tree. Every charge comes back, as with any reset. Answers how many cooldowns were running.
	 */
	int32 MakeSkillsReadyButTheUltimate();

	/** Forget what is left of the damage Swallowed Pain put off, and nothing any other rule put off. */
	void ForgetSwallowedDamage();

	/** The enemy shots it has caught that still circle it. Kept by `UCataclysmOrbit`. */
	FCataclysmOrbitState Orbit;

	/** When Freefall may move this character again, on the world's clock. Kept by `UCataclysmFreefall`. */
	float FreefallReadyAtSeconds = 0.0f;

	/** How long ago this character last moved an enemy, in seconds, or -1 if it never has. */
	float SecondsSinceEnemyMoved() const;

	/**
	 * Start the wait before the Singularity's Fervour decays again: "Fervour decays at 5 per second after 4 seconds
	 * without either", of a move and a hit on a Boss. Called by `NoteEnemyMoved`, and by
	 * `ACataclysmPlayerCharacter::OnSomethingWasHit` for a hit on a Boss. Read by `UCataclysmFervour::MoveDecayStep`.
	 */
	void NoteMoveDecayRestarted();

	/** How long ago that wait last started, in seconds, or -1 if it never has. */
	float SecondsSinceMoveDecayRestarted() const;

	/** "At most once a second for each enemy": the seconds between two moves of one enemy that both pay. */
	static constexpr float EnemyMovePaysEverySeconds = 1.0f;

	/** Promise this character one hit's worth of leech. */
	void AddLeechPayment(const FCataclysmLeechPayment& Payment)
	{
		LeechPayments.Add(Payment);
		NoteLeechPaymentsChanged();
		// AND A PAYMENT OF HEALTH IS A LEECH, for the rows on `life_leeched` (the War trees' slice E1, 2026-11-27).
		NoteLifeLeechPromised(Payment);
	}

	/**
	 * Raises `life_leeched`, with the health the payment promises as the event's amount, for a payment to the health
	 * pool: Sanguine's "Each time you leech HP" and Vampiric Fury. The War trees' slice E1 (2026-11-27). Nothing for a
	 * mana or energy shield payment, or one of nothing.
	 */
	void NoteLifeLeechPromised(const FCataclysmLeechPayment& Payment);

	/** How far `WithEnemiesInReach` looks for the enemies this character struck recently, in metres. War trees E1. */
	static constexpr float StruckRecentlySearchMetres = 40.0f;

	/** The window of `enemies_struck_recently`, in seconds: Dancing Blades' "in the last 3 seconds". War trees E1. */
	static constexpr float StruckRecentlySeconds = 3.0f;

	/** The window of `enemies_that_struck_you_recently`: Outnumbered's "in the last 10 seconds". War trees E1. */
	static constexpr float StruckYouRecentlySeconds = 10.0f;

	/** Replace the list with what is still owed after a step. */
	void SetLeechPayments(TArray<FCataclysmLeechPayment>&& Payments)
	{
		LeechPayments = MoveTemp(Payments);
		NoteLeechPaymentsChanged();
	}

	/**
	 * Heals held back by "Healing you receive arrives over 4 seconds instead of at once" and not yet paid: added by
	 * `UCataclysmRegeneration::TopUp`, paid and replaced by `UCataclysmRegeneration::PayDelayedHealsStep`. The new-code
	 * drawbacks' slice 4, 2026-12-18.
	 */
	const TArray<FCataclysmDelayedHeal>& GetDelayedHeals() const { return DelayedHeals; }
	void AddDelayedHeal(const FCataclysmDelayedHeal& Heal) { DelayedHeals.Add(Heal); }
	void SetDelayedHeals(TArray<FCataclysmDelayedHeal>&& Heals) { DelayedHeals = MoveTemp(Heals); }

	/**
	 * How long this character has been leeching without a break, in seconds, or
	 * nought when it is not leeching or there is no world. Ruled 2026-10-07.
	 *
	 * "LEECHING" IS A PAYMENT STILL OWED INTO A POOL THE CHARACTER HAS, health,
	 * mana or energy shield alike, which is what the count of pools being
	 * leeched into already means. The clock starts when the list of payments
	 * first holds one and is cleared when it holds none, so the next payment
	 * starts from nought. A hit landing while a payment is still owed does not
	 * restart it.
	 */
	float SecondsLeeching() const;

	/**
	 * THREE DRAWBACKS THAT NEED STATE KEPT FOR ONE USE OF A SKILL. Approved by the owner on 2026-12-18 with the other
	 * new drawbacks ("They all seem good to me"); ruled by the coordinating session the same day (the new-code
	 * drawbacks' slice 1, Q1 and Q4). Each stat has no gameplay attribute, so each is in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 *
	 * "Each of your skills hits at most one enemy per use" (D1-1): above zero, a use strikes the first enemy one of its
	 * blows reaches and no other. Read by `MayStrikeInThisUse` and by `UCataclysmSkillTemplate::HitEveryTarget`.
	 */
	static const TCHAR* OneEnemyPerUseStat;

	/**
	 * "You cannot use the same skill twice in a row" (D1-2): above zero, a skill is refused while it is the last skill
	 * this character used. Read by `IsTheLastSkillUsed`'s callers in `UCataclysmSkillTemplate`.
	 */
	static const TCHAR* SameSkillTwiceRefusedStat;

	/**
	 * "Your skills fire up to 15-30 degrees away from where you aim, at random" (D3-4): the largest angle, in degrees,
	 * a use's aim is turned by. Read by `UCataclysmSkillTemplate::DrawThisUsesAimOffset`.
	 */
	static const TCHAR* AimOffsetDegreesStat;

	/**
	 * A new number for a use of one of this character's skills, never 0 and never handed out twice. Called by
	 * `UCataclysmSkillTemplate::CommitAndBegin` for every use, paid or free, and by an aura for each pulse (Q4: each
	 * pulse is one use). The blows a use deals carry it (`FCataclysmHitDelivery::UseNumber`).
	 */
	int32 BeginAUse();

	/**
	 * Whether a blow of use `UseNumber` may strike `Target`, under "Each of your skills hits at most one enemy per
	 * use" (D1-1). True for a character that does not hold the stat for these skill tags, and for a blow that
	 * carries no use number. Otherwise the first enemy a use's blow reaches becomes that use's one enemy, and every
	 * later blow of the use may strike that enemy and no other -- the first enemy dead or gone included, so a use
	 * never moves on to a second.
	 *
	 * RECORDS AS IT ANSWERS: the first call for a use names its enemy. So a caller asks only for a blow it is about
	 * to deal.
	 *
	 * AND FALSE FOR AN ENEMY ANOTHER CAST OF THE USE'S VOLLEY HAS STRUCK, whoever holds the stat (`MayStrikeInItsVolley`,
	 * 2026-12-21). Asked first, so such an enemy never becomes the one enemy of a use that may not strike it.
	 */
	bool MayStrikeInThisUse(int32 UseNumber, const AActor* Target, const FGameplayTagContainer& SkillTags);

	/**
	 * Whether `Striker` holds "Each of your skills hits at most one enemy per use" (D1-1) for these skill tags. For the
	 * things a use leaves behind, which strike without a use number of their own: the coordinating session ruled on
	 * 2026-12-18 that each strike event of one -- a ground zone's pulse, a buried weapon's leap -- is its own use and
	 * strikes only the nearest enemy in reach, as each aura pulse is (Q4). A trap's trigger and a gadget's shot cast a
	 * copy of the skill, which is a use of its own already. False for a striker with no ability system of this
	 * project's own.
	 */
	static bool StrikesOneEnemyAtATime(const AActor* Striker, const FGameplayTagContainer& SkillTags);

	/**
	 * The one enemy of `Candidates` a strike event under D1-1 reaches: the one hostile to `Striker` nearest `From`, or
	 * null when none is. Shared by the sweep of a use (`UCataclysmSkillTemplate::HitEveryTarget`) and the strike
	 * events of what a use leaves behind, so "nearest" means one thing.
	 */
	static AActor* NearestEnemyOf(const TArray<AActor*>& Candidates, const FVector& From, const AActor* Striker);

	/** The enemy use `UseNumber` has struck, or null when it has struck none yet or the record has gone. For tests. */
	const AActor* EnemyStruckInUse(int32 UseNumber) const;

	/**
	 * Record that use `UseNumber` is `Cast` of a gadget's volley, so its blows ask the volley whom they may strike
	 * (`FCataclysmVolley`, 2026-12-21). Called by `UCataclysmSkillTemplate::BeginANewUse`; nothing for a cast of no volley.
	 *
	 * KEPT HERE AND BY USE NUMBER because a blow may land when the gadget and the cast's own skill have both gone: a shot
	 * carries its use's number and nothing else of it. KEPT FOR `CastsOfVolleysAreKeptSeconds`, not for a number of uses as
	 * `EnemyStruckByUse` is: one volley begins as many uses at once as there are enemies in reach.
	 */
	void NoteCastOfAVolley(int32 UseNumber, const FCataclysmCastOfAVolley& Which);

	/** Which cast of a gadget's volley use `UseNumber` is, or null when it is none. */
	const FCataclysmCastOfAVolley* CastOfAVolley(int32 UseNumber) const;

	/**
	 * Whether a blow of use `UseNumber` may strike `Target` as far as its volley goes: false once another cast of the same
	 * volley has struck it, true for every use that is no cast of a volley. Records nothing.
	 */
	bool MayStrikeInItsVolley(int32 UseNumber, const AActor* Target) const;

	/** Note that a blow of use `UseNumber` landed on `Target`, for the other casts of its volley. Nothing with no volley. */
	void NoteStruckInItsVolley(int32 UseNumber, const AActor* Target);

	/**
	 * Record that a blow of use `UseNumber` was resolved on `Target`, and whether it was a critical strike, for
	 * `BlowOfUseWasCritical`. Called by `UCataclysmSkillEffects::ApplyDirectDamage` for each resolved blow that carries
	 * a use number and is not damage over time or a minion's. A later blow of the same use on the same target replaces
	 * its entry; a blow of another use clears every entry of the use before it.
	 */
	void NoteBlowOfAUse(int32 UseNumber, const AActor* Target, bool bCritical);

	/**
	 * Whether the last resolved blow of use `UseNumber` on `Target` was a critical strike. For "Non-critical hits cannot
	 * inflict ailments" (D2-4) on a skill's named effects (`UCataclysmSkillTemplate::ApplyNamedEffectsTo`), which are
	 * laid after the blow and are not handed its result. FALSE WHEN THE RECORD DOES NOT MATCH -- of another use, or of no
	 * blow on this target -- because the coordinating session ruled on 2026-12-18 that a record that does not match
	 * counts as a non-critical blow, so the drawback errs against its wearer and never for them.
	 */
	bool BlowOfUseWasCritical(int32 UseNumber, const AActor* Target) const;

	/**
	 * Record a paid use of the skill `Handle` names, for "You cannot use the same skill twice in a row" (D1-2).
	 * Called by `UCataclysmSkillTemplate::CommitAndBegin` for a paid use of any slot but the basic attack (Q1: the
	 * basic attack is not a skill use, ruled 2026-09-14), so a basic attack neither counts nor clears the record. A
	 * free repeat does not call it.
	 */
	void NoteSkillUsedLast(FGameplayAbilitySpecHandle Handle);

	/** Whether `Handle` names the last skill `NoteSkillUsedLast` recorded. False before the first. */
	bool IsTheLastSkillUsed(FGameplayAbilitySpecHandle Handle) const;

	/**
	 * Record that a skill of this character's tagged `Type.Channel` has begun.
	 * Ruled 2026-10-08. CALLED FROM ONE PLACE,
	 * `UCataclysmSkillTemplate::CommitAndBegin`, once the use has been paid for,
	 * and answered by exactly one `NoteChannelEnded` from
	 * `UCataclysmSkillTemplate::EndAbility`.
	 *
	 * A COUNT AND NOT A FLAG, because two channelled skills can run together: a
	 * skill a worn row starts is its own ability beside the one the player
	 * pressed. The first to begin stamps the clock and raises
	 * `OnChannellingChanged`; a second begun while the first runs does neither.
	 */
	void NoteChannelBegan();

	/**
	 * Record that a channelled skill counted by `NoteChannelBegan` has ended,
	 * however it ended. Ruled 2026-10-08. The last to end clears the clock and
	 * raises `OnChannellingChanged`.
	 *
	 * A CALL WITH NOTHING COUNTED DOES NOTHING, so the count cannot go below
	 * nought. The skill template keeps its own flag and calls this once for
	 * each use it counted; this guard is for a caller that did not.
	 */
	void NoteChannelEnded();

	/**
	 * Whether a skill of this character's tagged `Type.Channel` is running.
	 * Ruled 2026-10-08. READ BY `CurrentConditions`, which is where every
	 * condition gets it; a test may ask directly.
	 */
	bool IsChannelling() const;

	/**
	 * How long this character has been channelling, in seconds, or -1 when it
	 * is not channelling or there is no world to read the time from. Ruled
	 * 2026-10-08. Counted from the first channelled skill to begin while none
	 * was running.
	 */
	float SecondsChannelling() const;

	/**
	 * Raised when this character begins channelling and when it stops: on the
	 * count going from nought to one, and on its return to nought. Ruled
	 * 2026-10-08.
	 *
	 * WHAT IT IS FOR. A stat that is asked for when it matters reads the state
	 * as it is. Walking speed is not asked for then: it is written onto the
	 * movement component and kept, so `ACataclysmPlayerCharacter` binds this to
	 * work its speed out again, as it binds the cripple tag. A speed row under
	 * `while_channelling` would otherwise hold a stale speed. No row of that
	 * day's is one: "You cannot move while channeling any skill" is the flag
	 * `cannot_walk` and moves no speed.
	 *
	 * RAISED AFTER THE STATE HAS CHANGED, so a listener asking
	 * `CurrentConditions` inside it reads the new answer.
	 */
	FCataclysmOnChannellingChanged OnChannellingChanged;

	//~ One active skill at a time. The owner, 2026-12-12: "all abilities should be prevented from being used while
	//~ another ability is in use", with the exceptions and the early press ruled 2026-12-12 (docs/DECISIONS.md).

	/**
	 * Record that a press of a skill has begun a use that keeps the player's other skills waiting: for `SwingSeconds`
	 * from now, and also for as long as the ability runs when `bWholeRunBlocks` (a channel, a held charge-up, a spin, a
	 * cast the caster stands still for, a walked charge, a repeated teleport). CALLED FROM ONE PLACE,
	 * `UCataclysmSkillTemplate::CommitAndBegin`, for a press of the player's and never for a free start. EACH USE'S SWING
	 * COUNTS UNTIL ITS OWN END since 2026-12-21, when Field Engineer let a gadget be placed inside another skill's swing;
	 * until then a later use's swing replaced an earlier one's, which would have ended the longer swing's wait early.
	 */
	void NoteSkillUseBegan(FGameplayAbilitySpecHandle Handle, float SwingSeconds, bool bWholeRunBlocks);

	/** Record that a use noted by `NoteSkillUseBegan` has ended its ability. Called from `UCataclysmSkillTemplate::EndAbility`. */
	void NoteSkillUseEnded(FGameplayAbilitySpecHandle Handle);

	/**
	 * Whether a use of another skill keeps a press of `Pressing` waiting now. A skill with a cooldown is never kept
	 * waiting by its own use: a held key's recast is its cooldown's and its charges' business. A SKILL WITH NO COOLDOWN
	 * IS KEPT WAITING BY ITS OWN SWING (`WaitsOutItsOwnSwing`), since 2026-12-16 when Heavy skills lost theirs, so a held
	 * Heavy repeats once per use time and not as soon as its blow has landed. A movement skill and an aura never ask.
	 *
	 * AND A SKILL THAT PLACES A GADGET IS KEPT WAITING BY NO OTHER SKILL while its player holds Field Engineer's fourth
	 * point (`MayBeginBesideAnother`). Its own swing still keeps it waiting when it has no cooldown, as Iron Fortress has
	 * none for a wearer of Mana Weaver's ten pieces: without that a held key would place a set on every frame.
	 */
	bool ASkillInUseBlocks(FGameplayAbilitySpecHandle Pressing) const;

	/** Whether a skill other than `Than` is in use now: its swing's time has not passed, or it runs and its whole run blocks. */
	bool AnotherSkillIsInUse(FGameplayAbilitySpecHandle Than) const;

	/**
	 * Whether the time of `Of`'s own last swing has not passed yet, by the world's clock. Asked by a thrown weapon that
	 * comes back while its skill may already be throwing again (`UCataclysmProjectileSkill::OnProjectileFinished`,
	 * 2026-12-30): the hand catches only while the body does nothing else.
	 */
	bool IsInsideItsOwnSwing(FGameplayAbilitySpecHandle Of) const;

	/**
	 * FIELD ENGINEER AT 4 POINTS, "You can use a skill that places a gadget while you are using another skill" (the owner's
	 * approval of 2026-12-21, line 22). `gadget_skills_never_wait`, a flag asked with the pressed skill's tags: above nought,
	 * a skill that places a gadget (`UCataclysmSkillTemplate::PlacesAGadget`) begins beside whatever is in use. The use under
	 * way goes on, and the gadget skill's own swing keeps the other skills waiting as every use's does (a judgement: the
	 * sentence lets the gadget be placed during another skill, and not the other way round). A slot an enchantment makes a
	 * gadget never waited. No gameplay attribute; it is in `UCataclysmPlayerClassStats::StatsWithNoAttribute()`.
	 */
	static const TCHAR* GadgetSkillsNeverWaitStat;
	bool MayBeginBesideAnother(FGameplayAbilitySpecHandle Pressing) const;

	/**
	 * WHETHER THE SKILL IN `Slot` IS READY TO USE: a press of its key would start a use now. The one test of "ready" for
	 * the new-code drawbacks' slice 3 (2026-12-18): "Your movement skill uses itself whenever it is ready" (D1-4), "Your
	 * ultimate uses itself as soon as it is ready" (D2-1), and "for each of your skills that is ready to use" (D2-6).
	 * Ruled by the coordinating session (Q3): every slot but the basic attack (Q1), by the test a press meets.
	 *
	 * For a skill pressed as a skill, that is its own `CanActivateAbility` -- cost, Fervour, cooldown and charges, the
	 * lock, a stun -- outside its charge delay, with no use of another skill keeping the press waiting
	 * (`ASkillInUseBlocks`, which a movement skill and an aura never ask, as `ProcessAbilityInput` decides it). AN AURA
	 * THAT IS SWITCHED ON IS NOT READY: a press would switch it off rather than use it.
	 *
	 * A SLOT MADE INTO A SKILL TRAP OR A SKILL GADGET is pressed without activating its skill, so it is asked what its
	 * own press asks (`SkillTrapMayBePlacedNow`, `SkillGadgetMayBePlacedNow`).
	 */
	/**
	 * The flags of "Your movement skill uses itself whenever it is ready, toward where you aim" (D1-4) and "Your
	 * ultimate uses itself as soon as it is ready" (D2-1). No gameplay attribute; flat 1 holds each. Read by
	 * `ACataclysmPlayerController::UseWhatUsesItselfWhenReady` through `HoldsTheSlotThatUsesItself`.
	 */
	static const TCHAR* MovementSkillUsesItselfStat;
	static const TCHAR* UltimateUsesItselfStat;

	/** Whether the character holds the flag that makes `Slot` (the movement skill or the ultimate) use itself when ready. */
	bool HoldsTheSlotThatUsesItself(ECataclysmAbilitySlot Slot) const;

	bool IsReadyToUse(ECataclysmAbilitySlot Slot) const;

	/**
	 * How many slots `IsReadyToUse` answers yes for: the count of the scale `skills_ready`. NOT FILLED BY
	 * `CurrentConditions`, because `IsReadyToUse` asks `CanActivateAbility`, which asks stats, which build the
	 * conditions: it would call itself without end. `ScaledByItsRow` fills it for a pool action of that scale, the one
	 * kind of row the generator lets name it.
	 */
	int32 CountSkillsReady() const;

	/**
	 * Whether a press of `Pressing` waits for its own swing to end: a skill other than the basic attack with no cooldown,
	 * which is a Heavy since 2026-12-16 ("No cooldown, slower swing (Recommended)"). The basic attack keeps its own
	 * interval gate (`UCataclysmBasicAttack`).
	 */
	bool WaitsOutItsOwnSwing(FGameplayAbilitySpecHandle Pressing) const;

	/**
	 * A press of a movement skill: the swing in use ends, every skill whose blow is still waiting for its swing is
	 * cancelled (that blow never lands), and the player's attack clip stops with `CancelledSwingBlendOutSeconds` of
	 * blend. A use whose whole run blocks keeps running and keeps blocking (the coordinating session, J1, 2026-12-12).
	 */
	void CancelTheSwingInUse();

	/** Whether a press is saved to be tried when the use in progress ends, a trap's or a gadget's pressed in the air of a leap too. */
	bool HasASavedPress() const
	{
		return SavedPress.IsValid() || SavedPlacing.IsSet();
	}

	/** The saved press, or an invalid handle. Public so a test can ask. */
	FGameplayAbilitySpecHandle SavedPressHandle() const
	{
		return SavedPress;
	}

	/**
	 * Save a press of `Handle` to be tried when nothing keeps it waiting: a leap's own key, pressed in the air, as it lands. A press saved
	 * already stays, which is then the later one: that key forgets what was saved before it, and a press after it forgets that key.
	 */
	void SaveThePress(FGameplayAbilitySpecHandle Handle)
	{
		if (!HasASavedPress())
		{
			SavedPress = Handle;
		}
	}

	/** Forget the saved press: a death, or the controller letting go of the pawn. A pause or a stun does not. */
	void ForgetTheSavedPress();

	/**
	 * Save the press of `Handle` made just now as if it had to wait, in place of any saved before it: a press that ended the use before it
	 * and begins the next.
	 */
	void SaveTheLatestPress(const FGameplayAbilitySpecHandle& Handle);

	/**
	 * Whether the saved press's skill is still inside the delay between two uses of a skill with charges
	 * (`SkillChargeDelaySecondsLeft`). It stays saved until the delay is over: tried inside it, it would be refused and
	 * lost.
	 */
	bool SavedPressIsInsideItsChargeDelay() const;

	/**
	 * The blend-out of an attack clip a movement press cuts short. The coordinating session, 2026-12-12: "a short
	 * blend-out". 0.1 s is the building session's judgement; the clip's own blend-out is 0.25 s
	 * (`ACataclysmPlayerCharacter::AttackBlendOutSeconds`).
	 */
	static constexpr float CancelledSwingBlendOutSeconds = 0.1f;

	//~ The skill-use slow. The owner's ruling of 2026-12-06: 30% less movement speed while a skill is in use.

	/**
	 * Record that a use which slows its user has begun, and answer the count's epoch, which the use hands back to
	 * `NoteSlowedUseEnded`. CALLED FROM ONE PLACE, `UCataclysmSkillTemplate::BeginTheUseSlow`. The first raises
	 * `OnSkillUseSlowChanged`.
	 *
	 * A COUNT AND NOT A FLAG, as the channel count above is: a basic attack swung while a Heavy's swing is still under
	 * way is a second use beside the first, and the slow lasts until both are over.
	 */
	int32 NoteSlowedUseBegan();

	/**
	 * Record that a use counted by `NoteSlowedUseBegan` has stopped slowing. The last to stop raises
	 * `OnSkillUseSlowChanged`.
	 *
	 * A USE WHOSE EPOCH IS NOT THE CURRENT ONE TAKES NOTHING AWAY: `EndTheSkillUseSlow` released it already. A call with
	 * nothing counted does nothing, so the count cannot go below nought.
	 */
	void NoteSlowedUseEnded(int32 Epoch);

	/**
	 * End the slow of every use under way, and leave the uses running: pressing a movement skill. The owner's choice of
	 * 2026-12-06, "Pressing a dash/leap ends the slow; the lasting skill keeps running." The count returns to nought and
	 * the epoch moves on, so those uses' own ends take nothing away. A use begun after this slows again.
	 */
	void EndTheSkillUseSlow();

	/** Whether a use is slowing this character now. Read by `ACataclysmPlayerCharacter::RefreshMovementSpeed`. */
	bool IsSlowedBySkillUse() const
	{
		return SlowedUsesRunning > 0;
	}

	/** The count's epoch now: moved on by every `EndTheSkillUseSlow`. */
	int32 SkillUseSlowEpoch() const
	{
		return SkillUseSlowEpochNow;
	}

	/**
	 * Raised when the skill-use slow begins and when it ends, after the state has changed. `ACataclysmPlayerCharacter`
	 * binds it to work its walking speed out again, as it binds `OnChannellingChanged`: the slow moves no attribute.
	 */
	FCataclysmOnSkillUseSlowChanged OnSkillUseSlowChanged;

	//~ The Berserker's states. `plan_death_and_war.md` slice B29, 2026-11-25.

	/**
	 * The state the Berserker's Wrath or Frenzy holds this character in. READ BY `CurrentConditions`, which is where
	 * `in_wrath` and `in_frenzy` get it; the heads-up display and a test may ask directly.
	 */
	ECataclysmBerserkerState BerserkerState() const { return HeldBerserkerState; }

	/**
	 * Put this character in a state, or out of one. WRITTEN ONLY BY `FCataclysmBerserkerStates`, which judges when a
	 * state begins and ends; this records the answer. Entering a state disarms Berserking, which fires only outside
	 * Wrath and Frenzy (the owner's answer to Q21, 2026-11-24).
	 */
	void SetBerserkerState(ECataclysmBerserkerState State)
	{
		// A CHANGE OF STATE CLEARS THE FRENZY'S KILLS, so a Frenzy begins at nought and its count ends with it (V3b,
		// 2026-11-25, ruled: "cleared when the Frenzy ends").
		if (State != HeldBerserkerState)
		{
			FrenzyKills = 0;
		}
		HeldBerserkerState = State;
		if (State != ECataclysmBerserkerState::None)
		{
			bBerserkingArmed = false;
		}
	}

	/** Whether Berserking waits for this character's next melee attack. */
	bool IsBerserkingArmed() const { return bBerserkingArmed; }

	/** Arm or disarm Berserking. Written only by `FCataclysmBerserkerStates`, as the state is. */
	void SetBerserkingArmed(bool bArmed) { bBerserkingArmed = bArmed; }

	/**
	 * Blood Tithe's count (the Fervour spends, 2026-11-25): add `Restored` health regenerated towards the next loss of
	 * Fervour, and return how many whole steps of `Step` it now holds, keeping the rest for the next heal. A step of
	 * nought or below clears the count and returns nought. Asked only by `FCataclysmWarFervour::LoseForRegeneration`.
	 */
	int32 CountRegenerationSteps(float Restored, float Step)
	{
		if (Step <= 0.0f)
		{
			RegeneratedTowardsFervourLoss = 0.0f;
			return 0;
		}
		RegeneratedTowardsFervourLoss += FMath::Max(0.0f, Restored);
		const int32 Steps = FMath::FloorToInt(RegeneratedTowardsFervourLoss / Step);
		RegeneratedTowardsFervourLoss -= static_cast<float>(Steps) * Step;
		return Steps;
	}

	/**
	 * Crimson Tide's count (2026-11-25): add `Spent` Fervour spent or drained, and return how many whole steps of `Step`
	 * it now holds, keeping the rest. The same shape as `CountRegenerationSteps`. Asked only by
	 * `FCataclysmWarFervour::NoteFervourSpentOrDrained`.
	 */
	int32 CountFervourSpentOrDrainedSteps(float Spent, float Step)
	{
		if (Step <= 0.0f)
		{
			FervourSpentOrDrainedTowardsHeal = 0.0f;
			return 0;
		}
		FervourSpentOrDrainedTowardsHeal += FMath::Max(0.0f, Spent);
		const int32 Steps = FMath::FloorToInt(FervourSpentOrDrainedTowardsHeal / Step);
		FervourSpentOrDrainedTowardsHeal -= static_cast<float>(Steps) * Step;
		return Steps;
	}

	/**
	 * Remember a blow this character took, before mitigation, for Vengeful Discharge's pulse (the coordinating
	 * session's ruling of 2026-11-25: "the retaliation percentage times the damage of the last blow taken, remembered for
	 * the purpose; nothing if no blow has been taken this floor"). Called by `UCataclysmRetaliation::Pay`, which every
	 * landed blow reaches with what it would have dealt.
	 */
	void NoteBlowTakenForRetaliation(float DamageTaken);

	/** The last blow `NoteBlowTakenForRetaliation` remembered, or nought when none was, or when it was taken before the
	 *  floor the player is on began. A character with no player state has no floors and keeps its last blow. */
	float LastBlowTakenThisFloor() const;

	/**
	 * What the last blow aimed at this character resolved to.
	 *
	 * WHY THIS HAS TO BE RECORDED AT ALL. Issue #1156. The damage a caller hands
	 * to `UCataclysmSkillEffects::ApplyDirectDamage` is written into the Damage
	 * meta attribute, and evasion, block, armour, resistance and flat reduction
	 * are all applied afterwards, inside this character's own
	 * `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`. So the caller
	 * knows what it SENT and had no way at all to learn what happened to it --
	 * `ApplyHit` returned the figure it computed for any blow it managed to
	 * apply, including one evaded outright.
	 *
	 * WHY ON THIS COMPONENT, which is the same argument the displacement count
	 * above makes: it belongs to the TARGET, it is written by the target's own
	 * attribute set, and every hittable thing has one of these because being hit
	 * goes through `ApplyHit`, which requires one.
	 *
	 * THE STAMP IS WHAT MAKES IT SAFE TO READ. An instant gameplay effect
	 * executes inside `ApplyGameplayEffectToSelf`, so a caller reading this
	 * immediately afterwards sees its own blow -- but only if the blow reached
	 * the attribute set at all. A caller compares the stamp before and after: if
	 * it did not move, nothing was resolved and the record below belongs to some
	 * earlier blow. Reading it without that comparison is how this would report
	 * the previous hit's evasion as this one's.
	 */
	void RecordResolvedHit(const FCataclysmDamageResult& Outcome)
	{
		LastResolvedHit = Outcome;
		++ResolvedHitStamp;
	}

	/** What the last resolved blow did. Meaningless unless the stamp moved. */
	const FCataclysmDamageResult& GetLastResolvedHit() const
	{
		return LastResolvedHit;
	}

	/** How many blows this character has resolved. See `RecordResolvedHit`. */
	uint32 GetResolvedHitStamp() const
	{
		return ResolvedHitStamp;
	}

	/**
	 * Keeps the blow that just landed as this character's last. Issue #41, slice
	 * 4. Written by `UCataclysmCombatEvents::NoteBlow` for every blow that
	 * reached health, and read by `UCataclysmCombatEvents::NoteDeath`, which is
	 * how a death says who dealt it. See `FCataclysmLastBlow`.
	 */
	void RecordLastBlow(FCataclysmLastBlow&& Blow)
	{
		LastBlow = MoveTemp(Blow);
	}

	/**
	 * Who is taking this character's health now, and the world's seconds the corrupted double last took some, or -1. Issue
	 * #2693. Written only by `FCataclysmHealthTakenBy`, for a player's character; read by `FCataclysmDoublesDamage`, for
	 * whether a death is the double's. Not saved: a death's cause is saved with the walk
	 * (`FCataclysmSavedWalk::bKilledByTheConsumptionDouble`).
	 */
	ECataclysmHealthTaker HealthTaker = ECataclysmHealthTaker::Nobody;
	double TheDoubleLastTookHealthAtSeconds = -1.0;

	/** The last blow that reached this character's health. */
	const FCataclysmLastBlow& GetLastBlow() const
	{
		return LastBlow;
	}

	/**
	 * Adds what one damage over time tick took from this character's health. Written by
	 * `UCataclysmCombatEvents::NoteBlow` for every tick that reached health; read by a minion's MINION DIED line. The
	 * coordinating session, 2026-12-20: the owner's log left ticks on a minion out, so no total could be read.
	 */
	void NoteHealthLostToDamageOverTime(float Health)
	{
		HealthLostToDamageOverTime += FMath::Max(0.0f, Health);
	}

	/** What damage over time has taken from this character's health since it was made. */
	float GetHealthLostToDamageOverTime() const
	{
		return HealthLostToDamageOverTime;
	}

	/**
	 * Runs one tick, now, of every running effect that grants this tag. FOR
	 * TESTS. Issue #41, slice 4.
	 *
	 * WHY IT EXISTS. A damage-over-time effect ticks on the world's timers,
	 * which an automation test world never runs, and the engine's
	 * `ExecutePeriodicEffect` is protected. Without this, no test could watch a
	 * bleed tick land, so none could check what a death from one says.
	 *
	 * @return how many effects ran a tick
	 */
	int32 ExecutePeriodicEffectsGrantingForTests(const FGameplayTag& GrantedTag);

	/**
	 * SKILL GADGETS. Ruled 2026-10-16 by the coordinating session (S1-S14), for the rows "Your heavy attack / special
	 * ability / support ability / ultimate ability is converted into a deployable gadget ...". The owner: pressing a
	 * converted slot's key PLACES its gadget where the player stands; the player no longer casts that skill. The gadget
	 * is `ACataclysmMinion`'s; this is the press. ONE GADGET PER SLOT, A NEW PRESS MOVING IT, WAS THE RULE UNTIL V5g
	 * (2026-11-25): a press now places another while the pool can hold it, and with no room moves every gadget
	 * (`PressOfASkillGadgetSlot`).
	 *
	 * THE FLAG, `skill_slot_is_a_gadget` (S12): a flat 1 whose Required Tags is the slot's tag, asked with the slot's
	 * skill tags the way `UCataclysmSkillSlots::LockedStat` is, and read as above nought. No gameplay attribute and no
	 * base.
	 */
	static const TCHAR* SkillSlotIsAGadgetStat;

	/**
	 * Whether `Slot` is converted into a skill gadget now: the flag above, asked with `SkillGadgetSlotTags`. NEVER WHILE IT
	 * HOLDS TRADE PLACES OR UNDER ITS SKIN, which stay ordinary skills (`ACataclysmMinion::StaysAnOrdinarySkill`, 2026-12-23).
	 */
	bool SlotIsASkillGadget(ECataclysmAbilitySlot Slot) const;

	/**
	 * The tags the flag is asked with for `Slot`: the tags of the skill the character holds in that slot, and the
	 * slot's own tag, so a slot holding no skill still answers for its row.
	 */
	FGameplayTagContainer SkillGadgetSlotTags(ECataclysmAbilitySlot Slot) const;

	/**
	 * A press of a slot key, before anything is queued (S7). FALSE, AND NOTHING DONE, for a slot that is not
	 * converted. TRUE for one that is: on the first frame of the press, THE GADGET RULE (V5g, 2026-11-25): another
	 * gadget is placed at the character's feet, or at those of the minion the slot's skill would start from for this aim
	 * (`UCataclysmNecromancerArmy::MinionASkillStartsFrom`), whenever the pool can hold its reserve (G1), and only when it
	 * cannot, every gadget the character commands moves to `AimAt` (`ACataclysmMinion::MoveEveryGadgetOf`), at the
	 * character's own height, or to its feet when no aim is given. Every later frame of the same press does nothing,
	 * because the binding fires every frame the key is held. Placing is free: no mana, no cooldown, no skill-used notice,
	 * and no lock, stun or cooldown refuses it. Called by `AbilityInputTagPressed`, and by the player controller BEFORE its
	 * stun check, so a stunned player still places; the controller hands over the point under the cursor.
	 *
	 * ON THE AUTHORITY ONLY: a gadget is a spawned actor, and in a client and server game the press would need a
	 * call to the server, which nothing makes yet. In standalone play the two are one machine.
	 */
	bool PressOfASkillGadgetSlot(const FGameplayTag& SlotTag, const FVector* AimAt = nullptr);

	/**
	 * Whether a press of `Slot`, made into a skill gadget, would place a gadget now: the character is here and alive and
	 * has room to reserve one. A press with no room MOVES the gadgets already placed, which is not a use of the skill,
	 * so `IsReadyToUse` does not count it (the new-code drawbacks' slice 3, 2026-12-18).
	 */
	bool SkillGadgetMayBePlacedNow(ECataclysmAbilitySlot Slot) const;

	/** The seconds before `Slot`'s next move may be made, or nought (G3 revised). */
	float SkillGadgetMoveSecondsLeft(ECataclysmAbilitySlot Slot) const;

	/** The key of a slot is up: its next press may place or move its gadget again. Called by `AbilityInputTagReleased`. */
	void ReleaseOfASkillGadgetSlot(const FGameplayTag& SlotTag);

	/**
	 * The newest skill gadget standing for `Slot`, or null when none stands (V5g, ruled G4: each gadget on a slot casts on
	 * its own clock, and this answers the newest).
	 */
	class ACataclysmMinion* SkillGadgetIn(ECataclysmAbilitySlot Slot) const;

	/**
	 * While alive, `System`'s conditions are judged for `Gadget`'s blow: its age and its stillness (S5 b, c). Made by
	 * `UCataclysmSkillEffects::ApplyHit` around the pricing of a skill gadget's blow and ended before the blow is
	 * dealt, so a defence of the character's against what the blow provokes is judged on the character. Restores what
	 * was there before, so a pricing inside another leaves the outer one as it was.
	 */
	struct FPricingASkillGadgetsBlow
	{
		FPricingASkillGadgetsBlow(UCataclysmAbilitySystemComponent* InSystem, const class ACataclysmMinion* Gadget);
		~FPricingASkillGadgetsBlow();
		/** End it now rather than at the end of the scope. Ending twice does nothing. */
		void End();

		UCataclysmAbilitySystemComponent* System = nullptr;
		TWeakObjectPtr<const class ACataclysmMinion> Before;
		bool bActive = false;
	};

	/**
	 * The flat rows of `Stat` that name `Named`, worked out with the character's conditions now and with `Tags`: the
	 * figure the Flat bucket holds over those rows alone, floored at nothing. For "Gadgets deal bonus damage equal to
	 * 3%-6% of your maximum HP per hit" on a skill gadget's cast (S5 d), which `StatNamingTagAppliedTo` cannot give,
	 * because that applies the naming rows' increases too and the cast already takes them.
	 */
	float FlatOfStatNamingTag(FName Stat, const FGameplayTag& Named, const FGameplayTagContainer& Tags,
							  const AActor* Target) const;

	/** `FlatOfStatNamingTag` over the rows that name ANY of `Named`, each row once (`Type.Deployable` or `Type.Gadget`). */
	float FlatOfStatNamingTag(FName Stat, const FGameplayTagContainer& Named, const FGameplayTagContainer& Tags,
							  const AActor* Target) const;

	/**
	 * The flat rows of `Stat` that the attribute cannot carry, worked out with `Tags`, `Target` and the character's
	 * conditions now: the Flat bucket over those rows alone, floored at nothing. Issue #2499, ruled 2026-10-25: "Your
	 * skills deal 10%-30% of your current mana as more damage" is a flat `attack_damage` row scaled by the mana held,
	 * which folds to nothing in the attribute (worked out with no skill and an empty state) and reached no hit.
	 *
	 * A ROW THE ATTRIBUTE CANNOT CARRY is a Flat row that requires a tag other than the global scope, states a
	 * condition (either of two) or carries a scale other than `Fixed`. A plain flat row is left out: the attribute
	 * holds it. AND WHAT THOSE ROWS GAVE THE ATTRIBUTE IS TAKEN BACK OFF, their Flat bucket worked out as the attribute
	 * was, with no tags and an empty state, so no row is counted twice even if one holds with nothing known. Every row
	 * requiring `LeavingOut` exactly is left out too (Q-F3, `Type.Deployable`): `FlatOfStatNamingTag` prices those.
	 */
	float FlatTheAttributeCannotCarry(FName Stat, const FGameplayTag& LeavingOut, const FGameplayTagContainer& Tags,
									  const AActor* Target) const;

	/** `FlatTheAttributeCannotCarry` leaving out every row that names ANY of `LeavingOut` (`Type.Deployable`, `Type.Gadget`). */
	float FlatTheAttributeCannotCarry(FName Stat, const FGameplayTagContainer& LeavingOut,
									  const FGameplayTagContainer& Tags, const AActor* Target) const;

	/**
	 * When each converted slot's next move may be made, by the world's clock (G3 as revised after window war2-w1: a move
	 * starts the skill's cooldown, which for a converted slot is the interval its gadgets cast on). See
	 * `PressOfASkillGadgetSlot`.
	 */
	TMap<ECataclysmAbilitySlot, float> SkillGadgetMoveReadyAtSeconds;

	/** The converted slots whose key is down and has already placed or moved its gadget in this press. */
	TSet<ECataclysmAbilitySlot> SkillGadgetSlotsHeldDown;

	/** The skill gadget whose blow is being priced now, or null. See `FPricingASkillGadgetsBlow`. */
	TWeakObjectPtr<const class ACataclysmMinion> SkillGadgetBeingPriced;

	/**
	 * SKILL TRAPS. Ruled 2026-10-19 by the coordinating session (T1-T19), for the rows "Your heavy attack / special
	 * ability / ultimate ability is converted into a placeable trap ...". The trap is `ACataclysmMinion`'s; this is the
	 * flag, the press and the pricing read.
	 *
	 * THE FLAG, `skill_slot_is_a_trap`: a flat 1 whose Required Tags is the slot's tag, asked with
	 * `SkillGadgetSlotTags` as `SlotIsASkillGadget` asks its own, and read as above nought. No gameplay attribute and no
	 * base. A SLOT CONVERTED TO BOTH A GADGET AND A TRAP MAKES A TRAP (T17): `PressOfASkillGadgetSlot` leaves such a
	 * slot alone.
	 */
	static const TCHAR* SkillSlotIsATrapStat;

	/** Whether `Slot` is converted into a skill trap now: the flag above, asked with `SkillGadgetSlotTags`. */
	bool SlotIsASkillTrap(ECataclysmAbilitySlot Slot) const;

	/**
	 * A press of a slot key, before anything is queued. FALSE, AND NOTHING DONE, for a slot that is not converted into a
	 * trap. TRUE for one that is, and on the first frame of the press: THE PRESS IS THE SKILL USE (T5, T19). When the
	 * slot's cooldown is ready, the skill's cost can be paid and no lock holds the skill, a trap is placed at the
	 * character's feet (T3), or at those of the minion the slot's skill would start from for the aim `AimAt`, as the skill
	 * gadget's press places its own; the cost is paid, the cooldown is started and the skill-used notice is sent, so the
	 * press raises `skill_use` as a use does; otherwise nothing is placed and nothing paid. Every later frame of the same
	 * press does nothing. Called by `AbilityInputTagPressed`, so a stunned player, whose press the player controller drops
	 * before it reaches the ability system, places nothing, as a stunned player uses no skill.
	 *
	 * ON THE AUTHORITY ONLY, as the skill gadget's press.
	 */
	bool PressOfASkillTrapSlot(const FGameplayTag& SlotTag, const FVector* AimAt = nullptr);

	/**
	 * Whether a press of `Slot`, made into a skill trap, would place a trap now: every question
	 * `PressOfASkillTrapSlot` asks before it places -- the lock, the charge delay, the cooldown, the cost, the basic
	 * attack's own clock and a cooldown-free skill's use time. Moved out of the press on 2026-12-18 so `IsReadyToUse`
	 * asks the same questions (the new-code drawbacks' slice 3).
	 */
	bool SkillTrapMayBePlacedNow(ECataclysmAbilitySlot Slot) const;

	/** The key of a slot is up: its next press may place a trap again. Called by `AbilityInputTagReleased`. */
	void ReleaseOfASkillTrapSlot(const FGameplayTag& SlotTag);

	/** The converted slots whose key is down and has already been answered in this press. */
	TSet<ECataclysmAbilitySlot> SkillTrapSlotsHeldDown;

	/**
	 * "Scales off trap damage" (T10): the increases and the "more" of this character's `minion_damage` rows that NAME
	 * `Type.Trap`, asked with `Tags` and against `Target`, worked out with the character's conditions now. The one read
	 * `UCataclysmSkillEffects::ApplyHit` adds for a skill trap's cast: the increases join the blow's increases bucket and
	 * the "more" multiplies it, so the built rows "Traps deal 20%-40% increased damage", the two per trap and per gadget
	 * and "doubles" reach it as written. A FRACTION, 0.3 for 30%, and a multiplier of 1 with no such row.
	 *
	 * AND WHAT THE TRAP ITSELF CARRIES, a "more" of its own whatever rows name it: Reinforced Housing's for each earlier
	 * trigger, by `BlowsTriggering`, and Overwhelming Presence's for a trap the oldest made room for, by
	 * `BlowsMadeRoomMorePercent` (`ACataclysmMinion::MadeRoomMorePercent`, 2026-12-21). Handed over for a blow and, since
	 * 2026-12-21, for the ground the trap leaves (`UCataclysmSkillTemplate::LeaveZoneAlong`).
	 */
	void TrapDamageNamingTrap(const FGameplayTagContainer& Tags, const AActor* Target, float& OutIncreases,
							  float& OutMore,
							  TWeakObjectPtr<const AActor> BlowsTrap = TWeakObjectPtr<const AActor>(),
							  int32 BlowsTriggering = 0, float BlowsMadeRoomMorePercent = 0.0f) const;

	/**
	 * TRAPS LAYER 2, THE BASIC ATTACK'S TRAP. Ruled 2026-10-21 by the coordinating session (L1, L2), for "Your basic
	 * attack is converted into a placeable trap. When triggered, it fires your basic attack at the nearest enemy. Scales
	 * off trap damage. Shares your basic attack cooldown across all placed copies." Its press is the click on an enemy,
	 * `ACataclysmPlayerController::PressOnAnEnemy`, which asks `PressOfASkillTrapSlot` for `Slot.Basic` (L1, the skill
	 * gadget's S15 path).
	 *
	 * ONE CLOCK FOR EVERY BASIC TRAP (L2): a basic trap is placed at most once per swing interval,
	 * `UCataclysmBasicAttack::SecondsBetweenSwingsFor`, so attack speed shortens it, read as the skill gadget's S2 read
	 * "basic attack cooldown". AND ONLY WHILE THE PLAYER COULD SWING, `UCataclysmBasicAttack::MaySwing`: not dead,
	 * stunned, knocked down or feared. An interval of nought, a player who never swings, places none.
	 */
	bool BasicSkillTrapMayBePlacedNow() const;

	/** Seconds until the next basic trap may be placed, or nought; nought too for an interval of nought. For the bar. */
	float BasicSkillTrapSecondsLeft() const;

	/** The world's time at which the last basic trap was placed: long ago until the first, as a first swing is. */
	float BasicSkillTrapPlacedAtSeconds = -1000.0f;

	/**
	 * THE TRAP OF A SLOT WHOSE SKILL HAS NO COOLDOWN, a Heavy since 2026-12-16: "A copy is placed at most once per heavy
	 * attack use time" (Enchantments Positive row 67, ruled by the coordinating session that day). One clock per slot.
	 * The use time is the skill's own, `UCataclysmBasicAttack::SecondsBetweenSwingsForTags` with its tags times
	 * `UCataclysmGameplayAbility::GetUseTime`, so attack speed shortens it; nought, a player who never swings, places
	 * none, as the basic trap's interval of nought does.
	 *
	 * @return the seconds one use of `Ability` takes now, or nought
	 */
	float SkillTrapUseSeconds(const UCataclysmGameplayAbility& Ability) const;

	/** The world's time each slot whose skill has no cooldown last placed a trap. Absent until its first. */
	TMap<ECataclysmAbilitySlot, float> SkillTrapPlacedAtSeconds;

	/**
	 * TRAPS LAYER 3. Ruled 2026-10-21 by the coordinating session (M3, M4), for three trap rows the actions that existed
	 * could not state. `APPLY_STATUS_SIZED_ACTION`, `SLOW_FOR_SECONDS_ACTION` and `OWN_STACKS_LAPSING_ALONE_EVENTS` in
	 * `tools/generate_datatables.py` hold the same names.
	 *
	 * `ApplyStatusSizedAction` LAYS A DAMAGE OVER TIME ON THE OTHER CHARACTER OF ITS EVENT AT THE VALUE'S MULTIPLE OF ITS
	 * ORDINARY SIZE, always: "Traps cause a bleed of 1-2 times normal strength in every enemy caught in their blast", on `deployable_hit`
	 * with `Type.Trap` (ruling 8 of 2026-10-07: "1-2 bleed stacks" is one bleed at 1 to 2 times its size). The
	 * `ECataclysmApplyStatus::Sized` form, which until now only `ApplyStatusToSelfSizedAction` took. The owner's ailment
	 * rule is asked of it as of every status a blow lays on another: more than nought dealt, its shield's part counted,
	 * and a bleed only from a blow that reached health (the ruling of 2026-11-26; a tenth of maximum health, #917, until then).
	 */
	static const TCHAR* ApplyStatusSizedAction;

	/**
	 * `SlowForSecondsAction` SLOWS THE OTHER CHARACTER OF ITS EVENT BY THE VALUE IN PER CENT FOR `StackSeconds`: "Traps
	 * apply a 20%-35% slow to triggered enemies for 2-4 seconds", on `trap_triggered`, whose other character is the enemy
	 * that set the trap off and no other (M3 (b)). Cripple's tag at the stated strength, capped at Cripple's own cap, for
	 * the stated seconds lengthened as a stated Cripple's are. THE OWNER'S AILMENT RULE IS ASKED (2026-10-21: "Follow the
	 * tenth rule"; since the ruling of 2026-11-26 more than nought dealt, its shield's part counted, and no longer a
	 * tenth of maximum health) against the event's amount, the largest blow the trap's cast dealt that enemy
	 * (`ACataclysmMinion::SkillTrapTookFromItsEnemy`). WHEN NO BLOW HAS YET QUALIFIED, the slow waits for a later blow of
	 * the same cast (`LateSkillTrapSlows`, ruled 2026-10-21, brief 60c). See `UCataclysmAilments::ApplySlowOfStrength`.
	 */
	static const TCHAR* SlowForSecondsAction;

	/**
	 * `RollSkillAilmentsAction` ROLLS THE EVENT SKILL'S AILMENT CHANCES WITH NO BLOW. Issue #3098, Part 4(b), ruled by
	 * the coordinating session 2026-12-05: the wearer's own chances, asked with the event's tags (on `skill_use`, the
	 * skill's), plus the row's value added to the chance of the ailment its Ailment cell names, rolled on every enemy
	 * within the row's Event Value in metres, or on the event's other character when that is nought.
	 *
	 * NO BLOW, SO NOTHING OF ONE IS ASKED, a judgement of that change: not `BlowCanCarryAnAilment`'s "dealt more than
	 * nought", which no blow can answer. A BLEED STILL ASKS FOR HEALTH: with no blow it lands only on a target with no
	 * energy shield left, the fallback `BlowCanCarryABleed` keeps for a caller with no figure, under the owner's rule of
	 * 2026-11-26 that "bleed should be the only ailment that doesn't apply against energy shield".
	 */
	static const TCHAR* RollSkillAilmentsAction;

	/**
	 * Grant one own stack under `StackKey` THAT LAPSES ALONE, `WindowSeconds` after it was granted, with NO CAP: "Each trap
	 * triggered in the last 10 seconds increases your damage by 8%-15%" (M4 (a)). An own-stack row with no cap
	 * (`FCataclysmPoolAction::bOwnStacksLapseAlone`) grants through this and not `GrantOwnStack`, whose stacks lapse
	 * together and whose cap of nothing grants nothing. `OwnStacksHeld` counts the stacks still inside their windows. A
	 * window of nothing grants nothing.
	 */
	void GrantOwnStackLastingAlone(FName StackKey, float WindowSeconds);

	/** When each stack of a row whose stacks lapse alone was granted, by stack key. Emptied where `OwnStacks` is. */
	TMap<FName, TArray<float>> OwnStacksLastingAlone;

	/**
	 * THE SLOW DECIDED AT A LATE BLOW. Ruled 2026-10-21 by the coordinating session (brief 60c): "when a blow from a trap's
	 * cast lands on the enemy that set that trap off and takes at least a tenth of its maximum health, it lays the slow
	 * there and then at the slow row's figures, once per trap". SINCE THE OWNER'S RULING OF 2026-11-26 a blow qualifies
	 * when it dealt more than nought, its shield's part counted, and no longer only at a tenth. A blow already landed when the trap triggers is judged at
	 * `trap_triggered` (`ACataclysmMinion::SkillTrapTookFromItsEnemy`). When none qualified, the slow action leaves one of
	 * these, and a later blow of that cast (a shot in flight, a rack's throw, since traps layer 3b a buried weapon's
	 * leap) that names THAT TRAP, compared by identity although the trap is gone, lays it, once, if it qualifies. Each waits at most
	 * `SkillTrapLateSlowSeconds`. Emptied at death.
	 */
	struct FLateSkillTrapSlow
	{
		TWeakObjectPtr<AActor> Trap;
		TWeakObjectPtr<AActor> Enemy;
		float StrengthPercent = 0.0f;
		float Seconds = 0.0f;
		float UntilSeconds = 0.0f;
	};
	TArray<FLateSkillTrapSlow> LateSkillTrapSlows;

	/** How long a slow waits for a late blow of its trap's cast: a number under the owner's delegation of unstated numbers. */
	static constexpr float SkillTrapLateSlowSeconds = 5.0f;

	/** The skill trap whose `trap_triggered` is being raised now, set by `ACataclysmMinion::TriggerSkillTrap` around it. */
	TWeakObjectPtr<AActor> SkillTrapRaisingItsTrigger;

	/**
	 * The knockdown on this character that a strike has already been asked to lengthen, so it is asked once each time this
	 * character is knocked down (`UCataclysmSkillEffects::KeepKnockedDownLonger`, Molten Crush's DEM-HAM-H-5, 2026-12-21). A
	 * later knockdown is another effect and has another handle.
	 */
	FActiveGameplayEffectHandle KnockdownKeptLonger;

	/**
	 * A blow of the trap `CastBy` names has landed on `Struck`, taking `DealtToHealth` (and `Landed` in all, its shield's
	 * part included, when the caller gives it): if a slow waits for it and the blow dealt more than nought (the owner's
	 * ruling of 2026-11-26; a tenth of maximum health, #917, until then), lay the slow and stop waiting. Whether a slow was laid. Asked by
	 * `UCataclysmSkillEffects::ApplyHit` for every blow of a used-up trap's cast, with the identity `SpentSkillTrapNamed`
	 * found it by (traps layer 3b), so a blow no slow waits for lays nothing.
	 */
	bool LayALateSkillTrapSlow(const TWeakObjectPtr<AActor>& CastBy, AActor* Struck, float DealtToHealth,
							   float Landed = -1.0f);

	/**
	 * TRAPS LAYER 3B, A TRAP'S LATE BLOWS. Ruled 2026-10-21 by the coordinating session (#2462): "a trap's late shot, a
	 * buried weapon's leap and a zone are priced and announced as the trap's (Type.Trap minion_damage and
	 * deployable_hit), carried by the record built here." A SKILL TRAP ALREADY USED UP, kept on its player: the trap,
	 * compared by identity although it is gone as `FLateSkillTrapSlow::Trap` is, and its type tags. Written by
	 * `ACataclysmMinion::TriggerSkillTrap` as the trap is used up; read by `UCataclysmSkillEffects::ApplyHit` for a blow
	 * no living gadget or trap prices, and by `UCataclysmSkillTemplate::LeaveZoneAlong` for a zone laid after the trap
	 * is gone. NO CLOCK, so a buried weapon's leap is the trap's however late it comes; at most `SpentSkillTrapsKept`
	 * are kept, the oldest let go first. Emptied at death. A skill gadget is never written here, so its late blows stay
	 * the player's (P5, 2026-10-16).
	 */
	struct FSpentSkillTrap
	{
		TWeakObjectPtr<AActor> Trap;
		FGameplayTagContainer TypeTags;
		/**
		 * SINCE TRAPS LAYER 4 (F4, F6): the enemy that set off the trigger it was used up by, and whether that trigger's
		 * share of the enemy's maximum health was already added, so a late blow of its cast on that enemy takes the
		 * increase and the share as an instant one does. Read off the trap by `NoteSkillTrapSpent`.
		 */
		TWeakObjectPtr<AActor> TriggeringEnemy;
		bool bGaveItsEnemysHealthShare = false;
		/**
		 * AND WHICH OF ITS TRIGGERINGS USED IT UP (`ACataclysmMinion::SkillTrapTriggersMade`), so a late blow of its cast
		 * names that triggering for Ambush's `TargetNotYetTriggeredYourTrap`. The Saboteur's device conditions,
		 * 2026-11-25.
		 */
		int32 Triggering = 0;

		/** AND ITS `ACataclysmMinion::MadeRoomMorePercent`, so a late blow of its cast deals it too. 2026-12-21. */
		float MadeRoomMorePercent = 0.0f;
	};
	TArray<FSpentSkillTrap> SpentSkillTraps;

	/** How many used-up traps a player keeps for their late blows: a number under the owner's delegation of unstated numbers. */
	static constexpr int32 SpentSkillTrapsKept = 64;

	/** `Trap` is being used up: keep it, with `TrapTypeTags`, for its cast's late blows. Nothing for a null trap. */
	void NoteSkillTrapSpent(AActor* Trap, const FGameplayTagContainer& TrapTypeTags);

	/**
	 * Whether `CastBy` names a skill trap of this player's already used up, and if so the kept record in `OutSpent`. By
	 * identity, so a weak pointer to a trap that is gone still finds it; an explicitly empty one finds nothing.
	 */
	bool SpentSkillTrapNamed(const TWeakObjectPtr<AActor>& CastBy, FSpentSkillTrap& OutSpent) const;

	/**
	 * TRAPS LAYER 4 (F6): the used-up trap `CastBy` names has added its trigger's share of its enemy's maximum health, by
	 * a late blow of its cast, so no later blow of the same trigger adds it again. Nothing for a trap not kept.
	 */
	void NoteSpentSkillTrapGaveItsEnemysHealthShare(const TWeakObjectPtr<AActor>& CastBy);

	/**
	 * TRAPS LAYER 4, "Enemies killed by traps explode, dealing 50%-100% of the trap's damage to all enemies within 4
	 * meters". Ruled 2026-10-21 by the coordinating session (F10 to F12). The action that makes an enemy the wearer kills
	 * EXPLODE FOR A SHARE OF THE BLOW THAT KILLED IT, the value the share in per cent: on `kill` and no other event,
	 * requiring `Type.Trap`, which the kill carries as the killing skill's tags for a blow of a trap's cast, instant or a
	 * late shot (F12). `tools/generate_datatables.py` holds the same name as `KILLING_BLOW_EXPLOSION_ACTION`. See
	 * `FCataclysmPoolAction::bExplodeVictimForKillingBlow`.
	 *
	 * THE EVENT LOOP ONLY RECORDS THE SHARE, as the overkill explosion's row does and for its reason: the kill site takes
	 * it once the loop has returned (`ACataclysmPlayerCharacter::OnSomethingDied`) and makes the explosion there, the
	 * killing blow's own figure before the victim's mitigation at the share (F10), through the overkill explosion's blast,
	 * `UCataclysmSkillEffects::ExplodeForOverkill`, at `UCataclysmSkillEffects::KillingBlowExplosionRadiusCm` (F11). NOT
	 * FOR A KILL BY A TICK (F12): a zone's sweep and the trap's own damage over time are no hit.
	 */
	static const TCHAR* ExplodeVictimForKillingBlowAction;

	/** The share the rows recorded for the kill in hand, read once and cleared; nought while the event loop runs. */
	float TakePendingKillingBlowExplosionSharePercent()
	{
		if (PoolActionDepth > 0)
		{
			return 0.0f;
		}
		const float Was = PendingKillingBlowExplosionSharePercent;
		PendingKillingBlowExplosionSharePercent = 0.0f;
		return Was;
	}

	/** What the rows recorded for the kill in hand. See `TakePendingKillingBlowExplosionSharePercent`. */
	float PendingKillingBlowExplosionSharePercent = 0.0f;

	/**
	 * How far that explosion reaches, in centimetres, the furthest any row that asked gives; read once and cleared.
	 * `UCataclysmSkillEffects::KillingBlowExplosionRadiusCm`, with the area of effect of the skill the row names (Thrown
	 * Axe, 2026-12-23); the row for every trap names no single skill and keeps the 4 metres.
	 */
	float TakePendingKillingBlowExplosionRadiusCm()
	{
		const float Was = PendingKillingBlowExplosionRadiusCm;
		PendingKillingBlowExplosionRadiusCm = 0.0f;
		return Was;
	}

	float PendingKillingBlowExplosionRadiusCm = 0.0f;

	/**
	 * TRAPS LAYER 5, the player's other traps. Ruled 2026-10-22 by the coordinating session (H1 to H11), and H5 (b) by the
	 * owner: "Chain the group (Recommended)" — "Every trap in a connected group within range goes off, each at most once.
	 * Each counts as triggered, so it slows its own enemy and adds a damage stack. Needs a small queue in the code."
	 *
	 * TWO ACTIONS, each with its value the radius in metres from the trap that triggered (`trap_triggered`) or the gadget
	 * destroyed (`gadget_destroyed`), and Scale Max Steps 1 for the nearest trap alone, empty for every one:
	 * `ArmTrapsNearbyAction` arms the player's standing unarmed traps there (`ACataclysmMinion::ArmSkillTrapsNear`), for
	 * "When a trap is triggered, the nearest unarmed trap within 10 meters arms instantly", "When a trap triggers it
	 * releases a shockwave that arms all traps within 15 meters instantly" and "When a gadget is destroyed it arms all
	 * traps within 12 meters instantly"; `TriggerTrapsNearbyAction` sets them off (`ACataclysmMinion::SetOffSkillTrapsNear`),
	 * for "Traps trigger simultaneously when any one of them is triggered, if within 8-12 meters of each other", "When a
	 * gadget is destroyed, the nearest active trap within 10 meters is triggered immediately" and, on `player_death` with a
	 * radius of nought for every trap, the trap half of "When you die, all your active traps and gadgets immediately
	 * trigger simultaneously". `tools/generate_datatables.py` holds the same names. No trigger cooldown (H9) on any of
	 * those. SINCE ISSUE #3201 (2026-12-09) that last row is "When your health falls below 25%, all your active traps
	 * and gadgets immediately trigger. (1 minute cd)", on `health_falls_below` at 25 with a radius of nought and a
	 * trigger cooldown of 60 seconds; `player_death` is still acted on and no row uses it.
	 */
	static const TCHAR* ArmTrapsNearbyAction;
	static const TCHAR* TriggerTrapsNearbyAction;

	/**
	 * THE QUEUE (H5 (b), and G-1 (a) of 2026-10-22: a trap set off by a row is a whole trigger): the traps a row's action has
	 * chosen to set off, recorded by `ACataclysmMinion::SetOffSkillTrapsNear` while that row acts, and set off by
	 * `DrainQueuedSkillTrapSetOffs` once the outermost call is at depth nought again, each by its ordinary
	 * `TriggerSkillTrap`. So its own `trap_triggered` and every event its instant blows raise are answered as a trap's an
	 * enemy set off are. Each trap compared by identity; `bEvenForADeadPlayer` for the traps the player's death sets off.
	 */
	struct FQueuedSkillTrapSetOff
	{
		TWeakObjectPtr<AActor> Trap;
		bool bEvenForADeadPlayer = false;
	};
	TArray<FQueuedSkillTrapSetOff> QueuedSkillTrapSetOffs;

	/**
	 * THE CHAIN GUARD (H5 (b)): every skill trap set off in the chain in hand, the trap that began it included, each added
	 * WHEN IT IS RECORDED, before it goes off, so no trap is recorded twice; a trap here is never chosen again until the chain
	 * ends. ONE CHAIN IS ONE EVENT ACTED ON AT DEPTH NOUGHT AND EVERYTHING IT RECORDED: emptied when the outermost drain
	 * ends. So each trap goes off at most once a chain, a rearmed one included, and the queue holds at most one record for
	 * each trap standing when the chain began.
	 */
	TArray<TWeakObjectPtr<AActor>> SkillTrapsSetOffThisChain;

	/** Whether the queue is being drained now, so a drain reached from inside it returns at once. */
	bool bDrainingQueuedSkillTrapSetOffs = false;

	/** Record `Trap` to be set off once the row acting now has finished. */
	void QueueSkillTrapSetOff(AActor* Trap, bool bEvenForADeadPlayer);

	/** Set off each recorded trap in the order recorded, at depth nought, then end the chain. Only the outermost call acts. */
	void DrainQueuedSkillTrapSetOffs();

	/** Arm or set off the player's traps as `Action` states for `Event`, naming `EventTarget`. How many. */
	int32 ActOnSkillTrapsNearby(const FCataclysmPoolAction& Action, FName Event, const AActor* EventTarget);

	/**
	 * TRAPS LAYER 6, a nearby gadget fires at a trap's enemy. Ruled 2026-10-22 by the coordinating session (J1 to J10).
	 * EVERY GADGET THAT HAS AN ATTACK SINCE 2026-12-21 (`ACataclysmMinion::CanFireAShot`): the owner's approval of the
	 * Saboteur's changes, line 5, "They work for every trap and every gadget, whatever skill or enchantment makes it".
	 * Until then J2 left War's Bolt Turret and Ballista out.
	 *
	 * ONE ACTION on `trap_triggered` (J10), for "When a trap is triggered near an active gadget, the gadget fires an
	 * immediate bonus shot at the triggering enemy, no more than once a second" (value 100, Event Value 10: the nearest
	 * gadget within 10 m of the trap, J1) and "For every 3 traps triggered, your nearest gadget fires a massive overcharged shot dealing
	 * 200%-400% of its normal damage" (value 200 to 400, a "more" on that one shot, J6; Event Value nought, any distance,
	 * J5; Every Nth 3 with no window, one count per player, forced triggers included, emptied at death, J4). AT THE
	 * TRIGGER'S TRIGGERING ENEMY (J3): none, dead or gone, no shot. THE NEAREST GADGET WHOSE SHOT REACHES THAT ENEMY, and
	 * with none, or no enemy, the count of three and the row's cooldown are kept (ruled 2026-12-23; until then J5 started the
	 * count again). A TRIGGER COOLDOWN ONLY WHERE THE ROW STATES ONE (until
	 * 2026-12-21 none could, J9): Synchronized's and the first enchantment's say "no more than once a second".
	 * `tools/generate_datatables.py` holds the same name as `GADGET_FIRES_AT_TRAP_ENEMY_ACTION`.
	 */
	static const TCHAR* GadgetFiresAtTrapEnemyAction;

	/**
	 * THE QUEUE OF SHOTS, as traps layer 5's queue of set-off traps (G-1 (a)): the row CHOOSES the gadget and records the
	 * shot while it acts, at depth one, where every event the shot's blows raised would be dropped; the outermost call
	 * fires it once it is at depth nought again (`DrainQueuedGadgetShotsAtTrapEnemies`), so the gadget's `deployable_hit`,
	 * `hit_dealt`, `first_hit_dealt`, `kill` and `dot_applied` are answered as its clock's cast's are (J2: "priced and
	 * announced as its clock's cast"). Each gadget and enemy compared by identity; the "more" as a multiplier.
	 */
	struct FQueuedGadgetShotAtTrapEnemy
	{
		TWeakObjectPtr<AActor> Gadget;
		TWeakObjectPtr<AActor> Enemy;
		float DamageMultiplier = 1.0f;
	};
	TArray<FQueuedGadgetShotAtTrapEnemy> QueuedGadgetShotsAtTrapEnemies;

	/** Whether the queue of shots is being drained now, so a drain reached from inside a shot returns at once. */
	bool bDrainingQueuedGadgetShotsAtTrapEnemies = false;

	/** Cat's Cradle's seen wires, one for each pair of devices within reach. See `StepCatsCradle`. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ACataclysmDeviceWire>> DeviceWires;

	/** When each enemy was last caught by a wire, by the world's clock. See `StepCatsCradle`. */
	TMap<TWeakObjectPtr<AActor>, float> DeviceWireCaughtAtSeconds;

	/**
	 * Choose the gadget `Action` names for the trap whose `trap_triggered` is being raised (`SkillTrapRaisingItsTrigger`) and
	 * record its shot at `EventTarget`. Whether one was recorded: not for no enemy, no gadget, or no trap raising its event.
	 */
	bool QueueGadgetShotAtTrapEnemy(const FCataclysmPoolAction& Action, const AActor* EventTarget);

	/** Fire each recorded shot in the order recorded, at depth nought. Only the outermost call acts. */
	void DrainQueuedGadgetShotsAtTrapEnemies();

	/**
	 * Record a shot of `Gadget` at `Enemy` at `DamageMultiplier` of its blow, fired by the drain above: Coordinated
	 * Strike's and Power Surge's, window 2 (2026-11-28). Nothing for a gadget or an enemy missing or dead.
	 */
	void QueueGadgetShot(ACataclysmMinion* Gadget, AActor* Enemy, float DamageMultiplier);

	/**
	 * #2472, A PLAYER'S DEATH INSIDE ONE OF ITS OWN ABILITY ACTIVATIONS. Ruled 2026-10-22 by the coordinating session: the
	 * two death drains (the gadget half's death casts, #15, and traps layer 5's set-offs) also wait while the ability list
	 * is locked, and run again when the player's own activation ends. The engine holds `ABILITYLIST_SCOPE_LOCK` across an
	 * activation (`UAbilitySystemComponent::InternalTryActivateAbility`), a grant made under it is only deferred, and
	 * `UCataclysmTriggeredSkill::Trigger` refuses a deferred grant: so a skill gadget's area cast that killed its own player
	 * ("Your deployables and traps deal full damage to you if you are within their blast radius") used to lose every
	 * death cast and every trap trigger of "When you die, all your active traps and gadgets immediately trigger
	 * simultaneously". The lock count is the engine's own, protected member.
	 */
	bool AbilityListIsLocked() const;

	/** Whether the player's death has gadget death casts kept for the end of the activation that locked the list. */
	bool bGadgetDeathCastsWaiting = false;

	/**
	 * Asked by `ACataclysmMinion::FireEveryGadgetAtTheDeathOf` before it fires anything: while the list is locked, keep the
	 * death casts for later and answer true, so nothing fires now; otherwise false.
	 */
	bool KeepGadgetDeathCastsWhileLocked();

	/**
	 * Fire the kept death casts once, at depth one as #15's are fired inside the death's row action, so their blows'
	 * events are dropped as those are. Nothing while the list is locked or with nothing kept.
	 */
	void DrainWaitingGadgetDeathCasts();

	/**
	 * THE GADGETS WHOSE VOLLEY WAITS FOR THE ABILITY LIST, 2026-12-21: Phalanx Stance has its caster's gadgets fire inside
	 * its own activation, which locks the list, and every cast a gadget makes under the lock is refused (#2472). Held
	 * weakly: one gone by then fires nothing.
	 */
	TArray<TWeakObjectPtr<ACataclysmMinion>> GadgetVolleysWaiting;

	/**
	 * Asked by `ACataclysmMinion::FireVolley` for a volley that casts a skill: while the list is locked, keep `Gadget`'s
	 * volley for later and answer true, so nothing fires now; otherwise false.
	 */
	bool KeepGadgetVolleyWhileLocked(ACataclysmMinion* Gadget);

	/**
	 * Have each gadget kept above fire its volley, once, as its clock would: at depth nought, so its blows raise their
	 * events. Nothing inside an event, while the list is locked, or with nobody kept.
	 */
	void DrainWaitingGadgetVolleys();

	/**
	 * Called after each `TryActivateAbility` this project makes, when an activation has ended: at depth nought and with
	 * the list unlocked, drain what waited, in the order the death's own event drains it: the kept death casts, the
	 * queued deaths, the set-off traps, the gadgets' shots. And then the gadgets' volleys.
	 */
	void ActOnWhatWaitedForTheAbilityList();

protected:
	/** One aura's hold on a pool. Ruled 2026-11-27; see `HoldAuraReservation`. */
	struct FAuraReservation
	{
		TWeakObjectPtr<const UObject> Holder;
		FGameplayAbilitySpecHandle Handle;
		float Amount = 0.0f;
		bool bFromHealth = false;
	};

	/** The auras holding a reserve, in the order they were switched on. Not replicated: the server's abilities hold. */
	TArray<FAuraReservation> AuraReservations;

	/** The summed holds on one pool, unclamped, from live holders only. */
	float SumOfAuraReservations(bool bFromHealth) const;

	/** Slots pressed since the last ProcessAbilityInput. Not replicated; local input only. */
	TArray<FGameplayAbilitySpecHandle> InputPressedSpecHandles;

	/** Slots released since the last ProcessAbilityInput. */
	TArray<FGameplayAbilitySpecHandle> InputReleasedSpecHandles;

	/** The slot key each handle in `InputPressedSpecHandles` was pressed by, for this frame only. */
	TMap<FGameplayAbilitySpecHandle, FGameplayTag> KeyOfPressedSpec;

	/** The slot keys that are down. Kept across a pause and a stun, as `SlotKeysRefusalSaid` is. Not replicated; local input only. */
	TSet<FGameplayTag> SlotKeysDown;

	/** Of `InputPressedSpecHandles`, those whose key has gone down since the last ProcessAbilityInput; the others' keys are held. */
	TSet<FGameplayAbilitySpecHandle> KeysJustDown;

	/**
	 * The slot keys that are down and whose press has already written its "PRESS REFUSED" line, so the later frames of
	 * the same press write none. A key is pressed again every frame it is held (`ETriggerEvent::Triggered`), and a held
	 * key whose skill was refused wrote a line on each of them: Grapple's and Bolt Turret's, in the owner's logs of
	 * 2026-12-12. Added by `ProcessAbilityInput`, removed by `AbilityInputTagReleased`, emptied by
	 * `ForgetHeldSlotKeys`. Not replicated; local input only.
	 */
	TSet<FGameplayTag> SlotKeysRefusalSaid;

	/**
	 * End a use that nothing is left to end (`UCataclysmSkillTemplate::NothingWillEndThisUse`), or put right a skill counted
	 * as running that does not run, and say so in the log. True when it did. AN ERROR IN A TEST, so the run fails and names the
	 * skill; a warning in play, where the press that found it then starts the skill.
	 */
	bool EndAUseNothingWillEnd(FGameplayAbilitySpecHandle Handle);

	/** Every "PRESS UNANSWERED" line written. See `PressesUnansweredCount`. */
	int32 PressesUnanswered = 0;

	/** Every "PRESS REFUSED" line written. See `PressRefusalsSaidCount`. */
	int32 PressRefusalsSaid = 0;

	/**
	 * The modifiers themselves, and the handle of each, at the same index.
	 *
	 * TWO ARRAYS RATHER THAN ONE ARRAY OF PAIRS so that GetStatModifiers can
	 * hand the pipeline exactly what it takes without building a copy on every
	 * hit. The two are always the same length; every function that changes one
	 * changes the other in the same statement.
	 */
	TArray<FCataclysmStatModifier> StatModifiers;

	/**
	 * What each character-sheet stat was worked out from. Issue #943.
	 *
	 * SEPARATE FROM `StatModifiers` ABOVE, WHICH IS A DIFFERENT LIST FOR A
	 * DIFFERENT PURPOSE. That one holds modifiers a live skill buff granted and
	 * will take away again, each with a handle so it can be revoked. This one is
	 * the character's standing stat line -- what its class, its gear and its
	 * spent passive points come to -- rewritten wholesale by every refresh and
	 * never revoked piecemeal.
	 *
	 * NOT REPLICATED, for the reason the leech list is not: what a remote client
	 * needs is the resulting numbers, and every one of them is already a
	 * replicated attribute. A hit is resolved on the authority.
	 */
	TMap<FName, FCataclysmStatInputs> StatInputs;

	/** `GetMinionFiguresCount`. One at the start, so a minion whose last read saw none (nought) reads at its first step. */
	uint32 MinionFiguresCount = 1;

	/**
	 * A maximum's attribute, plus what the refresh could not fold into it.
	 * Issue #1515.
	 *
	 * WHAT `MaximumEnergyShield` AND `MaximumClassResource` BOTH ASK. The
	 * refresh writes each maximum's attribute from every row on the stat, judged
	 * with no skill in hand and nothing known about the character, so an
	 * unconditioned flat row or increase is ALREADY INSIDE the attribute. What is
	 * missing is only what that judgement could not see: a scaled row, whose
	 * reading was unknown, and a conditioned one.
	 *
	 * SO THIS ADDS THE DIFFERENCE, NOT THE ROWS. It works the stat out twice from
	 * the recorded line -- once with the character's readings, once exactly as
	 * the refresh did -- and adds what separates them to the attribute. The rule
	 * `AttackDamageMoreForSkill` follows for the "more" bucket, applied to the
	 * whole figure. Running every row over the attribute instead, which both
	 * lookups did until 2026-09-23, counted each unconditioned row twice.
	 *
	 * THE ATTRIBUTE STAYS THE STARTING POINT, so anything written straight to it
	 * -- a restored save, a dungeon floor, a test -- is kept.
	 *
	 * THE ATTRIBUTE ITSELF WHEN NOTHING IS RECORDED for the stat, which is every
	 * enemy and a player before its first refresh.
	 */
	float AttributePlusWhatWasNotFolded(FName Stat, float Attribute) const;

	/** What the worn items do when an event happens. See `SetPoolActions`. */
	TArray<FCataclysmPoolAction> PoolActions;

	/** See `SetSkillTagChanges`. */
	TArray<FCataclysmSkillTagChange> SkillTagChanges;

	/** The ailment this character last applied to another, by name. See `NoteDotApplied`. */
	FString LastAppliedDotAilment;

	/** One row's own stacks: how many, and when the last was granted. */
	struct FOwnStack
	{
		int32 Count = 0;
		float GrantedAtSeconds = 0.0f;
		float WindowSeconds = 0.0f;
	};

	/**
	 * Every row's own stacks, by `FCataclysmStatModifier::StackKey`. Issue
	 * #1833. THE SAME SHAPE AS `StackCounts`: one count and one timestamp, a
	 * grant restarts the window, and the whole count lapses together.
	 */
	TMap<FName, FOwnStack> OwnStacks;

	/**
	 * When each action row with a trigger cooldown may fire again, in world
	 * seconds, by `FCataclysmPoolAction::TriggerKey`. Issue #1833 group D.
	 *
	 * NOT CLEARED AT DEATH, a judgement: a cooldown is the row's own clock, and
	 * dying is not a reason for a once-a-while effect to be ready again.
	 */
	TMap<FName, float> TriggerReadyAtSeconds;

	/** Exsanguinate's strikes for a cost of this much health. Answers how many enemies they struck. */
	int32 StrikeForAHealthCost(float HealthSpent);

	/** Blood Tithe's part of a cost of this much health, paid for a skill of this slot. Answers the seconds taken off. */
	float ShortenCooldownsForAHealthCost(float HealthSpent, ECataclysmAbilitySlot PaidFor);

	/** What skills have cost toward Blood Tithe's next second, in percent of maximum health. */
	float HealthCostTowardACooldownCut = 0.0f;

	/** What `CountTowardTheNextSecond` has counted since the last whole second. */
	float SecondsTowardTheNext = 0.0f;

	/** Whether this action may fire now, as far as its trigger cooldown goes. */
	bool TriggerReady(const FCataclysmPoolAction& Action) const;

	/** The share of maximum health this character counts as holding, in percent, or -1 for none. */
	float HealthPercentNow() const;

	/**
	 * Whether `health_falls_below` crossed this row's threshold: the share
	 * before, carried as the event's amount, at or above it, and the share now
	 * below it. For `fervour_spent`, whether at least the Event Value was spent;
	 * for `nearby_death`, whether the death, carried as the amount in metres,
	 * was within the row's radius; for `enemy_moved`, whether the row has acted
	 * for fewer enemies in the last second than its Event Value allows. True for
	 * every other event.
	 */
	bool EventThresholdCrossed(const FCataclysmPoolAction& Action, float EventAmount) const;

	/**
	 * When each `enemy_moved` row with an Event Value last acted, in world seconds, by its `ResetKey`: the Singularity's
	 * Slingshot, "for at most 5 enemies a second" (2026-12-21). ANY ONE SECOND, measured back from now, so no two seconds
	 * side by side hold ten.
	 */
	TMap<FName, TArray<float>> EnemyMovedRowActedAtSeconds;

	/** Record that `Action` acted now, if it is such a row. Its own second's worth is kept and nothing older. */
	void NoteEnemyMovedRowActed(const FCataclysmPoolAction& Action);

	/** The share of maximum health last noted, in percent, or -1 before any. */
	float LastHealthPercentNoted = -1.0f;

	/** Start this action's trigger cooldown, if it has one. Called when it fires. */
	void NoteTriggerFired(const FCataclysmPoolAction& Action);

	/** One row's hits in a row: on whom, how many, and when the last landed. */
	struct FConsecutiveHits
	{
		TWeakObjectPtr<const AActor> Target;
		int32 Count = 0;
		float LastAtSeconds = 0.0f;
	};

	/**
	 * Every row's hits in a row, by `FCataclysmStatModifier::StackKey`. Issue
	 * #1833, phase 2. Kept apart from `OwnStacks` because a count belongs to
	 * one enemy and has no window.
	 */
	TMap<FName, FConsecutiveHits> ConsecutiveHits;

	/** One row's stacks placed on this character by another. */
	struct FPlacedStack
	{
		int32 Count = 0;
		float GrantedAtSeconds = 0.0f;
		float WindowSeconds = 0.0f;
		float PercentPerStack = 0.0f;
		EPlacedStackKind Kind = EPlacedStackKind::ArmourRemoved;
	};

	/**
	 * Every row's stacks placed on this character, by the row. Issue #1833,
	 * phase 2. The own-stack shape: a grant restarts the window and the whole
	 * count lapses together.
	 */
	TMap<FName, FPlacedStack> PlacedStacks;

	/** What the placed stacks of one kind take away, or add, now, summed, unclamped. */
	float PlacedPercentNow(EPlacedStackKind Kind) const;

	/** What one applier's worn rows hung on one ailment this character carries. */
	struct FCarriedRiders
	{
		TWeakObjectPtr<const UCataclysmAbilitySystemComponent> Applier;
		TMap<ECataclysmAilmentRider, float> Percent;
	};

	/** The riders this character carries, by the ailment's tag. See `ReceiveAilmentRiders`. */
	TMap<FGameplayTag, FCarriedRiders> AilmentRiders;

	/** What one applier's row cuts from what this character deals while it carries one debuff. */
	struct FDebuffDamageCut
	{
		TWeakObjectPtr<const UCataclysmAbilitySystemComponent> Applier;
		float Percent = 0.0f;
	};

	/** The cuts this character carries, by the debuff's tag. See `ReceiveDebuffDamageCut`. */
	TMap<FGameplayTag, FDebuffDamageCut> DebuffDamageCuts;

	/**
	 * Write this character's maximum health as its ailments' riders leave it:
	 * its unlowered maximum times (100 - the percentage) / 100, the percentage
	 * being `ECataclysmAilmentRider::MaxHealthRemoved` summed over the ailments
	 * it carries now and held to `MaxAilmentMaxHealthRemovedPercent`. Ruled
	 * 2026-10-08: "Enemies with Necrosis have 1%-2% less maximum health".
	 *
	 * CALLED AT THREE MOMENTS AND READ NOWHERE ELSE. When the number is
	 * RECEIVED: the ailment's tag arriving with the number on record, or
	 * `ReceiveAilmentRiders` for an ailment already carried. When it is
	 * REPLACED: `ReceiveAilmentRiders`, for another applier's number or for an
	 * applier that no longer has one. When the ailment ENDS: its tag leaving,
	 * by time, by removal or by a cleanse. A call that finds the percentage
	 * unchanged writes nothing, which is what a refresh is.
	 *
	 * THE UNLOWERED MAXIMUM IS REMEMBERED, so the return writes that figure
	 * back and not one worked out by dividing. If something else has written
	 * the maximum while it was lowered, the difference it made is kept: the
	 * unlowered figure becomes the remembered one plus that difference.
	 *
	 * HEALTH IS BROUGHT DOWN BY `UCataclysmVitalAttributeSet::PostAttributeChange`
	 * and by nothing here, and that hook never raises it. Nothing is announced
	 * as damage.
	 *
	 * @param Changed       the ailment whose tag has just come or gone, or none
	 * @param ChangedCount  how many of it the character holds now. Handed over
	 *                      and not asked, so the answer does not depend on
	 *                      whether the engine has finished its own count
	 */
	void RewriteMaximumHealthForAilments(const FGameplayTag& Changed = FGameplayTag(),
										 int32 ChangedCount = 0);

	/** An ailment that carries a maximum health rider came or went. */
	void OnMaxHealthRiderAilmentTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** The ailments whose tag is watched for the above, each registered once. */
	TSet<FGameplayTag> MaxHealthRiderAilmentsWatched;

	/** The percentage `RewriteMaximumHealthForAilments` holds off the maximum now. */
	float AilmentMaxHealthRemovedInForce = 0.0f;

	/** The maximum health base before it was lowered. Meaningless when nothing is in force. */
	float UnloweredMaximumHealth = 0.0f;

	/** The lowered base as the engine stored it, to tell whether something else has written it since. */
	float LoweredMaximumHealthWritten = 0.0f;

	/** One "every Nth" row's count, and the combat it was counted in, if any. */
	struct FNthCount
	{
		int32 Count = 0;
		bool bInCombat = false;
		float CombatStartedAtSeconds = -1.0f;
	};

	/** Every worn "every Nth" row's count, by `FCataclysmPoolAction::NthKey`. */
	TMap<FName, FNthCount> NthCounts;

	/** A row's count now: nought once the combat it was counted in has ended. */
	int32 StandingNthCount(FName Key) const;

	/** The Percent of every worn row of this kind whose next event is its Nth. */
	float NthPercentDue(ECataclysmEveryNth Kind) const;

	/** Whether a count is still standing: in combat, and begun in this one. */
	bool ConsecutiveHitsStanding(const FConsecutiveHits& Held) const;

	/** One row's held next-use charges. Issue #1833, phase 2. */
	struct FNextUseCharge
	{
		int32 Count = 0;
		int32 Cap = 1;
		float Percent = 0.0f;
		bool bAttack = false;
		bool bEffectiveness = false;
		bool bSpellCooldown = false;
	};

	/**
	 * How many times each timed action has been granted in the current combat,
	 * and which combat that was. Issue #1833.
	 *
	 * KEPT FOR EACH ROW, by `TimedGrantKeyOf`. Until 2026-10-08 a pool row with
	 * neither a next-use nor a stack key was counted under its pool and period,
	 * so two such rows on one character shared one count.
	 */
	TMap<FName, int32> TimedGrantsGiven;
	float TimedGrantsCombatStartedAt = -1.0f;

	/**
	 * What one timed action's count of periods is kept under. Ruled 2026-10-08.
	 *
	 * ITS NEXT-USE KEY, ELSE ITS STACK KEY, AS BEFORE; THEN ITS TRIGGER KEY,
	 * which is new. `FCataclysmPoolAction::TriggerKey` is the enchantment, the
	 * action and the event, "a triple no two rows share", set on every action
	 * read from a row, and built from the row's own cells, so it is the same
	 * after an equipment refresh inside one combat. Two rows that both drain
	 * health every second ("After 10 seconds in combat you begin losing 2%-4%
	 * of your maximum HP per second" and a drain while channelling) therefore
	 * keep a count each.
	 *
	 * LAST, THE POOL AND THE PERIOD, for an action built by hand with none of
	 * the three. That is what every pool row was counted under until this
	 * ruling, and it is why two of them shared one count.
	 */
	static FName TimedGrantKeyOf(const FCataclysmPoolAction& Action);

	/**
	 * Every row's held next-use charges, by `FCataclysmPoolAction::NextUseKey`.
	 * No timestamp, because a charge has no duration.
	 */
	TMap<FName, FNextUseCharge> NextUseCharges;

	/**
	 * A slot's spent uses and what its next recharge needs. Issue #1833,
	 * skill charges. See `SpendSkillCharge`.
	 */
	struct FSkillCharges
	{
		/** Uses spent and not yet recharged, the one recharging included. */
		int32 Spent = 0;

		/** The length the last use worked out, which the next recharge runs. */
		float RechargeSeconds = 0.0f;

		/** The skill's tags, which say its maximum when a recharge ends. */
		FGameplayTagContainer SkillTags;

		/** Whether the cooldown tag's removal is being listened for. */
		bool bWatching = false;

		/** Whether the cooldown running now was begun by a gadget move. Off when it ends. See `CutNextGadgetMoveCooldown`. */
		bool bBegunByAGadgetMove = false;

		/** Whether the skill was made for the Ultimate slot, for a cooldown kept off the keys. See `StepUltimateCooldown`. */
		bool bOfAnUltimate = false;
	};
	TMap<ECataclysmAbilitySlot, FSkillCharges> SkillCharges;

	/** When `StepUltimateCooldown` was last called, in world seconds, or -1. */
	float UltimateCooldownSteppedAtSeconds = -1.0f;

	/**
	 * Take `Taken` off every cooldown running under any tag of `Keys`: seconds, or per cent of what each has left for
	 * `bShare`. One with no more left than that ends. Returns how many were running. `ReduceCooldowns` and
	 * `CutNextGadgetMoveCooldown` shorten through this.
	 */
	int32 ShortenRunningCooldowns(const FGameplayTagContainer& Keys, float Taken, bool bShare);

	/** When each slot's last spaced use was made, by the world's clock. See `NoteSkillChargeUsed`. */
	TMap<ECataclysmAbilitySlot, float> SkillChargeUsedAtSeconds;

	/**
	 * The skills a choice took off the keys while their cooldown ran, by row: the world clock's time the cooldown
	 * ends, and the charges the key held. `CarryCooldownsToNewKeys` writes one and spends it when the skill returns, so
	 * two choices do not reset a cooldown (issue #2524). An entry whose time has passed starts nothing.
	 */
	TMap<FName, TPair<float, FSkillCharges>> CooldownsOffTheKeys;

	/** Spent uses, at least one while the cooldown runs, at most `Maximum`. */
	int32 SkillChargesSpent(ECataclysmAbilitySlot Slot, int32 Maximum) const;

	/**
	 * A slot's cooldown tag came or went. When it went, one use has recharged,
	 * and the next recharge starts if any use is still spent.
	 */
	void OnSkillRechargeTagChanged(const FGameplayTag Tag, int32 NewCount,
								   ECataclysmAbilitySlot Slot);

	/** Nothing Wasted's store. Issue #1515. */
	float StoredMitigatedDamage = 0.0f;

	/** Flesh Oath's record: when each hit was taken, in world seconds, and what was removed from it. 2026-12-21. */
	TArray<TPair<double, float>> MitigatedFromHits;

	/** Spiteful Guard's store of blocked damage. V2b, 2026-11-25. */
	float StoredBlockedDamage = 0.0f;

	/** What the energy shield absorbed, kept for the next attack. See `ShieldAbsorbedAddedCapStat`. */
	float StoredShieldAbsorbedDamage = 0.0f;

	/** What absorbed spells would have dealt, kept for the next attack. See `SpellAbsorbedAddedCapStat`. */
	float StoredSpellAbsorbedDamage = 0.0f;

	/** Titanfall's store for the next attack, its window's end and its clock. See `TryTitanfall`. */
	float TitanfallStore = 0.0f;

	/**
	 * What a `next_attack_bonus_of_*` row stored for the next attack: the larger of what it stored and what was held.
	 * Paid whole with Titanfall's store by `SpendStoredAbsorbedDamage`. The War trees' engine slice E2 (2026-11-27).
	 */
	float NextAttackBonusStore = 0.0f;

	/** Braced Guard's store of blocked damage for the next attack. See `StoreBlockedDamageForNextAttack`. Slice WS4b. */
	float BlockedDamageForNextAttack = 0.0f;

	/** The hits Braced Guard's store is still to be paid over. See `BlockedDamageHitsLeftNow`. WAR-SHD-P-2. */
	int32 BlockedDamageHitsLeft = 0;

	/** What that store is drawn as when it is spent, and the most it could hold when it was last filled. */
	FName BlockedDamageStoredBy;
	FName BlockedDamageDrawnAs;
	float BlockedDamageCeiling = 0.0f;

	float TitanfallUnkillableUntilSeconds = -1.0f;
	float TitanfallReadyAtSeconds = 0.0f;
	bool bTitanfallHasFired = false;

	/** The temporary absorb, separate from the energy shield. See `GrantTemporaryAbsorb`. */
	float TemporaryAbsorb = 0.0f;

	/** The barrier: the part of `TemporaryAbsorb` leech overheal, Thick Skin and Glutton fill. See `DecayLeechAbsorb`. */
	float LeechAbsorb = 0.0f;

	/**
	 * How much more the barrier may take, or below nought by how much it is over its limit. What the overheal enchantment
	 * could hold of the rest of the absorb takes up room, so healing never fills two limits; a shield granted for a time
	 * takes none beyond that.
	 */
	float BarrierRoom() const;

	/** Add this much to the barrier, as far as `BarrierRoom` allows. Every source adds through here. */
	void AddToTheBarrier(float Amount);

	/** When a critical strike last kept the barrier, or below nought for never. See `AddCriticalStrikeBarrier`. */
	float LastCriticalStrikeBarrierAtSeconds = -1.0f;

	/** When healing without room last kept the barrier, or below nought for never. See `NoteOverheal`. */
	float LastHealingOverflowAtSeconds = -1.0f;

	/** See `AttacksCountedAtFullFervourLeft`. The owner's Berserker tree edit, 2026-12-21. */
	int32 AttacksCountedAtFullFervour = 0;

	/** When a leech payment last healed this character, or below nought for never. See `IsLeechingLife`. */
	float LastLeechHealedAtSeconds = -1.0f;

	/** Whether retaliation is being paid for a big hit now. See `IsPayingForABigHit`. V3a, 2026-11-25. */
	bool bPayingForABigHit = false;

	/** What the big hit whose `big_hit_taken` rows are acting was worth before defences. See `NoteBigHitTaken`. */
	float BigHitBlowWorth = 0.0f;

	/** See `FrenzyKillsHeld`. V3b, 2026-11-25. */
	int32 FrenzyKills = 0;

	/** See `SetAttackBeingAnnouncedSent`. V3b, 2026-11-25. */
	float AttackBeingAnnouncedSent = 0.0f;

	/** See `LastTrapPlaced`. V4a, 2026-11-25; the whole trap and not its slot alone since 2026-12-21. */
	FCataclysmPlacedTrap LastTrap;

	/** See `SetHitBeingAnnouncedSent`. V5a, 2026-11-25. */
	float HitBeingAnnouncedSent = 0.0f;

	/** See `SetHitBeingAnnouncedLanded`. The owner's ruling of 2026-11-26 on ailments. */
	float HitBeingAnnouncedLanded = 0.0f;

	/** See `SetHitBeingAnnouncedCritical`. The War trees' slice E1 (2026-11-27). */
	int32 HitBeingAnnouncedCritical = -1;

	/** See `SetHitBeingAnnouncedAsTheWearers`. The new-code drawbacks' slice 5 (2026-12-18). */
	int32 HitBeingAnnouncedAsTheWearers = -1;

	/** See `SetHitBeingAnnouncedCritMultiplier`. Issue #3258 (2026-12-11). */
	float HitBeingAnnouncedCritMultiplier = 0.0f;

	/** See `SetAttackBeganAtFullFervour`. The War trees' slice E1 (2026-11-27). */
	bool bAttackBeganAtFullFervour = false;

	/** See `SetAttacksFirstHitPending`. Seismic Slam, 2026-12-18. */
	bool bAttacksFirstHitPending = false;

	/** Whether the hit taken being announced was blocked: 1, 0, or -1 with none. Held by `NoteHitTaken`. War trees E2. */
	int32 HitTakenBlockedNow = -1;

	/** See `SpendNextRetaliationMorePercent`. The War trees' engine slice E2 (2026-11-27). */
	float NextRetaliationMorePercent = 0.0f;

	/** When the next blocked lethal hit may be survived, or -1 for never survived one. The Last Bastion (E3). */
	float BlockedLethalHitSurvivalNextAllowedSeconds = -1.0f;

	/** The seconds of combat held when the current combat began. See `CombatSecondsHeld`. War trees E3. */
	float CombatSecondsCarriedIn = 0.0f;

	/** When and how much damage was taken, oldest first, pruned past `RecentDamageTakenSeconds`. War trees E3. */
	TArray<TPair<float, float>> RecentDamageTaken;

	/** What the last retaliation payment took from one enemy, for Spreading Thorns. Nought until one is paid. */
	float LastRetaliationTaken = 0.0f;

	/** A Phantom Blades echo waiting to strike. */
	struct FPendingEcho
	{
		TWeakObjectPtr<AActor> Target;
		float DueAtSeconds = 0.0f;
		float Percent = 0.0f;
		/**
		 * An `echo_hit_later`'s blow, the share of what its hit sent, taken when the hit was announced. Above nought for
		 * that kind alone, which is struck as a direct blow of this amount; nought for `echo_strike_later`, which is
		 * struck as a hit at `Percent` of weapon damage.
		 */
		float SentShare = 0.0f;
		/** Whether an `echo_hit_later`'s hit was a critical strike, which its echo copies (J1c, 2026-12-10). */
		bool bCritical = false;
		/** And the multiplier that hit was dealt at, which its echo is struck at. Nought when not critical. #3258. */
		float CritMultiplier = 0.0f;
		FGameplayTagContainer Tags;
		/** For an `echo_hit_later`: the skill whose blow it is, so that the second one is seen as the first was. */
		TWeakObjectPtr<const class UCataclysmSkillTemplate> SeenAs;
		/** How far from where its target was last seen alive it finds another when that one has died, in centimetres: nought for
		 *  one that is then dropped. Hollow Edge's skill enchantment, VOI-DAG-P-1, 2026-12-23. */
		float PassesOnWithinCm = 0.0f;
		FVector LastSeenAt = FVector::ZeroVector;
		/** For Hollow Edge's: the skill whose look shows the wound that opens again, and its damage type. None for any other. */
		FName OpensAs;
		FName DrawnAsType;
	};
	TArray<FPendingEcho> PendingEchoes;
	bool bStrikingAnEcho = false;

	/** Record the hit being announced to land again after `AfterSeconds` for `Share` of what a hit sends. */
	void HoldAnEchoOfThisHit(const AActor* Target, float Share, float AfterSeconds,
							 const FGameplayTagContainer* EventTags, const class UCataclysmSkillTemplate* SeenAs = nullptr,
							 float PassesOnWithinCm = 0.0f, FName OpensAs = NAME_None, FName DrawnAsType = NAME_None);

	/** Strike every echo whose time has come; drop those whose target is gone or dead, unless a row passes them on to the
	 *  nearest living enemy. Run by `StepTimedGrants`. */
	void StrikeDueEchoes();

	/**
	 * Whether some row in `StatInputs` is scaled by `max_health_from_other_sources` (Colossus, R3), set by
	 * `NoteWhatTheRowsAsk` whenever the inputs are written. `CurrentConditions` works the reading out only then, because
	 * it runs on every stat asked. The War trees' slice E3 (2026-11-27).
	 */
	bool bSomeRowAsksMaximumHealthFromOtherSources = false;

	/** The same for `evasion_before_removal` (Calculated Risk) and `trap_kinds_active` (Hair Wire Expertise). Window 2. */
	bool bSomeRowAsksEvasionBeforeRemoval = false;
	bool bSomeRowAsksTrapKindsActive = false;

	/** The same for `energy_shield_before_removal` (For the Horde, the owner's Ritualist tree edit of 2026-12-20). */
	bool bSomeRowAsksEnergyShieldBeforeRemoval = false;

	/**
	 * What `health_owed_counts_as_missing` comes to, set by `NoteWhatTheRowsAsk`. NOT ASKED FOR EACH TIME, because
	 * `CurrentConditions` needs the answer and asking a stat calls `CurrentConditions`. So a row of it may carry no
	 * condition: one that did would be read with nothing known, and refused. Deficit, 2026-12-21.
	 */
	bool bHealthOwedCountsAsMissing = false;

	/** See `NoteHealthDebtBeingPaid`. */
	float HealthDebtPaidByThisWrite = 0.0f;

	/** When and how much of the class resource was spent, pruned past 5 seconds. Hot Deploy (window 2). */
	TArray<TPair<float, float>> RecentFervourSpent;

	/**
	 * Rapid Deployment's free empowerment: when the next may be free, and the gadget the last free one went to, so its
	 * Overcharge and its Overclock are both free. Window 2 (2026-11-28).
	 */
	float NextFreeEmpowerAtSeconds = -1.0f;
	TWeakObjectPtr<const AActor> FreeEmpowerGadget;


	/** The class resource spent in the last 5 seconds. */
	float FervourSpentRecently() const;

	/** Sets each `bSomeRowAsks...` flag above from `StatInputs`. */
	void NoteWhatTheRowsAsk();

	/** See `LastShieldRechargeRate`. */
	float LastShieldRate = 0.0f;

	/**
	 * How deep inside `ActOnEvent` this character currently is, which is never
	 * more than one.
	 *
	 * AN ACTION CAN CAUSE THE EVENT THAT FIRES IT. A pool write raises an
	 * attribute change, an attribute change can stamp a clock, and a clock stamp
	 * fires actions -- so two rows could feed each other. Today the chain happens
	 * to stop because `UCataclysmFervour::Move` refuses to write a change of
	 * nothing, and a rule that holds only because of an early return in another
	 * class is a rule nothing states. This states it.
	 *
	 * ONE EVENT IS KEPT RATHER THAN DROPPED AT DEPTH ONE: `afflicted_death`,
	 * for the blast of an enemy that a blast killed. It is not acted on at
	 * depth two. It waits in `QueuedAfflictedDeaths` and is acted on after the
	 * outer call has returned, at depth one again. Ruled 2026-10-07.
	 *
	 * KEPT FOR THE BLAST AND FOR NOTHING ELSE. Ruled 2026-10-08: the stun of
	 * `StunNearTheDyingAction` hangs on the same event and is NOT kept, so an
	 * afflicted enemy that dies to a row's own action stuns nobody.
	 *
	 * AND `enemy_moved` WAITS UNTIL THE DEPTH IS NOUGHT, SO NO ROW ON IT IS PASSED OVER (2026-12-21): a row of this
	 * character's that pulls or pushes moved the enemy, and "each enemy you move" says nothing of what moved it. Its
	 * enemies wait in `QueuedEnemiesMoved`.
	 */
	int32 PoolActionDepth = 0;

	/**
	 * Deaths heard while this character was already acting on an event, each
	 * with what its blast needs, read at the death. Defined in the .cpp.
	 */
	TArray<TSharedPtr<struct FCataclysmQueuedAfflictedDeath>> QueuedAfflictedDeaths;

	/**
	 * Keep an `afflicted_death` heard at depth one, if a worn row blasts on it.
	 * Everything is read now: where the body is, the wearer's ailments on it,
	 * and which rows are allowed to fire.
	 */
	void QueueAfflictedDeath(FName Event, const FGameplayTagContainer* EventTags,
							 float EventAmount, const AActor* EventTarget);

	/**
	 * Act on each queued death in the order heard, one at a time at depth one.
	 * A death one of them causes joins the end. It ends because each enemy dies
	 * once. Dropped whole if this character has no avatar by then.
	 */
	void DrainQueuedAfflictedDeaths();

	/** The enemies `NoteEnemyMoved` has counted and `enemy_moved` has not been raised for yet, in the order moved. */
	TArray<TWeakObjectPtr<const AActor>> QueuedEnemiesMoved;

	/** While `DrainQueuedEnemiesMoved` works, so that only the outermost call does. */
	bool bDrainingQueuedEnemiesMoved = false;

	/**
	 * Raise `enemy_moved` for each enemy waiting, in the order moved, unless this character is acting on an event: that
	 * one's end calls this again. An enemy that a row answering it moves joins the end of the queue. It ends because no
	 * enemy pays twice in a second (`NoteEnemyMoved`). Dropped whole if this character has no avatar.
	 */
	void DrainQueuedEnemiesMoved();

	/**
	 * Smite or heal every enemy within `NearbyActionRadiusCm` of the avatar.
	 * Issue #1833 group D part 3. See `ECataclysmNearbyAction`. `EventAmount` is
	 * what the event carried, which only a smite sized by a hit reads (V2b,
	 * 2026-11-25); that one reaches its own `EventValue` in metres.
	 */
	void ActOnNearby(const FCataclysmPoolAction& Action, float EventAmount);

	/**
	 * Shows a blow `ActOnNearby` deals, as a strike of the skill the row names, as far as it reaches: a skill enchantment's added
	 * strike. Nothing for a row that names no skill slot, which is a passive's or an item's and adds a strike to no one skill.
	 */
	void DrawAnAddedStrikeOf(const FCataclysmPoolAction& Action, const FVector& At, const FVector& Toward, float RadiusCm, bool bAlongALine);

	/** The skill of this character's whose slot and tags the row names, or null for a row that names no slot. */
	const class UCataclysmSkillTemplate* SkillARowNames(const FCataclysmPoolAction& Action);

	/**
	 * Count one event for an action with an "every Nth" count in a window, and
	 * answer whether it is the Nth inside that window; if it is, the count starts
	 * again. True at once for an action with no count. Issue #1833 group E part 3.
	 */
	bool CountedToNth(const FCataclysmPoolAction& Action);

	/** Put back the count `CountedToNth` has just emptied, one short of the Nth, for an action that then did nothing. */
	void KeepTheCountFull(const FCataclysmPoolAction& Action);

	/** The times of the events each windowed count holds, by trigger key. */
	TMap<FName, TArray<float>> EventCountTimes;

	/**
	 * Apply a status action's status to `Other`, the other character of its
	 * event, by `Applier`. Issue #1833 group E part 1. `EventAmount` is what
	 * reached `Other`'s health, which the owner's ailment rule reads: more than
	 * nought dealt (the ruling of 2026-11-26; a tenth of maximum health, #917,
	 * until then), and for a bleed health reached. `DealtForAilment` is what
	 * the event dealt, its shield's part counted (`DealtForAnAilment`, which the
	 * caller asks, since this function is static).
	 *
	 * @return whether the status was applied
	 */
	static bool ApplyStatusOf(const FCataclysmPoolAction& Action, AActor* Applier,
							  AActor* Other, float EventAmount, float DealtForAilment);

	/** Move one pool, by the rules the project owner's delegate ruled on 2026-09-14. */
	void ApplyPoolAction(const FCataclysmPoolAction& Action,
						 const FGameplayTagContainer* EventTags, float EventAmount);

	/**
	 * `Amount` for each step of this row's scale, by the pipeline's own `ScaledValue`, so a scaled action means what a
	 * scaled stat means, step and cap included. `Amount` itself for a row with no scale. Asked for what a pool action
	 * moves, and since the owner's Ravager tree edit (2026-12-21) for the chance of a row that repeats the skill just used.
	 *
	 * THE READY SKILLS ARE COUNTED HERE AND NOWHERE ELSE: see `CountSkillsReady`. ENEMIES IN REACH ARE COUNTED WITHIN THE
	 * ROW'S `EventValue` IN METRES, because an action carries no `ReachMetres`: In Among Them's "each enemy within 4
	 * metres of you". The generator requires that radius on a repeat row with the scale `enemies_in_reach`, and refuses
	 * the scale on every other action.
	 */
	float ScaledByItsRow(const FCataclysmPoolAction& Action, float Amount) const;

	/** Whether this row's tags and condition allow it to fire on this event. */
	bool PoolActionAllowed(const FCataclysmPoolAction& Action,
						   const FGameplayTagContainer* EventTags,
						   const AActor* EventTarget = nullptr) const;

	/**
	 * The two attributes a pool name means: what is held, and the most that can
	 * be held. False for a name this build has none for, which is the one place
	 * that can be reported rather than granting nothing in silence.
	 */
	static bool PoolAttributesFor(FName Pool, FGameplayAttribute& Held,
								  FGameplayAttribute& Maximum);

	/**
	 * What the dungeon floor being stood on adds to the stat line. Issue #41.
	 *
	 * A THIRD LIST, NEITHER OF THE TWO ABOVE. Unlike `StatModifiers` it is not a
	 * skill's buff and is never revoked piecemeal; unlike `StatInputs` it is not
	 * the finished line but one of the sources that line is built from, beside
	 * gear and the passive tree. `SetDungeonStatModifiers` says why it is kept
	 * here rather than on the dungeon.
	 *
	 * NOT REPLICATED, for the reason `StatInputs` is not: the numbers it changes
	 * are replicated attributes already.
	 */
	TMap<FName, TArray<FCataclysmStatModifier>> DungeonStatModifiers;

	/**
	 * The empire upgrade tree's lines, inside a dungeon. Issue #2741 slice 5a; see `SetEmpireTreeStatModifiers`. Not
	 * replicated, as `DungeonStatModifiers` is not.
	 */
	TMap<FName, TArray<FCataclysmStatModifier>> EmpireTreeStatModifiers;

	/** See `NoteHexThatSplashesBurnTicks`. Its tag is none until one is recorded. */
	FSplashingHex BurnTickHex;

	/** One line a running self buff lays on a stat by name. The War weapon skills' W6 (issue #2972). */
	struct FSkillBuffStatLine
	{
		FName Stat;
		FCataclysmStatModifier Modifier;
	};

	/**
	 * The lines running self buffs lay on attributes, by the handle `AddSkillBuffStatLine` returned. W6, issue #2972; see
	 * `AddSkillBuffStatLine`. Not replicated, as `DungeonStatModifiers` is not.
	 */
	TMap<int32, FSkillBuffStatLine> SkillBuffStatLines;

	/** The next handle `AddSkillBuffStatLine` gives. Never nought, which means none. */
	int32 NextSkillBuffStatLineHandle = 1;

	/**
	 * The damage type whose per-type resistance a worn row is holding at nought, or none. Ruled 2026-10-12. Written
	 * by `HoldARandomResistanceAtNought`, read through `ResistanceHeldAtNought`.
	 *
	 * NOT A STAT MODIFIER AND NOT IN ANY OF THE FOUR LISTS ABOVE, so the gear refresh never writes or erases it.
	 * NOT REPLICATED, as those lists are not.
	 */
	FName ResistanceHeldAtNoughtType;

	/** Lets go of `ResistanceHeldAtNoughtType` when no action in `PoolActions` names the status that holds it. */
	void ReleaseHeldResistanceUnlessARowHoldsIt();

	/**
	 * The buff `HoldARandomBuff` drew, by its name in `RandomBuffTable`, and the world time it ends at. None and -1
	 * when no buff is held. Ruled 2026-10-12. NOT REPLICATED, as the lists above are not: the figures the buff
	 * changes are replicated attributes already.
	 */
	FName HeldRandomBuffName;
	float HeldRandomBuffUntilSeconds = -1.0f;

	/**
	 * Ends the held buff and writes the stat line without it. Nothing for a character holding none.
	 * `ClearWhatDeathEnds` calls it.
	 */
	void EndHeldRandomBuff();

	/** `EndHeldRandomBuff` once the held buff's seconds have passed. Run each time `StepTimedGrants` returns. */
	void EndHeldRandomBuffIfItsTimeHasPassed();

	/**
	 * Runs the gear refresh of the character wearing this component, when it wears equipment at all, so that a
	 * source of stat lines kept on this component and changed just now reaches the stat line.
	 */
	void RefreshWornStatLine();

	/**
	 * Leech promised and not yet paid, one entry per hit. Issue #895.
	 *
	 * NOT REPLICATED. What a remote client needs is the health, mana and
	 * energy shield the payout produces, and all three of those are
	 * replicated attributes already. The schedule behind them is server
	 * bookkeeping.
	 */
	TArray<FCataclysmLeechPayment> LeechPayments;

	/** Heals held back and not yet paid. See `GetDelayedHeals`. Not replicated, as the leech list is not. */
	TArray<FCataclysmDelayedHeal> DelayedHeals;

	/**
	 * When the unbroken leeching began, in world seconds, or -1 while no
	 * payment is owed into a pool the character has. Ruled 2026-10-07. Written
	 * only by `NoteLeechPaymentsChanged`. Not replicated, as the list is not.
	 */
	float LeechingSinceSeconds = -1.0f;

	/**
	 * How many of this character's skills tagged `Type.Channel` are running.
	 * Ruled 2026-10-08. Written only by `NoteChannelBegan` and
	 * `NoteChannelEnded`. Not replicated, as the leech clock above is not: the
	 * conditions that read it are judged where damage and pools are, on the
	 * server.
	 */
	int32 ChannelsRunning = 0;

	/**
	 * When the current channelling began, in world seconds, or -1 while the
	 * count above is nought. Ruled 2026-10-08. Stamped when the count goes from
	 * nought to one and cleared when it returns to nought.
	 */
	float ChannellingSinceSeconds = -1.0f;

	/**
	 * How many uses are slowing this character now. The owner's ruling of 2026-12-06. Written only by
	 * `NoteSlowedUseBegan`, `NoteSlowedUseEnded` and `EndTheSkillUseSlow`. Not replicated, as the channel count is not.
	 */
	int32 SlowedUsesRunning = 0;

	/** Moved on by `EndTheSkillUseSlow`, so a use it released does not take from the count a second time. */
	int32 SkillUseSlowEpochNow = 0;

	/**
	 * The skills whose swing keeps the others waiting, each with the world time its swing ends. `NoteSkillUseBegan`. More than
	 * one only when a gadget was placed inside another skill's swing (`MayBeginBesideAnother`). One whose time has passed
	 * keeps nobody waiting and is dropped at the next note.
	 */
	TMap<FGameplayAbilitySpecHandle, float> SwingsInUse;

	/** The running abilities whose whole run keeps the others waiting. `NoteSkillUseBegan` and `NoteSkillUseEnded`. */
	TSet<FGameplayAbilitySpecHandle> WholeRunsInUse;

	/**
	 * The latest press made while another skill was in use, tried on the first frame nothing blocks it and paid only
	 * then. The owner, 2026-12-12: "Save the latest press (Recommended)". Earlier presses are forgotten. A key that is only
	 * held is kept too, so that it goes on repeating, but never in place of another press (`KeepThePress`).
	 */
	FGameplayAbilitySpecHandle SavedPress;

	/** Keeps this press until nothing makes it wait, in place of any other when its key has just gone down, and of none when it is held. */
	void KeepThePress(FGameplayAbilitySpecHandle Handle, const FString& Name);

	/** A press of a slot that places a trap or a gadget, made in the air of a leap: the slot's tag, and where it was aimed if anywhere. */
	struct FSavedPlacing
	{
		FGameplayTag Slot;
		TOptional<FVector> AimAt;
	};
	TOptional<FSavedPlacing> SavedPlacing;

	/** In the air of a leap: keeps this press for the landing, in place of any other, and says so. */
	bool KeptForTheLanding(const FGameplayTag& SlotTag, const FVector* AimAt);

	/** Carries out what `KeptForTheLanding` kept, once the leap has landed. */
	void PlaceWhatWasKeptForTheLanding();

	/**
	 * The Berserker's state, and whether Berserking is armed. The Berserker's states, 2026-11-25. Not replicated and
	 * not saved, as the channelling count above is not: the conditions that read them are judged on the server, and a
	 * state lasts no longer than a fight.
	 */
	ECataclysmBerserkerState HeldBerserkerState = ECataclysmBerserkerState::None;
	bool bBerserkingArmed = false;

	/** Health regenerated since Blood Tithe last took Fervour, short of a whole step. Not saved, not replicated. */
	float RegeneratedTowardsFervourLoss = 0.0f;

	/** Fervour spent or drained since Crimson Tide last healed, short of a whole step. Not saved, not replicated. */
	float FervourSpentOrDrainedTowardsHeal = 0.0f;

	/** The last blow taken, before mitigation, and the world time it was taken at, or -1. See
	 *  `NoteBlowTakenForRetaliation`. Not saved, not replicated. */
	float LastBlowTakenForRetaliation = 0.0f;
	float LastBlowTakenAtSeconds = -1.0f;

	/** Whether this character has the pool: a maximum above nought. */
	bool HasLeechPool(ECataclysmLeechPool LeechPool) const;

	/**
	 * Start or clear `LeechingSinceSeconds` after the list of payments changed.
	 * Called by every writer of the list: a payment added, the list replaced
	 * after a payout step, and the list emptied on a respawn.
	 */
	void NoteLeechPaymentsChanged();

	/**
	 * The four potion slots' charges, full at the start. Issue #806. NOT
	 * REPLICATED, for the reason the leech schedule gives: this is server
	 * bookkeeping, and the health a drink restores is replicated already.
	 */
	float PotionCharges[UCataclysmPotions::SlotCount] = {
		UCataclysmPotions::MaxCharges, UCataclysmPotions::MaxCharges,
		UCataclysmPotions::MaxCharges, UCataclysmPotions::MaxCharges};

	/** The potion heal being paid out. Empty when none is running. */
	FCataclysmPotionHeal PotionHeal;

	/** Potions drunk since entering this dungeon. */
	int32 PotionsDrunk = 0;

	/**
	 * The sum of increases behind the current attack damage. Issue #895.
	 *
	 * NOT REPLICATED, for the reason the leech list is not: what a remote
	 * client needs is the damage numbers the arithmetic produces, and a hit
	 * is resolved on the authority.
	 */
	float AttackDamageIncreases = 0.0f;
	TArray<int32> StatModifierHandles;

	/** Never reused, so a stale handle cannot remove somebody else's modifier. */
	int32 NextStatModifierHandle = 1;

	/**
	 * How many times this has been displaced since the window last reset, and
	 * when the last one happened in world seconds.
	 *
	 * A NEGATIVE TIME MEANS NEVER DISPLACED, told apart from "displaced at world
	 * time zero" deliberately: without it, the first shove in a fresh world would
	 * be counted as a second one and moved half as far as it should.
	 */
	int32 DisplacementCount = 0;
	float LastDisplacedAtSeconds = -1.0f;

	/**
	 * When this character last paid a health cost, in world seconds. Issue #962.
	 *
	 * A NEGATIVE TIME MEANS NEVER, told apart from "paid at world time zero" for
	 * the same reason the displacement timestamp above is: without it, a fresh
	 * character would start every match already inside the window.
	 *
	 * NOT REPLICATED AND NOT SAVED. It is worth at most a couple of seconds and
	 * is rebuilt by the next cast, so carrying it across a save or a respawn
	 * would only let a character keep a window it did not earn.
	 */
	float LastHealthCostAtSeconds = -1.0f;

	/**
	 * When this character last used a skill carrying `Keyword.Charge`, in world
	 * seconds. Issue #1826.
	 *
	 * NEGATIVE MEANS NEVER, told apart from world time zero for the reason the
	 * timestamps above it are. Not replicated and not saved: it is worth a few
	 * seconds and the next use rebuilds it.
	 */
	float LastChargeSkillAtSeconds = -1.0f;

	/**
	 * When this character last used its basic attack, in world seconds.
	 * Issue #1826. Negative means never, as above.
	 */
	float LastBasicAttackAtSeconds = -1.0f;

	/**
	 * When this character last blocked a blow, in world seconds. Issue #1826.
	 * Negative means never, as above.
	 */
	float LastBlockAtSeconds = -1.0f;

	/** One block: when it was, in world seconds, and what it took off the attack. */
	struct FAmountBlocked
	{
		double AtSeconds = 0.0;
		float Amount = 0.0f;
	};

	/**
	 * The blocks `DamageBlockedWithin` can still answer with, the oldest and LARGEST FIRST: a new one takes away every one
	 * before it that is not larger, which it outlasts and outdoes. So the first young enough is the largest young enough.
	 */
	TArray<FAmountBlocked> AmountsBlocked;

	/** Add a block of `Amount`, now. Nought is not kept. */
	void KeepTheAmountBlocked(float Amount);

	/** The most blocks kept. A new one beyond them takes the place of the smallest kept, so the largest always stays. */
	static constexpr int32 MostAmountsBlockedKept = 32;

	/**
	 * When this character last used a skill carrying `Type.Summon`, in world
	 * seconds. Issue #1815. Negative means never, as above.
	 */
	float LastSummonAtSeconds = -1.0f;

	/**
	 * When this character last landed a blow on a Boss enemy, in world seconds.
	 * Negative means never, as above.
	 */
	float LastStruckABossAtSeconds = -1.0f;

	/** When this character last killed an enemy, in world seconds. Negative means never. The Death trees, 2026-11-24. */
	float LastOwnKillAtSeconds = -1.0f;

	/** When this character last spent Fervour, in world seconds. Negative means never. See `NoteFervourSpent`. */
	float LastFervourSpentAtSeconds = -1.0f;

	/** Each returned share of a spend still to come: when it is due, in world seconds, and how much. Cinders Kept. */
	TArray<TPair<float, float>> FervourToReturn;

	/**
	 * Fervour decayed since `FervourDecayedEvent` was last raised, below `FervourDecayedPerEvent`. Issue #2951. It is
	 * not cleared by a kill: "every 5 Fervour you lose to decay" counts the losses, and what one pause leaves over is
	 * counted with the next.
	 */
	float FervourDecayedTowardAnEvent = 0.0f;

	/** What Frenzy's drain has taken toward the next `frenzy_drained`. The War trees' engine slice E2. */
	float FrenzyDrainedTowardAnEvent = 0.0f;

	/**
	 * The thresholds reached at the last `FervourThresholdStep`, as `FCataclysmStatConditions::FervourThresholdsReached`
	 * gives them, so the step can tell which were reached since. Negative until the first step, which records and
	 * raises nothing, so a character loaded with a full bar does not count as rising to it. Issue #2951.
	 */
	int32 FervourThresholdsReachedAtLastStep = -1;

	/** When each threshold last raised `FervourThresholdReachedEvent`, in world seconds; negative means never. */
	TArray<float> FervourThresholdRaisedAtSeconds;

	/**
	 * When each threshold's next Tolling Count spirit is due, in world seconds; negative while the threshold is not
	 * reached. `SendFervourThresholdSpirits`. The Soul Collector tree's slice 4 (2026-12-20).
	 */
	TArray<float> FervourThresholdSpiritDueAtSeconds;

	/**
	 * Until when, in world seconds, the decay after the last kill is held off. Negative means never held, which is a
	 * character that has never killed. See `NoteOwnKill`.
	 */
	float KillDecayHeldUntilSeconds = -1.0f;

	/** How many kill payments are open. See `BeginKillPayment`. */
	int32 KillPaymentsOpen = 0;

	/** Who is in this character's Siphon. See `SiphonMembers`. The Death trees' slice C2, 2026-11-25. */
	TMap<TWeakObjectPtr<AActor>, FSiphonMember> SiphonMemberRecord;

	/** The cut a Siphon puts on what this character deals, and until when. See `NoteSiphonDamageCut`. */
	float SiphonDamageCutPercent = 0.0f;
	float SiphonDamageCutUntilSeconds = -1.0f;

	/**
	 * The combat clock, in world seconds. Issue #1815. Negative means none since
	 * spawn or revival. `CombatStartedAtSeconds` is the first event of the
	 * current combat, restarted when an event comes more than
	 * `CombatLapseSeconds` after the one before.
	 */
	float LastCombatEventAtSeconds = -1.0f;
	float CombatStartedAtSeconds = -1.0f;

	/** When the character was last revived, in world seconds, or -1. */
	float RevivedAtSeconds = -1.0f;

	/**
	 * The maximum mana Water to Blood turned into maximum health at the last
	 * stat refresh, or 0. Issue #1815. Added back by `RefreshLiveMaximumHealth`,
	 * which would otherwise write the stat line's answer over it.
	 */
	float ConvertedManaToHealth = 0.0f;

	/** Both combat notes pass through here. */
	void NoteCombatEvent();

	/**
	 * Who has got a blow through to this character, with when their most
	 * recent one did, in world seconds; and who has got a critical strike
	 * through. The time was added for Set Upon, issue #1515.
	 */
	TMap<TWeakObjectPtr<const UAbilitySystemComponent>, float> StruckBy;
	TSet<TWeakObjectPtr<const UAbilitySystemComponent>> CriticallyStruckBy;

	/**
	 * When each striker's FIRST HIT got through to this character, in world
	 * seconds. Ruled 2026-10-12. Written once a striker by `NoteStruckBy`, never
	 * overwritten, and cleared with `StruckBy`. See `SecondsSinceFirstStruckBy`.
	 */
	TMap<TWeakObjectPtr<const UAbilitySystemComponent>, float> FirstStruckBy;

	/** See `FPricingABlow`. */
	bool bBlowInHandIsNoHit = false;

	/** A triggering of a skill trap: the trap, and which of its triggerings, counted from one. */
	struct FTrapTriggering
	{
		TWeakObjectPtr<const AActor> Trap;
		int32 Triggering = 0;
	};

	/**
	 * The first triggering of a skill trap of each player's this character set off, by that player's ability system.
	 * The Saboteur's device conditions, 2026-11-25. See `NoteTriggeredATrapOf`.
	 */
	TMap<TWeakObjectPtr<const UAbilitySystemComponent>, FTrapTriggering> FirstTrapTriggeredOf;

	/**
	 * The trap whose blow `TrapDamageNamingTrap` is pricing, and which of its triggerings the blow is of, while it prices
	 * it; none and nought at every other time. Read by `WithTargetState` for `TargetNotYetTriggeredYourTrap`. The
	 * Saboteur's device conditions, 2026-11-25.
	 */
	mutable TWeakObjectPtr<const AActor> TrapWhoseBlowIsPriced;
	mutable int32 TrapTriggeringWhoseBlowIsPriced = 0;

	/** When one of this character's gadgets last took a landed blow, in world seconds, or -1. See `NoteGadgetStruck`. */
	float LastGadgetStruckAtSeconds = -1.0f;

	/** The Deathmark this character carries: its percent, and when it ends in world seconds (-1 with none). */
	float DeathmarkedPercent = 0.0f;
	float DeathmarkedUntilSeconds = -1.0f;

	/** Blood Price's damage held, and when it lapses in world seconds (-1 with none). See `HoldBloodPrice`. */
	float BloodPriceDamage = 0.0f;
	float BloodPriceUntilSeconds = -1.0f;

	/**
	 * When each striker's first blow of its current combat got through to this
	 * character, in world seconds. Ruled 2026-10-12. Written by `NoteStruckBy`
	 * when no time stands for that striker, and cleared with `StruckBy`. See
	 * `SecondsSinceEngagedBy` for when a time stands.
	 */
	TMap<TWeakObjectPtr<const UAbilitySystemComponent>, float> EngagedBy;

	/**
	 * Whether the engagement time `At` still stands for `Striker` at `Now`:
	 * `Striker` is in combat at `Now`, by the comparison `NoteCombatEvent`
	 * makes, and `At` is not before that combat began. False for a striker that
	 * is not this project's ability system, which has no combat clock.
	 */
	static bool EngagementStands(float At, const UAbilitySystemComponent* Striker, float Now);

	/** Rendering Blows: landed melee hits per striker, and the removal running. */
	TMap<TWeakObjectPtr<const UAbilitySystemComponent>, int32> LandedMeleeHitsFrom;
	float ArmourRemovedPercent = 0.0f;
	float ArmourRemovedUntil = -1.0f;

	/** One enemy's armour this character has, and when it goes back, in world seconds. See `TakeArmourFrom`. */
	struct FArmourTaken
	{
		float Amount = 0.0f;
		float UntilSeconds = -1.0f;
	};
	TMap<FObjectKey, FArmourTaken> ArmourTakenFrom;

	/** When this character last used the skill in its Support slot, in world seconds; negative means never. */
	float LastSupportSkillAtSeconds = -1.0f;

	/** When this character last used the skill in its Movement slot, in world seconds; negative means never. */
	float LastMovementSkillAtSeconds = -1.0f;

	/** When this character's movement skill last ended, in world seconds; negative means never. See `NoteMovementSkillEnded`. */
	float LastMovementSkillEndedAtSeconds = -1.0f;

	/** When one of this character's followers was last killed, in world seconds; -1 for never. The Death trees' slice C6d2. */
	float LastMinionDiedAtSeconds = -1.0f;

	/** Each follower killed in the last minute: when, in world seconds, and how far from this character it fell. */
	struct FMinionDeathRecord
	{
		float AtSeconds = 0.0f;
		float Metres = -1.0f;
	};
	TArray<FMinionDeathRecord> RecentMinionDeaths;

	/** The longest a minion's death is kept for `MinionDeathInReachWithinSeconds`; the generator bounds the seconds at 60. */
	static constexpr float MinionDeathKeptSeconds = 60.0f;

	/** When this character last used a skill carrying `Type.Spell`, in world seconds; negative means never. */
	float LastSpellAtSeconds = -1.0f;

	/** When this character last was hit by a melee attack, in world seconds; negative means never. */
	float LastMeleeHitTakenAtSeconds = -1.0f;

	/** When this character last stunned, knocked down or displaced a character, in world seconds; negative means never. */
	float LastCrowdControlAtSeconds = -1.0f;

	/** When this character last moved an enemy, in world seconds; negative means never. See `NoteEnemyMoved`. */
	float LastEnemyMovedAtSeconds = -1.0f;

	/** When the wait before the Singularity's Fervour decays last started, in world seconds; negative means never. */
	float LastMoveDecayRestartAtSeconds = -1.0f;

	/** Each enemy moved in the last second, and when a move of it pays again, in world seconds. See `NoteEnemyMoved`. */
	TMap<TWeakObjectPtr<const AActor>, float> EnemyMovePaysAgainAtSeconds;

	/**
	 * When this character last evaded a blow, in world seconds. Issue #1815.
	 * Negative means never, as above.
	 */
	float LastEvadeAtSeconds = -1.0f;

	/** When a gadget's evade was last counted as this character's, in world seconds, or -1. See `NoteEvadedByAGadget`. */
	double LastGadgetEvadeCountedAtSeconds = -1.0;

	/**
	 * When this character was last hit, in world seconds: a blow evaded or landed, never a damage-over-time tick or an
	 * aura's pulse (since 2026-12-21, the owner's "yes, ignore dot"). Issue #1815. Negative means never, as above.
	 */
	float LastHitTakenAtSeconds = -1.0f;

	/** When the last landed hit that was not a tick was taken, and the gap before it, or -1. Counter Stance (E2). */
	float LastNonTickHitTakenAtSeconds = -1.0f;
	float SecondsBetweenLastTwoHitsTaken = -1.0f;

	/** When a blow that landed last reached this character, or -1. See `SecondsSinceLandedHitTaken`. */
	float LastLandedHitTakenAtSeconds = -1.0f;

	/** See `LastToLandAHit`. Weak, so it keeps nobody. */
	TWeakObjectPtr<AActor> LastToLandAHitOnThis;

	/**
	 * When this character's class resource last became full, in world
	 * seconds. Issue #1815. Negative means never, as above.
	 */
	float LastClassResourceFullAtSeconds = -1.0f;

	/**
	 * When this character's class resource last reached zero, in world
	 * seconds. Issue #1815. Negative means never, as above.
	 */
	float LastClassResourceEmptyAtSeconds = -1.0f;

	/**
	 * When this character last moved, in world seconds. Issue #41, slice 2.
	 *
	 * NEGATIVE MEANS IT HAS NOT BEEN SAMPLED YET, told apart from "moved at world
	 * time zero" for the reason the three timestamps above it are. The first
	 * sample stamps it whether the character moved or not, so a character that
	 * never moves still reads a real number of seconds.
	 *
	 * STAMPED BY AN INSTANT RELOCATION TOO, which adds no distance.
	 *
	 * NOT REPLICATED AND NOT SAVED. It is worth a few seconds and the next sample
	 * rebuilds it.
	 */
	float LastMovedAtSeconds = -1.0f;

	/**
	 * When this character last attacked, in world seconds. Issue #41, slice 2.
	 *
	 * ITS OWN ATTACK, not a blow it took. Negative means it has not attacked since it spawned.
	 */
	float LastOwnAttackAtSeconds = -1.0f;

	/**
	 * How far this character has moved on foot since its own last melee attack, in
	 * metres. Issue #41, slice 2, and Headlong (2026-12-22).
	 *
	 * ZERO RATHER THAN NEGATIVE, because it is a distance a sampler adds to
	 * rather than a measurement that can be unknown, and zero is the true reading
	 * for a character that has not moved. An instant relocation adds nothing.
	 */
	float MetresMovedSinceMeleeAttackSoFar = 0.0f;

	/** Up to where this character's steps have been counted, `CountStepsTo`. Unset until the sampler first looks. */
	TOptional<FVector> StepsCountedTo;

	/**
	 * How far this character has walked in total, in metres. Issue #41, slice 2.
	 *
	 * ZERO RATHER THAN NEGATIVE, like the tally above it and for the same reason:
	 * it is a distance added to rather than a measurement that can be unknown.
	 */
	float MetresWalkedTotalSoFar = 0.0f;

	/**
	 * Whether the last sample saw this character in a different place.
	 * Issue #41, slice 2.
	 *
	 * FALSE UNTIL A SAMPLE SAYS OTHERWISE, which is what "not moving" means for a
	 * character that has just spawned.
	 */
	bool bMovedInLastSample = false;

	/**
	 * Where the last movement sample saw this character. Issue #41, slice 2.
	 *
	 * MEANINGLESS UNTIL THE FLAG BELOW IS TRUE, which is why there are two fields
	 * rather than a position with a sentinel: every position in the world is a
	 * position a character could really be at, including the origin.
	 *
	 * NOT REPLICATED AND NOT SAVED, like the clocks above it: the next sample
	 * rebuilds it a quarter of a second later.
	 */
	FVector LastSampledLocation = FVector::ZeroVector;

	/** Whether a movement sample has looked at this character yet. Issue #41. */
	bool bHasSampledLocation = false;

	/**
	 * Where `NoteTravelSampleAt` last saw this character, never moved by a relocation, and when. Issue #3039.
	 * Meaningless until the flag is true. Not replicated and not saved: the next sample rebuilds it.
	 */
	FVector LastTravelSampleLocation = FVector::ZeroVector;
	double LastTravelSampleAtSeconds = 0.0;
	bool bHasTravelSampleLocation = false;

	/** The steps `NoteTravelSampleAt` recorded, oldest first, none older than `LongestTravelWindowSeconds`. #3039. */
	TArray<FCataclysmTravelStep> TravelSteps;

	/**
	 * When the health this character owes falls due, in world seconds.
	 * Issue #991.
	 *
	 * NEGATIVE MEANS NOTHING IS OWED, told apart from world time zero for the
	 * reason the three timestamps above it are.
	 *
	 * A TIMESTAMP AND NOT A QUANTITY, which is why it is here and the amount
	 * owed is a gameplay attribute. Nobody reads this; a player reads how much
	 * they owe.
	 *
	 * ONE DUE TIME FOR THE WHOLE DEBT, not one per cast. The design says so:
	 * the Rolling Debt node "extends the delay on what is owed", singular.
	 */
	float HealthDebtDueAtSeconds = -1.0f;

	/** Since when what is owed exceeds health, or below nought while it does not. See `NoteHealthDebtExceedsHealth`. */
	float HealthDebtExceedsSinceSeconds = -1.0f;

	/**
	 * World time at which the current turn of damage-into-Bleeding ends, and the
	 * earliest world time another may begin. Issue #985.
	 *
	 * NEGATIVE MEANS NEVER, for both. A character that has never dropped below
	 * half health with The Breaking Point has no window and no cooldown, and a
	 * comparison against a negative time answers correctly without a separate
	 * "has this ever happened" flag.
	 *
	 * TWO NUMBERS AND NOT ONE, because the cooldown outlasts the window. See
	 * `IsConvertingDamageToBleeding` and `MayStartDamageConversion` above.
	 */
	float DamageToBleedingUntilSeconds = -1.0f;
	float DamageToBleedingNextAllowedSeconds = -1.0f;

	/**
	 * The earliest world time this character may release another nova.
	 * Issue #1050.
	 *
	 * NEGATIVE MEANS NEVER, the same convention as every timestamp above.
	 * A character that has never released one has nothing to wait for, so
	 * its first nova comes as soon as it is hurt enough rather than three
	 * seconds later.
	 *
	 * ONE NUMBER AND NOT TWO, unlike the conversion above. A nova is an
	 * instant rather than a window, so there is no stretch during which it
	 * is still happening; the only question is when the next may come.
	 */
	float NovaNextAllowedSeconds = -1.0f;

	/** When Rekindled may next keep a minion whose time ran out (the rework of 2026-11-24). -1 is never yet. */
	float MinionLifetimeRenewalNextAllowedSeconds = -1.0f;

	/** Nothing Stops It: the key whose Ultimate a stopped hit still has to use, and whether it is asked or used for one now. */
	ECataclysmAbilitySlot UltimateOwedOnKey = ECataclysmAbilitySlot::None;
	mutable bool bAskedForALethalHit = false;
	bool bUsedForALethalHit = false;

	/** `IsReadyToUse`, or that with the three differences `UltimateReadyForALethalHit` names. */
	bool IsReadyFor(ECataclysmAbilitySlot Slot, bool bForALethalHit) const;

	/** When Follow Through may next repeat an attack. -1 is never yet. */
	float FollowThroughNextAllowedSeconds = -1.0f;

	/** The skill a Follow Through repeat waits to make, and until when. */
	FGameplayAbilitySpecHandle PendingFollowThroughHandle;

	/** The last number `BeginAUse` handed out. */
	int32 LastUseNumber = 0;

	/**
	 * Each recent use's one enemy, by use number, for `MayStrikeInThisUse`. Pruned to the last
	 * `UsesWhoseEnemyIsKept` uses, because a use's blows end long before that many more uses have begun; a projectile
	 * still flying from an older use is then answered as a use with no enemy yet.
	 */
	TMap<int32, TWeakObjectPtr<const AActor>> EnemyStruckByUse;
	static constexpr int32 UsesWhoseEnemyIsKept = 64;

	/**
	 * The uses that are casts of a gadget's volley, by use number, each with when it began, for `CastOfAVolley`. The old
	 * ones go as a new one is noted, looked through once a second at most. A minute is longer than any blow that carries a
	 * use number takes to land.
	 */
	struct FKeptCastOfAVolley
	{
		FCataclysmCastOfAVolley Which;
		double BeganAtSeconds = 0.0;
	};
	TMap<int32, FKeptCastOfAVolley> CastsOfVolleys;
	double CastsOfVolleysLookedThroughAtSeconds = 0.0;
	static constexpr double CastsOfVolleysAreKeptSeconds = 60.0;

	/** The use `CriticalByTargetInUse` is a record of, for `NoteBlowOfAUse`. 0 before the first. */
	int32 CriticalRecordUse = 0;

	/** Whether each target's last resolved blow of use `CriticalRecordUse` was a critical strike. */
	TMap<TWeakObjectPtr<const AActor>, bool> CriticalByTargetInUse;

	/** The skill `NoteSkillUsedLast` last recorded. Invalid before the first. */
	FGameplayAbilitySpecHandle LastSkillUsedHandle;

	/** The skill the `skill_use` event in hand is about, and where it was aimed. Set only inside `ActOnSkillUse`. */
	FName SkillInHandName;

	/**
	 * The last melee skill this character used, the basic attack included, or none: Weaving (R12), the War trees' engine
	 * slice E2 (2026-11-27). Written after each melee use raises `different_melee_skill_used` or `same_melee_skill_used`.
	 */
	FName LastMeleeSkillName;
	FVector SkillInHandAim = FVector::ZeroVector;

	/** The repeat a row asked for and nobody has made yet. See `ActOnSkillUse`. */
	FName PendingRepeatName;
	FVector PendingRepeatAimPoint = FVector::ZeroVector;
	float PendingRepeatDamageShare = 0.0f;

	/** What follows the use under way, the next first. See `CastAfterTheUse`. */
	TArray<FFollowsTheUse> WhatFollows;
	/** How many of them share the second half of the use, counted as the first of them starts. Nought with none waiting. */
	int32 FollowersSharingTheUse = 0;
	/** Whether the last of them started, for `FFollowsTheUse::bOnlyAfterTheOneBefore`. */
	bool bLastFollowerStarted = false;
	bool bStartingWhatFollows = false;

	/** The casts rows asked for by spending kept stacks, which nobody has made yet. See `PendingKeptStackCastSkill`. */
	FName PendingKeptStackCastName;
	FVector PendingKeptStackCastAimPoint = FVector::ZeroVector;
	TArray<FPendingKeptStackCast> PendingKeptStackCastRows;

	/** One row's kept stacks: how many, and `DungeonBeingWalked` as the last of them was gained. */
	struct FKeptStack
	{
		int32 Count = 0;
		int32 DungeonId = INDEX_NONE;
	};

	/**
	 * Every row's kept stacks, by `FCataclysmPoolAction::KeptStackKey`. Ruled 2026-10-12. See `GainKeptStack`.
	 * NOT REPLICATED, as `OwnStacks` is not.
	 */
	TMap<FName, FKeptStack> KeptStacks;

	/** Forgets every kept stack whose key no action in `PoolActions` carries. Run by `SetPoolActions`. */
	void ForgetKeptStacksNoWornActionCarries();

	/** Removes every kept stack gained in a dungeon that is not the one walked now. Run by `StepTimedGrants`. */
	void ForgetKeptStacksOfAnotherDungeon();

	/** One parcel of delayed damage. See `HoldDelayedDamage`. */
	struct FDelayedDamageParcel
	{
		/** The whole of the share taken off the blow. */
		float Amount = 0.0f;
		/** How much of it has been drained out of health. */
		float Paid = 0.0f;
		/** The world's seconds when it was taken. A double, as the world's clock is. */
		double TakenAtSeconds = 0.0;
		/** The seconds it is drained over, as the row stated them when it was taken. */
		float Seconds = 0.0f;
		/** `DungeonBeingWalked` as it was taken. */
		int32 DungeonId = INDEX_NONE;
		/** Whether the blow it was taken off was the player's corrupted double's. Issue #2693. */
		bool bTheDoubles = false;
		/** Whether The Maw's Swallowed Pain put it off. */
		bool bSwallowed = false;
	};

	/**
	 * Every parcel of delayed damage this character holds, oldest first. Ruled 2026-10-12. NOT REPLICATED, as
	 * `KeptStacks` is not.
	 */
	TArray<FDelayedDamageParcel> DelayedDamageParcels;

	/** What Long Hold holds back. See `DamageThatWouldBeHeldBack`. NOT REPLICATED, as the parcels are not. */
	struct FHeldBackDamage
	{
		/** What is held and not yet taken or removed. */
		float Amount = 0.0f;
		/** Health taken each second while no enemy is near. Nought until such a stretch has begun. */
		float PerSecond = 0.0f;
		/** The world's seconds at the last step. */
		double SteppedAtSeconds = 0.0;
		/** The seconds and the metres the rows stated at the last hit held back. */
		float Seconds = 0.0f;
		float WithinMetres = 0.0f;
		/** `DungeonBeingWalked` at the last hit held back. */
		int32 DungeonId = INDEX_NONE;
		/** Whether any of it was taken off a hit of the player's corrupted double. Issue #2693. */
		bool bTheDoubles = false;
	};
	FHeldBackDamage HeldBack;

	/** One row's count of combat seconds towards its next kept stack. See `GainKeptStack`. */
	struct FKeptStackClock
	{
		/** Seconds of combat counted and not yet turned into a stack. */
		float Seconds = 0.0f;

		/** The world time of the last step that counted, or -1 after a step out of combat. */
		float LastCountedAtSeconds = -1.0f;

		/** `DungeonBeingWalked` at the last step. */
		int32 DungeonId = INDEX_NONE;
	};

	/** Every row's clock, by `FCataclysmPoolAction::KeptStackKey`. NOT REPLICATED, as `KeptStacks` is not. */
	TMap<FName, FKeptStackClock> KeptStackClocks;

	/**
	 * Counts this step's seconds of combat for every worn action that gains kept stacks, and gains a stack for each
	 * whole period counted. `InCombat` is `SecondsInCombat()`. Run by `StepTimedGrants` on every step.
	 */
	void StepKeptStackClocks(float InCombat);

	/** The row this character's gadgets copy, whether one is held, and `DungeonBeingWalked` as it was used. */
	FCataclysmWeaponSkill SkillGadgetsCopyRow;
	bool bHoldsSkillGadgetsCopy = false;
	int32 SkillGadgetsCopyDungeonId = INDEX_NONE;

	/** The doublings of the Ultimate's cost `UltimateCostDoublingsHeld` reads, and `DungeonBeingWalked` as counted. */
	int32 UltimateCostDoublings = 0;
	int32 UltimateCostDoublingsDungeonId = INDEX_NONE;

	/** The trigger of a different held skill a row asked for. See `PendingHeldTriggerUsedSkill`. */
	FName PendingHeldTriggerUsedName;
	FVector PendingHeldTriggerAimPoint = FVector::ZeroVector;
	bool bPendingHeldTriggerSpell = false;
	bool bPendingHeldTriggerCooldownSkill = false;

	/** Whether the skill of the use in hand has a cooldown. Set only inside `ActOnSkillUse`. */
	bool bSkillInHandHasCooldown = false;

	/** What the rows rolled for the use in hand. See `TakePendingUseNoDamage`. */
	bool bPendingUseNoDamage = false;
	float PendingUseIncreasePercent = 0.0f;
	float PendingUseHitsAllCm = 0.0f;
	float PendingUseSelfHitSharePercent = 0.0f;
	float PendingFollowThroughUntilSeconds = -1.0f;

	/** What the rows recorded for the kill in hand. See `TakePendingOverkillExplosionSharePercent`. */
	float PendingOverkillExplosionSharePercent = 0.0f;

	/** The radius the rows recorded for the kill in hand, in cm. See `TakePendingOverkillExplosionRadiusCm`. */
	float PendingOverkillExplosionRadiusCm = 0.0f;

	/** What The Ferryman's rows recorded for the kill in hand. See `TakePendingSlainBurstSharePercent`. */
	float PendingSlainBurstSharePercent = 0.0f;

	/** Whether a row that recorded that burst lays a Bleed and a Poison with it: Relentless. Taken with the share. */
	bool bPendingSlainBurstLaysBleedAndPoison = false;

	/** Whether the kill whose rows are acting was made by a hit. See `SetActingOnAKillByAHit`. */
	bool bActingOnAKillByAHit = false;

	/** Whether it was made by a tick of a Bleed or a Poison. See `SetActingOnAKillByBleedOrPoison`. */
	bool bActingOnAKillByBleedOrPoison = false;

	/** When this character last stood near each killer's kill, in world seconds. See `NoteNearKillBy`. */
	TMap<TWeakObjectPtr<const UAbilitySystemComponent>, float> NearKillBy;

	/** When each striker's movement skill last struck this character, in world seconds. See `NoteStruckByMovementSkillOf`. */
	TMap<TWeakObjectPtr<const UAbilitySystemComponent>, float> StruckByMovementSkillOf;

	/** Whether the kill whose payment and rows are acting was an execute. See `SetActingOnAKillByAnExecute`. */
	bool bActingOnAKillByAnExecute = false;

	/** Set only while `ExecuteIfLeftBelow` kills this character. See `IsBeingExecuted`. */
	bool bBeingExecuted = false;

	/** When the next-hit critical strike charge runs out, in world seconds; -1 for none. See `HoldsNextHitCritical`. */
	float NextHitCriticalUntilSeconds = -1.0f;

	/** How many critical strikes that charge holds: 1, or 2 after a doubled evasion. See `SpendNextHitCritical`. */
	int32 NextHitCriticalCharges = 0;

	/** Overflow's stacks and when their shared window runs out, in world seconds. See `NoteFervourOverflow`. */
	int32 FervourOverflowStacks = 0;
	float FervourOverflowUntilSeconds = -1.0f;

	/** When each applier's Poison began on this character without a break since, in world seconds. See
	 *  `NotePoisonBeganBy`. */
	TMap<TWeakObjectPtr<const AActor>, float> PoisonedByFrom;

	/** Set only around a `RearHits=1` skill's hit. See `SetStrikingFromBehindByRule`. */
	bool bStrikingFromBehindByRule = false;

	/** Set only around a hit struck from another place. See `SetStrikingFrom`. */
	TOptional<FVector> StrikingFromPlace;

	/** Set only around a hit that strikes an area. See `SetStrikingArea`. */
	TOptional<FCataclysmStruckArea> AreaBeingStruck;

	/** When the last Boss tick was paid for, in world seconds; -1 for never. See `NoteBossTickPaid`. */
	float BossTickPaidAtSeconds = -1.0f;

	/** Landed hits on each Boss, for Death by Inches. See `CountBossHit`. */
	TMap<TWeakObjectPtr<const AActor>, int32> BossHitsCounted;

	/** When each worn enemy modifier runs out, in world seconds, by its place. See `NoteWornEnemyModifier`. */
	TMap<int32, float> WornEnemyModifierUntil;

	/** When each modifier lent as itself runs out, in world seconds, by its row. See `NoteLentModifier`. */
	TMap<FName, float> LentModifierUntil;

	/** What a striking character's row asked of this character for the hit now resolving. See `AskToBeExecuted`. */
	FExecuteAsked ExecuteAsked;

	/** What a striking character's cull asked of this character for the hit now resolving. See `AskToBeCulled`. */
	FExecuteAsked CullAsked;

	/** When Shoulder Through may next push each enemy, in world seconds. */
	TMap<TWeakObjectPtr<const AActor>, float> ShoulderedThroughUntil;

	/** Until when, in world seconds, this character takes no damage. -1 is not. */
	float DamageImmuneUntilSeconds = -1.0f;

	/**
	 * When a lethal blow may next be reprieved, in world seconds, -1 for never reprieved; when the running death
	 * sentence falls due, -1 for none; and the rung a kill must reach to lift it. Ruled 2026-10-18. See
	 * `NoteLethalHitReprieved`. Cleared by `ClearWhatDeathEnds`. NOT REPLICATED: the authority deals every blow.
	 */
	float LethalHitReprieveNextAllowedSeconds = -1.0f;
	float DeathSentenceDueAtSeconds = -1.0f;
	int32 DeathSentenceLiftingRarity = 0;

	/** Whether the blow the running death sentence stands in for was the corrupted double's. Issue #2693. */
	bool bDeathSentenceIsTheDoubles = false;

	/**
	 * Until when, in world seconds, this character takes no damage of each damage type. Ruled 2026-10-12. A type
	 * with no entry, or one whose time has passed, is not refused. See `GrantDamageTypeImmunity`.
	 */
	TMap<FName, float> DamageTypeImmuneUntilSeconds;

	/** When Sacrificial Ward may next spend a minion. -1 is never yet. */
	float ShieldWardNextAllowedSeconds = -1.0f;

	/** When an enemy was last inside the Fervour decay radius. Issue #1515. */
	float EnemyLastInReachSeconds = -1.0f;

	/**
	 * The earliest world time this character's aura may apply again. Issue
	 * #1057, Beacon of Despair.
	 *
	 * A SECOND NUMBER AND NOT THE NOVA'S. A character can hold both nodes, so
	 * sharing one timestamp would make each reset the other and neither run at
	 * its own rate.
	 *
	 * NEGATIVE MEANS NEVER, the same convention as the nova above, so the aura
	 * pulses the instant the first point is spent rather than three seconds
	 * later.
	 */
	float AuraNextAllowedSeconds = -1.0f;

	/** Where health was the last time it moved. See `WasAboveHalfHealth`. */
	bool bWasAboveHalfHealth = true;

	/**
	 * Where health was against the LOW line the last time it moved. Issue
	 * #1069. See `WasAboveLowHealth` for why this is a second field and not the
	 * one above read against a different number.
	 */
	bool bWasAboveLowHealth = true;

	/**
	 * The earliest world time this character may be given the low health relief
	 * again. Issue #1069, Rock Bottom.
	 *
	 * A THIRD TIMESTAMP AND NOT ONE OF THE TWO ABOVE, for the reason the aura's
	 * is not the nova's: the intervals differ, a character can hold every one of
	 * these nodes at once, and sharing a timestamp would have each reset the
	 * others.
	 *
	 * NEGATIVE MEANS NEVER, the same convention as its neighbours, so the first
	 * crossing after the option is taken is honoured at once.
	 */
	float LowHealthReliefNextAllowedSeconds = -1.0f;

	/**
	 * How far the CURRENT debt has already been pushed out, in seconds.
	 * Issue #995.
	 *
	 * A RUNNING TOTAL RATHER THAN A COUNT OF PAYMENTS, because the cap the
	 * Masochist's Rolling Debt node states is measured in seconds and a
	 * character at one point of the node extends by half a second at a time.
	 *
	 * RESET WHEN THE DEBT IS CLEARED, so the allowance belongs to one debt
	 * rather than to a character's whole life. A debt that settles and a fresh
	 * one incurred afterwards are different debts.
	 */
	float HealthDebtExtensionAppliedSeconds = 0.0f;

	/**
	 * How many stacks of each kind this character has earned, and when the last
	 * of that kind was granted. Issue #1002.
	 *
	 * PLAIN STATE RATHER THAN GAMEPLAY ATTRIBUTES, which is the same call
	 * `DisplacementCount` above made and the opposite of the one `HealthOwed`
	 * made. A pool a player has to watch, and that can kill them, is an
	 * attribute; a count that only decides how large a bonus is right now is
	 * not part of any economy, is read by nothing but the stat pipeline, and
	 * would cost three replicated attributes for nothing. `Cataclysm.ShowStacks`
	 * is what shows it while playing.
	 *
	 * ONE TIMESTAMP PER KIND, NOT ONE PER STACK. See `GrantStack`.
	 *
	 * TWO FUNCTIONS WRITE THEM AND NOTHING ELSE DOES: `GrantStack` adds a stack
	 * and `ClearStacks` empties a kind. Issue #1534.
	 *
	 * A COUNT OF NOTHING NEEDS NO SENTINEL TIMESTAMP, which is why both start at
	 * zero and neither carries the negative "never" the timestamps above use.
	 * `StacksHeld` answers zero for a count of zero before it looks at the
	 * clock, so a character that has never earned a stack of a kind never
	 * reaches the comparison at all.
	 */
	int32 StackCounts[UCataclysmStacks::KindCount] = {};
	float StackGrantedAtSeconds[UCataclysmStacks::KindCount] = {};

	/**
	 * How much longer than its kind's window each count lasts, decided by its
	 * last grant. Nought for every kind but Carnage on a holder of Carnivore.
	 * See `GrantStack`. Written by `GrantStack` and `ClearStacks` only.
	 */
	float StackExtraWindowSeconds[UCataclysmStacks::KindCount] = {};

	/** When Touch of Nothing last refused a buff, in world seconds; negative for never. Issue #1722. */
	float BuffNegatedAtSeconds = -1.0f;

	/**
	 * The last blow resolved against this character, and how many there have
	 * been. See `RecordResolvedHit` for why both are needed and how to read them.
	 *
	 * NOT REPLICATED, because nothing outside the machine resolving the blow
	 * reads it. It exists so that the caller which just applied a blow can learn
	 * what became of it, one function call later on the same thread.
	 */
	FCataclysmDamageResult LastResolvedHit;
	uint32 ResolvedHitStamp = 0;

	/** See `RecordLastBlow`. Not replicated, for the reason the record above gives. */
	FCataclysmLastBlow LastBlow;

	/** See `NoteHealthLostToDamageOverTime`. Not replicated, as `LastBlow` is not. */
	float HealthLostToDamageOverTime = 0.0f;
};
