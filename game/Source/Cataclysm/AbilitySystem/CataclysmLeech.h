// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmLeech.generated.h"

class AActor;
class UAbilitySystemComponent;
class UCataclysmAbilitySystemComponent;

/** Which of the three pools a leech payment fills. */
UENUM()
enum class ECataclysmLeechPool : uint8
{
	Health,
	Mana,
	EnergyShield,
};

/**
 * One hit's worth of leech, still being paid out.
 *
 * ONE OF THESE PER HIT, NOT ONE PER CHARACTER, because the design says so:
 * "Leech from several hits runs at the same time. Each hit starts its own
 * 3-second payout. A character hitting continuously therefore reaches a steady
 * state of roughly three hits' worth of leech in flight." The 3 seconds are
 * the default: a payment takes longer under `leech_payout_rate`, which
 * `UCataclysmLeech::PayoutSecondsFor` reads where it is made (#1618).
 */
USTRUCT()
struct CATACLYSM_API FCataclysmLeechPayment
{
	GENERATED_BODY()

	/** Which pool it fills. */
	UPROPERTY()
	ECataclysmLeechPool Pool = ECataclysmLeechPool::Health;

	/** How much is still owed. */
	UPROPERTY()
	float Remaining = 0.0f;

	/** How many seconds are left to pay it over. */
	UPROPERTY()
	float SecondsLeft = 0.0f;
};

/**
 * Leech: what a hit gives back to whoever landed it.
 *
 * THE THREE LEECH AFFIXES DID NOTHING AT ALL UNTIL ISSUE #895. The `LifeLeech`,
 * `ManaLeech` and `EnergyShieldLeech` attributes existed, were clamped and were
 * replicated, and no code in the project read any of them. `Stat_Flat_life_leech`
 * reached its attribute and the other two were dropped before they got that far,
 * and all three were worth nothing either way.
 *
 * THE DESIGN STATES EVERY RULE, at docs/Cataclysm_GDD_v2.md, Leech:
 *
 *   **A percentage of the damage actually dealt.** "A character with 3% life
 *   leech who lands a hit for 400 damage leeches 12 health. It is the damage the
 *   target really took, after its resistances, armour and block, not the damage
 *   the attack would have done to nothing."
 *
 *   **Overkill does not count.** "An enemy with 25 health left, hit for 400,
 *   contributes 25 to the leech calculation and not 400." That cap is already in
 *   the hit result: UCataclysmDamageCalculation::Resolve writes DealtToHealth as
 *   the smaller of the damage and the target's remaining health, and caps what a
 *   shield absorbed at the shield. So the three figures it reports are already
 *   what this needs, and nothing here has to cap anything again.
 *
 *   **Paid out over 3 seconds rather than at once.** "Instant leech makes a
 *   character that is winning unkillable and does nothing for one that is
 *   losing, because the recovery arrives only as fast as the damage does."
 *
 * WHERE THE SHAPE COMES FROM. The design records it: Last Epoch pays leech over a
 * fixed 3-second period and excludes overkill, and this is that model. Path of
 * Exile instead caps each instance at 10% of maximum life and the total rate at
 * 20% per second; the simpler of the two was taken deliberately.
 *
 * PAID ON THE SAME TIMER AS REGENERATION, every quarter second, from
 * ACataclysmCharacterBase. A pool coming back is not an event a player should
 * see land, and a bar that jumps once a second reads as broken.
 */
