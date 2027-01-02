"""What a drop is: which of the eight rarities it rolls.

A dungeon produces items and nothing decided what they were. This is the first
part of issue #44.

WHAT THIS DOES NOT DECIDE. Which affixes a drop rolls beyond their count, what
upgrade level it arrives at beyond the floor its own rarity forces, and which
of a tier's crafting materials a material drop is. Those are the later parts of
#44.

THE ROLL IS A CASCADE FROM THE RAREST DOWN, which is what the genre does. Path of
Exile "rolls for rare, then magic, and any remaining items will drop normal", and
Diablo 2 checks hierarchically with a fallback when the quality it rolled is not
available. Magic find multiplies the chance at each step rather than changing the
outcome, which is what Path of Exile states plainly: +100% increased item rarity
gives "twice as many magic items, twice as many rares and twice as many uniques".

THE RARITY IS ROLLED FIRST AND THE CONTENTS FOLLOW FROM IT. Asked by the project
owner on 2026-08-18: "Gear drops, rolls for rarity, then picks however many
affixes/enchantments based on that?" That is right, and it is also the only
workable order. `affixes.rarity_of` names a rarity from the enchantment count
alone once there is one, so rolling the two counts independently would give an
enchanted piece too few affixes, or a piece with neither, most of the time. Rolling the rarity
and reading `affixes.RARITY_COMPOSITION` for its contents cannot.

It does not conflict with rarity being computed rather than stored. An ITEM still
carries no rarity field; the generator uses the label as a step and stores only
the contents, and `affixes.rarity_of` recovers the same label from them.

EVERY RARITY DROPS AT EVERY DIFFICULTY TIER, AND THE TIER DECIDES HOW LIKELY
RATHER THAN WHETHER. `docs/Cataclysm_GDD_v2.md` uses the difficulty tier as a
gate three times over -- gear rarity, the best upgrade stone that can drop, and
how many damage types a weapon rolls -- and `affixes.max_affix_tier_on_a_drop`
gates affix tiers at tier plus one. Gear rarity used to be a fourth hard gate of
the same shape. It is not any more: the project owner played it on 2026-08-23 and
found difficulty tier 1 could drop only Everyday and Quality items.

WHAT REPLACED IT. `highest_unpenalised_rarity` is still the tier plus one, and a
rarity above it is divided by `RARITY_PENALTY_ABOVE_THE_TIER` once per rung.
Nothing is forbidden and depth still matters: at tier 1 a Cataclysmic arrives
about one drop in 935 million and at tier 8 one in 25,531. Diablo II has the same
shape, with no hard gate on item quality and a much reduced chance instead. The
affix tier gate IS still hard; only gear rarity changed.

A HARD CAP CAME BACK ON 2026-11-24 AND WENT AGAIN ON 2026-12-16. The owner found
Cataclysmic pieces at +10 at tier 1 and ruled a cap two rungs above the reach
(issue #2853). On 2026-12-16 the owner reversed it, the chosen option "Rarity
drops, strength by tier (Recommended)": any rarity drops at any tier again, and
what made those pieces too strong -- arriving at their rarity's upgrade gate --
now follows the tier instead (`arrival_gear_level`). The same day the owner asked
for a tier 1 Legendary about once in 8 to 10 dungeons and for Mythical and above to
be extremely rare there, so a rarity above the tier's best is divided again,
`RARITY_PENALTY_ABOVE_THE_TIERS_BEST` per rung.

THREE THINGS DECIDE A DROP WEIGHT, AND `drop_weight` APPLIES THEM IN ORDER: the
per-tier shape, magic find, and that penalty. Each is a multiplication by one at
difficulty tier 8 with no magic find, so the Gear Rarity sheet of
`docs/All_Things_Cataclysm.xlsx` describes tier 8 exactly and every deeper figure
is worked out from it. `RARITY_DROP_WEIGHT` below mirrors that sheet the way
every other sheet is mirrored into this package.

MAGIC FIND HAS DIMINISHING RETURNS AND THIS FILE USED TO SAY IT DID NOT. Diablo
II has them per rarity and weaker the rarer the tier -- uniques (MF*250)/(MF+250),
sets (MF*500)/(MF+500), rares (MF*600)/(MF+600). This module said "saturating at
1 is the only ceiling, and whether that is enough is a question for play". It was
not enough: a Boss carries +300% magic find, that saturation removed every rarity
below whichever rung reached certainty, and a tier 8 Boss dropped Masterful 97.6%
of the time and nothing under it. Issue #890. Magic find now multiplies weights
rather than cascade steps, and passes through `MAGIC_FIND_CEILING` first.

CRAFTING MATERIALS FOLLOWED ON 2026-11-02, issue #891. Their tier roll kept the
saturating rule after #890 and a Cataclysm Boss dropped no Common materials at
all. They now use the same mechanism with their own exponent,
`MATERIAL_MAGIC_FIND_REACH`, so no cascade in this file multiplies a step chance
by magic find any more.

Sources: Drop rate, PoE Wiki, https://www.poewiki.net/wiki/Drop_rate ; Rarity,
PoE Wiki, https://www.poewiki.net/wiki/Rarity ; Magic find diminishing returns,
Diablo Wiki, https://diablo2.diablowiki.net/Magic_find_diminishing_returns .
"""

from __future__ import annotations

import dataclasses
import math

from . import affixes as af
from . import player_power

#: How far above the difficulty tier's own rarity a drop rolls without penalty.
#:
#: THE SAME ONE-ABOVE THE AFFIX TIER GATE USES, and for the reason the project
#: owner gave for that one in issue #241: with the ceiling sitting exactly on the
#: tier, the best thing a dungeon can produce is something the player can already
#: make, so the only reason to run one is quantity.
#:
#: IT USED TO BE A HARD CAP AND IS NOW WHERE A PENALTY STARTS. The project owner
#: played the capped version on 2026-08-23 and said it was too strict: at
#: difficulty tier 1 only Everyday and Quality could drop at all. Rarities above it
#: now drop, made rarer by `RARITY_PENALTY_ABOVE_THE_TIER`. A cap two rungs higher,
#: ruled on 2026-11-24, was reversed by the owner on 2026-12-16.
DROP_RARITIES_ABOVE_DIFFICULTY = 1

#: What a rarity's weight is divided by for each rung it sits above the tier's
#: own reach.
#:
#: EVERY RARITY DROPS AT EVERY DIFFICULTY TIER, what the project owner asked for
#: on 2026-08-23 and again on 2026-12-16, when the owner reversed the hard cap of
#: 2026-11-24 (issue #2853): "Rarity drops, strength by tier (Recommended)", and
#: "base drop rates across all rarities, and then scale them by tier towards the
#: more rare end". This penalty is that scaling. Nothing is forbidden; a
#: Cataclysmic at tier 1 is divided by 2 six times over.
#:
#: DIABLO II'S SHAPE, AND THE RESEARCH FOR #886 IS WHERE IT CAME FROM. It has no
#: hard gate on quality either: its chance improves by
#: `(MonsterLevel - ItemLevel) / Divisor`, so a shallow monster can produce a
#: high-level unique at a much reduced chance rather than never. `docs/DECISIONS.md`
#: carries the sources.
#:
#: 2 RATHER THAN SOMETHING STEEPER, chosen by the project owner from measured
#: candidates on 2026-08-23. On 2026-12-16 the owner kept it for every rarity a
#: tier could drop under the old cap ("Keep tiers 2-4, cut above (Recommended)"),
#: and the rarities above the tier's best pay `RARITY_PENALTY_ABOVE_THE_TIERS_BEST`
#: as well. At tier 1, with no magic find, Superb is one drop in 19, Legendary one
#: in 7,481 and Cataclysmic one in 935 million. A Cataclysmic there arrives at +0
#: (`arrival_gear_level`), not +10.
#:
#: IT IS ZERO STEPS AT TIERS 7 AND 8, so both are a division by one and every
#: figure the 2026-08-18 decision set survives untouched.
RARITY_PENALTY_ABOVE_THE_TIER = 2.0

#: How many rungs above the tier's own reach `tier_best_rarity` sits.
#:
#: IT WAS A HARD CAP AND IS NOT ONE NOW. The owner ruled on 2026-11-24 (issue
#: #2853, "Hard cap by tier") that nothing above rarity number tier + 3 could drop,
#: after Cataclysmic pieces arrived at tier 1 at +10. The owner reversed that on
#: 2026-12-16 ("Rarity drops, strength by tier (Recommended)"): any rarity drops at
#: any tier, and the upgrade level it arrives at follows the tier, not the rarity.
#:
#: THE RARITY IT NAMES STILL DOES THREE JOBS: the rarity of a placed Boss's
#: guaranteed items and of the Cataclysm boss's hoard, the Cataclysm Boss's piece
#: one tier up, and -- since 2026-12-16 -- the arrival ceiling: no drop arrives
#: above this rarity's upgrade gate (`arrival_gear_level`). Rule C of the
#: coordinating session's ruling of 2026-12-16, chosen because it changes the
#: arrival level of no drop that could drop under the cap.
BEST_RARITY_ABOVE_THE_REACH = 2

#: What a rarity's weight is divided by for each rung it sits above the tier's
#: best rarity (`tier_best_rarity`), ON TOP OF `RARITY_PENALTY_ABOVE_THE_TIER`.
#:
#: THE PROJECT OWNER, 2026-12-16, verbatim: "we shouldn't be giving them a
#: legendary in most dungeons on t1. I was thinking maybe 1 in every 8-10
#: dungeons for legendary", and "I want mythical and above to be extremely rare in
#: t1. It's ok if players almost never see them". The owner then chose "Keep tiers
#: 2-4, cut above (Recommended)": every rarity at or below the tier's best keeps
#: the chances it had under the cap of 2026-11-24, and only the rarities that cap
#: forbade pay this.
#:
#: WHY THE CHANCES AT OR BELOW THE BEST DO NOT MOVE. The cascade's step chance at
#: a rung is its weight over the weight at or below it, and this divisor touches no
#: weight at or below the best. So those step chances are exactly the capped ones;
#: their shares are the capped shares times one minus the small share above the
#: best (at tier 1 with no magic find, 0.0136%).
#:
#: 5 IS THE ROUNDED SOLVE OF 5.17, which puts a tier 1 Legendary at one in 9.0
#: Outposts in play: the model's expected drops scaled by 1.5, the ratio of the
#: model's kills to the kills two of the owner's logs record. 5 gives about one in
#: 8.7. `docs/DECISIONS.md`, the entry of 2026-12-16, has the tables and the
#: limits of that correction. Mirrors `RarityPenaltyAboveTheTiersBest` in
#: `CataclysmDropRoll.h`.
RARITY_PENALTY_ABOVE_THE_TIERS_BEST = 5.0

#: How heavily each rarity is weighted on a drop, mirroring the Drop Weight
#: column of the Gear Rarity sheet in `docs/All_Things_Cataclysm.xlsx`.
#:
#: THE WORKBOOK IS AUTHORITATIVE, as it is for every other stored value in this
#: package; `tools/tests/test_loot_sheet_matches_the_model.py` fails when the two
#: disagree, and the fix is to change this table rather than the sheet.
#:
#: WHAT A WEIGHT MEANS. Its share of every reachable rarity's weight.
#:
#: THE LADDER FALLS IN TWO SEGMENTS, SPLIT WHERE THE DESIGN SPLITS IT. The four
#: lower rarities carry only regular affixes; the four upper ones carry
#: enchantments and are gated on upgrade level. That is a real boundary rather
#: than another rung, so each half falls at its own rate with a step between them:
#:
#:     the four ordinary rarities   each 2.5 times rarer than the one below
#:     the enchantment boundary     a step of 8
#:     the four enchanted rarities  each 5 times rarer than the one below
#:
#: Which gives 15625, 6250, 2500, 1000 | 125, 25, 5, 1, summing to 25,531. So a
#: Cataclysmic drop is one in 25,531 with no magic find at difficulty tier 8.
#:
#: WHY NOT ONE RATIO FOR THE WHOLE LADDER, which was the simpler proposal. A
#: single ratio cannot make the top rare without dragging Masterful down with it:
#: aimed at one Cataclysmic in 20,000 it puts Masterful at one in 82, against one
#: in 26 here. **Masterful has to stay common**, because it is the top of the
#: ordinary ladder and `docs/Cataclysm_GDD_v2.md` fits its affix values against "a
#: full set of Masterful gear" -- and because crafting promotes a piece upward
#: from there, so it is the supply line rather than the destination.
#:
#: WHICH IS THE POINT THE WHOLE SHAPE RESTS ON: A DROP IS RAW MATERIAL. The design
#: says adding an affix promotes a piece and applying an enchantment promotes it
#: further, all the way to Cataclysmic. So crafting is the intended route to the
#: top of the ladder and a dropped Cataclysmic is a windfall, not the expected
#: way to own one. That is what makes one in 25,531 right rather than punishing.
#:
#: THE FLAT WEIGHTS THIS REPLACED were every rarity at 1, shipped as a first value
#: and flagged at the time as too generous -- one drop in eight was Cataclysmic.
#: The project owner set the shape on 2026-08-18 after rejecting one in 255 as
#: still too generous.
#:
#: THIS IS THE TABLE AT DIFFICULTY TIER 1, NOT AT EVERY TIER. Since issue #886 the
#: ordinary segment's fall ratio moves with the difficulty tier, so a deep player
#: mostly finds Masterful and Superb rather than Everyday and Quality. `drop_weight`
#: below is what does it and `ORDINARY_FALL_AT_TIER_ONE` is the 2.5 above, so this
#: table is what tier 1 uses unchanged. Nothing about the sheet changed and nothing
#: here is a second copy of a per-tier number: the deeper tiers are worked out.
RARITY_DROP_WEIGHT: dict[str, float] = {
    "Everyday":    15625.0,
    "Quality":      6250.0,
    "Superb":       2500.0,
    "Masterful":    1000.0,
    "Legendary":     125.0,
    "Mythical":       25.0,
    "Ascendant":       5.0,
    "Cataclysmic":     1.0,
}

#: The residue at which crafting an item starts costing real in-game days.
#:
#: Stated in section VI of `docs/Cataclysm_GDD_v2.md`, whose table reads "100+ |
#: Critical Time Penalty kicks in -- crafting costs real in-game days", and whose
#: formula puts the days at `CR / 100` rounded down.
#:
#: IT IS NOT A CEILING ON WHAT A DROP MAY CARRY, and treating it as one was wrong
#: twice before the project owner corrected it. Every rarity above Quality can
#: arrive past it, which is what makes a good item expensive to improve.
CRITICAL_RESIDUE = 100.0

