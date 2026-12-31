"""What tools/models/player_body_sums.py calculates, and what tools/models/player_bodies.py reads out of a record, on small bodies made here.

Blender is not started. NOTHING IN THIS FILE SAYS THAT A REAL BODY LOOKS RIGHT, OR THAT UNREAL READS THE FILES AS BLENDER WROTE
THEM: the first is seen in the game's film, the second is measured in the editor by the scripts that import them
(`generate_player_bodies.mesh`).
"""

from __future__ import annotations

import json
import math
import pathlib
import sys

import numpy as np
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "models"))

import player_bodies as bodies  # noqa: E402
import player_body_sums as sums  # noqa: E402

SOURCE = (REPO_ROOT / "tools" / "models" / "player_bodies.py").read_text(encoding="utf-8")
HAIR_SOURCE = (REPO_ROOT / "tools" / "models" / "player_hair.py").read_text(encoding="utf-8")


def table(at, x=(1, 0, 0), y=(0, 1, 0)) -> np.ndarray:
    made = np.eye(4)
    made[:3, 0], made[:3, 1], made[:3, 2], made[:3, 3] = x, y, np.cross(x, y), at
    return made


# ------------------------------------------------------------------------------------------------ the engine's numbers


def test_the_engines_places_and_turns_come_out_in_blenders_directions():
    assert sums.place((1.0, 2.0, 3.0)).tolist() == [1.0, -2.0, 3.0]
    assert sums.turn((0, 0, 0, 1)) == pytest.approx(np.eye(3))
    quarter = sums.turn((0, 0, math.sin(math.pi / 4), math.cos(math.pi / 4)))      # the engine's X goes to its Y, which is Blender's -Y
    assert quarter @ np.array([1.0, 0, 0]) == pytest.approx([0, -1, 0], abs=1e-9)
    assert np.linalg.det(quarter) == pytest.approx(1.0) and quarter @ quarter.T == pytest.approx(np.eye(3), abs=1e-9)


def test_the_players_own_hip_bone_points_up_as_the_metahumans_does_in_blender():
    """Measured in Blender on 2026-12-30: the MetaHuman's hip bone has its X up and its Y to the back. The game's must come out alike."""
    rest = json.loads((REPO_ROOT / "tools" / "tests" / "player_skeleton_at_rest.json").read_text(encoding="utf-8"))
    hip = sums.turn(rest["pelvis"]["turned"])
    assert hip[:, 0] @ np.array([0, 0, 1.0]) > 0.99 and hip[:, 1] @ np.array([0, 1.0, 0]) > 0.99
    frames, hangs = sums.frames_of({"pelvis": rest["pelvis"], "spine_01": rest["spine_01"]})
    assert hangs == {"pelvis": None, "spine_01": "pelvis"} and frames["pelvis"][:3, 3] == pytest.approx(sums.place(rest["pelvis"]["at"]))


# ------------------------------------------------------------------------------------------------ onto the mannequin's joints

OURS = {"pelvis": table((0, 0, 90)), "upperarm_l": table((20, 0, 140)), "upperarm_twist_01_l": table((30, 0, 140)), "lowerarm_l": table((50, 0, 140)),
        "hand_l": table((75, 0, 140)), "index_01_l": table((85, 0, 140)), "index_02_l": table((89, 0, 140))}
DOWN = (math.cos(math.radians(30)), 0, -math.sin(math.radians(30)))
THEIRS = {"pelvis": table((0, 0, 95)), "upperarm_l": table((22, 0, 141), DOWN), "upperarm_twist_01_l": table((22 + 12 * DOWN[0], 0, 141 + 12 * DOWN[2]), DOWN),
          "lowerarm_l": table((22 + 36 * DOWN[0], 0, 141 + 36 * DOWN[2]), DOWN), "hand_l": table((80, 0, 120)), "index_01_l": table((90, 0, 120)),
          "index_02_l": table((96, 0, 120))}
HANGS = {"pelvis": None, "upperarm_l": "pelvis", "upperarm_twist_01_l": "upperarm_l", "lowerarm_l": "upperarm_l", "hand_l": "lowerarm_l",
         "index_01_l": "hand_l", "index_02_l": "index_01_l"}


