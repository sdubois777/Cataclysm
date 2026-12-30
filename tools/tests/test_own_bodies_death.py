"""The clips of Death's servants (`tools/own_bodies_death.py`), on the player's skeleton."""
import csv
import json
import math
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import own_bodies_death as dead  # noqa: E402
import own_movements as own  # noqa: E402

STRAIGHT = (0.0, 0.0, 0.0, 1.0)
#: The Bone Reaper is pulled up on its scythe joint after joint, the feet last.
COMES_OUT_UNTIL = {"AS_BoneReaper_Rises": 1.06, "AS_SkeletalMage_Rises": 0.62}
WALKS = sorted(name for name, clip in dead.CLIPS.items() if "walk" in clip)
FALLS = sorted(name for name, clip in dead.CLIPS.items() if "pieces" in clip)
KEYED = sorted(name for name, clip in dead.CLIPS.items() if "keys" in clip)
WHOLE = sorted(set(dead.CLIPS) - set(FALLS))


def body():
    """The player's skeleton at rest without its fingers, read out of the editor: where each bone is and how it is turned, and each bone's parent."""
    bones = json.loads((Path(__file__).parent / "player_skeleton_at_rest.json").read_text(encoding="utf-8"))
    base = {"root": ((0.0, 0.0, 0.0), STRAIGHT)} | {name: (tuple(bone["at"]), tuple(bone["turned"])) for name, bone in bones.items()}
    return base, {"root": None} | {name: bone["parent"] for name, bone in bones.items()}


BASE, PARENTS = body()


def pictures(name, rate=60):
    """Every picture of a clip, with its second."""
    for frame in range(round(dead.CLIPS[name]["seconds"] * rate) + 1):
        yield frame / rate, dead.pose(BASE, PARENTS, name, frame / rate)


@pytest.mark.parametrize(("servant", "clips"), [("BarrowGuard", {"Rises", "Waits", "Runs", "Strikes", "FallsApart", "Flinches"}),
                                              ("Husk", {"Rises", "Waits", "Lurches", "Strikes", "FallsApart", "Flinches"}),
                                              ("SkeletalMage", {"Rises", "Waits", "Walks", "Throws", "FallsApart", "Flinches"}),
                                              ("BoneReaper", {"Rises", "Waits", "Strides", "Strikes", "FallsApart", "Flinches"})])
def test_a_servant_has_its_six(servant, clips):
    # THE LAST TWO ARE THE EFFIGY'S, which has the Husk's body.
    assert {name.rsplit("_", 1)[1] for name in dead.CLIPS if f"_{servant}_" in name} - {"Offers", "Shoots"} == clips


@pytest.mark.parametrize("name", dead.CLIPS)
def test_a_clip_ends_on_a_thirtieth_of_a_second(name):
    """Unreal packs a clip in thirtieths and breaks off at any other end (`AnimCompressionTypes.cpp`, 2026-12-24, a clip of 0.25 seconds)."""
    frames = dead.CLIPS[name]["seconds"] * 30
    assert frames == pytest.approx(round(frames), abs=1e-6)


@pytest.mark.parametrize("name", WHOLE)
def test_no_limb_grows(name):
    for second, at in pictures(name):
        for bone, parent in PARENTS.items():
            if parent and bone != "pelvis":
                was, now = (dead.far(pose[bone][0], pose[parent][0]) for pose in (BASE, at))
                assert now == pytest.approx(was, abs=0.02), f"{name} at {second:.2f}: {bone}"


@pytest.mark.parametrize("name", WHOLE)
def test_no_knee_bends_backward_and_no_foot_is_out_of_the_legs_reach(name):
    for second, at in pictures(name):
        # FORWARD IS WHERE THE FRONT OF THE HIPS POINTS: that of a body lying on its face points at the floor.
        front = own.turned(own.after(at["pelvis"][1], own.back(BASE["pelvis"][1])), (0.0, 1.0, 0.0))
        for side in "lr":
            hip, knee, foot = (at[f"{bone}_{side}"][0] for bone in ("thigh", "calf", "foot"))
            out = own.across(own.less(knee, hip), own.unit(own.less(foot, hip)))
            bent = own.dot(out, front)
            assert bent > -0.2, f"{name} at {second:.2f}: the {side} knee bends backward by {-bent:.1f} cm"
            assert dead.far(hip, foot) < dead.far(hip, knee) + dead.far(knee, foot) - 0.01, f"{name} at {second:.2f}: the {side} leg is too short"


@pytest.mark.parametrize("name", WHOLE)
def test_no_ball_of_a_foot_is_under_the_floor_but_while_the_body_comes_out_of_it(name):
    for second, at in pictures(name):
        for side in "lr":
            low = at[f"ball_{side}"][0][2] - BASE[f"ball_{side}"][0][2]
            assert low > -0.5 or (name.endswith("_Rises") and second < COMES_OUT_UNTIL.get(name, 0.6)), f"{name} at {second:.2f}: {side} {low:.1f} cm"


def same(first, second, within):
    farthest = max(BASE, key=lambda bone: dead.far(first[bone][0], second[bone][0]))
    assert dead.far(first[farthest][0], second[farthest][0]) < within, farthest


