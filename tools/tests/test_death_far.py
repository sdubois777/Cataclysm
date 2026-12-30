"""The nine things of Death's Spear and Crossbow: limits, sizes, pieces, and the lengths its materials count with. The two spines need Blender; `object_models.py` counts them when it
writes them."""

from __future__ import annotations

import pathlib
import re
import sys

import numpy as np
import pytest

TOOLS = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS / "models"))
import death_far_shapes as shapes  # noqa: E402
import death_far_surfaces as surfaces  # noqa: E402

#: Its lowest and highest place, in cm, and its pieces.
MADE = {"nail": ((-26, -6, -6), (26, 6, 6), 1), "nail_bolt": ((-25, -6, -6), (25, 6, 6), 1), "nail_board": ((-6, -52, -13), (6, 52, 13), 1), "nail_board_2": ((-6, -52, -13), (6, 52, 13), 1),
        "candle_1": ((-9, -9, -0.1), (9, 9, 41), 2), "candle_2": ((-9, -9, -0.1), (9, 9, 30), 2), "candle_3": ((-9, -9, -0.1), (9, 9, 21), 2)}
SIGNS = (TOOLS / "generate_death_signs.py").read_text(encoding="utf-8")


def pile_of(name):
    (pile, *_), = getattr(shapes, name)().values()
    return pile


@pytest.fixture(scope="module", params=MADE)
def thing(request):
    return request.param, pile_of(request.param)


def test_it_has_no_more_triangles_and_is_no_larger_than_was_asked(thing):
    name, pile = thing
    corners = np.vstack(pile.corners)
    low, high, _ = MADE[name]
    assert 0 < pile.triangles() <= shapes.MOST[name]
    assert np.all(corners.min(0) >= low) and np.all(corners.max(0) <= high)


def test_every_corner_knows_whose_piece_it_belongs_to(thing):
    name, pile = thing
    far, piece = pile.second.T
    assert len(far) == sum(map(len, pile.corners)) and far.min() >= 0 and far.max() <= 1
    assert sorted(set(np.floor(piece).astype(int))) == list(range(MADE[name][2])) and (piece % 1).max() < 0.95


def test_every_flat_lies_inside_its_own_strip_of_the_pictures(thing):
    _, pile = thing
    ends = sorted(surfaces.STRIPS.values())
    assert [a for a, _ in ends[1:]] == [b for _, b in ends[:-1]] and ends[0][0] == 0 and ends[-1][1] == 1
    for spots in pile.places:
        v = np.asarray(spots)[:, 1]
        assert any(a <= v.min() and v.max() <= b for a, b in ends)


@pytest.mark.parametrize("name", [name for name in MADE if name.startswith("candle")])
def test_a_flame_stands_on_its_wick_and_is_as_high_as_its_material_counts(name):
    pile = pile_of(name)
    corners, (far, piece) = np.vstack(pile.corners), pile.second.T
    burns = piece >= 1
    foot = corners[burns, 2] - shapes.FLAME * far[burns]
    assert np.ptp(foot) < 0.01 and np.ptp(corners[burns, 2]) == pytest.approx(shapes.FLAME)
    assert f"{shapes.FLAME} * h" in SIGNS
    assert abs(foot[0] - corners[~burns, 2].max()) < 2


def test_no_two_candles_are_of_one_height():
    high = sorted(np.vstack(pile_of(f"candle_{k}").corners)[:, 2].max() for k in (1, 2, 3))
    assert high[1] - high[0] > 6 and high[2] - high[1] > 6


def test_a_nail_and_a_bolt_point_ahead():
    for name in ("nail", "nail_bolt"):
        corners = np.vstack(pile_of(name).corners)
        assert np.linalg.norm(corners[corners[:, 0] > corners[:, 0].max() - 0.01][:, 1:], axis=1).max() < 1.5


def test_the_materials_count_with_the_spines_own_lengths():
    assert f"P.x - {shapes.PUSHED:.0f} * u" in SIGNS
    assert re.search(rf"Spine = {shapes.SPINE:.0f}, Whole = {shapes.WHOLE:.0f}", SIGNS)
