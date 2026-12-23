"""The arithmetic of the clips we make ourselves (`tools/own_movements.py`), on a body of straight limbs."""
import math
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import own_movements as own  # noqa: E402

STRAIGHT = (0.0, 0.0, 0.0, 1.0)
BLADE = (0.0, 1.0, 0.0)


def body():
    """Bones in their places, unturned, and each one's parent."""
    places = {"root": (0, 0, 0), "pelvis": (0, 0, 95), "neck_01": (0, 0, 150), "head": (0, 0, 160)}
    parents = {"root": None, "pelvis": "root", "neck_01": "spine_05", "head": "neck_01"}
    for n, bone in enumerate(own.SPINE):
        places[bone] = (0, 0, 100 + 8 * n)
        parents[bone] = own.SPINE[n - 1] if n else "pelvis"
    for side, x in (("l", 1), ("r", -1)):
        for bone, place, parent in (("clavicle", (4, 0, 142), "spine_05"), ("upperarm", (18, 0, 142), "clavicle"),
                                    ("lowerarm", (22, -3, 115), "upperarm"), ("hand", (24, 2, 90), "lowerarm"),
                                    ("thigh", (10, 0, 93), "pelvis"), ("calf", (11, 3, 50), "thigh"), ("foot", (12, 0, 10), "calf"),
                                    ("ball", (12, 14, 2), "foot")):
            places[f"{bone}_{side}"] = (x * place[0], place[1], place[2])
            parents[f"{bone}_{side}"] = parent if parent in ("spine_05", "pelvis") else f"{parent}_{side}"
    return {bone: (tuple(map(float, place)), STRAIGHT) for bone, place in places.items()}, parents


@pytest.mark.parametrize("name", own.CLIPS)
def test_a_clip_ends_on_a_thirtieth_of_a_second(name):
    """0.95 seconds stopped the editor: "Assertion failed: FMath::IsNearlyZero(SampleFrameTime.GetSubFrame())"."""
    frames = own.CLIPS[name]["seconds"] * 30
    assert frames == pytest.approx(round(frames), abs=1e-6)


@pytest.mark.parametrize("name", own.CLIPS)
def test_a_clip_begins_and_ends_standing(name):
    base, parents = body()
    clip = own.CLIPS[name]
    for second in (0.0, clip["seconds"]):
        at = own.pose(base, parents, clip["keys"], second, BLADE)
        for bone in base:
            assert own.size(own.less(at[bone][0], base[bone][0])) < 0.6, f"{name} at {second}: {bone} is not where it stands"


@pytest.mark.parametrize("name", own.CLIPS)
def test_no_limb_grows_and_only_the_stepping_foot_is_lifted(name):
    base, parents = body()
    clip = own.CLIPS[name]
    for frame in range(round(clip["seconds"] * 60) + 1):
        at = own.pose(base, parents, clip["keys"], frame / 60, BLADE)
        for bone, parent in parents.items():
            if parent and bone != "pelvis":
                was, now = (own.size(own.less(pose[bone][0], pose[parent][0])) for pose in (base, at))
                assert now == pytest.approx(was, abs=0.01), f"{name}, picture {frame}: {bone} is {now:.1f} cm from {parent}, not {was:.1f}"
        for foot, most in (("foot_l", 0.5), ("foot_r", 10.0)):
            lifted = at[foot][0][2] - base[foot][0][2]
            assert -0.5 < lifted < most, f"{name}, picture {frame}: {foot} is {lifted:.1f} cm off the floor"


def test_the_stab_reaches_forward_as_it_strikes_and_the_blade_leads():
    base, parents = body()
    clip = own.CLIPS["PM_Own_Dagger_Stab"]
    ahead = {frame: own.pose(base, parents, clip["keys"], frame / 60, BLADE)["hand_r"][0][1] for frame in range(58)}
    drawn_back, strikes = ahead[12], ahead[round(clip["strike"] * 60)]
    assert drawn_back < -10 and strikes > 70, (drawn_back, strikes)
    assert max(ahead.values()) - strikes < 5, "the hand goes on forward long after the blow"
    q = own.pose(base, parents, clip["keys"], clip["strike"], BLADE)["hand_r"][1]
    assert own.unit(own.turned(q, BLADE))[1] > math.cos(math.radians(45)), "the blade does not point at what is struck"


@pytest.mark.parametrize("name", own.CLIPS)
def test_no_knee_bends_backward(name):
    base, parents = body()
    clip = own.CLIPS[name]
    for frame in range(round(clip["seconds"] * 60) + 1):
        at = own.pose(base, parents, clip["keys"], frame / 60, BLADE)
        for side in "lr":
            hip, knee, foot = (at[f"{bone}_{side}"][0] for bone in ("thigh", "calf", "foot"))
            out = own.across(own.less(knee, hip), own.unit(own.less(foot, hip)))
            assert out[1] > 0.0, f"{name}, picture {frame}: the {side} knee bends backward by {-out[1]:.1f} cm"


def test_the_turn_lays_the_blade_right_and_then_left_and_moves_no_foot():
    base, parents = body()
    keys = own.CLIPS["PM_Own_Dagger_Turn"]["keys"]
    right, left = (own.turned(own.pose(base, parents, keys, second, BLADE)["hand_r"][1], BLADE)[0] for second in (0.18, 0.44))
    assert right < -0.5 and left > 0.5, (right, left)
    for frame in range(49):
        at = own.pose(base, parents, keys, frame / 60, BLADE)
        assert own.size(own.less(at["foot_r"][0], base["foot_r"][0])) < 0.01


def test_what_a_clip_stores_puts_every_bone_back_in_its_place():
    base, parents = body()
    at = own.pose(base, parents, own.CLIPS["PM_Own_Dagger_Stab"]["keys"], 0.34, BLADE)
    against, again = own.local(at, parents), {}
    for bone in parents:
        chain = [bone]
        while parents[chain[-1]]:
            chain.append(parents[chain[-1]])
        place, q = (0.0, 0.0, 0.0), STRAIGHT
        for one in reversed(chain):
            place, q = own.add(place, own.turned(q, against[one][0])), own.after(q, against[one][1])
        again[bone] = place
    assert all(own.size(own.less(again[bone], at[bone][0])) < 0.001 for bone in parents)