@pytest.mark.parametrize("name", [name for name in dead.CLIPS if dead.CLIPS[name].get("loops")])
def test_the_end_of_a_loop_is_its_beginning(name):
    same(dead.pose(BASE, PARENTS, name, 0.0), dead.pose(BASE, PARENTS, name, dead.CLIPS[name]["seconds"]), 0.6)


@pytest.mark.parametrize("servant", sorted({clip["body"] for clip in dead.CLIPS.values()}))
def test_what_is_not_a_walk_goes_out_from_the_stance_and_back_to_it(servant):
    stance = dead.pose(BASE, PARENTS, f"AS_{servant}_Waits", 0.0)
    same(stance, dead.pose(BASE, PARENTS, f"AS_{servant}_Rises", dead.CLIPS[f"AS_{servant}_Rises"]["seconds"]), 0.1)
    strikes = f"AS_{servant}_{'Throws' if servant == 'SkeletalMage' else 'Strikes'}"
    for second in (0.0, dead.CLIPS[strikes]["seconds"]):
        same(stance, dead.pose(BASE, PARENTS, strikes, second), 0.1)
    same(stance, dead.pose(BASE, PARENTS, f"AS_{servant}_FallsApart", 0.0), 0.1)
    for second in (0.0, dead.CLIPS[f"AS_{servant}_Flinches"]["seconds"]):
        same(stance, dead.pose(BASE, PARENTS, f"AS_{servant}_Flinches", second), 0.1)


@pytest.mark.parametrize("servant", sorted(dead.HEIGHTS))
def test_a_flinch_throws_head_and_shoulders_aside_and_leaves_hips_and_legs(servant):
    """The game lays it over the trunk alone (`UCataclysmMinionBodyComponent::FlinchesFromBone`), so what moves below it would never be seen."""
    name, big = f"AS_{servant}_Flinches", dead.HEIGHTS[servant] / 180.0
    assert dead.CLIPS[name]["seconds"] == pytest.approx(8 / 30)
    first, struck, held, later = (dead.pose(BASE, PARENTS, name, second) for second in (0.0, 2 / 30, 0.11, 0.12))

    def went(bone):
        return [big * one for one in own.less(struck[bone][0], first[bone][0])]

    def shoulders(at):
        across = own.less(at["upperarm_l"][0], at["upperarm_r"][0])
        return math.degrees(math.atan2(across[1], across[0]))

    low, high = (32.0, 38.0) if servant == "BoneReaper" else (22.0, 28.0)
    assert low <= own.size(went("head")) <= high
    assert abs(went("head")[0]) > 2.0 * abs(went("head")[1]), "it goes back more than aside"
    assert dead.far(struck["head"][0], held["head"][0]) < 0.05
    assert 25.0 <= abs(shoulders(struck) - shoulders(first)) <= 31.0
    # THE FAR SHOULDER is the one on the side the head goes to.
    aside, other = ("l", "r") if went("head")[0] > 0.0 else ("r", "l")
    assert went(f"upperarm_{aside}")[2] < -5.0 < 2.0 < went(f"upperarm_{other}")[2]
    # ON ALL FOUR THAT ARM IS THE FREE ONE, or the one with the stone, and it comes after.
    assert dead.far(struck[f"hand_{aside}"][0], later[f"hand_{aside}"][0]) * big > 14.0
    for bone in ("pelvis", *(f"{part}_{side}" for part in ("thigh", "calf", "foot", "ball") for side in "lr")):
        assert dead.far(first[bone][0], struck[bone][0]) < 0.05, bone


@pytest.mark.parametrize("servant", sorted(dead.HEIGHTS))
def test_no_arm_jumps_in_a_flinch(servant):
    """AN ELBOW MAY LIE ON EITHER SIDE OF ITS LINE, and a hand that holds a thing goes over from one to the other at once. The game lays the turnings over a walk, and what the
    hand holds goes with them: the Bone Reaper's scythe jumped by a third of a right angle between two pictures (seen in a drawing of 2026-12-24)."""
    pictures = [own.local(dead.pose(BASE, PARENTS, f"AS_{servant}_Flinches", frame / 60.0), PARENTS) for frame in range(17)]
    for bone in (f"{part}_{side}" for part in ("upperarm", "lowerarm", "hand") for side in "lr"):
        for frame, (was, now) in enumerate(zip(pictures, pictures[1:], strict=False)):
            turns = math.degrees(2.0 * math.acos(min(1.0, abs(sum(a * b for a, b in zip(was[bone][1], now[bone][1], strict=True))))))
            assert turns < (22.0 if frame < 7 else 10.5), f"{bone} at {frame / 60.0:.2f}: {turns:.0f} degrees"


def test_the_mages_staff_stands_still_while_he_is_shaken_and_his_hand_stays_on_it():
    def grip(at, bone):
        return own.add(at[bone][0], own.turned(at[bone][1], dead.STAFF_GRIP))

    first = dead.pose(BASE, PARENTS, "AS_SkeletalMage_Flinches", 0.0)
    for frame in range(17):
        at = dead.pose(BASE, PARENTS, "AS_SkeletalMage_Flinches", frame / 60.0)
        assert dead.far(at[dead.WEAPON_BONE][0], first[dead.WEAPON_BONE][0]) < 0.05
        assert dead.far(grip(at, "hand_r"), grip(at, dead.WEAPON_BONE)) < 1.0


