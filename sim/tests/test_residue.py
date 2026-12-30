"""Tests for the Consumption Threshold, in `sim/cataclysm_sim/residue.py`.

THE RULE, 2026-12-30: 1.1 times a full set of the best rarity the tier drops, as it drops. The project owner, 2026-12-28:
"Right now I can't even equip a full set of gear without already being at the limit." `docs/DECISIONS.md`, 2026-12-30.
"""

from __future__ import annotations

import pytest

from cataclysm_sim import affixes as af
from cataclysm_sim import loot, residue

TIERS = range(1, af.DIFFICULTY_TIERS + 1)

#: Written out, so a moved band or factor fails here by name.
RULED = {1: 4000, 2: 5000, 3: 6000, 4: 7000, 5: 8000, 6: 8350, 7: 8700, 8: 9000}


def test_the_thresholds_are_the_ruled_ones():
    assert {tier: residue.consumption_threshold(tier) for tier in TIERS} == RULED


def test_a_full_set_of_the_tiers_best_rarity_fits_with_a_tenth_to_spare():
    """THE TEST THAT FAILS IF THE OLD LIMITS COME BACK: tier 1's was 1,950, against 3,600 for a full Masterful set. Worked
    out from the bands here, not through the module's own helper: eighteen pieces of rarity number tier + 3."""
    for tier in TIERS:
        rarity = af.RARITIES[min(tier + 3, len(af.RARITIES)) - 1]
        lowest, highest = loot.RARITY_RESIDUE_BAND[rarity]
        worn = 18 * (lowest + highest) / 2.0
        assert residue.best_set_worn_residue(tier) == pytest.approx(worn), tier
        assert worn * 1.1 <= residue.consumption_threshold(tier) + 1e-6, f"a full {rarity} set does not fit at tier {tier}"


def test_the_owners_fully_geared_characters_of_the_first_two_tiers_fit():
    """The owner's ruling of 2026-12-12: all Masterful in tier 1 and all Legendary in tier 2."""
    assert loot.tier_best_rarity(1) == "Masterful" and residue.best_set_worn_residue(1) == pytest.approx(3600.0)
    assert loot.tier_best_rarity(2) == "Legendary" and residue.best_set_worn_residue(2) == pytest.approx(4500.0)


def test_there_is_one_threshold_per_tier_and_it_rises():
    thresholds = [residue.consumption_threshold(tier) for tier in TIERS]
    assert len(thresholds) == 8
    assert all(later > earlier for earlier, later in zip(thresholds, thresholds[1:], strict=False)), thresholds


def test_the_tenth_to_spare_is_still_worth_reaching_the_threshold_with():
    """The double has to stay possible: what is left after a best set is at most a quarter of that set, so crafting on it
    can cross. The Forge adds 25 for an upgrade level and up to 50 for one craft on an affix."""
    for tier in TIERS:
        spare = residue.consumption_threshold(tier) - residue.best_set_worn_residue(tier)
        assert 0 < spare <= 0.25 * residue.best_set_worn_residue(tier), tier


def test_the_table_has_one_row_per_tier_and_agrees_with_the_functions():
    rows = residue.table()
    assert [row[0] for row in rows] == list(TIERS)
    for tier, rarity, worn, threshold in rows:
        assert rarity == loot.tier_best_rarity(tier)
        assert worn == residue.best_set_worn_residue(tier)
        assert threshold == residue.consumption_threshold(tier)
