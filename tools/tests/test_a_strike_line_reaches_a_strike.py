"""Every row giving a strike a line reaches at least one skill of the Strike shape, and only skills of that shape.

`strike_line_metres` ("Your Rending Strike is a 6 meter thrust through every enemy in its line", WAR-SW-H-1, accepted
by the coordinating session 2026-12-11) is read by `UCataclysmStrikeSkill::LineReachCm` and by nothing else. A row
reaching a skill of another shape -- a Projectile, a Charge -- is a row that does nothing there, so the sentence would
promise what the game does not do. The generator refuses an unscoped row
(`refuse_a_strike_line_row_the_game_cannot_read`); this reads the scoped ones against the shipped skills.

REACH is the stat pipeline's, as `test_one_value_shape_words_reach_a_skill_once.py` reads it: a row reaches a skill when
the skill holds every required tag, a held child tag counting for its parent.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from test_one_value_shape_words_reach_a_skill_once import _read, _split, reaches  # noqa: E402

STAT = "strike_line_metres"
STRIKE = "Strike"


def line_problems(effects: list[dict[str, str]], skills: list[dict[str, str]]) -> tuple[list[str], int]:
    """(problems, the number of line rows read)."""
    problems = []
    read = 0
    for row in effects:
        if row.get("Stat", "").strip() != STAT:
            continue
        read += 1
        required = _split(row.get("RequiredTags"))
        reached = [skill for skill in skills
                   if skill.get("SkillName", "").strip() and reaches(required, _split(skill.get("Tags")))]
        if not any(skill.get("Shape") == STRIKE for skill in reached):
            problems.append(f"{row['Name']} ({', '.join(required)}) reaches no skill of the Strike shape")
        for skill in reached:
            if skill.get("Shape") != STRIKE:
                problems.append(f"{row['Name']} reaches {skill['Name']} ({skill['SkillName']}), whose shape is "
                                f"{skill.get('Shape')!r}: nothing reads the line there")
    return problems, read


def test_every_line_row_reaches_strikes_and_only_strikes():
    """The check itself, on the shipped tables. It reports how many rows it read, so a renamed stat that left nothing
    to read fails rather than passing on nothing."""
    problems, read = line_problems(_read("EnchantmentEffects.csv"), _read("WeaponSkills.csv"))
    assert read >= 1, "no strike_line_metres row was read; the check would pass on nothing"
    assert not problems, "\n".join(problems)


def test_the_rules_fire_on_rows_that_break_them():
    rending = {"Name": "War_Sword_Heavy", "SkillName": "Rending Strike", "Shape": "Strike",
               "Tags": "Item.Weapon.Sword, Element.War, Type.Strike, Slot.Heavy"}
    axe = {"Name": "War_Axe_Special", "SkillName": "Thrown Axe", "Shape": "Projectile",
           "Tags": "Item.Weapon.Axe, Element.War, Type.Projectile, Slot.Special"}
    skills = [rending, axe]

    def row(tags: str) -> dict[str, str]:
        return {"Name": "Line#1", "Stat": STAT, "RequiredTags": tags}

    assert line_problems([row("Item.Weapon.Sword, Element.War, Slot.Heavy")], skills) == ([], 1)

    nothing, _ = line_problems([row("Item.Weapon.Whip, Element.War, Slot.Heavy")], skills)
    assert len(nothing) == 1 and "reaches no skill of the Strike shape" in nothing[0], nothing

    wide, _ = line_problems([row("Element.War")], skills)
    assert len(wide) == 1 and "War_Axe_Special" in wide[0] and "'Projectile'" in wide[0], wide

    other = {"Name": "Other#1", "Stat": "strike_thrown_metres", "RequiredTags": "Element.War"}
    assert line_problems([other], skills) == ([], 0)
