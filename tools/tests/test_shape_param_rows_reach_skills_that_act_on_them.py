"""The generator refuses a shape-parameter row whose skills would ignore it. Issue #3098, Part 1.

`refuse_a_shape_row_its_skills_ignore` in `tools/generate_datatables.py` reads the stats and the table of which shapes
act on each key from `CataclysmShapeParamRows.cpp`, so the game and the generator cannot disagree. These tests run it
on hand-made tables; the shipped tables carry no such row yet, which `generate_datatables.py --check` covers.
"""

from __future__ import annotations

import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

from generate_datatables import refuse_a_shape_row_its_skills_ignore, shape_acts_on  # noqa: E402

LUNGE = {"Name": "War_Sword_Movement", "SkillName": "Lunge", "Shape": "Movement",
         "ShapeParams": "Mode=Charge; Range=6; Radius=1.5",
         "Tags": "Item.Weapon.Sword, Element.War, Type.Melee, Slot.Movement"}
SKULL_SPLITTER = {"Name": "War_Axe_Ultimate", "SkillName": "Skull Splitter", "Shape": "Strike",
                  "ShapeParams": "Radius=2; Angle=90",
                  "Tags": "Item.Weapon.Axe, Element.War, Type.Melee, Slot.Ultimate"}
AXE_TAGS = "Item.Weapon.Axe, Element.War, Slot.Ultimate"
SWORD_TAGS = "Item.Weapon.Sword, Element.War, Slot.Movement"


def refused(*rows: dict, sheet: str = "EnchantmentEffects") -> list[str]:
    return refuse_a_shape_row_its_skills_ignore({"WeaponSkills": [LUNGE, SKULL_SPLITTER], sheet: list(rows)})


def row(name: str, stat: str, tags: str) -> dict:
    return {"Name": name, "Stat": stat, "ValueKind": "flat", "RequiredTags": tags, "Action": ""}


def test_the_table_is_read_from_the_game():
    assert shape_acts_on("Projectile", "OnDeath", "Leap")
    assert not shape_acts_on("Strike", "OnDeath", "Leap")
    assert shape_acts_on("Strike", "OnDeath", "Release")
    assert shape_acts_on("Movement", "Mode") and not shape_acts_on("Strike", "Mode")


def test_rows_its_skills_act_on_are_accepted():
    assert refused(row("a#1", "shape_mode_blink", SWORD_TAGS),
                   row("b#1", "shape_duration", AXE_TAGS),
                   row("c#1", "shape_forced_movement_pull", AXE_TAGS),
                   row("d#1", "shape_on_death_release", AXE_TAGS)) == []


def test_a_word_on_a_shape_that_ignores_it_is_refused_by_name():
    problems = refused(row("leap#1", "shape_on_death_leap", AXE_TAGS))
    assert len(problems) == 1 and "leap#1" in problems[0] and "War_Axe_Ultimate" in problems[0], problems
    problems = refused(row("mode#1", "shape_mode_charge", AXE_TAGS))
    assert len(problems) == 1 and "does not act on Mode=Charge" in problems[0], problems


def test_a_number_on_a_shape_that_ignores_it_is_refused():
    problems = refused(row("returns#1", "shape_returns", AXE_TAGS))
    assert len(problems) == 1 and "does not act on Returns" in problems[0], problems


def test_a_word_missing_what_it_needs_is_refused_with_the_skill_rows_own_reason():
    """`FervourSpent` needs `SpendsAllFervour`, which the axe does not state, so its own row would be refused too."""
    problems = refused(row("spent#1", "shape_scaling_source_fervour_spent", AXE_TAGS))
    assert len(problems) == 1 and "would be refused in the skill's own row" in problems[0], problems


def test_a_row_reaching_no_skill_is_refused_and_a_passive_row_is_read_too():
    problems = refused(row("nobody#1", "shape_duration", "Item.Weapon.Bow, Element.War, Slot.Heavy"))
    assert len(problems) == 1 and "reaches no named weapon skill" in problems[0], problems
    problems = refused(row("node#1", "shape_on_death_leap", AXE_TAGS), sheet="PassiveEffects")
    assert len(problems) == 1 and problems[0].startswith("PassiveEffects/node#1"), problems


def test_a_row_that_is_not_a_shape_stat_or_carries_an_action_is_left_alone():
    assert refused(row("damage#1", "attack_damage", AXE_TAGS),
                   dict(row("act#1", "shape_on_death_leap", AXE_TAGS), Action="apply_status")) == []
