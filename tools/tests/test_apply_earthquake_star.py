"""`tools/apply_earthquake_star_2026_12_10.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_ballista_fan.py` holds the fan. The repository's workbook holds the one. Taken out by the
script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And the star is two flat rows, 3 fissures
and 8 metres, scoped to "Item.Weapon.Warhammer, Element.War, Slot.Heavy", at the pool's weight of 1.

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

import apply_earthquake_star_2026_12_10 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_stats_are_the_generators():
    assert [effect[0][1] for effect in script.SKILL_ENCHANTMENTS[0].effects] == list(generator.GROUND_STAR_STATS)


def test_it_is_the_pool_s_weight_of_one():
    """`docs/Skill_Enchantments.md` gives WAR-HAM-H-1 a "Wt" of 1."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-HAM-H-1 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert cells[6] == "1", cells


def test_the_scope_names_earthquake_alone():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Earthquake, and it is a Strike that leaves ground, which is what `LeaveGroundStarAt` reads the row for."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {"Item.Weapon.Warhammer", "Element.War", "Slot.Heavy"}
    reached = [row for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert [row["SkillName"] for row in reached] == ["Earthquake"], [row["SkillName"] for row in reached]
    assert reached[0]["Shape"] == "Strike"
    assert "GroundRadius=" in reached[0]["ShapeParams"]
