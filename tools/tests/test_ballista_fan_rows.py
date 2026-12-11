"""Ballista's fan, WAR-SPR-S-1 (2026-12-10): the rows the generator accepts and refuses.

`ACataclysmMinion::ExtraBoltsOfAShot` reads `machine_extra_bolts` and `machine_extra_bolt_less_percent` off the
summoner, with the machine's type tags and its placing skill's row tags, for a machine whose Minion Types row gives it
a bolt speed. `refuse_a_machine_bolt_row_the_game_cannot_read` refuses a row the reader would take as nothing.
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import generate_datatables as g  # noqa: E402

SPEAR_SPECIAL = {
    "Name": "War_Spear_Special", "SkillName": "Ballista", "Shape": "Deployable",
    "Tags": "Item.Weapon.Spear, Element.War, Type.Deployable, Type.Minion, Slot.Special",
    "ShapeParams": "Count=1; Minions=Ballista:1; FervourReserve=20",
}
SPEAR_ULTIMATE = {
    "Name": "War_Spear_Ultimate", "SkillName": "Iron Fortress", "Shape": "Deployable",
    "Tags": "Item.Weapon.Spear, Element.War, Type.Deployable, Type.Minion, Type.Trap, Slot.Ultimate",
    "ShapeParams": "Minions=Ballista:2, SpikeTrap:3; FervourReserve=20",
}


def _tables(ballista_speed: float, *rows: dict) -> dict:
    return {
        "MinionTypes": [
            {"Name": "Ballista", "Tags": "Type.Deployable, Type.Gadget", "BoltSpeedCmPerSecond": ballista_speed},
            {"Name": "SpikeTrap", "Tags": "Type.Deployable, Type.Trap", "BoltSpeedCmPerSecond": 0.0},
        ],
        "WeaponSkills": [SPEAR_SPECIAL, SPEAR_ULTIMATE],
        "EnchantmentEffects": list(rows),
    }


def _row(stat: str, low: float, high: float, *, kind: str = "flat",
         tags: str = "Item.Weapon.Spear, Slot.Special", action: str = "") -> dict:
    return {"Name": f"Fan_{stat}", "Stat": stat, "ValueKind": kind, "ValueLow": low, "ValueHigh": high,
            "RequiredTags": tags, "Action": action}


def test_the_fan_as_written_is_accepted():
    problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
        4000.0, _row(g.MACHINE_EXTRA_BOLTS_STAT, 2, 4), _row(g.MACHINE_EXTRA_BOLT_LESS_PERCENT_STAT, 40, 40)))
    assert problems == []


def test_a_row_that_reaches_only_a_machine_with_no_bolt_speed_is_refused():
    problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(0.0, _row(g.MACHINE_EXTRA_BOLTS_STAT, 2, 4)))
    assert len(problems) == 1 and "reach no machine with a bolt speed" in problems[0]


def test_a_row_whose_tags_reach_no_placing_skill_is_refused():
    problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
        4000.0, _row(g.MACHINE_EXTRA_BOLTS_STAT, 2, 4, tags="Item.Weapon.Crossbow, Slot.Special")))
    assert len(problems) == 1 and "reach no machine with a bolt speed" in problems[0]


def test_the_ultimates_ballistas_are_reached_by_an_ultimate_row_and_not_by_the_fan():
    """Iron Fortress places ballistas too (the plan's J6). Its row tags carry `Slot.Ultimate`, so the fan's
    `Slot.Special` does not reach them; a row naming `Slot.Ultimate` does."""
    reach = g._reaches
    special = ["Item.Weapon.Spear", "Slot.Special"]
    ultimate_tags = [t.strip() for t in SPEAR_ULTIMATE["Tags"].split(",")]
    special_tags = [t.strip() for t in SPEAR_SPECIAL["Tags"].split(",")]
    assert reach(special, special_tags) and not reach(special, ultimate_tags)
    problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
        4000.0, _row(g.MACHINE_EXTRA_BOLTS_STAT, 1, 1, tags="Item.Weapon.Spear, Slot.Ultimate")))
    assert problems == []


def test_a_row_that_is_not_flat_is_refused():
    problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
        4000.0, _row(g.MACHINE_EXTRA_BOLTS_STAT, 2, 4, kind="increased")))
    assert len(problems) == 1 and "must be 'flat'" in problems[0]


def test_a_row_on_an_action_is_refused():
    problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
        4000.0, _row(g.MACHINE_EXTRA_BOLTS_STAT, 2, 4, action="burst")))
    assert len(problems) == 1 and "action" in problems[0]


def test_a_fraction_of_a_bolt_or_none_is_refused():
    for low, high in ((1.5, 2), (0, 2)):
        problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
            4000.0, _row(g.MACHINE_EXTRA_BOLTS_STAT, low, high)))
        assert len(problems) == 1 and "whole number" in problems[0], (low, high, problems)


def test_a_less_percent_at_or_below_nought_or_above_a_hundred_is_refused():
    for value in (0, -5, 101):
        problems = g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
            4000.0, _row(g.MACHINE_EXTRA_BOLT_LESS_PERCENT_STAT, value, value)))
        assert len(problems) == 1 and "above 0 and at most 100" in problems[0], (value, problems)
    assert g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(
        4000.0, _row(g.MACHINE_EXTRA_BOLT_LESS_PERCENT_STAT, 100, 100))) == []


def test_a_passive_node_row_is_left_alone():
    row = _row(g.MACHINE_EXTRA_BOLTS_STAT, 0.5, 0.5, kind="increased")
    row["Node"] = "Some_Node"
    assert g.refuse_a_machine_bolt_row_the_game_cannot_read(_tables(0.0, row)) == []


def test_the_refusal_is_wired_into_the_enchantment_check():
    source = Path(g.__file__).read_text(encoding="utf-8")
    body = source[source.index("def validate_enchantment_effects("):]
    body = body[:body.index("\ndef ")]
    assert "problems.extend(refuse_a_machine_bolt_row_the_game_cannot_read(tables))" in body


def test_both_stats_are_read_by_the_game_with_no_attribute():
    assert set(g.MACHINE_BOLT_STATS) <= set(g.stats_with_no_attribute())
