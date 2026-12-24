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

from generate_datatables import (  # noqa: E402
    DataError,
    parse_shape_params,
    refuse_a_shape_row_its_skills_ignore,
    shape_acts_on,
)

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


# ROWS THE GAME READS AND THEN DOES NOTHING WITH, found planning batch 4 of skill enchantments. Each skill below carries
# the keys these checks read exactly as its row in game/Data/WeaponSkills.csv states them (a reach at death, a terrain's
# size and time, a Count and an Interval); keys these checks do not read are left out.
HEX_OF_CINDERS = {"Name": "Demonic_Wand_Support", "SkillName": "Hex of Cinders", "Shape": "Debuff",
                  "ShapeParams": "Range=12; MaxTargets=1; EffectDuration=6; Effect=Shred; SpreadWhen=Burning; "
                                 "SpreadRadius=4",
                  "Tags": "Item.Weapon.Wand, Element.Demonic, Type.Spell, Type.Debuff, Slot.Support"}
QUARRY = {"Name": "Death_Bow_Support", "SkillName": "Quarry", "Shape": "Debuff",
          "ShapeParams": "Range=15; MaxTargets=1; EffectDuration=12; Effect=Quarry; OnDeath=SpreadDebuff; "
                         "OnDeathRange=8",
          "Tags": "Item.Weapon.Bow, Element.Death, Type.Debuff, Slot.Support"}
COFFIN_NAIL = {"Name": "Death_Crossbow_Heavy", "SkillName": "Coffin Nail", "Shape": "Projectile",
               "ShapeParams": "Range=14; Radius=0.4; Pierce=0; Speed=3000",
               "Tags": "Item.Weapon.Crossbow, Element.Death, Type.Ranged, Slot.Heavy"}
RESTLESS_SPIRITS = {"Name": "Death_Wand_Special", "SkillName": "Restless Spirits", "Shape": "Projectile",
                    "ShapeParams": "Range=12; Radius=1; Speed=1800; Count=6; Duration=2; Interval=0.33; "
                                   "TargetMode=Nearest",
                    "Tags": "Item.Weapon.Wand, Element.Death, Type.Ranged, Slot.Special"}
NAIL_DOWN = {"Name": "Demonic_Spear_Movement", "SkillName": "Nail Down", "Shape": "Movement",
             "ShapeParams": "Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Burn=1",
             "Tags": "Item.Weapon.Spear, Element.Demonic, Type.Melee, Slot.Movement"}
CRATER = {"Name": "Demonic_Hammer_Movement", "SkillName": "Crater", "Shape": "Movement",
          "ShapeParams": "Mode=Leap; Range=9; Radius=5; Burn=1; Terrain=Pit; TerrainSize=5; TerrainDuration=8",
          "Tags": "Item.Weapon.Warhammer, Element.Demonic, Type.Melee, Slot.Movement"}
IGNORED_SKILLS = [HEX_OF_CINDERS, QUARRY, COFFIN_NAIL, RESTLESS_SPIRITS, NAIL_DOWN, CRATER]


def refused_on(skill: dict, stat: str) -> list[str]:
    """What the check says of one row of `stat` scoped to `skill` alone, among the six skills above."""
    weapon = next(tag.strip() for tag in skill["Tags"].split(",") if tag.strip().startswith("Item.Weapon."))
    element = next(tag.strip() for tag in skill["Tags"].split(",") if tag.strip().startswith("Element."))
    slot = next(tag.strip() for tag in skill["Tags"].split(",") if tag.strip().startswith("Slot."))
    return refuse_a_shape_row_its_skills_ignore(
        {"WeaponSkills": IGNORED_SKILLS,
         "EnchantmentEffects": [row(f"{skill['SkillName']}#1", stat, f"{weapon}, {element}, {slot}")]})


def test_a_row_may_make_a_leap_of_a_charge_that_passes_through_enemies():
    """Nail Down's vault. The charge's own key says nothing on a leap, so the game leaves it unread and so does the check.
    A terrain with no size is still refused."""
    passing = dict(NAIL_DOWN, ShapeParams=NAIL_DOWN["ShapeParams"] + "; PassesThroughEnemies=1")
    tags = "Item.Weapon.Spear, Element.Demonic, Slot.Movement"

    def said(stat: str) -> list[str]:
        return refuse_a_shape_row_its_skills_ignore(
            {"WeaponSkills": [passing], "EnchantmentEffects": [row("Nail Down#1", stat, tags)]})

    assert said("shape_mode_leap") == []
    assert len(said("shape_terrain_thicket")) == 1


def test_a_curse_that_passes_on_at_death_needs_the_skills_own_reach():
    """Hex of Cinders states no `OnDeathRange`, and the game marks a curse to pass on only with one above nought."""
    problems = refused_on(HEX_OF_CINDERS, "shape_on_death_spread_debuff")
    assert len(problems) == 1 and "Hex of Cinders#1" in problems[0], problems
    assert "OnDeath=SpreadDebuff and no OnDeathRange above nought" in problems[0], problems
    assert refused_on(QUARRY, "shape_on_death_spread_debuff") == []


def test_a_weapon_that_leaps_on_at_death_needs_the_skills_own_reach():
    """The buried weapon is left only with an `OnDeathRange` above nought, and Coffin Nail states none."""
    problems = refused_on(COFFIN_NAIL, "shape_on_death_leap")
    assert len(problems) == 1 and "OnDeath=Leap and no OnDeathRange above nought" in problems[0], problems


def test_terrain_needs_the_skills_own_size_and_time():
    """Nail Down states neither, so a thicket on it is laid nowhere; Crater states both."""
    problems = refused_on(NAIL_DOWN, "shape_terrain_thicket")
    assert len(problems) == 1 and "Terrain=Thicket and no TerrainSize above nought" in problems[0], problems
    assert refused_on(CRATER, "shape_terrain_thicket") == []


def test_a_count_on_a_projectile_that_throws_once_is_refused():
    """`ParamsFor` adds to a Projectile's `Count` only where it throws repeatedly; Restless Spirits does."""
    problems = refused_on(COFFIN_NAIL, "shape_count")
    assert len(problems) == 1 and "a Projectile that throws once" in problems[0], problems
    assert refused_on(RESTLESS_SPIRITS, "shape_count") == []


def test_a_skills_own_row_is_refused_for_a_reach_or_a_terrain_it_does_not_state():
    """The reach and terrain checks live in `parse_shape_params`, so a weapon skill row is held to them as well."""
    for params, reason in (
            ("Range=12; MaxTargets=1; EffectDuration=6; Effect=Shred; OnDeath=SpreadDebuff",
             "OnDeath=SpreadDebuff and no OnDeathRange"),
            ("Range=12; MaxTargets=1; EffectDuration=6; Effect=Shred; OnDeath=SpreadDebuff; OnDeathRange=0",
             "OnDeath=SpreadDebuff and no OnDeathRange"),
            ("Mode=Leap; Range=9; Radius=5; Terrain=Pit; TerrainSize=5",
             "Terrain=Pit and no TerrainDuration above nought")):
        shape = "Debuff" if "Effect=" in params else "Movement"
        try:
            parse_shape_params(params, shape, "trial")
        except DataError as error:
            assert reason in str(error), error
        else:
            raise AssertionError(f"{params} was accepted")
