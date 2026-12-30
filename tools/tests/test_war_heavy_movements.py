"""What the clips of War's Warhammer and Greataxe promise beside the rules every clip keeps (`tools/tests/test_own_movements.py`)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_war_heavy as heavy  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

#: From the right hand to the middle of the hammer's head, and to the axe's, and half the way across the hammer's head.
HAMMER, AXE, HALF_THE_HEAD = 124.0, 100.0, 10.0
CLIPS = own.every_clip()


def at_second(name, second):
    base, parents = body()
    return own.pose(base, parents, CLIPS[name]["keys"], second, BLADE)


def head(name, second, reach=HAMMER):
    """Where the weapon's head is."""
    pose = at_second(name, second)
    return own.add(pose["hand_r"][0], own.times(own.unit(own.turned(pose["hand_r"][1], BLADE)), reach))


@pytest.mark.parametrize(("name", "second"), [
    ("PM_Own_Hammer_Knock", 0.3), ("PM_Own_Hammer_Circle", 0.6), ("PM_Own_Hammer_Heaves", 0.2), ("PM_Own_Hammer_Falls", 0.15),
    ("PM_Own_Hammer_Drives", 0.1), ("PM_Own_Hammer_Pries", 0.2), ("PM_Own_Hammer_Planted", 0.62), ("PM_Own_Hammer_Ploughs", 0.18),
])
def test_the_hammers_head_is_at_the_floor_where_it_should_be(name, second):
    assert -12.0 < head(name, second)[2] < 25.0, head(name, second)


@pytest.mark.parametrize(("name", "second"), [("PM_Own_Axe_Chops", 0.1), ("PM_Own_Axe_Drops", 0.14)])
def test_the_axes_head_is_in_the_floor_as_it_lands(name, second):
    assert -12.0 < head(name, second, AXE)[2] < 25.0, head(name, second, AXE)


def test_earthquake_swings_the_head_past_the_hip_and_over_the_top():
    way = [head("PM_Own_Hammer_Circle", second) for second in (0.14, 0.26, 0.37, 0.48, 0.6)]
    low, behind, back, top, down = way
    assert low[1] > 60.0 and low[2] < 40.0, "it begins low in front"
    assert behind[1] < -30.0 and behind[0] < -50.0, "it passes behind the right hip"
    assert back[1] < -60.0, "it comes up behind"
    assert top[2] > 280.0, "it goes over the head"
    assert down[1] > 100.0


def test_worldbreaker_goes_up_and_drops_back_a_little_each_time():
    heights = [head("PM_Own_Hammer_Heaves", second)[2] for second in (0.2, 0.45, 0.52, 0.75, 0.82, 1.05, 1.12, 1.3)]
    assert heights[1] > heights[0] and heights[2] < heights[1] < heights[3] and heights[4] < heights[3] < heights[5] and heights[6] < heights[5] < heights[7]


def test_both_boots_leave_the_floor_after_worldbreakers_blow():
    base, _ = body()
    strike = CLIPS["PM_Own_Hammer_Falls"]["strike"]
    after = at_second("PM_Own_Hammer_Falls", strike + 0.11)
    assert all(after[foot][0][2] - base[foot][0][2] > 15.0 for foot in ("foot_l", "foot_r"))


def test_the_stone_is_pried_up_before_it_is_struck():
    """The hands go down while the head comes up: the shaft is a lever."""
    under, loose = at_second("PM_Own_Hammer_Pries", 0.2), at_second("PM_Own_Hammer_Pries", 0.46)
    assert loose["hand_r"][0][2] < under["hand_r"][0][2] - 15.0
    assert head("PM_Own_Hammer_Pries", 0.46)[2] > head("PM_Own_Hammer_Pries", 0.2)[2] + 30.0


def test_a_boot_stands_beside_the_planted_hammers_shaft():
    base, _ = body()
    pose = at_second("PM_Own_Hammer_Planted", 0.62)
    lifted = pose["foot_r"][0][2] - base["foot_r"][0][2]
    there = head("PM_Own_Hammer_Planted", 0.62)
    assert HALF_THE_HEAD < lifted < 26.0
    assert own.size((pose["ball_r"][0][0] - there[0], pose["ball_r"][0][1] - there[1], 0.0)) < 25.0
    assert pose["hand_l"][0][0] > 45.0, "the free arm is thrown wide"


def test_sundering_arc_turns_the_back_first_and_stops_at_the_hip():
    keys = CLIPS["PM_Own_Axe_Unwinds"]["keys"]
    turned = own.between(keys, "spins", 0.36) + own.between(keys, "chest_turn", 0.36)
    assert -200.0 < turned < -150.0, "the chest does not face away"
    stops, holds = head("PM_Own_Axe_Unwinds", 0.62, AXE), head("PM_Own_Axe_Unwinds", 0.82, AXE)
    assert stops[0] > 80.0 and own.size(own.less(stops, holds)) < 6.0


def test_the_body_leans_back_against_the_axe_in_every_turn():
    base, _ = body()
    for frame in range(16):
        second = frame / 30.0
        pose, spins = at_second("PM_Own_Axe_Pull", second), own.between(CLIPS["PM_Own_Axe_Pull"]["keys"], "spins", second)
        there = {bone: own.turned(own.turn(own.TO_THE_LEFT, -spins), pose[bone][0]) for bone in ("neck_01", "hand_r")}
        assert there["neck_01"][1] < base["neck_01"][0][1] - 10.0 and there["hand_r"][1] > 25.0


def test_savage_leaps_axe_is_behind_it_in_the_air_and_beside_the_hip_as_it_lands():
    assert head("PM_Own_Axe_Trails", 0.1, AXE)[1] < -60.0
    assert head("PM_Own_Axe_Chops", 0.1, AXE)[0] > 25.0


@pytest.mark.parametrize(("before", "at", "after", "begins"), [
    ("PM_Own_Hammer_Heaves", 1.3, "PM_Own_Hammer_Strains", 0.0),
    ("PM_Own_Hammer_Strains", 0.4, "PM_Own_Hammer_Falls", 0.0),
    ("PM_Own_Axe_Pull_Begin", 0.8, "PM_Own_Axe_Pull", 0.0),
    ("PM_Own_Axe_Pull", 0.5, "PM_Own_Axe_Pull", 0.0),
])
def test_a_clip_goes_on_where_the_one_before_it_was(before, at, after, begins):
    """A turn of Annihilator takes half a second, the time between two of its strikes."""
    there, here = at_second(before, at), at_second(after, begins)
    apart = {bone: own.size(own.less(there[bone][0], here[bone][0])) for bone in ("pelvis", "head", "hand_r", "hand_l", "foot_l", "foot_r")}
    assert max(apart.values()) < 3.0, apart


def test_every_clip_here_is_made_for_these_two_weapons():
    assert all(name.startswith(("PM_Own_Hammer_", "PM_Own_Axe_")) for name in heavy.CLIPS)
