"""The clips of Death's servants (`tools/own_bodies_death.py`), on a body of straight limbs in the measures of the player's skeleton."""
import csv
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
COMES_OUT_UNTIL = {"AS_BoneReaper_Rises": 1.06}
WALKS = sorted(name for name, clip in dead.CLIPS.items() if "walk" in clip)
FALLS = sorted(name for name, clip in dead.CLIPS.items() if "pieces" in clip)
KEYED = sorted(name for name, clip in dead.CLIPS.items() if "keys" in clip)
WHOLE = sorted(set(dead.CLIPS) - set(FALLS))


def body():
    """The rest pose: arms half out, and each bone's parent. The left forearm lies along (1, 0, 0) of its own, as the skeleton has it."""
    places = {"root": (0, 0, 0), "pelvis": (0, 2.3, 95.9), "neck_01": (0, -1.6, 152.8), "head": (0, 0.7, 162.6)}
    parents = {"root": None, "pelvis": "root", "neck_01": "spine_05", "head": "neck_01"}
    for n, bone in enumerate(own.SPINE):
        places[bone] = (0, 2, 99.6 + 10.4 * n)
        parents[bone] = own.SPINE[n - 1] if n else "pelvis"
    for side, x in (("l", 1), ("r", -1)):
        for bone, place, parent in (("clavicle", (1.4, -1.7, 146.3), "spine_05"), ("upperarm", (19, -2.6, 143.6), "clavicle"),
                                    ("lowerarm", (35, -1.9, 120.9), "upperarm"), ("hand", (47.8, 15.7, 104.5), "lowerarm"),
                                    ("thigh", (10, 2.5, 93.5), "pelvis"), ("calf", (12.3, 4.6, 50.3), "thigh"), ("foot", (14.1, -1, 8.2), "calf"),
                                    ("ball", (15.8, 13.9, 0.8), "foot")):
            places[f"{bone}_{side}"] = (x * place[0], place[1], place[2])
            parents[f"{bone}_{side}"] = parent if parent in ("spine_05", "pelvis") else f"{parent}_{side}"
    base = {bone: (tuple(map(float, place)), STRAIGHT) for bone, place in places.items()}
    along = own.less(base["hand_l"][0], base["lowerarm_l"][0])
    base["lowerarm_l"] = (base["lowerarm_l"][0], own.from_to((1.0, 0.0, 0.0), along))
    return base, parents


BASE, PARENTS = body()


def pictures(name, rate=60):
    """Every picture of a clip, with its second."""
    for frame in range(round(dead.CLIPS[name]["seconds"] * rate) + 1):
        yield frame / rate, dead.pose(BASE, PARENTS, name, frame / rate)


@pytest.mark.parametrize(("servant", "clips"), [("BarrowGuard", {"Rises", "Waits", "Runs", "Strikes", "FallsApart"}), ("Husk", {"Rises", "Waits", "Lurches", "Strikes", "FallsApart"}),
                                              ("SkeletalMage", {"Rises", "Waits", "Walks", "Throws", "FallsApart"}),
                                              ("BoneReaper", {"Rises", "Waits", "Strides", "Strikes", "FallsApart"})])
def test_a_servant_has_its_five(servant, clips):
    assert {name.rsplit("_", 1)[1] for name in dead.CLIPS if f"_{servant}_" in name} == clips


@pytest.mark.parametrize("name", dead.CLIPS)
def test_a_clip_ends_on_a_thirtieth_of_a_second(name):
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
        turns = at["lowerarm_l"][1]
        assert own.turned(turns, dead.STONE_LOOKS)[1] > 0.93, second
        assert own.turned(turns, dead.STONE_CROWN)[2] > 0.93, second


@pytest.mark.parametrize("name", [name for name in WHOLE if "_BarrowGuard_" in name])
def test_the_stone_never_goes_through_the_skull(name):
    """The skull with its helmet is a ball of 10.5 cm; the stone is 6 cm thick and its inner side 4.8 cm from the forearm."""
    for second, at in pictures(name):
        (place, turns), (elbow, forearm) = at["head"], at["lowerarm_l"]
        skull = own.add(place, own.turned(turns, own.turned(own.back(BASE["head"][1]), (0.0, 2.2, 8.4))))
        looks, crown, along = (own.turned(forearm, way) for way in (dead.STONE_LOOKS, dead.STONE_CROWN, (1.0, 0.0, 0.0)))
        inner = own.add(own.times(own.add(elbow, at["hand_l"][0]), 0.5), own.times(looks, 4.8))
        x, y, z = (own.dot(own.less(skull, inner), way) for way in (along, crown, looks))
        away = (max(abs(x) - 29.0, 0.0), max(y - 44.0, -25.0 - y, 0.0), max(abs(z - 3.0) - 3.0, 0.0))
        assert own.size(away) > 10.5, f"{name} at {second:.2f}: {10.5 - own.size(away):.1f} cm deep"


