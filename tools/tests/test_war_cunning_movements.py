"""What the clips of War's Dagger and Whip promise beside the rules every clip keeps (`tools/tests/test_own_movements.py`)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_war_cunning as cunning  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

CLIPS = own.every_clip()


def at_second(name, second):
    base, parents = body()
    return own.pose(base, parents, CLIPS[f"PM_Own_{name}"]["keys"], second, BLADE)


def strike(name):
    return CLIPS[f"PM_Own_{name}"]["strike"]


def bone(name, which, second=None):
    """Where a bone is as the clip strikes. Y is ahead, Z is up."""
    return at_second(name, strike(name) if second is None else second)[which][0]


def test_the_pot_is_smashed_at_the_own_boots_and_the_arm_goes_over_the_mouth():
    assert bone("Dagger_Smash", "hand_l")[2] < 75.0
    covers, head = bone("Dagger_Smash", "hand_l", 0.6), bone("Dagger_Smash", "head", 0.6)
    assert abs(covers[2] - head[2]) < 25.0 and covers[1] > head[1], (covers, head)


def test_the_two_pegs_of_the_wire_are_set_far_apart_and_low():
    first, second = bone("Dagger_Wire", "hand_l", 0.27), bone("Dagger_Wire", "hand_r")
    assert first[0] - second[0] > 80.0 and max(first[2], second[2]) < 45.0, (first, second)


def test_while_the_cuts_run_no_blow_is_struck_upright():
    stands = bone("Dagger_Ducks", "head", 0.0)
    assert bone("Dagger_Ducks", "head")[2] < stands[2] - 45.0, "it does not duck"
    assert bone("Dagger_Leans", "head", 0.13)[1] < stands[1] - 25.0, "it does not lean back"
    assert bone("Dagger_Sidesteps", "head")[0] > stands[0] + 12.0, "it does not step aside"


def test_vanishing_trap_arrives_with_a_hand_on_the_floor():
    assert bone("Dagger_Slides", "hand_l")[2] < 15.0 and bone("Dagger_Slides", "foot_l")[1] > 25.0


def test_the_lash_is_ripped_down_to_the_hip_after_the_crack():
    lands, ripped = bone("Whip_Flays", "hand_r"), bone("Whip_Flays", "hand_r", 0.76)
    assert lands[1] - ripped[1] > 70.0 and ripped[2] < lands[2] - 25.0, (lands, ripped)


def test_the_storm_turns_as_fast_at_first_as_it_goes_on():
    """A TURN IS HALF A SECOND, the skill's own beat, from the strike on, and the second clip begins where the first one is."""
    begins, goes_on = CLIPS["PM_Own_Whip_Storm_Begin"], CLIPS["PM_Own_Whip_Storm"]
    assert begins["keys"][-1]["spins"] / (begins["seconds"] - begins["strike"]) == pytest.approx(720.0)
    assert goes_on["keys"][-1]["spins"] / goes_on["seconds"] == pytest.approx(720.0)


def test_it_hangs_from_the_lash_with_both_boots_ahead():
    pose = at_second("Whip_Swings", 0.18)
    assert min(pose[foot][0][1] for foot in ("foot_l", "foot_r")) > pose["head"][0][1] + 40.0
    assert min(pose[hand][0][2] for hand in ("hand_l", "hand_r")) > 120.0


def test_the_swing_ends_as_the_landing_strikes():
    there, here = at_second("Whip_Swings", 0.3), at_second("Whip_Lands", strike("Whip_Lands"))
    assert max(own.size(own.less(there[each][0], here[each][0])) for each in ("pelvis", "head", "hand_r", "hand_l", "foot_l", "foot_r")) < 3.0


def test_every_clip_here_is_made_for_these_two_weapons():
    assert len(cunning.CLIPS) == 18 and all(name.startswith(("PM_Own_Dagger_", "PM_Own_Whip_")) for name in cunning.CLIPS)