#: The residue an item of each rarity carries when it drops, as a band it rolls
#: inside. Mirrors the two Residue On Drop columns of the Gear Rarity sheet.
#:
#: A DROPPED ITEM CARRYING RESIDUE IS A CHANGE THE PROJECT OWNER MADE ON
#: 2026-08-18, and `docs/Cataclysm_GDD_v2.md` was rewritten to match. Before it,
#: the design said residue came from crafting alone -- "every modification made to
#: an item adds Cataclysmic Residue" -- so a freshly dropped item had none.
#:
#: RESIDUE IS A COST AND NEVER A BENEFIT. The design is emphatic: "Worn Residue
#: grants nothing. It is not a resource and it does not make the character
#: stronger." So a better item is more expensive to improve and brings its wearer
#: nearer to being hunted by a corrupted copy of itself. It does not make the item
#: better, and that is the trade.
#:
#: THE TOP BAND IS THE PROJECT OWNER'S, stated on 2026-08-18: a Cataclysmic drop
#: carries between 300 and 500. Two earlier proposals, topping out at 50 and then
#: at 100, were both rejected as too safe. The rest of the ladder is that band
#: scaled by the rarity's position, so every rarity has a band of its own and even
#: the weakest drop carries some.
#:
#: WHAT 300 TO 500 ACTUALLY COSTS, by the design's own two formulas -- gold
#: multiplier `(CR / 50) + 1` and craft days `CR / 100` rounded down. A freshly
#: dropped Cataclysmic piece costs seven to eleven times the gold to craft and
#: three to five real in-game days per craft. That is heavy on purpose.
#:
#: WHY 100 IS NOT THE CEILING, though it is where crafting starts costing days.
#: The project owner's words on 2026-08-18: "The actual break point of residue is
#: the point where it triggers the corrupted dopple mechanic. Which we haven't
#: really decided yet." It was decided later the same day, and is worked out from
#: these bands: `residue.consumption_threshold` reads them. Issue #697.
RARITY_RESIDUE_BAND: dict[str, tuple[float, float]] = {
    "Everyday":    ( 38.0,  62.0),
    "Quality":     ( 75.0, 125.0),
    "Superb":      (112.0, 188.0),
    "Masterful":   (150.0, 250.0),
    "Legendary":   (188.0, 312.0),
    "Mythical":    (225.0, 375.0),
    "Ascendant":   (262.0, 438.0),
    "Cataclysmic": (300.0, 500.0),
}

#: The upgrade level a piece must be before it can be a given rarity.
#:
#: Stated in the rarity table of `docs/Cataclysm_GDD_v2.md` section VI and
#: implemented nowhere until now: Legendary needs +4, Mythical +6, Ascendant +8
#: and Cataclysmic +10. The lower four rarities have no gate.
#:
#: THIS IS A FLOOR ON A DROP, NOT A FILTER. A drop that rolls Legendary arrives at
#: +4 or better rather than being downgraded, which is what lets magic find do its
#: job at a low difficulty tier. Rolling the rarity first is what makes that
#: possible; deciding the upgrade level first would have fixed it before the
#: rarity was known.
RARITY_GEAR_LEVEL_GATE: dict[str, int] = {
    "Everyday":    0,
    "Quality":     0,
    "Superb":      0,
    "Masterful":   0,
    "Legendary":   4,
    "Mythical":    6,
    "Ascendant":   8,
    "Cataclysmic": 10,
}

#: How many rarities sit below the enchantment boundary. Everyday to Masterful.
#:
#: DERIVED FROM WHERE THE UPGRADE-LEVEL GATE STARTS rather than written twice.
#: `_check_the_ordinary_segment_is_where_the_gate_starts` holds the two together,
#: so giving Legendary a gate of 0 without meaning to fails rather than quietly
#: reshaping every drop in the game.
ORDINARY_RARITIES = 4

#: How fast the ordinary segment falls, at difficulty tier 1 and at the deepest.
#:
#: EACH ORDINARY RARITY IS THIS MANY TIMES COMMONER THAN THE ONE ABOVE IT. At 2.5,
#: which is what the project owner set on 2026-08-18, Everyday is 61% of drops and
#: Masterful 4%. Below 1.0 the segment inverts and Masterful is the commonest
#: thing that drops.
#:
#: WHY IT MOVES WITH THE DIFFICULTY TIER AT ALL. Issue #886. The project owner
#: played it on 2026-08-23 and reported that only Everyday and Quality items ever
#: drop and that it is uninteresting. Measured, it was worse than the report:
#: difficulty tiers 4 to 8 produced the SAME distribution to within a tenth of a
#: per cent, because the weights did not vary by tier and only the ceiling did.
#: Five of the eight tiers were the same game.
#:
#: THE SHAPE CAME FROM THE GENRE AND THE SOURCES ARE IN `docs/DECISIONS.md`.
#: Diablo II puts the depth term inside the same rarest-first cascade this file
#: uses -- its chance improves by `(MonsterLevel - ItemLevel) / Divisor` -- and
#: Path of Exile and Last Epoch move rarity by a multiplier the content carries.
#: None of the three keeps a hand-authored weight row per level, which is why this
#: is two numbers and a curve rather than eight rows.
#:
#: ONLY THE ORDINARY SEGMENT MOVES, AND THAT IS THE POINT. The four enchanted
#: rarities keep exactly the share of drops they have at tier 1: Legendary stays
#: one in 204 and Cataclysmic one in 25,531 at every tier that can reach them.
#: The project owner chose that on 2026-08-23 over letting them rise. The reason
#: is that the 2026-08-18 decision setting those rates was made deliberately, and
#: what #886 reported is that the BULK of drops is uninteresting -- not that the
#: top is too rare. `drop_weight` is where the pinning happens.
#:
#: WHAT 0.8 DOES AT THE DEEPEST TIER. Everyday 17%, Quality 22%, Superb 27%,
#: Masterful 34%. The bottom two fall from 86% of drops to 39%. Masterful being
#: the commonest thing a deep player finds is deliberate: it is the top of the
#: ordinary ladder, `docs/Cataclysm_GDD_v2.md` fits its affix values against "a
#: full set of Masterful gear", and crafting promotes a piece upward from there.
#:
#: DIFFICULTY TIER 1 IS UNCHANGED BY ALL OF THIS, by construction, because the
#: curve starts at the value the sheet already holds.
ORDINARY_FALL_AT_TIER_ONE = 2.5
ORDINARY_FALL_AT_DEEPEST = 0.8


def ordinary_fall_at(tier: int) -> float:
    """How fast the ordinary segment falls at a difficulty tier.

    GEOMETRIC BETWEEN THE TWO ENDS, not in equal steps, because the number is a
    ratio and halving a ratio twice is what "the same amount flatter" means for
    one. Linear was measured beside it and reaches the same place by a slightly
    later route; the difference is a few per cent in the middle tiers.
    """
    if not 1 <= tier <= af.DIFFICULTY_TIERS:
        raise ValueError(f"tier {tier} is outside 1 to {af.DIFFICULTY_TIERS}")

    span = af.DIFFICULTY_TIERS - 1
    return ORDINARY_FALL_AT_TIER_ONE * (
        ORDINARY_FALL_AT_DEEPEST / ORDINARY_FALL_AT_TIER_ONE
    ) ** ((tier - 1) / span)


def _ordinary_total(tier: int) -> float:
    """The ordinary segment's shaped weights added up at a difficulty tier.

    THE SHAPED WEIGHT AND NOT THE FINISHED ONE, so neither magic find nor the
    above-the-tier penalty is in it. This total exists to pin the enchanted
    rarities' share against the per-tier flattening and nothing else; folding
    either of the other two in would apply them to the enchanted rungs twice.
    """
    return sum(_shaped_weight(rarity_at_index(index), tier)
               for index in range(1, ORDINARY_RARITIES + 1))


#: How much of magic find's multiplier the top of the rarity ladder receives.
#:
#: MAGIC FIND MULTIPLIES A RARITY'S WEIGHT, NOT ITS STEP OF THE CASCADE, and this
#: is how much more of that multiplier the rarest rung gets than the commonest.
#: Everyday receives none of it and Cataclysmic receives the multiplier raised to
#: this power, with the rungs between spread evenly on the exponent.
#:
#: WHY IT MOVED OFF THE STEP CHANCES. Issue #890. Magic find used to multiply
#: each rung of the cascade, and a rung's chance stops at 1. Once a rung
#: saturated, every rarity below it became impossible and that rung took
#: everything reaching it. A Boss carries +300% magic find, so at difficulty tier
#: 8 it dropped Masterful 97.6% of the time and nothing at all below Masterful.
#: At tier 1 a Boss dropped Quality 100% of the time -- every item identical.
#:
#: THE SHAPE CANNOT DO THAT. Every weight stays above zero however large magic
#: find is, so no rarity can ever be eliminated and no rung can take everything.
#: That is a property of the arithmetic rather than of the numbers in it.
#:
#: DIABLO II SHIPPED THIS EXACT FAULT AND ITS FIX WAS DIFFERENT. Before patch
#: 1.11 it had no diminishing returns on magic find and all-unique drops were
#: possible; 1.11 added `MF * X / (MF + X)`. Measured here, copying that fixes
#: the collapse but makes a Boss WORSE at dropping the rarest items than it was:
#: Cataclysmic falls from 0.016% to 0.009%. Cutting the multiplier cuts it for
#: the rungs you want as well as the ones you do not. Path of Exile is the model
#: followed instead -- its item rarity never stops white items dropping.
#: `docs/DECISIONS.md` carries the sources.
#:
#: WHY 4, chosen by the project owner on 2026-08-23 from measured candidates. At
#: a tier 8 Boss it was the only one where the drop got better at EVERY rarity
#: than it was before: Everyday 3.0%, Superb 22.7%, Masterful 62.6%, Legendary
#: 2.01% against 1.95%, Cataclysmic 0.173% against 0.016%. Reach 3 gave a wider
#: spread but left Legendary rarer from a Boss than it used to be.
#:
#: THOSE FIGURES WERE MEASURED BEFORE `MAGIC_FIND_CEILING` EXISTED, and with the
#: ceiling gear no longer meets that criterion. Re-measured on 2026-11-02 with
#: the 400 ceiling, a tier 8 Boss at reach 4 drops Everyday 5.17%, Quality 11.4%,
#: Superb 25.3%, Masterful 55.9%, Legendary 1.44% AGAINST 1.95% before #890, and
#: Cataclysmic 0.064% against 0.016%. So Legendary is rarer from a Boss than it
#: was under the saturating rule. The ceiling was chosen after the reach, to keep
#: magic find from running away, and nobody re-measured the reach against it.
#: Whether the reach should move is a separate question and has not been asked;
#: this comment only stops quoting pre-ceiling figures as if they were current.
#:
#: IT IS NOT APPLIED TO CRAFTING MATERIALS, and that is deliberate rather than an
#: oversight. Their ladder is five rungs falling four times a step, so this same
#: exponent cancels most of their weight spread. They have their own exponent,
#: `MATERIAL_MAGIC_FIND_REACH` below, since issue #891.
MAGIC_FIND_REACH = 4.0

#: What magic find approaches however much of it a character carries.
#:
#: DIABLO II'S OTHER FIX, AND BOTH ARE NEEDED. Putting magic find on the weights
#: stops it wiping out a rarity, but on its own it runs away: raising a
#: multiplier to the fourth power means +400% made a Cataclysmic drop 77 times
#: likelier, where the project owner's note of 2026-08-18 expected about 5. The
#: magic find affix is 10 a utility slot, so a character who stacks it and fights
#: a Boss passes +400% without trying.
#:
#: SO IT PASSES THROUGH `mf * CEILING / (mf + CEILING)` FIRST, which is Diablo
#: II's shape for uniques with a larger ceiling. It approaches this figure and
#: never reaches it, so no amount of stacked magic find can take a Cataclysmic
#: drop past about one in 384 at difficulty tier 8.
#:
#: 400 RATHER THAN DIABLO II'S 250, chosen by the project owner on 2026-08-23
#: from measured candidates: it keeps magic find a strong choice for a character
#: built around it. A Boss at +300% carries an effective +171%, which makes a
#: Cataclysmic drop one in 1,569 against one in 6,250 before this change.
#:
#: IT APPLIES TO CRAFTING MATERIALS AS WELL, since issue #891: the material tier
#: roll uses the same mechanism and only its exponent differs. That is option 1
#: of the issue, "the same mechanism ... the exponent is the only thing to
#: choose", and the ceiling is the part of the mechanism that stops it running
#: away, which a material ladder needs as much as a gear one.
MAGIC_FIND_CEILING = 400.0

#: How much of magic find's multiplier the top of the MATERIAL tier ladder gets.
#:
#: THE SAME MECHANISM AS `MAGIC_FIND_REACH`, ON A DIFFERENT LADDER. Common
#: receives none of the multiplier and Extremely Rare receives the effective
#: figure raised to this power, with the three tiers between spread evenly on
#: the exponent. Magic find passes through `MAGIC_FIND_CEILING` first, as it
#: does for gear.
#:
#: WHAT IT REPLACED. Issue #891. The material roll multiplied each cascade step
#: by magic find and capped it at certainty, which is the rule #890 removed from
#: gear. The Uncommon rung is 64 of the 320 weight at or below it, so +500%
#: took it past certainty and a Cataclysm Boss dropped NO Common materials:
#: 0%, 65.22%, 26.09%, 6.93%, 1.76% from Common up.
#:
#: WHY NOT GEAR'S 4. The ladder is five rungs falling four times a step, so a
#: multiplier raised to the fourth power cancels most of the spread, and with
#: unlimited magic find it inverts it: Extremely Rare 29.8% of drops and Common
#: 12.2%.
#:
#: WHY 3. A RULING BY THE COORDINATING SESSION ON 2026-11-02, under the project
#: owner's delegation of unstated numbers. It is a judgement, not a derivation:
#:
#:   GEAR'S CRITERION CANNOT BE MET HERE. #890 chose its reach as the one where
#:   no rarity above the rung that had swallowed the drop got rarer. Here that
#:   rung is Uncommon, and Rare would have to stay at 26.09% from a Cataclysm
#:   Boss, and Rare is the middle of five rungs whose weights fall by one even
#:   ratio, which cannot exceed 20% of drops at any ratio at all.
#:
#:   SO IT IS READ AS "EVERY TIER THAT CAN BE HELD". Very Rare and Extremely Rare
#:   no rarer from any enemy than under the old rule needs a reach of at least
#:   2.49 (searched in steps of 0.01).
#:
#:   AND NO TIER MAY BECOME COMMONER THAN THE ONE BELOW IT AT ANY MAGIC FIND,
#:   which needs a reach under 3.445: the multiplier approaches 5 at the
#:   ceiling, and 5 ** (reach / 4) must stay under the step of four.
#:   `_check_no_material_tier_overtakes_the_one_below_it` enforces it on import.
#:
#:   3 IS THE ONLY WHOLE NUMBER BETWEEN THE TWO, gear's candidates were whole
#:   numbers, and of the values that hold both tiers it takes least from a hard
#:   enemy's Rare share.
#:
#: WHAT IT DOES, one material drop, Common up to Extremely Rare:
#:
#:     Herald, +150%          57.42%  24.96%  10.85%   4.72%   2.05%
#:     Boss, +300%            49.16%  25.99%  13.74%   7.26%   3.84%
#:     Cataclysm Boss, +500%  43.28%  26.02%  15.64%   9.41%   5.66%
#:     unlimited magic find   27.72%  23.17%  19.37%  16.19%  13.54%
#:
#: Every figure with no magic find is unchanged.
MATERIAL_MAGIC_FIND_REACH = 3.0


def effective_magic_find(magic_find: float = 0.0) -> float:
    """What magic find is worth after diminishing returns.

    Approaches `MAGIC_FIND_CEILING` and never reaches it, so stacking magic find
    always helps and never runs away. Diablo II's shape; see that constant.
    """
    if magic_find < 0.0:
        raise ValueError(
            f"magic find is {magic_find}; it is an added percentage with a "
            "baseline of zero and cannot be negative")
    if magic_find == 0.0:
        return 0.0

    return magic_find * MAGIC_FIND_CEILING / (magic_find + MAGIC_FIND_CEILING)


