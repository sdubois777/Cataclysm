"""The Ultimates that keep their user from attacking, in the generated tables, and the script that wrote them.

THE OWNER, 2026-12-21, "Yes, all four": such an Ultimate deals 450% weapon damage for every second it lasts to an enemy
that takes every strike, and costs what one hit of 400% over its reach costs. `docs/DECISIONS.md`, 2026-12-22. The costs
are held by `test_skill_costs.py`, and what the skills do by the Unreal group `Cataclysm.ManyHitUltimates.`.

HELD HERE. The damage of all eleven rows, counted from their own cells; that each sentence states its strikes, its
seconds and its damage; that the two enchantments which let their user attack meanwhile say what they take and take it; and
that `tools/apply_many_hit_ultimates_2026_12_22.py`, run on a copy without its cells, gives back the repository's workbook,
writes nothing the second time, and refuses a cell holding a third value.
"""

from __future__ import annotations

import csv
import math
import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_many_hit_ultimates_2026_12_22 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402
import skill_costs  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"

#: skill -> (strikes one enemy takes, seconds it keeps its user, percent in all). The flickers' 1,820 and Bladestorm's
#: 1,365 are the nearest whole figures a strike to 450% a second.
IN_ALL = {
    "Everywhere at Once": (13, 4.0, 1820.0),
    "Danse Macabre": (13, 4.0, 1820.0),
    "Bladestorm": (7, 3.0, 1365.0),
    "Annihilator": (7, 3.0, 1350.0),
    "Pyroclasm": (7, 3.0, 1350.0),
    "Pandemic": (7, 3.0, 1350.0),
    "Whirlwind of Steel": (9, 4.0, 1800.0),
    "Many Arms": (9, 4.0, 1800.0),
    "The Whole Weight": (1, 3.0, 1350.0),
    "Worldbreaker": (1, 1.5, 675.0),
    "Pale Rider": (1, 1.5, 675.0),
}


def table(name: str) -> list[dict[str, str]]:
    with (DATA / f"{name}.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def skill_row(name: str) -> dict[str, str]:
    [row] = [row for row in table("WeaponSkills") if row["SkillName"] == name]
    return row


def strikes_and_seconds(params: dict[str, str]) -> tuple[int, float]:
    """A strike at the press and one every Interval while Duration lasts; else one, after the wind-up or on the ride."""
    seconds = next(float(params[key]) for key in ("Duration", "ChargeTime", "CastDelay") if key in params)
    if "Interval" not in params:
        return 1, seconds
    return 1 + math.floor(seconds / float(params["Interval"]) + 1.0e-3), seconds


def test_these_are_the_skills_priced_as_one_hit():
    # AND UNDER ITS SKIN, one blow that grows with the time held: 900% after 2 seconds is 450% for every second. Its two
    # figures are held by `test_void_skill_keys.py`.
    others = skill_costs.PRICED_AS_ONE_HIT - {"Under Its Skin"}
    assert "Under Its Skin" in skill_costs.PRICED_AS_ONE_HIT
    assert set(IN_ALL) == others == {skill.name for skill in script.SKILLS} | {"Many Arms"}


@pytest.mark.parametrize("name", sorted(IN_ALL))
def test_each_deals_450_percent_for_every_second_it_keeps_its_user_from_attacking(name):
    row = skill_row(name)
    params = skill_costs.shape_params(row["ShapeParams"])
    strikes, seconds = strikes_and_seconds(params)
    in_all = strikes * float(row["DamagePercent"]) + float(params.get("FinalHitPercent", 0.0))
    assert (strikes, seconds, in_all) == IN_ALL[name]
    assert in_all / seconds == pytest.approx(450.0, rel=0.012)


@pytest.mark.parametrize("name", sorted(IN_ALL))
def test_each_sentence_states_its_strikes_and_its_damage(name):
    row = skill_row(name)
    strikes, seconds, _ = IN_ALL[name]
    assert f"{float(row['DamagePercent']):g}% weapon damage" in row["SkillDescription"]
    if strikes > 1:
        assert f"{strikes} times in {seconds:g} seconds" in row["SkillDescription"]
        assert "only movement skills and auras until it ends" in row["SkillDescription"]
    closing = skill_costs.shape_params(row["ShapeParams"]).get("FinalHitPercent")
    if closing:
        assert f"a closing blow of {float(closing):g}% weapon damage" in row["SkillDescription"]


@pytest.mark.parametrize(("name", "sentence", "row_name"), [
    ("Whirlwind of Steel", script.NEW_STORM, script.STORM_ROW),
    ("Worldbreaker", script.NEW_BREAKER, script.BREAKER_ROW),
])
def test_an_enchantment_that_leaves_its_user_free_brings_the_damage_to_about_one_hits(name, sentence, row_name):
    """The owner: an Ultimate that leaves you free to attack deals about 400% in all."""
    assert generator.row_name("Positive", sentence[:48]) == row_name
    [pool] = [row for row in table("EnchantmentsPositive") if row["Name"] == row_name]
    assert sentence in pool.values()
    [less] = [row for row in table("EnchantmentEffects")
              if row["Enchantment"] == row_name and row["Stat"] == "attack_damage"]
    assert less["ValueKind"] == "more"
    values = {float(less[column]) for column in ("ValueLow", "ValueHigh")}
    assert len(values) == 1
    [value] = values
    assert f"{-value:g}% less damage" in sentence
    assert 250.0 <= IN_ALL[name][2] * (1.0 + value / 100.0) <= 400.0


# --------------------------------------------------------------------------
# The script
# --------------------------------------------------------------------------

@pytest.fixture(scope="module")
def without(tmp_path_factory) -> pathlib.Path:
    """A copy of the repository's workbook without what the script wrote. Made once; never written."""
    workbook = tmp_path_factory.mktemp("many_hit_ultimates") / "without.xlsx"
    shutil.copyfile(script.WORKBOOK, workbook)
    script.take_out(workbook)
    return workbook


def test_the_repository_holds_it_and_a_copy_without_it_gets_it_back_once(without, tmp_path):
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == script.DONE
    workbook = shutil.copyfile(without, tmp_path / "book.xlsx")
    before = workbook.read_bytes()
    assert script.main(["--check", "--workbook", str(workbook)]) == 1
    assert workbook.read_bytes() == before

    assert script.apply(workbook)[-1] == "43 cell(s) and 1 row written and read back"
    assert (script._contents(openpyxl.load_workbook(workbook))
            == script._contents(openpyxl.load_workbook(script.WORKBOOK)))
    after = workbook.read_bytes()
    assert script.apply(workbook)[-1] == script.DONE
    assert workbook.read_bytes() == after


def test_a_cell_holding_a_third_value_is_refused_and_nothing_is_saved(without, tmp_path):
    workbook = shutil.copyfile(without, tmp_path / "book.xlsx")
    book = openpyxl.load_workbook(workbook)
    script._find(book, script.EDITS[0]).value = 41
    book.save(workbook)
    before = workbook.read_bytes()
    assert script.main(["--workbook", str(workbook)]) == 2
    assert workbook.read_bytes() == before
