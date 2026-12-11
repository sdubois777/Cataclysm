"""`tools/apply_siege_bolt_end_burst_2026_12_06.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_shotgun_enchantments.py` holds the shotgun three. The repository's workbook holds the
one. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it
back, reproducing the repository's two sheets value for value; a second run writes nothing; a cell holding some third
value is refused with nothing saved; rows moved by another branch are still found by their keys. And it is two flat
rows, the burst's 3 metres and its 50%, scoped to Siege Bolt's three tags, at the pool's weight of 3.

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

import apply_siege_bolt_end_burst_2026_12_06 as script  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_it_is_the_pool_s_weight_of_three():
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3]


def test_siege_bolt_carries_the_row_s_tags_pierces_and_bleeds_on_every_blow():
    """What the sentence leans on, read from `game/Data/WeaponSkills.csv`: Siege Bolt carries the three tags the rows
    require and `Type.Projectile`, which scopes the stat lines it is asked with; its shot pierces, so it is one a burst
    is read for; and it states `Ailment=Bleed` with no `AilmentChance`, so every blow of it, the burst's included,
    bleeds. A skill row that changes any of these shows here."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        (row,) = [each for each in csv.DictReader(handle) if each["SkillName"] == "Siege Bolt"]
    tags = {tag.strip() for tag in row["Tags"].split(",")}
    assert {"Item.Weapon.2HCrossbow", "Element.War", "Slot.Heavy", "Type.Projectile"} <= tags, tags
    params = {part.split("=")[0].strip(): part.split("=")[1].strip()
              for part in row["ShapeParams"].split(";") if "=" in part}
    assert int(params.get("Pierce", "0")) > 0, params
    assert params.get("Ailment") == "Bleed", params
    assert "AilmentChance" not in params, params
