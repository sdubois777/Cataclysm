"""What the clips of War's Axe and Fist promise beside the rules every clip keeps (`tools/tests/test_own_movements.py`)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_war_close as close  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

#: From the right hand to the middle of the axe's head.
AXE = 45.0
CLIPS = own.every_clip()
LOOKS = Path(__file__).resolve().parents[2] / "game/Source/Cataclysm/AbilitySystem/CataclysmWarCloseLooks.h"


def at_second(name, second):
    base, parents = body()
    return own.pose(base, parents, CLIPS[name]["keys"], second, BLADE)


def head(name, second):
    """Where the axe's head is. Y is ahead, Z is up."""
    pose = at_second(name, second)
    return own.add(pose["hand_r"][0], own.times(own.unit(own.turned(pose["hand_r"][1], BLADE)), AXE))


def strike(name):
    return CLIPS[f"PM_Own_{name}"]["strike"]


def test_skull_splitter_is_bent_back_and_comes_down_in_front():
    bent, down = head("PM_Own_Hatchet_Bent", 0.0), head("PM_Own_Hatchet_Splits", strike("Hatchet_Splits"))
    assert bent[1] < 0.0, "the axe is not behind the body"
    assert down[1] > 50.0 and down[2] < 140.0, down


def test_widened_it_comes_down_across_the_body():
    begins, ends = head("PM_Own_Hatchet_Slants", 0.04), head("PM_Own_Hatchet_Slants", 0.3)
    assert abs(begins[0] - ends[0]) > 70.0, "it goes straight down"


def test_the_axe_is_dragged_close_over_the_floor():
    heights = [head("PM_Own_Hatchet_Drags", step * 0.05)[2] for step in range(8)]
    assert max(heights) < 35.0 and min(heights) > -12.0, heights


@pytest.mark.parametrize("name", ["Fist_Haymaker", "Fist_Swings_Right", "Fist_Swings_Left"])
def test_a_wild_blow_reaches_farther_than_it_was_wound_up(name):
    hand = "hand_l" if name.endswith("Left") else "hand_r"
    wound, lands = at_second(f"PM_Own_{name}", strike(name) * 0.5)[hand][0], at_second(f"PM_Own_{name}", strike(name))[hand][0]
    assert lands[1] - wound[1] > 40.0, (wound, lands)


def test_the_chain_bursts_when_the_arms_fly_apart():
    """The game breaks the chain at the second written in its code; there the hands must be on their way out."""
    second = float(LOOKS.read_text(encoding="utf-8-sig").split("ChainBurstsAtSeconds = ")[1].split("f;")[0])

    def apart(when):
        pose = at_second("PM_Own_Fist_Bursts", when)
        return own.size(own.less(pose["hand_r"][0], pose["hand_l"][0]))

    assert apart(second + 0.12) > apart(second - 0.12) + 40.0


@pytest.mark.parametrize(("before", "at", "after"), [
    ("PM_Own_Hatchet_Bends", 0.5, "PM_Own_Hatchet_Bent"),
    ("PM_Own_Hatchet_Bent", 0.6, "PM_Own_Hatchet_Splits"),
    ("PM_Own_Hatchet_Bent", 0.6, "PM_Own_Hatchet_Slants"),
])
def test_a_clip_goes_on_where_the_one_before_it_was(before, at, after):
    there, here = at_second(before, at), at_second(after, 0.0)
    apart = {bone: own.size(own.less(there[bone][0], here[bone][0])) for bone in ("pelvis", "head", "hand_r", "hand_l", "foot_l", "foot_r")}
    assert max(apart.values()) < 3.0, apart


def test_every_clip_here_is_made_for_these_two_weapons():
    assert all(name.startswith(("PM_Own_Hatchet_", "PM_Own_Fist_")) for name in close.CLIPS)
