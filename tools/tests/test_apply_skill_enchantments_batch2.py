"""`tools/apply_skill_enchantments_batch2_2026_12_09.py`, run on copies of the real workbook.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

WHAT IS HELD, as `test_apply_war_skill_enchantments_batch1.py` holds War's batch 1. The repository's workbook holds the
sixteen. Taken out by the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them
back, reproducing the repository's two sheets value for value, and reads them back; a second run writes nothing; a cell
holding some third value is refused with nothing saved; rows moved by another branch are still found by their keys.
And every effect row is written out below, so a change to a figure, an action, a wait, a threshold or a scope shows
here.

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

import apply_skill_enchantments_batch2_2026_12_09 as script  # noqa: E402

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
#: Trigger Cooldown, Ailment, Condition, Condition Value, Fraction Of.
def test_the_weights_are_the_pool_s():
    assert [(each.pool_id, each.weight) for each in script.SKILL_ENCHANTMENTS] == [
        ("DEM-ALL-A-6", 3), ("DEM-FST-H-5", 2), ("DEM-GAX-U-7", 4), ("DEM-GS-U-5", 3), ("DEM-SPR-H-5", 3),
        ("DEM-SW-H-5", 4), ("DEM-WND-H-3", 3), ("DEM-WHP-H-6", 4), ("WAR-SPR-H-7", 4), ("DTH-XB-H-7", 4),
        ("DTH-XB-U-6", 4), ("DTH-FST-H-6", 4), ("DTH-FST-S-7", 4), ("DTH-FST-M-7", 4), ("DTH-FST-U-5", 3),
        ("DTH-SW-H-2", 2)]


def test_each_scope_names_exactly_one_skill_and_the_sentence_names_it():
    """The tags of each row pick one weapon skill, and it is the one the sentence is about. Bladestorm (WAR-SW-U-5) is
    not among them: the coordinating session left it out, because the skill already removes the armour."""
    skills = _skills()
    for each in script.SKILL_ENCHANTMENTS:
        wanted = {tag.strip() for tag in each.skill_tags.split(",")}
        named = [skill["SkillName"] for skill in skills
                 if wanted <= {tag.strip() for tag in skill["Tags"].split(",")}]
        assert len(named) == 1, (each.pool_id, named)
        assert named[0] in each.sentence, (each.pool_id, named[0])
    assert "WAR-SW-U-5" not in {each.pool_id for each in script.SKILL_ENCHANTMENTS}


def test_the_skills_hold_what_the_sentences_lean_on():
    """Read from `game/Data/WeaponSkills.csv`. A skill row that changes any of these makes a sentence false."""
    # "strikes every enemy within 3 meters and knocks each one back": the hook's own knockback rides each blow, and
    # its own reach is under the 3 m the action strikes
    searing_hook = _params(_skill("Searing Hook"))
    assert searing_hook["Knockback"] == "4" and float(searing_hook["Radius"]) < 3, searing_hook
    # "strikes a full circle", "cuts a full circle": each is a melee strike narrower than one now
    for name in ("The Whole Weight", "Quench"):
        assert _skill(name)["Shape"] == "Strike" and float(_params(_skill(name))["Angle"]) < 360, name
    assert "Type.Melee" in _skill("Quench")["Tags"]
    # "Impale ... held in place": the skill's own pin
    assert _params(_skill("Impale"))["ForcedMovement"] == "Pin"
    # "so it always has a curse to copy": Malefice spreads curses
    assert "SpreadCurses" in _params(_skill("Malefice"))
    # "+200% bleed chance, so its bleed lands at twice its strength or more": a placed trap with no bleed of its own
    impaler = _params(_skill("Impaler"))
    assert impaler["PlacesTrap"] == "1" and "Ailment" not in impaler, impaler
    # "Gravetouch also has 100% Necrosis chance": its own ailment is another one
    assert _params(_skill("Gravetouch"))["Ailment"] == "Bleed"
    # "Every bolt of None Spared": a volley of several bolts
    assert int(_params(_skill("None Spared"))["Count"]) > 1
    # "Every enemy Severing Rush passes through": it passes through enemies
    assert _params(_skill("Severing Rush"))["PassesThroughEnemies"] == "1"
    # Quietus's cash-in, which deals its own new ailments at once (recorded in docs/DECISIONS.md)
    assert "CashInRadius" in _params(_skill("Quietus"))
