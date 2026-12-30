"""The eight things of Death's Fist and Whip: limits, sizes, pieces and the second row. Bones and the print need Blender; `object_models.py` counts them when it writes them."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import death_grips_shapes as shapes  # noqa: E402
import death_grips_surfaces as surfaces  # noqa: E402

#: Its lowest and highest place, in cm, as `death_fist_whip_models_wanted.md` asks for them, and its pieces.
MADE = {"hemlock_fist": ((-7.8, -7.8, -7.8), (7.8, 7.8, 7.8), 1), "hemlock_out": ((-1.5, -10, -10), (26.5, 10, 10), 5), "vial": ((-3.5, -3.5, -7.1), (3.5, 3.5, 7.2), 2),
        "collar": ((-7.5, -14.5, -3.6), (32, 14.5, 3.6), 2)}


@pytest.fixture(scope="module", params=MADE)
def thing(request):
    (name, (pile, *_)), = getattr(shapes, request.param)().items()
    return name, pile


def test_it_has_no_more_triangles_and_is_no_larger_than_was_asked(thing):
    name, pile = thing
    corners = np.vstack(pile.corners)
    low, high, _ = MADE[name]
    assert 0 < pile.triangles() <= shapes.MOST[name]
    assert np.all(corners.min(0) >= low) and np.all(corners.max(0) <= high)


def test_every_corner_knows_how_far_out_it_is_and_whose_piece_it_belongs_to(thing):
    name, pile = thing
    far, piece = pile.second.T
    assert len(far) == sum(map(len, pile.corners)) and far.min() >= 0 and far.max() <= 1 and np.ptp(far) > 0.8
    assert sorted(set(np.floor(piece).astype(int))) == list(range(MADE[name][2])) and (piece % 1).max() < 0.95


def test_a_fist_fits_through_the_stalks():
    (pile, *_), = shapes.hemlock_fist().values()
    assert np.linalg.norm(np.vstack(pile.corners)[:, 1:], axis=1).min() >= 4.3


def test_a_neck_fits_through_the_collar():
    (pile, *_), = shapes.collar().values()
    corners = np.vstack(pile.corners)
    assert np.linalg.norm(corners[:, :2] - (shapes.INSIDE + shapes.WALL + 1.1, 0), axis=1).min() >= 0.98 * shapes.INSIDE


def test_the_print_is_a_hand_with_five_fingers_apart_two_centimetres_deep():
    y, z = np.meshgrid(np.linspace(-12, 12, 241), np.linspace(-15, 15, 301))
    off = surfaces.off_the_hand(y, z)
    assert 1.6 < surfaces.deep(y, z).max() < 2.4
    # ONE LINE across the four fingers, one across the thumb and the palm.
    for height, parts in ((5.7, 4), (-2.8, 2)):
        inside = off[np.abs(z[:, 0] - height).argmin()] < 0
        assert np.count_nonzero(np.diff(inside.astype(int)) == 1) == parts
    # SKIN ALL ROUND IT.
    assert off[:, [0, -1]].min() > 0.5 and off[[0, -1]].min() > 1.5


def test_the_lash_is_as_long_as_was_asked_and_grows_thinner():
    thick, at = shapes.beads()
    assert len(at) == shapes.BEADS + 1 and at[-1] == pytest.approx(400) and np.all(np.diff(thick) < 0) and thick[-1] < 0.4 * thick[0]


def test_the_hand_lies_round_a_body_forty_centimetres_thick_and_its_thumb_on_the_other_side():
    plan, _, reach = shapes.hand_plan(3.2)
    assert reach > 40
    for name, (start, end, _) in plan.items():
        places = shapes.wound([start, (start + end) / 2, end])
        # NO BONE'S LINE runs through the body that stands 30 cm before the wrist.
        assert np.hypot(places[:, 0] - shapes.HELD, places[:, 1]).min() > shapes.BODY, name
    tips = {name.split(".")[1]: shapes.wound(end) for name, (_, end, _) in plan.items() if name.startswith("distal")}
    assert tips["thumb"][1] > 5 and max(tips[one][1] for one in ("index", "middle", "ring", "little")) < 0
    # ONE ABOVE ANOTHER, the first finger on top.
    assert np.all(np.diff([tips[one][2] for one in ("index", "middle", "ring", "little")]) < -4)
    assert np.allclose(shapes.unwound(shapes.wound([(s, 3.0, 1.0) for s in (0.0, 20.0, 55.0)])), (0, 20, 55), atol=0.5)
