"""No skill that a row makes circle its thrower may state burning ground.

WHY. Issue #3250. A shot's ground is laid along the way it flew, one patch for each stretch of that way. A circling
throw notes its whole circle for every turn it makes: eight turns at 3 metres is about 64 stretches, so a skill that
stated ground and pierced would leave about 64 patches from one throw. Nothing does today: the only skill a row makes
circle is Skirmish, whose row states no ground. The comment at `NoteStep` in
`ACataclysmProjectile::StepRoundItsThrower` says so, and this holds it true.
"""

from __future__ import annotations

import csv
import pathlib

DATA = pathlib.Path(__file__).resolve().parents[2] / "game" / "Data"


def rows(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def tags(cell: str) -> set[str]:
    return {tag.strip() for tag in cell.split(",") if tag.strip()}


def skills_that_circle(effects: list[dict[str, str]], skills: list[dict[str, str]]) -> list[dict[str, str]]:
    """The weapon skills holding every tag some `projectile_orbit_metres` row requires."""
    required = [tags(row["RequiredTags"]) for row in effects if row["Stat"] == "projectile_orbit_metres"]
    assert required, "no row makes a throw circle any more: remove this check and the comment it names"
    return [skill for skill in skills if any(need <= tags(skill["Tags"]) for need in required)]


def states_ground(skill: dict[str, str]) -> bool:
    return "GroundRadius=" in skill["ShapeParams"] or "GroundDuration=" in skill["ShapeParams"]


def test_no_skill_that_circles_its_thrower_states_ground() -> None:
    skills = rows("WeaponSkills.csv")
    circling = skills_that_circle(rows("EnchantmentEffects.csv") + rows("PassiveEffects.csv"), skills)
    assert [skill["SkillName"] for skill in circling] == ["Skirmish"]
    # THE CONTROL: the check can see ground when a row states it.
    assert any(states_ground(skill) for skill in skills)
    assert not [skill["SkillName"] for skill in circling if states_ground(skill)]
