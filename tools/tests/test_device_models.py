"""The iron jaw and the lantern staff: what they promise about their parts and how these turn, without Blender."""

from __future__ import annotations

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import device_shapes as shapes  # noqa: E402

MIRROR = np.diag((1.0, -1.0, 1.0))


def volume(one):
    p = one.open
    return sum(np.dot(p[f[0]], np.cross(p[f[k]], p[f[k + 1]])) / 6 for f in one.faces for k in range(1, len(f) - 1))


def turned(points, degrees):
    """About X, then Y, then Z of the part itself, as `device_models.put` does it."""
    whole = np.eye(3)
    for k, angle in enumerate(np.radians(degrees)):
        c, s = np.cos(angle), np.sin(angle)
        whole = whole @ (((1, 0, 0), (0, c, -s), (0, s, c)), ((c, 0, s), (0, 1, 0), (-s, 0, c)), ((c, -s, 0), (s, c, 0), (0, 0, 1)))[k]
    return points @ whole.T


def unreals(pitch, yaw, roll):
    """Unreal's own turn as it stands in the engine's RotationTranslationMatrix.h: each row is where one axis goes."""
    (sp, sy, sr), (cp, cy, cr) = np.sin(np.radians((pitch, yaw, roll))), np.cos(np.radians((pitch, yaw, roll)))
    return np.array(((cp * cy, cp * sy, sp), (sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp), (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp)))


@pytest.mark.parametrize("name", shapes.PARTS)
def test_every_part_keeps_its_limit_faces_outward_and_has_its_place_in_the_picture(name):
    one = shapes.PARTS[name][0]()
    assert one.triangles() <= 4000
    assert volume(one) > 0
    assert len(one.places) == len(one.faces)
    for face, places in zip(one.faces, one.places, strict=True):
        assert len(face) == len(places) == len(set(face))
        u, v = np.array(places).T
        assert any(x - 1e-9 <= u.min() and u.max() <= x + w + 1e-9 and y - 1e-9 <= v.min() and v.max() <= y + h + 1e-9 for x, y, w, h in shapes.BOXES.values())


@pytest.mark.parametrize("name", shapes.PARTS)
@pytest.mark.parametrize("state", [2, 3])
def test_unreal_turns_a_part_as_the_pictures_show_it(name, state):
    row, points = shapes.PARTS[name], np.random.default_rng(3).normal(size=(5, 3))
    assert np.allclose((points @ MIRROR) @ unreals(*shapes.for_unreal(row[1], row[state])[1]), turned(points, row[state]) @ MIRROR)


def test_the_jaws_lie_open_with_their_teeth_up_and_meet_above_the_plate():
    for name, side in (("IronJaw_jaw_left", 1), ("IronJaw_jaw_right", -1)):
        make, at, waits, works = shapes.PARTS[name]
        points = make().open
        still, shut = turned(points, waits) + at, turned(points, works) + at
        assert still[:, 2].min() > 0 and still[:, 2].max() < 18
        assert (side * still[:, 1]).max() > 22
        assert shut[:, 2].max() > 25 and (side * shut[:, 1]).max() < 6
        # THE TEETH reach through to the other jaw's side.
        assert (side * shut[:, 1]).min() < -3


def test_the_jaws_hang_on_the_line_they_turn_about():
    for side in (1, -1):
        # The bar is the first piece of a jaw: 15 rings of 6 corners, and then the middle of each of its two ends.
        ends = shapes.jaw(side).open[90:92]
        assert np.abs(ends[:, 0]).min() > 26 and np.abs(ends[:, 1:]).max() < 1.5


def test_the_cage_hangs_below_its_hook_clear_of_the_pole_and_swings_forward():
    make, at, waits, works = shapes.PARTS["LanternStaff_cage"]
    points = make().open
    still, swung = turned(points, waits) + at, turned(points, works) + at
    assert still[:, 2].max() < at[2] + 3 and still[:, 2].min() > 60
    pole = shapes.staff().open
    beside = pole[(pole[:, 2] > still[:, 2].min()) & (pole[:, 2] < still[:, 2].max() - 6)]
    assert beside[beside[:, 0] < 30, 0].max() < still[:, 0].min()
    assert swung[:, 0].max() > still[:, 0].max() + 20


def test_the_light_burns_in_the_embers():
    x, y, w, h = shapes.BOXES["embers"]
    for name, place in shapes.LIGHTS.items():
        one = shapes.PARTS[name][0]()
        own = {k for face, places in zip(one.faces, one.places, strict=True) if all(x <= u <= x + w and y <= v <= y + h for u, v in places) for k in face}
        points = one.open[sorted(own)]
        assert np.linalg.norm(points.mean(0) - place) < 4.5


@pytest.mark.parametrize("of", ["iron", "wood", "leather", "bone"])
def test_a_fine_piece_faces_the_same_way_as_the_light_one(of):
    corners, faces, _ = {"iron": shapes.fine_iron, "wood": shapes.fine_wood, "leather": shapes.fine_leather, "bone": shapes.fine_splinter}[of](40, 80)
    a, b, c = (corners[faces[:, k]] for k in range(3))
    out = corners[faces].mean(1) * (0, 1, 1)
    assert ((np.cross(b - a, c - a) * out).sum(1) > 0).mean() > 0.9
    assert volume(shapes.straight_skin(of)) > 0