@pytest.mark.parametrize("name", WALKS)
def test_a_foot_on_the_floor_does_not_slide(name):
    """In the game the body goes forward with the pace of the clip. Where a foot stands is then the same place until it is lifted."""
    clip = dead.CLIPS[name]
    pace = dead.pace_of(clip["body"])
    falls, circle = dead.footfalls(clip["walk"], pace)
    assert circle == pytest.approx(clip["seconds"], abs=0.0006), "the clip is not one circle of its steps"
    for side, (down, stays) in falls.items():
        stood = []
        for step in range(9):
            second = down + stays * step / 8.0
            ball = dead.pose(BASE, PARENTS, name, second)[f"ball_{side}"][0]
            assert ball[2] == pytest.approx(BASE[f"ball_{side}"][0][2], abs=0.05)
            stood.append(ball[1] + pace * second)
        assert max(stood) - min(stood) < 0.1, f"{side}: {max(stood) - min(stood):.2f} cm"


@pytest.mark.parametrize("name", dead.CLIPS)
def test_no_foot_slides_over_the_floor(name):
    """`slides_of` is what the drawn sheets say, too. A body that falls apart has no feet to stand on."""
    if name not in FALLS:
        # A FAST WALK MAY SLIDE A LITTLE: 4.5 cm is about four pixels from the game's camera. Accepted by the coordinating session, 2026-12-23.
        assert max(dead.slides_of(BASE, PARENTS, name).values()) < (4.5 if name in WALKS else 3.0)


@pytest.mark.parametrize("name", WALKS)
def test_the_shoulders_turn_against_the_hips(name):
    left, right = (dead.pose(BASE, PARENTS, name, dead.footfalls(dead.CLIPS[name]["walk"], dead.pace_of(dead.CLIPS[name]["body"]))[0][side][0]) for side in "lr")
    # THE LEFT HIP IS FARTHER FORWARD when the left foot comes down, the left shoulder when the right one does.
    ahead = [[at[f"{bone}_l"][0][1] - at[f"{bone}_r"][0][1] for at in (left, right)] for bone in ("thigh", "upperarm")]
    assert ahead[0][0] > ahead[0][1], ahead
    # THE MAGE'S SHOULDERS STAY STILL, see its own test.
    assert ahead[1][0] < ahead[1][1] or dead.CLIPS[name]["walk"]["twists"][1] == 0.0, ahead


@pytest.mark.parametrize("name", WALKS)
def test_the_two_steps_of_a_walk_are_not_alike(name):
    left, right = dead.CLIPS[name]["walk"]["steps"]
    assert abs(left - right) > 0.055 * (left + right)


@pytest.mark.parametrize("name", [name for name in dead.CLIPS if name.endswith("_Waits")])
def test_the_dead_stand_still_and_a_part_that_moves_does_it_with_a_jolt(name):
    """More than half of the time nothing at all moves; the player's own stance never stops."""
    moves, last = [], None
    for _, at in pictures(name, 30):
        if last:
            moves.append(max(max(dead.far(at[bone][0], last[bone][0]) for bone in BASE),
                             own.size(own.less(own.turned(at["head"][1], dead.FORWARD), own.turned(last["head"][1], dead.FORWARD))) * 20.0))
        last = at
    still = sum(1 for one in moves if one < 0.01) / len(moves)
    assert 0.5 < still < 1.0, still


def test_the_guard_strikes_forward_of_itself_and_is_still_after_it():
    name = "AS_BarrowGuard_Strikes"
    strike = dead.CLIPS[name]["strike"]
    _, tip = dead.sword_of(dead.pose(BASE, PARENTS, name, strike))
    _, wound_up = dead.sword_of(dead.pose(BASE, PARENTS, name, 0.26))
    assert wound_up[2] > 190.0 and wound_up[1] < 0.0, wound_up
    # ITS REACH IN THE GAME IS 200 cm (`game/Data/MinionTypes.csv`), in the size of the player less.
    assert tip[1] > 200.0 * 180.0 / dead.HEIGHTS["BarrowGuard"] and 40.0 < tip[2] < 120.0, tip
    after = [dead.sword_of(dead.pose(BASE, PARENTS, name, second))[1] for second in (0.5, 0.6)]
    assert dead.far(*after) < 0.1


@pytest.mark.parametrize("name", ["AS_BarrowGuard_Waits", "AS_BarrowGuard_Runs"])
def test_the_stone_stays_before_the_guard(name):
    for second, at in pictures(name, 30):
        turns = dead.stone_turns(at, BASE)
        assert own.turned(turns, dead.STONE_LOOKS)[1] > 0.93, second
        assert own.turned(turns, dead.STONE_CROWN)[2] > 0.93, second


