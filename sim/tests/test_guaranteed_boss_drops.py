"""The items a placed Boss always drops, `loot.guaranteed_boss_drops`. Issue #3047.

THE OWNER, 2026-12-02, verbatim "Yes, as proposed (Rec.)", after "Nobody likes doing a hard fight and getting nothing
for it": a dungeon's last-floor Boss guarantees 2 + floor(floors / 10) items, 1 + floor(floors / 20) of them at the
tier's best droppable rarity and the rest one rung below; a Boss on an Elite floor that is not the last guarantees 1,
one rung below. The rows below are worked by hand from that sentence, not from the function.
"""

from __future__ import annotations

import pytest

from cataclysm_sim import affixes as af
from cataclysm_sim import loot

#: floors, last floor, how many at the best, how many one rung below. The same rows as the Unreal test
#: `Cataclysm.PlacedBoss.TheGuaranteedCountsAreTheRuledOnes`; `tools/tests/test_bosses_placed_and_paid.py` holds the two
#: tables equal.
RULED_ROWS = (
    (5, True, 1, 1), (10, True, 1, 2), (19, True, 1, 2), (20, True, 2, 2), (25, True, 2, 2),
    (40, True, 3, 3), (60, True, 4, 4), (0, True, 1, 1), (-3, True, 1, 1), (25, False, 0, 1),
    (60, False, 0, 1),
)


@pytest.mark.parametrize("tier", range(1, af.DIFFICULTY_TIERS + 1))
@pytest.mark.parametrize(("floors", "last", "at_best", "below"), RULED_ROWS)
def test_the_counts_are_the_ruled_ones_at_every_tier(tier, floors, last, at_best, below):
    best = loot.highest_droppable_rarity(tier)
    one_below = loot.rarity_at_index(loot.rarity_index(best) - 1)
    got = loot.guaranteed_boss_drops(tier, floors, last)
    assert got.get(best, 0) == at_best
    assert got.get(one_below, 0) == below
    assert sum(got.values()) == at_best + below, f"a rarity other than the best and the one below: {got}"


def test_the_dungeon_sizes_the_proposal_named():
    """The proposal's worked sizes: an Outpost of 5 to 10 floors 2 or 3 (1 at the best), a Bulwark of 15 to 25 3 or 4
    (1 or 2), a Sanctuary of 25 to 40 4 to 6 (2 or 3), a Pillar of 40 to 60 6 to 8 (3 or 4)."""
    best = loot.highest_droppable_rarity(8)
    for floors, total, at_best in ((5, 2, 1), (10, 3, 1), (15, 3, 1), (25, 4, 2), (40, 6, 3), (60, 8, 4)):
        got = loot.guaranteed_boss_drops(8, floors, True)
        assert (sum(got.values()), got[best]) == (total, at_best), floors


def test_depth_never_makes_a_boss_pay_less():
    """Depth is the reward axis: one floor deeper never takes an item away, at the best or in all."""
    for tier in range(1, af.DIFFICULTY_TIERS + 1):
        best = loot.highest_droppable_rarity(tier)
        before = loot.guaranteed_boss_drops(tier, 1, True)
        for floors in range(2, 151):
            now = loot.guaranteed_boss_drops(tier, floors, True)
            assert sum(now.values()) >= sum(before.values()), (tier, floors)
            assert now[best] >= before[best], (tier, floors)
            before = now


def test_a_tier_outside_the_ladder_is_refused():
    for tier in (0, af.DIFFICULTY_TIERS + 1):
        with pytest.raises(ValueError):
            loot.guaranteed_boss_drops(tier, 10, True)
