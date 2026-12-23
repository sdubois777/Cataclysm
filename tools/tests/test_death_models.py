"""Death's bones, linen, iron and faces: what they promise to the game's material, without Blender."""

from __future__ import annotations

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import death_shapes as shapes  # noqa: E402

CLOSED = [name for name in shapes.MODELS if name not in ("linen", "burial_cloth", "face", "face_small")]


def volume(one):
    p = one.open
    return sum(np.dot(p[f[0]], np.cross(p[f[k]], p[f[k + 1]])) / 6 for f in one.faces for k in range(1, len(f) - 1))


@pytest.mark.parametrize("name", shapes.MODELS)
def test_every_model_keeps_its_limit_and_has_its_place_in_the_picture(name):
    make, most = shapes.MODELS[name]
    one = make()
    assert 0 < one.triangles() <= most
    assert np.isfinite(one.open).all()
    assert len(one.places) == len(one.faces)
    for face, places in zip(one.faces, one.places, strict=True):
        assert len(face) == len(places) == len(set(face))
        u, v = np.array(places).T
        assert any(x - 1e-9 <= u.min() and u.max() <= x + w + 1e-9 and y - 1e-9 <= v.min() and v.max() <= y + h + 1e-9 for x, y, w, h in shapes.BOXES.values())


@pytest.mark.parametrize("name", CLOSED)
def test_what_is_seen_from_one_side_faces_outward(name):
    assert volume(shapes.MODELS[name][0]()) > 0


@pytest.mark.parametrize("name", shapes.MODELS)
def test_a_script_makes_the_same_model_again(name):
    first, second = shapes.MODELS[name][0](), shapes.MODELS[name][0]()
    assert np.array_equal(first.open, second.open) and first.faces == second.faces and np.array_equal(first.phase, second.phase)


@pytest.mark.parametrize("name", shapes.MODELS)
def test_what_a_corner_knows_can_be_read_back(name):
    one = shapes.MODELS[name][0]()
    colours, (places,) = shapes.corner_colours(one), shapes.further_places(one)
    assert colours.min() >= 0 and colours.max() <= 1
    assert np.array_equal(places[:, 0], one.along)
    # THE SHARE STAYS BELOW 0.95, so that rounding down always gives the piece's number.
    assert (one.phase % 1).max() < 0.951


def test_no_two_parts_share_a_place_in_the_picture():
    boxes = list(shapes.BOXES.values())
    for k, (x, y, w, h) in enumerate(boxes):
        assert x >= 0 and y >= 0 and x + w <= 1 and y + h <= 1
        for a, b, c, d in boxes[k + 1 :]:
            assert x + w <= a or a + c <= x or y + h <= b or b + d <= y


@pytest.mark.parametrize("name", ["linen", "bones"])
def test_three_pieces_lie_in_one_model_and_can_be_told_apart(name):
    one = shapes.MODELS[name][0]()
    numbers = np.floor(one.phase)
    assert sorted(set(numbers)) == [0, 1, 2]
    assert all(len({numbers[k] for k in face}) == 1 for face in one.faces)
    for number in range(3):
        along = one.along[numbers == number]
        assert along.min() < 0.02 and along.max() > 0.98


def test_the_burial_cloth_is_fine_enough_to_fold():
    one = shapes.burial_cloth()
    assert len(one.faces) >= 24 * 24
    assert np.allclose(np.ptp(one.open, 0), (200, 200, 0))
    # Seen from above, where its front is.
    a, b, c = (one.open[[face[k] for face in one.faces]] for k in range(3))
    assert (np.cross(b - a, c - a)[:, 2] > 0).all()


@pytest.mark.parametrize("cover", [shapes.cloth_cover, shapes.linen_cover])
def test_the_cloth_is_torn_and_most_of_it_is_there(cover):
    u, v = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, 160), np.linspace(0, 1, 160)))
    assert 0.55 < (cover(u, v) > 0).mean() < 0.95


def test_the_jaw_opens_the_mouth_and_leaves_the_rest_of_the_face():
    one = shapes.face(1)
    opened = shapes.jaw_down(one.open, one.glow)
    moved = np.linalg.norm(opened - one.open, axis=1)
    assert one.glow.min() == 0 and one.glow.max() == 1
    assert moved[(np.floor(one.phase) == 0) & (one.open[:, 2] > 0)].max() < 0.01
    assert moved[np.floor(one.phase) > 0].max() < 1e-9
    # The front of the chin: at its sides the jaw's edge lies behind the hinge and rises.
    front = (np.floor(one.phase) == 0) & (np.abs(one.open[:, 1]) < 1) & (one.open[:, 0] > 5)
    chin = np.argmin(np.where(front, one.open[:, 2], np.inf))
    assert opened[chin, 2] < one.open[chin, 2] - 1 and opened[chin, 0] < one.open[chin, 0] - 5
    # THE LIPS: shut they lie on each other, opened there is a hand's width between them.
    middle = (np.abs(one.open[:, 1]) < 1) & (np.abs(one.open[:, 2] - shapes.LIPS) < 0.05) & (one.open[:, 0] > 9)
    assert np.ptp(opened[middle, 2]) > 5


def test_the_small_face_keeps_its_mouth_shut():
    one = shapes.face(2, True)
    assert one.glow.max() == 0
    assert np.ptp(one.open, 0).max() < 0.5 * np.ptp(shapes.face(1).open, 0).max()


@pytest.mark.parametrize("name", ["chain", "rope"])
def test_a_metre_can_be_set_behind_a_metre(name):
    one = shapes.MODELS[name][0]()
    assert 95 < np.ptp(one.open[:, 0]) < 106
