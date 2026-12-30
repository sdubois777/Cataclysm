"""What the clips of War's Greatsword promise beside the rules every clip keeps (`tools/tests/test_own_movements.py`)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_war_greatsword as greatsword  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

#: From the right hand to the sword's point, and to the end of its hilt.
POINT, HILT = 130.0, -22.0
CLIPS = greatsword.CLIPS
#: The clips of Warlord's Decree, the only ones here that turn the whole body.
DECREE = {f"PM_Own_Gsword_{name}" for name in ("Crouch", "Crouched", "Decree", "Yank")}


def at_second(name, second):
    base, parents = body()
    return own.pose(base, parents, CLIPS[name]["keys"], second, BLADE)


def along(name, second, reach=POINT):
    """A place on the sword, so far from the right hand toward the point."""
    pose = at_second(name, second)
    return own.add(pose["hand_r"][0], own.times(own.unit(own.turned(pose["hand_r"][1], BLADE)), reach))


@pytest.mark.parametrize("name", CLIPS)
def test_the_waist_is_never_twisted_more_than_a_waist_can_be(name):
    for frame in range(round(CLIPS[name]["seconds"] * 60) + 1):
        apart = own.between(CLIPS[name]["keys"], "chest_turn", frame / 60) - own.between(CLIPS[name]["keys"], "hips_turn", frame / 60)
        assert abs(apart) <= 65.0, f"{name}, picture {frame}: {apart:.0f} degrees"


@pytest.mark.parametrize("name", [name for name in CLIPS if "lands_with" not in CLIPS[name]])
def test_a_foot_that_carries_weight_stays_where_it_is(name):
    """A foot goes from one place to another in the air. Turning on the spot it may turn over its own ankle."""
    base, _ = body()
    was = at_second(name, 0.0)
    for frame in range(1, round(CLIPS[name]["seconds"] * 60) + 1):
        now = at_second(name, frame / 60)
        for foot in ("foot_l", "foot_r"):
            if max(pose[foot][0][2] - base[foot][0][2] for pose in (was, now)) < 0.6:
                moved = own.size(own.less(now[foot][0], was[foot][0]))
                assert moved < 1.3, f"{name}, picture {frame}: {foot} slides {moved:.1f} cm in a sixtieth of a second"
        was = now


def test_only_the_decree_turns_the_whole_body():
    assert {name for name, clip in CLIPS.items() if any(key.get("spins") for key in clip["keys"])} == DECREE


def test_the_first_cut_falls_from_the_right_and_the_second_rises_from_the_left():
    (high, low), (under, over) = ([along(f"PM_Own_Gsword_{name}", second) for second in seconds] for name, seconds in (("Slant", (0.16, 0.46)), ("Rise", (0.15, 0.45))))
    assert high[0] < -30.0 and high[2] > 200.0 and low[0] > 60.0 and low[2] < 60.0, (high, low)
    assert under[0] > 60.0 and under[2] < 60.0 and over[0] < -60.0 and over[2] > 200.0, (under, over)


def test_the_hilt_is_held_up_like_a_pole_for_as_long_as_the_banner_hangs_from_it():
    for second in (0.4, 0.7, 1.0):
        hilt, point = along("PM_Own_Gsword_Banner", second, HILT), along("PM_Own_Gsword_Banner", second)
        assert hilt[2] > 180.0 and 0.0 < point[2] < 90.0, (hilt, point)
        assert at_second("PM_Own_Gsword_Banner", second)["hand_l"][0][2] < hilt[2] - 40.0, "the left hand is not on the blade"


def test_the_hips_turn_before_the_sword_and_it_passes_at_the_height_of_a_neck():
    keys = CLIPS["PM_Own_Gsword_Neck"]["keys"]
    assert own.between(keys, "hips_turn", 0.36) - own.between(keys, "hips_turn", 0.26) > 15.0
    assert abs(own.between(keys, "chest_turn", 0.36) - own.between(keys, "chest_turn", 0.26)) < 6.0
    behind = along("PM_Own_Gsword_Neck", 0.26, 40.0)
    neck = at_second("PM_Own_Gsword_Neck", 0.26)["neck_01"][0]
    assert behind[1] < neck[1] - 8.0 and abs(behind[2] - neck[2]) < 25.0, (behind, neck)
    for second in (0.48, 0.54, 0.62):
        assert 115.0 < along("PM_Own_Gsword_Neck", second, 80.0)[2] < 165.0, second


def test_the_point_drags_behind_through_the_wind_up_and_tears_the_floor_as_it_comes_round():
    for second in (0.3, 0.5, 0.66, 0.9):
        pose, point = at_second("PM_Own_Gsword_Crouch", second), along("PM_Own_Gsword_Crouch", second)
        assert -12.0 < point[2] < 22.0, (second, point)
        turned = own.turn(own.TO_THE_LEFT, -own.between(CLIPS["PM_Own_Gsword_Crouch"]["keys"], "spins", second))
        assert own.turned(turned, own.less(point, pose["pelvis"][0]))[1] < -40.0, "it is not behind"
    assert -14.0 < along("PM_Own_Gsword_Decree", 0.3)[2] < 22.0
    assert along("PM_Own_Gsword_Decree", 0.52)[2] > 230.0, "it does not rise with it"


@pytest.mark.parametrize("name", ["PM_Own_Gsword_Crouch", "PM_Own_Gsword_Decree"])
def test_the_left_foot_stands_still_while_the_body_turns_on_it(name):
    base, _ = body()
    for frame in range(round(CLIPS[name]["seconds"] * 60) + 1):
        assert own.size(own.less(at_second(name, frame / 60)["foot_l"][0], base["foot_l"][0])) < 0.05, frame


@pytest.mark.parametrize(("before", "at", "after"), [
    ("Crouch", 0.7, "Decree"), ("Crouch", 1.0, "Crouched"), ("Crouched", 0.8, "Decree"), ("Crouch", 0.7, "Yank"),
])
def test_a_clip_goes_on_where_the_one_before_it_was(before, at, after):
    """The blow's clip begins its own `strike` before the second of the wind-up is over."""
    there, here = at_second(f"PM_Own_Gsword_{before}", at), at_second(f"PM_Own_Gsword_{after}", 0.0)
    apart = {bone: own.size(own.less(there[bone][0], here[bone][0])) for bone in ("pelvis", "head", "hand_r", "hand_l", "foot_l", "foot_r")}
    assert max(apart.values()) < 3.0, apart