def magic_find_multiplier(rarity: str, magic_find: float = 0.0) -> float:
    """What magic find multiplies this rarity's drop weight by.

    ONE AT THE BOTTOM OF THE LADDER AND LARGEST AT THE TOP. Everyday's weight is
    never touched, which is what stops magic find scaling the floor away, and
    Cataclysmic's is multiplied by the effective figure raised to
    `MAGIC_FIND_REACH`.

    @param magic_find  an added percentage with a baseline of zero
    """
    effective = effective_magic_find(magic_find)
    if effective == 0.0:
        return 1.0

    rungs = len(af.RARITIES) - 1
    share = (rarity_index(rarity) - 1) / rungs * MAGIC_FIND_REACH
    return (1.0 + effective / 100.0) ** share


def _shaped_weight(rarity: str, tier: int) -> float:
    """The drop weight with the per-tier shape applied and nothing else.

    THE FIRST OF THREE STEPS, AND THE ONLY ONE THE PINNING MAY SEE. Magic find
    and the above-the-tier penalty are applied on top of this by `drop_weight`;
    keeping them out here is what stops the enchanted rarities receiving either
    of them twice, once directly and once through `_ordinary_total`.

    HOW THE TWO SEGMENTS MOVE, and they move differently on purpose. Issue #886:

        ORDINARY, Everyday to Masterful. Masterful is the anchor and never
        moves. Each rarity below it is multiplied by the fall ratio's own change
        raised to how far below Masterful it sits, so the whole segment flattens
        toward Masterful as the tier rises and inverts past a ratio of 1.

        ENCHANTED, Legendary to Cataclysmic. All four are scaled together by how
        much the ordinary segment shrank. That is what pins them: their share of
        every weight on the ladder comes out the same at every tier, so the
        rates the project owner set on 2026-08-18 survive untouched.

    WITHOUT THAT SECOND SCALING THE TOP WOULD RISE ON ITS OWN, and by a lot.
    Flattening the ordinary four takes the total weight from 25,531 down to
    2,952, so leaving the enchanted four at 125, 25, 5 and 1 would make a
    Cataclysmic drop one in 4,156 rather than one in 25,531. Measured, not
    reasoned: `sim/analyse_per_tier_rarity.py` prints both.
    """
    base = RARITY_DROP_WEIGHT[rarity]
    change = ordinary_fall_at(tier) / ORDINARY_FALL_AT_TIER_ONE
    index = rarity_index(rarity)

    if index <= ORDINARY_RARITIES:
        return base * change ** (ORDINARY_RARITIES - index)

    # At tier 1 the two totals are equal and this is a multiplication by one, so
    # the Gear Rarity sheet's own figures come straight through.
    at_tier_one = sum(RARITY_DROP_WEIGHT[rarity_at_index(rung)]
                      for rung in range(1, ORDINARY_RARITIES + 1))
    return base * _ordinary_total(tier) / at_tier_one


def drop_weight(rarity: str, tier: int, magic_find: float = 0.0) -> float:
    """How heavily a rarity is weighted on a drop at this difficulty tier.

    `RARITY_DROP_WEIGHT` is this at tier 1 with nothing else applied, and every
    deeper tier is worked out from it, so the sheet holds one number per rarity
    and no per-tier table exists anywhere.

    THREE THINGS IN ORDER, AND THE ORDER MATTERS:

        THE PER-TIER SHAPE, in `_shaped_weight` above. Issue #886.

        MAGIC FIND, which multiplies it, and multiplies the rarer rarities more.
        Issue #890. It used to multiply each rung of the CASCADE instead, which
        let a rung saturate and wipe out every rarity below it. See
        `MAGIC_FIND_REACH`.

        THE ABOVE-THE-TIER PENALTY, which divides it. Issue #886 again, after
        the project owner played it: every rarity now drops at every difficulty
        tier, and being far above the tier makes a rarity rarer rather than
        impossible. See `RARITY_PENALTY_ABOVE_THE_TIER`. The hard cap of
        2026-11-24 (issue #2853) was a zero here; the owner reversed it on
        2026-12-16.

    ALL THREE ARE MULTIPLICATIONS BY ONE AT DIFFICULTY TIER 8 WITH NO MAGIC
    FIND, which is why every figure the 2026-08-18 decision set survives.
    """
    if rarity not in RARITY_DROP_WEIGHT:
        raise ValueError(f"{rarity!r} is not a rarity; expected one of "
                         f"{list(af.RARITIES)}")

    return (_shaped_weight(rarity, tier)
            * magic_find_multiplier(rarity, magic_find)
            / penalty_above_the_tier(rarity, tier))


def rarity_index(rarity: str) -> int:
    """Where a rarity sits on the ladder. 1 is Everyday and 8 is Cataclysmic.

    One-based so it lines up with the difficulty tier directly: the design says
    gear rarity equals the difficulty tier, and there are eight of each.
    """
    if rarity not in af.RARITIES:
        raise ValueError(f"{rarity!r} is not a rarity; expected one of "
                         f"{list(af.RARITIES)}")
    return af.RARITIES.index(rarity) + 1


def rarity_at_index(index: int) -> str:
    """The rarity at a position on the ladder, 1 to 8."""
    if not 1 <= index <= len(af.RARITIES):
        raise ValueError(f"index {index} is outside 1 to {len(af.RARITIES)}")
    return af.RARITIES[index - 1]


def highest_unpenalised_rarity(tier: int) -> str:
    """The highest rarity a drop rolls at full weight at a difficulty tier.

    NOT A CAP, AND IT USED TO BE ONE. This function was `best_rarity_on_a_drop`
    and named the highest rarity a drop could roll at all; anything above it was
    impossible. The project owner played that on 2026-08-23 and said it was too
    strict, so every rarity now drops at every tier and this is where the penalty
    in `RARITY_PENALTY_ABOVE_THE_TIER` starts instead.

    Gear rarity equals the difficulty tier, plus the one-above that makes a drop
    worth reading, and it stops at Cataclysmic because there is nothing above it.
    So tiers 7 and 8 are both penalty-free the whole way up, the same way affix
    tiers 6, 7 and 8 all reach T7.
    """
    if not 1 <= tier <= af.DIFFICULTY_TIERS:
        raise ValueError(f"tier {tier} is outside 1 to {af.DIFFICULTY_TIERS}")
    return rarity_at_index(
        min(len(af.RARITIES), tier + DROP_RARITIES_ABOVE_DIFFICULTY))


def tier_best_rarity(tier: int) -> str:
    """The tier's best rarity: rarity number tier + 3. NOT A CAP ON WHAT DROPS.

    `BEST_RARITY_ABOVE_THE_REACH` rungs above `highest_unpenalised_rarity`,
    stopping at Cataclysmic. Tier 1 Masterful, tier 2 Legendary, tier 3 Mythical,
    tier 4 Ascendant, tiers 5 to 8 Cataclysmic.

    It was `highest_droppable_rarity`, the owner's hard cap of 2026-11-24 (issue
    #2853), until the owner reversed the cap on 2026-12-16. What it still decides:
    the rarity of a placed Boss's guaranteed items, the Cataclysm Boss's piece (the
    next tier's), and the arrival ceiling of `arrival_gear_level`.
    """
    reach = rarity_index(highest_unpenalised_rarity(tier))
    return rarity_at_index(min(len(af.RARITIES),
                               reach + BEST_RARITY_ABOVE_THE_REACH))


def cataclysm_boss_piece_rarity(tier: int) -> str:
    """The rarity of the one piece the Cataclysm Boss always drops beside its ordinary drops: the next tier's best.

    The owner's ruling of 2026-11-24 (issue #2853, comment 7150904221), chosen option verbatim: "The next tier's best
    (Recommended)". The next tier's best rarity, `tier_best_rarity(tier + 1)`, and Cataclysmic at the last tier: rarity
    number tier + 4, stopping at Cataclysmic. Tier 1 Legendary, tier 2 Mythical, tier 3 Ascendant, tiers 4 to 8
    Cataclysmic. Mirrors `UCataclysmDropRoll::CataclysmBossPieceRarity`.

    UNCHANGED BY THE REVERSAL OF THE CAP ON 2026-12-16, rarity and arrival level both: it arrives at its own rarity's
    upgrade gate, not at `arrival_gear_level`, by the coordinating session's ruling of that day. It is one piece a run.
    """
    if not 1 <= tier <= af.DIFFICULTY_TIERS:
        raise ValueError(f"tier {tier} is outside 1 to {af.DIFFICULTY_TIERS}")
    return tier_best_rarity(min(tier + 1, af.DIFFICULTY_TIERS))


