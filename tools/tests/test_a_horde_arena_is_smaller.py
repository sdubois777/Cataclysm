"""A Horde arena is 30% shorter per side, and its waves keep their size. Issue #3020.

THE OWNER, 2026-12-02, from a play test: "Horde dungeons are better, but now that
the spawn rate is slower, we should shrink the arena by like... 25-50%." The
coordinating session set 30% shorter per side, one constant, and ruled the same
day that a wave keeps its creature count, so an arena floor's density rises by
one over the share squared.

WHY IT IS A PYTHON TEST. Continuous integration does not build the C++. The
automation tests `Cataclysm.Dungeon.AnArenaIsShorterOnEachSideAndNothingElseIs`
and `Cataclysm.DungeonEnemies.AWaveOnAnArenaIsCrowdedAndNothingElseIs`
check the behaviour when the game is built; this reads the source on every pull
request and holds the things that would break silently: the share is the
ruled figure inside the owner's range, the shortening happens after every draw
of the random stream (so every other floor stays the same floor for its seed),
the wave's multiplier is the share's own square, only a wave on an arena is
crowded, and an arena's entrance keep-out is the ordinary one times the share.

THE COORDINATING SESSION RULED THE LAST TWO ON 2026-12-02 (option C), after the
first window found an arena populated as separate encounters could not hold
twice the density: in play an arena is only ever a Horde floor, whose wave walks
in, so only a wave is crowded; and a six-cell keep-out keeps a walk-in wave
centred on the smallest arenas.

WHAT IT CANNOT CHECK. Anything about a built floor. It reads code, with comments
removed, so a sentence in a comment cannot satisfy it.
"""

from __future__ import annotations

import math
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
GENERATOR_HEADER = DUNGEON / "CataclysmFloorGenerator.h"
GENERATOR_SOURCE = DUNGEON / "CataclysmFloorGenerator.cpp"
POPULATION_SOURCE = DUNGEON / "CataclysmFloorPopulation.cpp"
BRIEF_HEADER = DUNGEON / "CataclysmFloorBrief.h"
POPULATION_HEADER = DUNGEON / "CataclysmFloorPopulation.h"


