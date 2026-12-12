"""`tools/apply_conflagration_burn_count_2026_12_06.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_siege_bolt_end_burst.py` holds Siege Bolt's. The repository's workbook holds the one.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And it is one flat row of
2-3 on `burn_passes_on_death_count`, scoped to "Element.Demonic, Slot.Aura", at the pool's weight of 3.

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

import apply_conflagration_burn_count_2026_12_06 as script  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_it_is_the_pool_s_weight_of_three():
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3]


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_conflagration_alone_and_keeps_blood_and_iron_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying both required tags is
    Conflagration, and Blood and Iron, War's aura, lacks `Element.Demonic`. A Demonic aura added later shows here,
    because the row would then reach it too."""
    required = {"Element.Demonic", "Slot.Aura"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Conflagration"}, reached
    (blood_and_iron,) = [row for row in _skills() if row["SkillName"] == "Blood and Iron"]
    assert "Slot.Aura" in _tags(blood_and_iron)
    assert not required <= _tags(blood_and_iron)


def test_conflagration_passes_a_burn_on_death_so_the_count_has_something_to_count():
    """Conflagration's own row states `BurnPassesOnDeath`, the reach in metres the count is read within. Without it
    the aura passes nothing and the row would do nothing."""
    (row,) = [each for each in _skills() if each["SkillName"] == "Conflagration"]
    params = {part.split("=")[0].strip(): part.split("=")[1].strip()
              for part in row["ShapeParams"].split(";") if "=" in part}
    assert float(params.get("BurnPassesOnDeath", "0")) > 0, params
