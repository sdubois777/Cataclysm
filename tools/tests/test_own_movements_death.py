"""Death's own clips (`tools/own_movements_death.py`, and its files 2 to 5), on the body of straight limbs that `test_own_movements.py` bends.

WHAT HOLDS FOR EVERY CLIP is tested there, Death's included; here stands what only these have to do."""
from __future__ import annotations

import math
import pathlib
import re
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import own_movements as own  # noqa: E402
import own_movements_death as death  # noqa: E402
import own_movements_death_2 as second_file  # noqa: E402
import own_movements_death_3 as third_file  # noqa: E402
import own_movements_death_4 as fourth_file  # noqa: E402
import own_movements_death_5 as fifth_file  # noqa: E402
from test_own_movements import BLADE, body  # noqa: E402

CLIPS = {**death.CLIPS, **second_file.CLIPS, **third_file.CLIPS, **fourth_file.CLIPS, **fifth_file.CLIPS}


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


def pointing(name, second):
    return own.unit(own.between(CLIPS[name]["keys"], "blade", second))


def test_death_warrants_point_is_drawn_through_the_floor_from_one_side_to_the_other():
    """HOW DEEP THE POINT IS depends on the sword's length and is looked at in pictures; here, that it points down all the way and the hand goes across."""
    keys, strike = CLIPS["PM_Own_Sword_Scratch"]["keys"], CLIPS["PM_Own_Sword_Scratch"]["strike"]
    assert all(pointing("PM_Own_Sword_Scratch", 0.24 + part * (strike - 0.24) / 8)[2] < -0.7 for part in range(9))
    assert own.between(keys, "hand_r", 0.24)[0] - own.between(keys, "hand_r", strike)[0] > 45.0
    assert abs(own.between(keys, "hand_r", 0.24)[2] - own.between(keys, "hand_r", strike)[2]) < 3.0


def test_grave_mouths_foot_presses_the_staff_in_and_both_arms_lever_it():
    keys, strike = CLIPS["PM_Own_Staff_Spade"]["keys"], CLIPS["PM_Own_Staff_Spade"]["strike"]
    assert pointing("PM_Own_Staff_Spade", 0.32)[2] < -0.95, "it is set upright first"
    pressed = [own.between(keys, what, 0.32)[2] - own.between(keys, what, 0.48)[2] for what in ("hand_r", "foot_r")]
    assert pressed[0] > 18.0 and pressed[1] > 18.0, "the foot goes down with the staff"
    assert pointing("PM_Own_Staff_Spade", strike)[1] > 0.6 and own.between(keys, "on_shaft", strike) == 1.0


def test_grasping_dead_reaches_the_floor_and_the_hand_goes_up_with_the_arms():
    keys, strike = CLIPS["PM_Own_Staff_Grasp"]["keys"], CLIPS["PM_Own_Staff_Grasp"]["strike"]
    assert own.between(keys, "hand_l", strike - 0.06)[2] < 10.0 < 25.0 < own.between(keys, "hand_l", strike)[2] < own.between(keys, "hand_l", strike + 0.16)[2]


def test_wraithwalks_feet_never_touch_the_floor_while_it_drifts():
    base, _ = body()
    for second, at in frames("PM_Own_Staff_Drift"):
        assert all(at[foot][0][2] - base[foot][0][2] > 5.0 for foot in ("foot_l", "foot_r")), second


def test_the_dance_cuts_from_the_right_and_from_the_left_in_turn():
    """One cut ends where the other begins, or the arm would jump from arrival to arrival."""
    right, left = (CLIPS[f"PM_Own_Sword_Dance_{side}"] for side in ("Right", "Left"))
    for ends, begins in ((right, left), (left, right)):
        there, here = own.between(ends["keys"], "hand_r", ends["seconds"]), own.between(begins["keys"], "hand_r", 0.0)
        assert math.dist(there, here) < 15.0, (there, here)
    assert pointing("PM_Own_Sword_Dance_Right", 0.0)[0] < -0.5 and pointing("PM_Own_Sword_Dance_Left", 0.0)[0] > 0.5


def test_the_skeleton_holds_the_users_free_hand_through_both_cuts_and_glides_nowhere():
    """Its clip is played beside the user's, picture for picture (`FCataclysmDeathBones::Leads`), and drawn `Taller` times as large."""
    header = (pathlib.Path(__file__).resolve().parents[2] / "game/Source/Cataclysm/AbilitySystem/CataclysmDeathBones.h").read_text(encoding="utf-8")
    said = {name: float(number) for name, number in re.findall(r"constexpr float (\w+) = ([\d.]+)f;", header)}
    each = said["EachCutSeconds"]
    assert said["Taller"] == third_file.TALLER and CLIPS["PM_Own_Sword_Partner"]["seconds"] == pytest.approx(2 * each)
    its = {round(second * 60): at for second, at in frames("PM_Own_Sword_Partner")}
    base, _ = body()
    for late, side in ((0, "Right"), (round(each * 60), "Left")):
        assert CLIPS[f"PM_Own_Sword_Dance_{side}"]["seconds"] == pytest.approx(each)
        for second, at in frames(f"PM_Own_Sword_Dance_{side}"):
            there = own.times(its[late + round(second * 60)]["hand_r"][0], third_file.TALLER)
            # THE TEST'S BODY has straight limbs of round lengths, so its arms do not reach every place to the centimetre.
            assert math.dist(there, at["hand_l"][0]) < 14.0, (side, second, there, at["hand_l"][0])
    for number, at in its.items():
        assert all(at[foot][0][2] - base[foot][0][2] > 8.0 for foot in ("foot_l", "foot_r")), number
        middle = [third_file.TALLER * at["pelvis"][0][axis] for axis in (0, 1)]
        assert middle[0] > 45.0 and math.hypot(*middle) > 70.0, f"picture {number}: it stands in the user or before the enemy, at {middle}"
    first, last = its[0], its[len(its) - 1]
    assert all(math.dist(first[bone][0], last[bone][0]) < 4.0 for bone in base), "it jumps where its clip begins again"


