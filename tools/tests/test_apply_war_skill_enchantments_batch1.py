"""`tools/apply_war_skill_enchantments_batch1_2026_12_09.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_siege_bolt_end_burst.py` holds Siege Bolt's. The repository's workbook holds the sixteen.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back,
reproducing the repository's two sheets value for value, and reads them back; a second run writes nothing; a cell
holding some third value is refused with nothing saved; rows moved by another branch are still found by their keys.
And every effect row is written out below, so a change to a figure, an action, a wait or a scope shows here.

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

import apply_war_skill_enchantments_batch1_2026_12_09 as script  # noqa: E402

def _skills() -> list[dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _params(skill: dict[str, str]) -> dict[str, str]:
    return {part.split("=")[0].strip(): part.split("=")[1].strip()
            for part in skill["ShapeParams"].split(";") if "=" in part}


def _skill(name: str) -> dict[str, str]:
    (found,) = [each for each in _skills() if each["SkillName"] == name]
    return found


def test_the_repository_holds_the_sixteen():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


#: Every effect row, in order: the pool code, then Stat, Value Kind, Value Low, Value High, Action, Action Event,
#: Event Value, Trigger Cooldown, Ailment.
def test_the_weights_are_the_pool_s():
    assert [(each.pool_id, each.weight) for each in script.SKILL_ENCHANTMENTS] == [
        ("WAR-2HXB-H-1", 3), ("WAR-2HXB-S-1", 3), ("WAR-2HXB-S-3", 4), ("WAR-2HXB-M-6", 3), ("WAR-AXE-U-5", 2),
        ("WAR-DAG-P-6", 3), ("WAR-DAG-H-7", 3), ("WAR-GS-P-1", 1), ("WAR-GS-P-5", 3), ("WAR-GS-H-4", 2),
        ("WAR-GS-M-2", 3), ("WAR-SHD-M-4", 4), ("WAR-SW-P-4", 3), ("WAR-WHP-H-2", 3), ("WAR-WHP-H-3", 2),
        ("WAR-WHP-U-4", 3)]


def test_each_scope_names_exactly_one_war_skill_and_the_sentence_names_it():
    """The three tags of each row pick one weapon skill, and it is the one the sentence is about. Rending Strike
    (WAR-SW-H-1) is not among them: its reword lost the line thrust, so it waits for code."""
    skills = _skills()
    for each in script.SKILL_ENCHANTMENTS:
        wanted = {tag.strip() for tag in each.skill_tags.split(",")}
        named = [skill["SkillName"] for skill in skills
                 if wanted <= {tag.strip() for tag in skill["Tags"].split(",")}]
        assert len(named) == 1, (each.pool_id, named)
        assert named[0] in each.sentence, (each.pool_id, named[0])
    assert "WAR-SW-H-1" not in {each.pool_id for each in script.SKILL_ENCHANTMENTS}


def test_the_skills_hold_what_the_sentences_lean_on():
    """Read from `game/Data/WeaponSkills.csv`. A skill row that changes any of these makes a sentence false."""
    skull_splitter = _params(_skill("Skull Splitter"))
    # "within 2.5 meters", "each one it kills bursts in gore, as its kills already do"
    assert skull_splitter["Radius"] == "2.5" and skull_splitter["OnDeath"] == "Gore", skull_splitter
    # "within 1 meter of the enemy that sets it off"
    gut_wire = _params(_skill("Gut Wire"))
    assert gut_wire["Radius"] == "1" and gut_wire["PlacesTrap"] == "1", gut_wire
    # "in a 6 meter, 60 degree fan": the lash's own reach, and an arc narrower than the row's
    flaying_lash = _params(_skill("Flaying Lash"))
    assert flaying_lash["Radius"] == "6" and float(flaying_lash["Angle"]) < 60, flaying_lash
    # "each bolt pinning the enemy it hits", "in a 14 meter line"
    bolt_trap = _params(_skill("Bolt Trap"))
    assert bolt_trap["ForcedMovement"] == "Pin" and bolt_trap["Range"] == "14", bolt_trap
    assert "Pierce" not in bolt_trap and "ProjectileCount" not in bolt_trap, bolt_trap
    # Skull Splitter's 90 degrees widens it, and every least arc lifts a one-target limit
    assert float(skull_splitter["Angle"]) < 90 and skull_splitter["MaxTargets"] == "1", skull_splitter
    # the War Shout, Combat Stance and Smoke Bomb rows hang on a skill's end or use; each is a SelfBuff, which ends
    for name in ("War Shout", "Combat Stance", "Smoke Bomb"):
        assert _skill(name)["Shape"] == "SelfBuff", name
