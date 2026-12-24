"""The Voidling's own skeleton and movements, checked by what they promise, without Blender."""

from __future__ import annotations

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import voidling_rig as rig  # noqa: E402

LIMBS = [(f"{a}_{s}", f"{b}_{s}") for a, b in (("upperarm", "lowerarm"), ("lowerarm", "hand"), ("thigh", "calf"), ("calf", "foot")) for s in "lr"]


@pytest.fixture(scope="module")
def clips():
    return {name: rig.pictures_of(name) for name in rig.CLIPS}


def test_every_bone_comes_after_the_one_it_hangs_on():
    for k, name in enumerate(rig.NAMES[1:], 1):
        assert rig.NAMES.index(rig.PARENT[name]) < k


@pytest.mark.parametrize("name", rig.CLIPS)
def test_every_turn_is_a_turn_and_no_limb_changes_its_length(clips, name):
    for pose in clips[name]:
        assert set(pose) == set(rig.NAMES)
        for bone, (turn, place) in pose.items():
            assert np.allclose(turn @ turn.T, np.eye(3), atol=1e-6) and np.linalg.det(turn) > 0.99, bone
            assert np.isfinite(place).all()
        for a, b in LIMBS:
            assert np.linalg.norm(pose[a][1] - pose[b][1]) == pytest.approx(np.linalg.norm(rig.PLACE[a] - rig.PLACE[b]), abs=0.05), (a, b)


@pytest.mark.parametrize("name", rig.CLIPS)
def test_no_bone_jumps_between_two_pictures(clips, name):
    """At the rate the clip is made with. A blow and a fall are fast, so the limit is a hand's: 25 metres a second at the size it is built in."""
    rate = rig.CLIPS[name][3]
    places = np.array([[pose[bone][1] for bone in rig.NAMES] for pose in clips[name]])
    assert np.linalg.norm(np.diff(places, axis=0), axis=2).max() * rate < 2500


@pytest.mark.parametrize("name", [name for name, clip in rig.CLIPS.items() if clip[2]])
def test_what_goes_round_ends_as_it_began_and_moves_on_without_a_stop(clips, name):
    first, second, before, last = (np.array([clips[name][k][bone][1] for bone in rig.NAMES]) for k in (0, 1, -2, -1))
    assert np.allclose(first, last, atol=1e-6)
    places = np.array([[pose[bone][1] for bone in rig.NAMES] for pose in clips[name]])
    usual = np.linalg.norm(np.diff(places, 2, axis=0), axis=2).max()
    assert np.linalg.norm((second - first) - (last - before), axis=1).max() < 1.1 * usual + 0.1


@pytest.mark.parametrize("limb", rig.LANDS)
def test_a_hand_or_foot_on_the_ground_goes_back_as_fast_as_the_creature_runs(limb):
    """The coordinator, 2026-12-23: "The feet must not slide." Told by the bone itself, so a limb too short to reach shows here."""
    bone = {"foot": "foot", "hand": "hand"}[limb[:4]] + limb[-2:]
    down = rig.REACHES[limb] / (rig.RUN_SPEED * rig.STRIDE)
    shares = rig.LANDS[limb] + down * np.linspace(0.02, 0.98, 12)
    places = np.array([rig.solve(rig.run(share * rig.STRIDE))[bone][1] for share in shares])
    speed = np.diff(places[:, 1]) / (np.diff(shares) * rig.STRIDE)
    assert speed == pytest.approx(rig.RUN_SPEED, rel=0.02)
    assert np.ptp(places[:, 2]) < 0.5 and np.ptp(places[:, 0]) < 0.5


def test_no_two_limbs_land_together():
    lands = sorted(rig.LANDS.values())
    assert np.diff([*lands, lands[0] + 1]).min() >= 0.08


@pytest.mark.parametrize("name", ["Death_Arms", "Death_Side", "Death_Back"])
def test_a_dying_one_is_down_within_half_a_second_and_its_mouth_shuts_from_the_outside_in(clips, name):
    at = clips[name][15]
    assert max(at[bone][1][2] for bone in ("pelvis", "spine_01", "spine_02", "spine_03", "head")) < 62
    assert at["pelvis"][1][2] < 30

    def open_by(pose, ring):
        spots = np.array([pose[f"mouth_{ring}_{k + 1}"][1] for k in range(rig.PETALS)])
        return np.linalg.norm(spots - spots.mean(0), axis=1).mean()

    def shut_at(ring):
        wide = np.array([open_by(pose, ring) for pose in clips[name]])
        return int(np.argmax(wide < (wide[5] + wide[-1]) / 2))

    assert shut_at(1) < shut_at(2)
    assert open_by(clips[name][-1], 1) < 0.55 * open_by({bone: (None, rig.PLACE[bone]) for bone in rig.NAMES}, 1)


@pytest.mark.parametrize("name", [n for n in rig.CLIPS if n not in ("Climb", "Cling", "Cling_Spring", "Cling_LetGo")])
def test_no_bone_of_the_body_goes_into_the_floor(clips, name):
    for pose in clips[name]:
        for bone, (_, place) in pose.items():
            if not bone.startswith(("back", "hip", "root", "ball")):
                assert place[2] > 0, bone


def test_the_shares_round_the_mouth_never_pass_one_and_stop_away_from_it():
    points = np.random.default_rng(1).uniform((-60, -45, 60), (60, 45, 165), (4000, 3))
    names, shares = rig.mouth_shares(points)
    assert len(names) == shares.shape[1] and shares.min() >= 0 and shares.sum(1).max() <= 1 + 1e-9
    off = points - rig.MOUTH_MIDDLE
    away, back, side = rig.mouth_axes()
    far = np.hypot(off @ side / rig.MOUTH_WIDE, off @ back / rig.MOUTH_HIGH) > 1.7
    assert (shares[far] == 0).all()


@pytest.mark.parametrize("row", ["back_1", "back_5", "hip_2"])
def test_a_tentacle_hangs_on_the_body_at_its_root_and_on_its_last_bone_at_its_end(row):
    names, shares = rig.row_shares(row, np.linspace(0, 1, 50))
    assert shares[0].sum() == 0 and shares[-1, -1] == pytest.approx(1) and shares.min() >= -1e-9
    assert np.allclose(shares.sum(1)[15:], 1)
    assert all(name in rig.NAMES for name in names)
