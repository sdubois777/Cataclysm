"""An enchantment about Fervour decay reaches every class's decay, not one class's
(`tools/apply_fervour_decay_rows_2026_12_21.py`).

WHY. The game has three kinds of Fervour decay, each a rate of its own, and until 2026-12-21 both enchantments about it had
a row for the Ravager's alone: "Your Fervour decays twice as fast" cost a Bulwark, a Berserker, a Soul Collector and a
Shadow nothing. Nothing failed, because each check on the rows reads one row at a time.

WHAT IS HELD, on the generated tables. An enchantment that names one rate names every one, once, with one kind and one
value. The script's list of rates is every rate the passive trees give a class, so a fourth kind of decay fails here until
both enchantments have it. The removal holds out of combat and not in a fight. And the repository's workbook holds the
rows. The Unreal tests `Cataclysm.Enchantments.TheFervourDecayRowDoublesTheDecayANodeSupplies` and
`TheNoFervourDecayRowsRemoveEveryDecayOutOfCombatAndNoneInAFight` read them worn.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_fervour_decay_rows_2026_12_21 as script  # noqa: E402

NO_DECAY, TWICE = (each.key for each in script.ENCHANTMENTS)


def _rows(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _by_enchantment(effects: list[dict[str, str]]) -> dict[str, list[dict[str, str]]]:
    """Each enchantment's rows on a decay rate, for every enchantment that has one."""
    found: dict[str, list[dict[str, str]]] = {}
    for row in effects:
        if row["Stat"] in script.DECAY_RATES:
            found.setdefault(row["Enchantment"], []).append(row)
    return found


def _incomplete(effects: list[dict[str, str]]) -> list[str]:
    """The enchantments with a row on a decay rate that lack another rate, or state one twice or differently."""
    return [name for name, rows in _by_enchantment(effects).items()
            if sorted(row["Stat"] for row in rows) != sorted(script.DECAY_RATES)
            or len({(row["ValueKind"], row["ValueLow"], row["ValueHigh"]) for row in rows}) != 1]


def test_an_enchantment_about_fervour_decay_names_every_kind_of_it():
    effects = _rows("EnchantmentEffects.csv")
    assert set(_by_enchantment(effects)) == {NO_DECAY, TWICE}
    assert _incomplete(effects) == []


def test_that_check_names_an_enchantment_missing_one_kind_or_stating_it_differently():
    """THE CONTROL, on the real rows with one of them changed."""
    effects = _rows("EnchantmentEffects.csv")
    (last,) = [row for row in effects if row["Enchantment"] == TWICE and row["Stat"] == script.DECAY_RATES[-1]]
    assert _incomplete([row for row in effects if row is not last]) == [TWICE]
    assert _incomplete([{**row, "ValueLow": "50.0"} if row is last else row for row in effects]) == [TWICE]


def test_the_rates_are_every_one_the_passive_trees_give_a_class():
    given = {row["Stat"] for row in _rows("PassiveEffects.csv")
             if re.fullmatch(r"fervour\w*decay\w*per_second", row["Stat"]) and row["ValueKind"] == "flat"
             and float(row["ValuePerPoint"]) > 0}
    assert given == set(script.DECAY_RATES)


def test_the_removal_holds_out_of_combat_only():
    """The Bulwark's and the Berserker's decay runs only out of combat, so its row needs no condition."""
    conditions = {row["Stat"]: row["Condition"] for row in _by_enchantment(_rows("EnchantmentEffects.csv"))[NO_DECAY]}
    assert conditions == {"fervour_decay_per_second": "out_of_combat", "fervour_decay_out_of_combat_per_second": "",
                          "fervour_kill_decay_per_second": "out_of_combat"}


def test_the_repository_workbook_holds_the_rows():
    assert script.apply(check_only=True) == ["everything is already written; nothing written"]
