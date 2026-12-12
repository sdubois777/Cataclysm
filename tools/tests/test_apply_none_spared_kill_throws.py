"""`tools/apply_none_spared_kill_throws_2026_12_09.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_conflagration_burn_count.py` holds Conflagration's. The repository's workbook holds the one.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And it is one flat row of
6-10 on `rack_throws_added_by_kills`, scoped to "Item.Weapon.Crossbow, Element.Death, Slot.Ultimate", at the pool's
weight of 1.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script
found it.
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_none_spared_kill_throws_2026_12_09 as script  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_it_is_the_pool_s_weight_of_one():
    """`docs/Skill_Enchantments.md` gives DTH-XB-U-1 a "Wt" of 1, rarest and strongest."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1]


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_none_spared_alone_and_keeps_every_other_death_ultimate_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    None Spared, and at least one other Death ultimate exists and lacks `Item.Weapon.Crossbow`. A Death crossbow
    ultimate added later shows here, because the row would then reach it too."""
    required = {"Item.Weapon.Crossbow", "Element.Death", "Slot.Ultimate"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"None Spared"}, reached
    others = [row["SkillName"] for row in _skills()
              if {"Element.Death", "Slot.Ultimate"} <= _tags(row) and row["SkillName"] != "None Spared"]
    assert others, "no other Death ultimate to keep out"


def test_none_spared_is_a_rack_so_a_kill_has_a_volley_to_add_to():
    """None Spared's own row states a `Count` above 1 and an `Interval`, which is what makes a projectile skill a rack
    (`UCataclysmProjectileSkill::ThrowsRepeatedly`). Only a rack reads the cap; a single throw has no volley."""
    (row,) = [each for each in _skills() if each["SkillName"] == "None Spared"]
    params = {part.split("=")[0].strip(): part.split("=")[1].strip()
              for part in row["ShapeParams"].split(";") if "=" in part}
    assert int(params.get("Count", "0")) > 1, params
    assert float(params.get("Interval", "0")) > 0, params
