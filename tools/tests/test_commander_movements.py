"""The Siege Commander's own movements (`tools/commander_movements.py`): each order is made with the whole body, and the barrel points where the shot goes."""
from __future__ import annotations

import pathlib
import re
import sys

import pytest

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parents[0]), str(HERE)]
import commander_movements as moves  # noqa: E402
import own_movements as own  # noqa: E402
import test_kneeling  # noqa: E402

ORDERS = [name for name, told in moves.CLIPS.items() if told["strike"] is not None]
CHARACTER = HERE.parents[1] / "game/Source/Cataclysm/Character"


@pytest.fixture(scope="module")
def body():
    return test_kneeling.body()


def poses(body, name, step=0.05):
    base, parents = body
    count = round(moves.CLIPS[name]["seconds"] / step)
    return [moves.pose(base, parents, name, k * moves.CLIPS[name]["seconds"] / count) for k in range(count + 1)]


def far(a, b):
    return own.size(own.less(a[0], b[0]))


@pytest.mark.parametrize("name", moves.CLIPS)
def test_each_begins_and_ends_as_he_stands(body, name):
    """The clip is laid over his standing one, so a jump at either end would be seen."""
    made, stands = poses(body, name), moves.pose(*body, "Commander_Stands", 0.0)
    for end in (made[0], made[-1]):
        assert max(far(end[bone], stands[bone]) for bone in stands) < 0.5


@pytest.mark.parametrize("name", ORDERS)
def test_an_order_is_given_with_the_whole_body(body, name):
    """The owner, 2026-12-24: not only the legs, or here the arm. Hips, chest, head and both hands go somewhere."""
    made = poses(body, name)
    for bone, least in (("pelvis", 5.0), ("spine_03", 6.0), ("head", 7.0), ("hand_l", 15.0), ("hand_r", 15.0)):
        assert max(far(one[bone], made[0][bone]) for one in made) > least, bone


@pytest.mark.parametrize("name", moves.CLIPS)
def test_a_foot_on_the_floor_does_not_slide_and_none_goes_into_it(body, name):
    made = poses(body, name, 1.0 / 60.0)
    for side in "lr":
        rest, slid = body[0][f"foot_{side}"][0][2], 0.0
        for one, then in zip(made, made[1:], strict=False):
            a, b = one[f"foot_{side}"][0], then[f"foot_{side}"][0]
            assert a[2] > rest - 0.5
            if max(a[2], b[2]) < rest + 0.8:
                slid += own.size((a[0] - b[0], a[1] - b[1], 0.0))
        assert slid < 1.5, (name, side)


def test_the_signal_goes_straight_up_and_the_pistol_straight_ahead(body):
    for name, way in (("Commander_Signal", moves.UP), ("Commander_Pistol", moves.AHEAD)):
        at = moves.pose(*body, name, moves.CLIPS[name]["strike"])
        assert own.dot(moves.barrel_of(at)[0], way) > 0.99
    # AND THE PISTOL IS STILL before it fires, so that the lane on the floor is the lane it aims along.
    aims = [moves.pose(*body, "Commander_Pistol", second)["hand_r"] for second in (0.65, 0.8, 1.0)]
    assert max(far(one, aims[0]) for one in aims) < 1.5


def test_the_sole_strikes_flat_and_far(body):
    at, rest = moves.pose(*body, "Commander_Kick", moves.CLIPS["Commander_Kick"]["strike"]), body[0]
    hip, foot = at["pelvis"][0], at["foot_r"][0]
    assert foot[1] - hip[1] > 65.0 and foot[2] - rest["foot_r"][0][2] > 50.0
    assert far(at["foot_l"], moves.pose(*body, "Commander_Kick", 0.0)["foot_l"]) < 0.5, "the leg he stands on"


def test_the_map_is_held_by_both_hands_and_torn_apart(body):
    def apart(second):
        at = moves.pose(*body, "Commander_Tears", second)
        return far(at["hand_l"], at["hand_r"])

    assert apart(1.0) < 20.0 < 60.0 < apart(1.15)


def test_the_game_waits_for_the_moments_the_movements_have():
    """The character's table of moments, the looks of the map and the clips are written in two places each."""
    text = (CHARACTER / "CataclysmSiegeCommanderCharacter.cpp").read_text(encoding="utf-8")
    for name in ORDERS:
        if name == "Commander_Tears":
            continue
        told = re.search(rf'\{{TEXT\("{name}"\), ([0-9.]+)f\}}', text)
        assert told and float(told.group(1)) == moves.CLIPS[name]["strike"], name
    looks = (CHARACTER / "CataclysmCommanderLooks.h").read_text(encoding="utf-8")
    assert float(re.search(r"MapTearsSeconds = ([0-9.]+)f", looks).group(1)) == moves.CLIPS["Commander_Tears"]["strike"]
