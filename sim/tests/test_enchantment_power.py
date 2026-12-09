"""The enchantment power model draws as the game draws and adds to the reference character as an affix would.

`cataclysm_sim/enchantment_power.py` measures what enchantments added on top of 4 affixes do to the two figures the
creature fit was made against. These check the parts a wrong number would come from: the draw's constants against
the game's header, the draw rule on a pool small enough to work out by hand, the classifier covering every row, the
model reproducing the reference character with nothing added, and an enchantment moving the hit exactly as the same
affix does.
"""
from __future__ import annotations

import contextlib
import io
import math
import pathlib
import re
import runpy
from collections import Counter

import pytest

from cataclysm_sim import affixes as af
from cataclysm_sim import damage as dmg
from cataclysm_sim import enchantment_power as ep
from cataclysm_sim import player_damage as pd
from cataclysm_sim import reference_build as rb

SIM_ROOT = pathlib.Path(__file__).resolve().parents[1]
HEADER = SIM_ROOT.parent / "game" / "Source" / "Cataclysm" / "Items" / "CataclysmDropRoll.h"


def _constant(name: str) -> str:
    match = re.search(rf"static constexpr float {name} = ([^;]+);", HEADER.read_text(encoding="utf-8"))
    assert match, f"{name} is not declared in {HEADER.name}"
    return match.group(1).strip()


# --------------------------------------------------------------------------
# The draw
# --------------------------------------------------------------------------

def test_the_draw_constants_are_the_games():
    """The band step, the weight range and the two skill weights, read out of `CataclysmDropRoll.h`."""
    step = float(_constant("EnchantmentWeightStep").rstrip("f"))
    lowest = float(_constant("LowestEnchantmentWeight").rstrip("f"))
    highest = float(_constant("HighestEnchantmentWeight").rstrip("f"))
    assert sorted(ep.BAND_ODDS) == list(range(int(lowest), int(highest) + 1))
    for weight, odds in ep.BAND_ODDS.items():
        assert odds == step ** (weight - lowest), f"weight {weight}"
    assert _constant("FavouredSkillEnchantmentWeight") == f"{ep.FAVOURED_SKILL_WEIGHT:.1f}f"
    assert _constant("UnheldSkillEnchantmentWeight") == "1.0f / 32.0f"
    assert ep.UNHELD_SKILL_WEIGHT == 1.0 / 32.0


def _row(name: str, weight: int, stat: str, value: float, *, negative: bool = False,
         tags: tuple[str, ...] = ()) -> ep.Row:
    effect = ep.Effect(stat=stat, kind="flat", low=value, high=value, required=(), condition="", scale="",
                       scale_max_steps=0, action="", every_seconds=0.0, every_nth=0, stack_seconds=0.0)
    return ep.Row(name=name, text=name, weight=weight, tags=tags, negative=negative, set_id=0, is_set=False,
                  effects=(effect,))


def test_a_benefit_band_is_drawn_by_its_odds_and_its_drawback_at_its_weight_or_harsher():
    """One benefit and one drawback in each band, each worth a power of ten, so the expectation shows every band's
    probability as its own digit. The benefit's band is drawn 1:4:16:64; the drawback's from band 1 up to the
    benefit's, renormalised."""
    positives = tuple(_row(f"P{b}", b, "max_health", 10.0 ** b) for b in ep.BAND_ODDS)
    negatives = tuple(_row(f"N{b}", b, "armor", -(10.0 ** b), negative=True) for b in ep.BAND_ODDS)
    pair = ep.slot_pair("Chest", pool=ep.Pool(positives, negatives))
    odds = ep.BAND_ODDS
    total = sum(odds.values())
    benefit = sum(odds[b] / total * 10.0 ** b for b in odds)
    drawback = 0.0
    for b in odds:
        below = [d for d in odds if d <= b]
        drawback += odds[b] / total * sum(odds[d] / sum(odds[x] for x in below) * 10.0 ** d for d in below)
    assert pair.contribution[("max_health", "flat")] == pytest.approx(benefit)
    assert pair.contribution[("armor", "flat")] == pytest.approx(-drawback)
    # CONTROL: a drawback drawn from every band regardless of the benefit's would give a different figure.
    unfloored = sum(odds[d] / total * 10.0 ** d for d in odds)
    assert -pair.contribution[("armor", "flat")] != pytest.approx(unfloored)