def test_the_sword_goes_into_the_floor_between_the_boots():
    pose, point = at_second("PM_Own_Gsword_Splits", 0.1), along("PM_Own_Gsword_Splits", 0.1)
    assert -15.0 < point[2] < 10.0, point
    assert pose["foot_l"][0][0] - pose["foot_r"][0][0] > 55.0 and pose["foot_r"][0][0] < point[0] < pose["foot_l"][0][0]


def test_the_throw_goes_underhand_from_behind_the_hip_and_point_first():
    drawn, goes = at_second("PM_Own_Gsword_Hurl", 0.22), at_second("PM_Own_Gsword_Hurl", 0.44)
    assert drawn["hand_r"][0][1] < -5.0 and drawn["hand_r"][0][2] < 100.0, drawn["hand_r"][0]
    assert all(at_second("PM_Own_Gsword_Hurl", second)["hand_r"][0][2] < 125.0 for second in (0.22, 0.3, 0.38, 0.44)), "it is not underhand"
    assert goes["hand_r"][0][1] > 50.0 and goes["foot_l"][0][1] > drawn["foot_l"][0][1] + 40.0


@pytest.mark.parametrize(("name", "reaches", "jerks"), [("Haul", 0.0, 0.14), ("Yank", 0.17, 0.3)])
def test_both_hands_jerk_the_chain_back(name, reaches, jerks):
    before, then = at_second(f"PM_Own_Gsword_{name}", reaches), at_second(f"PM_Own_Gsword_{name}", jerks)
    assert all(before[hand][0][1] - then[hand][0][1] > 30.0 for hand in ("hand_r", "hand_l"))
