"""What War's own clips promise beside the rules every clip keeps (`tools/tests/test_own_movements.py`)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_war as war  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

#: From the shield's grip to its rim, `SM_Shield_1`, and the way it faces, in the hand's own space.
TO_THE_RIM = 38.0


def hand(name, at):
    base, parents = body()
    return own.pose(base, parents, war.CLIPS[name]["keys"], at, BLADE)


def shield(name, at):
    """Where the shield's middle is, the way to its upper rim, and the way it faces: across the forearm and square to the first."""
    pose = hand(name, at)
    place, turned = pose["hand_r"]
    up = own.unit(own.turned(turned, BLADE))
    arm = own.unit(own.less(place, pose["lowerarm_r"][0]))
    along = sum(a * b for a, b in zip(arm, up, strict=True))
    return place, up, own.unit(own.less(arm, own.times(up, along)))


@pytest.mark.parametrize(("name", "at"), [(name, clip["strike"]) for name, clip in war.CLIPS.items() if "_Shield_" in name and clip["strike"]]
                         + [("PM_Own_Shield_Behind", 0.0), ("PM_Own_Shield_Behind", 1.0), ("PM_Own_Shield_Stand", 0.0), ("PM_Own_Shield_Run", 0.15)])
def test_the_shield_faces_forward_where_it_strikes_or_guards(name, at):
    """Shield Bash turned its edge to the enemy at first, because a bent arm lays the forearm across."""
    place, up, faces = shield(name, at)
    assert faces[1] > 0.55 and up[2] > 0.55, f"{name} at {at}: faces {faces}, its rim points {up}"
    assert place[1] > 40.0, "it is not before the body"


def test_the_walls_rim_strikes_the_floor():
    place, up, _ = shield("PM_Own_Shield_Wall", war.CLIPS["PM_Own_Shield_Wall"]["strike"])
    assert abs(place[2] - TO_THE_RIM * up[2]) < 12.0


@pytest.mark.parametrize("name", ["PM_Own_Shield_Behind", "PM_Own_Shield_Stand", "PM_Own_Shield_Run"])
def test_what_is_held_begins_where_it_ends(name):
    first, last = hand(name, 0.0), hand(name, war.CLIPS[name]["seconds"])
    assert max(own.size(own.less(first[bone][0], last[bone][0])) for bone in first) < 0.5


@pytest.mark.parametrize(("before", "at", "after", "begins"), [
    ("PM_Own_Shield_Brace", 0.5, "PM_Own_Shield_Behind", 0.0),
    ("PM_Own_Shield_Plant", 1.0, "PM_Own_Shield_Stand", 0.0),
    ("PM_Own_Shield_Run", 0.6, "PM_Own_Shield_Heave", 0.0),
    ("PM_Own_Sword_Stride", 0.3, "PM_Own_Sword_Thrust", 0.1),
    ("PM_Own_Sword_Whirl_Low", 0.5, "PM_Own_Sword_Whirl_Low", 0.0),
    ("PM_Own_Sword_Whirl_High", 0.5, "PM_Own_Sword_Whirl_High", 0.0),
    ("PM_Own_Sword_Whirl_Begin", 0.76, "PM_Own_Sword_Whirl_High", 0.0),
])
def test_a_clip_goes_on_where_the_one_before_it_was(before, at, after, begins):
    """A turn of Bladestorm takes half a second, the time between two of its strikes."""
    there, here = hand(before, at), hand(after, begins)
    apart = {bone: own.size(own.less(there[bone][0], here[bone][0])) for bone in ("pelvis", "head", "hand_r", "hand_l", "foot_l", "foot_r")}
    assert max(apart.values()) < 3.0, apart