@pytest.mark.parametrize("name", [name for name in WHOLE if "_BarrowGuard_" in name])
def test_the_stone_never_goes_through_the_skull(name):
    """The skull with its helmet is a ball of 10.5 cm; the stone's inner side is 6.3 cm from the forearm."""
    for second, at in pictures(name):
        (place, turns), elbow, forearm = at["head"], at["lowerarm_l"][0], dead.stone_turns(at, BASE)
        skull = own.add(place, own.turned(turns, own.turned(own.back(BASE["head"][1]), (0.0, 2.2, 8.4))))
        looks, crown, along = (own.turned(forearm, way) for way in (dead.STONE_LOOKS, dead.STONE_CROWN, (1.0, 0.0, 0.0)))
        inner = own.add(own.times(own.add(elbow, at["hand_l"][0]), 0.5), own.times(looks, dead.STONE_BEFORE - dead.STONE_THICK / 2.0))
        x, y, z = (own.dot(own.less(skull, inner), way) for way in (along, crown, looks))
        away = (max(abs(x) - 29.0, 0.0), max(y - 44.0, -25.0 - y, 0.0), max(abs(z - dead.STONE_THICK / 2.0) - dead.STONE_THICK / 2.0, 0.0))
        assert own.size(away) > 10.5, f"{name} at {second:.2f}: {10.5 - own.size(away):.1f} cm deep"


@pytest.mark.parametrize("name", [name for name in WHOLE if "_BarrowGuard_" in name])
def test_the_stone_goes_through_none_of_the_guards_plates(name):
    """`barrow_guard_plates.json` holds the outermost points of the shoulder plates, the breastplate and the helmet as they were built on 2026-12-23, each in the
    space of the bones it hangs on, with the share of each bone."""
    plates = json.loads((Path(__file__).parent / "barrow_guard_plates.json").read_text(encoding="utf-8"))
    for second, at in pictures(name, 30):
        turns = dead.stone_turns(at, BASE)
        looks, crown, along = (own.turned(turns, way) for way in (dead.STONE_LOOKS, dead.STONE_CROWN, (1.0, 0.0, 0.0)))
        middle = own.add(own.times(own.add(at["lowerarm_l"][0], at["hand_l"][0]), 0.5), own.times(looks, dead.STONE_BEFORE))
        for plate, bones in plates.items():
            for number in range(len(next(iter(bones.values()))["points"])):
                point = (0.0, 0.0, 0.0)
                for bone, hangs in bones.items():
                    there = own.add(at[bone][0], own.turned(at[bone][1], hangs["points"][number]))
                    point = own.add(point, own.times(there, hangs["share"]))
                x, y, z = (own.dot(own.less(point, middle), way) for way in (along, crown, looks))
                away = max(abs(x) - 29.0, y - 38.0, -37.0 - y, abs(z) - dead.STONE_THICK / 2.0)
                assert away > 1.0, f"at {second:.2f}: the {plate} plate is {away:.1f} cm from the stone"


def test_the_lid_is_the_first_thing_out_of_the_floor_and_lies_flat():
    at = dead.pose(BASE, PARENTS, "AS_BarrowGuard_Rises", 0.0)
    assert max(place[2] for bone, (place, _) in at.items() if bone != "root") < 0.0
    assert max(corner[2] for corner in dead.shield_of(at, BASE)) < 0.0
    at = dead.pose(BASE, PARENTS, "AS_BarrowGuard_Rises", 0.2)
    assert own.turned(dead.stone_turns(at, BASE), dead.STONE_LOOKS)[2] > 0.98
    assert min(corner[2] for corner in dead.shield_of(at, BASE)) > at["head"][0][2]


@pytest.mark.parametrize("name", FALLS)
def test_a_body_comes_to_pieces_that_part_and_are_all_in_the_floor_at_the_end(name):
    clip = dead.CLIPS[name]
    # IT LIES FOR A SECOND, and is in the floor half a second later (the coordinating session, 2026-12-24).
    assert clip["seconds"] - clip["sinks_from"] == pytest.approx(0.5)
    lies = dead.pose(BASE, PARENTS, name, clip["sinks_from"] - 1.0)
    still = dead.pose(BASE, PARENTS, name, clip["sinks_from"])
    assert all(dead.far(lies[first][0], still[first][0]) < 6.0 for first in clip["pieces"])
    for first, piece in clip["pieces"].items():
        # THE STONE MAY STILL BE FALLING FLAT.
        assert lies[first][0][2] < piece["lies"] + 6.0, first
    parted = [first for first in clip["pieces"] if PARENTS.get(first, "root") != "root"
              and abs(dead.far(lies[first][0], lies[PARENTS[first]][0]) - dead.far(BASE[first][0], BASE[PARENTS[first]][0])) > 5.0]
    assert len(parted) >= len(clip["pieces"]) // 2, parted
    end = dead.pose(BASE, PARENTS, name, clip["seconds"])
    assert max(place[2] for bone, (place, _) in end.items() if bone != "root") < 0.0


