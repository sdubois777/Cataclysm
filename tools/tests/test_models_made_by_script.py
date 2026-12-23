"""The scripts that make the game's own models: what they promise about the shapes, without Blender.

The Voidling is built here on made-up joints, because the real ones come from a bought pack's skeleton and stay outside git.
"""

from __future__ import annotations

import json
import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import pieces  # noqa: E402
import voidling  # noqa: E402
from field import Ball, Cone, Field, bone_weights, keep_most  # noqa: E402

ONE_SIDE = {
    "clavicle": (2, 5, 128), "upperarm": (32, 5, 123), "lowerarm": (45, 6, 98), "hand": (55, -5, 65), "index_01": (55, -14, 53),
    "middle_01": (57, -10, 53), "ring_01": (60, -5, 53), "pinky_01": (60, 0, 53), "thumb_01": (49, -12, 61),
    "thigh": (8, -1, 83), "calf": (14, -1, 47), "foot": (14, 4, 8), "ball": (16, 0, 0),
}
MIDDLE = {"pelvis": (0, -2, 81), "spine_01": (0, -1, 91), "spine_02": (0, -1, 101), "spine_03": (0, 0, 113), "neck_01": (0, 0, 133), "head": (0, -3, 139)}


@pytest.fixture(scope="module")
def joints():
    out = {name: np.array(place, float) for name, place in MIDDLE.items()}
    for name, (x, y, z) in ONE_SIDE.items():
        out[f"{name}_l"], out[f"{name}_r"] = np.array((x, y, z), float), np.array((-x, y, z), float)
    return out


@pytest.fixture(scope="module")
def body(joints):
    return voidling.skin(joints)


def test_a_field_joins_and_cuts_where_it_is_told_to():
    f = Field((-20, -20, -20), (20, 20, 20), 1.0).add(Ball((0, 0, 0), 10), 1).cut(Ball((8, 0, 0), 4), 0.5)
    middle, hole, outside = f.at([(0, 0, 0), (9, 0, 0), (0, 15, 0)])
    assert middle < -3 and hole > 0 and outside > 3
    p, away = f.hit((0, 0, 19), (0, 0, -1))
    assert p[2] == pytest.approx(10, abs=0.3) and away[2] == pytest.approx(1, abs=0.02)


def test_each_points_shares_add_up_to_one_and_the_nearest_shape_has_the_largest():
    names, share = bone_weights([(Cone((0, 0, 0), (0, 0, 10), 1, 1), "low"), (Cone((0, 0, 20), (0, 0, 30), 1, 1), "high")],
                                np.array([(0, 0, 2.0), (0, 0, 15.0), (0, 0, 28.0)]))
    assert share.sum(1) == pytest.approx(1)
    assert names[share[0].argmax()] == "low" and names[share[2].argmax()] == "high" and share[1] == pytest.approx(0.5)


def test_a_point_keeps_at_most_four_bones():
    share = keep_most(np.array([[0.3, 0.25, 0.2, 0.15, 0.1]]), 4)
    assert (share > 0).sum() == 4 and share.sum() == pytest.approx(1)


def test_the_same_seed_gives_the_same_voidling_and_another_seed_another(joints, body):
    first, again, other = (voidling.dress(body, joints, seed) for seed in (4, 4, 5))
    assert [p.kind for p in first] == [p.kind for p in again]
    assert all(np.array_equal(a.place, b.place) and a.size == b.size for a, b in zip(first, again, strict=True))
    assert [tuple(p.place) for p in first] != [tuple(p.place) for p in other]


def test_the_skin_is_the_same_each_time(joints, body):
    assert np.array_equal(voidling.skin(joints).d, body.d)


def test_nothing_hangs_on_a_bone_the_body_has_not(tmp_path):
    rows = [{"name": "hand_l", "pos": [55, 5, 65], "in_body": True}, {"name": "index_02_l", "pos": [54, 14, 47], "in_body": False}]
    (tmp_path / "joints.json").write_text(json.dumps(rows))
    found = voidling.joints_from(tmp_path / "joints.json")
    assert set(found) == {"hand_l", "more/index_02_l"} and tuple(found["hand_l"]) == (55, -5, 65)


@pytest.mark.parametrize("seed", [1, 2, 3])
def test_every_piece_hangs_on_a_bone_of_the_body_or_takes_the_skins(joints, body, seed):
    for piece in voidling.dress(body, joints, seed):
        assert piece.bone is None or piece.bone in joints
        assert all(bone in joints for _, bone in piece.hung), piece.kind


def test_the_mouth_has_a_wall_all_round_and_opens_only_where_it_looks(body):
    """From the middle of the hollow every way that does not lead out of the mouth goes through at least 1.5 cm of flesh."""
    out, back, side = voidling.mouth_axes()
    start = voidling.MOUTH_MIDDLE - out * 8
    thin = []
    for turn in np.linspace(0, 2 * np.pi, 48, endpoint=False):
        for down in np.radians((8, 25, 45, 65, 85)):
            way = np.cos(down) * (np.cos(turn) * side + np.sin(turn) * back) - np.sin(down) * out
            line = start + np.arange(0, 45, 0.25)[:, None] * way
            flesh = 0.25 * (body.at(line) < 0).sum()
            if flesh < 1.5:
                thin.append((round(float(np.degrees(turn))), round(float(np.degrees(down))), float(flesh)))
    assert not thin


