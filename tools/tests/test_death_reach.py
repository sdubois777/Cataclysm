"""The four things of Death's Staff and Sword: limits, outward faces, fixed ends, and hands with real bones. The arms' skin needs Blender and is not made here."""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import burial_cloth  # noqa: E402
import dead_arms  # noqa: E402
import death_reach_shapes as shapes  # noqa: E402

FLAT = {"wraith": shapes.cloth, "icicles": shapes.icicles}


@pytest.fixture(scope="module", params=FLAT)
def thing(request):
    return request.param, FLAT[request.param]()[request.param][0]


def test_it_stays_within_its_triangles(thing):
    name, pile = thing
    assert 0 < pile.triangles() <= shapes.MOST[name]


def test_every_corner_has_its_light_and_every_face_looks_the_same_way_as_its_light(thing):
    _, pile = thing
    corners, looks = np.vstack(pile.corners), np.vstack(pile.looks)
    assert corners.shape == looks.shape
    wrong = 0
    for face in pile.faces:
        q = corners[list(face)]
        way = np.cross(q[1] - q[0], q[2] - q[0])
        wrong += np.linalg.norm(way) > 1e-6 and way @ looks[list(face)].mean(0) < 0
    # A RAG bent hard may have a face or two at right angles to the light of its fold.
    assert wrong <= 0.02 * len(pile.faces)


def test_red_and_the_second_places_say_how_far_from_the_fixed_end(thing):
    name, pile = thing
    corners = np.vstack(pile.corners)
    far, phase = pile.second.T
    assert far.min() == 0 and 0.9 < far.max() <= 1
    # AT THE VERY TOP nothing moves; the shortest icicle is only 5 cm long.
    assert far[corners[:, 2] > corners[:, 2].max() - 0.01].max() == 0
    assert (phase % 1).max() < 0.95
    for face, colour in zip(pile.faces, pile.colours, strict=True):
        assert np.allclose(colour[:, 0], far[list(face)], atol=1e-6)
    assert name in shapes.STATES


def test_things_keep_to_their_own_part_of_the_pictures(thing):
    name, pile = thing
    places = np.vstack(pile.places)
    boxes = [shapes.ON[k] for k in (("ice",) if name == "icicles" else ("cloth", "sleeves"))]
    inside = np.any([(places >= np.array(b[:2]) - 1e-6).all(1) & (places <= np.array(b[2:]) + 0.005).all(1) for b in boxes], 0)
    assert inside.all()


def test_twelve_icicles_of_which_the_first_six_reach_along_the_whole_blade():
    pile = shapes.icicles()["icicles"][0]
    assert list(pile.pieces) == list(range(12))
    long, middle = np.array([-c[:, 2].min() for c in pile.corners]), np.array([c[:6, 0].mean() for c in pile.corners])
    assert 5 <= long.min() < 6 and 13.5 < long.max() <= 14.1
    assert np.abs(np.diff(long[np.argsort(middle)])).min() > 1, "no two alike beside each other"
    assert middle.min() > 0 and max(c[:, 0].max() for c in pile.corners) < 100
    assert np.diff(middle[:6]).max() < 20 and middle[0] < 12 and middle[5] > 90
    # EACH LATER ONE stands in a gap, well away from the first six.
    assert min(np.abs(m - middle[:6]).min() for m in middle[6:]) > 6
    assert max(c[:, 2].max() for c in pile.corners) == 0


def test_the_wraith_has_the_size_and_the_pieces_asked_for():
    pile = shapes.cloth()["wraith"][0]
    corners, far, piece = np.vstack(pile.corners), pile.second[:, 0], pile.second[:, 1].astype(int)
    assert corners[:, 2].min() == pytest.approx(0, abs=0.5) and corners[:, 2].max() == pytest.approx(170, abs=0.5)
    low = corners[corners[:, 2] < 25]
    assert 85 < np.ptp(low[:, 1]) < 112
    assert set(piece) == set(range(len(shapes.STRIPS_AT) + 1))
    assert far[(piece == 0) & (corners[:, 2] > 146)].max() < 0.1 and far[corners[:, 2] < 3].min() > 0.95
    for k in range(1, len(shapes.STRIPS_AT) + 1):
        mine = piece == k
        assert far[mine].max() == pytest.approx(1)
        # A STRIP moves at its root as the garment does there.
        assert far[mine].min() == pytest.approx((145 - corners[mine, 2].max()) / 145, abs=0.03)