def test_a_skill_row_weighs_what_its_slot_and_the_held_weapon_give_it():
    """`EnchantmentRowWeightOn`: the held Demonic Greatsword's own row weighs 4 on a weapon and a ring and nothing
    elsewhere; another weapon's row weighs nothing on a weapon and 1/32 on a ring; a generic row weighs 1 anywhere."""
    own = _row("own", 3, "armor", 1.0, tags=("Item.Weapon.Greatsword", "Element.Demonic", "Slot.Heavy"))
    other = _row("other", 3, "armor", 1.0, tags=("Item.Weapon.Crossbow", "Element.Death", "Slot.Heavy"))
    aura = _row("aura", 3, "armor", 1.0, tags=("Element.Demonic", "Slot.Aura"))
    generic = _row("generic", 3, "armor", 1.0, tags=("Stat.Defense.Armor",))
    weapon_only = _row("weapon only", 3, "armor", 1.0, tags=("Item.Slot.Weapon",))
    assert [ep.weight_on(own, s) for s in ("Weapon", "Ring", "Chest")] == [4.0, 4.0, 0.0]
    assert [ep.weight_on(other, s) for s in ("Weapon", "Ring", "Chest")] == [0.0, 1.0 / 32.0, 0.0]
    assert [ep.weight_on(aura, s) for s in ("Weapon", "Ring", "Chest")] == [4.0, 4.0, 0.0]
    assert [ep.weight_on(generic, s) for s in ("Weapon", "Ring", "Chest")] == [1.0, 1.0, 1.0]
    assert [ep.weight_on(weapon_only, s) for s in ("Weapon", "Ring", "Chest")] == [1.0, 0.0, 0.0]


def test_every_row_of_both_tables_is_in_exactly_one_class_and_the_shares_add_up():
    pool = ep.load_pool()
    assert len(pool.positives) > 300 and len(pool.negatives) > 150
    for row in pool.positives + pool.negatives:
        assert ep.row_class(row) in ep.CLASSES, row.name
    for slot in sorted(set(ep.PIECE_SLOTS)):
        pair = ep.slot_pair(slot)
        assert sum(pair.benefit_share.values()) == pytest.approx(1.0), slot
        assert sum(pair.drawback_share.values()) == pytest.approx(1.0), slot


# --------------------------------------------------------------------------
# The character
# --------------------------------------------------------------------------

def test_with_nothing_added_it_is_the_reference_character():
    """The hit `player_damage` fitted creature health to, and the whole hits `test_survivability.py` counts."""
    figures = ep.measure({})
    assert figures.damage_per_hit == pd.damage_per_hit(ep.TIER)
    defender = rb.defender(ep.TIER)
    for name, rarity in ep.CREATURES:
        creature = ep._creature(name, rarity)
        attacker = dmg.Attacker(damage=creature.average_damage_per_hit, damage_type=creature.damage_type)
        assert figures.whole_hits[name] == dmg.hits_to_kill(attacker, defender), name
    assert (figures.damage_per_hit_ratio, figures.effective_health_ratio) == (1.0, 1.0)
    assert all(value == 0.0 for value in ep.expected_enchantments(0.0).values())


