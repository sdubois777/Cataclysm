"""The Consumption Threshold: how much Worn Residue is too much, at each tier.

Worn Residue is the sum of the Cataclysmic Residue on every equipped item.
Crossing the Consumption Threshold marks the character, and a corrupted double
hunts it on the next dungeon floor; losing to that double ends the run.

THE RULE, SINCE 2026-12-30: 1.1 TIMES A FULL SET OF THE BEST RARITY THE TIER
DROPS. Eighteen pieces at the middle of that rarity's drop band, times 1.1,
rounded up to a whole hundred. The best rarity is `loot.tier_best_rarity`,
rarity number tier + 3: Masterful at tier 1, Legendary at tier 2, Mythical,
Ascendant, and Cataclysmic from tier 5. So a best set fits as it drops, with a
tenth to spare, and crafting on it is what brings the corrupted double.

WHY. The project owner, 2026-12-28: "We need to up the limits on corruption. At
least in t1 and t2. Right now I can't even equip a full set of gear without
already being at the limit." And their ruling of 2026-12-12 is that a fully
geared tier 1 character wears all Masterful and a tier 2 character all
Legendary, so those sets have to fit. The rule is the coordinating session's.

TIERS 6 TO 8 ARE STATED, NOT COMPUTED. The best rarity stops rising at tier 5
and the pieces go on being crafted, so their thresholds rise by judgement:
8,350, 8,700 and 9,000.

WHAT IT REPLACED. From 2026-08-18 the threshold was a share of the least Worn
Residue a character could reach the tier's expected gear with, by crafting the
worst drops all the way up. A player who wore what they found was at that limit
with a first full set at tier 1. `docs/DECISIONS.md`, 2026-08-18 and 2026-12-30.
"""

from __future__ import annotations

import math

from . import affixes as af
from . import loot, player_power

# --------------------------------------------------------------------------
# The threshold itself
# --------------------------------------------------------------------------

#: The threshold over a full set of the tier's best rarity as it drops: a tenth to spare.
THRESHOLD_OVER_A_BEST_SET = 1.1

#: The threshold is rounded UP to a multiple of this, so it reads as a designed number and the tenth is never less.
THRESHOLD_ROUNDING = 100

#: Tiers 6 to 8, whose best rarity is tier 5's: stated, a judgement of the coordinating session, 2026-12-30.
THRESHOLDS_PAST_THE_LAST_RARITY = {6: 8350, 7: 8700, 8: 9000}


def best_set_worn_residue(tier: int) -> float:
    """Worn Residue of eighteen pieces of the tier's best rarity as they drop, each at the middle of its band."""
    lowest, highest = loot.residue_band(loot.tier_best_rarity(tier))
    return player_power.GEAR_PIECES * (lowest + highest) / 2.0


def consumption_threshold(tier: int) -> int:
    """The Worn Residue at which a character is marked, at this difficulty tier."""
    if tier in THRESHOLDS_PAST_THE_LAST_RARITY:
        return THRESHOLDS_PAST_THE_LAST_RARITY[tier]
    # ROUNDED BEFORE THE CEILING: 4,500 x 1.1 is 4,950.000000000001 in floating point.
    exact = round(best_set_worn_residue(tier) * THRESHOLD_OVER_A_BEST_SET, 6)
    return math.ceil(exact / THRESHOLD_ROUNDING) * THRESHOLD_ROUNDING


def table() -> list[tuple[int, str, float, int]]:
    """One row per difficulty tier, for the design document and for tests: (tier, the best rarity it drops, the Worn
    Residue of a full set of it as it drops, the threshold)."""
    return [(tier, loot.tier_best_rarity(tier), best_set_worn_residue(tier), consumption_threshold(tier))
            for tier in range(1, af.DIFFICULTY_TIERS + 1)]


# --------------------------------------------------------------------------
# Checks that run on import, the same way affixes.py and loot.py do it.
# --------------------------------------------------------------------------

def _check_the_threshold_only_ever_rises() -> None:
    """A threshold that fell would mark a better-equipped character sooner."""
    previous = 0
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        here = consumption_threshold(tier)
        if here <= previous:
            raise AssertionError(f"the Consumption Threshold at tier {tier} is {here}, not above the {previous} at "
                                 f"tier {tier - 1}")
        previous = here


def _check_a_best_set_fits_with_a_tenth_to_spare() -> None:
    """The rule itself, at every tier, the three stated ones included."""
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        needed = round(best_set_worn_residue(tier) * THRESHOLD_OVER_A_BEST_SET, 6)
        if consumption_threshold(tier) < needed:
            raise AssertionError(f"at tier {tier} the threshold {consumption_threshold(tier)} is under the {needed:.0f} "
                                 "a full set of the tier's best rarity needs with a tenth to spare")


_check_the_threshold_only_ever_rises()
_check_a_best_set_fits_with_a_tenth_to_spare()


if __name__ == "__main__":  # pragma: no cover
    print("The Consumption Threshold, per difficulty tier")
    print()
    print(f"  {'tier':<6}{'best rarity':<14}{'a full set':>11}{'threshold':>11}{'to spare':>10}")
    for tier, rarity, worn, threshold in table():
        print(f"  {tier:<6}{rarity:<14}{worn:>11,.0f}{threshold:>11,}{threshold - worn:>10,.0f}")