def test_the_wraiths_cloth_is_torn_into_three_flaps_that_stand_apart_at_the_hem():
    ring = np.column_stack((np.cos(burial_cloth.angles()) * 17, np.sin(burial_cloth.angles()) * 30, np.full(burial_cloth.AROUND, 136.0)))
    cloth = burial_cloth.hung(tuple(map(tuple, ring)))
    beside = np.linalg.norm(cloth - np.roll(cloth, -1, 1), axis=2)
    for column, begins in burial_cloth.TEARS:
        above = int(begins * (burial_cloth.ROWS - 1)) - 1
        assert beside[-1, column] > 9, "it gapes"
        assert beside[above, column] < 6, "above the tear it is whole"
        assert {column, column + 1} <= set(shapes.COLUMNS.tolist())
    whole = [k for k in range(burial_cloth.AROUND) if k not in [c for c, _ in burial_cloth.TEARS]]
    assert beside[:, whole].max() < 9, "nowhere else does it come apart"


def test_the_ice_is_pale_and_lets_light_through_only_near_its_points():
    colour, _, _, _, clear = shapes.painted("ice")
    stored = shapes.stored(colour).mean(-1)
    assert 0.42 < stored.mean() < 0.58, "in the sun it is then 55 to 65 % bright"
    # THE FIRST ROW lies at the point.
    assert clear[0].mean() < 0.65 and clear[len(clear) // 2 :].min() == 1


@pytest.mark.parametrize("pose", dead_arms.POSES)
def test_a_hand_has_real_bones_at_real_lengths(pose):
    side, joints, over = dead_arms.POSES[pose]()
    parts = dead_arms.bones(side, joints, over)
    assert len(parts) == 3 + 1 + 3 + 4 * 4
    assert np.linalg.norm(joints["wrist"] - joints["elbow"]) == pytest.approx(26)
    for finger, long in dead_arms.LONG.items():
        each = np.linalg.norm(np.diff(joints[finger], axis=0), axis=1)
        assert np.allclose(each, long, rtol=0.12), (finger, each)
    # SOME of the upper arm shows: the elbow lies well above the arm's lower end.
    assert joints["elbow"][2] > dead_arms.END[pose] + 12


def test_the_open_arm_stands_as_high_as_asked_and_goes_through_nought():
    side, joints, over = dead_arms.spread()
    top = max(corners[:, 2].max() for corners, _ in dead_arms.bones(side, joints, over).values()) * dead_arms.LARGER
    assert 72 < top < 76 and dead_arms.END["spread"] * dead_arms.LARGER == pytest.approx(-25)
    upper = joints["elbow"] - joints["shoulder"]
    at_floor = joints["elbow"] - upper * joints["elbow"][2] / upper[2]
    assert np.linalg.norm(at_floor[:2]) < 0.5
    # ITS PALM looks to the front.
    assert np.cross(over, joints["middle"][0] - joints["wrist"])[0] < 0


def test_the_closed_arm_ends_where_asked():
    _, joints, _ = dead_arms.closed()
    line = joints["shoulder"] - joints["elbow"]
    end = (joints["elbow"] + line * (dead_arms.END["closed"] - joints["elbow"][2]) / line[2]) * dead_arms.LARGER
    assert end == pytest.approx((-35, 0, -45), abs=1)


def test_the_closed_hand_leaves_room_for_a_leg_and_reaches_round_it():
    side, joints, over = dead_arms.closed()
    parts = dead_arms.bones(side, joints, over)
    turned = []
    for name, (corners, _) in parts.items():
        if name.startswith(("proximal", "middle", "distal")):
            assert np.linalg.norm(corners[:, :2], axis=1).min() > dead_arms.HELD - 0.3, name
            turned.append(np.degrees(np.arctan2(corners[:, 1], corners[:, 0])) % 360)
    angles = np.sort(np.concatenate(turned))
    gap = np.max(np.diff(np.append(angles, angles[0] + 360)))
    # MORE THAN HALF of the way round is held.
    assert gap < 175, gap