@pytest.mark.parametrize("name", FALLS)
def test_a_piece_stays_whole(name):
    """Within one piece every bone keeps its distance from its parent."""
    clip = dead.CLIPS[name]
    for _, at in pictures(name, 30):
        for bone, parent in PARENTS.items():
            if parent and parent != "root" and bone not in clip["pieces"]:
                assert dead.far(at[bone][0], at[parent][0]) == pytest.approx(dead.far(BASE[bone][0], BASE[parent][0]), abs=0.05), bone


def test_what_is_seen_of_the_game_pace_is_the_pace_of_the_clip():
    assert dead.pace_of("BarrowGuard") * dead.HEIGHTS["BarrowGuard"] / 180.0 == pytest.approx(dead.WALKS_CM_PER_SECOND)
    assert math.isclose(sum(dead.GUARD_RUNS["steps"]) * dead.HEIGHTS["BarrowGuard"] / 180.0, 322.7, abs_tol=0.5)


def test_the_husks_claws_come_out_first_and_hold_the_floor_while_the_body_is_pulled_after_them():
    name = "AS_Husk_Rises"
    at = dead.pose(BASE, PARENTS, name, 0.1)
    assert at["hand_r"][0][2] > 0.0 > max(at["head"][0][2], at["hand_l"][0][2])
    # IT GETS UP FROM LYING: the hips and the skull are at one height while it is in the floor.
    assert abs(at["pelvis"][0][2] - at["neck_01"][0][2]) < 15.0
    for side, begins in (("r", 0.18), ("l", 0.27)):
        held = [dead.pose(BASE, PARENTS, name, begins + (0.48 - begins) * step / 8.0)[f"hand_{side}"][0] for step in range(9)]
        assert max(dead.far(one, held[0]) for one in held) < 1.0, side


def test_the_husk_climbs_over_the_edge_part_by_part():
    """The skull and the shoulders, then the hips, and the feet last: never the whole body at once."""
    def out(bones):
        return min(second for second, at in pictures("AS_Husk_Rises") if all(at[bone][0][2] > 0.0 for bone in bones))
    shoulders, hips, feet = out(("head", "upperarm_l", "upperarm_r")), out(("pelvis",)), out(("ball_l", "ball_r"))
    assert 0.3 <= shoulders <= 0.4, shoulders
    assert shoulders + 0.05 < hips < feet - 0.08 and feet == pytest.approx(0.55, abs=0.03), (shoulders, hips, feet)


def test_the_husk_falls_on_what_is_within_its_reach():
    """Its reach is 200 cm from middle to middle (`game/Data/MinionTypes.csv`); the enemy's body is about 34 cm deep from its middle."""
    claws = [dead.pose(BASE, PARENTS, "AS_Husk_Strikes", 0.5)[f"hand_{side}"][0] for side in "lr"]
    big = dead.HEIGHTS["Husk"] / 180.0
    # FROM THE WRIST to the tips of the fingers it is about 17 cm.
    assert min(claw[1] + 17.0 for claw in claws) * big > 200.0 - 34.0, claws


def staff(at):
    """The lower end of the Mage's staff, where the hand goes round it, and the light in its head."""
    place, faces = at[dead.WEAPON_BONE]
    grip = own.add(place, own.turned(faces, dead.STAFF_GRIP))
    return own.less(grip, own.times(own.unit(own.turned(faces, dead.SWORD)), dead.STAFF_BELOW)), grip, own.add(place, own.turned(faces, dead.STAFF_LIGHT))


@pytest.mark.parametrize("name", [name for name in WHOLE if "SkeletalMage" in name])
def test_the_mages_hand_never_leaves_the_staff(name):
    for second, at in pictures(name, 30):
        held = own.add(at["hand_r"][0], own.turned(at["hand_r"][1], dead.STAFF_GRIP))
        assert dead.far(held, staff(at)[1]) < 0.5, f"at {second:.2f}"


def test_the_mage_leans_on_a_staff_that_does_not_move():
    seen = [at for _, at in pictures("AS_SkeletalMage_Waits", 30)]
    first = staff(seen[0])
    assert abs(first[0][2]) < 0.5
    assert max(dead.far(one, other) for at in seen for one, other in zip(staff(at), first, strict=True)) < 0.1
    # HIS WEIGHT SLIPS ONTO IT ONCE: the whole chest drops.
    assert max(at["spine_05"][0][2] for at in seen) - min(at["spine_05"][0][2] for at in seen) > 6.0


def test_the_mage_sets_the_staff_down_once_in_two_steps_and_walks_past_it():
    name, pace, plant = "AS_SkeletalMage_Walks", dead.pace_of("SkeletalMage"), dead.MAGE_WALKS["staff"]
    where = [staff(dead.pose(BASE, PARENTS, name, plant["down"] + plant["stays"] * step / 8.0))[0] for step in range(9)]
    stood = [(foot[0], foot[1] + pace * plant["stays"] * step / 8.0) for step, foot in enumerate(where)]
    assert max(abs(foot[2]) for foot in where) < 0.1
    assert max(math.dist(one, stood[0]) for one in stood) < 0.1
    # AND IT IS OFF THE FLOOR while it is swung ahead, and never under it.
    heights = [staff(at)[0][2] for _, at in pictures(name)]
    assert max(heights) > 8.0 and min(heights) > -0.1