def test_a_limb_is_stretched_to_the_next_joint_and_a_finger_by_three_in_a_hundred_at_most():
    stretch = sums.stretches(OURS, THEIRS, HANGS)
    assert stretch["upperarm_l"] == pytest.approx(36 / 30) and stretch["upperarm_twist_01_l"] == stretch["upperarm_l"]
    assert stretch["pelvis"] == 1.0 and stretch["hand_l"] == 1.0 and stretch["index_01_l"] == pytest.approx(1.03)      # 6 cm for 4 would be 1.5
    assert sums.stretches({**OURS, "lowerarm_l": table((21, 0, 140))}, THEIRS, HANGS)["upperarm_l"] == sums.MOST


def test_the_skin_comes_to_the_mannequins_joints_with_its_bone():
    tables = sums.moves(OURS, THEIRS, sums.stretches(OURS, THEIRS, HANGS))
    order = list(THEIRS)
    stack = np.array([tables[bone] for bone in order])
    points = np.array([[20.0, 0, 140], [50.0, 0, 140], [35.0, 0, 143]])        # the shoulder, the elbow, and skin 3 cm over the arm's middle
    bones, shares = np.full((3, 1), order.index("upperarm_l")), np.ones((3, 1))
    there, stands = sums.skinned(points, np.array([[0.0, 0, 1]] * 3), bones, shares, stack)
    assert there[0] == pytest.approx(THEIRS["upperarm_l"][:3, 3]) and there[1] == pytest.approx(THEIRS["lowerarm_l"][:3, 3])
    over = THEIRS["upperarm_l"][:3, 3] + 18 * np.array(DOWN) + 3 * THEIRS["upperarm_l"][:3, 2]
    assert there[2] == pytest.approx(over) and np.linalg.norm(there[2] - (there[0] + there[1]) / 2) == pytest.approx(3.0)   # as thick as it was
    assert stands[2] == pytest.approx(THEIRS["upperarm_l"][:3, 2]) and np.linalg.norm(stands, axis=1) == pytest.approx(1.0)
    half = sums.skinned(points[1:2], None, np.array([[order.index("upperarm_l"), order.index("lowerarm_l")]]), np.array([[0.5, 0.5]]), stack)[0]
    assert half[0] == pytest.approx(THEIRS["lowerarm_l"][:3, 3])               # both bones bring the elbow to the same place: no tear there


def test_the_trunks_skin_moves_by_the_bodys_places_and_not_by_the_spines_joints():
    ours = {"pelvis": table((0, 0, 90)), "spine_03": table((0, 0, 115)), "thigh_l": table((10, 0, 90)), "thigh_r": table((-10, 0, 90)),
            "clavicle_l": table((2, 0, 140)), "clavicle_r": table((-2, 0, 140)), "neck_01": table((0, 0, 150)), "head": table((0, 0, 160))}
    theirs = {**{bone: here.copy() for bone, here in ours.items()}, "pelvis": table((0, 0, 97)), "spine_03": table((0, 0, 109))}
    for bone, up in (("thigh_l", 2.0), ("thigh_r", 2.0), ("clavicle_l", 1.0), ("clavicle_r", 1.0), ("head", -1.0)):
        theirs[bone][2, 3] += up
    ways = sums.trunk_ways(ours, theirs)
    assert ways["pelvis"] == pytest.approx([0, 0, 2.0]) and ways["spine_03"] == pytest.approx([0, 0, 1.5]) and ways["neck_01"] == pytest.approx([0, 0, 0.0])
    tables = sums.moves(ours, theirs, sums.stretches(ours, theirs, {}))
    skin = np.array([0.0, -12.0, 118.0, 1.0])
    assert (tables["spine_03"] @ skin)[:3] == pytest.approx([0, -12, 119.5])       # 1.5 up, though the mannequin's joint is 6 cm lower
    assert (tables["head"] @ np.array([0, 0, 160.0, 1]))[:3] == pytest.approx([0, 0, 159])
    assert sums.stretches(ours, theirs, {})["spine_03"] == 1.0 and sums.trunk_ways({"pelvis": ours["pelvis"]}, theirs) == {}