@pytest.mark.parametrize("seed", range(1, 9))
def test_every_voidling_of_a_pack_has_eyes_on_its_back_and_none_in_its_mouth(joints, body, seed):
    eyes = [p for p in voidling.dress(body, joints, seed) if p.kind.startswith("eye")]
    assert len(eyes) >= 9 and max(p.size for p in eyes) > 5
    grown = [p for p in voidling.dress(body, joints, seed) if p.kind == "tentacle" and p.bone is None and not p.hung]
    assert len(grown) >= 7, "too few tentacles on its back"
    for piece in eyes + grown:
        assert min(shape(piece.place[None])[0] for shape in voidling.mouth_hollow()) > 1


@pytest.mark.parametrize("seed", range(1, 9))
def test_the_teeth_stand_in_closed_rings_and_point_into_the_mouth(joints, body, seed):
    """The project owner, 2026-12-23: "Make the teeth make sense and have a ton of them circling the entire inside of the mouth"."""
    out, back, side = voidling.mouth_axes()
    teeth = [p for p in voidling.dress(body, joints, seed) if p.kind.startswith("tooth")]
    assert 110 <= len(teeth) <= 180
    rings, lengths = {}, {}
    for tooth in teeth:
        off = tooth.place - voidling.MOUTH_MIDDLE
        ring = min(range(len(voidling.TEETH)), key=lambda k: abs(voidling.TEETH[k][1] + off @ out))
        across = np.array((off @ side, off @ back))
        rings.setdefault(ring, []).append(np.arctan2(across[1] * 1.5, across[0]))
        lengths.setdefault(ring, []).append(tooth.size)
        way = tooth.out / np.linalg.norm(tooth.out)
        assert way @ (-across[0] * side - across[1] * back) > 0, "it points away from the middle"
        assert off @ out + way @ out * tooth.size < 1.5, "it stands out of the mouth"
        bend = pieces.frame(tooth.out, tooth.turn)[:, 1]
        assert bend @ out < 0, "it is bent out of the mouth"
    assert len(rings) in (4, 5)
    for ring, turns in rings.items():
        turns = np.sort(turns)
        gap = np.diff(np.r_[turns, turns[0] + 2 * np.pi]).max()
        assert gap < 0.9, f"ring {ring} is open over {np.degrees(gap):.0f} degrees"
    means = [np.mean(lengths[ring]) for ring in sorted(lengths)]
    assert means == sorted(means, reverse=True)


@pytest.mark.parametrize("kind", ["tentacle", "strand", "tooth", "tooth_broken", "tooth_2", "tooth_5"])
def test_a_light_piece_has_a_picture_place_for_every_corner_of_every_face(kind):
    light = pieces.light_round(kind, (0.1, 0.2, 0.5, 0.1), 5, (0, 0.2, 0.4, 0.62) if kind.startswith("tooth") else 4)
    assert len(light.places) == len(light.faces)
    for face, places in zip(light.faces, light.places, strict=True):
        assert len(face) == len(places)
        assert all(0.1 <= u <= 0.6 and 0.2 <= v <= 0.3 for u, v in places)


def test_a_tentacle_laid_along_a_path_begins_and_ends_with_it():
    light = pieces.light_round("tentacle", (0, 0, 1, 0.05), 6, 9)
    path = np.stack((np.linspace(0, 30, 40), np.zeros(40), 10 * np.sin(np.linspace(0, 3, 40))), 1)
    laid = pieces.bent(light, path, 2.2).reshape(9, 6, 3).mean(1)
    assert laid[0] == pytest.approx(path[0], abs=0.1) and laid[-1] == pytest.approx(path[-1], abs=0.1)


def test_no_two_of_a_pack_are_built_alike_and_one_arm_is_always_the_stronger():
    pack = [voidling.build_of(seed) for seed in range(1, 9)]
    for one in pack:
        assert max(one["arm_l"], one["arm_r"]) >= 1.25 and min(one["arm_l"], one["arm_r"]) <= 0.95
    for a in range(8):
        for b in range(a):
            assert max(abs(pack[a][part] - pack[b][part]) for part in pack[a]) > 0.15, f"{a + 1} and {b + 1} are built alike"


def test_a_heavier_arm_grows_round_its_bone_and_the_bone_stays(joints):
    way = joints["lowerarm_l"] - joints["upperarm_l"]
    middle = joints["upperarm_l"] + way / 2
    side = np.cross(way, (0, 1, 0))
    side = side / np.linalg.norm(side) * 5
    heavy = voidling.build_of(3)["arm_l"]
    got = voidling.shaped(np.array((middle, middle + side)), np.ones((2, 1)), ["upperarm_l"], joints, 3)
    assert np.allclose(got[0], middle)
    assert np.isclose(np.linalg.norm(got[1] - middle), 5 * heavy)
