"""`tools/apply_skill_enchantments_batch3_2026_12_09.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_skill_enchantments_batch2.py` holds batch 2. The repository's workbook holds the fourteen.
Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back,
reproducing the repository's two sheets value for value, and reads them back; a second run writes nothing; a cell
holding some third value is refused with nothing saved; rows moved by another branch are still found by their keys. And
every effect row is written out below, so a change to a figure, an action, a wait, a share or a scope shows here.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script
found it.

THE SKIRMISH SPLIT'S SCRIPT WROTE THE WORKBOOK BEFORE THIS ONE (`tools/apply_skirmish_split_2026_12_09.py`, #3248), and
its test fixture takes this batch out before its own rows.
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_skill_enchantments_batch3_2026_12_09 as script  # noqa: E402

def _skills() -> list[dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _params(skill: dict[str, str]) -> dict[str, str]:
    return {part.split("=")[0].strip(): part.split("=")[1].strip()
            for part in skill["ShapeParams"].split(";") if "=" in part}


def _skill(name: str) -> dict[str, str]:
    (found,) = [each for each in _skills() if each["SkillName"] == name]
    return found


def test_the_repository_holds_the_fourteen():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


#: Every effect row, in order: the pool code, then Stat, Value Kind, Value Low, Value High, Action, Action Event,
#: Trigger Cooldown, Ailment, Event Value, Damage Share.
def test_the_weights_are_the_pool_s():
    assert [(each.pool_id, each.weight) for each in script.SKILL_ENCHANTMENTS] == [
        ("DEM-AXE-H-7", 3), ("DEM-SPR-S-7", 4), ("DEM-SPR-P-7", 4), ("DEM-HAM-S-6", 4), ("DEM-WHP-S-5", 3),
        ("WAR-SHD-H-4", 2), ("WAR-HAM-H-2", 2), ("WAR-SHD-U-1", 1), ("WAR-AXE-S-7", 3),
        ("WAR-HAM-M-5", 4), ("DTH-DAG-H-7", 2), ("DTH-GAX-H-8", 4), ("DTH-GAX-M-6", 3), ("DTH-XB-M-2", 3)]


def test_each_scope_names_exactly_one_skill_and_the_sentence_names_it():
    """The tags of each row pick one weapon skill, and it is the one the sentence is about. Searing Lash's repeat, The
    Gathering's Madness, Slipstream's Shred window and Flaying Lash's echo are not among them: the coordinating session
    left them out."""
    skills = _skills()
    for each in script.SKILL_ENCHANTMENTS:
        wanted = {tag.strip() for tag in each.skill_tags.split(",")}
        named = [skill["SkillName"] for skill in skills
                 if wanted <= {tag.strip() for tag in skill["Tags"].split(",")}]
        assert len(named) == 1, (each.pool_id, named)
        assert named[0] in each.sentence, (each.pool_id, named[0])
    assert not {"DEM-WHP-H-5", "DEM-WHP-U-6", "DEM-DAG-P-4", "WAR-WHP-H-4"} & {each.pool_id for each in script.SKILL_ENCHANTMENTS}


def test_the_skills_hold_what_the_sentences_lean_on():
    """Read from `game/Data/WeaponSkills.csv`. A skill row that changes any of these makes a sentence false."""
    # "where the spear comes to rest", "where you land", "around you": a row's ground is left only by a skill that
    # states none of its own (`UCataclysmSkillTemplate::LeaveRowZoneAt`)
    for name in ("Skewer", "Shockwave Leap", "Grim Swath"):
        assert "GroundDuration" not in _params(_skill(name)), name
    # "where the spear comes to rest": Skewer is a thrown spear that pierces its line
    assert _skill("Skewer")["Shape"] == "Projectile" and int(_params(_skill("Skewer"))["Pierce"]) > 0
    # "Enemies Upthrust throws": its blow throws
    assert _params(_skill("Upthrust"))["ForcedMovement"] == "Launch"
    # "every enemy it strikes": Tether's bolt binds two
    assert _params(_skill("Tether"))["TetherTargets"] == "2"
    # "a second time at once": both repeats are skills a row may cast again -- not a self buff, no charge time, no
    # requirement (`UCataclysmTriggeredSkill::RepeatsFromARow`)
    for name in ("Earthquake", "Gravepoint"):
        params = _params(_skill(name))
        assert _skill(name)["Shape"] == "Strike" and "ChargeTime" not in params and "Requires" not in params, name
    # "When your Fortress ends ... all the damage you took during it": the action reads the last 5 seconds, Fortress's
    # whole length
    assert _skill("Fortress")["Shape"] == "SelfBuff" and _params(_skill("Fortress"))["Duration"] == "5"
    # "Enemies your Thrown Axe kills burst": a thrown axe that strikes several enemies
    assert _skill("Thrown Axe")["Shape"] == "Projectile"
    # "Open Grave's landing strikes": a leap that lands on everything within its radius
    assert _params(_skill("Open Grave"))["Mode"] == "Leap"
    # "2-4 more of the nearest enemies within 10 meters as you land": Parting Shot states one target in a 10 m radius,
    # and Movement is a shape MaxTargets acts on
    parting_shot = _params(_skill("Parting Shot"))
    assert parting_shot["MaxTargets"] == "1" and parting_shot["Radius"] == "10", parting_shot
    assert _skill("Parting Shot")["Shape"] == "Movement"
