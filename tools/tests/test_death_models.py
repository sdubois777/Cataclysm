"""Death's bones, linen, iron and faces: what they promise to the game's material, without Blender."""

from __future__ import annotations

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import death_coffin_shapes as coffins  # noqa: E402
import death_grave_shapes as graves  # noqa: E402
import death_shapes as shapes  # noqa: E402

MODELS = shapes.MODELS | graves.MODELS | coffins.MODELS
CLOSED = [name for name in MODELS if name not in ("linen", "burial_cloth", "face", "face_small") and not name.startswith("grass")]


def volume(one):
    p = one.open
    return sum(np.dot(p[f[0]], np.cross(p[f[k]], p[f[k + 1]])) / 6 for f in one.faces for k in range(1, len(f) - 1))


@pytest.mark.parametrize("name", MODELS)
def test_every_model_keeps_its_limit_and_has_its_place_in_the_picture(name):
    make, most = MODELS[name]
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
    assert volume(MODELS[name][0]()) > 0


@pytest.mark.parametrize("name", MODELS)
def test_a_script_makes_the_same_model_again(name):
    first, second = MODELS[name][0](), MODELS[name][0]()
    assert np.array_equal(first.open, second.open) and first.faces == second.faces and np.array_equal(first.phase, second.phase)


@pytest.mark.parametrize("name", MODELS)
def test_what_a_corner_knows_can_be_read_back(name):
    one = MODELS[name][0]()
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
    one = MODELS[name][0]()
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
    one = MODELS[name][0]()
    assert 95 < np.ptp(one.open[:, 0]) < 106


def test_no_two_models_share_a_name():
    assert not set(shapes.MODELS) & set(graves.MODELS)


def test_the_bones_of_the_necklace_can_move_outward_without_growing():
    one = graves.necklace()
    numbers = np.floor(one.phase).astype(int)
    assert numbers.max() == 13
    for number in range(1, 14):
        own = numbers == number
        assert np.ptp(one.along[own]) == 0
        turn = one.along[own][0] * 2 * np.pi
        # What its number says is where it hangs.
        assert np.dot(one.open[own].mean(0)[:2], (np.cos(turn), np.sin(turn))) > 0.95 * np.linalg.norm(one.open[own].mean(0)[:2])
    middle = one.open[numbers == 0]
    assert abs(np.hypot(middle[:, 0], middle[:, 1]).mean() - 22.5) < 0.5


@pytest.mark.parametrize("seed", [1, 2, 3])
def test_a_tuft_stands_on_the_floor_and_reaches_to_the_knee(seed):
    one = graves.grass(seed)
    assert one.triangles() == 24
    assert abs(one.open[:, 2].min()) < 1e-9 and 36 < one.open[:, 2].max() < 50
    assert (one.along[one.open[:, 2] < 1e-9] == 0).all()


def test_the_grass_is_mostly_gaps_and_every_picture_has_some():
    u, v = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, 900), np.linspace(0, 1, 90)))
    there = graves.grass_cover(u, v)[0] > 0
    for card in range(3):
        own = (u * 3 >= card) & (u * 3 < card + 1)
        assert 0.05 < there[own].mean() < 0.45
        # NO STALK TOUCHES THE EDGE of its picture, or it would be seen as a straight cut.
        assert not there[own & ((u * 3 - card < 0.012) | (u * 3 - card > 0.988))].any()


@pytest.mark.parametrize("name", ["coffin_whole", "coffin_open", "coffin_end"])
def test_a_coffin_is_fixed_under_the_floor(name):
    one = MODELS[name][0]()
    assert one.open[:, 2].min() < -10
    for number in set(np.floor(one.phase)):
        own = np.floor(one.phase) == number
        if one.open[own, 2].min() > 0:
            # What does not reach the floor lies on something that does: the end board and the two bars.
            assert name != "coffin_open" or number == 4


@pytest.mark.parametrize("name", ["coffin_lid_1", "coffin_lid_2"])
def test_a_broken_lid_lies_on_the_floor(name):
    low = MODELS[name][0]().open[:, 2].min()
    assert 0 < low < 1.5


def test_the_fist_leaves_room_for_the_grip_and_closes_round_it():
    one = graves.arm()
    fingers = np.isin(np.floor(one.phase), (4, 5, 6, 7))
    off = one.open - graves.GRIP
    off = off - np.outer(off @ graves.GRIP_WAY, graves.GRIP_WAY)
    far = np.linalg.norm(off, axis=1)
    assert far.min() > graves.GRIP_THICK
    round_ = np.degrees(np.arctan2(off[fingers & (far < 5.5), 2], off[fingers & (far < 5.5), 0])) % 360
    gaps = np.diff(np.sort(np.r_[round_, round_.min() + 360]))
    assert gaps.max() < 100


def test_the_arm_reaches_from_the_shoulder_to_the_fist():
    one = graves.arm()
    assert -1 < one.open[:, 0].min() < 2 and 110 < one.open[:, 0].max() < 120


def test_the_bell_hangs_from_nought_and_is_twenty_centimetres_high():
    one = graves.bell()
    assert abs(one.open[:, 2].max()) < 1 and 19 < np.ptp(one.open[:, 2]) < 21


def test_the_teeth_are_photographed_from_the_side_they_stand_out_on():
    """They stand out toward +X. From behind, every direction in the normal picture points into the jaw."""
    fine, faces, _ = shapes.fine_teeth(90, 42)
    assert fine[:, 0].max() > 0.3 and fine[:, 0].min() > -0.01
    one = shapes.teeth_skin()
    for corners, them in ((fine, faces), (one.open, one.faces)):
        a, b, c = (corners[[face[k] for face in them]] for k in range(3))
        assert np.cross(b - a, c - a)[:, 0].min() > 0


def test_the_carried_coffin_hangs_between_two_poles_that_stick_out_at_both_ends():
    one = coffins.carried_coffin()
    box = one.open[np.abs(one.open[:, 1]) < 37]
    box = box[box[:, 2] > coffins.BOTTOM + 1]
    assert 218 < np.ptp(box[:, 0]) < 232
    for side in (-1, 1):
        pole = one.open[(np.abs(one.open[:, 1] - side * coffins.APART) < 7) & (np.abs(one.open[:, 2]) < 6)]
        assert pole[:, 0].min() < box[:, 0].min() - 50 and pole[:, 0].max() > box[:, 0].max() + 50
        # NOUGHT is where the hands hold it.
        ends = pole[np.abs(pole[:, 0]) > 125]
        assert abs(ends[:, 2].mean()) < 1.5
    # Nothing of the coffin is in the way of a hand on the pole.
    assert np.abs(box[:, 1]).max() < coffins.APART - coffins.THICK


def test_the_fallen_coffin_lies_on_the_floor_and_so_does_what_came_off():
    one = coffins.fallen_coffin()
    number = np.floor(one.phase)
    assert -3 < one.open[:, 2].min() < 1
    for piece in sorted(set(number))[-5:]:
        assert -3 < one.open[number == piece, 2].min() < 3
