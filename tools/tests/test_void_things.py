"""The things of the Void's dungeons, as shapes: the stones' sides, and that no part of a thing hangs in the air.

Blender is not needed: what draws and unfolds is replaced by an empty stand-in, and only the distance fields are read.
"""
from __future__ import annotations

import importlib
import pathlib
import sys
import types

import numpy as np
import pytest

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"


@pytest.fixture(scope="module")
def things():
    before = dict(sys.modules)
    sys.path.insert(0, str(MODELS))
    sys.modules["blender_kit"] = types.SimpleNamespace(bpy=None)
    try:
        module = importlib.import_module("void_things")
        module.eyes = module.tentacles = lambda *_, **__: None
        yield module
    finally:
        sys.path.remove(str(MODELS))
        for name in set(sys.modules) - set(before) | {"blender_kit"}:
            sys.modules.pop(name, None)


def loose(solid: np.ndarray, floor: int) -> int:
    """How many filled boxes are not joined, side to side, to one that stands on the floor."""
    reached = np.zeros_like(solid)
    reached[:, :, : floor + 1] = solid[:, :, : floor + 1]
    count = -1
    while reached.sum() != count:
        count = reached.sum()
        for axis in range(3):
            for way in (1, -1):
                moved = np.roll(reached, way, axis)
                edge = [slice(None)] * 3
                edge[axis] = 0 if way == 1 else -1
                moved[tuple(edge)] = False
                reached |= moved & solid
    return int((solid & ~reached).sum())


@pytest.mark.parametrize("name", ["column", "eyestone", "maw", "arch", "cocoon"])
def test_no_part_of_a_thing_hangs_in_the_air(things, name: str) -> None:
    _, field = things.THINGS[name]()
    every = 2
    solid = field.d[::every, ::every, ::every] < 0
    floor = int(np.ceil((4 - field.low[2]) / field.step / every))
    assert solid.sum() > 1000
    assert loose(solid, floor) <= 0.002 * solid.sum()


def test_the_check_sees_a_part_that_hangs_in_the_air() -> None:
    solid = np.zeros((9, 9, 9), bool)
    solid[4, 4, :3] = True
    solid[4, 4, 6:8] = True
    assert loose(solid, 0) == 2


def test_a_stone_lies_inside_its_box_and_has_flat_sides(things) -> None:
    stone = things.Rock((3, 4, 5), (20, 15, 12), 4)
    low, high = stone.box()
    points = np.random.default_rng(0).uniform(low - 10, high + 10, (4000, 3))
    inside = stone(points) < 0
    assert inside.any()
    assert np.all((points[inside] >= low) & (points[inside] <= high))
    assert inside.sum() < (stone.ball(points) < 0).sum()


def test_a_block_is_as_large_as_it_says(things) -> None:
    block = things.Block((0, 0, 0), (10, 6, 4), edge=1.0)
    assert block(np.array([(10.0, 0, 0), (0, 6.0, 0), (0, 0, 4.0)])) == pytest.approx([0, 0, 0], abs=1e-6)
    assert block(np.array([(13.0, 0, 0)])) == pytest.approx([3.0])