def test_a_bone_the_mannequin_lacks_gives_its_weights_to_the_nearest_one_above_that_it_has():
    parents = {"FACIAL_C_Jaw": "FACIAL_C_FacialRoot", "FACIAL_C_FacialRoot": "head", "head": "neck_02", "upperarm_bicep_l": "upperarm_twist_01_l",
               "upperarm_twist_01_l": "upperarm_l", "stray": None}
    onto = sums.folded(["FACIAL_C_Jaw", "head", "upperarm_bicep_l"], parents, {"head", "upperarm_l"})
    assert onto == {"FACIAL_C_Jaw": "head", "head": "head", "upperarm_bicep_l": "upperarm_l"}
    with pytest.raises(ValueError, match="stray"):
        sums.folded(["stray"], parents, {"head"})
    names, order = ["FACIAL_C_Jaw", "head", "upperarm_bicep_l", "upperarm_l"], ["upperarm_l", "head"]
    onto = sums.folded(names, parents, set(order))
    bones, shares = sums.weights_onto(np.array([[0, 1, 2, 3]]), np.array([[0.3, 0.3, 0.1, 0.1]]), names, onto, order, 2)
    assert bones.tolist() == [[1, 0]] and shares == pytest.approx(np.array([[0.75, 0.25]]))
    one, share = sums.weights_onto(np.array([[0, 1, 2, 3]]), np.array([[0.3, 0.3, 0.1, 0.1]]), names, onto, order, 1)
    assert one.tolist() == [[1]] and share.tolist() == [[1.0]]
    with pytest.raises(ValueError, match="no weight"):
        sums.weights_onto(np.array([[0, 1]]), np.array([[0.0, 0.0]]), names, onto, order, 2)


# ------------------------------------------------------------------------------------------------ what is measured


def tube(radius, low, high, sides=32, middle=(0.0, 0.0)) -> tuple[np.ndarray, np.ndarray]:
    ring = np.array([[middle[0] + radius * math.cos(2 * math.pi * n / sides), middle[1] + radius * math.sin(2 * math.pi * n / sides)] for n in range(sides)])
    points = np.array([[x, y, z] for z in (low, high) for x, y in ring])
    corners = [corner for n in range(sides) for corner in ((n, (n + 1) % sides, sides + n), ((n + 1) % sides, sides + (n + 1) % sides, sides + n))]
    return points, np.array(corners)


def test_round_a_tube_it_is_its_circumference_and_a_second_tube_beside_it_can_be_left_out():
    points, corners = tube(5.0, 0.0, 10.0)
    assert sums.girth(points, corners, (0, 0, 4.0), (0, 0, 1)) == pytest.approx(2 * math.pi * 5.0, rel=0.01)
    long, long_corners = tube(5.0, -20.0, 30.0)
    assert sums.girth(long, long_corners, (0, 0, 4.0), (0, 1, 1)) > 2 * math.pi * 5.0 * 1.1         # cut on the slant it is longer
    other, more = tube(5.0, 0.0, 10.0, middle=(30.0, 0.0))
    both, all_corners = np.concatenate([points, other]), np.concatenate([corners, more + len(points)])
    assert sums.girth(both, all_corners, (0, 0, 4.0), (0, 0, 1)) == pytest.approx(4 * math.pi * 5.0, rel=0.01)
    assert sums.girth(both, all_corners, (0, 0, 4.0), (0, 0, 1), within=12.0) == pytest.approx(2 * math.pi * 5.0, rel=0.01)
    assert sums.girth(points, corners, (0, 0, 40.0), (0, 0, 1)) == 0.0