def code(path: pathlib.Path) -> str:
    """The file with its comments removed, so only code is read."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def constant(path: pathlib.Path, name: str, kind: str) -> float:
    suffix = "f" if kind == "float" else ""
    match = re.search(rf"static\s+constexpr\s+{kind}\s+{re.escape(name)}\s*=\s*"
                      rf"(-?\d+(?:\.\d+)?){suffix}\s*;", code(path))
    if match is None:
        pytest.fail(f"no `static constexpr {kind} {name} = <number>;` in {path.name}")
    return float(match.group(1))


def function_body(path: pathlib.Path, signature: str) -> str:
    """The body of a function defined at the left margin, comments removed."""
    text = code(path)
    start = text.find(signature)
    if start < 0:
        pytest.fail(f"{signature!r} is not in {path.name}")
    end = text.find("\n}", start)
    return text[start:end]


def test_the_share_is_the_ruled_thirty_percent_inside_the_owners_range():
    share = constant(GENERATOR_HEADER, "ArenaSideShare", "float")
    assert share == pytest.approx(0.70), (
        f"ArenaSideShare is {share}; the coordinating session set 30% shorter per side on 2026-12-02 (#3020)")
    assert 0.50 <= share <= 0.75, "the owner asked for an arena 25% to 50% shorter"


def test_the_arena_is_shortened_after_every_draw_of_the_stream():
    """Every other floor stays the same floor for its seed only if no draw comes
    after the shortening. The control: the body draws at all, and names the
    share at all, so a renamed stream or share fails rather than passing."""
    body = function_body(GENERATOR_SOURCE, "FCataclysmFloorShape FCataclysmFloorGenerator::RollShape(")
    draws = [m.start() for m in re.finditer(r"\bStream\.\w+\(", body)]
    uses = [m.start() for m in re.finditer(r"\bArenaSideShare\b", body)]
    assert draws, "RollShape draws nothing from its stream; this test no longer reads the right function"
    assert uses, "RollShape does not apply ArenaSideShare"
    assert min(uses) > max(draws), (
        "RollShape applies ArenaSideShare before its last draw, so the stream is drawn differently and every "
        "floor after that draw changes for its seed")
    between = body[max(draws):min(uses)]
    assert re.search(r"if\s*\(\s*Request\.Layout\s*==\s*ECataclysmFloorLayout::Arena\s*\)", between), (
        "the shortening is not limited to the arena layout")


def test_the_wave_multiplier_is_one_over_the_share_squared():
    header = re.sub(r"\s+", "", code(GENERATOR_HEADER))
    assert ("ArenaWaveDensityMultiplier=1.0f/(ArenaSideShare*ArenaSideShare);" in header), (
        "ArenaWaveDensityMultiplier is no longer one over the share squared, so a wave no longer keeps its size")


def test_only_a_wave_on_an_arena_is_crowded():
    body = function_body(POPULATION_SOURCE, "FCataclysmFloorPopulation FCataclysmFloorPopulator::Populate(")
    match = re.search(r"const\s+float\s+Crowding\s*=\s*\((.*?)\)\s*\?\s*"
                      r"FCataclysmFloorGenerator::ArenaWaveDensityMultiplier\s*:\s*1\.0f\s*;", body, re.DOTALL)
    assert match is not None, "Populate no longer sets its crowding from ArenaWaveDensityMultiplier"
    condition = match.group(1)
    assert re.fullmatch(r"\s*Plan\.Layout\s*==\s*ECataclysmFloorLayout::Arena\s*&&\s*Brief\.bOneWave\s*",
                        condition), condition
    assert re.search(r"Density\s*=\s*EnemiesPerWalkableCell\s*\*[^;]*\*\s*Crowding\s*[*;]", body), (
        "the crowding is computed and not applied to the density")


def test_the_largest_arena_is_still_inside_the_horde_sight_reach():
    """The Horde rule: the creature that notices from closest reaches the far
    corner of the largest arena. A smaller arena must stay inside it."""
    share = constant(GENERATOR_HEADER, "ArenaSideShare", "float")
    most = constant(GENERATOR_HEADER, "MostFloorSide", "int32")
    cell = constant(GENERATOR_HEADER, "CellSizeCm", "float")
    reach = (constant(BRIEF_HEADER, "SmallestCreatureNoticeRadiusCm", "float")
             * constant(BRIEF_HEADER, "HordeSightRadiusMultiplier", "float"))
    diagonal = round(most * share) * cell * math.sqrt(2.0)
    assert diagonal <= reach, f"the largest arena is {diagonal:.0f} cm corner to corner; the reach is {reach:.0f}"


def test_an_arenas_entrance_keep_out_is_the_ordinary_one_times_the_share():
    """Six cells on an arena (8 x 0.7, rounded), eight everywhere else, and the placement reads it for both the
    candidate cells and every pack member. The CONTROL: the ordinary constant is still eight."""
    assert constant(POPULATION_HEADER, "LeastCellsFromEntrance", "int32") == 8
    keep_out = function_body(POPULATION_SOURCE, "int32 FCataclysmFloorPopulator::LeastCellsFromEntranceOn(")
    assert re.search(r"Layout\s*==\s*ECataclysmFloorLayout::Arena\s*\?\s*FMath::RoundToInt\(\s*static_cast<float>\("
                     r"LeastCellsFromEntrance\)\s*\*\s*FCataclysmFloorGenerator::ArenaSideShare\s*\)\s*:\s*"
                     r"LeastCellsFromEntrance\s*;", keep_out), keep_out
    share = constant(GENERATOR_HEADER, "ArenaSideShare", "float")
    assert round(8 * share) == 6
    populate = re.sub(r"\s+", "", function_body(POPULATION_SOURCE,
                                                "FCataclysmFloorPopulation FCataclysmFloorPopulator::Populate("))
    assert "constint32KeepOut=LeastCellsFromEntranceOn(Plan.Layout);" in populate
    assert "FromEntrance[Index]>=KeepOut)" in populate, "the candidate cells do not read the layout's keep-out"
    assert "MostCellsFromPackSite,KeepOut);" in populate, "a pack's members do not read the layout's keep-out"
    assert "LeastCellsFromEntrance)" not in populate, "Populate still reads the ordinary keep-out somewhere"