def test_the_lid_is_the_first_thing_out_of_the_floor_and_lies_flat():
    at = dead.pose(BASE, PARENTS, "AS_BarrowGuard_Rises", 0.0)
    assert max(place[2] for bone, (place, _) in at.items() if bone != "root") < 0.0
    assert max(corner[2] for corner in dead.shield_of(at)) < 0.0
    at = dead.pose(BASE, PARENTS, "AS_BarrowGuard_Rises", 0.2)
    assert own.turned(at["lowerarm_l"][1], dead.STONE_LOOKS)[2] > 0.98
    assert min(corner[2] for corner in dead.shield_of(at)) > at["head"][0][2]


@pytest.mark.parametrize("name", FALLS)
def test_a_body_comes_to_pieces_that_part_and_are_all_in_the_floor_at_the_end(name):
    clip = dead.CLIPS[name]
    lies = dead.pose(BASE, PARENTS, name, clip["sinks_from"])
    for first, piece in clip["pieces"].items():
        # THE STONE MAY STILL BE FALLING FLAT.
        assert lies[first][0][2] < piece["lies"] + 6.0, first
    parted = [first for first in clip["pieces"] if PARENTS[first] != "root" and first in PARENTS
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


def test_nothing_above_the_mages_hips_moves_while_it_walks_but_the_skull():
    seen = [at for _, at in pictures("AS_SkeletalMage_Walks", 30)]
    for bone in ("spine_05", "upperarm_l", "upperarm_r", "hand_l", "hand_r"):
        assert max(dead.far(at[bone][0], seen[0][bone][0]) for at in seen) < 5.0, bone


def test_the_mages_skull_is_thrown_forward_and_it_stays_bent():
    name = "AS_SkeletalMage_Throws"
    before, thrown, held = (dead.pose(BASE, PARENTS, name, second)["head"][0] for second in (0.5, dead.CLIPS[name]["strike"], 0.85))
    assert thrown[1] - before[1] > 50.0 and held[1] >= thrown[1], (before, thrown, held)


#: The side of the scythe's blade, in the space of the hand: it is tilted by 40 degrees in its shaft.
SIDE_OF_THE_BLADE = (-0.0444, -0.8369, 0.5456)
#: From the right hand along the shaft to where the blade begins.
TO_THE_BLADE = 98.0


def scythe(at):
    """Where the blade of a picture begins and ends."""
    hand, turn = at["hand_r"]
    root = own.add(own.add(hand, own.turned(turn, dead.GRIP)), own.times(own.turned(turn, dead.SHAFT), TO_THE_BLADE))
    return root, own.add(root, own.times(own.turned(turn, dead.BLADE), dead.BLADE_LONG))


@pytest.mark.parametrize("name", ["AS_BoneReaper_Waits", "AS_BoneReaper_Strides"])
def test_the_scythe_shows_its_flat_side_to_the_camera_above(name):
    for second, at in pictures(name, 30):
        assert abs(own.turned(at["hand_r"][1], SIDE_OF_THE_BLADE)[2]) > 0.9, f"at {second:.2f}"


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
    # AND THE CAMERA ABOVE SEES THE BROAD SIDE OF THE BLADE THEN.
    assert abs(own.turned(dead.pose(BASE, PARENTS, name, dead.CLIPS[name]["strike"])["hand_r"][1], SIDE_OF_THE_BLADE)[2]) > 0.9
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


def test_the_reaper_stands_still_before_it_mows():
    far = [scythe(dead.pose(BASE, PARENTS, "AS_BoneReaper_Strikes", second))[0] for second in (0.55, 0.65, 0.75)]
    assert max(dead.far(one, other) for one in far for other in far) < 16.0


# --------------------------------------------------------------------------------------------------------------------
# The rows of the game's table
# --------------------------------------------------------------------------------------------------------------------
REPOSITORY = Path(__file__).resolve().parents[2]
WALKING = {"BarrowGuard": "Runs", "Husk": "Lurches", "BoneReaper": "Strides", "SkeletalMage": "Walks"}
#: The opening of the mouth in the mesh of the Skeletal Mage at rest: across, forward, up.
MOUTH_AT_REST = (0.0, 9.363, 161.475)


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
                     "Strikes": f"{servant}_{strikes}", "FallsApart": f"{servant}_FallsApart"}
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


def test_the_mages_bolt_leaves_from_its_mouth():
    said = re.search(r"\.ThrowsFrom = FVector\((-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\)", row_of("SkeletalMage"))
    forward, across, up = map(float, said.groups())
    head = dead.pose(BASE, PARENTS, "AS_SkeletalMage_Throws", dead.CLIPS["AS_SkeletalMage_Throws"]["strike"])["head"]
    mouth = own.add(head[0], own.turned(head[1], own.less(MOUTH_AT_REST, BASE["head"][0])))
    size = dead.HEIGHTS["SkeletalMage"] / 180.0
    assert dead.far((-across, forward, up), tuple(size * one for one in mouth)) < 5.0
