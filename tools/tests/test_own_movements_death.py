"""Death's own clips (`tools/own_movements_death.py`), on the body of straight limbs that `test_own_movements.py` bends."""
from __future__ import annotations

import math
import pathlib
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_death as death  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

CLIPS = death.CLIPS
#: These begin in the middle of a movement: under the cloth, or as the user lands.
COMES_FROM_ANOTHER = {"PM_Own_Dagger_Rise", "PM_Own_Axe_Grave"}
#: And these end in one: another clip goes on from there.
GOES_ON = {"PM_Own_Dagger_Sink", "PM_Own_Axe_Upright"}
#: How high a foot is lifted at most, in cm, where it is more than a step.
HIGH = {"PM_Own_Axe_Upright": 40.0, "PM_Own_Axe_Grave": 32.0}


def frames(name):
    clip = CLIPS[name]
    base, parents = body()
    for frame in range(round(clip["seconds"] * 60) + 1):
        yield frame / 60, own.pose(base, parents, clip["keys"], frame / 60, BLADE)


def test_no_name_is_used_twice():
    assert not set(CLIPS) & set(own.CLIPS)


@pytest.mark.parametrize("name", CLIPS)
def test_a_clip_ends_on_a_thirtieth_of_a_second_and_strikes_within_it(name):
    clip = CLIPS[name]
    assert clip["seconds"] * 30 == pytest.approx(round(clip["seconds"] * 30), abs=1e-6)
    assert clip["keys"][-1]["at"] == clip["seconds"] and (clip["strike"] is None or 0 < clip["strike"] < clip["seconds"])
    times = [key["at"] for key in clip["keys"]]
    assert times == sorted(set(times))


@pytest.mark.parametrize("name", CLIPS)
def test_a_clip_begins_and_ends_standing(name):
    base, parents = body()
    clip = CLIPS[name]
    for second in [0.0] * (name not in COMES_FROM_ANOTHER) + [clip["seconds"]] * (name not in GOES_ON):
        at = own.pose(base, parents, clip["keys"], second, BLADE)
        for bone in base:
            assert own.size(own.less(at[bone][0], base[bone][0])) < 0.6, f"{name} at {second}: {bone} is not where it stands"


@pytest.mark.parametrize("name", CLIPS)
def test_no_limb_grows_no_knee_bends_backward_and_no_foot_goes_under_the_floor(name):
    base, parents = body()
    for second, at in frames(name):
        for bone, parent in parents.items():
            if parent and bone != "pelvis":
                was, now = (own.size(own.less(pose[bone][0], pose[parent][0])) for pose in (base, at))
                assert now == pytest.approx(was, abs=0.01), f"{name} at {second:.2f}: {bone}"
        for side in "lr":
            hip, knee, foot = (at[f"{bone}_{side}"][0] for bone in ("thigh", "calf", "foot"))
            out = own.across(own.less(knee, hip), own.unit(own.less(foot, hip)))
            out = own.turned(own.turn(own.TO_THE_LEFT, -own.between(CLIPS[name]["keys"], "spins", second)), out)
            assert out[1] > 0.0, f"{name} at {second:.2f}: the {side} knee bends backward"
            lifted = foot[2] - base[f"foot_{side}"][0][2]
            assert -0.5 < lifted < HIGH.get(name, 10.0), f"{name} at {second:.2f}: foot_{side} is {lifted:.1f} cm off the floor"


@pytest.mark.parametrize("name", CLIPS)
def test_no_foot_glides(name):
    """A foot that goes somewhere is lifted between. ONE IS DRAGGED ON PURPOSE: Grim Swath's rear foot, as approved."""
    keys = CLIPS[name]["keys"]
    for side in "lr":
        named = [key[f"foot_{side}"] for key in keys if f"foot_{side}" in key]
        for was, then in zip(named, named[1:], strict=False):
            most = 17.0 if (name, side) == ("PM_Own_Axe_Mow", "r") else 0.5
            if was[2] < 2.0 and then[2] < 2.0:
                assert math.dist(was[:2], then[:2]) <= most, f"{name}: foot_{side} glides from {was} to {then}"


