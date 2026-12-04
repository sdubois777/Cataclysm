"""Stairs partway along the floor, one dungeon in three a cavern, a boss room on every boss floor. Issues #3036, #3047.

THE OWNER, 2026-12-02: "I can basically tell where the exit is going to be when I load in", "100+ floors of walking
from one corner to the opposite one isn't fun", and "anytime there's a boss, it should have it's own "Boss Room" with
the stairs." The coordinating session ruled the entrance in a random room, the stairs 50% to 80% along the longest
walk, and Caverns for one dungeon in three. THE OWNER, 2026-12-03: "the change to the placement of the stairs was too
extreme. Now they're appearing the next room over sometimes", and chose "Further only": the stairs 70% to 90% along.
Then: "for that stairwell distance fix, make the top end 100% of the walk".

WHY IT IS A PYTHON TEST. Continuous integration does not build the C++. The automation tests named in
`docs/DECISIONS.md` (2026-12-02, #3036 and #3047) check the floors when the game is built; this reads the source on
every pull request and holds what would break silently: the ruled figures, which floors ask for the new placement and
a boss room, that nothing carved later reaches into the room, and that a dungeon whose rows need Halls is never a
cavern.

WHAT IT CANNOT CHECK. Anything about a built floor. It reads code with its comments removed, so a sentence in a
comment cannot satisfy it.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
GENERATOR_HEADER = DUNGEON / "CataclysmFloorGenerator.h"
GENERATOR = DUNGEON / "CataclysmFloorGenerator.cpp"
BRIEF_HEADER = DUNGEON / "CataclysmFloorBrief.h"
BRIEF = DUNGEON / "CataclysmFloorBrief.cpp"
POPULATION = DUNGEON / "CataclysmFloorPopulation.cpp"
GAME_MODE = DUNGEON / "CataclysmDungeonGameMode.cpp"


def code(path: pathlib.Path) -> str:
    """The file with its comments removed, so only code is read."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def squeezed(text: str) -> str:
    return re.sub(r"\s+", "", text)


def constant(path: pathlib.Path, name: str, kind: str) -> float:
    suffix = "f" if kind == "float" else ""
    match = re.search(rf"static\s+constexpr\s+{kind}\s+{re.escape(name)}\s*=\s*"
                      rf"(-?\d+(?:\.\d+)?){suffix}\s*;", code(path))
    if match is None:
        pytest.fail(f"no `static constexpr {kind} {name} = <number>;` in {path.name}")
    return float(match.group(1))


def body(path: pathlib.Path, signature: str) -> str:
    """A function's body, comments removed: from its signature to the first closing brace at the margin it was
    written at."""
    text = code(path)
    start = text.find(signature)
    if start < 0:
        pytest.fail(f"{signature!r} is not in {path.name}")
    line_start = text.rfind("\n", 0, start) + 1
    indent = text[line_start:start]
    end = text.find("\n" + indent + "}", start)
    return text[start:end]


def test_the_ruled_figures():
    # THE OWNER'S CHOICES OF 2026-12-03: "Further only", then the top end at 100% of the walk. It was 0.5 and 0.8,
    # ruled by the coordinating session on 2026-12-02.
    assert constant(GENERATOR_HEADER, "ExitLeastShareOfLongestWalk", "float") == pytest.approx(0.7)
    assert constant(GENERATOR_HEADER, "ExitMostShareOfLongestWalk", "float") == pytest.approx(1.0)
    assert constant(BRIEF_HEADER, "CavernsOneDungeonIn", "int32") == 3
    # RULED BY THE COORDINATING SESSION, 2026-12-02, as its judgement.
    assert constant(GENERATOR_HEADER, "BossRoomLeastSide", "int32") == 10
    assert constant(GENERATOR_HEADER, "BossRoomMostSide", "int32") == 12
    assert constant(GENERATOR_HEADER, "BossRoomDoorwayCells", "int32") == 3


def test_an_arena_keeps_its_far_ends_and_every_other_floor_asks_for_the_new_placement():
    generate = squeezed(body(GENERATOR, "FCataclysmFloorPlan FCataclysmFloorGenerator::Generate("))
    assert ("constboolbEnds=(Request.Layout==ECataclysmFloorLayout::Arena)?GenPlaceEndsFarApart(Plan)"
            ":GenPlaceEnds(Plan,Stream,Rooms,Request.bExitAlongTheWalk,Request.bBossRoom);") in generate
    assert "if(bEnds&&Plan.IsBuilt()" in generate, "a floor whose ends could not be placed is not re-rolled"


