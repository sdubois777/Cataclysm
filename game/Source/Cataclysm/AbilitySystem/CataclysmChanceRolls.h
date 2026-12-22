// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * TWO DRAWBACKS THAT CHANGE THE CHANCE ROLLS MADE FOR A HIT. The new-code drawbacks' slice 5, 2026-12-18.
 *
 * - D2-4, "Non-critical hits cannot inflict ailments": `HitMayInflictAilments`, asked at every place a hit of the
 *   holder's applies an ailment of the ailment table (stun included).
 * - D2-5, "Chance rolls on your hits are made twice and the worse result kept": `WorseOfTwo`, given the first draw of
 *   every chance roll a hit of the holder's makes.
 *
 * WHAT COUNTS AS "A HIT OF YOURS", ruled by the coordinating session on 2026-12-18 (questions Q6, Q7, R1-R3 of the
 * slice's plan): a blow the holder deals, however it applies the ailment or makes the roll. Not a damage over time
 * tick, a ground zone's sweep, a minion's or thrall's blow, an effect of a death or a timer, or the enemy's or the
 * dungeon's own roll against the hit (evasion, block, Holy Repercussions). Nor a blow returned for a blow taken, but for
 * the retaliation of a holder of the Masochist's Reciprocity, which strikes "as your own hits do" (the owner's edit of
 * 2026-12-21). An enchantment row counts when its event is
 * `hit_dealt`, `first_hit_dealt`, `critical_strike` or `striking_a_boss` and the wearer dealt the blow.
 *
 * NEITHER DECIDES WHICH ROLL IS A HIT'S. The caller does, by passing the holder or passing null. A null actor is
 * never held to either rule, which is how every roll outside the ruling stays as it was.
 */
namespace CataclysmChanceRolls
{
	/** `non_critical_hits_inflict_no_ailments`, a flag with no gameplay attribute. */
	CATACLYSM_API extern const TCHAR* const NonCriticalHitsInflictNoAilmentsStat;

	/** `hit_chance_rolls_twice_worse_kept`, a flag with no gameplay attribute. */
	CATACLYSM_API extern const TCHAR* const HitChanceRollsTwiceWorseKeptStat;

	/**
	 * Whether a hit of `Attacker`'s may apply an ailment: always when it was a critical strike, and otherwise only when
	 * the attacker does not hold `non_critical_hits_inflict_no_ailments`. True for a null attacker.
	 */
	CATACLYSM_API bool HitMayInflictAilments(const AActor* Attacker, bool bCritical);

	/** Whether `Roller` holds `hit_chance_rolls_twice_worse_kept`. False for a null roller. */
	CATACLYSM_API bool RollsTwiceWorseKept(const AActor* Roller);

	/**
	 * The draw a chance roll keeps, given its first draw (0 to 100, the site's own pin or random).
	 *
	 * `FirstRoll` unchanged unless `Roller` holds `hit_chance_rolls_twice_worse_kept`. Then a second draw is made,
	 * pinned by the console variable `Cataclysm.SecondRoll` when it is 0 or more, and the worse of the two for the
	 * roller is kept.
	 *
	 * WORSE IS THE HIGHER DRAW WHEN SUCCESS IS GOOD FOR THE ROLLER, because every chance roll on a hit succeeds when
	 * its draw is BELOW the chance (checked at each caller, 2026-12-18). When success is bad for the roller -- a use
	 * that deals no damage or hits its own user, an ailment a row puts on the wearer -- worse is the LOWER draw, which
	 * makes the bad outcome likelier. The coordinating session's ruling R1: "worse" means worse for you, one rule.
	 */
	CATACLYSM_API float WorseOfTwo(const AActor* Roller, float FirstRoll, bool bSuccessIsGoodForTheRoller = true);
}