def guaranteed_boss_drops(tier: int, floors: int, last_floor: bool) -> dict[str, int]:
    """The items a placed Boss always drops, by rarity, on top of its ordinary drop. Issue #3047.

    THE OWNER RULED IT ON 2026-12-02, verbatim "Yes, as proposed (Rec.)": "Bosses ... should also have
    improved/guaranteed drops. Nobody likes doing a hard fight and getting nothing for it." The proposal:

    - the Boss on a dungeon's last floor guarantees 2 + floor(floors / 10) items, 1 + floor(floors / 20) of them at the
      tier's best rarity (`tier_best_rarity`, the hard cap until 2026-12-16) and the rest one rung below it;
    - the Boss on an Elite floor that is not the last guarantees 1 item one rung below the best.

    So an Outpost dungeon of 5 to 10 floors gives 2 or 3 (1 at the best), a Bulwark of 15 to 25 gives 3 or 4 (1 or 2), a
    Sanctuary of 25 to 40 gives 4 to 6 (2 or 3), a Pillar dungeon of 40 to 60 gives 6 to 8 (3 or 4). Depth is the reward
    axis. Mirrors `UCataclysmDropSpawner::GuaranteedBossDrops`.
    """
    if not 1 <= tier <= af.DIFFICULTY_TIERS:
        raise ValueError(f"tier {tier} is outside 1 to {af.DIFFICULTY_TIERS}")
    best = tier_best_rarity(tier)
    below = rarity_at_index(max(1, rarity_index(best) - 1))
    if not last_floor:
        return {below: 1}
    total = 2 + max(0, floors) // 10
    at_best = min(total, 1 + max(0, floors) // 20)
    out = {best: at_best}
    if total > at_best:
        out[below] = out.get(below, 0) + total - at_best
    return out


def rungs_above_the_tier(rarity: str, tier: int) -> int:
    """How far above this tier's own reach a rarity sits. Zero at or below it."""
    return max(0, rarity_index(rarity)
               - rarity_index(highest_unpenalised_rarity(tier)))


def rungs_above_the_tiers_best(rarity: str, tier: int) -> int:
    """How far above this tier's best rarity (`tier_best_rarity`) a rarity sits. Zero at or below it."""
    return max(0, rarity_index(rarity) - rarity_index(tier_best_rarity(tier)))


def penalty_above_the_tier(rarity: str, tier: int) -> float:
    """What a rarity's weight is divided by at this difficulty tier.

    One at or below the tier's own reach, `RARITY_PENALTY_ABOVE_THE_TIER` once
    per rung above it, and `RARITY_PENALTY_ABOVE_THE_TIERS_BEST` once more per
    rung above the tier's best rarity (the owner, 2026-12-16). Never zero and
    never infinite, so nothing is ever forbidden.
    """
    return (RARITY_PENALTY_ABOVE_THE_TIER ** rungs_above_the_tier(rarity, tier)
            * RARITY_PENALTY_ABOVE_THE_TIERS_BEST ** rungs_above_the_tiers_best(rarity, tier))


def arrival_gear_level(rarity: str, tier: int) -> int:
    """The upgrade level a drop of this rarity arrives at, rolled at this tier: it follows the tier, not the rarity.

    THE OWNER'S RULING OF 2026-12-16, chosen option verbatim "Rarity drops, strength by tier (Recommended)": any rarity
    can drop at any tier, and the upgrade level it arrives at follows the tier, so a tier 1 Cataclysmic carries its
    extra enchantment slots and does not arrive at +10.

    THE RULE, the coordinating session's rule C of the same day: the smaller of the rarity's own gate and the gate of
    `tier_best_rarity(tier)`. So no drop that could drop under the hard cap of 2026-11-24 changes level; only the
    rarities that cap forbade arrive below their gate. `tier` is the tier the RARITY was rolled at, which is the next
    tier's on a Cow Level in the game (`UCataclysmDropRoll::RarityTierFor`).

        tier          Legendary  Mythical  Ascendant  Cataclysmic    (Everyday to Masterful: +0 everywhere)
        1                 0          0         0           0
        2                 4          4         4           4
        3                 4          6         6           6
        4                 4          6         8           8
        5 to 8            4          6         8          10

    A DROP CAN THEREFORE HOLD A RARITY ITS LEVEL DOES NOT REACH: a tier 1 Legendary at +0, where the design's rarity
    table says "Requires gear level 4+". That requirement is enforced only where an imprint makes a rarity, which is
    left as it is. Mirrors `UCataclysmDropRoll::ArrivalGearLevel`.
    """
    return min(gear_level_gate(rarity), gear_level_gate(tier_best_rarity(tier)))


def gear_level_gate(rarity: str) -> int:
    """The upgrade level a piece must reach before it can be this rarity."""
    if rarity not in RARITY_GEAR_LEVEL_GATE:
        raise ValueError(f"{rarity!r} is not a rarity; expected one of "
                         f"{list(af.RARITIES)}")
    return RARITY_GEAR_LEVEL_GATE[rarity]


def residue_band(rarity: str) -> tuple[float, float]:
    """The lowest and highest residue a drop of this rarity can carry."""
    if rarity not in RARITY_RESIDUE_BAND:
        raise ValueError(f"{rarity!r} is not a rarity; expected one of "
                         f"{list(af.RARITIES)}")
    return RARITY_RESIDUE_BAND[rarity]


def roll_residue(rarity: str, rng) -> float:
    """The residue one drop of this rarity arrives with.

    Uniform inside the band and a whole number of points, because residue is
    counted in points everywhere else: the craft day penalty is `CR / 100`
    rounded down and the gold multiplier is `(CR / 50) + 1`.

    THE BANDS OVERLAP BETWEEN NEIGHBOURING RARITIES, which is deliberate. A lucky
    Superb piece arrives cheaper to improve than an unlucky Masterful one.
    Residue is a cost, so that is a real trade rather than a strict ladder, and
    it is the same shape the affix tier bands already use.
    """
    lowest, highest = residue_band(rarity)
    return float(rng.randint(int(lowest), int(highest)))


def _cascade_step_chance(weights: list[float], index: int, what: str) -> float:
    """One rung's chance in a weighted cascade, given that the cascade reached it.

    THE RUNG'S WEIGHT AS A SHARE OF EVERYTHING AT OR BELOW IT. That is what turns
    a table of weights into a cascade, and the arithmetic is worth stating
    because it is not obvious: stopping at rung R with chance w[R]/S[R], where
    S[R] is the weight of rungs 1 to R, leaves S[R-1]/S[R] to carry on. Multiply
    those down from the top and every rung ends up with w[R]/S[N] -- its own
    share of the whole reachable ladder, which is what a weight is supposed to
    mean.

    SHARED BY THE GEAR RARITY ROLL AND THE MATERIAL TIER ROLL, because they are
    the same cascade over different ladders. Two copies of this would be two
    places to get the share wrong.

    IT TAKES NO MAGIC FIND, AND IT USED TO. It multiplied this share by magic find
    and capped it at 1, which is what let a rung reach certainty and wipe out
    every rung below it: Masterful 97.6% of a tier 8 Boss's gear, issue #890, and
    no Common materials at all from a Cataclysm Boss, issue #891. Both ladders
    now put magic find inside the weights they pass in, so the parameter was
    removed rather than left at zero for the next caller to fill in.

    @param weights  every rung's weight, weakest first
    @param index    which rung, ONE-BASED so it lines up with a difficulty tier
    @param what     what is being rolled, for the error messages only
    """
    if index < 1:
        raise ValueError(f"index {index} is below 1")
    if index > len(weights):
        raise ValueError(f"index {index} is above the {len(weights)} rungs "
                         f"{what} has")

    at_or_below = sum(weights[:index])
    if at_or_below <= 0.0:
        raise ValueError(
            f"every rung of {what} up to {index} has a weight of zero, so there "
            "is nothing for the cascade to choose between")

    return weights[index - 1] / at_or_below


def rarity_step_chance(index: int, tier: int, magic_find: float = 0.0) -> float:
    """The chance the cascade stops at this rung, given that it reached it.

    THE RUNG'S WEIGHT AS A SHARE OF EVERYTHING AT OR BELOW IT. That is what turns
    a table of weights into a cascade, and the arithmetic is worth stating because
    it is not obvious: stopping at rung R with chance w[R]/S[R], where S[R] is the
    weight of rungs 1 to R, leaves S[R-1]/S[R] to carry on. Multiply those down
    from the top and every rung ends up with w[R]/S[N] -- its own share of the
    whole reachable ladder, which is what a weight is supposed to mean.

    With every weight equal this is one over the rung's position, and the
    distribution is flat.

    THE WEIGHTS COME FROM `drop_weight` AND SO DEPEND ON THE DIFFICULTY TIER.
    Issue #886. Before it they were read straight out of `RARITY_DROP_WEIGHT` and
    every tier had the same shape, which is what made tiers 4 to 8 identical.

    MAGIC FIND IS INSIDE THE WEIGHTS AND NOT APPLIED TO THIS CHANCE. Issue #890.
    Multiplying this chance is what let a rung reach 1 and wipe out every rarity
    below it; a weight cannot do that, because a rung's share of the weight at or
    below it is always under one. `MAGIC_FIND_REACH` carries the reasoning and
    the measurements.

    THE MATERIAL TIER LADDER DOES THE SAME SINCE ISSUE #891, with its own
    exponent; see `MATERIAL_MAGIC_FIND_REACH`.
    """
    if 1 <= index <= len(af.RARITIES):
        at_or_below = sum(drop_weight(rarity_at_index(rung), tier, magic_find)
                          for rung in range(1, index + 1))
        if at_or_below <= 0.0:
            raise ValueError(
                f"every rarity up to {rarity_at_index(index)} has a drop weight "
                "of zero, so there is nothing for the cascade to choose between")

    # NEGATIVE MAGIC FIND IS STILL REFUSED, by `magic_find_multiplier` inside
    # `drop_weight`; the cascade itself no longer takes magic find at all.
    weights = [drop_weight(rarity, tier, magic_find) for rarity in af.RARITIES]
    return _cascade_step_chance(weights, index, "the rarity ladder")


def rarity_distribution(tier: int, magic_find: float = 0.0) -> dict[str, float]:
    """What fraction of drops at this tier is each rarity.

    EXACT RATHER THAN SAMPLED, so a test can check the shape without running ten
    thousand rolls and then arguing about noise. `roll_rarity` draws from exactly
    this distribution, and a test compares the two.

    EVERY RARITY CARRIES A SHARE ABOVE ZERO AT EVERY TIER. The owner's hard cap
    of 2026-11-24 (issue #2853) left the rarities above it at zero; the owner
    reversed it on 2026-12-16. Being far above the tier makes a rarity rare
    rather than impossible; see `RARITY_PENALTY_ABOVE_THE_TIER`.
    """
    out = {rarity: 0.0 for rarity in af.RARITIES}
    left = 1.0
    for index in range(len(af.RARITIES), 1, -1):
        chance = rarity_step_chance(index, tier, magic_find)
        out[rarity_at_index(index)] = left * chance
        left *= 1.0 - chance

    # WHATEVER FELL THROUGH EVERY RUNG IS THE FLOOR, which is what makes this a
    # cascade rather than a table of weights that has to sum to one by hand.
    out[af.RARITIES[0]] = left
    return out


def roll_rarity(tier: int, magic_find: float, rng) -> str:
    """The rarity one drop rolls. `rng` is a `random.Random`.

    Walks the rungs from the rarest down and stops at the first that succeeds,
    which is the cascade itself rather than a lookup into `rarity_distribution`.
    Written that way on purpose: the test that the two agree is what proves the
    exact distribution above describes what actually happens.

    WALKS THE WHOLE LADDER, and every rung is reachable at every difficulty
    tier. Under the hard cap of 2026-11-24 a rung above it had a step chance of
    zero and was walked past; removing the cap on 2026-12-16 skipped no draw, so
    a seed whose drop was at or below the old cap still stops on the same rung
    unless an uncapped rung above it now succeeds first.
    """
    for index in range(len(af.RARITIES), 1, -1):
        if rng.random() < rarity_step_chance(index, tier, magic_find):
            return rarity_at_index(index)
    return af.RARITIES[0]


#: The most sockets a piece in each gear slot can have. Mirrors the Item Sockets
#: sheet of `docs/All_Things_Cataclysm.xlsx`, which restates the socket table in
#: section VI of `docs/Cataclysm_GDD_v2.md`.
#:
#: A WEAPON IS NOT HERE because its maximum depends on how many hands it takes;
#: see MAX_SOCKETS_BY_WEAPON_HANDS.
#:
#: POTION SLOTS ARE NOT HERE either. They carry one socket each and there are
#: four, but they are consumables rather than gear -- the design says they
#: "contribute through their sockets only" -- and nothing rolls one as a drop.
#: They are the difference between the 41 sockets this table describes and the 45
#: the design states across all equipment.
MAX_SOCKETS_BY_SLOT: dict[str, int] = {
    "Head":      2,
    "Chest":     6,
    "Shoulders": 2,
    "Gloves":    2,
    "Pants":     4,
    "Boots":     2,
    "Belt":      4,
    "Ring":      1,
    "Necklace":  1,
    "Relic":     4,
}

#: The most sockets a weapon can have, by how many hands it takes.
#:
#: TWO ONE-HANDED WEAPONS MATCH A TWO-HANDER, which is the design's own rule and
#: not a coincidence of these two numbers: "Every loadout gives the same maximum
#: gem sockets and the same Power Score."
MAX_SOCKETS_BY_WEAPON_HANDS: dict[int, int] = {1: 3, 2: 6}

#: How many rings are worn at once. Only used to check the totals add up.
RINGS_WORN = 8

#: Potion slots, one socket each. Only used to check the totals add up.
POTION_SOCKETS = 4


def max_sockets_for(base) -> int:
    """The most sockets this item base can have.

    From the base rather than from the slot alone, because a weapon's maximum
    depends on how many hands it takes.
    """
    if base.slot == "Weapon":
        hands = getattr(base, "hands", None)
        if hands not in MAX_SOCKETS_BY_WEAPON_HANDS:
            raise ValueError(
                f"{base.name} is a weapon taking {hands} hands, and only "
                f"{sorted(MAX_SOCKETS_BY_WEAPON_HANDS)} have a socket maximum")
        return MAX_SOCKETS_BY_WEAPON_HANDS[hands]

    if base.slot not in MAX_SOCKETS_BY_SLOT:
        raise ValueError(
            f"{base.name} is in slot {base.slot!r}, which has no socket maximum")
    return MAX_SOCKETS_BY_SLOT[base.slot]


def roll_sockets(base, rng) -> int:
    """How many sockets one drop of this base arrives with.

    UNIFORM FROM NONE UP TO THE BASE'S MAXIMUM, chosen by the project owner on
    2026-08-18: "all items should be able to drop with 0-n sockets where n is
    their maximum number of sockets". Two alternatives were put to them and
    declined -- capping the roll by the difficulty tier the way Diablo 2 and Path
    of Exile cap it by item level, and weighting the roll toward fewer sockets.

    SO A SOCKET COUNT CARRIES NO PROGRESSION. A tier 1 Chest can drop with all
    six. That is the shape asked for, and it is the one place the drop rules do
    not gate on the difficulty tier.

    A DROP WITH NO SOCKETS IS NOT A RUINED ITEM. `game/Data/CraftingMaterials.csv`
    carries an Add Socket craft -- Shattered Core, 15 residue, 3 days -- and that
    craft only has something to do because drops arrive below their maximum. It
    is the design's own evidence that sockets were always meant to roll.
    """
    return rng.randint(0, max_sockets_for(base))



# --------------------------------------------------------------------------
# Rolling a whole item
# --------------------------------------------------------------------------

@dataclasses.dataclass(frozen=True)
class RolledAffix:
    """One affix as it landed on one item.

    Mirrors `FCataclysmRolledAffix` in
    `game/Source/Cataclysm/Items/CataclysmItem.h`: what belongs to the item is
    which affix it got, at what tier, where in that tier's band it landed, and --
    for a resistance family only -- which damage types it covers.

    THE VALUE IS NOT STORED, in either place, and for the same reason. It depends
    on the piece's upgrade level and on whether the piece is a two-handed weapon,
    and both of those change after the item exists. `affixes.affix_value` works
    it out on demand.
    """

    affix: object
    tier: int
    roll: float
    covers: tuple[str, ...] = ()


@dataclasses.dataclass(frozen=True)
class RolledItem:
    """One item as it dropped.

    Mirrors `FCataclysmItem`, including what it deliberately leaves out. Rarity
    is not a field: it is a label for the contents, and `rarity` below computes
    it rather than reading it back.
    """

    base: object
    gear_level: int
    affixes: tuple[RolledAffix, ...]
    enchantments: int

    #: Cataclysmic Residue already on the piece when it dropped. A cost, never a
    #: benefit: it raises what crafting this item will charge in gold and days,
    #: and it counts toward the Worn Residue that can get a character consumed.
    residue: float = 0.0

    #: How many sockets the piece dropped with, from none up to its base's
    #: maximum. Gems are not modelled, so these are empty; what fills one is
    #: issue #46.
    sockets: int = 0

    @property
    def rarity(self) -> str:
        """What this item IS, from what fills its slots.

        Computed rather than stored, which is the whole point: adding an affix at
        the crafting bench promotes the piece without anything having to write a
        new rarity onto it.
        """
        return af.rarity_of(self.enchantments, len(self.affixes))


@dataclasses.dataclass(frozen=True)
class _Candidate:
    """An affix together with the damage types a resistance roll would cover.

    WHY THIS EXISTS. `affixes.groups_of` refuses to read a resistance family
    without being told which damage types it landed on, because the family says
    how MANY it covers and the item says which. So the damage types have to be
    chosen BEFORE the draw, not after: two families that both landed on Fire
    occupy the same group and may not sit on one item, and the draw is what
    enforces that.
    """

    affix: object
    covers: tuple[str, ...]


def _groups_of_candidate(candidate: _Candidate) -> frozenset[str]:
    return af.groups_of(candidate.affix, candidate.covers)


def _candidates_for(slot: str, position: str, rng) -> list[_Candidate]:
    """Every affix that could roll here, each with its damage types already picked.

    A resistance family gets `breadth` distinct damage types drawn at random. A
    family covering all eight has no choice to make and gets them all, which is
    also what `affixes.groups_of` expects.
    """
    out = []
    for affix in af.everything_for(slot, position):
        covers: tuple[str, ...] = ()
        if isinstance(affix, af.AffixFamily):
            covers = tuple(rng.sample(list(af.DAMAGE_TYPES), affix.breadth))
        out.append(_Candidate(affix=affix, covers=covers))
    return out


def split_for_a_drop(slots: int, rng) -> tuple[int, int]:
    """How one drop's affix slots divide into prefixes and suffixes.

    `affixes.prefix_suffix_split` returns the even shape and says so explicitly:
    "a drop may legitimately go the other way with three -- one prefix and two
    suffixes -- so this returns the shape rather than a rule". A drop is where
    that other way has to actually happen.

    SO AN ODD COUNT PICKS A SIDE AT RANDOM. Without this every three-affix item
    in the game would carry two prefixes and one suffix, which is a bias nobody
    chose and which the affix pool is not built around -- there are 31 prefixes
    and 54 suffixes.
    """
    prefixes, suffixes = af.prefix_suffix_split(slots)
    if prefixes != suffixes and rng.random() < 0.5:
        prefixes, suffixes = suffixes, prefixes
    return prefixes, suffixes



#: The eleven gear slots, in the order `affixes.GEAR_SLOTS` lists them. Held as
#: a tuple because `GEAR_SLOTS` is a mapping of slot to how many are WORN, and a
#: mapping cannot be drawn from.
SLOTS_A_DROP_CAN_BE: tuple[str, ...] = tuple(af.GEAR_SLOTS)


def roll_slot(rng) -> str:
    """Which gear slot a drop is for.

    EVERY SLOT IS EQUALLY LIKELY, decided by the project owner on 2026-08-18.
    Eleven slots, so a drop is a Weapon one time in eleven and a Ring one time
    in eleven.

    UNIFORM OVER SLOTS RATHER THAN OVER BASES, and the two are different
    answers. There are 70 weapon bases against six for every other
    slot, so drawing uniformly from all 130 bases would make a weapon more than
    half of every drop. (14 against four, and a quarter, until 2026-12-30.)

    AND IT IS NOT THE SAME AS UNIFORM OVER WORN POSITIONS EITHER, which is the
    part worth knowing. `affixes.GEAR_SLOTS` maps each slot to how many are
    worn, and **a character wears eight rings** against one of everything else:
    seven armour pieces, eight rings, a necklace, a relic and a weapon make the
    eighteen. So one drop in eleven being a Ring means each ring position is
    filled about an eighth as often as the helmet, and a player needing eight of
    them waits far longer per position than for any other slot.

    That is a consequence of the rule as stated rather than a defect in it, and
    the alternative -- weighting each slot by how many are worn, which would
    make a Ring eight drops in eighteen -- was not what was asked for. Changing
    it is this one function.
    """
    return rng.choice(SLOTS_A_DROP_CAN_BE)


def roll_base(slot: str, rng):
    """Which base a drop for this slot is.

    THE WEAPON TYPE FIRST, THEN THE BASE, EACH AN EVEN PICK: the owner's page
    of 2026-12-30, decision 4, "the game picks the item slot first, for a
    weapon then the weapon type, and only then the base. Each step is an even
    pick, so all 14 weapon types stay equally common." A type with more bases
    than another is therefore no more common than it, and one certain weapon
    base is 1 drop in 11 x 14 x 5 = 770.

    EVERY BASE OF A SLOT, OR OF A WEAPON TYPE, IS EQUALLY LIKELY, decided by
    the project owner on 2026-08-18. They are alternatives rather than a ladder
    -- a Helm grants armour, a Hood evasion, a Circlet energy shield -- so none
    of them is the good one to hold out for, and weighting them would be saying
    otherwise. Path of Exile and Diablo both gate WHICH bases can appear by
    area or item level; this design gates the same thing through rarity and the
    difficulty tier instead, and every base drops from tier 1.

    One draw for a slot with no weapon types, two for the Weapon slot. The
    game's `UCataclysmDropRoll::RollBase`.
    """
    bases = af.bases_for(slot)
    types = tuple(dict.fromkeys(
        base.weapon_type for base in bases if isinstance(base, af.WeaponBase)))
    if len(types) > 1:
        chosen = rng.choice(types)
        bases = tuple(base for base in bases if base.weapon_type == chosen)
    return rng.choice(bases)


def _a_hybrid_rolls_tier_three_at_the_least(affix, tier: int) -> int:
    """A HYBRID ROLLS TIERS 3 TO 7 ONLY, since issue #2883 (D6 of the approved proposal): at tier N
    it grants each half at that half's tier N - 2. Raised after the draw rather than drawn from a
    smaller range, so no extra number is taken from the stream and every seeded drop keeps its base,
    its affixes and their rolls. The game's `UCataclysmDropRoll::RollItem` does the same."""
    if isinstance(affix, af.HybridAffix):
        return max(tier, af.affix_ranges.LOWEST_HYBRID_TIER)
    return tier


def roll_item(slot: str, tier: int, magic_find: float, rng, rarity: str | None = None) -> RolledItem:
    """Roll one whole item for a gear slot at a difficulty tier.

    THE SLOT IS AN ARGUMENT RATHER THAN A ROLL, on purpose. Which slot a drop is
    for depends on what dropped it and how many items it produced, and neither of
    those is designed yet. Inventing a slot distribution here would be a number
    nobody asked for, sitting where it is hard to find later.

    THE ORDER IS RARITY, THEN CONTENTS, which the project owner chose on
    2026-08-18 and `docs/DECISIONS.md` records. The rarity says how many
    enchantments and how many regular affixes a piece of it carries; the affixes
    are then drawn to that count.

    THE UPGRADE LEVEL FOLLOWS THE TIER, NOT THE RARITY, since the owner's ruling
    of 2026-12-16: `arrival_gear_level`. A Legendary arrives at +4 at tier 2 and
    up and at +0 at tier 1. Until then it was the gate its rarity forces.
    Whether a drop should also roll ABOVE that level depends on the upgrade stone
    system, which the design describes and nothing models, so it is left alone
    rather than guessed at.

    A RARITY GIVEN ARRIVES AT ITS OWN GATE. Only the Cataclysm Boss's one piece
    gives one (`roll_the_cataclysm_bosses_piece`), and that piece keeps its 2026-11-24 ruling
    unchanged, arrival level included.
    """
    # A RARITY GIVEN IS TAKEN AS IT IS (issue #2853): the Cataclysm Boss's one piece is the next tier's best exactly.
    given = rarity is not None
    rarity = rarity if given else roll_rarity(tier, magic_find, rng)

    # THE WEAPON TYPE, THEN THE BASE, EACH AN EVEN PICK (`roll_base`).
    base = roll_base(slot, rng)

    prefixes, suffixes = split_for_a_drop(af.affix_slots_for(rarity), rng)

    # THE ALL-RESISTANCES FAMILY DOES NOT ROLL ON A TIER 1 DROP, ruled by the
    # project owner on 2026-11-24 (issue #2853); see
    # `affixes.ALL_RESISTANCES_LOWEST_DROP_TIER`. Taken out AFTER the candidates
    # are built, so their damage types are drawn from the stream as before.
    drawn: list[_Candidate] = []
    for position, count in (("prefix", prefixes), ("suffix", suffixes)):
        if count == 0:
            continue
        candidates = [candidate for candidate in _candidates_for(slot, position, rng)
                      if af.rolls_on_a_drop_at(candidate.affix, tier)]
        drawn.extend(af.draw_without_repeating_a_group(
            candidates, count, rng, group_of=_groups_of_candidate))

    rolled = tuple(
        RolledAffix(affix=candidate.affix,
                    tier=_a_hybrid_rolls_tier_three_at_the_least(
                        candidate.affix, af.roll_affix_tier(tier, rng)),
                    roll=rng.random(),
                    covers=candidate.covers)
        for candidate in drawn)

    return RolledItem(base=base,
                      gear_level=gear_level_gate(rarity) if given else arrival_gear_level(rarity, tier),
                      affixes=rolled,
                      enchantments=af.enchantments_for(rarity),
                      residue=roll_residue(rarity, rng),
                      sockets=roll_sockets(base, rng))


# --------------------------------------------------------------------------
# What a kill drops
# --------------------------------------------------------------------------

#: How many times what it was before 2027-01-01 a kill pays: experience, the chance of gear, materials and gems, and gold.
#: The coordinating session's figure in the plan the owner answered with "Yes, build it".
SHORT_DUNGEON_PAY = 4.0 / 3.0

#: How many gear items a kill of each enemy rarity is expected to drop, before
#: loot quantity. Mirrors the Gear Drops column of the Enemy Drops sheet in
#: `docs/All_Things_Cataclysm.xlsx`.
#:
#: THE WORKBOOK IS AUTHORITATIVE, as it is for every other stored value here;
#: `tools/tests/test_enemy_drop_sheet_matches_the_model.py` fails when the two
#: disagree.
#:
#: AN EXPECTED COUNT RATHER THAN A CHANCE, which matters above Legendary. A
#: chance cannot exceed one, and a Cataclysm Boss has to be able to drop six
#: things. It is a MEAN and not a fixed count: `roll_count` draws the actual
#: number from a Poisson distribution with this as its mean, so 0.107 means a
#: Common kill gives nothing about nine times in ten and occasionally gives two.
#:
#: A THIRD MORE SINCE 2027-01-01 for every rarity but the last boss's (0.08 to 2.5 until then), because a campaign of
#: short dungeons walks fewer floors: `SHORT_DUNGEON_PAY`, here and in `tools/generate_datatables.py`.
#:
#: HALVED ON 2026-11-24, every rarity alike, by the project owner (issue #2853,
#: "Halve gear drops (Recommended)"): a tier 1 floor of 258 creatures dropped
#: about 123 gear pieces and an Outpost dungeon about 919, and a fresh character
#: wore a whole tier's best drops after one dungeon. Now about 61 a floor. The
#: column keeps its shape, so the enemy ladder of 2026-08-18 stands. Path of
#: Exile 2, Diablo IV's Season 4 and Last Epoch 1.0 each cut how many items drop
#: in favour of what each is worth; none states a size, so the half is a
#: judgement (`docs/DECISIONS.md`, 2026-11-24).
#:
#: 0.16 FOR A COMMON ENEMY UNTIL THEN was Path of Exile's own figure -- "the base
#: chance for an item to drop from a normal monster is 16%" -- taken as a
#: starting point because this design had none. It was not a measured
#: equivalent: their figure covers currency and everything else a monster can
#: drop, not gear alone, so the real gear-only rate there is lower. 0.08
#: was half of it, and 0.107 is a third more than that.
#:
#: PER ENEMY RATHER THAN PER FLOOR, chosen by the project owner on 2026-08-18.
#: A per-floor budget was proposed first and rejected: nothing in the design
#: pins one. The inventory rule -- 48 slots, no way out of a dungeon -- bounds
#: how much a player can KEEP, not how much falls, and in this genre most of
#: what drops is left on the ground. So the floor's total is whatever its
#: enemies happen to be, which also means no second number has to be invented
#: before the dungeon generator decides how many enemies a floor holds.
ENEMY_GEAR_DROPS: dict[str, float] = {
    "Common":          0.106667,
    "Elite":           0.333333,
    "Legendary":       0.666667,
    "Herald":          1.333333,
    "Boss":            3.333333,
    "Cataclysm Boss":  6.0,
}

#: How much magic find a kill of each enemy rarity adds to its own drops, as an
#: added percentage. Mirrors the Magic Find column of the Enemy Drops sheet.
#:
#: A BETTER ENEMY DROPS BETTER GEAR, AND THIS IS HOW. Chosen by the project owner
#: on 2026-08-18. The alternative shapes were raising the difficulty tier cap for
#: a better enemy, which cuts across the tier being the design's own gate, and
#: guaranteeing a floor rarity, which removes the disappointment that makes a
#: good drop feel good.
#:
#: EXPRESSED AS MAGIC FIND SO THERE IS NO NEW MECHANIC. `rarity_step_chance`
#: already multiplies every rung of the cascade by magic find, so an enemy's
#: contribution simply adds to the player's own. It also sidesteps a problem a
#: direct mapping has: there are six enemy rarities and eight gear rarities, so
#: "this enemy drops its equivalent gear rarity" has no one-to-one form.
#:
#: THE SHAPE FOLLOWS THE ENEMY POWER LADDER rather than being a second invented
#: curve. `scoring.RARITY_WEIGHTS` rises 0, 0.05, 0.1, 0.15, 0.3, 0.5 and jumps
#: at Boss instead of rising evenly; these are that shape times 1000. They are
#: authored here rather than computed from it, because that ladder is a copy of
#: an external power model and a change made there for power reasons should not
#: silently move drop rates.
ENEMY_MAGIC_FIND: dict[str, float] = {
    "Common":            0.0,
    "Elite":            50.0,
    "Legendary":       100.0,
    "Herald":          150.0,
    "Boss":            300.0,
    "Cataclysm Boss":  500.0,
}

#: A character with no bonuses at all. The design states it: loot quantity "is a
#: percentage of whatever the dungeon would otherwise drop, so 100 means
#: unchanged", and every source of it is an increase.
BASELINE_LOOT_QUANTITY = 100.0


def _enemy_rarity(rarity: str) -> str:
    if rarity not in ENEMY_GEAR_DROPS:
        raise ValueError(f"{rarity!r} is not an enemy rarity; expected one of "
                         f"{list(ENEMY_GEAR_DROPS)}")
    return rarity


def expected_gear_drops(enemy_rarity: str,
                        loot_quantity: float = BASELINE_LOOT_QUANTITY) -> float:
    """How many gear items a kill of this rarity is expected to drop.

    Loot quantity is a percentage of what would otherwise drop, so 100 leaves it
    unchanged and 400 quadruples it.
    """
    _enemy_rarity(enemy_rarity)
    if loot_quantity < 0.0:
        raise ValueError(
            f"loot quantity is {loot_quantity}; it is a percentage with a "
            "baseline of 100 and cannot be negative")
    return ENEMY_GEAR_DROPS[enemy_rarity] * loot_quantity / BASELINE_LOOT_QUANTITY


def magic_find_from(enemy_rarity: str) -> float:
    """The magic find a kill of this rarity adds to its own drops."""
    return ENEMY_MAGIC_FIND[_enemy_rarity(enemy_rarity)]


def roll_count(expected: float, rng) -> int:
    """How many things actually drop when this many are expected.

    A POISSON DRAW, so the count VARIES FOR EVERY ENEMY. Decided by the project
    owner on 2026-08-19: "item count should vary for every enemy". Issue #725.

    WHAT IT REPLACED, AND WHY THAT HAD TO GO. The count used to be the whole part
    of the expected value plus one more with probability equal to the fraction --
    `whole + (1 if rng.random() < expected - whole else 0)`. All of the randomness
    lived in the fraction, so a rate that happened to be a whole number had none
    at all: a Boss at 5.0 dropped exactly five items every kill, a Herald at 2.0
    exactly two, and a Cataclysm Boss at 12.0 exactly twelve. Four of the six
    enemy rarities were fixed, and they were the four a player cares about. That
    was a side effect of the arithmetic rather than a decision anyone made.

    WHY POISSON RATHER THAN SOMETHING WIDER OR NARROWER. It is the distribution
    of "how many independent things happened", which is what a drop count is, and
    its mean is exactly the number given -- so every figure on the Enemy Drops
    sheet keeps meaning precisely what it meant before, the average, and no tuning
    value had to move. It is also the shape the genre's own systems produce: Path
    of Exile gives each monster independent per-item drop chances, and many
    independent chances at a low rate is a Poisson count. Neither Path of Exile
    nor Diablo publishes a formula, so that is the shape rather than a quoted
    rule.

    WHAT IT CHANGES IN PRACTICE. A Common at 0.16 gave nothing 84% of the time
    and one item 16%; it now gives nothing 85.2%, one 13.6% and two 1.2%. A Boss
    at 5.0 gave exactly five; it now gives 5 on average, between 1 and 10 on
    almost every kill, and nothing at all 0.7% of the time.

    A BOSS CAN THEREFORE DROP NOTHING, and no floor is applied here. Whether a
    boss should be guaranteed at least one item is a separate decision that has
    not been made; issue #725 records it as open.

    KNUTH'S METHOD, which needs only a uniform random number and so works with
    the same `rng` everything else here uses. It draws about `expected + 1`
    numbers, so the most expensive call in this project -- a Cataclysm Boss's 24
    expected materials -- draws about 25. It terminates because each draw is
    below 1, so the running product strictly decreases.
    """
    if expected <= 0.0:
        return 0

    limit = math.exp(-expected)
    count = 0
    product = 1.0
    while True:
        count += 1
        product *= rng.random()
        if product <= limit:
            return count - 1


def roll_gear_drop_count(enemy_rarity: str, loot_quantity: float, rng) -> int:
    """How many gear items this kill actually drops. Varies; see `roll_count`."""
    return roll_count(expected_gear_drops(enemy_rarity, loot_quantity), rng)


def roll_drops_from_kill(enemy_rarity: str, tier: int, magic_find: float,
                         loot_quantity: float, rng) -> list[RolledItem]:
    """Every gear item one kill drops, whole.

    @param enemy_rarity  what was killed: "Common" through "Cataclysm Boss"
    @param magic_find    the PLAYER's own, as an added percentage. The enemy's
                         contribution is added to it here rather than by the
                         caller, so no caller can forget it.

    THE SLOT IS ROLLED PER ITEM rather than passed in, so two drops from one
    kill can be for different slots. `roll_slot` says why every slot is equally
    likely.

    THE ENEMY'S MAGIC FIND ADDS TO THE PLAYER'S rather than multiplying it,
    which is what Path of Exile does with its own sources: they "stack
    additively with each other".
    """
    count = roll_gear_drop_count(enemy_rarity, loot_quantity, rng)
    together = magic_find + magic_find_from(enemy_rarity)
    return [roll_item(roll_slot(rng), tier, together, rng)
            for _ in range(count)]


def roll_the_cataclysm_bosses_piece(enemy_rarity: str, tier: int, magic_find: float, rng) -> list[RolledItem]:
    """The Cataclysm Boss's one piece of the next tier's best, BESIDE its ordinary drops; nothing for any other rarity.

    Issue #2853, the owner's ruling of 2026-11-24. One piece whatever the loot quantity, at exactly
    `cataclysm_boss_piece_rarity(tier)`, and at that rarity's gear level gate as every drop (`roll_item`). Mirrors
    `UCataclysmDropSpawner::SpawnTheCataclysmBossesPieceFor`, which the game's death site calls after everything else a
    kill drops.
    """
    if _enemy_rarity(enemy_rarity) != "Cataclysm Boss":
        return []
    together = magic_find + magic_find_from(enemy_rarity)
    return [roll_item(roll_slot(rng), tier, together, rng, rarity=cataclysm_boss_piece_rarity(tier))]


# --------------------------------------------------------------------------
# Crafting materials, which drop on their own roll
# --------------------------------------------------------------------------

#: How many crafting materials a kill of each enemy rarity is expected to drop,
#: before loot quantity. Mirrors the Material Drops column of the Enemy Drops
#: sheet in `docs/All_Things_Cataclysm.xlsx`.
#:
#: A SEPARATE ROLL FROM GEAR, chosen by the project owner on 2026-08-18, rather
#: than one drop event that picks between the two. The design already had
#: evidence for the separation: the Scavenger node on the empire tree
#: "increases drop quantity of t3 and below crafting materials by 5% per point",
#: and a shared roll would make that node also reduce the number of gear items
#: that drop.
#:
#: A QUARTER OF THE GEAR RATE SINCE 2026-11-22, issue #2829. It was twice the
#: gear rate until 2026-08-23, when the project owner found the floor cluttered
#: and halved it to the gear rate (issue #850). On 2026-11-21 the owner played
#: again and called the material drops "way too high". The coordinating session
#: ruled a quarter of the 2026-08-23 figures under the owner's delegation of
#: numbers.
#:
#: HALF THE GEAR RATE SINCE 2026-11-24, WITHOUT THIS COLUMN MOVING. The owner
#: halved the gear column (issue #2853) and not this one: the drop supply
#: proposal measured gear quantity, and the material figures were ruled two days
#: earlier on their own evidence. They are still a quarter of the 2026-08-23
#: figures, which is what #2829 ruled.
#:
#: WHY A QUARTER IS SAFE FOR UPGRADES. Raising an item to level k takes k days
#: of the run, plus one day for each 100 residue the item carries
#: (`UCataclysmForge::DaysFor`, issue #2830). Measured on 2026-11-22: at a
#: quarter, the upgrade stones a 230-creature floor brings are still 1.62 times
#: (difficulty tier 8) to 5.94 times (tier 2) what one day of upgrading at the
#: tier's best stone uses. So the days, not the stones, limit how fast gear is
#: levelled at every tier. `docs/DECISIONS.md` has both tables.
#:
#: The two columns are stored separately rather than one being computed from the
#: other, so either can be tuned without the other.
ENEMY_MATERIAL_DROPS: dict[str, float] = {
    "Common":          0.053333,
    "Elite":           0.166667,
    "Legendary":       0.333333,
    "Herald":          0.666667,
    "Boss":            1.666667,
    "Cataclysm Boss":  3.0,
}

#: The five crafting material tiers, weakest first, as the Crafting sheet names
#: them.
MATERIAL_TIERS: tuple[str, ...] = ("Common", "Uncommon", "Rare", "Very Rare",
                                   "Extremely Rare")

#: How heavily each material tier is weighted on a drop. Mirrors the Drop Weight
#: column of the Material Tiers sheet.
#:
#: EACH TIER IS FOUR TIMES RARER THAN THE ONE BELOW, which gives a 256 to 1
#: spread across the five and puts an Extremely Rare material at one material
#: drop in 341. Four sits inside the range this design already uses elsewhere:
#: the ordinary gear rarities step by 2.5, the enchanted ones by 5, and the
#: affix tiers by 2.
#:
#: WHY THE TOP IS NOT RARER THAN THAT. Five materials share Tier 5, so a named
#: one -- Purified Essence, which is the only thing that clears the Consumption
#: Threshold -- is one drop in 1,705. Making the tier itself rarer would make
#: the tool the design relies on to manage residue something a player cannot
#: count on having.
#:
#: IT SAID THREE AND 1,023 UNTIL 2026-08-23. That was the count before the ten
#: upgrade stones were added, and `MATERIALS_IN_TIER` below already recorded the
#: change while this said the old figure. The weights were chosen against 1,023
#: and are unchanged; what moved is how many ways the top tier is shared.
MATERIAL_TIER_DROP_WEIGHT: dict[str, float] = {
    "Common":         256.0,
    "Uncommon":        64.0,
    "Rare":            16.0,
    "Very Rare":        4.0,
    "Extremely Rare":   1.0,
}

#: How many materials share each tier, from the Crafting sheet. Only used to say
#: how likely a NAMED material is, which is what the tier weights above are
#: judged against.
#:
#: EVERY TIER GAINED TWO ON 2026-08-23, issue #852. The one placeholder row named
#: "Upgrade Stone (x)" became ten stones, "+1" through "+10", and the project
#: owner chose to spread them two to a tier rather than leave them all Uncommon.
#: Ten in one tier would have made ten of that tier's thirteen materials upgrade
#: stones, and a material drop picks evenly among the materials sharing its tier.
#:
#: SO A NAMED MATERIAL IS RARER THAN IT WAS. Purified Essence was one drop in
#: 1,023 and is now one in 1,705, because five materials share the top tier
#: rather than three.
MATERIALS_IN_TIER: dict[str, int] = {
    "Common": 6, "Uncommon": 5, "Rare": 6, "Very Rare": 5,
    "Extremely Rare": 5,
}


def expected_material_drops(
        enemy_rarity: str,
        loot_quantity: float = BASELINE_LOOT_QUANTITY) -> float:
    """How many crafting materials a kill of this rarity is expected to drop."""
    _enemy_rarity(enemy_rarity)
    if loot_quantity < 0.0:
        raise ValueError(
            f"loot quantity is {loot_quantity}; it is a percentage with a "
            "baseline of 100 and cannot be negative")
    return (ENEMY_MATERIAL_DROPS[enemy_rarity]
            * loot_quantity / BASELINE_LOOT_QUANTITY)


def _material_multiplier_at(tier: str, effective: float) -> float:
    """What an EFFECTIVE magic find multiplies a material tier's weight by.

    Split out of `material_magic_find_multiplier` so the import-time check can
    ask about the ceiling itself, which `effective_magic_find` approaches and
    never returns.
    """
    if tier not in MATERIAL_TIER_DROP_WEIGHT:
        raise ValueError(f"{tier!r} is not a material tier; expected one of "
                         f"{list(MATERIAL_TIERS)}")
    rungs = len(MATERIAL_TIERS) - 1
    share = MATERIAL_TIERS.index(tier) / rungs * MATERIAL_MAGIC_FIND_REACH
    return (1.0 + effective / 100.0) ** share


def material_magic_find_multiplier(tier: str, magic_find: float = 0.0) -> float:
    """What magic find multiplies this material tier's drop weight by.

    ONE FOR COMMON AND LARGEST FOR EXTREMELY RARE, the same shape as
    `magic_find_multiplier` for gear with `MATERIAL_MAGIC_FIND_REACH` in place of
    `MAGIC_FIND_REACH`. Common's weight is never touched, so magic find cannot
    scale the floor away. Negative magic find is refused by
    `effective_magic_find`.

    @param magic_find  an added percentage with a baseline of zero
    """
    return _material_multiplier_at(tier, effective_magic_find(magic_find))


def material_drop_weight(tier: str, magic_find: float = 0.0) -> float:
    """How heavily a material tier is weighted on a drop at this magic find.

    `MATERIAL_TIER_DROP_WEIGHT` multiplied by `material_magic_find_multiplier`.
    At no magic find that is a multiplication by one, so the Material Tiers
    sheet's own figures come straight through.
    """
    return (MATERIAL_TIER_DROP_WEIGHT[tier]
            * material_magic_find_multiplier(tier, magic_find))


def material_tier_distribution(magic_find: float = 0.0) -> dict[str, float]:
    """What fraction of material drops is each tier.

    Exact rather than sampled, the same way `rarity_distribution` is, so a test
    can check the shape without rolling ten thousand materials.

    MAGIC FIND IS INSIDE THE WEIGHTS, since issue #891. It used to multiply each
    step of the cascade and cap it at certainty, so at +500% the Uncommon rung
    reached 1 and a Cataclysm Boss dropped no Common materials. A weight cannot
    do that: every weight stays above zero, so every tier keeps a share at any
    magic find. See `MATERIAL_MAGIC_FIND_REACH`.

    NO DIFFICULTY TIER CAP, UNLIKE GEAR. The design gates gear rarity, gem
    rarity, upgrade stones and weapon damage types on the difficulty tier, and
    says nothing about materials. Adding a cap here would be inventing a
    mechanic, and it would sit oddly beside crafting itself having no tier gate:
    what stops a tier 1 player owning a T7 affix is cost. So a shallow dungeon
    can produce an Extremely Rare material, rarely, and that is a windfall.
    """
    lucky = [material_drop_weight(tier, magic_find) for tier in MATERIAL_TIERS]

    out = {tier: 0.0 for tier in MATERIAL_TIERS}
    left = 1.0
    for index in range(len(MATERIAL_TIERS), 1, -1):
        chance = _cascade_step_chance(lucky, index, "the material tier ladder")
        out[MATERIAL_TIERS[index - 1]] = left * chance
        left *= 1.0 - chance

    out[MATERIAL_TIERS[0]] = left
    return out


def roll_material_tier(magic_find: float, rng) -> str:
    """The tier one crafting material drops at.

    MAGIC FIND RAISES IT, WHICH DEPARTS FROM THE GENRE. Path of Exile's item
    rarity does not affect currency at all. It applies here because the enemy
    rarity contribution exists so that a harder enemy is more rewarding, and
    materials are half of what a kill gives; without it a Cataclysm Boss would
    hand over twenty-four pieces of Tier 1 dust. That is a judgement about this
    design rather than something read off another game.

    IT RAISES THE WEIGHTS RATHER THAN THE CASCADE'S STEPS, since issue #891, and
    passes through the same diminishing returns as gear. See
    `MATERIAL_MAGIC_FIND_REACH`; `material_tier_distribution` is the same
    arithmetic stated exactly.

    WHICH MATERIAL WITHIN THE TIER IS AN EQUAL CHANCE, and this function does not
    make it: the names live in the Crafting sheet and reach the game through
    `game/Data/CraftingMaterials.csv`, so whoever holds that table picks. Adding
    a copy of eighteen names here would be a copy the simulation never reads.
    """
    weights = [material_drop_weight(tier, magic_find) for tier in MATERIAL_TIERS]
    for index in range(len(MATERIAL_TIERS), 1, -1):
        if rng.random() < _cascade_step_chance(weights, index,
                                               "the material tier ladder"):
            return MATERIAL_TIERS[index - 1]
    return MATERIAL_TIERS[0]


def roll_material_drops_from_kill(enemy_rarity: str, magic_find: float,
                                  loot_quantity: float, rng) -> list[str]:
    """The tier of every crafting material one kill drops.

    Returns tiers rather than named materials, for the reason in
    `roll_material_tier`.
    """
    count = roll_count(expected_material_drops(enemy_rarity, loot_quantity), rng)

    together = magic_find + magic_find_from(enemy_rarity)
    return [roll_material_tier(together, rng) for _ in range(count)]


# --------------------------------------------------------------------------
# Gems. Issue #46, slice G5.
# --------------------------------------------------------------------------

#: How many gems a kill drops for every gear item it drops: the gem column of
#: the Enemy Drops sheet is the gear column times this.
#:
#: 0.0140 SINCE 2026-12-02 (issue #3047): the Boss rung stopped being rolled,
#: which took the rolled Bosses' gear out of a full clear, and tier 8 then needed
#: 0.013917 gems a gear drop. The coordinating session ruled to apply the rule
#: below, that need rounded up. `tools/reapply_gem_rate_workbook.py` wrote the
#: workbook's Gem Drops column to match.
#:
#: 0.0136 FROM 2026-11-24, TWICE WHAT IT WAS, AND NO KILL DROPS MORE GEMS FOR
#: IT. The owner halved the gear column (issue #2853) and ruled that tier 8
#: keeps today's gem rate, so the share of a gear drop doubles and the Gem Drops
#: column, gems a KILL, stays exactly where it was. What a lower tier drops is
#: `gem_drop_share`, below.
#:
#: IT WAS MEASURED, by `sim/analyse_gem_drops.py` on 2026-11-21, as the least
#: that lets a full clear of tier 8 fill tier 8's reference character, rounded
#: up from 0.00671 to 0.0068. Against the halved gear column that need is
#: 0.01343, so 0.0136 is still that need rounded up and no more:
#:
#:   - THE TARGET, A JUDGEMENT: a full clear of a tier's dungeons drops enough
#:     gems to fill the sockets the design's reference character fills at that
#:     tier (6 at tier 1 to 45 at tier 8, "Expected Character by Tier"), each at
#:     the tier's own rarity. The design calls that character the ceiling of a
#:     tier, so the rate is the least that makes the ceiling reachable;
#:   - ANY GEM COUNTS, A JUDGEMENT: the Power Score reads only a gem's rarity, so
#:     the reference character is filled by any gem of the rarity, not by
#:     particular ones. A build after particular gems needs more kills;
#:   - DERIVED: the kills in a tier (26 dungeons of 49.8 floors of 257.5
#:     creatures, the inputs `analyse_experience_curve.py` uses, which assume
#:     every creature is killed, issue #925); a gem's rarity spread, the gear
#:     one (`rarity_distribution`, with the enemy's magic find); and what a gem
#:     of a lower rarity is worth, half a rung per rung, since two combine into
#:     one of the next (ruled 2026-11-21);
#:   - TIER 8 SETS IT: the tier's own rarity is rarest there, so it needs the
#:     most drops for each gear item. Every lower tier needs less.
GEM_DROPS_PER_GEAR_DROP = 0.0140

#: How many gems a kill of each enemy rarity is expected to drop at difficulty
#: tier 8, before loot quantity: the gear column times
#: `GEM_DROPS_PER_GEAR_DROP`, so gems follow the gear column's shape across
#: enemy rarities (a judgement, the shape magic find already follows). Mirrors
#: the Gem Drops column of the Enemy Drops sheet, which is authoritative, as the
#: gear and material columns are. A lower tier drops `gem_drop_share` of it.
ENEMY_GEM_DROPS: dict[str, float] = {
    "Common":          0.001493,
    "Elite":           0.004667,
    "Legendary":       0.009333,
    "Herald":          0.018667,
    "Boss":            0.046667,
    "Cataclysm Boss":  0.084,
}

#: What each difficulty tier below 8 drops of the gem rate of the tier above it.
#:
#: RULED BY THE PROJECT OWNER ON 2026-11-24, issue #2853, the chosen option
#: quoted: "Milder: tier 1 gets 1/8 (Recommended)": the gem rate scales by
#: tier, less steeply than halving per tier, so tier 1 gets about an eighth of
#: the rate it had (roughly one gem an Outpost dungeon) and tier 8 keeps it.
#: Until then every tier dropped tier 8's rate, several hundred times what a
#: tier 1 full clear needs: a fresh character held seven gems after one Outpost
#: dungeon, more than tier 1's whole reference character holds.
#:
#: THREE QUARTERS A TIER, A JUDGEMENT, measured by `sim/measure_drop_supply.py`:
#: one plain step, the same at every tier, gives tier 1 0.75 to the 7th, 13.3%
#: (about an eighth, as ruled), and every tier stays above what a full clear of
#: it needs to fill its reference character (`sim/tests/test_gem_drops.py`).
#: Each step is less steep than halving, which an even split into eighths
#: (1/8, 2/8 ... 8/8) is not between tiers 1 and 2.
GEM_DROP_SHARE_A_TIER_DOWN = 0.75


def gem_drop_share(tier: int) -> float:
    """The share of the Gem Drops column a kill at this difficulty tier drops.

    1 at tier 8 and three quarters of the tier above's below it, so 0.75 to the
    power of (8 - tier). MULTIPLIED OUT rather than raised to a power, as the
    game multiplies it, so the two hold the same figure: each is exactly
    representable, 3 to the k over 4 to the k.
    """
    if not 1 <= tier <= af.DIFFICULTY_TIERS:
        raise ValueError(f"tier {tier} is outside 1 to {af.DIFFICULTY_TIERS}")
    share = 1.0
    for _ in range(af.DIFFICULTY_TIERS - tier):
        share *= GEM_DROP_SHARE_A_TIER_DOWN
    return share


def expected_gem_drops(enemy_rarity: str, tier: int,
                       loot_quantity: float = BASELINE_LOOT_QUANTITY) -> float:
    """How many gems a kill of this rarity is expected to drop at this
    difficulty tier: the Gem Drops column, times `gem_drop_share(tier)`, times
    loot quantity over its baseline."""
    _enemy_rarity(enemy_rarity)
    if loot_quantity < 0.0:
        raise ValueError(
            f"loot quantity is {loot_quantity}; it is a percentage with a "
            "baseline of 100 and cannot be negative")
    return (ENEMY_GEM_DROPS[enemy_rarity] * gem_drop_share(tier)
            * loot_quantity / BASELINE_LOOT_QUANTITY)


def roll_gem_drops_from_kill(enemy_rarity: str, tier: int, magic_find: float,
                             loot_quantity: float, rng) -> list[str]:
    """The rarity of every gem one kill drops.

    HOW MANY READS THE TIER since 2026-11-24 (`gem_drop_share`), as well as the
    enemy's rung and loot quantity.

    THE GEAR'S RARITY ROLL, with the enemy's magic find added to the player's:
    "Gems ... have the same rarity tiers as gear", and the difficulty tier gates
    a gem's rarity as it gates gear's. Which of the 28 gems it is does not matter
    to anything modelled here, and the game draws it evenly.
    """
    count = roll_count(expected_gem_drops(enemy_rarity, tier, loot_quantity), rng)
    together = magic_find + magic_find_from(enemy_rarity)
    return [roll_rarity(tier, together, rng) for _ in range(count)]


# --------------------------------------------------------------------------
# Checks that run on import, the same way affixes.py does it.
# --------------------------------------------------------------------------

def _check_every_enemy_rarity_drops_materials() -> None:
    """The same six as the gear column. A rarity in one and not the other would
    drop gear and no materials, or the reverse."""
    if set(ENEMY_MATERIAL_DROPS) != set(ENEMY_GEAR_DROPS):
        raise AssertionError(
            "the material and gear drop tables cover different enemy "
            f"rarities: {sorted(set(ENEMY_MATERIAL_DROPS) ^ set(ENEMY_GEAR_DROPS))}")


def _check_a_better_enemy_never_drops_fewer_materials() -> None:
    rarities = list(ENEMY_MATERIAL_DROPS)
    for below, above in zip(rarities[:-1], rarities[1:], strict=True):
        if ENEMY_MATERIAL_DROPS[above] <= ENEMY_MATERIAL_DROPS[below]:
            raise AssertionError(
                f"a {above} is rarer than a {below} and drops no more "
                f"materials: {ENEMY_MATERIAL_DROPS[above]} against "
                f"{ENEMY_MATERIAL_DROPS[below]}")


def _check_every_material_tier_has_a_weight() -> None:
    missing = set(MATERIAL_TIERS) - set(MATERIAL_TIER_DROP_WEIGHT)
    extra = set(MATERIAL_TIER_DROP_WEIGHT) - set(MATERIAL_TIERS)
    if missing or extra:
        raise AssertionError(
            f"the material tier weights and the tier list disagree; missing "
            f"{sorted(missing)}, unknown {sorted(extra)}")


def _check_no_material_tier_gets_commoner_as_it_rises() -> None:
    weights = [MATERIAL_TIER_DROP_WEIGHT[t] for t in MATERIAL_TIERS]
    for below, above in zip(weights[:-1], weights[1:], strict=True):
        if above >= below:
            raise AssertionError(
                f"a rarer material tier is weighted {above} against the "
                f"{below} below it, so it is not rarer at all")


def _check_no_material_tier_overtakes_the_one_below_it() -> None:
    """THE UPPER BOUND ON `MATERIAL_MAGIC_FIND_REACH`, and why it is under 3.445.

    Magic find raises each tier's weight more than the one below it, so enough
    of it could make a rarer tier commoner than a less rare one -- gear's reach of
    4 does exactly that to this ladder, with Extremely Rare 29.8% of drops and
    Common 12.2%. The issue #891 ruling holds that no amount of magic find may.

    CHECKED AT THE CEILING ITSELF, which is the most magic find can ever be worth;
    `effective_magic_find` approaches it and never returns it, so the multiplier
    is asked for the ceiling directly. Below the ceiling every multiplier is
    smaller, so holding here holds everywhere.
    """
    at_the_ceiling = [MATERIAL_TIER_DROP_WEIGHT[tier]
                      * _material_multiplier_at(tier, MAGIC_FIND_CEILING)
                      for tier in MATERIAL_TIERS]
    for index in range(1, len(MATERIAL_TIERS)):
        below, above = at_the_ceiling[index - 1], at_the_ceiling[index]
        if above >= below:
            raise AssertionError(
                f"with as much magic find as can be carried, the "
                f"{MATERIAL_TIERS[index]} material tier is weighted {above:.3f} "
                f"against {below:.3f} for {MATERIAL_TIERS[index - 1]}, so magic "
                f"find makes the rarer tier the commoner one. "
                f"MATERIAL_MAGIC_FIND_REACH is {MATERIAL_MAGIC_FIND_REACH}; "
                "issue #891 rules it must keep the ladder in order")


def _check_the_material_distribution_sums_to_one() -> None:
    """It is a cascade, so the floor takes whatever fell through. A sum below
    one would mean material drops that rolled no tier at all."""
    for magic_find in (0.0, 100.0, 500.0):
        total = sum(material_tier_distribution(magic_find).values())
        if abs(total - 1.0) > 1e-9:
            raise AssertionError(
                f"the material tier distribution at {magic_find:g}% magic find "
                f"sums to {total}, not 1")


def _check_every_rarity_has_a_gear_level_gate() -> None:
    missing = set(af.RARITIES) - set(RARITY_GEAR_LEVEL_GATE)
    extra = set(RARITY_GEAR_LEVEL_GATE) - set(af.RARITIES)
    if missing or extra:
        raise AssertionError(
            "the gear level gate table does not match the rarity ladder: "
            f"missing {sorted(missing)}, unexpected {sorted(extra)}")


def _check_the_gates_only_ever_rise() -> None:
    """A rarer piece never requires a lower upgrade level than a weaker one."""
    gates = [RARITY_GEAR_LEVEL_GATE[rarity] for rarity in af.RARITIES]
    for lower, higher in zip(gates, gates[1:], strict=False):
        if higher < lower:
            raise AssertionError(
                f"the gear level gates fall somewhere along the ladder: {gates}")


def _check_no_gate_is_out_of_reach() -> None:
    """Nothing requires an upgrade level a piece cannot be brought to."""
    for rarity, gate in RARITY_GEAR_LEVEL_GATE.items():
        if not 0 <= gate <= af.MAX_GEAR_LEVEL:
            raise AssertionError(
                f"{rarity} requires gear level {gate}, which is outside 0 to "
                f"{af.MAX_GEAR_LEVEL}")


def _check_every_rarity_has_a_drop_weight() -> None:
    missing = set(af.RARITIES) - set(RARITY_DROP_WEIGHT)
    extra = set(RARITY_DROP_WEIGHT) - set(af.RARITIES)
    if missing or extra:
        raise AssertionError(
            "the drop weight table does not match the rarity ladder: "
            f"missing {sorted(missing)}, unexpected {sorted(extra)}")


def _check_no_drop_weight_is_negative() -> None:
    for rarity, weight in RARITY_DROP_WEIGHT.items():
        if weight < 0.0:
            raise AssertionError(
                f"{rarity} has a drop weight of {weight}; a weight is a share "
                "and cannot be negative")


def _check_the_distribution_matches_the_weights() -> None:
    """Each rarity's share of drops is its weight's share of the reachable ones.

    This is the claim the whole module rests on -- that the cascade in
    `rarity_step_chance` really does turn a table of weights into the
    distribution those weights describe. It is not obvious from the arithmetic,
    and getting it wrong would bias the drops in a way nobody chose and nothing
    else would notice.
    """
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        spread = rarity_distribution(tier)
        # EVERY RUNG: none has a weight of zero since the cap was reversed on
        # 2026-12-16.
        reachable = len(af.RARITIES)
        total = sum(drop_weight(rarity_at_index(rung), tier)
                    for rung in range(1, reachable + 1))

        for index in range(1, reachable + 1):
            rarity = rarity_at_index(index)
            expected = drop_weight(rarity, tier) / total
            if abs(spread[rarity] - expected) > 1e-9:
                raise AssertionError(
                    f"at tier {tier}, {rarity} is {spread[rarity]:.6f} of "
                    f"drops against the {expected:.6f} its weight asks for")


def _check_difficulty_tier_one_is_the_sheet_untouched() -> None:
    """The per-tier shape starts where the workbook already is.

    THE WHOLE PER-TIER RULE RESTS ON THIS. `RARITY_DROP_WEIGHT` mirrors the Gear
    Rarity sheet and the sheet is authoritative, so a tier 1 shape that came out
    as anything other than the sheet's own figures would mean the sheet had
    stopped describing any tier at all, and the cross-check against it would be
    comparing two different things without saying so.

    IT COMPARES THE SHAPED WEIGHT AND NOT THE FINISHED ONE, and this check
    noticed the difference itself when the cap became a penalty on 2026-08-23.
    `drop_weight` also divides by the above-the-tier penalty, and at difficulty
    tier 1 that penalty is real: Superb sits two rungs above tier 1's own reach,
    so its finished weight is a quarter of the sheet's on purpose. The claim
    being made here is about the flattening only.
    """
    for rarity, weight in RARITY_DROP_WEIGHT.items():
        got = _shaped_weight(rarity, 1)
        if abs(got - weight) > 1e-9:
            raise AssertionError(
                f"at difficulty tier 1 {rarity}'s shaped weight is {got}, "
                f"against the {weight} the Gear Rarity sheet gives it")


def _check_the_ordinary_segment_is_where_the_gate_starts() -> None:
    """`ORDINARY_RARITIES` is the enchantment boundary, said one way only.

    The four ordinary rarities are exactly the ones with no upgrade-level gate.
    Writing that boundary down twice would let the gates move without the weights
    following, which would apply the ordinary segment's flattening to a rarity the
    design counts as enchanted and change every drop rate in the game silently.
    """
    for index in range(1, len(af.RARITIES) + 1):
        rarity = rarity_at_index(index)
        gated = RARITY_GEAR_LEVEL_GATE[rarity] > 0
        if gated != (index > ORDINARY_RARITIES):
            raise AssertionError(
                f"{rarity} is at rung {index} with an upgrade-level gate of "
                f"{RARITY_GEAR_LEVEL_GATE[rarity]}, which disagrees with "
                f"ORDINARY_RARITIES being {ORDINARY_RARITIES}")


def _check_the_enchanted_rarities_keep_their_share_at_every_tier() -> None:
    """The promise `drop_weight` makes: only the ordinary segment moves.

    THIS IS THE GUARD ON THE DECISION THE PROJECT OWNER MADE ON 2026-08-23. They
    chose to flatten the ordinary segment with depth while leaving Legendary at
    one in 204 and Cataclysmic at one in 25,531. Those two rates fall out of the
    scaling inside `drop_weight` rather than being written down anywhere, so
    nothing else in the project would notice them drifting.

    CHECKED AT THE TIERS WHERE NOTHING IS PENALISED, which is 7 and 8. Below
    them the above-the-tier penalty divides the enchanted rungs down on purpose,
    so their share is deliberately not the sheet's there and comparing it to the
    sheet would be checking that the penalty had been skipped.

    THIS IS WHY THAT MATTERS RATHER THAN BEING A CONVENIENCE. Two separate
    scalings act on the enchanted rungs and they must not be confused: the
    pinning, which undoes the per-tier flattening and is meant to leave their
    share alone, and the penalty, which is meant to move it. If the pinning ever
    started reading penalised weights it would undo the penalty as well, and the
    tiers below 7 would quietly go back to the sheet's figures.
    """
    penalty_free = [tier for tier in range(1, af.DIFFICULTY_TIERS + 1)
                    if highest_unpenalised_rarity(tier) == af.RARITIES[-1]]
    if not penalty_free:
        raise AssertionError(
            "no difficulty tier reaches the top of the ladder without a "
            "penalty, so the sheet's own figures describe no tier at all")

    whole_ladder = sum(RARITY_DROP_WEIGHT.values())

    for tier in penalty_free:
        spread = rarity_distribution(tier)

        for index in range(ORDINARY_RARITIES + 1, len(af.RARITIES) + 1):
            rarity = rarity_at_index(index)
            expected = RARITY_DROP_WEIGHT[rarity] / whole_ladder

            if abs(spread[rarity] - expected) > 1e-9:
                raise AssertionError(
                    f"at difficulty tier {tier}, where nothing is penalised, "
                    f"{rarity} is {spread[rarity]:.8f} of drops against the "
                    f"{expected:.8f} the Gear Rarity sheet's own weights give "
                    "it. Only the four ordinary rarities are meant to move "
                    "with the tier")


def _check_no_magic_find_can_wipe_out_a_rarity() -> None:
    """The promise issue #890 was fixed to keep, at magic find nobody can reach.

    THE FAULT THIS REPLACED. Magic find used to multiply each rung of the
    cascade, and a rung's chance stops at 1. Once a rung saturated, every rarity
    below it was impossible: a Boss at +300% dropped Masterful 97.6% of the time
    at difficulty tier 8 and nothing below it, and at tier 1 it dropped Quality
    100% of the time.

    WHY THIS CANNOT FAIL BY TUNING, ONLY BY THE SHAPE CHANGING BACK. Magic find
    now multiplies weights, every weight stays above zero, and a rung's share of
    the weight at or below it is therefore always under one. Moving it back onto
    the step chances is what this notices.
    """
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        # EVERY RUNG, since the cap of issue #2853 was reversed on 2026-12-16.
        reachable = len(af.RARITIES)

        for magic_find in (0.0, 300.0, 500.0, 5_000.0, 1_000_000.0):
            spread = rarity_distribution(tier, magic_find)

            for index in range(1, reachable + 1):
                rarity = rarity_at_index(index)
                if spread[rarity] <= 0.0:
                    raise AssertionError(
                        f"at difficulty tier {tier} with {magic_find}% magic "
                        f"find, {rarity} never drops at all even though the "
                        "tier can reach it. Magic find is not allowed to wipe "
                        "out a rarity")


def _check_magic_find_never_passes_its_ceiling() -> None:
    """However much is carried, it is worth less than `MAGIC_FIND_CEILING`.

    WHY IT IS CHECKED RATHER THAN READ OFF THE FORMULA. `mf * C / (mf + C)` is
    obviously under C, but the reason the ceiling exists is what the formula
    feeds: the multiplier is raised to `MAGIC_FIND_REACH`, so an unbounded figure
    there does not grow, it explodes. Losing the diminishing returns would leave
    every other check in this file passing.
    """
    for magic_find in (0.0, 1.0, 400.0, 5_000.0, 1_000_000.0, 1e12):
        effective = effective_magic_find(magic_find)

        if effective >= MAGIC_FIND_CEILING:
            raise AssertionError(
                f"{magic_find}% magic find comes out worth {effective}%, which "
                f"is not below the ceiling of {MAGIC_FIND_CEILING}%")
        if effective > magic_find:
            raise AssertionError(
                f"{magic_find}% magic find comes out worth {effective}%, which "
                "is more than was carried")

    # AND MORE IS ALWAYS WORTH MORE, or stacking it would stop paying at some
    # point and a character would be punished for finding another one.
    climbing = [effective_magic_find(mf)
                for mf in (0.0, 50.0, 100.0, 300.0, 1_000.0, 10_000.0)]
    if climbing != sorted(climbing) or len(set(climbing)) != len(climbing):
        raise AssertionError(
            f"magic find stops paying as it is stacked: {climbing}")


def _check_magic_find_only_ever_moves_the_mix_upward() -> None:
    """More magic find gives more of the rarest and less of the commonest.

    A CHECK ON THE DIRECTION, not on any figure, so it survives retuning
    `MAGIC_FIND_REACH`. Getting the exponent's sign or its ends the wrong way
    round would make magic find hand out junk, which nothing else here notices:
    every rarity would still drop and every distribution would still sum to one.
    """
    weakest = af.RARITIES[0]
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        # THE RAREST RARITY THERE IS: it drops at every tier again since 2026-12-16.
        best = af.RARITIES[-1]

        plain = rarity_distribution(tier, 0.0)
        lucky = rarity_distribution(tier, 300.0)

        if lucky[weakest] >= plain[weakest]:
            raise AssertionError(
                f"at difficulty tier {tier}, magic find left {weakest} at "
                f"{lucky[weakest]:.4f} of drops against {plain[weakest]:.4f} "
                "without it, so it is not moving the mix upward")

        if lucky[best] <= plain[best]:
            raise AssertionError(
                f"at difficulty tier {tier}, magic find left {best} at "
                f"{lucky[best]:.6f} of drops against {plain[best]:.6f} without "
                "it, so it is not helping the rarest thing this tier can reach")


def _check_a_deeper_tier_never_drops_more_of_the_weakest() -> None:
    """Everyday gets rarer as the difficulty tier rises, never commoner.

    WHAT ISSUE #886 ACTUALLY ASKED FOR, stated as a property rather than as a
    figure, so it holds whatever the two fall ratios are set to. Raising
    `ORDINARY_FALL_AT_DEEPEST` above `ORDINARY_FALL_AT_TIER_ONE` would put the
    curve back to front and make deep content drop MORE junk, which is the
    complaint rather than the fix.

    FROM TIER 2 ONWARD. Tier 1 reaches only two rarities and tier 2 three, so the
    cap alone moves the share between them and the comparison at the very bottom
    says nothing about the weights.
    """
    weakest = af.RARITIES[0]
    for tier in range(2, af.DIFFICULTY_TIERS):
        here = rarity_distribution(tier)[weakest]
        deeper = rarity_distribution(tier + 1)[weakest]
        if deeper > here + 1e-9:
            raise AssertionError(
                f"{weakest} is {deeper:.4f} of drops at difficulty tier "
                f"{tier + 1} against {here:.4f} at tier {tier}, so going "
                "deeper drops more of the weakest thing rather than less")


def _check_every_rarity_drops_at_every_difficulty_tier() -> None:
    """What the project owner asked for on 2026-08-23, and again on 2026-12-16, checked directly.

    THIS CHECK HAS SAID BOTH THINGS. It was `_check_nothing_drops_above_the_tier_cap`
    until 2026-08-23, this until 2026-11-24, then
    `_check_every_rarity_up_to_the_cap_drops_and_none_above_it` under the owner's
    hard cap (issue #2853), and this again since the owner reversed that cap on
    2026-12-16: "Rarity drops, strength by tier (Recommended)".

    WITH AND WITHOUT MAGIC FIND, up to magic find no character reaches, because
    they act on the same weights and could in principle cancel. They do not: the
    penalty divides and magic find multiplies, and neither can reach zero.
    """
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        for magic_find in (0.0, 300.0, 5_000.0, 1_000_000.0):
            spread = rarity_distribution(tier, magic_find)

            for rarity in af.RARITIES:
                if spread[rarity] <= 0.0:
                    raise AssertionError(
                        f"{rarity} never drops at difficulty tier {tier} with "
                        f"{magic_find}% magic find. Every rarity is meant to "
                        "drop at every tier")


def _check_a_drop_arrives_no_stronger_than_its_tier_allows() -> None:
    """The other half of the owner's ruling of 2026-12-16: strength follows the tier, not the rarity.

    THREE THINGS, at every tier and rarity. No drop arrives above its rarity's own
    gate, which would be a level nothing earned. None arrives above the gate of
    `tier_best_rarity`, which is the ruling itself: a tier 1 Cataclysmic is not
    +10. And a rarity at or below the tier's best arrives exactly at its gate, so
    no drop the hard cap of 2026-11-24 allowed changed level (rule C).
    """
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        ceiling = gear_level_gate(tier_best_rarity(tier))
        for rarity in af.RARITIES:
            level = arrival_gear_level(rarity, tier)
            gate = gear_level_gate(rarity)
            if level > gate or level > ceiling:
                raise AssertionError(
                    f"a {rarity} drop at difficulty tier {tier} arrives at +{level}, above its gate of +{gate} "
                    f"or the tier's ceiling of +{ceiling}")
            if rarity_index(rarity) <= rarity_index(tier_best_rarity(tier)) and level != gate:
                raise AssertionError(
                    f"a {rarity} drop at difficulty tier {tier} arrives at +{level}, not its gate of +{gate}, "
                    "though the tier's best rarity reaches it")


def _check_going_above_the_tier_costs_something() -> None:
    """The other half: nothing is forbidden, but depth still has to be worth it.

    A PENALTY OF 1 WOULD PASS EVERY OTHER CHECK IN THIS FILE. Every rarity would
    still drop at every tier, every distribution would still sum to one, and a
    tier 1 character would find Cataclysmic items exactly as often as a tier 8
    one. This is what notices.
    """
    if RARITY_PENALTY_ABOVE_THE_TIER <= 1.0:
        raise AssertionError(
            f"the above-the-tier penalty is {RARITY_PENALTY_ABOVE_THE_TIER}, "
            "which does not make a rarity above the tier any rarer")
    if RARITY_PENALTY_ABOVE_THE_TIERS_BEST <= 1.0:
        raise AssertionError(
            f"the penalty above the tier's best is {RARITY_PENALTY_ABOVE_THE_TIERS_BEST}, "
            "which does not make a rarity above the tier's best any rarer")

    rarest = af.RARITIES[-1]
    shallow = rarity_distribution(1)[rarest]
    deep = rarity_distribution(af.DIFFICULTY_TIERS)[rarest]

    if deep <= shallow:
        raise AssertionError(
            f"{rarest} is {deep:.10f} of drops at the deepest difficulty tier "
            f"against {shallow:.10f} at the first, so going deeper does not "
            "make the rarest thing in the game any likelier")

    # AND THE TWO DEEPEST TIERS PAY NOTHING, which is what keeps every figure
    # the 2026-08-18 decision set intact.
    for tier in (af.DIFFICULTY_TIERS - 1, af.DIFFICULTY_TIERS):
        for rarity in af.RARITIES:
            if penalty_above_the_tier(rarity, tier) != 1.0:
                raise AssertionError(
                    f"{rarity} is penalised at difficulty tier {tier}, which "
                    "reaches the top of the ladder on its own")


def _check_a_distribution_always_sums_to_one() -> None:
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        for magic_find in (0.0, 50.0, 100.0, 400.0, 1000.0):
            total = sum(rarity_distribution(tier, magic_find).values())
            if abs(total - 1.0) > 1e-9:
                raise AssertionError(
                    f"at tier {tier} with {magic_find}% magic find the "
                    f"distribution sums to {total}, not 1")


def _check_every_gear_slot_has_a_socket_maximum() -> None:
    """Every slot a drop can be for, so nothing rolls sockets it has no cap on."""
    covered = set(MAX_SOCKETS_BY_SLOT) | {"Weapon"}
    missing = set(af.GEAR_SLOTS) - covered
    extra = set(MAX_SOCKETS_BY_SLOT) - set(af.GEAR_SLOTS)
    if missing or extra:
        raise AssertionError(
            "the socket maximum table does not match the gear slots: "
            f"missing {sorted(missing)}, unexpected {sorted(extra)}")


def _check_two_one_handed_weapons_match_a_two_hander() -> None:
    """The design's own rule, and the reason a one-hander has three rather than
    some other number: "Every loadout gives the same maximum gem sockets"."""
    one = MAX_SOCKETS_BY_WEAPON_HANDS[1] * 2
    two = MAX_SOCKETS_BY_WEAPON_HANDS[2]
    if one != two:
        raise AssertionError(
            f"two one-handed weapons carry {one} sockets against a two-hander's "
            f"{two}, so one loadout is worth more sockets than the other")


def _check_the_socket_maxima_add_up_to_the_design_total() -> None:
    """41 across the gear, plus four potion slots, is the 45 the design states.

    THE CHECK THAT MAKES THIS TABLE MORE THAN A COPY. Every number in it is
    restated from the design document, and a restated number can be mistyped. The
    total is stated separately in the same document and in
    `player_power.TOTAL_SOCKETS`, so it catches a single wrong entry.
    """
    worn = sum(most * (RINGS_WORN if slot == "Ring" else 1)
               for slot, most in MAX_SOCKETS_BY_SLOT.items())
    worn += MAX_SOCKETS_BY_WEAPON_HANDS[2]

    total = worn + POTION_SOCKETS
    if total != player_power.TOTAL_SOCKETS:
        raise AssertionError(
            f"the socket maxima add up to {total} across all equipment, and the "
            f"design says {player_power.TOTAL_SOCKETS}")


def _check_every_rarity_has_a_residue_band() -> None:
    missing = set(af.RARITIES) - set(RARITY_RESIDUE_BAND)
    extra = set(RARITY_RESIDUE_BAND) - set(af.RARITIES)
    if missing or extra:
        raise AssertionError(
            "the residue band table does not match the rarity ladder: "
            f"missing {sorted(missing)}, unexpected {sorted(extra)}")


def _check_every_band_runs_upward_from_above_zero() -> None:
    for rarity, (lowest, highest) in RARITY_RESIDUE_BAND.items():
        if not 0.0 < lowest <= highest:
            raise AssertionError(
                f"{rarity} has a residue band of {lowest} to {highest}, which "
                "is not a band running upward from above zero")


def _check_no_residue_band_falls_as_rarity_rises() -> None:
    """A better item is never cheaper to improve at either end of its band."""
    bands = [RARITY_RESIDUE_BAND[rarity] for rarity in af.RARITIES]
    for lower, higher in zip(bands, bands[1:], strict=False):
        if higher[0] < lower[0] or higher[1] < lower[1]:
            raise AssertionError(
                f"the residue bands fall somewhere along the ladder: {bands}")


def _check_every_enemy_rarity_has_a_drop_rate() -> None:
    """Both columns, and the same six. A rarity in one and not the other would
    drop items with no magic find, or none with plenty."""
    if set(ENEMY_GEAR_DROPS) != set(ENEMY_MAGIC_FIND):
        raise AssertionError(
            "the enemy drop rate and magic find tables cover different "
            f"rarities: {sorted(set(ENEMY_GEAR_DROPS) ^ set(ENEMY_MAGIC_FIND))}")


def _check_a_better_enemy_never_drops_less() -> None:
    """Both columns rise together down the ladder. A rarer enemy that dropped
    fewer or worse items would be a typo, and nothing else would report it."""
    rarities = list(ENEMY_GEAR_DROPS)
    for below, above in zip(rarities[:-1], rarities[1:], strict=True):
        if ENEMY_GEAR_DROPS[above] <= ENEMY_GEAR_DROPS[below]:
            raise AssertionError(
                f"a {above} is rarer than a {below} and drops no more: "
                f"{ENEMY_GEAR_DROPS[above]} against {ENEMY_GEAR_DROPS[below]}")
        if ENEMY_MAGIC_FIND[above] <= ENEMY_MAGIC_FIND[below]:
            raise AssertionError(
                f"a {above} is rarer than a {below} and adds no more magic "
                f"find: {ENEMY_MAGIC_FIND[above]} against "
                f"{ENEMY_MAGIC_FIND[below]}")


def _check_a_common_kill_adds_no_magic_find() -> None:
    """The baseline both columns are read against. A Common enemy that raised
    rarity would make the whole ladder mean something else."""
    first = next(iter(ENEMY_MAGIC_FIND))
    if ENEMY_MAGIC_FIND[first] != 0.0:
        raise AssertionError(
            f"the weakest enemy rarity, {first}, adds "
            f"{ENEMY_MAGIC_FIND[first]} magic find rather than none")


def _check_every_kill_can_drop_something() -> None:
    """A rate of zero would make that rarity drop nothing whatever the player's
    loot quantity, because loot quantity multiplies."""
    empty = sorted(r for r, rate in ENEMY_GEAR_DROPS.items() if rate <= 0.0)
    if empty:
        raise AssertionError(
            f"these enemy rarities drop nothing at all: {empty}. Loot quantity "
            "multiplies the rate, so no amount of it would help.")


_check_every_rarity_has_a_gear_level_gate()
_check_the_gates_only_ever_rise()
_check_no_gate_is_out_of_reach()
_check_every_rarity_has_a_residue_band()
_check_every_band_runs_upward_from_above_zero()
_check_no_residue_band_falls_as_rarity_rises()
_check_every_gear_slot_has_a_socket_maximum()
_check_two_one_handed_weapons_match_a_two_hander()
_check_the_socket_maxima_add_up_to_the_design_total()
_check_every_rarity_has_a_drop_weight()
_check_no_drop_weight_is_negative()
_check_the_ordinary_segment_is_where_the_gate_starts()
_check_difficulty_tier_one_is_the_sheet_untouched()
_check_the_distribution_matches_the_weights()
_check_the_enchanted_rarities_keep_their_share_at_every_tier()
_check_a_deeper_tier_never_drops_more_of_the_weakest()
_check_no_magic_find_can_wipe_out_a_rarity()
_check_magic_find_never_passes_its_ceiling()
_check_magic_find_only_ever_moves_the_mix_upward()
_check_every_rarity_drops_at_every_difficulty_tier()
_check_a_drop_arrives_no_stronger_than_its_tier_allows()
_check_going_above_the_tier_costs_something()
_check_a_distribution_always_sums_to_one()
_check_every_enemy_rarity_has_a_drop_rate()
_check_a_better_enemy_never_drops_less()
_check_a_common_kill_adds_no_magic_find()
_check_every_kill_can_drop_something()
_check_every_enemy_rarity_drops_materials()
_check_a_better_enemy_never_drops_fewer_materials()
_check_every_material_tier_has_a_weight()
_check_no_material_tier_gets_commoner_as_it_rises()
_check_no_material_tier_overtakes_the_one_below_it()
_check_the_material_distribution_sums_to_one()


def _check_gems_follow_the_gear_column() -> None:
    """Every enemy rarity drops gems, at the gear column times the measured share."""
    if set(ENEMY_GEM_DROPS) != set(ENEMY_GEAR_DROPS):
        raise AssertionError(
            "the gem and gear drop tables cover different enemy rarities: "
            f"{sorted(set(ENEMY_GEM_DROPS) ^ set(ENEMY_GEAR_DROPS))}")
    for rarity, gems in ENEMY_GEM_DROPS.items():
        # A MILLIONTH, because both tables are written to six places.
        if abs(gems - ENEMY_GEAR_DROPS[rarity] * GEM_DROPS_PER_GEAR_DROP) > 1e-6:
            raise AssertionError(
                f"a {rarity} drops {gems} gems against "
                f"{ENEMY_GEAR_DROPS[rarity]} x {GEM_DROPS_PER_GEAR_DROP}")


_check_gems_follow_the_gear_column()