def test_mercy_stroke_measures_and_lifts_high_before_it_falls():
    keys, strike = CLIPS["PM_Own_Sword_Mercy"]["keys"], CLIPS["PM_Own_Sword_Mercy"]["strike"]
    assert own.between(keys, "hand_l", 0.4)[1] > 60.0 and own.between(keys, "hand_r", 0.62)[2] > 180.0
    assert pointing("PM_Own_Sword_Mercy", 0.62)[2] > 0.9 and pointing("PM_Own_Sword_Mercy", strike)[1] > 0.9


def test_gravetouchs_palm_stays_on_the_chest_and_the_weight_follows_it():
    """The hand is as far out as the blow and stays there, and only then does the body come after it."""
    keys, strike = CLIPS["PM_Own_Fist_Lay"]["keys"], CLIPS["PM_Own_Fist_Lay"]["strike"]
    assert min(own.between(keys, "hand_r", strike + late)[1] for late in (0.0, 0.1, 0.2, 0.26)) > 85.0
    assert own.between(keys, "pelvis", strike + 0.24)[1] - own.between(keys, "pelvis", strike)[1] > 5.0
    assert own.between(keys, "lean", strike + 0.24) - own.between(keys, "lean", strike) > 8.0


def test_quietus_hand_sinks_before_the_face_and_shuts_as_it_strikes():
    keys, strike = CLIPS["PM_Own_Fist_Quiet"]["keys"], CLIPS["PM_Own_Fist_Quiet"]["strike"]
    heights = [own.between(keys, "hand_r", second)[2] for second in (0.3, 0.45, 0.6, 0.76, strike)]
    assert heights == sorted(heights, reverse=True) and heights[0] > 168.0 and heights[-1] < 115.0


def test_the_whips_skills_haul_after_their_blow():
    """Soul Lash and Gallows Chain drag what they caught: both hands are at the grip and go back with the hips."""
    for name in ("PM_Own_Whip_Rib", "PM_Own_Whip_Heave"):
        keys, strike = CLIPS[name]["keys"], CLIPS[name]["strike"]
        assert own.between(keys, "hand_r", strike)[1] - own.between(keys, "hand_r", strike + 0.28)[1] > 55.0, name
        assert own.between(keys, "pelvis", strike)[1] - own.between(keys, "pelvis", strike + 0.28)[1] > 25.0, name


def test_last_toll_is_on_both_knees_as_the_noose_shuts():
    keys, strike = CLIPS["PM_Own_Whip_Toll"]["keys"], CLIPS["PM_Own_Whip_Toll"]["strike"]
    assert own.between(keys, "pelvis", strike)[2] <= -50.0 and own.between(keys, "spins", strike) == 360.0 and own.between(keys, "pelvis", 0.36)[2] > 0.0


def test_the_rider_sits_over_the_saddle_and_the_ride_ends_where_it_began():
    """THE SADDLE IS 105 cm over the floor (`tools/models`, the horse): the hips stay over it and the feet stay off the floor for a whole stride."""
    for _, at in frames("PM_Own_Spear_Ride"):
        assert at["pelvis"][0][2] > 105.0 and min(at["foot_l"][0][2], at["foot_r"][0][2]) > 40.0
    ride, mount, drop = (CLIPS[f"PM_Own_Spear_{name}"]["keys"] for name in ("Ride", "Mount", "Dismount"))
    names = [name for name in ride[0] if name != "at"]
    assert all(ride[0][name] == ride[-1][name] == mount[-1][name] == drop[0][name] for name in names)


def test_none_spared_turns_only_what_is_over_the_hips():
    """The bolts go for a second and a half from its first; until then no foot moves."""
    clip = CLIPS["PM_Own_Bow_Spare"]
    for side in "lr":
        places = {own.between(clip["keys"], f"foot_{side}", clip["strike"] + part * 0.1) for part in range(16)}
        assert len(places) == 1
    turns = [own.between(clip["keys"], "chest_turn", clip["strike"] + part * 0.1) for part in range(16)]
    assert min(turns) < -30.0 and max(turns) > 65.0


def test_the_reaping_arc_leans_back_against_its_weight():
    clip = CLIPS["PM_Own_Spear_Reap"]
    assert own.between(clip["keys"], "lean", clip["strike"]) < 0.0 and own.between(clip["keys"], "blade", 0.45)[0] < -0.9 and own.between(clip["keys"], "blade", 0.94)[0] > 0.9