def test_a_triangle_that_was_turned_over_is_found_and_one_that_only_tipped_is_counted_apart():
    points, corners = tube(5.0, 0.0, 10.0)
    out = points * np.array([1.0, 1.0, 0.0])
    assert sums.facing(points, out, corners) == pytest.approx(1.0, abs=0.03)
    over, tipped = sums.turned_over(points, out, corners, points, out)
    assert not over.any() and not tipped.any()
    inside_out = points * np.array([-1.0, 1.0, 1.0])               # mirrored, with the corners' directions left as they were where x is 0
    over, tipped = sums.turned_over(inside_out, out * np.array([-1.0, 1.0, 1.0]), corners, points, out)
    assert over.all() and not tipped.any()
    flat = np.array([[0.0, 0, 0], [1.0, 0, 0], [0, 1.0, 0]])       # one triangle, nearly edge-on to what stands on it
    lean = np.array([[1.0, 0, 0.1]] * 3)
    over, tipped = sums.turned_over(flat, np.array([[1.0, 0, -0.1]] * 3), np.array([[0, 1, 2]]), flat, lean)
    assert not over.any() and tipped.all()
    over, tipped = sums.turned_over(flat, np.array([[0.5, 0, -1.0]] * 3), np.array([[0, 1, 2]]), flat, lean)
    assert over.all() and not tipped.any()


