"""Death's own clips (`tools/own_movements_death.py`, `own_movements_death_2.py` and `own_movements_death_3.py`), on the body of straight limbs that `test_own_movements.py` bends.

WHAT HOLDS FOR EVERY CLIP is tested there, Death's included; here stands what only these have to do."""
from __future__ import annotations

import math
import pathlib
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_death as death  # noqa: E402
import own_movements_death_2 as second_file  # noqa: E402
import own_movements_death_3 as third_file  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

CLIPS = {**death.CLIPS, **second_file.CLIPS, **third_file.CLIPS}


def frames(name):
    clip = CLIPS[name]
    base, parents = body()
    for frame in range(round(clip["seconds"] * 60) + 1):
        yield frame / 60, own.pose(base, parents, clip["keys"], frame / 60, BLADE)


@pytest.mark.parametrize("name", CLIPS)
def test_a_clip_strikes_within_its_time_and_ends_with_its_last_key(name):
    clip = CLIPS[name]
    assert clip["keys"][-1]["at"] == clip["seconds"] and (clip["strike"] is None or 0 < clip["strike"] < clip["seconds"])
    times = [key["at"] for key in clip["keys"]]
    assert times == sorted(set(times))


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


@pytest.mark.parametrize(("name", "second", "low", "high"), [
    # WHERE THE GREATSWORD'S POINT IS: planted for Barrow Guard, in the floor on its way round for Wailing Host, hanging free above it for Gravebell.
    ("PM_Own_Greatsword_Barrow", 0.5, -40.0, -10.0), ("PM_Own_Greatsword_Drag", 0.2, -20.0, 0.0), ("PM_Own_Greatsword_Drag", 0.36, -20.0, 0.0),
    ("PM_Own_Greatsword_Toll", 0.18, 1.0, 20.0), ("PM_Own_Greatsword_Toll", 0.62, 60.0, 110.0)])
def test_the_greatswords_point_is_where_it_belongs(name, second, low, high):
    hand, blade = (own.between(CLIPS[name]["keys"], what, second) for what in ("hand_r", "blade"))
    height = hand[2] + second_file.SWORD_POINT_CM * own.unit(blade)[2]
    assert low <= height <= high, f"{height:.1f} cm"


def test_requiem_sings_with_the_head_back_and_then_sinks():
    """The wave goes out with the breath: the chest leans back at the blow and not yet a fifth of a second before it."""
    keys, strike = CLIPS["PM_Own_Wand_Requiem"]["keys"], CLIPS["PM_Own_Wand_Requiem"]["strike"]
    assert own.between(keys, "lean", strike) < -20.0 and own.between(keys, "lean", strike - 0.2) > 0.0
    assert own.between(keys, "pelvis", 1.5)[2] < -45.0


def test_bone_choir_is_bowed_at_its_burst_and_sings_with_the_head_back_as_the_mages_rise():
    keys, strike = CLIPS["PM_Own_Staff_Choir"]["keys"], CLIPS["PM_Own_Staff_Choir"]["strike"]
    assert own.between(keys, "lean", strike) > 28.0 and own.between(keys, "lean", strike + 0.6) < -12.0
    rest, bowed, sings = (own.between(keys, "hand_l" if side == "l" else "hand_r", second)[2] for side, second in (("r", 0.0), ("r", strike), ("l", strike + 0.6)))
    assert bowed < rest and sings > 165.0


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
