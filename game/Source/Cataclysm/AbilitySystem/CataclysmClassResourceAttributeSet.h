// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmAttributeAccessors.h"
#include "CataclysmClassResourceAttributeSet.generated.h"

/**
 * Fervour: the one resource every class shares.
 *
 * ONE BAR RATHER THAN ONE PER CLASS, decided by the project owner on 2026-08-25.
 * A two-handed weapon can roll 8 damage types and each unlocks 3 classes, so one
 * character can reach all 24 class trees, and 24 separately-generating bars is
 * not readable. What differs by class is how Fervour is filled and what it is
 * spent on, not which bar it goes into. A character in several trees therefore
 * has several ways to fill it and several things to spend it on, which is what
 * multiclassing buys beyond the nodes themselves. `docs/DECISIONS.md` has the
 * reasoning and the genre precedent.
 *
 * THE NAME IN THE DATA IS STILL `class_resource`, in `game/Data/ClassStats.csv`,
 * `game/Data/PassiveEffects.csv` and `UCataclysmPlayerClassStats::StatToAttribute`.
 * That name is accurate and is never shown to a player, so it was left alone
 * rather than renamed across three files for no gain.
 *
 * A SEPARATE SET FROM THE VITALS, which is what allows it to be granted to a
 * character that has a generator and withheld from one that has none.
 *
 * THE POOL AND THE RATES THAT MOVE IT. Fervour does not decay by default, and a
 * class may add a rule that changes that on its own starting node -- the
 * Berserker's generator empties it at 10 per second out of combat, the
 * Saboteur's adds no rule at all. The pool is 100 for every class and 150 for
 * the Ritualist.
 *
 * TWO CLASSES' GENERATORS ARE BUILT AND THE OTHER 22 ARE NOT. Issue #954 added
 * the Masochist's, which is the three rates below: health lost to damage and
 * health spent as an ability cost both fill the bar, and healing empties it.
 * Issue #1518 added the Ritualist's, which is the two further down that count
 * minions rather than health: `FervourFromMinions` a second for each one held,
 * and `FervourOnMinionDeath` when one of them dies.
 *
 * THE RITUALIST'S IS NOT A DIFFERENT VALUE OF THE THREE RATES, which is why it
 * has stats of its own. Those three are all per 1% of maximum health, and this
 * class's generator never reads health at all. The Berserker filling on a
 * critical strike and the Saboteur filling on a trap are different rules again,
 * and each needs its own code.
 *
 * `UCataclysmFervour` holds both and is where a third would join.
 */