def test_skin_folded_over_is_relaxed_until_nothing_is_turned_over_and_never_made_worse():
    side = 7
    grid = np.array([[x, y, 0.0] for y in range(side) for x in range(side)], float)
    corners = np.array([corner for y in range(side - 1) for x in range(side - 1)
                        for corner in ((y * side + x, y * side + x + 1, (y + 1) * side + x), (y * side + x + 1, (y + 1) * side + x + 1, (y + 1) * side + x))])
    up = np.array([[0.0, 0, 1]] * len(grid))
    folded = grid.copy()
    folded[3 * side + 3] += np.array([2.4, 0.0, 0.0])              # one point pulled over its neighbour: the triangles between them lie upside down
    assert sums.turned_over(folded, up, corners, grid, up)[0].sum() >= 1

    def over(points):
        return sums.turned_over(points, up, corners, grid, up)[0]

    smooth, rounds, left = sums.relaxed(folded, corners, over)
    assert left == 0 and 1 <= rounds <= 12 and not over(smooth).any()
    assert sums.point_normals(smooth, corners) == pytest.approx(up)                # flat skin again: every point stands straight up
    tent = grid + np.array([0.0, 0.0, 3.0]) * (np.arange(len(grid)) == 3 * side + 3)[:, None]
    stands = sums.point_normals(tent, corners)
    assert stands[0] == pytest.approx([0, 0, 1]) and stands[3 * side + 2, 0] < -0.3 and stands[3 * side + 4, 0] > 0.3      # away from the peak beside it
    far = np.linalg.norm(smooth - folded, axis=1) > 1e-9
    assert far[3 * side + 3] and not far[0] and not far[side * side - 1]           # only the skin close to it moved
    same, rounds, left = sums.relaxed(grid, corners, over)
    assert rounds == 0 and left == 0 and same is grid
    stuck, rounds, left = sums.relaxed(folded, corners, lambda points: np.ones(len(corners), bool), rounds=3)
    assert left == len(corners) and rounds == 0 and stuck is folded               # nothing helped: what came in goes out

    def until_the_corner_moves(points):                                           # a fold wider than the skin first moved: the grid's far corner
        named = np.zeros(len(corners), bool)
        named[len(corners) // 2] = bool(np.allclose(points[0], grid[0]))
        return named

    bumpy = grid + np.array([0.0, 0.0, 1.0]) * (np.arange(len(grid)) % 2)[:, None]
    assert sums.relaxed(bumpy, corners, until_the_corner_moves, rounds=3, rings=(1,))[2] == 1
    wider, rounds, left = sums.relaxed(bumpy, corners, until_the_corner_moves, rounds=3, rings=(1, 6))
    assert left == 0 and rounds == 4 and not np.allclose(wider[0], grid[0])        # three rounds too narrow, then one with the next width


def test_a_splinter_that_stays_turned_over_is_laid_flat_and_a_triangle_to_see_is_not():
    points = np.array([[0.0, 0, 0], [1.0, 0, 0], [0.5, 0.02, 0], [0.5, 5.0, 0], [0.5, -5.0, 0]])
    corners = np.array([[0, 1, 2], [0, 2, 3], [2, 1, 3], [1, 0, 4]])
    up = np.array([[0.0, 0, 1]] * len(points))
    pinched = points.copy()
    pinched[2, 1] = -0.02                                           # the low point pushed through its edge: a splinter of a hundredth of a square cm

    def over(here):
        return sums.turned_over(here, up, corners, points, up)[0]

    assert over(pinched).tolist() == [True, False, False, False]
    flat, laid, left = sums.slivers_flat(pinched, corners, over)
    assert laid == 1 and left == 0 and flat[2] == pytest.approx([0.5, 0, 0]) and pinched[2, 1] == -0.02
    assert np.abs(flat - pinched).max() == pytest.approx(0.02)       # the skin moved by the splinter's own width and no more
    nearly = flat.copy()
    nearly[2, 1] = -1e-12                                           # the last digits of a corner do not turn a triangle without a surface over
    assert sums.facing(nearly, up, corners)[0] == 0.0 and not over(nearly).any()
    large = points.copy()
    large[2, 1] = -3.0                                              # a triangle of one and a half square cm turned over is one to see
    same, laid, left = sums.slivers_flat(large, corners, over)
    assert laid == 0 and left == 1 and same is large
    assert sums.SLIVER_CM2 == 0.1


def test_a_finger_joint_goes_towards_the_hands_own_finger_by_half_a_centimetre_at_most():
    eased, off = sums.fingers_eased(OURS, THEIRS, HANGS)
    assert set(off) == {"index_01_l", "index_02_l"} and eased["hand_l"] == pytest.approx(THEIRS["hand_l"]) and THEIRS["index_02_l"][0, 3] == 96
    assert off["index_01_l"] == pytest.approx(0.0, abs=1e-9)                     # 10 cm from the hand in both: it stays
    assert off["index_02_l"] == pytest.approx(0.5) and eased["index_02_l"][:3, 3] == pytest.approx([95.5, 0, 120])   # ours is 4 cm long, theirs 6
    near = {**THEIRS, "index_02_l": table((94.2, 0, 120))}
    eased, off = sums.fingers_eased(OURS, near, HANGS)
    assert off["index_02_l"] == pytest.approx(0.2) and eased["index_02_l"][:3, 3] == pytest.approx([94, 0, 120])
    assert eased["index_02_l"][:3, :3] == pytest.approx(near["index_02_l"][:3, :3])


def test_a_collar_bone_of_ones_own_is_measured_from_its_joint_to_the_upper_arms_and_never_counts_as_longer():
    theirs = {"clavicle_l": table((2, 0, 141)), "upperarm_l": table((17, 0, 145)), "clavicle_r": table((-2, 0, 141)), "upperarm_r": table((-17, 0, 145))}
    long = float(np.hypot(15, 4))
    # Her own joints lie elsewhere and her left collar bone is 12 cm long, her right 13: the side that differs more counts.
    ours = {"clavicle_l": table((1, 2, 138)), "upperarm_l": table((13, 2, 138)), "clavicle_r": table((-1, 2, 138)), "upperarm_r": table((-14, 2, 138))}
    assert sums.collar_bone_shorter(ours, theirs) == pytest.approx(long - 12)
    assert sums.collar_bone_shorter(theirs, theirs) == 0.0
    # A LONGER ONE IS NOT A NEGATIVE SHORTENING: the arm is never laid farther out than the mannequin's.
    assert sums.collar_bone_shorter({**ours, "upperarm_l": table((31, 2, 138)), "upperarm_r": table((-31, 2, 138))}, theirs) == 0.0
    # Shortened by what was measured, the mannequin's collar bone has her length.
    hangs = {"upperarm_l": "clavicle_l", "upperarm_r": "clavicle_r"}
    moved = sums.shoulders_in(theirs, hangs, long - 12)
    assert np.linalg.norm(moved["upperarm_l"][:3, 3] - moved["clavicle_l"][:3, 3]) == pytest.approx(12)


def test_narrower_shoulders_take_the_whole_arm_towards_the_middle_and_nothing_else():
    mirror = {bone.replace("_l", "_r"): table(here[:3, 3] * np.array([-1.0, 1, 1])) for bone, here in THEIRS.items() if bone.endswith("_l")}
    theirs = {**THEIRS, **mirror, "clavicle_l": table((2, 0, 141)), "clavicle_r": table((-2, 0, 141))}
    hangs = {**HANGS, **{bone.replace("_l", "_r"): above.replace("_l", "_r") for bone, above in HANGS.items() if bone.endswith("_l")},
             "clavicle_l": "pelvis", "clavicle_r": "pelvis", "upperarm_l": "clavicle_l", "upperarm_r": "clavicle_r"}
    moved = sums.shoulders_in(theirs, hangs, 2.5)
    for side in "lr":
        bone = theirs[f"upperarm_{side}"][:3, 3] - theirs[f"clavicle_{side}"][:3, 3]
        shorter = moved[f"upperarm_{side}"][:3, 3] - moved[f"clavicle_{side}"][:3, 3]
        assert np.linalg.norm(shorter) == pytest.approx(np.linalg.norm(bone) - 2.5)           # the collar bone is shorter by that much
        assert np.cross(shorter, bone) == pytest.approx(np.zeros(3), abs=1e-9)                # and points where it pointed
    for bone in theirs:
        above = hangs.get(bone)
        while above is not None and not above.startswith("clavicle_"):
            above = hangs.get(above)
        way = moved[bone][:3, 3] - theirs[bone][:3, 3]
        assert way == pytest.approx(moved[f"upperarm_{bone[-1]}"][:3, 3] - theirs[f"upperarm_{bone[-1]}"][:3, 3] if above else np.zeros(3)), bone
        assert moved[bone][:3, :3] == pytest.approx(theirs[bone][:3, :3])                     # no bone is turned
    assert theirs["upperarm_l"][0, 3] == 22                                       # what came in is not changed


def test_two_bones_are_apart_by_their_places_and_their_turns():
    far, turned = sums.apart(table((0, 0, 0)), table((3, 4, 0), (0, 1, 0), (-1, 0, 0)))
    assert far == pytest.approx(5.0) and turned == pytest.approx(90.0)
    assert sums.apart(table((1, 1, 1)), table((1, 1, 1))) == pytest.approx((0.0, 0.0))


def test_hair_goes_the_way_the_heads_points_beside_it_went():
    before = np.array([[0.0, 0, 0], [10.0, 0, 0], [0, 10.0, 0]])
    after = before + np.array([[0.0, 0, 2], [0, 0, 4], [0, 0, 2]])
    hair = np.array([[1.0, 1.0, 1.0], [5.0, 0.0, 1.0]])
    near = np.array([[0, 2, 1], [0, 1, 2]])
    how_far = np.linalg.norm(hair[:, None, :] - before[near], axis=2)
    there = sums.carried(hair, near, how_far, before, after)
    assert there[0, :2] == pytest.approx(hair[0, :2]) and 3.0 < there[0, 2] < 3.1          # nearly all of its nearest point's 2 cm
    assert 3.5 < there[1, 2] < 4.5                                                         # between the two it lies between
    assert sums.carried(hair, near, how_far, before, before + 7.0) == pytest.approx(hair + 7.0)


# ------------------------------------------------------------------------------------------------ what the Blender scripts share


def test_the_levels_and_the_materials_are_the_ordered_ones():
    assert bodies.LEVELS == ((1, 1, 8), (1, 3, 8), (2, 5, 4), (3, 7, 4)) and bodies.HAIR_OFF_ITS_HEAD_CM == 1.4
    assert bodies.SLOTS == ("PlayerBodySkin", "PlayerHeadSkin", "PlayerEyeLeft", "PlayerEyeRight", "PlayerTeeth", "PlayerLashes")
    assert [bodies.SLOTS[place] for place in bodies.HEAD_SLOTS.values()] == ["PlayerHeadSkin", "PlayerEyeLeft", "PlayerEyeRight", "PlayerTeeth", "PlayerLashes"]


def test_each_hair_is_carried_from_the_head_it_was_made_on_and_a_record_without_one_stops_the_run():
    """The three women's hair hung at the chin on 2026-12-30: made on two other heads than the men's, and carried from the men's."""
    numbers = {"hair": {"Hair_S_PulledBack": {"head": "SKM_Groom_Head_Legacy02.fbx"}, "Hair_M_BobStraight": {"head": "SKM_Groom_Head_Legacy01.fbx"},
                        "Hair_M_TwistedBraids": {"head": "MH_Groom_Head.fbx"}, "Hair_S_Updo": {"made on": "/MetaHumanCharacter/x.SKM_Groom_Head_Legacy01"}}}
    assert [bodies.head_of(numbers, groom) for groom in ("Hair_S_PulledBack", "Hair_M_BobStraight", "Hair_M_TwistedBraids")] == [
        "SKM_Groom_Head_Legacy02.fbx", "SKM_Groom_Head_Legacy01.fbx", "MH_Groom_Head.fbx"]
    for groom in ("Hair_S_Updo", "Beard_L_Full"):
        with pytest.raises(RuntimeError, match=f"names no head that {groom} was made on"):
            bodies.head_of(numbers, groom)
    assert "source_head" not in SOURCE + HAIR_SOURCE and 'folder / "hair" / "heads" / file' in HAIR_SOURCE and "pb.head_of(numbers, groom)" in HAIR_SOURCE


def test_the_card_groups_of_one_level_are_joined_into_one_mesh_with_every_triangle_on_its_own_points():
    def part(count, at, second=True):
        return {"points": np.full((count, 3), float(at)), "corners": np.array([[0, 1, 2], [count - 3, count - 2, count - 1]]), "normals": np.full((2, 3, 3), float(at)),
                "uv": np.full((2, 3, 2), float(at)), "uv2": np.full((2, 3, 2), float(at)) if second else None, "slot": np.zeros(2, np.int64), "names": ["head"]}
    whole = sums.joined([part(4, 1), part(5, 2), part(3, 3)])
    assert whole["points"].shape == (12, 3) and whole["corners"].tolist() == [[0, 1, 2], [1, 2, 3], [4, 5, 6], [6, 7, 8], [9, 10, 11], [9, 10, 11]]
    # Every triangle still lies on the points of its own group.
    assert [float(whole["points"][corner, 0].mean()) for corner in whole["corners"]] == [1.0, 1.0, 2.0, 2.0, 3.0, 3.0]
    assert whole["normals"].shape == (6, 3, 3) and whole["uv"].shape == (6, 3, 2) and whole["uv2"].shape == (6, 3, 2) and len(whole["slot"]) == 6
    assert sums.joined([part(4, 1), part(5, 2, second=False)])["uv2"] is None
    alone = part(4, 7)
    assert np.array_equal(sums.joined([alone])["corners"], alone["corners"])


def test_without_the_mannequins_rest_pose_the_result_is_marked_not_exact():
    ours = {"pelvis": table((0, 0, 90), (0, 0, 1), (0, 1, 0)), "extra": table((0, 0, 95))}
    numbers = {"mannequin": {"joints": {"pelvis": [0.0, 2.0, 96.0], "interaction": [0, 0, 0]}}}
    frames, hangs, exact = bodies.theirs_of(numbers, ours, {"pelvis": None, "extra": "pelvis"})
    assert not exact and list(frames) == ["pelvis"] and frames["pelvis"][:3, 3].tolist() == [0.0, -2.0, 96.0] and hangs == {"pelvis": None}
    assert frames["pelvis"][:3, :3] == pytest.approx(ours["pelvis"][:3, :3])
    numbers["mannequin"]["rest"] = {"root": {"parent": "None", "at": [0, 0, 0], "turned": [0, 0, 0, 1]}, "pelvis": {"parent": "root", "at": [0, 2, 96], "turned": [0, 0, 0, 1]}}
    frames, hangs, exact = bodies.theirs_of(numbers, ours, {})
    assert exact and list(frames) == ["root", "pelvis"] and hangs == {"root": None, "pelvis": "root"} and frames["pelvis"][:3, :3] == pytest.approx(np.eye(3))


# ------------------------------------------------------------------------------------------------ what a part of the head is


def a_part(centre, box, triangles: int = 8, seed: int = 0) -> np.ndarray:
    """Triangles whose corners fill a box round a centre: its eight corners first, so that the box is exact."""
    rng = np.random.default_rng(seed)
    corners = np.array([[x, y, z] for x in (-0.5, 0.5) for y in (-0.5, 0.5) for z in (-0.5, 0.5)])
    inside = rng.uniform(-0.5, 0.5, (triangles * 3 - 8, 3))
    return (np.concatenate([corners, inside]) * np.array(box) + np.array(centre)).reshape(-1, 3, 3)


def a_head(parts: list) -> tuple:
    points = np.concatenate([part.reshape(-1, 3) for part in parts])
    slot = np.concatenate([np.full(len(part), number) for number, part in enumerate(parts)])
    return points, np.arange(len(points)).reshape(-1, 3), slot


def both_sides(x: float, y: float, z: float, box, triangles: int = 8) -> np.ndarray:
    return np.concatenate([a_part((-x, y, z), box, triangles, 1), a_part((x, y, z), box, triangles, 2)])


SKIN, TEETH = a_part((0, -7, 167), (18, 26, 37), 40), a_part((0, -9.5, 164), (7, 8, 5), 20)
EYE_PLUS, EYE_MINUS = a_part((3.2, -9.9, 171.3), (2.7, 2.8, 2.7), 12), a_part((-3.3, -9.9, 171.2), (2.7, 2.7, 2.7), 12)
SHELL, LASHES, EDGE = both_sides(3.0, -10.8, 171.0, (2.9, 0.9, 0.8)), both_sides(3.7, -11.2, 171.0, (3.6, 2.1, 1.4)), both_sides(2.9, -10.7, 171.0, (2.8, 0.8, 0.7))


def test_the_parts_of_a_head_are_told_by_measure_whatever_their_place_in_the_file():
    """Epic's head file, level 3 (2026-12-30): its eyeballs stood under the names saliva and eyeLeft, its lashes under eyeshell."""
    parts, measured = sums.head_parts(*a_head([SKIN, TEETH, EYE_PLUS, EYE_MINUS, SHELL, LASHES, EDGE]), left_is_plus=True)
    assert parts == {0: "head", 1: "teeth", 2: "eyeLeft", 3: "eyeRight", 5: "eyelashes"}
    assert measured[5]["deep"] >= 1.6 > measured[4]["deep"] and measured[2]["triangles"] == 12
    other_way, _ = sums.head_parts(*a_head([EDGE, LASHES, EYE_MINUS, SKIN, EYE_PLUS, TEETH]), left_is_plus=False)
    assert other_way == {3: "head", 5: "teeth", 2: "eyeLeft", 4: "eyeRight", 1: "eyelashes"}


def test_a_far_level_of_the_head_may_be_without_lashes_and_with_half_an_eyeball():
    half = (2.7, 1.3, 2.7)
    parts, _ = sums.head_parts(*a_head([SKIN, TEETH, a_part((3.2, -10.3, 171.3), half, 6), a_part((-3.4, -10.2, 171.2), half, 6)]), left_is_plus=True)
    assert parts == {0: "head", 1: "teeth", 2: "eyeLeft", 3: "eyeRight"}


@pytest.mark.parametrize("parts", [[SKIN, TEETH, EYE_PLUS, SHELL, LASHES], [SKIN, TEETH, SHELL, LASHES], [SKIN, TEETH, EYE_PLUS, EYE_MINUS, a_part((3.0, -9.0, 171.0), (2.5, 2.5, 2.5))]])
def test_a_head_without_one_eyeball_on_each_side_stops_the_run(parts):
    with pytest.raises(ValueError, match="one eyeball on each side"):
        sums.head_parts(*a_head(parts), left_is_plus=True)
