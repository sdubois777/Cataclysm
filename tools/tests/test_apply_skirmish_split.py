"""`tools/apply_skirmish_split_2026_12_09.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_none_spared_kill_throws.py` holds None Spared's. The repository's workbook holds the one.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And it is one flat row of
2-3 on `projectile_split_count`, scoped to "Item.Weapon.Sword, Element.War, Slot.Special", at the pool's weight of 2.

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

import apply_skirmish_split_2026_12_09 as script  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_it_is_the_pool_s_weight_of_two():
    """`docs/Skill_Enchantments.md` gives WAR-SW-S-7 a "Wt" of 2."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [2]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-SW-S-7 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "2", cells


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_skirmish_alone_and_keeps_the_war_sword_s_other_skills_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Skirmish, and at least one other War sword skill exists and lacks `Slot.Special`. A War sword special added later
    shows here, because the row would then reach it too."""
    required = {"Item.Weapon.Sword", "Element.War", "Slot.Special"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Skirmish"}, reached
    others = [row["SkillName"] for row in _skills()
              if {"Item.Weapon.Sword", "Element.War"} <= _tags(row) and row["SkillName"] != "Skirmish"]
    assert others, "no other War sword skill to keep out"


def test_skirmish_is_a_projectile_so_it_has_a_shot_to_split():
    """Only a projectile skill reads the split count (`UCataclysmProjectileSkill::SplitsWithRows`)."""
    (row,) = [each for each in _skills() if each["SkillName"] == "Skirmish"]
    assert row["Shape"] == "Projectile", row["Shape"]
