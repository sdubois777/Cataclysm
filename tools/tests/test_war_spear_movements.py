"""What the clips of War's Spear promise beside the rules every clip keeps (`tools/tests/test_own_movements.py`)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_war_spear as spear  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

#: From the right hand to the spear's point, and to its butt: the model is 244 cm long and held at 90 (`game/Data/WeaponMeshes.csv`).
POINT, BUTT = 154.0, -90.0
CLIPS = spear.CLIPS
REPO = Path(__file__).resolve().parents[2]


def at_second(name, second):
    base, parents = body()
    return own.pose(base, parents, CLIPS[f"PM_Own_Spear_{name}"]["keys"], second, BLADE)


def along(name, second, reach=POINT):
    pose = at_second(name, second)
    return own.add(pose["hand_r"][0], own.times(own.unit(own.turned(pose["hand_r"][1], BLADE)), reach))


def test_the_spear_is_held_where_these_clips_think_it_is():
    """Our own spear is held at its origin (2026-12-31), so its foot lies as far behind the hand as the clips count."""
    row = next(line for line in (REPO / "game" / "Data" / "WeaponMeshes.csv").read_text(encoding="utf-8").splitlines() if line.startswith("Weapon_Spear,"))
    assert [float(value) for value in row.split(",")[3:10]] == [1, 0, 0, 0, 0, 0, 0]
    made = (REPO / "tools" / "models" / "weapon_recipes_hafted.py").read_text(encoding="utf-8")
    # The spike of its iron foot: 5 cm under the place the foot is set at.
    assert BUTT == -90 and "(0.001, -5.0)], at=(0, 0, -85)" in made


@pytest.mark.parametrize("name", CLIPS)
def test_the_waist_is_never_twisted_more_than_a_waist_can_be(name):
    for frame in range(round(CLIPS[name]["seconds"] * 60) + 1):
        apart = own.between(CLIPS[name]["keys"], "chest_turn", frame / 60) - own.between(CLIPS[name]["keys"], "hips_turn", frame / 60)
        assert abs(apart) <= 65.0, f"{name}, picture {frame}: {apart:.0f} degrees"


@pytest.mark.parametrize("name", CLIPS)
def test_a_foot_that_carries_weight_stays_where_it_is(name):
    base, _ = body()
    short = name.removeprefix("PM_Own_Spear_")
    was = at_second(short, 0.0)
    for frame in range(1, round(CLIPS[name]["seconds"] * 60) + 1):
        now = at_second(short, frame / 60)
        for foot in ("foot_l", "foot_r"):
            if max(pose[foot][0][2] - base[foot][0][2] for pose in (was, now)) < 0.6:
                moved = own.size(own.less(now[foot][0], was[foot][0]))
                assert moved < 1.3, f"{name}, picture {frame}: {foot} slides {moved:.1f} cm in a sixtieth of a second"
        was = now


def test_the_point_stays_ahead_at_the_height_of_a_chest_while_the_stance_is_held():
    for second in (0.0, 0.4, 0.8, 1.2, 1.6):
        point, under = along("Behind", second), along("Behind", second, -25.0)
        assert point[1] > 150.0 and 95.0 < point[2] < 135.0, point
        armpit = at_second("Behind", second)["upperarm_r"][0]
        assert under[2] < armpit[2] and own.size(own.less(under, armpit)) < 40.0, "the shaft is not under the arm"


@pytest.mark.parametrize(("before", "at", "after"), [("Brace", 0.5, "Behind")])
def test_a_clip_goes_on_where_the_one_before_it_was(before, at, after):
    there, here = at_second(before, at), at_second(after, 0.0)
    assert max(own.size(own.less(there[bone][0], here[bone][0])) for bone in there) < 0.1


def test_the_point_is_in_the_floor_beside_the_boot_and_the_shaft_goes_round():
    for second in (0.28, 0.4, 0.52, 0.58):
        assert -25.0 < along("Twist", second)[2] < 0.0, (second, along("Twist", second))
    point, boot = along("Twist", 0.28), at_second("Twist", 0.28)["foot_r"][0]
    assert own.size(own.less((point[0], point[1], 0.0), (boot[0], boot[1], 0.0))) < 90.0, (point, boot)
    swung = own.size(own.less(along("Twist", 0.38, BUTT), along("Twist", 0.52, BUTT)))
    held = own.size(own.less(along("Twist", 0.38), along("Twist", 0.52)))
    assert swung > 40.0 and swung > 1.5 * held, (swung, held)
    assert along("Twist", 0.7)[2] > 15.0, "it is not torn free"


def test_the_spear_goes_once_round_overhead_and_then_down_upright():
    turned, was = 0.0, None
    for frame in range(round(0.14 * 60), round(0.47 * 60) + 1):
        pose = at_second("Fortress", frame / 60)
        way = own.unit(own.turned(pose["hand_r"][1], BLADE))
        assert pose["hand_r"][0][2] > pose["head"][0][2] and pose["hand_r"][0][2] > 170.0, frame
        if was:
            turned += abs(own.angle_about((0.0, 0.0, 1.0), was, way))
        was = way
    assert turned > 180.0, turned
    for second in (0.62, 0.9, 1.16):
        butt, point = along("Fortress", second, BUTT), along("Fortress", second)
        assert -12.0 < butt[2] < 4.0 and point[2] > 225.0, (second, butt, point)
        shoulder = at_second("Fortress", second)["upperarm_r"][0]
        shaft = along("Fortress", second, shoulder[2] - 84.0)
        assert own.size(own.less(shaft, shoulder)) < 32.0, "no shoulder against the shaft"


def test_the_load_goes_up_and_comes_down_ahead_as_the_body_on_it_is_seen_to():
    """`FCataclysmBodySlide` throws the carried body up and down in `HeaveSeconds`, and `SpearHoldsAheadCm` ahead."""
    header = (REPO / "game/Source/Cataclysm/Character/CataclysmBodySlide.h").read_text(encoding="utf-8")
    seconds = float(re.search(r"HeaveSeconds = ([\d.]+)f", header)[1])
    assert CLIPS["PM_Own_Spear_Heave"]["strike"] == pytest.approx(seconds)
    #: Where the shaft goes through a body that is carried 70 cm ahead and is 42 cm round.
    through = 112.0
    heights = {}
    for second in (0.0, seconds / 2, seconds):
        hand, point = at_second("Heave", second)["hand_r"][0], along("Heave", second)
        assert point[1] > through + 20.0 and abs(point[0]) < 45.0, (second, point)
        heights[second] = hand[2] + (point[2] - hand[2]) * (through - hand[1]) / (point[1] - hand[1])
    assert heights[seconds / 2] > heights[0.0] + 45.0 and heights[seconds] < 60.0, heights


def test_the_butt_drives_the_stake_in_and_then_the_right_boot_kicks():
    assert along("Stake", 0.25, BUTT)[2] > 40.0 and -4.0 < along("Stake", 0.36, BUTT)[2] < 14.0
    base, _ = body()
    boot = at_second("Stake", 0.58)["foot_r"][0]
    assert boot[1] - base["foot_r"][0][1] > 45.0 and boot[2] - base["foot_r"][0][2] > 25.0
