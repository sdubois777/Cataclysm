"""A leap tagged Type.Ranged looses its landing blow as bolts that fly, so Parting Shot must stay the only one.

`UCataclysmMovementSkill::LoosesBolts` (game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp) turns the
landing blow of every Mode=Leap skill whose tags hold `Type.Ranged` into bolts, one per enemy its search finds. That
followed the owner's ruling of 2026-12-14 on shots that strike at once ("Yes, they should be travelling bolts. As
should any other skill that uses a projectile like that"), and was chosen by the coordinating session the same day
over a new shape parameter because Parting Shot was the only leap so tagged. This check holds that: tagging a second
leap Type.Ranged fails here, and the message says what that leap will start doing.
"""

import csv
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

EXPECTED = {"Death_Crossbow_Movement"}


def _ranged_leaps():
    with WEAPON_SKILLS.open(encoding="utf-8", newline="") as handle:
        rows = list(csv.DictReader(handle))
    found = set()
    for row in rows:
        params = [part.strip() for part in row["ShapeParams"].split(";")]
        tags = [tag.strip() for tag in row["Tags"].split(",")]
        if "Mode=Leap" in params and "Type.Ranged" in tags:
            found.add(row["Name"])
    return rows, found


def test_the_table_has_leap_rows_to_check():
    # A control: a check over no leap at all would pass for any table.
    rows, _ = _ranged_leaps()
    leaps = [row["Name"] for row in rows if "Mode=Leap" in [p.strip() for p in row["ShapeParams"].split(";")]]
    assert len(leaps) > 5, f"only {len(leaps)} Mode=Leap rows were read from {WEAPON_SKILLS}"


def test_parting_shot_is_the_only_leap_tagged_ranged():
    _, found = _ranged_leaps()
    assert found == EXPECTED, (
        f"The Mode=Leap rows tagged Type.Ranged are {sorted(found)}, not {sorted(EXPECTED)}. Every leap so tagged "
        "looses its landing blow as bolts that fly (UCataclysmMovementSkill::LoosesBolts) instead of striking at once. "
        "If that is wanted for the new row, add it to EXPECTED; if not, drop its Type.Ranged tag."
    )