UCLASS()
class CATACLYSM_API UCataclysmClassResourceAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UCataclysmClassResourceAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	/**
	 * THE FERVOUR LOG: ONE LINE FOR EVERY CHANGE TO A PLAYER'S POOL. The Saboteur rework, slice (a), 2026-12-02, on the
	 * project owner's request after the playtest of that day, so the next playtest measures the economy:
	 *
	 *     FERVOUR <source>: <old> -> <new> (<change>), reserved <R>, max <M>
	 *
	 * `<source>` is the name an `FCataclysmFervourSource` set for the change under way, and `unnamed` when none did, so
	 * a path that names nothing shows in the log rather than hiding. `<M>` is the class line's maximum with its rows
	 * (`UCataclysmAbilitySystemComponent::MaximumClassResource`), and `<R>` what the player's followers hold back of it.
	 * A source named as PER SECOND is summed instead and written once a second, as
	 *
	 *     FERVOUR <source> over <T> s: <sum> in all, now <new>, reserved <R>, max <M>
	 *
	 * so the log stays readable at sixty frames a second. A change that is not per second writes what is waiting first,
	 * so the lines keep their order. A sum still waiting when the per-second changes stop is written with the next change
	 * to the pool, and not before: nothing runs on a timer for it.
	 *
	 * A PLAYER'S POOL ONLY: the ability system's owner is a player state. A creature wearing a player's build (the
	 * Consumption Double, a Corrupted Stalker) has its own ability system and is not logged.
	 */
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

	/**
	 * `FERVOUR RESERVE <kind> <+/-amount>: reserved <R> of <M>`, for a player commander: a follower's reserve held
	 * (`UCataclysmCommand::HoldReserve`) or released (`ACataclysmCharacterBase::EndPlay`). `ReservedAfter` is what the
	 * commander's followers hold back once this change is counted. Nothing for a commander that is not a player.
	 */
	static void LogReserve(const AActor* Commander, const FString& Kind, float Change, float ReservedAfter);

	/** The source named for the change under way, or null when none is. For the Fervour log's tests. */
	const TCHAR* FervourSourceNow() const { return FervourSource; }

	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_ClassResource)
	FGameplayAttributeData ClassResource;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, ClassResource)

	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_MaxClassResource)
	FGameplayAttributeData MaxClassResource;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, MaxClassResource)

	/**
	 * The maximum, with any row that scales it. Issue #1515.
	 *
	 * THE SAME SHAPE AS `UCataclysmVitalAttributeSet::MaximumEnergyShieldAsked`
	 * AND FOR THE SAME REASON: a scaled row is never folded into a gameplay
	 * attribute, so a reader that takes `GetMaxClassResource()` sees the class
	 * line's figure and never the row. `Ritualist_keystone_d_kC` Vessel is the
	 * row -- "1 Fervour for every 20 maximum mana you have".
	 *
	 * FALLS BACK TO THE ATTRIBUTE when the owning component is not this project's
	 * own, which is how nothing changes for an ability system this game did not
	 * make.
	 */
	float MaximumClassResourceAsked() const;

	//~ The three rates that move the pool. Issue #954.
	//
	// ALL THREE ARE FERVOUR PER 1% OF MAXIMUM HEALTH, and all three start at
	// zero for every class. A character that has spent no point on a generator
	// gains no Fervour and loses none, which is what makes a generator node
	// worth a point. The Masochist's starting node grants 1 to each of the
	// three; `game/Data/PassiveEffects.csv` is where that is written down.
	//
	// WHY A RATE PER 1% RATHER THAN PER POINT OF HEALTH. The design states the
	// Masochist's generator as "1 per 1% of maximum health lost to damage", so a
	// character with 500 health and one with 5000 fill the bar at the same speed
	// relative to how much of themselves they have spent. A rate per point of
	// health would make more health mean slower generation.
	//
	// THEY ARE NOT ON THE CHARACTER SHEET, for the reason the maximum critical
	// strike chance is not: no affix grants one, nothing scales one, and none
	// has a baseline of its own. `Cataclysm.Attributes.CharacterSheetIsComplete`
	// keeps that count honest and states the same three exclusions.

	/** Fervour gained per 1% of maximum health lost to damage. */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourFromDamage)
	FGameplayAttributeData FervourFromDamage;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourFromDamage)

	/** Fervour gained per 1% of maximum health spent as an ability cost. */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourFromCost)
	FGameplayAttributeData FervourFromCost;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourFromCost)

	/**
	 * Fervour REMOVED per 1% of maximum health restored.
	 *
	 * A POSITIVE NUMBER THAT TAKES SOMETHING AWAY, which is why it is named for
	 * what it does rather than for its sign. The Masochist's starting node sets
	 * it to 1, so healing empties the bar exactly as fast as damage fills it,
	 * and its Staunch node reduces it by 5% per point.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourLostToHealing)
	FGameplayAttributeData FervourLostToHealing;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourLostToHealing)

	/**
	 * A percentage of MAXIMUM health every skill costs, on top of its own cost.
	 *
	 * THE MASOCHIST'S DEEPER CUTS NODE IS ITS ONLY SOURCE. Issue #970. "Your
	 * skills also cost 1% of your maximum health per point, in addition to any
	 * other cost. This cost generates Fervour like any other." The node holds
	 * ten points, so ten percent of maximum health at most.
	 *
	 * IT IS HERE RATHER THAN IN THE COMBAT SET for the reason the three rates
	 * above are: it is zero for every class, no affix grants it, nothing scales
	 * it, and a passive node is the only thing that supplies it. It belongs to
	 * the same class economy -- the cost it adds is one of the two things that
	 * fill Fervour.
	 *
	 * MEASURED AGAINST MAXIMUM HEALTH, WHICH MEANS IT CAN KILL, and that is the
	 * design rather than an oversight. `docs/DECISIONS.md` draws the distinction
	 * outright and records that the project owner drew it: a cost stated as a
	 * share of CURRENT health "cannot kill on its own: 15% of current health
	 * approaches zero without reaching it... it would kill if it were a share of
	 * maximum health". A skill's own cost is a share of current health. This one
	 * is not.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_AddedHealthCost)
	FGameplayAttributeData AddedHealthCost;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, AddedHealthCost)

	/**
	 * What this character adds to every skill's health cost, as a percentage
	 * of CURRENT health. Issue #986.
	 *
	 * A SECOND STAT RATHER THAN A LARGER FIRST ONE, and the difference is the
	 * design's own. `docs/DECISIONS.md` records the project owner drawing it,
	 * quoting this very number: a cost stated as a share of CURRENT health
	 * "cannot kill on its own: 15% of current health approaches zero without
	 * reaching it... it would kill if it were a share of maximum health". The
	 * attribute above is a share of maximum health and can kill; this one
	 * cannot, and the two would be indistinguishable if they shared a stat.
	 *
	 * THE MASOCHIST'S EXSANGUINATE KEYSTONE IS ITS ONLY SOURCE: "Every skill
	 * costs an additional 15% of your current health, and every skill deals
	 * 40% more damage." A keystone holds one point, so 15% at most.
	 *
	 * THE UNSUFFIXED NAME ABOVE MEANS "OF MAXIMUM", which is not obvious and
	 * is left alone deliberately: renaming it would touch the workbook, the
	 * generated file, the class stat map and every test naming it, to say
	 * something this comment already says.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_AddedHealthCostOfCurrent)
	FGameplayAttributeData AddedHealthCostOfCurrent;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, AddedHealthCostOfCurrent)

	/**
	 * What share of a skill's health cost is not taken when the skill is used,
	 * as a percentage. Issue #991.
	 *
	 * The Masochist's Deferred Payment node is its only source: "10% per point
	 * of the health a skill costs is not taken when the skill is used. It is
	 * taken 3 seconds later." The node holds ten points, so at most the whole
	 * cost is deferred.
	 *
	 * HELD BETWEEN 0 AND 100. Below zero it would take MORE than the cost now
	 * and owe a negative amount; above a hundred it would defer more than was
	 * charged and hand the character health back.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_DeferredHealthCostShare)
	FGameplayAttributeData DeferredHealthCostShare;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, DeferredHealthCostShare)

	/**
	 * How much health this character owes and has not yet paid. Issue #991.
	 *
	 * A POOL RATHER THAN A LEVER, which is why it is an attribute at all
	 * rather than plain state on the ability system component. A player has to
	 * be able to see it: the Blood Tithe branch's keystone, The Reckoning,
	 * kills a character whose debt passes its current health, and a number that
	 * can kill you has to be on screen.
	 *
	 * IN POINTS OF HEALTH, NOT A PERCENTAGE. Compound Interest asks about it as
	 * "every 5% of your maximum health you currently owe", which is a
	 * comparison against maximum health made where it is read rather than a
	 * unit stored here. Storing points keeps it addable to what a further cast
	 * defers without a conversion each time.
	 *
	 * WHEN IT FALLS DUE IS NOT HERE. That is a timestamp, held beside the other
	 * timestamps on `UCataclysmAbilitySystemComponent`, and it is not a
	 * quantity anybody reads.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_HealthOwed)
	FGameplayAttributeData HealthOwed;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, HealthOwed)

	/**
	 * How many seconds a health cost paid while something is already owed pushes
	 * that debt further out. Issue #995.
	 *
	 * The Masochist's Rolling Debt node is its only source: "Paying a health
	 * cost while one is still owed extends the delay on what is owed by 0.5
	 * seconds per point, to a maximum of 3 seconds." The node holds six points,
	 * so 3 seconds at most from the node itself.
	 *
	 * IN SECONDS, WHICH MAKES IT THE ONE STAT ON THIS SET THAT IS NOT A SHARE OF
	 * SOMETHING. It is added to a due time rather than to a pool.
	 *
	 * THIS IS WHAT ONE PAYMENT ADDS. How far a single debt may be pushed
	 * ALTOGETHER is a separate rule, capped by
	 * `UCataclysmHealthDebt::MaxDelayExtensionSeconds`, so a character paying
	 * costs continuously cannot hold one debt off for ever. The two numbers meet
	 * at the node's full six points and are not the same rule.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_HealthDebtDelayExtension)
	FGameplayAttributeData HealthDebtDelayExtension;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, HealthDebtDelayExtension)

	/**
	 * Whether this character's debt is never taken on a timer, is cleared by
	 * killing an enemy, and kills the character if it passes its current health.
	 * Issue #997. Zero for no, above zero for yes.
	 *
	 * The Masochist's The Reckoning keystone is its only source: "Health costs
	 * are never taken. They accumulate as a debt... the debt is cleared only by
	 * killing an enemy. If your debt ever exceeds your current health, you die."
	 *
	 * ONE FLAG FOR THREE RULES, BECAUSE THE DESIGN STATES THEM AS ONE MECHANIC.
	 * A debt that never falls due has to end some other way, and the same
	 * sentence supplies both the end and the price of not reaching it. Three
	 * separate flags would allow a debt that never falls due, is never cleared
	 * and never kills, which the design describes nowhere and no node sets.
	 *
	 * NOT THE SAME THING AS DEFERRING THE WHOLE COST, which is why this is a
	 * second stat rather than a larger `DeferredHealthCostShare`. Deferred
	 * Payment at its full ten points also defers 100% of a cost, and its debt
	 * still falls due three seconds later because its own sentence says so.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_HealthDebtClearedOnlyByAKill)
	FGameplayAttributeData HealthDebtClearedOnlyByAKill;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, HealthDebtClearedOnlyByAKill)

	/**
	 * Whether healing stops removing Fervour. Issue #1006. Zero for no, above
	 * zero for yes.
	 *
	 * TWO MASOCHIST KEYSTONES SET IT AND THEY SET IT FOR DIFFERENT HEALING.
	 * Sanguine Ledger reads "Health regeneration no longer removes Fervour" and
	 * Wounds That Feed reads "Healing from Life Leech does not remove Fervour".
	 * They are one stat because they are one rule; what tells them apart is the
	 * `Required Tags` on the row, matched against the tags the healing carries.
	 *
	 * WHICH IS WHY IT IS ASKED FOR THROUGH THE STAT PIPELINE and never read off
	 * this attribute. `UCataclysmFervour::Move` asks for it with the healing's
	 * own tags in hand, exactly as it already asks for the rate beside it. The
	 * attribute holds the answer for a character with no healing in hand, which
	 * is nobody, so a plain read would be wrong in both directions.
	 *
	 * A FLAG RATHER THAN A REDUCTION OF THE RATE, and the reason is a rule the
	 * pipeline states outright. `UCataclysmStatPipeline::LessMultiplierFloor` is
	 * -99, so no More multiplier can take a stat to zero: "one source could
	 * otherwise zero a stat or turn it negative". That floor is right. A node
	 * that says "does not remove" is not a 99% reduction, so it needs to say so
	 * separately.
	 *
	 * THIS SAID "NO MODIFIER" UNTIL ISSUE #1791, which added a removal that does
	 * take a stat to zero. This flag predates it and is not changed by it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourLossSuppressed)
	FGameplayAttributeData FervourLossSuppressed;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourLossSuppressed)

	/**
	 * How much Fervour this character gains every second, from nothing having
	 * happened at all. Issue #1008.
	 *
	 * THE FIRST THING THAT FILLS THE POOL ON A TIMER. Everything else that moves
	 * Fervour moves it because health moved: lost to damage, spent as a cost,
	 * restored by healing. The Masochist's Low Life keystone is its only source:
	 * "While at or below 35% health you gain 10 Fervour per second."
	 *
	 * A RATE PER SECOND, NOT PER STEP. `ACataclysmCharacterBase::RegenerationStep`
	 * multiplies it by the length of the step it is on, the same way it already
	 * does for health, mana and energy shield regeneration.
	 *
	 * ASKED FOR THROUGH THE STAT PIPELINE, because its one source carries a
	 * health condition and a conditional bonus is never folded into an
	 * attribute. A plain read would answer zero for every character for ever and
	 * nothing at run time would report it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourPerSecond)
	FGameplayAttributeData FervourPerSecond;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourPerSecond)

	/**
	 * How much Fervour this character gains for each skill it casts. Issue
	 * #1051.
	 *
	 * A SEPARATE STAT FROM `FervourPerSecond` ABOVE, though both are a plain
	 * count of Fervour, because they are counted by different things. That one
	 * is multiplied by the length of a step on a timer; this one is granted once
	 * per cast, and a cast is an event with no duration. Sharing one stat would
	 * mean the same number meant two different amounts depending on which code
	 * read it.
	 *
	 * THE MASOCHIST'S The Last Drop IS ITS ONLY SOURCE, the first option of The
	 * Final Vow: "While below 20% health your skills cost no health, and every
	 * skill you cast grants 10 Fervour."
	 *
	 * ASKED FOR THROUGH THE STAT PIPELINE, because that row carries a health
	 * condition and a conditional bonus is never folded into an attribute. A
	 * plain read would answer zero for every character for ever.
	 *
	 * GRANTED FOR EVERY SKILL, INCLUDING ONE THAT COSTS NOTHING. That is what
	 * decides where in `UCataclysmSkillTemplate::PayHealthCost` the grant sits:
	 * outside the branch guarded on the cost being above zero, because the
	 * option's other clause makes the cost zero and a grant inside that branch
	 * would then never fire at all.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourPerCast)
	FGameplayAttributeData FervourPerCast;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourPerCast)

	/**
	 * How much Fervour this character gains every second for the enemies
	 * standing near it. Issue #1515.
	 *
	 * THE RAVAGER'S OWN GENERATOR, and the first thing in the game that fills
	 * the pool for a class other than the Masochist. `Ravager_basic_spine_000`
	 * reads "1 per second for every enemy within 4 metres of you".
	 *
	 * THE COUNTING IS THE ROW'S, NOT THIS CODE'S. The row carries
	 * `Scale=enemies_in_reach` with `ReachMetres=4`, and the stat pipeline
	 * multiplies the row's value by how many hostile actors stand inside that
	 * radius. So this attribute already holds "Fervour per second from nearby
	 * enemies" with the count applied, and its reader adds it per second
	 * without counting anything itself.
	 *
	 * A SEPARATE STAT FROM `FervourPerSecond` ABOVE, and that is a ruling
	 * rather than a tidy-up. `Ravager_basic_d_b0` Held Ground reads "+2%
	 * increased Fervour gained from enemies near you per point", and a stat
	 * shared with every other per-second source could not express "from
	 * enemies near you" -- the node's sentence would become false the moment a
	 * second per-second source existed. Held Ground is a plain `increased` row
	 * against this stat and needs no mechanism of its own.
	 *
	 * ASKED FOR THROUGH THE STAT PIPELINE AND NEVER READ OFF THIS ATTRIBUTE,
	 * because a scaled row is never folded into a gameplay attribute any more
	 * than a conditioned one is. A plain read answers the unscaled value and
	 * the node counts one enemy for ever.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourPerEnemyInReach)
	FGameplayAttributeData FervourPerEnemyInReach;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourPerEnemyInReach)

	/**
	 * How much Fervour this character loses every second once it has been out
	 * of contact long enough. Issue #1515.
	 *
	 * THE FIRST THING IN THE GAME THAT EMPTIES THE POOL ON A TIMER. Fervour is
	 * lost today only when healing removes it, which is the Masochist's design
	 * and is keyed to an event rather than to time.
	 * `Ravager_basic_spine_000` reads "Fervour decays at 5 per second after 3
	 * seconds with no enemy within 4 metres, so losing contact is what empties
	 * it rather than a timer."
	 *
	 * A STAT THE NODE GRANTS RATHER THAN A CONSTANT, which is what keeps it off
	 * every other class. Zero for a character without the node means no decay
	 * at all, so a Masochist's pool behaves exactly as it did. A constant would
	 * drain every pool in the game for a sentence only one node states.
	 *
	 * THE THREE SECONDS ARE A CONSTANT AND THIS IS NOT. No node changes the
	 * delay; one keystone changes the radius. See `FervourDecayGraceMetres`
	 * below and `UCataclysmFervour::DecayGraceSeconds`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourDecayPerSecond)
	FGameplayAttributeData FervourDecayPerSecond;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourDecayPerSecond)

	/**
	 * How near an enemy has to stand to stop this character's Fervour decaying.
	 * Issue #1515.
	 *
	 * TWO NODES GRANT IT AND THEY ADD UP TO THE SENTENCE. The starting node
	 * grants 4, and `Ravager_keystone_d_kC` No Ground Given reads "Your Fervour
	 * does not decay while an enemy is within 8 metres of you, rather than 4"
	 * -- so its row grants 4 MORE and the total is the 8 its sentence names.
	 *
	 * THE SENTENCE SAYS REPLACEMENT AND THE ARITHMETIC IS ADDITION, which is
	 * worth stating rather than leaving for a reader to notice. Two rows
	 * granting one flat stat sum, as every other pair of rows in this game
	 * does; expressing "8 rather than 4" as a replacement would need either an
	 * `increased` of 100% on a keystone, which reads as a percentage where the
	 * sentence states a distance, or code that takes the largest radius granted
	 * rather than the total. Neither is worth a new rule for one node.
	 * `Cataclysm.Passives.NoGroundGivenWidensTheRadiusToEight` pins the total
	 * at 8 so a change to either row that breaks the sum fails loudly.
	 *
	 * ZERO MEANS NO RADIUS AND THEREFORE NO GRACE, which only a character
	 * without the starting node can be -- and such a character has no decay
	 * rate either, so nothing reads this.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourDecayGraceMetres)
	FGameplayAttributeData FervourDecayGraceMetres;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourDecayGraceMetres)

	/**
	 * How much of this character's maximum health a kill restores, in percent,
	 * bought with Fervour. Issue #1515.
	 *
	 * THE RAVAGER'S FIRST FERVOUR SPENDER. `Ravager_basic_d_c1` Wrung Out reads
	 * "Killing an enemy spends 5 Fervour to restore 1% of your maximum health
	 * per point", and its row grants one per point.
	 *
	 * HERE AND NOT IN THE VITAL SET, though it restores health, because what
	 * makes it work is the pool: a character with no Fervour gets nothing from
	 * it. It sits with the other Fervour rules for the same reason
	 * `FervourOnDroppingLow` does.
	 *
	 * THE COST IS A CONSTANT AND THIS IS NOT. No node changes the 5 Fervour;
	 * the node's points change the percentage. See
	 * `UCataclysmFervour::KillRestoreCost`.
	 *
	 * ASKED FOR THROUGH THE STAT PIPELINE, fallback zero, for the reason every
	 * Fervour rate here gives.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_HealthRestoredOnKill)
	FGameplayAttributeData HealthRestoredOnKill;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, HealthRestoredOnKill)

	/**
	 * How much increased damage, in percent, a melee attack buys with Fervour
	 * for each enemy it strikes beyond the first. Issue #1515.
	 *
	 * THE RAVAGER'S SECOND FERVOUR SPENDER. `Ravager_basic_b_b2` Bought With Ruin
	 * reads "Each enemy your melee attack hits beyond the first costs 2 Fervour
	 * and deals +3% increased damage per point", and its row grants three per
	 * point, scoped to `Type.Melee`.
	 *
	 * HERE AND NOT IN THE COMBAT SET, though it raises damage, for the reason
	 * `HealthRestoredOnKill` above gives: what makes it work is the pool.
	 *
	 * THE COST IS A CONSTANT AND THIS IS NOT. No node changes the 2 Fervour; the
	 * node's points change the percentage. See
	 * `UCataclysmFervour::ExtraEnemyHitCost`.
	 *
	 * ASKED FOR THROUGH THE STAT PIPELINE WITH THE SKILL'S TAGS, fallback zero.
	 * The row is scoped to melee, so this attribute never carries it; what it
	 * holds is whatever an unscoped row might grant, which today is nothing.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_IncreasedDamageBoughtPerExtraEnemyHit)
	FGameplayAttributeData IncreasedDamageBoughtPerExtraEnemyHit;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, IncreasedDamageBoughtPerExtraEnemyHit)

	/**
	 * Fervour gained for each enemy one attack lands on. Issue #1515.
	 *
	 * THE LAST CLAUSE OF THE RAVAGER'S GENERATOR. `Ravager_basic_spine_000` reads
	 * "Enemies in reach generate Fervour: 1 for each enemy your attacks hit, and 1
	 * per second for every enemy within 4 metres of you"; the rate per enemy in
	 * reach is `FervourPerEnemyInReach` above, and this is the first half.
	 *
	 * ZERO FOR EVERY CLASS, and the starting node is its only source.
	 *
	 * ASKED FOR THROUGH THE STAT PIPELINE WITH THE SKILL'S TAGS, fallback zero, for
	 * the reason every Fervour rate here gives. See
	 * `UCataclysmFervour::GainForEnemiesHit` for what counts as a hit.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourPerEnemyHit)
	FGameplayAttributeData FervourPerEnemyHit;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourPerEnemyHit)

	/**
	 * How much of a character's maximum health a kill restores AT NO COST, in
	 * percent. Issue #1515.
	 *
	 * NOT `HealthRestoredOnKill` ABOVE, WHICH A KILL BUYS WITH FERVOUR. The
	 * Ravager's Long Hold capstone option reads "Killing an enemy restores 5% of
	 * your maximum health" and names no cost; Wrung Out's row spends 5 Fervour
	 * and restores nothing without it. One stat for both would make Long Hold
	 * cost Fervour or Wrung Out free.
	 *
	 * ZERO FOR EVERY CLASS, and that capstone option is its only source. See
	 * `UCataclysmFervour::RestoreHealthOnKillAtNoCost`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_HealthRestoredOnKillAtNoCost)
	FGameplayAttributeData HealthRestoredOnKillAtNoCost;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, HealthRestoredOnKillAtNoCost)

	/**
	 * Fervour gained when an enemy dies near this character. Issue #1515.
	 *
	 * The Ritualist's Fed by the Fallen capstone option: "You gain 10 Fervour
	 * whenever an enemy dies within 10 metres of you." The ten metres are
	 * `UCataclysmFervour::EnemyDeathNearbyRadiusMetres`, a constant.
	 *
	 * ZERO FOR EVERY CLASS, and that capstone option is its only source. See
	 * `UCataclysmFervour::GainOnEnemyDeathNearby`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourOnEnemyDeathNearby)
	FGameplayAttributeData FervourOnEnemyDeathNearby;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourOnEnemyDeathNearby)

	/**
	 * Whether this character's skills cost no health at all. Issue #1051.
	 * Zero for no, above zero for yes.
	 *
	 * A FLAG AND NOT A REDUCTION, AND THAT IS FORCED RATHER THAN CHOSEN. The
	 * Last Drop says "your skills cost no health", which as a multiplier would
	 * be -100%, and `UCataclysmStatPipeline::LessMultiplierFloor` clamps a Less
	 * multiplier to -99 on purpose. Ninety-nine per cent less is not none.
	 *
	 * IT SUPPRESSES THE WHOLE COST AND NOT THE SKILL'S OWN SHARE OF IT. "Your
	 * skills cost no health" covers what the skill charges and what the
	 * character adds, so Deeper Cuts and Exsanguinate are suppressed with it.
	 * Three things follow and all three are consequences of the cost being zero
	 * rather than separate rules: no Fervour is generated from the cost, no
	 * health debt is deferred, and Blood Rush's "after you pay a health cost"
	 * window does not open, because nothing was paid.
	 *
	 * ASKED FOR THROUGH THE STAT PIPELINE, for the reason the stat above gives.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_HealthCostSuppressed)
	FGameplayAttributeData HealthCostSuppressed;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, HealthCostSuppressed)

	/**
	 * Whether this character has traded its mana pool for health. Issue #1067.
	 *
	 * THE MASOCHIST'S Water to Blood IS ITS ONLY SOURCE, the first option of its
	 * first capstone: "You no longer have a mana pool. All maximum mana is
	 * converted into added maximum health, and every ability costs health
	 * instead of mana."
	 *
	 * A FLAG AND NOT A REDUCTION, for the reason its neighbour above gives: a
	 * More multiplier cannot take a stat to zero, because the pipeline floors a
	 * Less one at -99 on purpose, and ninety-nine per cent less mana is not
	 * none.
	 *
	 * IT DOES TWO THINGS AND THEY ARE READ IN TWO PLACES.
	 * `UCataclysmPlayerClassStats::ApplyTo` moves the resolved maximum mana onto
	 * maximum health and writes the mana maximum down to zero;
	 * `UCataclysmGameplayAbility::CheckCost` and `ApplyCost` take the same
	 * number out of health rather than out of mana.
	 *
	 * NOT ON THE CHARACTER SHEET, for the reason its neighbours are not: no
	 * affix grants it, nothing scales it, it has no baseline of its own, and one
	 * capstone option of one tree is its only source.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_ManaPoolBecomesHealth)
	FGameplayAttributeData ManaPoolBecomesHealth;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, ManaPoolBecomesHealth)

	/**
	 * Whether dropping below half health turns damage into Bleeding. Issue #985.
	 * Zero for no, above zero for yes.
	 *
	 * THE MASOCHIST'S The Breaking Point IS ITS ONLY SOURCE: "Dropping below 50%
	 * health converts all damage you take into Bleeding over 5 seconds. The
	 * conversion lasts 3 seconds, increased by 5% per point, and cannot happen
	 * more than once every 10 seconds."
	 *
	 * A FLAG AND A DURATION, WHICH ARE TWO STATS BECAUSE THEY ANSWER TWO
	 * QUESTIONS. This one says whether the rule applies at all;
	 * `DamageToBleedingWindow` beside it says how long one turn of it lasts. The
	 * duration has a base every character gets, so it reads 3 seconds whether or
	 * not a point has been spent -- and that is harmless precisely because this
	 * flag is what decides that the rule runs at all.
	 *
	 * A FLAG RATHER THAN A DURATION OF ZERO, for the reason `FervourLossSuppressed`
	 * above gives at length: `UCataclysmStatPipeline::LessMultiplierFloor` is -99,
	 * so no More multiplier can take a stat to zero, and a rule that is off has to
	 * say so separately rather than by being worth nothing.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_DamageToBleedingOnLowHealth)
	FGameplayAttributeData DamageToBleedingOnLowHealth;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, DamageToBleedingOnLowHealth)

	/**
	 * How many seconds one turn of that conversion lasts. Issue #985.
	 *
	 * THREE SECONDS BEFORE ANY POINT IS SPENT, increased by 5% per point spent in
	 * The Breaking Point, so eight points make it 4.2 seconds.
	 *
	 * THE BASE IS A CONSTANT IN C++ AND NOT A CLASS STAT, and it has to come from
	 * somewhere, which is what makes the node's row authorable at all. The passive
	 * effects sheet carries values PER POINT; "lasts 3 seconds, increased by 5%
	 * per point" is a base plus an increase, and an `increased` row with no base
	 * under it is worth nothing. `test_every_stat_is_one_the_game_supplies` exists
	 * to catch exactly that.
	 *
	 * `UCataclysmPlayerClassStats::EngineSuppliedBases` IS WHERE IT COMES FROM,
	 * naming `UCataclysmDamageConversion::BaseWindowSeconds`. This comment used to
	 * claim a class stat line supplied it and none ever did, so the base really
	 * was zero and this node converted nothing at all for as long as it existed.
	 * Issue #1025.
	 *
	 * READ OFF THE ATTRIBUTE, unlike its neighbours, and that is safe here
	 * BECAUSE ITS ONLY ROW CARRIES NO CONDITION AND NO SCALE. The window is
	 * measured at the moment the conversion starts, when the character has just
	 * been hit and nothing is being cast, so there is no skill context to ask
	 * with. If a later node ever conditions this stat, that read has to become a
	 * `StatForSkill` call or the row will be dropped in silence.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_DamageToBleedingWindow)
	FGameplayAttributeData DamageToBleedingWindow;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, DamageToBleedingWindow)

	/**
	 * Whether the part of a health cost this character cannot pay becomes a
	 * debt instead of emptying its health. Issue #1069. Zero for no.
	 *
	 * THE MASOCHIST'S Rock Bottom IS ITS ONLY SOURCE, the first option of The
	 * Second Vow: "A health cost can never reduce you below 1 health; anything
	 * you cannot pay becomes health debt instead."
	 *
	 * IT PUTS A FLOOR THAT ALREADY EXISTS IN FRONT OF THE WHOLE CHARGE.
	 * `UCataclysmSkillTemplate::LeastHealthAfterCurrentHealthCost` is already 1
	 * and already stops the share measured against CURRENT health emptying the
	 * bar. The share measured against MAXIMUM health has no floor and the design
	 * allows it to kill. This flag applies the same floor to what is really
	 * taken and hands the difference to `UCataclysmHealthDebt::Defer`.
	 *
	 * A FLAG AND NOT A REDUCTION, for the reason every flag beside it gives:
	 * `UCataclysmStatPipeline::LessMultiplierFloor` is -99, so no More multiplier
	 * can take a number to nothing, and this is a rule rather than a magnitude.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_UnpayableHealthCostBecomesDebt)
	FGameplayAttributeData UnpayableHealthCostBecomesDebt;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, UnpayableHealthCostBecomesDebt)

	/**
	 * Whether dropping to low health clears what this character owes.
	 * Issue #1069. Zero for no.
	 *
	 * THE SECOND SENTENCE OF Rock Bottom: "Dropping below 20% health clears all
	 * outstanding debt and grants 50 Fervour, no more than once every 30
	 * seconds." `UCataclysmLowHealthRelief` is what reads it, and it holds the
	 * 20% and the 30 seconds as constants, because a threshold crossed is an
	 * EVENT and an event is not a condition on a modifier.
	 *
	 * TWO STATS FOR ONE SENTENCE, BECAUSE IT HAS TWO EFFECTS. This one says the
	 * debt goes; `FervourOnDroppingLow` beside it says how much Fervour arrives.
	 * They are separable in principle -- a later node could grant one without
	 * the other -- and separating them is what lets each be tested alone.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_DebtClearedOnDroppingLow)
	FGameplayAttributeData DebtClearedOnDroppingLow;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, DebtClearedOnDroppingLow)

	/**
	 * How much Fervour dropping to low health grants. Issue #1069.
	 *
	 * FIFTY FOR A CHARACTER HOLDING Rock Bottom AND ZERO FOR EVERYBODY ELSE, and
	 * the zero is also how `UCataclysmLowHealthRelief` knows a character does not
	 * hold the option. The same shape `aura_debuff_duration` uses.
	 *
	 * A FOURTH WAY INTO THE POOL, AND IT IS NEITHER A RATE NOR A SHARE. The
	 * three in `GetRateAttributes` are rates: Fervour per point of health lost,
	 * per point spent, and per second. `FervourPerCast` is a flat count granted
	 * by an event and so is this, but the events differ -- a cast against a
	 * health crossing -- so one stat could not mean both.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourOnDroppingLow)
	FGameplayAttributeData FervourOnDroppingLow;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourOnDroppingLow)

	/**
	 * Fervour gained every second FOR EACH MINION the character commands.
	 * Issue #1518.
	 *
	 * THE RITUALIST'S GENERATOR, first half: "1 per second for each minion you
	 * have". Its starting node is its only source and grants 1, and
	 * `Binding Sigils` increases it by 2% a point.
	 *
	 * IT IS NOT `FervourPerSecond`, THOUGH BOTH ARRIVE FROM THE PASSAGE OF
	 * TIME, and keeping them apart is what makes `Binding Sigils` mean what it
	 * says. That node reads "+2% increased Fervour gained from your minions",
	 * and a character in both the Masochist and Ritualist trees would have a
	 * single shared stat carry that increase onto the Masochist's Low Life
	 * keystone as well, which grants 10 a second for being hurt and has nothing
	 * to do with minions. One character can reach all 24 class trees, so that
	 * overlap is ordinary rather than a corner.
	 *
	 * THE ATTRIBUTE READS ZERO EVEN FOR A RITUALIST HOLDING THE NODE, because
	 * the row carries a scale and a scaled bonus is worked out against the
	 * character's state at the moment it is asked for, never folded into an
	 * attribute -- it would be stale the moment a minion was summoned or died.
	 * `UCataclysmFervour::GainPerSecondStep` asks for it. The attribute exists
	 * so the stat has something behind it and so the bar can be drawn.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourFromMinions)
	FGameplayAttributeData FervourFromMinions;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourFromMinions)

	/**
	 * Fervour gained when one of the character's minions dies. Issue #1518.
	 *
	 * THE RITUALIST'S GENERATOR, second half: "and 5 when one of them dies".
	 * Its starting node is its only source and grants 5, and `Binding Sigils`
	 * increases it by 2% a point alongside the rate above.
	 *
	 * A PLAIN FLAT ROW WITH NO SCALE AND NO CONDITION, unlike the rate above,
	 * so this one IS folded into the attribute and reads 5 for a Ritualist
	 * holding the node. That is what makes the Fervour bar appear for a
	 * Ritualist that has not yet summoned anything.
	 *
	 * GRANTED PER DEATH RATHER THAN PER SECOND, which is why it is a separate
	 * stat from the rate above rather than a value of it. The same distinction
	 * `FervourOnDroppingLow` and `FervourPerCast` draw against
	 * `FervourPerSecond`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_FervourOnMinionDeath)
	FGameplayAttributeData FervourOnMinionDeath;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, FervourOnMinionDeath)

	/**
	 * Whether taking a hit grants this character a stack of Carnage.
	 * Issue #1071. Zero for no.
	 *
	 * THE MASOCHIST'S Carnivore IS ITS ONLY SOURCE, the second option of The
	 * Final Vow: "Every hit you take grants a stack of Carnage. Carnage has no
	 * maximum, and each stack grants 2% more damage."
	 *
	 * IT CHANGES WHAT GRANTS A STACK RATHER THAN ADDING A KIND OF STACK. Carnage
	 * already exists and is already granted, by killing an enemy while holding
	 * more than 75 Fervour. This says that for this character the same stack is
	 * earned by being hit instead, which is why it is a flag on the existing
	 * kind and not a fourth entry in `ECataclysmStackKind`.
	 *
	 * BOTH TRIGGERS AT ONCE FOR A CHARACTER HOLDING BOTH, which is the plain
	 * reading rather than a decision: the keystone says a kill grants a stack
	 * and this says a hit does, and neither sentence takes the other away.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_CarnageFromDamageTaken)
	FGameplayAttributeData CarnageFromDamageTaken;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, CarnageFromDamageTaken)

	/**
	 * Whether this character's Carnage has no upper limit. Issue #1071.
	 * Zero for no.
	 *
	 * THE SECOND CLAUSE OF Carnivore, and a separate stat from the first for the
	 * reason the debt pair above is separate: two rules, two rows, each testable
	 * alone. A character given one without the other would still be a sentence
	 * somebody could read.
	 *
	 * WHAT "NO MAXIMUM" REALLY IS. `UCataclysmStacks::CapForOn` answers
	 * `UCataclysmStacks::NoMaximum` for a character holding this, which is the
	 * largest number an int32 holds. See that constant for why calling it no
	 * maximum is not a lie.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Class Resource", ReplicatedUsing = OnRep_CarnageHasNoMaximum)
	FGameplayAttributeData CarnageHasNoMaximum;
	ATTRIBUTE_ACCESSORS(UCataclysmClassResourceAttributeSet, CarnageHasNoMaximum)

	static TArray<FGameplayAttribute> GetAllAttributes();

	/** The three rates above, without the pool. For a caller that wants to ask
	 *  whether this character has any way of moving Fervour at all. */
	static TArray<FGameplayAttribute> GetRateAttributes();