def test_the_mage_tears_the_staff_off_the_floor_and_thrusts_its_head_forward():
    name = "AS_SkeletalMage_Throws"
    pulls, back, thrown = (staff(dead.pose(BASE, PARENTS, name, second)) for second in (0.16, 0.5, dead.CLIPS[name]["strike"]))
    assert abs(pulls[0][2]) < 0.5 and back[0][2] > 30.0
    assert back[2][1] < -20.0 and thrown[2][1] > 120.0, (back, thrown)


def test_the_head_of_the_mages_staff_comes_out_first():
    first = {}
    for second, at in pictures("AS_SkeletalMage_Rises"):
        for what, height in (("light", staff(at)[2][2]), ("skull", at["head"][0][2]), ("hips", at["pelvis"][0][2]), ("feet", min(at["foot_l"][0][2], at["foot_r"][0][2]))):
            if height > 0.0:
                first.setdefault(what, second)
    assert first["light"] < first["skull"] - 0.04 and first["skull"] < first["hips"] - 0.1 and first["hips"] < first["feet"], first


def test_the_mages_staff_topples_beside_him():
    clip = dead.CLIPS["AS_SkeletalMage_FallsApart"]
    lies = dead.pose(BASE, PARENTS, "AS_SkeletalMage_FallsApart", clip["sinks_from"])
    foot, _, light = staff(lies)
    assert -6.0 < foot[2] < 14.0 and -6.0 < light[2] < 22.0, (foot, light)
    # BESIDE, NOT ACROSS: the whole of it is farther to the right than the hips.
    assert max(foot[0], light[0]) < lies["pelvis"][0][0] - 15.0, (foot, light)


#: The side of the scythe's blade, in the space of the hand: it is tilted by 40 degrees in its shaft.
SIDE_OF_THE_BLADE = (-0.0444, -0.8369, 0.5456)
#: From the right hand along the shaft to where the blade begins.
TO_THE_BLADE = 98.0


def scythe(at):
    """Where the blade of a picture begins and ends."""
    hand, turn = at[dead.WEAPON_BONE]
    root = own.add(own.add(hand, own.turned(turn, dead.GRIP)), own.times(own.turned(turn, dead.SHAFT), TO_THE_BLADE))
    return root, own.add(root, own.times(own.turned(turn, dead.BLADE), dead.BLADE_LONG))


@pytest.mark.parametrize("name", ["AS_BoneReaper_Waits", "AS_BoneReaper_Strides"])
def test_the_scythe_shows_its_flat_side_to_the_camera_above(name):
    for second, at in pictures(name, 30):
        assert abs(own.turned(at[dead.WEAPON_BONE][1], SIDE_OF_THE_BLADE)[2]) > 0.9, f"at {second:.2f}"


def test_the_blade_of_the_scythe_comes_out_first():
    first = {}
    for second, at in pictures("AS_BoneReaper_Rises"):
        for what, height in (("blade", scythe(at)[0][2]), ("skull", at["head"][0][2]), ("hips", at["pelvis"][0][2]), ("feet", min(at["foot_l"][0][2], at["foot_r"][0][2]))):
            if height > 0.0:
                first.setdefault(what, second)
    assert first["blade"] < first["skull"] - 0.15 and first["skull"] < first["hips"] - 0.1 and first["hips"] < first["feet"] - 0.05, first


def test_the_reaper_mows_from_right_to_left_at_the_height_of_the_belly_and_the_blade_is_at_the_enemy_at_the_blow():
    name = "AS_BoneReaper_Strikes"
    big = dead.HEIGHTS["BoneReaper"] / 180.0
    behind, blow, over = (scythe(dead.pose(BASE, PARENTS, name, second)) for second in (0.7, dead.CLIPS[name]["strike"], 1.0))
    assert behind[0][0] * big < -120.0 and over[0][0] * big > 120.0
    # The game measures its reach of 250 cm from middle to middle, and the enemy is about 35 cm to its front.
    # AND THE CAMERA ABOVE SEES THE BROAD SIDE OF THE BLADE. Flatter than this a wrist cannot lay it in the moment of the blow.
    for second in (0.75, dead.CLIPS[name]["strike"], 1.0):
        assert abs(own.turned(dead.pose(BASE, PARENTS, name, second)[dead.WEAPON_BONE][1], SIDE_OF_THE_BLADE)[2]) > 0.8, second
    assert 215.0 < blow[0][1] * big < 290.0 and blow[0][0] < 0.0 < blow[1][0]
    heights = [scythe(at)[0][2] * big for second, at in pictures(name) if 0.7 <= second <= 0.96]
    assert max(heights) - min(heights) < 15.0 and 105.0 < min(heights) and max(heights) < 130.0
    # ITS WEIGHT DRAWS IT ON, far round and down.
    after = scythe(dead.pose(BASE, PARENTS, name, 1.16))[0]
    assert after[0] * big > 180.0 and after[2] * big < 75.0


def test_the_reaper_waits_with_its_blade_on_the_floor_behind_it():
    root, tip = scythe(dead.pose(BASE, PARENTS, "AS_BoneReaper_Waits", 0.0))
    assert root[1] < -50.0 and 0.0 < root[2] < 20.0 and 0.0 < tip[2] < 20.0


