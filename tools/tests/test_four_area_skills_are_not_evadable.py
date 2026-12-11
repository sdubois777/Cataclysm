"""Four player skills' first blows are area attacks and cannot be evaded; Suppressing Fire and nine others' can.

THE OWNER'S RULE, 2026-12-10: "They should follow the evade rules. Of they're direct attacks them yes, if they're aoes
then no". `UCataclysmSkillEffects::IsAreaDamage` counts a blow as area damage, which is not evaded, only when the
skill's tags carry `Type.AOE.PointBlank` or `Type.AOE.Aura`; `Type.AOE.Persistent` is the ground a skill leaves and
does not count. Asked about the skills that carried only the ground tag and whose first blow hits every enemy in a
radius, the owner answered "Yes, all four" for Blood Pyre, Bile Flask, Ashwalk and Vesselstep, and that Suppressing
Fire stays evadable, "as its text says".

`tools/reapply_four_area_skills_workbook_edit.py` writes the tag into the workbook. The Unreal tests
`Cataclysm.AreaSkillRows.*` ask the real function about the regenerated `DT_WeaponSkills`; these ask the CSV, with the
function's rule read from its source so the two cannot drift apart.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_four_area_skills_workbook_edit as reapply  # noqa: E402

WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
SKILL_EFFECTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillEffects.cpp"

GROUND = "Type.AOE.Persistent"
RULED_AREAS = frozenset({"Blood Pyre", "Bile Flask", "Ashwalk", "Vesselstep"})
#: Suppressing Fire, ruled evadable, and the nine others that carry the ground tag and no area tag: charges, throws and
#: skills whose blow strikes one target.
STILL_DIRECT = frozenset({"Suppressing Fire", "Emberhaul", "Emberhurl", "Sundering Throw", "Cinder Rush",
                          "Retch Rush", "Foul Wake", "Tether", "Groundbreaker", "Upthrust"})


def area_tags() -> set[str]:
    """The tag names `IsAreaDamage` loops over, read from its source."""
    text = SKILL_EFFECTS.read_text(encoding="utf-8")
    loop = re.search(r"bool UCataclysmSkillEffects::IsAreaDamage\(.*?for \(const TCHAR\* Name : \{([^}]*)\}",
                     text, re.S)
    assert loop, "IsAreaDamage's loop over its tag names was not found"
    names = set()
    for constant in (part.strip() for part in loop.group(1).split(",")):
        value = re.search(rf"UCataclysmSkillEffects::{constant}\s*=\s*TEXT\(\"([^\"]+)\"\)", text)
        assert value, f"{constant} has no definition"
        names.add(value.group(1))
    return names


def skills() -> dict[str, list[str]]:
    with WEAPON_SKILLS.open(encoding="utf-8", newline="") as handle:
        return {row["SkillName"]: [tag.strip() for tag in row["Tags"].split(",")] for row in csv.DictReader(handle)}


def is_area(tags: list[str]) -> bool:
    return bool(area_tags() & set(tags))


def test_the_rule_read_from_the_source_is_point_blank_or_aura():
    assert area_tags() == {"Type.AOE.PointBlank", "Type.AOE.Aura"}


def test_the_four_ruled_areas_are_area_damage():
    rows = skills()
    for name in sorted(RULED_AREAS):
        assert GROUND in rows[name], f"{name} lost its ground tag"
        assert is_area(rows[name]), f"{name}'s first blow can be evaded: {rows[name]}"


def test_suppressing_fire_and_the_other_nine_stay_evadable():
    rows = skills()
    for name in sorted(STILL_DIRECT):
        assert GROUND in rows[name], f"{name} lost its ground tag"
        assert not is_area(rows[name]), f"{name}'s first blow is area damage: {rows[name]}"


def test_every_skill_with_only_the_ground_tag_is_one_of_the_ten():
    # SO A NEW ROW CARRYING ONLY THE GROUND TAG IS NOTICED, and somebody asks whether its first blow is an area.
    only_ground = {name for name, tags in skills().items() if GROUND in tags and not is_area(tags)}
    assert only_ground == STILL_DIRECT


def test_the_script_edits_exactly_the_four_and_only_adds_the_area_tag():
    assert {name for name, _, _ in reapply.EDITS} == RULED_AREAS
    for name, before, after in reapply.EDITS:
        old = [tag.strip() for tag in before.split(",")]
        new = [tag.strip() for tag in after.split(",")]
        assert [tag for tag in new if tag != "Type.AOE.PointBlank"] == old, name
        assert new.index("Type.AOE.PointBlank") + 1 == new.index(GROUND), name


def test_the_script_refuses_a_cell_that_already_holds_the_area_tag_twice_over():
    try:
        reapply.after("Type.AOE.PointBlank, Type.AOE.Persistent")
    except ValueError:
        return
    raise AssertionError("after() accepted a cell that already holds the area tag")