UCLASS()
class CATACLYSM_API UCataclysmLeech : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Seconds a hit's leech takes to arrive in full.
	 *
	 * FROM THE DESIGN, WHICH ALSO SAYS IT IS EXPECTED TO MOVE: "Both numbers are
	 * a starting point and expected to move. The 3-second period and the affix
	 * values are tuned against real play."
	 */
	static constexpr float PayoutSeconds = 3.0f;

	/**
	 * `leech_payout_rate`: how fast a payment of leech arrives, as a percent of normal. Ruled 2026-10-07 for the row
	 * then worded "50% less tick rate for your leech effects", which reads "Your leech pays out 50% more slowly" since
	 * #1618. Leech has no ticks, so the sentence was read as the pay-out taking longer: the same total, over
	 * `PayoutSeconds` times 100 and divided by this rate. A `more` of -50 is a rate of 50 and a pay-out of 6 seconds.
	 *
	 * NO GAMEPLAY ATTRIBUTE. Asked with no tags by `PayoutSecondsFor` when a payment is made, and based at
	 * `NormalPayoutRate` by `UCataclysmPlayerClassStats::EngineSuppliedBases`. A payment already running keeps the
	 * time it was made with.
	 */
	static const TCHAR* PayoutRateStat;

	/** `PayoutRateStat`'s base: a payment arrives over `PayoutSeconds`. */
	static constexpr float NormalPayoutRate = 100.0f;

	/**
	 * The lowest rate `PayoutSecondsFor` uses, so no sum of rows makes a payment that never arrives. A tenth of
	 * normal: ten times `PayoutSeconds`, which is 30 seconds. A judgement by the writing session.
	 */
	static constexpr float SlowestPayoutRate = 10.0f;

	/**
	 * Seconds a payment made now by this character takes to arrive in full: `PayoutSeconds` for a character with
	 * nothing recorded for `PayoutRateStat`, and for an ability system that is not this project's.
	 */
	static float PayoutSecondsFor(const UAbilitySystemComponent* Leecher);

	/**
	 * What a hit leeches, given the damage the target really took.
	 *
	 * @param DamageTaken   after mitigation and already capped at what the
	 *                      target had, which is what the hit result reports
	 * @param LeechPercent  the attacker's figure for one of the three pools
	 */
	static float AmountFrom(float DamageTaken, float LeechPercent);

	/**
	 * How much of one payment arrives in a step of this length.
	 *
	 * LINEAR, AND THE LAST STEP PAYS WHATEVER IS LEFT. Paying a fixed fraction
	 * per step would leave a shrinking remainder that never reaches zero, so a
	 * step at least as long as the time left pays the whole balance.
	 */
	static float PaidInStep(const FCataclysmLeechPayment& Payment,
							float SecondsInStep);

	/**
	 * Start a payout on the attacker for a hit that took this much.
	 *
	 * NOTHING FOR A HIT THAT TOOK NOTHING, so an evaded hit, a hit a shield and
	 * armour stopped completely, and a hit on a target already at zero all leech
	 * nothing.
	 *
	 * ONE PAYMENT PER POOL THE ATTACKER LEECHES INTO, and none for a pool whose
	 * leech is zero, which is every pool for almost every character.
	 *
	 * `SkillTags` ARE THE TAGS OF THE SKILL THAT DEALT THE HIT, and each leech stat is asked with them, so a row
	 * giving leech to one kind of skill reaches only that kind. Issue #947. Required and not defaulted, so a new
	 * caller has to say which skill it is speaking for; a caller with no skill passes an empty container.
	 *
	 * `Overkill` IS WHAT A HIT THAT KILLED DEALT PAST THE LIFE ITS TARGET HAD LEFT, and nothing leeches it but
	 * `OverkillLeechedStat`. Nought from every blow that is not such a hit.
	 *
	 * `SkillsOwnPercent` IS THE LIFE LEECH THE SKILL ITSELF STATES, its row's `LifeLeech` (the Void Fist's Rip Away,
	 * 2026-12-21): paid with the character's own in one payment, and multiplied by whatever multiplies the character's
	 * life leech for this hit, as Iron Will's share is. Nought from every other skill and from a tick.
	 */
	static void NoteHit(UAbilitySystemComponent* Attacker, float DamageTaken,
						const FGameplayTagContainer& SkillTags, float Overkill = 0.0f, float SkillsOwnPercent = 0.0f);

	/**
	 * The stat naming what share of the health enemy hits took the character's next melee hit gives back, as a percentage:
	 * Flesh Craver's 25. "Your melee hits give back, as Life Leech, a quarter of the health enemy hits took from you since
	 * your last melee hit, counting only the last 5 seconds." The owner's Masochist tree edit of 2026-12-21.
	 */
	static const TCHAR* MeleeHitsReturnDamageTakenStat;

	/** How far back Flesh Craver counts, in seconds. */
	static constexpr float DamageReturnedWithinSeconds = 5.0f;

	/** Record the health one hit of an enemy's took from this character, for `ReturnDamageTaken`. */
	static void NoteHealthTakenByAnEnemysHit(UCataclysmAbilitySystemComponent& Struck, float HealthTaken);

	/**
	 * A melee hit of this character's landed: owe it its share of what was recorded, as a payment of life leech over the
	 * leech's own time, and forget the record. Answers what is owed.
	 *
	 * THE SHARE IS THE SENTENCE'S, so what raises life leech does not raise it. A character whose life leech is taken away
	 * ("You have no health leech") is owed nothing, for this is life leech too. Both are judgements.
	 */
	static float ReturnDamageTaken(UAbilitySystemComponent* Attacker, const FGameplayTagContainer& SkillTags);

	/**
	 * Iron Will, the owner's Berserker tree edit of 2026-12-21: "20% of the damage your hits deal beyond an enemy's
	 * remaining life is leeched as life." The per cent of `NoteHit`'s `Overkill` paid as life leech.
	 *
	 * IT IS LIFE LEECH, SO WHAT MULTIPLIES LIFE LEECH MULTIPLIES IT: the increases, the more multipliers and the removals
	 * of the character's `life_leech` rows, as they stand for this hit. Eternal Hunger's "your life leech is doubled"
	 * doubles it, and Crimson Pact pays it, twice, for a critical strike alone. THE FLAT ROWS DO NOT: "+0.5% life leech"
	 * is a share of a hit's damage, not of this, and this row states its own. No gameplay attribute and no base.
	 */
	static constexpr const TCHAR* OverkillLeechedStat = TEXT("overkill_leeched_as_life_percent");

	/**
	 * Start a payout on a character whose retaliation took this much. Issue
	 * #1048.
	 *
	 * A SECOND WAY IN, BECAUSE A RETALIATION BLOW LEECHES NOTHING BY ITSELF: it is
	 * marked `FCataclysmHitDelivery::bCannotLeech`, so `NoteHit` above is never
	 * asked for it.
	 *
	 * THE MASOCHIST'S FEEDING WOUND BUYS THE EXCEPTION: "Your life leech applies
	 * to your retaliation damage as well as to your attacks." This is only
	 * called when that option's flag is set, so nobody else is changed.
	 *
	 * LIFE LEECH ONLY, WHERE `NoteHit` READS ALL THREE. The node names life
	 * leech and nothing else; mana leech and energy shield leech stay on attacks
	 * alone. That is the whole difference between the two functions, and it is
	 * why this is not an argument to `NoteHit`.
	 *
	 * NOTHING FOR RETALIATION THAT TOOK NOTHING, so a character with none of the
	 * stat, and one whose target was already at zero health, both leech nothing.
	 * The caller passes what was ACTUALLY taken off the targets rather than what
	 * was sent, which is what keeps the design's rule that "overkill does not
	 * count" true here as well.
	 *
	 * @param bCritical  whether critical strikes took it, which only the retaliation of a holder of the Masochist's
	 *                   Reciprocity makes (2026-12-21). For a row that asks, as Crimson Pact's do.
	 */
	static void NoteRetaliation(UAbilitySystemComponent* Retaliator,
								float DamageDealt, bool bCritical = false);

	/**
	 * A minion's or a thrall's blow took this much from its target: its commander leeches the share its
	 * `minion_damage_leeched_to_you_percent` names, as health, paid over the commander's own leech time as a life leech
	 * payment is. Shared Leech, "At 8 points: 1% of the damage your minions deal is leeched to you as health", the Death
	 * trees' slice C6d2 (2026-11-25). Nothing for a dealer that answers to nobody, or a commander with no such row.
	 * Called beside `NoteHit` with the same figure, what got through, so overkill does not count here either.
	 *
	 * AND THE DEALER ITSELF leeches its commander's `MinionLifeLeechStat` share, paid over its own leech time.
	 *
	 * AND UNDER CONDUIT THE COMMANDER'S OWN LEECH, PAID TO THE DEALER, never to the commander. The project owner's ruling
	 * of 2026-12-20: "Leech is also an on hit effect, but it shouldn't heal you, it should heal your minions." The
	 * commander's `life_leech` joins the dealer's health payment; its `energy_shield_leech` is paid into the dealer's
	 * energy shield when the dealer has one and into nothing otherwise; its `mana_leech` pays nothing, a minion having no
	 * mana. Asked with the dealer's tags and what the blow physically is (`UCataclysmCombatEvents::FollowerBlowTags`,
	 * `bArea` for an area blow). The blow still carries the no-leech tag, so the commander is never paid by it.
	 */
	static void NoteMinionHit(UAbilitySystemComponent* Dealer, float DamageTaken, bool bArea = false);

	/** The stat Shared Leech states: the per cent of a minion's damage its commander leeches as health. */
	static constexpr const TCHAR* MinionDamageLeechedStat = TEXT("minion_damage_leeched_to_you_percent");

	/**
	 * The minion life leech affix: the per cent of a minion's or a thrall's damage dealt that THE MINION leeches as its
	 * own health, from its commander's rows. Paid by `NoteMinionHit` beside Shared Leech. "Minions leech N% of the damage
	 * of their own attacks as life" (minion gear step 2, 2026-12-19).
	 */
	static constexpr const TCHAR* MinionLifeLeechStat = TEXT("minion_life_leech");

	/**
	 * Pay one step of every outstanding payment into its pool.
	 *
	 * NOTHING FOR THE DEAD, and nothing when a pool is already full, both for
	 * the same reasons UCataclysmRegeneration::ApplyStep gives.
	 */
	static void PayOutStep(AActor* Character, float SecondsInStep);
};
