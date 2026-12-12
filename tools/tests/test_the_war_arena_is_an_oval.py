"""The War Cataclysm's arena is the oval colosseum, at the proposal's sizes. `docs/Proposal_War_Cataclysm_Boss.md`.

WHY THIS EXISTS. The owner, 2026-12-09: "I thought the war room would be like a colleseum or gladiator arena", and
of the arena laid out in the proposal: "The arena idea is great, I love it." Slices W1 and W2 of War's Cataclysm boss
fight build the room and nothing in it:
- `LayoutFor` gives War's arena `ECataclysmFloorLayout::CataclysmColosseum`, asked of the ARENA'S Cataclysm;
- the wall's inner face is a true ellipse 24 m along X and 18 m along Y, 2 m thick square to it everywhere;
- the walkable cells are the 67 whose centres are inside the ellipse 2 m smaller on each axis, in a grid of 13 by 11;
- the centre stone, a disc 9.4 m across with no collision, lies on the centre cell, `Plan.Exit`, where the boss and the
  stairs stand.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests named at the end never
run on a pull request. Reading the source as text does.

WHAT IS NOT: whether the room is built, collides and is walked as stated in a world. The automation tests named at
the end check that.
"""

from __future__ import annotations

import math
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
DUNGEON = SOURCE / "Cataclysm" / "Dungeon"
TESTS = SOURCE / "Cataclysm" / "Tests"
EDITOR_TESTS = SOURCE / "CataclysmEditor" / "Tests"
BRIEF_CPP = DUNGEON / "CataclysmFloorBrief.cpp"
PLAN_H = DUNGEON / "CataclysmFloorPlan.h"
GENERATOR_H = DUNGEON / "CataclysmFloorGenerator.h"
GENERATOR_CPP = DUNGEON / "CataclysmFloorGenerator.cpp"
FLOOR_H = DUNGEON / "CataclysmDungeonFloor.h"
FLOOR_CPP = DUNGEON / "CataclysmDungeonFloor.cpp"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the function whose definition opens with `signature`."""
    start = text.find(signature)
    assert start != -1, f"no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} is not closed")


def constant(path: pathlib.Path, kind: str, name: str) -> float:
    match = re.search(rf"static constexpr {kind} {name} = ([0-9.]+)f?;", code(path))
    assert match, f"{path.name} no longer states {kind} {name}"
    return float(match.group(1))


def distance_to_ellipse(x: float, y: float, a: float, b: float, samples: int = 20000) -> float:
    """The distance from (x, y) to the ellipse of half-lengths a and b, by sampling its parametric angle."""
    return min(math.hypot(x - a * math.cos(t), y - b * math.sin(t))
               for t in (2.0 * math.pi * i / samples for i in range(samples)))


def test_wars_arena_is_the_colosseum() -> None:
    layout = body(code(BRIEF_CPP), "ECataclysmFloorLayout FCataclysmDungeonFloorRules::LayoutFor(")
    assert re.search(r"if\s*\(\s*Dungeon\.ArenaCataclysm\s*==\s*ECataclysmType::War\s*\)\s*\{\s*return\s+"
                     r"ECataclysmFloorLayout::CataclysmColosseum;", layout), (
        "LayoutFor no longer gives War's arena the colosseum")
    assert "CataclysmColosseum UMETA" in code(PLAN_H), "ECataclysmFloorLayout has no CataclysmColosseum"


def test_the_arenas_sizes_are_the_proposals() -> None:
    """The proposal's table, "The room: the arena": the sand 48 m by 36 m, the wall 4 m tall, the centre stone 9.4 m
    across. The wall's 2 m and 4 m are every wall's."""
    assert constant(FLOOR_H, "float", "ColosseumInnerHalfLengthCm") == 2400.0
    assert constant(FLOOR_H, "float", "ColosseumInnerHalfWidthCm") == 1800.0
    assert constant(FLOOR_H, "float", "ColosseumCentreStoneRadiusCm") == 470.0
    assert constant(FLOOR_H, "float", "WallThicknessCm") == 200.0
    assert constant(FLOOR_H, "float", "WallHeightCm") == 400.0
    assert constant(GENERATOR_H, "int32", "CataclysmColosseumWalkHalfLengthCm") == 2200.0
    assert constant(GENERATOR_H, "int32", "CataclysmColosseumWalkHalfWidthCm") == 1600.0
    assert constant(GENERATOR_H, "int32", "CataclysmColosseumReachCellsX") == 5.0
    assert constant(GENERATOR_H, "int32", "CataclysmColosseumReachCellsY") == 4.0


def test_the_walkable_cells_are_the_proposals_67_and_each_is_2_metres_from_the_wall() -> None:
    """Computed here from the constants, as the proposal computed it: 67 cells by row 1, 7, 9, 11, 11, 11, 9, 7, 1, every
    one at least 2 m from the true wall ellipse and every other cell centre inside the wall less than 2 m from it."""
    cell = constant(GENERATOR_H, "float", "CellSizeCm")
    walk_a = constant(GENERATOR_H, "int32", "CataclysmColosseumWalkHalfLengthCm")
    walk_b = constant(GENERATOR_H, "int32", "CataclysmColosseumWalkHalfWidthCm")
    wall_a = constant(FLOOR_H, "float", "ColosseumInnerHalfLengthCm")
    wall_b = constant(FLOOR_H, "float", "ColosseumInnerHalfWidthCm")
    reach_x = int(constant(GENERATOR_H, "int32", "CataclysmColosseumReachCellsX"))
    reach_y = int(constant(GENERATOR_H, "int32", "CataclysmColosseumReachCellsY"))
    rows: dict[int, int] = {}
    nearest_walkable = math.inf
    furthest_other = 0.0
    for dy in range(-(reach_y + 1), reach_y + 2):
        for dx in range(-(reach_x + 1), reach_x + 2):
            x, y = dx * cell, dy * cell
            walkable = (x / walk_a) ** 2 + (y / walk_b) ** 2 <= 1.0
            inside_the_wall = (x / wall_a) ** 2 + (y / wall_b) ** 2 < 1.0
            if walkable:
                rows[dy] = rows.get(dy, 0) + 1
                nearest_walkable = min(nearest_walkable, distance_to_ellipse(x, y, wall_a, wall_b))
            elif inside_the_wall:
                furthest_other = max(furthest_other, distance_to_ellipse(x, y, wall_a, wall_b))
    assert [rows[dy] for dy in sorted(rows)] == [1, 7, 9, 11, 11, 11, 9, 7, 1]
    assert sum(rows.values()) == 67
    assert abs(nearest_walkable - 200.0) < 0.1, nearest_walkable
    assert furthest_other < 200.0, furthest_other
    assert max(abs(dy) for dy in rows) == reach_y


def test_the_generator_and_the_floor_build_the_colosseum_on_their_own_paths() -> None:
    generate = body(code(GENERATOR_CPP), "FCataclysmFloorPlan FCataclysmFloorGenerator::Generate(")
    assert re.search(r"if\s*\(\s*Request\.Layout\s*==\s*ECataclysmFloorLayout::CataclysmColosseum\s*\)\s*\{\s*"
                     r"return\s+CataclysmColosseumPlan\(Seed\);", generate), (
        "Generate does not return the colosseum's own plan for its layout")
    build = body(code(FLOOR_CPP), "bool ACataclysmDungeonFloor::Build(")
    assert "if (IsColosseum())" in build, "ACataclysmDungeonFloor::Build has no colosseum branch"
    assert "CataclysmRoundMesh::OvalRing(" in build and "CataclysmRoundMesh::AddOval(" in build, (
        "the colosseum is not built with the oval helpers")


def test_the_boss_and_the_centre_stone_are_on_the_centre_cell() -> None:
    """THE ARENA'S BOSS STANDS ON `Plan.Exit`, THE CENTRE CELL (6, 5). War creature squads slice S2 places a War
    dungeon's floor boss and will re-read this; the centre stone is drawn there, with no collision."""
    plan = body(code(GENERATOR_CPP), "FCataclysmFloorPlan FCataclysmFloorGenerator::CataclysmColosseumPlan(")
    assert "Plan.Exit = Centre;" in plan
    assert "Plan.Entrance = Centre - FIntPoint(CataclysmColosseumReachCellsX, 0);" in plan
    build = body(code(FLOOR_CPP), "bool ACataclysmDungeonFloor::Build(")
    assert re.search(r"AddCylinder\(\s*Stone\s*,\s*WorldOfCell\(\s*Plan\.Exit\s*\)\s*-\s*GetActorLocation\(\)", build), (
        "the centre stone is not centred on the plan's centre cell")
    # `code` strips the `/*bCreateCollision=*/` label, so the argument reads `NoTangents, false)`.
    assert re.search(r"CreateMeshSection\(\s*ColosseumCentreStoneSection\s*,[^;]*?NoTangents\s*,\s*false\s*\)", build), (
        "the centre stone's section is not made without collision")