@pytest.mark.parametrize("servant", sorted(dead.HEIGHTS))
def test_no_servant_stands_straight_while_it_waits(servant):
    for second, at in pictures(f"AS_{servant}_Waits", 10):
        up = own.unit(own.less(at["neck_01"][0], at["pelvis"][0]))
        assert up[2] < math.cos(math.radians(12.0)), f"at {second:.1f}"


def test_the_husk_shows_the_camera_above_its_skull_its_spine_and_its_hands():
    for second, at in pictures("AS_Husk_Lurches", 30):
        neck, hips = at["neck_01"][0], at["pelvis"][0]
        assert neck[1] > hips[1] + 25.0 and all(at[f"hand_{side}"][0][1] > neck[1] + 10.0 for side in "lr"), f"at {second:.2f}"


def arm_of(at, side):
    """One arm as a real one is seen: how far the forearm is rolled from where the elbow's pin leaves it, how far the wrist is bent, and how far the hand is still turned
    against the forearm, all in degrees. THE THREE PLACES of shoulder, elbow and wrist say how the pin lies; the bones' own turns say the rest."""
    upper, lower, hand = (f"{bone}_{side}" for bone in ("upperarm", "lowerarm", "hand"))
    along = own.unit(own.less(at[hand][0], at[lower][0]))
    was = own.unit(own.less(BASE[hand][0], BASE[lower][0]))
    pin = dead.hinge_of(BASE[upper][0], BASE[lower][0], BASE[hand][0])
    # THE RADIUS SAYS THE ROLL: the ulna goes with the elbow's pin (`hinge_the_elbow`).
    forearm, wrist = (own.after(at[bone][1], own.back(BASE[bone][1])) for bone in (f"lowerarm_twist_01_{side}", hand))
    points = own.turned(wrist, was)
    bend = math.degrees(math.atan2(own.size(own.cross(points, along)), own.dot(points, along)))
    level = own.after(own.from_to(points, along), wrist)
    straight = own.size(own.cross(own.less(at[lower][0], at[upper][0]), along)) < 2.0
    rolls = 0.0 if straight else own.angle_about(along, dead.hinge_of(*(at[bone][0] for bone in (upper, lower, hand))), own.turned(forearm, pin))
    return rolls, bend, abs(own.angle_about(along, own.turned(forearm, pin), own.turned(level, pin)))


@pytest.mark.parametrize("name", WHOLE)
def test_no_arm_does_what_a_real_one_cannot(name):
    """Real bones hang on these joints. A forearm rolls 85 degrees to a side, a wrist bends by about 80, and what is left between the two would tear them apart. WHAT IS
    STILL UNDER THE FLOOR IS SEEN BY NOBODY."""
    for second, at in pictures(name, 30):
        for side in "lr":
            if max(at[f"lowerarm_{side}"][0][2], at[f"hand_{side}"][0][2]) > 0.0:
                rolls, bend, torn = arm_of(at, side)
                assert abs(rolls) < 86.0 and bend < 81.0 and torn < 30.0, f"at {second:.2f}: {side}: rolled {rolls:.0f}, bent {bend:.0f}, torn {torn:.0f}"


@pytest.mark.parametrize("name", [name for name in WHOLE if "_BoneReaper_" in name])
def test_the_reapers_hands_are_on_the_shaft(name):
    held = 0
    for second, at in pictures(name, 30):
        place, faces = at[dead.WEAPON_BONE]
        grip, shaft = own.add(place, own.turned(faces, dead.GRIP)), own.unit(own.turned(faces, dead.SHAFT))
        # UNDER THE FLOOR ITS HAND IS NOT SEEN.
        if at["lowerarm_r"][0][2] > 0.0:
            assert dead.far(own.add(at["hand_r"][0], own.turned(at["hand_r"][1], dead.GRIP)), grip) < 2.5, f"at {second:.2f}"
        if 0.47 < second < 1.32 and name.endswith("_Strikes"):
            left = own.less(own.add(at["hand_l"][0], own.turned(at["hand_l"][1], own.times(dead.GRIP, -1.0))), grip)
            assert own.size(own.across(left, shaft)) < 2.5, f"the left one at {second:.2f}"
            held += 1
    assert held > 20 or not name.endswith("_Strikes")


@pytest.mark.parametrize("name", sorted(dead.SWUNG))
def test_a_stored_arm_covers_its_clip_and_ends_in_the_stance(name):
    clip = dead.CLIPS[name]
    arm = dead.SWUNG[name]["r"]
    assert len(arm["fingers"]) == len(arm["elbow"])
    assert arm["from"] + arm["every"] * (len(arm["fingers"]) - 1) == pytest.approx(clip["seconds"])
    same(dead.pose(BASE, PARENTS, f"AS_{clip['body']}_Waits", 0.0), dead.pose(BASE, PARENTS, name, clip["seconds"]), 0.1)


