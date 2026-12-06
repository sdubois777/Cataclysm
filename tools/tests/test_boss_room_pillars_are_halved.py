"""The round boss room's stone pillars are 2 m across, half their cell, and the documents' shelter figure follows.

WHY THIS EXISTS. After the seventh play of the Psyker's fight, on 2026-12-06, the project owner wrote "I think we
should cut the width of the pillars by around half, it's ok if the player needs to use a movement skill to get to
safety so don't adjust the speed of the abilities." `ACataclysmDungeonFloor::RoundRoomPillarRadiusCm` went from 200 to
100. `docs/DECISIONS.md` has the entry.

WHY IT IS CHECKED FROM PYTHON AS WELL. Continuous integration compiles no C++, so the automation tests that build the
room never run on a pull request. Reading the source does: the radius, the navigation block reading it, and the
worst-placed player's distance to shelter that the GDD and the Psyker's proposal state, computed from the constants.
"""

from __future__ import annotations

import math
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
FLOOR_H = DUNGEON / "CataclysmDungeonFloor.h"
GENERATOR_H = DUNGEON / "CataclysmFloorGenerator.h"
PILLAR_CPP = DUNGEON / "CataclysmBreakablePillar.cpp"
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_Psyker_Boss_Fight.md"


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return path.read_text(encoding="utf-8")


def without_comments(text: str) -> str:
    """`text` with block and line comments removed, so a name a comment mentions does not pass for code."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def constant(path: pathlib.Path, kind: str, name: str) -> float:
    found = re.findall(rf"static\s+constexpr\s+{kind}\s+{name}\s*=\s*([\d.]+)f?\s*;", without_comments(read(path)))
    assert len(found) == 1, f"{path.name} should declare {name} once, found {found}"
    return float(found[0])


def worst_distance_to_shelter_m(pillar_radius_cm: float, pillar_out_cm: float, wall_cm: float) -> float:
    """The worst-placed player's distance to shelter: at the wall, half-way between two pillars on the axes.

    A pillar shelters the wedge bounded by the two lines from the room's middle that touch it, half-angle
    asin(radius / distance out). The worst-placed player stands at the wall at 45 degrees, and the nearest sheltered
    ground is the wedge's edge, a perpendicular distance of wall x sin(45 degrees - half-angle) away. This is the method
    that gives the 11.2 m the documents stated for the 4 m pillars.
    """
    half_angle = math.asin(pillar_radius_cm / pillar_out_cm)
    return wall_cm * math.sin(math.radians(45.0) - half_angle) / 100.0


def test_a_pillar_is_half_its_cells_width_across() -> None:
    """2 x RoundRoomPillarRadiusCm is half CellSizeCm: 2 m across in a 4 m cell, as the owner asked on 2026-12-06."""
    radius = constant(FLOOR_H, "float", "RoundRoomPillarRadiusCm")
    cell = constant(GENERATOR_H, "float", "CellSizeCm")
    assert 2.0 * radius == cell / 2.0, (
        f"the owner asked, 2026-12-06, for the pillars at about half their width: 4 m across in a {cell / 100:g} m "
        f"cell became 2 m; RoundRoomPillarRadiusCm is {radius:g}")


def test_the_navigation_block_follows_the_pillars_radius() -> None:
    """The block that takes the pillar off the navigation mesh is a square of the pillar's own radius, not its cell."""
    code = without_comments(read(PILLAR_CPP))
    assert re.search(r"const\s+float\s+Half\s*=\s*ACataclysmDungeonFloor::RoundRoomPillarRadiusCm\s*;", code), (
        "the navigation block's half-width should be the pillar's radius")
    assert re.search(r"FailsafeExtent\s*=\s*FVector\(\s*Half\s*,\s*Half\s*,", code), (
        "the navigation block's extent should be that half-width across the floor")


def test_the_documents_shelter_distance_is_the_one_the_constants_give() -> None:
    """The GDD and the proposal state the worst-placed player's distance to shelter that the constants give."""
    radius = constant(FLOOR_H, "float", "RoundRoomPillarRadiusCm")
    wall = constant(FLOOR_H, "float", "RoundRoomWallRadiusCm")
    out = constant(GENERATOR_H, "int32", "CataclysmBossRoomPillarCells") * constant(GENERATOR_H, "float", "CellSizeCm")
    distance = f"{worst_distance_to_shelter_m(radius, out, wall):.1f}"
    gdd = re.sub(r"\s+", " ", read(GDD))
    assert f"The worst-placed player is {distance} metres from shelter" in gdd, (
        f"the GDD's Psychic Nova bullet should give the worst-placed player {distance} m from shelter")
    proposal = read(PROPOSAL)
    assert f"is {distance} m from shelter" in proposal, (
        f"the Psyker proposal's row 14 and Psychic Collapse's row 0 should give {distance} m from shelter")


def test_the_method_gives_the_figure_stated_for_the_old_pillars() -> None:
    """CONTROL: with the 4 m pillars the method gives the 11.2 m the documents stated before 2026-12-06."""
    assert f"{worst_distance_to_shelter_m(200.0, 800.0, 2200.0):.1f}" == "11.2"
    assert f"{worst_distance_to_shelter_m(100.0, 800.0, 2200.0):.1f}" == "13.5"
