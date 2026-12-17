"""`tools/apply_ballista_fan_2026_12_10.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_thrown_mine.py` holds the thrown mine. The repository's workbook holds the column and the
one. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back,
reproducing the repository's three sheets value for value; a second run writes nothing; a cell holding some third value
is refused with nothing saved; rows moved by another branch are still found by their keys. And the fan is two flat rows,
2-4 extra bolts and 40 less, scoped to "Item.Weapon.Spear, Element.War, Slot.Special", at the pool's weight of 1, and
the Ballista alone has a bolt speed, 4000.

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

import apply_ballista_fan_2026_12_10 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402

def test_the_repository_holds_the_column_and_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_ballista_s_bolt_speed_is_4000_and_the_bolt_turret_s_came_later():
    """Read from `game/Data/MinionTypes.csv`, which the generator writes from the sheet. The Bolt Turret's 3000 was
    written by `tools/apply_bolt_turret_fan_2026_12_14.py` (the owner's travelling-bolts ruling of 2026-12-14), and the
    Skeletal Mage's 1400, the first creature's, by `tools/apply_skeletal_mage_bolts_2026_12_16.py`; no other minion
    has a speed."""
    with (REPO_ROOT / "game" / "Data" / "MinionTypes.csv").open(encoding="utf-8-sig", newline="") as handle:
        speeds = {row["Name"]: float(row["BoltSpeedCmPerSecond"]) for row in csv.DictReader(handle)}
    assert {name: speed for name, speed in speeds.items() if speed} == {"Ballista": 4000.0, "BoltTurret": 3000.0,
                                                                         "SkeletalMage": 1400.0}


def test_the_column_name_is_the_generators():
    assert script.BOLT_SPEED_COLUMN == generator.MINION_BOLT_SPEED_COLUMN


def test_it_is_the_pool_s_weight_of_one():
    """`docs/Skill_Enchantments.md` gives WAR-SPR-S-1 a "Wt" of 1."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-SPR-S-1 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "1", cells


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_ballista_alone_and_keeps_iron_fortress_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Ballista, and Iron Fortress, which places ballistas too, lacks `Slot.Special` (the plan's J6)."""
    required = {"Item.Weapon.Spear", "Element.War", "Slot.Special"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Ballista"}, reached
    (fortress,) = [row for row in _skills() if row["SkillName"] == "Iron Fortress"]
    assert {"Item.Weapon.Spear", "Element.War"} <= _tags(fortress)
    assert "Slot.Special" not in _tags(fortress)
    assert "Ballista" in fortress["ShapeParams"]