def test_the_reaper_stands_still_before_it_mows():
    far = [scythe(dead.pose(BASE, PARENTS, "AS_BoneReaper_Strikes", second))[0] for second in (0.55, 0.65, 0.75)]
    assert max(dead.far(one, other) for one in far for other in far) < 16.0


# --------------------------------------------------------------------------------------------------------------------
# The rows of the game's table
# --------------------------------------------------------------------------------------------------------------------
REPOSITORY = Path(__file__).resolve().parents[2]
WALKING = {"BarrowGuard": "Runs", "Husk": "Lurches", "BoneReaper": "Strides", "SkeletalMage": "Walks"}


def row_of(servant):
    """What `CataclysmMinionBodiesDeath.cpp` says about one servant."""
    text = (REPOSITORY / "game/Source/Cataclysm/AbilitySystem/CataclysmMinionBodiesDeath.cpp").read_text(encoding="utf-8")
    rows = [row for row in text.split("{.TypeName = TEXT(\"")[1:] if row.startswith(f"{servant}\")")]
    assert len(rows) == 1, f"{servant} has {len(rows)} rows"
    return rows[0]


def number(row, field):
    return float(re.search(rf"\.{field} = ([\d.]+)f", row).group(1))


@pytest.mark.parametrize("servant", sorted(dead.HEIGHTS))
def test_the_games_row_says_what_the_clips_were_made_for(servant):
    row = row_of(servant)
    named = dict(re.findall(r"\.(\w+) = CATACLYSM_SERVANT_CLIP\(\"(\w+)\"\)", row))
    strikes = "Throws" if servant == "SkeletalMage" else "Strikes"
    assert named == {"Rises": f"{servant}_Rises", "Waits": f"{servant}_Waits", "Walks": f"{servant}_{WALKING[servant]}",
                     "Strikes": f"{servant}_{strikes}", "FallsApart": f"{servant}_FallsApart", "Flinches": f"{servant}_Flinches"}
    assert all(f"AS_{name}" in dead.CLIPS for name in named.values())
    assert f'.Skeletal = CATACLYSM_SERVANT("{servant}")' in row
    assert number(row, "SkeletalSize") == dead.HEIGHTS[servant]
    assert number(row, "EndSeconds") == pytest.approx(dead.CLIPS[f"AS_{servant}_FallsApart"]["seconds"])


def test_the_feet_of_all_four_keep_to_the_floor_at_the_games_own_pace():
    with open(REPOSITORY / "game/Data/MinionTypes.csv", encoding="utf-8-sig", newline="") as file:
        pace = {row[0]: float(row[8]) * 100.0 for row in csv.reader(file) if row[0] in dead.HEIGHTS}
    text = (REPOSITORY / "game/Source/Cataclysm/AbilitySystem/CataclysmMinionBodiesDeath.cpp").read_text(encoding="utf-8")
    said = float(re.search(r"FeetCmPerSecond = ([\d.]+)f", text).group(1))
    assert pace == pytest.approx(dict.fromkeys(dead.HEIGHTS, said))
    assert all(row_of(servant).count(".WalkMadeCmPerSecond = FeetCmPerSecond") == 1 for servant in dead.HEIGHTS)


def test_the_mages_bolt_leaves_his_open_mouth():
    said = re.search(r"\.ThrowsFrom = FVector\((-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\)", row_of("SkeletalMage"))
    forward, across, up = map(float, said.groups())
    place, faces = dead.pose(BASE, PARENTS, "AS_SkeletalMage_Throws", dead.CLIPS["AS_SkeletalMage_Throws"]["strike"])["head"]
    mouth = own.add(place, own.turned(faces, dead.MOUTH))
    size = dead.HEIGHTS["SkeletalMage"] / 180.0
    assert dead.far((-across, forward, up), tuple(size * one for one in mouth)) < 2.0


def test_the_effigy_is_the_husks_body_with_its_arms_open():
    """It rises and falls apart as a Husk does, never walks, and holds the crossbow in a shut right hand."""
    row = row_of("Effigy")
    assert dict(re.findall(r"\.(\w+) = CATACLYSM_SERVANT_CLIP\(\"(\w+)\"\)", row)) == {
        "Rises": "Husk_Rises", "Waits": "Husk_Offers", "Strikes": "Husk_Shoots", "FallsApart": "Husk_FallsApart", "Flinches": "Husk_Flinches"}
    assert number(row, "SkeletalSize") == dead.HEIGHTS["Husk"]
    for second in (0.0, 0.7, 1.5, 2.4):
        at = dead.pose(BASE, PARENTS, "AS_Husk_Offers", second)
        assert at["hand_l"][0][0] - at["hand_r"][0][0] > 100.0
    ends = [dead.pose(BASE, PARENTS, name, second) for name, second in (("AS_Husk_Offers", 0.0), ("AS_Husk_Offers", 2.4), ("AS_Husk_Shoots", 0.0), ("AS_Husk_Shoots", 0.9))]
    for one in ends[1:]:
        same(ends[0], one, 0.1)
    shoots = dead.pose(BASE, PARENTS, "AS_Husk_Shoots", 0.4)
    assert shoots["hand_r"][0][1] > shoots["spine_05"][0][1] + 35.0
