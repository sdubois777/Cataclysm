"""What the game builds a creature with: the design's enemy score, eased four ways.

ISSUE #1569. The project owner, 2026-09-11: creature health and damage come from
the design's enemy score on each floor. Ruled 2026-10-30, the fourth on
2026-12-21, and all four live in
`enemy_stats.strength_score` / `strength_on_floor` and the game's copy, never in
`scoring.py`:

1. the tier relief of #1425 is subtracted from the score;
2. the score is never below the same creature on floor 1 of a 12-floor dungeon
   of the same kind;
3. damage is multiplied by a figure for the tier: at tier 1 by the ring the
   dungeon was rolled on (0.05 on an Outpost, 0.10 on a Bulwark, 0.12 on a
   Sanctuary, 0.07 on the Pillar, since issue #2865; the ring since issue #2749;
   it was 0.20 until then),
   by the ring at tier 2 too since 2026-12-19, and at tiers 3 to 8 since
   2026-12-21 (0.429 at tier 3 rising evenly to 1.00 at tier 8, on every ring,
   until then);
4. health is multiplied by a figure for the tier since 2026-12-21, one at tiers
   1 and 2.

`stats_on_floor` stays the design's figure, because `affixes.py` anchors the
player's offence on it.
"""
from __future__ import annotations

import pytest

from cataclysm_sim import enemy_stats as es
from cataclysm_sim import scoring
from cataclysm_sim.config import TuningConfig


def test_the_damage_scale_is_a_twentieth_at_tier_one_and_each_tiers_own_figure_after():
    """Issue #2749, ruled 2026-11-19: tier 1 is 0.05, refitted to a character that starts at level 1. Tier 2 is its
    own figure since 2026-12-19 (`docs/DECISIONS.md`), fitted to the character that just beat tier 1's arena boss: 0.0208
    on every ring, then later that day 0.0157 on an Outpost, rising by ring; it was the line's 0.314. Tiers 3 to 8 are
    scaled from tier 2 since 2026-12-21 and re-fitted from the owner's play since 2026-12-30; they were on the line
    rising evenly from 0.20 at tier 1 to one at tier 8. Typed rather than read from the constants, so a moved constant fails here."""
    assert es.damage_scale(1) == pytest.approx(0.05)
    # 11.7 TIMES 0.0157 SINCE 2026-12-20, the owner's "Flat 11.7x now".
    assert es.damage_scale(2) == pytest.approx(0.1842)
    # SCALED FROM TIER 2 SINCE 2026-12-21, the owner's "scale it through the rest of the tiers", and since 2026-12-30
    # twice that at tier 3 and 2.8 times it from tier 4: the owner's "i'm just breezing through 3 and 4".
    assert [es.damage_scale(t) for t in range(3, 9)] == pytest.approx(
        [0.2242, 0.2657, 0.2372, 0.2108, 0.2344, 0.2624])
    # Held at the ends, as the game's DamageScale clamps.
    assert es.damage_scale(0) == es.damage_scale(1)
    assert es.damage_scale(9) == es.damage_scale(8)


def test_at_tier_one_the_damage_scale_rises_by_the_ring_the_dungeon_was_rolled_on():
    """Issue #2749's ring slice. The project owner, 2026-11-19: "Rise by city ring" -- Outpost dungeons stay at 0.05,
    Bulwark and Sanctuary dungeons hit harder. The coordinating session ruled the figures the same day, 0.11, 0.13 and
    0.10 on the Pillar, and on 2026-11-24 lowered them by the same rule to 0.10, 0.12 and 0.07 after the surge rulings
    of issue #2865, provisionally until issue #2853. Typed, so a moved constant fails here."""
    assert es.damage_scale(1, "Outpost") == pytest.approx(0.05)
    assert es.damage_scale(1, "Bulwark") == pytest.approx(0.10)
    assert es.damage_scale(1, "Sanctuary") == pytest.approx(0.12)
    assert es.damage_scale(1, "Pillar") == pytest.approx(0.07)
    # With no ring named, an Outpost's: the sandbox and a walk with no empire dungeon behind it.
    assert es.damage_scale(1) == es.damage_scale(1, "Outpost")
    # A ring may be passed as the simulation's own `CityTier`.
    from cataclysm_sim.config import CityTier
    assert es.damage_scale(1, CityTier.SANCTUARY) == es.damage_scale(1, "Sanctuary")


