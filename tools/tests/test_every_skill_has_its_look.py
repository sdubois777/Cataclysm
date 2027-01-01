"""Every built skill has an effect and a movement of its own, or stands on the list of those that still wait.

The owner, 2026-12-22: "from now on all skill work is required to have the nice vfx. And not just stand in vfx, vfx that fits how the
skill is intended to look", and "include the character animations when using abilities into that".
"""
import csv
import json
import re
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game/Source/Cataclysm/AbilitySystem"
#: One file for each damage type, `CataclysmSkillVisualsDemonic.cpp` the first.
TABLES = {"effect": "CataclysmSkillVisuals*.cpp", "movement": "CataclysmSkillMovements*.cpp"}

#: How many waited when the lists began, 2026-12-22: 229 skills, and the 43 basic attacks that joined them that evening, when the
#: owner's rule was read to cover those too. ONLY EVER LOWER THESE, in the change that
#: shortens the list.
AT_MOST = {"effect": 77, "movement": 77}


def rows_of(name):
    with open(ROOT / "game/Data" / name, encoding="utf-8-sig", newline="") as sheet:
        return list(csv.DictReader(sheet))


def built_skills():
    """The skills with a shape, and the basic attack of every weapon and damage type that has at least one of them."""
    skills = [row for row in rows_of("WeaponSkills.csv") if row["Shape"]]
    swings = {row["WeaponType"] for row in rows_of("ItemBases.csv") if row["BasicShape"]}
    basics = {f"{row['DamageType']}_{row['WeaponType'].replace(' ', '_')}_Basic" for row in skills if row["WeaponType"] in swings}
    return [row["Name"] for row in skills] + sorted(basics)


def with_one(kind):
    text = "".join(path.read_text(encoding="utf-8") for path in sorted(SOURCE.glob(TABLES[kind])))
    # A SKILL WHOSE LOOK IS A KIND OF ITS OWN (`FCataclysmOtherLook`) and has no row in a table: its file names it.
    others = "".join(path.read_text(encoding="utf-8") for path in sorted(SOURCE.glob("Cataclysm*Look.cpp"))) if kind == "effect" else ""
    its_own = set(re.findall(r'::SkillRow = TEXT\("(\w+)"\)', others))
    # WHAT ANY TRAP OR GADGET SHOWS stands under `<type>_Device`, and any widened strike's sweep under `<type>_AnyStrike`. Neither is a skill.
    return its_own | {name for name in re.findall(r'\{TEXT\("(\w+)"\), E(?:Moment|Part)::', text) if name != "Device" and not name.endswith(("_Device", "_AnyStrike"))}


def test_every_damage_type_with_effects_has_its_own_for_traps_and_widened_strikes():
    """A trap that holds a Death skill must not show Demonic fire, so each type names its own (2026-12-23)."""
    text = "".join(path.read_text(encoding="utf-8") for path in sorted(SOURCE.glob(TABLES["effect"])))
    have = set(re.findall(r'\{TEXT\("(\w+)"\), EMoment::(\w+)', text))
    needs = {("Device", moment) for moment in ("DeviceStrikes", "DeviceFlares", "DevicePulls", "DeviceWave", "DeviceBursts", "DeviceGives", "DeviceGiven",
                                                   "DeviceHolds")}
    needs |= {("AnyStrike", moment) for moment in ("HalfRound", "AllRound", "StruckAgain", "Phantom", "Blast")}
    types = {name.split("_", 1)[0] for name in with_one("effect")}
    assert "Demonic" in types
    missing = sorted((f"{kind}_{name}", moment) for kind in types for name, moment in needs if (f"{kind}_{name}", moment) not in have)
    assert not missing, f"these have no effect: {missing}"


def waiting(kind):
    return json.loads((ROOT / "tools/skills_waiting_for_looks.json").read_text(encoding="utf-8"))[kind]


@pytest.mark.parametrize("kind", TABLES)
def test_every_built_skill_has_one_or_waits_for_one(kind):
    have, wait = with_one(kind), waiting(kind)
    assert have, f"no {kind} row was found in {TABLES[kind]}: this check reads nothing"
    assert len(wait) == len(set(wait)), f"a skill stands twice on the list of those that wait for a {kind}"
    neither = [name for name in built_skills() if name not in have and name not in wait]
    assert not neither, f"these skills have no {kind} of their own: {neither}. Give each one in {TABLES[kind]}."
    both = sorted(have & set(wait))
    assert not both, f"these have a {kind} and still stand on the waiting list; take them off: {both}"
    unknown = sorted((have | set(wait)) - set(built_skills()))
    assert not unknown, f"no built skill has these names: {unknown}"


@pytest.mark.parametrize("kind", TABLES)
def test_the_waiting_list_only_gets_shorter(kind):
    assert len(waiting(kind)) <= AT_MOST[kind], f"a skill was added to the list of those that wait for a {kind}; make it one instead"


def enchantments_of_skills_with_effects(and_those_that_wait=False):
    """The working enchantments that ask for the weapon, the damage type and the slot of one skill that has effects of its own. An aura is every
    weapon's ("All"), so its enchantments name none. NOT ONE THAT WAITS FOR ITS LOOK (`WaitsForItsLook`): it reaches no player until that is made,
    and is asked for here from the change on that takes the mark off."""
    waits = {row["Name"] for row in rows_of("EnchantmentsPositive.csv") if row["WaitsForItsLook"] == "True"}
    asked = {}
    for skill in with_one("effect"):
        damage, rest = skill.split("_", 1)
        weapon, slot = rest.rsplit("_", 1)
        # AN AURA IS OF NO WEAPON (`War_All_Aura`), and its enchantments ask for none.
        asked[skill] = {f"Element.{damage}", f"Slot.{slot}"} | ({f"Item.Weapon.{weapon.replace('_', '')}"} if weapon != "All" else set())
    return {row["Enchantment"] for row in rows_of("EnchantmentEffects.csv")
            if (and_those_that_wait or row["Enchantment"] not in waits) and any(tags <= {tag.strip() for tag in row["RequiredTags"].split(",")} for tags in asked.values())}


def test_every_enchantment_of_a_skill_with_effects_says_what_it_looks_like():
    """The coordinator's rule of 2026-12-23, after the owner asked whether the effects were tried with the enchantments that change a skill."""
    texts = {row["Name"]: row["Effect"] for name in ("EnchantmentsPositive.csv", "EnchantmentsNegative.csv") for row in rows_of(name)}
    section = (ROOT / "docs/Skill_Looks.md").read_text(encoding="utf-8").split("## What the skill enchantments change", 1)[1]
    lines = dict(re.findall(r"^\| (.+?) \| (looks: .{20,}|same look, because .{20,}) \|$", section, re.MULTILINE))
    wanted = {texts[name] for name in enchantments_of_skills_with_effects()}
    # ITS LINE MAY STAND BEFORE ITS MARK COMES OFF: the looks land first, and the workbook that frees them after.
    may_stand = {texts[name] for name in enchantments_of_skills_with_effects(and_those_that_wait=True)}
    assert len(wanted) >= 20, "this check reads nothing"
    assert not wanted - set(lines), f"docs/Skill_Looks.md does not say what these look like: {sorted(wanted - set(lines))}"
    assert not set(lines) - may_stand, f"docs/Skill_Looks.md describes these, which no skill with effects has: {sorted(set(lines) - may_stand)}"
