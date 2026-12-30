"""The dungeons' stairs and their grate: the models fit the blocks the game walks on, and the scripts and the game name the same files.

How they look was judged in pictures (`docs/DECISIONS.md`, 2026-12-24). None of these tests can see it.
"""

from __future__ import annotations

import pathlib
import re
import sys

import numpy as np
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "models"))
import dungeon_stairs  # noqa: E402
import stairs_grate  # noqa: E402

DUNGEON = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon"
HEADER = (DUNGEON / "CataclysmDungeonStairs.h").read_text(encoding="utf-8")


def number(name: str) -> float:
    return float(re.search(rf"constexpr \w+ {name} = ([\d.]+)f?;", HEADER).group(1))


@pytest.fixture(scope="module")
def flight():
    return dungeon_stairs.stairs()


@pytest.fixture(scope="module")
def grate():
    return stairs_grate.grate()


def test_the_model_is_made_for_the_blocks_the_game_walks_on():
    widest, narrower, rise = number("WidestTierCm"), number("TierNarrowingCm"), number("TierRiseCm")
    assert dungeon_stairs.BLOCKS == tuple(((widest - k * narrower) / 2, (k + 1) * rise) for k in range(int(number("TierCount"))))


def test_the_stairs_cover_the_blocks_and_no_more(flight):
    at = np.array(flight.at)
    assert len(flight.faces) <= dungeon_stairs.MOST
    half, top = dungeon_stairs.BLOCKS[0][0], dungeon_stairs.BLOCKS[-1][1]
    # SOME PIECES OF THE BROKEN CORNER lie up to 12 cm before the lowest step.
    assert np.all(np.abs(at[:, :2]) <= half + 12) and np.all(np.ptp(at[:, :2], axis=0) >= 2 * half - 2)
    # NOTHING BUT THE OUTER STONES' FEET is lower than the floor, which would be seen through it.
    assert top - 2 <= at[:, 2].max() <= top + 1 and at[:, 2].min() >= -3.01


def test_the_way_down_ends_in_the_dark(flight):
    at, light = np.array(flight.at), np.array(flight.colour)[:, 1]
    down = (np.abs(at[:, 0]) < 45) & (at[:, 2] < 6) & (at[:, 1] > 20) & (at[:, 1] < dungeon_stairs.BACK - 1)
    assert down.sum() > 20 and light[down].max() <= 0.1
    assert list(dungeon_stairs.LIGHT) == sorted(dungeon_stairs.LIGHT, reverse=True)


def test_the_grate_lies_on_the_rim_and_covers_the_opening(grate):
    low, high = grate.size()
    half, rim = dungeon_stairs.BLOCKS[-1]
    assert grate.triangles() <= stairs_grate.MOST
    assert low[0] <= -dungeon_stairs.WIDE and high[0] >= dungeon_stairs.WIDE and low[1] <= dungeon_stairs.FRONT and high[1] >= dungeon_stairs.BACK
    # ITS BENT ENDS stand on the step before the opening, a little out of the highest block.
    assert max(-low[0], high[0], high[1]) <= half and low[1] >= -half - 12
    assert rim < high[2] <= rim + 14


def test_a_falling_grate_ends_under_the_floor(grate):
    assert number("GrateFallsCm") > grate.size()[1][2]


@pytest.mark.parametrize("name", ["SM_Dungeon_stairs", "SM_Dungeon_stairs_grate", "MI_Dungeon_Stairs", "M_Dungeon_Rust"])
def test_what_the_game_shows_is_there(name):
    code = (DUNGEON / "CataclysmDungeonStairs.cpp").read_text(encoding="utf-8")
    assert name.startswith("M") or f'"/Game/Models/Dungeon/{name}.{name}"' in code
    assert (REPO_ROOT / "game" / "Content" / "Models" / "Dungeon" / f"{name}.uasset").is_file()