def test_every_tier_rises_by_ring_on_tier_ones_ratios():
    """Ruled 2026-11-19: tiers 2 to 8 do not rise by ring in this slice. Reversed for tier 2 on 2026-12-19, after the
    owner's "same with normal mobs", and for tiers 3 to 8 on 2026-12-21, when they were scaled from tier 2: every tier
    from 2 rises by ring on tier 1's ratios. Each figure of 2026-12-30 is rounded to four decimal places by itself, so a
    ratio holds to within 0.00015."""
    for tier in range(3, 9):
        outpost = es.damage_scale(tier)
        for ring, ratio in (("Bulwark", 2.0), ("Sanctuary", 2.4), ("Pillar", 1.4)):
            assert es.damage_scale(tier, ring) == pytest.approx(outpost * ratio, abs=1.5e-4), (tier, ring)


def test_an_unknown_ring_is_refused_rather_than_read_as_an_outpost():
    with pytest.raises(ValueError):
        es.damage_scale(1, "Capital")


def test_the_ring_moves_a_creatures_damage_and_nothing_else():
    outpost = es.strength_on_floor("Elite", 1, "Basic", "None", 12, 6, kind="Brute")
    bulwark = es.strength_on_floor("Elite", 1, "Basic", "None", 12, 6, kind="Brute", ring="Bulwark")
    assert bulwark.health == outpost.health
    assert bulwark.armor == outpost.armor
    assert bulwark.score == outpost.score
    assert bulwark.damage_per_hit == pytest.approx(outpost.damage_per_hit * 0.10 / 0.05)


def test_the_relief_is_taken_off_the_score():
    """THE CASE: at tier 4, the middle floor of a deep dungeon, where the minimum
    does not reach, the strength is the design's score less 0.45 tier widths."""
    design = scoring.enemy_scores(4, "Basic", "None", 50, 25)["Common"]
    relief = TuningConfig().content_relief(4) * scoring.tier_width(4)
    assert relief > 0
    assert es.strength_score("Common", 4, "Basic", "None", 50, 25) == pytest.approx(design - relief)


def test_control_tier_one_has_no_relief():
    design = scoring.enemy_scores(1, "Basic", "None", 50, 25)["Common"]
    assert es.strength_score("Common", 1, "Basic", "None", 50, 25) == pytest.approx(design)


def test_an_early_floor_of_a_deep_dungeon_is_lifted_to_floor_one_of_a_twelve_floor_one():
    """THE CASE: floor 1 of a 50-floor tier-1 dungeon scores below nothing in the
    design; the game builds it as floor 1 of a 12-floor dungeon."""
    assert scoring.enemy_scores(1, "Basic", "None", 50, 1)["Common"] < 0
    twelve = scoring.enemy_scores(1, "Basic", "None", 12, 1)["Common"]
    assert twelve > 0
    assert es.strength_score("Common", 1, "Basic", "None", 50, 1) == pytest.approx(twelve)


def test_control_a_floor_above_the_minimum_is_not_moved():
    design = scoring.enemy_scores(1, "Basic", "None", 50, 10)["Common"]
    assert design > scoring.enemy_scores(1, "Basic", "None", 12, 1)["Common"]
    assert es.strength_score("Common", 1, "Basic", "None", 50, 10) == pytest.approx(design)


def test_damage_and_health_are_scaled_and_armour_is_the_design_conversion_at_that_score():
    built = es.strength_on_floor("Legendary", 3, "Basic", "None", 12, 6, kind="Brute")
    at_that_score = es.stats_for("Legendary", built.score, "Brute", tier=3)
    # HEALTH TAKES THE TIER'S HEALTH SCALE SINCE 2026-12-21 and the Herald and Legendary half at every tier.
    assert built.health == pytest.approx(at_that_score.health * es.health_scale(3) * 0.5)
    assert built.armor == pytest.approx(at_that_score.armor)
    assert built.damage_per_hit == pytest.approx(at_that_score.damage_per_hit * es.damage_scale(3) * 0.5)


def test_the_design_figure_the_offence_is_anchored_on_is_not_eased():
    """`affixes.py` anchors the player's damage on `stats_on_floor`; the ease must
    not reach it, or re-deriving the offence would take the ease back out."""
    design = es.stats_on_floor("Common", 8, "Cataclysm")
    built = es.strength_on_floor("Common", 8, "Cataclysm")
    assert design.score == scoring.enemy_scores(8, "Cataclysm", "None", 50, 50)["Common"]
    assert built.score < design.score