def test_an_increase_on_an_enchantment_moves_the_hit_exactly_as_the_same_affix_does():
    """An enchantment of the increased damage affix's own value against a seventh increased damage affix, which
    `player_damage` adds by its own path. CONTROL: the same value as a more multiplier moves the hit far further."""
    value = af.INCREASED_DAMAGE.value_at(pd.affix_tier_at(ep.TIER), gear_level=pd.gear_level_at(ep.TIER)) / 100.0
    enchanted = ep.measure({("attack_damage", "increased"): value}).damage_per_hit
    with_an_affix = pd.damage_per_hit(ep.TIER, increased_affixes=af.REFERENCE_INCREASED_DAMAGE_AFFIXES + 1)
    assert enchanted == pytest.approx(with_an_affix)
    assert ep.measure({("attack_damage", "more"): value}).damage_per_hit > 1.1 * enchanted


def test_more_multiplies_across_pairs_and_increased_adds():
    one = ep.expected_enchantments(18.0)
    two = ep.expected_enchantments(36.0)
    assert 1.0 + two[("attack_damage", "more")] == pytest.approx((1.0 + one[("attack_damage", "more")]) ** 2)
    assert two[("attack_damage", "increased")] == pytest.approx(2.0 * one[("attack_damage", "increased")])


def test_todays_shape_fills_the_empty_places_first_and_ends_with_no_affix():
    for removal in (ep.proportional_removal, ep.weakest_first_removal):
        assert sum(removal(float(ep.EMPTY_PLACES)).values()) == 0.0, removal.__name__
        assert sum(removal(72.0).values()) == pytest.approx(ep.AFFIXES_HELD), removal.__name__
    assert ep.EMPTY_PLACES + ep.AFFIXES_HELD == 4 * len(ep.PIECE_SLOTS)
    taken = ep.proportional_removal(72.0)
    for name, count in ep.AFFIX_COUNTS.items():
        assert taken[name] == pytest.approx(count), name


# --------------------------------------------------------------------------
# Selection: a judgement about player behaviour
# --------------------------------------------------------------------------

@pytest.mark.parametrize("slot", ["Chest", "Ring", "Weapon"])
def test_the_pair_table_draws_what_the_slot_average_draws(slot):
    """The table the selection walks is the same draw `slot_pair` averages: its probabilities add to one, and the
    probability-weighted pairs give the slot's average contribution."""
    table = ep.pair_table(slot)
    assert sum(p for p, _, _ in table) == pytest.approx(1.0, abs=1e-12)
    got: dict = {}
    for p, benefit, drawback in table:
        if benefit is None:
            continue
        for key, value in ep.pair_contribution(benefit, drawback).items():
            got[key] = got.get(key, 0.0) + p * value
    want = ep.slot_pair(slot).contribution
    assert set(got) == set(want)
    for key, value in want.items():
        assert got[key] == pytest.approx(value, abs=1e-12), key


def test_a_pair_is_kept_only_if_the_product_of_the_two_figures_does_not_fall():
    pool = ep.load_pool()
    uncounted_benefit = next(r for r in pool.positives if ep.row_class(r) == "zero")
    uncounted_drawback = next(r for r in pool.negatives if ep.row_class(r) == "zero")
    counted_drawback = next(r for r in pool.negatives if ep.row_class(r) == "exact"
                            and ep.measure(ep.contribution(r)).damage_per_hit_ratio < 0.999)
    # Both halves uncounted: kept into an empty place, rejected where it would cost an affix.
    assert ep.kept(uncounted_benefit, uncounted_drawback, ep.OWNER)
    assert not ep.kept(uncounted_benefit, uncounted_drawback, ep.TODAY)
    # An uncounted benefit cannot pay for a counted drawback.
    assert not ep.kept(uncounted_benefit, counted_drawback, ep.OWNER)
    # CONTROL: in the owner's shape, a pair is kept exactly when it does not lower the product on the bare character.
    for _p, benefit, drawback in ep.pair_table("Chest")[:4000]:
        if benefit is None:
            continue
        figures = ep.measure(ep.pair_contribution(benefit, drawback))
        product = figures.damage_per_hit_ratio * figures.effective_health_ratio
        assert ep.kept(benefit, drawback, ep.OWNER) == (product >= ep.KEEP_AT_LEAST)