def test_the_game_asks_for_the_new_placement_except_where_sections_need_the_far_end():
    mode = squeezed(code(GAME_MODE))
    assert "Request.bExitAlongTheWalk=!FloorWantsSections();" in mode
    assert "Request.bBossRoom=FloorBrief.bBossAtTheExit;" in mode
    # AND THE FLOOR IS BUILT FROM THAT ONE REQUEST, which the tests that ask the generator for the same floor use too.
    build = squeezed(body(GAME_MODE, "ACataclysmDungeonFloor* ACataclysmDungeonGameMode::BuildFloor()"))
    assert "constFCataclysmFloorRequestRequest=FloorRequestFor(SeedNow);" in build
    assert "FCataclysmFloorRequestRequest;" not in build, "BuildFloor makes a request of its own beside the builder's"


def test_nothing_carved_later_reaches_into_the_boss_room():
    generator = squeezed(code(GENERATOR))
    assert "if(Avoid.Contains(Cell)||Plan.IsInBossRoomOrItsWall(Cell))" in generator, (
        "a gated shortcut may carve the boss room's wall, which is a second way in")
    assert "||Index==ExitIndex||Plan.IsInBossRoomOrItsWall(Plan.CellAt(Index));" in generator, (
        "a section line may close the boss room's doorway")


def test_the_boss_stands_in_its_room_and_nothing_else_is_placed_there():
    populate = squeezed(body(POPULATION, "FCataclysmFloorPopulation FCataclysmFloorPopulator::Populate("))
    assert "(Plan.HasBossRoom()&&Plan.IsFloor(Plan.BossSpot))?Plan.BossSpot:Plan.Exit" in populate
    assert "if(Plan.IsInBossRoomOrItsWall(Plan.CellAt(Index))){Occupied.Add(Index);}" in populate, (
        "the room's cells are not held, so groups may be placed in it")
    assert "if(Plan.IsInBossRoomOrItsWall(Plan.CellAt(SiteIndex))){continue;}" in populate, (
        "a group may still be centred in the room")


def test_a_cavern_is_drawn_only_where_the_layout_is_not_kept_and_halls_is_not_needed():
    layout = squeezed(body(BRIEF, "ECataclysmFloorLayout FCataclysmDungeonFloorRules::LayoutFor("))
    assert ("if(!Dungeon.bLayoutChosenByHand&&!Dungeon.bNeedsHalls&&Dungeon.Layout==ECataclysmFloorLayout::Halls"
            "&&FCataclysmFloorGenerator::SeedForFloor(Dungeon.DungeonSeed,FCataclysmFloorBrief::CavernsSalt)"
            "%FCataclysmFloorBrief::CavernsOneDungeonIn==0)") in layout
    assert layout.index("ECataclysmDungeonSubType::Horde") < layout.index("CavernsOneDungeonIn"), (
        "a Horde dungeon could be made a cavern before it is made an arena")


def test_every_row_that_needs_halls_keeps_its_dungeon_halls():
    """THE ROWS ARE READ FROM THE TWO FUNCTIONS THAT REFUSE A FLOOR THAT IS NOT HALLS, not written out here, so a row
    added to either later must be added to `ModifiersNeedHalls` or this fails."""
    mode = code(GAME_MODE)
    needs = set(re.findall(r"Effects::(\w+Key)", body(GAME_MODE, "bool ACataclysmDungeonGameMode::ModifiersNeedHalls(")))
    gates = body(GAME_MODE, "void ACataclysmDungeonGameMode::PlanTheGatedShortcuts(")
    sections = body(GAME_MODE, "bool ACataclysmDungeonGameMode::FloorGetsSections(")
    gate_keys = set(re.findall(r"Effects::(\w+Key)", gates[:gates.find("ECataclysmFloorLayout::Halls")]))
    section_keys = set(re.findall(r"Effects::(\w+Key)", sections)) - {"ShadowyEnemiesKey"}
    assert gate_keys and section_keys, "the two functions no longer name their rows the way this reads them"
    assert gate_keys | section_keys <= needs, sorted((gate_keys | section_keys) - needs)
    assert "Dungeon.bNeedsHalls=ModifiersNeedHalls(Dungeon.Modifiers);" in squeezed(mode)