def test_the_colosseums_tests_are_registered() -> None:
    for folder, path, name in (
            (TESTS, "CataclysmFloorGeneratorTests.cpp", "Cataclysm.Dungeon.TheColosseumIsAnOvalOf67CellsTheSameOnEverySeed"),
            (TESTS, "CataclysmFloorGeneratorTests.cpp", "Cataclysm.Dungeon.TheSweepsLeaveOutOnlyTheThreeCataclysmRooms"),
            (TESTS, "CataclysmDungeonFloorTests.cpp",
             "Cataclysm.DungeonFloor.AnOvalRingsInnerFaceIsTheEllipseAndEveryOuterPointIsTwoMetresOut"),
            (TESTS, "CataclysmDungeonFloorTests.cpp",
             "Cataclysm.DungeonFloor.TheColosseumIsAnOvalFloorAnOvalWallAndACentreStone"),
            (TESTS, "CataclysmDungeonFloorTests.cpp", "Cataclysm.DungeonFloor.TheColosseumsWallStopsAWalkerAtItsInnerFace"),
            (TESTS, "CataclysmDungeonFloorTests.cpp",
             "Cataclysm.DungeonFloor.TheColosseumsCentreStoneLiesOnTheCentreCellAndBlocksNothing"),
            (EDITOR_TESTS, "CataclysmDungeonNavigationTests.cpp",
             "Cataclysm.DungeonFloor.TheColosseumGetsANavigationMeshUpToItsOvalWallAndNotBeyond"),
            (TESTS, "CataclysmFloorBriefTests.cpp",
             "Cataclysm.FloorBrief.EachArenaIsItsOwnCataclysmsRoomTheGraveyardTheColosseumOrTheRoundRoom")):
        tests = (folder / path).read_text(encoding="utf-8")
        assert re.search(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"' + re.escape(name) + '"', tests), (
            f"{name} is not registered in {path}")
