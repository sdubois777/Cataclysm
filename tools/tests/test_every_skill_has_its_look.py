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
TABLES = {"effect": SOURCE / "CataclysmSkillVisuals.cpp", "movement": SOURCE / "CataclysmSkillMovements.cpp"}

#: How many waited when the lists began, 2026-12-22: 229 skills, and the 43 basic attacks that joined them that evening, when the
#: owner's rule was read to cover those too. The Warhammer's six and the Greataxe's six have their effects since 2026-12-23. ONLY EVER LOWER THESE, in the
#: change that shortens the list.
AT_MOST = {"effect": 260, "movement": 272}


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
    return set(re.findall(r'\{TEXT\("(\w+)"\), E(?:Moment|Part)::', TABLES[kind].read_text(encoding="utf-8")))


def waiting(kind):
    return json.loads((ROOT / "tools/skills_waiting_for_looks.json").read_text(encoding="utf-8"))[kind]


@pytest.mark.parametrize("kind", TABLES)
def test_every_built_skill_has_one_or_waits_for_one(kind):
    have, wait = with_one(kind), waiting(kind)
    assert have, f"no {kind} row was found in {TABLES[kind].name}: this check reads nothing"
    assert len(wait) == len(set(wait)), f"a skill stands twice on the list of those that wait for a {kind}"
    neither = [name for name in built_skills() if name not in have and name not in wait]
    assert not neither, f"these skills have no {kind} of their own: {neither}. Give each one in {TABLES[kind].name}."
    both = sorted(have & set(wait))
    assert not both, f"these have a {kind} and still stand on the waiting list; take them off: {both}"
    unknown = sorted((have | set(wait)) - set(built_skills()))
    assert not unknown, f"no built skill has these names: {unknown}"


@pytest.mark.parametrize("kind", TABLES)
def test_the_waiting_list_only_gets_shorter(kind):
    assert len(waiting(kind)) <= AT_MOST[kind], f"a skill was added to the list of those that wait for a {kind}; make it one instead"
