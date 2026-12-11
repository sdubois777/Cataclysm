"""`tools/apply_shield_bash_throw_2026_12_09.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_thrown_mine.py` holds the thrown mine. The repository's workbook holds the one. Taken out
by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes it back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And it is two flat rows, 8 on
`strike_thrown_metres` and 2-3 on `projectile_bounces`, and since 2026-12-10 a tag row removing `Type.Melee` and
`Type.Strike` and adding `Type.Projectile` and `Type.Ranged`, all scoped to "Item.Weapon.Shield, Element.War,
Slot.Heavy", at the pool's weight of 1. A workbook holding the throw as it merged on 2026-12-09, its two stat rows and
no tag columns, gains the two columns and the tag row; `take_out` clears both columns again.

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

import apply_shield_bash_throw_2026_12_09 as script  # noqa: E402

def test_the_repository_holds_the_one():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_it_is_the_pool_s_weight_of_one():
    """`docs/Skill_Enchantments.md` gives WAR-SHD-H-1 a "Wt" of 1, and its sentence is the ruled one. The pool line
    stunned each ricochet for 0.5 seconds until 2026-12-10, when it was brought to the rulings of 2026-12-09 and
    2026-12-10, which stun each "for 1.5 seconds as the bash does"."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [1]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    (line,) = [each for each in pool.splitlines() if each.startswith("| WAR-SHD-H-1 |")]
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[6] == "1", cells
    assert cells[1] == script.SKILL_ENCHANTMENTS[0].sentence
    assert script.SKILL_ENCHANTMENTS[0].sentence.startswith("Your Shield Bash throws your shield up to 8 meters")
    assert script.SKILL_ENCHANTMENTS[0].sentence.endswith("stunning each for 1.5 seconds as the bash does")


def _skills() -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _tags(row: dict) -> set[str]:
    return {tag.strip() for tag in row["Tags"].split(",")}


def test_the_scope_names_shield_bash_alone_and_keeps_the_war_shield_s_other_skills_out():
    """What the scope leans on, read from `game/Data/WeaponSkills.csv`: every skill carrying all three required tags is
    Shield Bash, and at least one other War shield skill exists and lacks `Slot.Heavy`. A War shield heavy added later
    shows here, because the row would then reach it too."""
    required = {"Item.Weapon.Shield", "Element.War", "Slot.Heavy"}
    reached = {row["SkillName"] for row in _skills() if required <= _tags(row)}
    assert reached == {"Shield Bash"}, reached
    others = [row["SkillName"] for row in _skills()
              if {"Item.Weapon.Shield", "Element.War"} <= _tags(row) and row["SkillName"] != "Shield Bash"]
    assert others, "no other War shield skill to keep out"


def test_shield_bash_is_a_strike_whose_row_lacks_type_projectile_and_the_tag_row_adds_it():
    """Only a strike reads the throw (`UCataclysmStrikeSkill::SwingOnce`), so Shield Bash's row stays a Strike, and its
    row tags keep `Type.Strike` and `Type.Melee` and lack `Type.Projectile`.

    RULING 7 OF 2026-12-09 IS SUPERSEDED. It said the thrown strike keeps its tags and gains no `Type.Projectile`, and
    this test held that, so the generic "Projectiles ricochet 1-4 times" row (scoped `Type.Projectile`) did not reach
    Shield Bash. Since the coordinating session's ruling of 2026-12-10 the throw's third row, a tag row, removes
    `Type.Melee` and `Type.Strike` and adds `Type.Projectile` and `Type.Ranged` while it is worn, so that row now
    reaches it. What the game does with the tags is `Cataclysm.SkillTagChange.`."""
    (row,) = [each for each in _skills() if each["SkillName"] == "Shield Bash"]
    assert row["Shape"] == "Strike", row["Shape"]
    assert {"Type.Strike", "Type.Melee"} <= _tags(row)
    assert "Type.Projectile" not in _tags(row)
    with (REPO_ROOT / "game" / "Data" / "EnchantmentEffects.csv").open(encoding="utf-8", newline="") as handle:
        effects = [each for each in csv.DictReader(handle)
                   if each["Enchantment"] == script.SKILL_ENCHANTMENTS[0].key and each["AddsTags"]]
    assert [(each["AddsTags"], each["RemovesTags"]) for each in effects] == [
        ("Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike")]