def test_the_turn_of_reaping_hour_goes_round_on_one_heel_and_ends_as_it_strikes():
    clip = CLIPS["PM_Own_Dagger_Clock"]
    assert own.between(clip["keys"], "spins", clip["strike"]) == 360.0 and own.between(clip["keys"], "spins", 0.16) == 0.0
    heel = [at["foot_l"][0] for second, at in frames("PM_Own_Dagger_Clock") if 0.2 < second < clip["strike"]]
    # THE TEST'S BODY stands with its feet elsewhere than the player's, so its heel goes round in a small ring and not in none.
    assert max(math.dist(place[:2], heel[0][:2]) for place in heel) < 34.0
    base, parents = body()
    q = own.pose(base, parents, clip["keys"], clip["strike"], BLADE)["hand_r"][1]
    assert own.unit(own.turned(q, BLADE))[2] < -0.5, "the dagger does not point at the floor"


def test_open_graves_leap_ends_in_the_pose_its_landing_strikes_in():
    base, parents = body()
    air, lands = CLIPS["PM_Own_Axe_Upright"], CLIPS["PM_Own_Axe_Grave"]
    last = own.pose(base, parents, air["keys"], air["seconds"], BLADE)
    first = own.pose(base, parents, lands["keys"], lands["strike"], BLADE)
    assert all(own.size(own.less(last[bone][0], first[bone][0])) < 0.5 for bone in base)


@pytest.mark.parametrize(("name", "second", "end", "low", "high"), [
    # WHERE THE AXE'S HEAD IS, in cm over the floor: in it as Open Grave lands and as Exhume hews, at the knee as Grim Swath mows.
    ("PM_Own_Axe_Grave", 0.1, death.AXE_HEAD_CM, -14.0, 4.0), ("PM_Own_Axe_Haul", 0.42, death.AXE_HEAD_CM, -16.0, 4.0),
    ("PM_Own_Axe_Mow", 0.48, death.AXE_HEAD_CM, 35.0, 62.0),
    # AND ITS BUTT, which knocks on the floor twice.
    ("PM_Own_Axe_Knock", 0.32, -death.AXE_BUTT_CM, -4.0, 8.0), ("PM_Own_Axe_Knock", 0.56, -death.AXE_BUTT_CM, -4.0, 8.0),
    ("PM_Own_Axe_Knock", 0.46, -death.AXE_BUTT_CM, 14.0, 40.0)])
def test_the_axe_is_where_it_strikes(name, second, end, low, high):
    """By the keys alone: how far the wrist can follow depends on the body, and is looked at in pictures."""
    hand, blade = (own.between(CLIPS[name]["keys"], what, second) for what in ("hand_r", "blade"))
    height = hand[2] + end * own.unit(blade)[2]
    assert low <= height <= high, f"{height:.1f} cm"


@pytest.mark.parametrize("name", [name for name in CLIPS if "_Axe_" in name and name != "PM_Own_Axe_Shake"])
def test_the_left_hand_is_on_the_shaft_whenever_the_clip_says_so(name):
    """`shaft_at` says how far from the right hand it holds, in cm: below it as a rule, above it where the axe stands upright. Death Rattle shakes the
    axe in one fist. THE TEST'S BODY has shorter arms than the player's: what lies beyond them the hand reaches for with a straight arm."""
    keys, held = CLIPS[name]["keys"], 0
    for second, at in frames(name):
        if own.between(keys, "on_shaft", second) > 0.99:
            held += 1
            wanted = own.add(at["hand_r"][0], own.times(own.turned(at["hand_r"][1], BLADE), own.between(keys, "shaft_at", second)))
            arm = sum(own.size(own.less(at[a][0], at[b][0])) for a, b in (("upperarm_l", "lowerarm_l"), ("lowerarm_l", "hand_l")))
            short = max(own.size(own.less(wanted, at["upperarm_l"][0])) - arm, 0.0)
            assert own.size(own.less(at["hand_l"][0], wanted)) < short + 2.0 and short < 12.0, f"{name} at {second:.2f}: {short:.1f} cm too far"
    assert held > 10