def test_selection_keeps_nothing_from_nothing_and_todays_first_places_are_the_owners():
    added, removed, keep = ep.selected_enchantments(0.0, ep.OWNER)
    assert added == {} and keep == 0.0 and not any(removed.values())
    # The first 13 places of today's shape are empty, so they are judged as in the owner's shape and remove nothing.
    today = ep.selected_enchantments(float(ep.EMPTY_PLACES), ep.TODAY)
    owner = ep.selected_enchantments(float(ep.EMPTY_PLACES), ep.OWNER)
    assert today[0] == owner[0] and today[2] == owner[2]
    assert not any(today[1].values())
    # After them, each kept pair takes an affix: what is removed is the kept share of the places past the 13th.
    later = ep.selected_enchantments(float(ep.EMPTY_PLACES) + 18.0, ep.TODAY)
    kept_over_affixes = sum(18.0 / 18 * pieces * ep.selected_place(slot, ep.TODAY).keep_share
                            for slot, pieces in Counter(ep.PIECE_SLOTS).items())
    assert sum(later[1].values()) == pytest.approx(kept_over_affixes)


def test_a_careful_player_is_never_weaker_than_the_bare_character_by_the_product():
    """Selection is the ceiling the creature fit must survive. CONTROL: the random draw, at the same count, is weaker."""
    for n in (18.0, 72.0):
        for shape in (ep.OWNER, ep.TODAY):
            added, removed, _ = ep.selected_enchantments(n, shape)
            selected = ep.measure(added, removed)
            assert selected.damage_per_hit_ratio * selected.effective_health_ratio >= 1.0, (n, shape)
        random = ep.measure(ep.expected_enchantments(n))
        assert random.damage_per_hit_ratio * random.effective_health_ratio < 1.0, n


# --------------------------------------------------------------------------
# The report
# --------------------------------------------------------------------------

@pytest.fixture(scope="module")
def report() -> str:
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        runpy.run_path(str(SIM_ROOT / "analyse_enchantment_slots.py"))
    return out.getvalue()


def test_the_report_prints_the_uncounted_share_first_on_every_result_line(report):
    zero = ep.shares()["benefit zero"]
    lines = [line for line in report.splitlines() if " hit x" in line and "eff.health x" in line]
    assert len(lines) > 30
    for line in lines:
        if "skill share of benefits" in line:
            # The skill estimate's lines carry the ZERO share of the pool grown by the hypothetical rows.
            assert line.startswith("  ZERO ") and " | " in line, line
        else:
            assert line.startswith(f"  ZERO {zero:5.1%} |"), line


def test_the_reports_verdict_is_computed_from_the_model_at_the_ruled_counts(report):
    """The decision is read at 18 and 72 enchantments, ruled by the coordinating session on 2026-12-09, for the
    random draw and the selection alike."""
    for n in (18.0, 72.0):
        random = ep.measure(ep.expected_enchantments(n, matched=True))
        added, removed, _ = ep.selected_enchantments(n, ep.OWNER)
        for name, figures in (("random, matched, owner", random), ("selected, owner", ep.measure(added, removed))):
            moved = max(abs(figures.damage_per_hit_ratio - 1.0), abs(figures.effective_health_ratio - 1.0))
            verdict = "OVER" if moved > 0.05 else "under"
            assert f"{name:<40} N={n:<3.0f} largest move {moved:6.2%} -> {verdict} the line." in report
    shares = ep.shares()
    if shares["drawback zero"] < shares["benefit zero"]:
        assert "LEANS LOW" in report
    expected = ep.expected_count_at(ep.TIER)
    assert math.isfinite(expected) and f"carries {expected:.3f} enchantments" in report


def test_every_figure_is_labelled_as_a_multiple_of_the_bare_character(report):
    assert report.startswith("EVERY FIGURE IS A MULTIPLE OF THE BARE CHARACTER")
    assert re.search(r" hit  \d", report) is None