protected:
	UFUNCTION() void OnRep_ClassResource(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxClassResource(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourFromDamage(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourFromCost(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourLostToHealing(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_AddedHealthCost(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_AddedHealthCostOfCurrent(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_DeferredHealthCostShare(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealthOwed(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealthDebtDelayExtension(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealthDebtClearedOnlyByAKill(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourLossSuppressed(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourPerSecond(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourPerEnemyInReach(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourDecayPerSecond(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourDecayGraceMetres(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealthRestoredOnKill(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_IncreasedDamageBoughtPerExtraEnemyHit(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourPerEnemyHit(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealthRestoredOnKillAtNoCost(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourOnEnemyDeathNearby(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourPerCast(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_HealthCostSuppressed(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ManaPoolBecomesHealth(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_DamageToBleedingOnLowHealth(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_DamageToBleedingWindow(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_UnpayableHealthCostBecomesDebt(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_DebtClearedOnDroppingLow(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourOnDroppingLow(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourFromMinions(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_FervourOnMinionDeath(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_CarnageFromDamageTaken(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_CarnageHasNoMaximum(const FGameplayAttributeData& OldValue);

private:
	friend struct FCataclysmFervourSource;

	/** Writes every per-second sum waiting, and empties them. */
	void FlushFervourSums(double Now, float Held);

	/** Set by `FCataclysmFervourSource` for the length of a change; mutable because the guard is given a const set. */
	mutable const TCHAR* FervourSource = nullptr;
	mutable bool bFervourSourcePerSecond = false;

	/** The per-second changes summed by source since `FervourSumsSince`, in world seconds; below nought when none are. */
	TMap<FString, float> FervourSums;
	double FervourSumsSince = -1.0;
};

/**
 * NAMES THE SOURCE OF EVERY CHANGE TO THE POOL MADE WHILE IT LIVES, for the Fervour log
 * (`UCataclysmClassResourceAttributeSet::PostAttributeChange`). The Saboteur rework, slice (a), 2026-12-02.
 *
 * THE OUTERMOST NAME WINS: a guard made while another is alive names nothing, so `RaisePool` called from a source that
 * names itself keeps the caller's name, and names itself only for a caller that names nothing. A guard for an ability
 * system with no class resource set does nothing. `tools/tests/test_fervour_log_sources.py` fails on a function that
 * writes the pool and makes no guard.
 */
struct CATACLYSM_API FCataclysmFervourSource
{
	FCataclysmFervourSource(const UAbilitySystemComponent* AbilitySystem, const TCHAR* Name, bool bPerSecond = false);
	~FCataclysmFervourSource();
	FCataclysmFervourSource(const FCataclysmFervourSource&) = delete;
	FCataclysmFervourSource& operator=(const FCataclysmFervourSource&) = delete;

private:
	const UCataclysmClassResourceAttributeSet* Named = nullptr;
};
