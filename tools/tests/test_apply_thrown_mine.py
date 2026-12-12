"""`tools/apply_thrown_mine_2026_12_10.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_skirmish_split.py` holds Skirmish's split. The repository's workbook holds the one. Taken
out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And it is one flat row of
10 on `trap_thrown_metres`, scoped to "Item.Weapon.Dagger, Element.War, Slot.Special", at the pool's weight of 4.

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

import apply_thrown_mine_2026_12_10 as script  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_it_is_the_pool_s_weight_of_four():
    """`docs/Skill_Enchantments.md` gives WAR-DAG-S-3 a "Wt" of 4."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [4]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-DAG-S-3 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "4", cells


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_proximity_mine_alone_and_keeps_gut_wire_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Proximity Mine, and Gut Wire, the other War dagger skill stating `PlacesTrap=1`, lacks `Slot.Special`. A War dagger
    special added later shows here, because the row would then reach it too."""
    required = {"Item.Weapon.Dagger", "Element.War", "Slot.Special"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Proximity Mine"}, reached
    (gut_wire,) = [row for row in _skills() if row["SkillName"] == "Gut Wire"]
    assert {"Item.Weapon.Dagger", "Element.War"} <= _tags(gut_wire)
    assert "Slot.Special" not in _tags(gut_wire)
    assert "PlacesTrap=1" in gut_wire["ShapeParams"]


def test_proximity_mine_places_a_trap_so_it_has_a_trap_to_throw():
    """Only a row stating `PlacesTrap=1` reads the throw (`UCataclysmSkillTemplate::TrapThrownCm`)."""
    (row,) = [each for each in _skills() if each["SkillName"] == "Proximity Mine"]
    params = {piece.split("=", 1)[0].strip(): piece.split("=", 1)[1].strip()
              for piece in row["ShapeParams"].split(";") if "=" in piece}
    assert params.get("PlacesTrap") == "1", row["ShapeParams"]
