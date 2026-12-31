"""The sums of tools/models/player_slider_bodies.py that need no Blender: how the coarser levels and the joints are brought along to
the five summed bodies, how a head's rim is set on the body's, and what the record calls outside the limits.

Every mesh here is made in this file. What the script does inside Blender (reading Epic's files, writing the FBX) no test here runs.
"""

from __future__ import annotations

import json
import math
import os
import pathlib
import sys

import numpy as np
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(REPO_ROOT / "tools"), str(REPO_ROOT / "tools" / "models")]

import player_slider_bodies as fit  # noqa: E402
import player_slider_ends as ends  # noqa: E402


def test_a_place_of_the_sliders_is_the_middle_and_each_ends_difference_as_the_game_mixes_morph_targets():
    assert (fit.MIDDLE, *fit.ENDS) == ends.ENDS and fit.FACES is ends.FACES and len(fit.PLACES) == 9
    assert fit.weights_of((-1, 1)) == {"Weight_Low": 1.0, "Weight_High": 0.0, "Muscle_Low": 0.0, "Muscle_High": 1.0}
    shapes = {"Middle": np.zeros((2, 3)), "Weight_Low": np.full((2, 3), -1.0), "Weight_High": np.full((2, 3), 4.0), "Muscle_Low": np.full((2, 3), -0.5),
              "Muscle_High": np.full((2, 3), 2.0)}
    assert fit.mixed(shapes, (0, 0)).tolist() == shapes["Middle"].tolist() and float(fit.mixed(shapes, (1, -1))[0, 0]) == 3.5
    assert float(fit.mixed(shapes, (0.5, 0.25))[1, 2]) == pytest.approx(2.0 + 0.5)


def test_blenders_points_are_the_files_points_with_the_axes_turned_and_anything_else_is_refused():
    file = np.random.default_rng(3).normal(size=(400, 3)) * 30.0
    table = fit.axes_of(file, file[:, [0, 2, 1]] * (1.0, -1.0, 1.0))
    assert table.tolist() == [[1.0, 0.0, 0.0], [0.0, 0.0, -1.0], [0.0, 1.0, 0.0]] and np.abs(file @ table.T - file[:, [0, 2, 1]] * (1.0, -1.0, 1.0)).max() == 0.0
    assert fit.axes_of(file, file).tolist() == np.eye(3).tolist()
    for other in (file[::-1], file[:-1], file + (0.0, 0.0, 0.02)):          # another order, a point less, 0.2 mm off
        with pytest.raises(RuntimeError, match="not the file's"):
            fit.axes_of(file, other)


def a_skin(side: int = 6) -> tuple:
    """(points, triangles) of a bumpy square of skin, `side` points along each edge, 2 cm apart."""
    across, along = np.meshgrid(np.arange(side) * 2.0, np.arange(side) * 2.0)
    points = np.stack([across.ravel(), along.ravel(), np.sin(across.ravel() * 0.7) + 0.3 * along.ravel()], axis=1)
    corners = [(row * side + column, row * side + column + 1, (row + 1) * side + column) for row in range(side - 1) for column in range(side - 1)]
    corners += [(row * side + column + 1, (row + 1) * side + column + 1, (row + 1) * side + column) for row in range(side - 1) for column in range(side - 1)]
    return points, np.array(corners)


def test_a_coarser_levels_points_go_where_the_finest_skin_carries_them():
    fine, corners = a_skin()
    chance = np.random.default_rng(5)
    triangles = chance.integers(0, len(corners), 60)
    shares = chance.dirichlet((1.0, 1.0, 1.0), 60)
    a, b, c = (fine[corners[triangles][:, number]] for number in range(3))
    places = shares[:, :1] * a + shares[:, 1:2] * b + shares[:, 2:] * c
    up = np.cross(b - a, c - a)
    up /= np.linalg.norm(up, axis=1, keepdims=True)
    points = places + up * chance.uniform(-0.3, 0.3, (60, 1))             # a coarser level stands up to 3 mm off the finest skin
    lies = fit.lies_on(points, fine, corners, triangles, places)
    assert lies["shares"] == pytest.approx(shares, abs=1e-9) and lies["farthest cm"] <= 0.3 and lies["corners"].tolist() == corners[triangles].tolist()
    assert fit.laid_on(lies, fine) == pytest.approx(points, abs=1e-9)
    # MOVED AND TURNED AS ONE PIECE, every point goes along exactly: what a skull does between two ends.
    angle = math.radians(25.0)
    turn = np.array([[math.cos(angle), -math.sin(angle), 0.0], [math.sin(angle), math.cos(angle), 0.0], [0.0, 0.0, 1.0]])
    assert fit.laid_on(lies, fine @ turn.T + (3.0, -2.0, 7.0)) == pytest.approx(points @ turn.T + (3.0, -2.0, 7.0), abs=1e-9)
    # GROWN, a point ON the skin stays on its triangle at its share; one off the skin keeps its distance from it.
    on = fit.lies_on(places, fine, corners, triangles, places)
    assert fit.laid_on(on, fine * (1.5, 1.0, 1.0)) == pytest.approx(places * (1.5, 1.0, 1.0), abs=1e-9)
    grown = fit.laid_on(lies, fine * 1.2)
    assert np.linalg.norm(grown - places * 1.2, axis=1) == pytest.approx(np.linalg.norm(points - places, axis=1), abs=1e-9)


def test_the_middles_joints_are_summed_stood_and_scaled_as_its_skin():
    base = np.array([(0.0, 0.0, 100.0), (0.0, 0.0, 120.0), (0.0, 0.0, 160.0), (40.0, 0.0, 90.0)])
    wide = {"Base": 1.0, "high": 1.1, "low": 0.95, "thin": 0.9, "heavy": 1.3, "Epic_thin": 0.85, "Epic_normal": 1.0, "Epic_heavy": 1.4}
    # EACH PART STANDS ON ITS OWN FLOOR AND IS OF ITS OWN HEIGHT, as Epic's files are: here 5 cm over the floor and half the size.
    places = {part: base * (share, 1.0, 1.0) * 0.5 + (0.0, 0.0, 5.0) for part, share in wide.items()}
    stood = dict.fromkeys(wide, (5.0, 2.0))
    made = fit.middle_joints(places, stood, 0.0, 1.0)
    assert made[3] == pytest.approx((40 * (1.0 + 0.3 * 0.1), 0.0, 90.0)) and made[0] == pytest.approx((0.0, 0.0, 100.0))
    # THE SUM IS THEN STOOD ON ITS FLOOR AND SCALED, as the middle's skin was.
    assert fit.middle_joints(places, stood, 2.0, 1.02)[0] == pytest.approx((0.0, 0.0, 98.0 * 1.02))
    # A WOMAN'S PARTS WITH MORE BUST are summed in as the bodies' are.
    more = fit.middle_joints({**places, "thin_b": places["thin"] + (1.0, 0.0, 0.0), "Base_b": places["Base"] + (2.0, 0.0, 0.0)},
                             {**stood, "thin_b": (5.0, 2.0), "Base_b": (5.0, 2.0)}, 0.0, 1.0)
    assert float(more[3, 0]) == pytest.approx(float(made[3, 0]) + 0.5 * 2.0 * 2.0)


def table(at) -> np.ndarray:
    made = np.eye(4)
    made[:3, 3] = at
    return made


def a_skeleton() -> tuple:
    """(the tables, what each bone hangs on): a spine's top, the neck, and both arms and legs, each bone named after the one it hangs on."""
    at = {"pelvis": (0, 0, 95), "spine_05": (0, 0, 140), "neck_01": (0, 0, 150), "neck_02": (0, 0, 155), "head": (0, 0, 160)}
    parents = {"pelvis": None, "spine_05": "pelvis", "neck_01": "spine_05", "neck_02": "neck_01", "head": "neck_02"}
    for side, sign in (("l", 1), ("r", -1)):
        at |= {f"clavicle_{side}": (2 * sign, 0, 146), f"upperarm_{side}": (20 * sign, 0, 143), f"upperarm_twist_01_{side}": (30 * sign, 0, 143),
               f"lowerarm_{side}": (50 * sign, 0, 143), f"hand_{side}": (80 * sign, 0, 143), f"index_01_{side}": (88 * sign, 0, 143),
               f"thigh_{side}": (10 * sign, 0, 90), f"calf_{side}": (10 * sign, 0, 50), f"foot_{side}": (10 * sign, 0, 10), f"ball_{side}": (10 * sign, -12, 2)}
        parents |= {f"clavicle_{side}": "spine_05", f"upperarm_{side}": f"clavicle_{side}", f"upperarm_twist_01_{side}": f"upperarm_{side}",
                    f"lowerarm_{side}": f"upperarm_{side}", f"hand_{side}": f"lowerarm_{side}", f"index_01_{side}": f"hand_{side}",
                    f"thigh_{side}": "pelvis", f"calf_{side}": f"thigh_{side}", f"foot_{side}": f"calf_{side}", f"ball_{side}": f"foot_{side}"}
    return {bone: table(place) for bone, place in at.items()}, parents


def test_only_a_bones_length_is_its_own_and_the_shoulders_and_the_head_stand_where_the_middle_has_them():
    theirs, parents = a_skeleton()
    moved = fit.shifted(theirs, parents, {"upperarm_l": np.array((0.0, 1.0, 2.0))})
    assert moved["hand_l"][:3, 3].tolist() == [80.0, 1.0, 145.0] and moved["clavicle_l"][:3, 3].tolist() == [2.0, 0.0, 146.0] and moved["hand_r"][:3, 3].tolist() == [-80.0, 0.0, 143.0]
    # A MIDDLE BODY WITH NARROWER, LOWER SHOULDERS AND A HEAD THAT STANDS HIGHER: three lengths bring the skeleton's there.
    ours = {"upperarm_l": table((17, 5, 142)), "upperarm_r": table((-17, 5, 142)), "head": table((0, 7, 164))}
    shares = fit.own_lengths(theirs, parents, ours)
    assert shares == pytest.approx({"clavicle_l": 0.7632, "clavicle_r": 0.7632, "upperarm_l": 0.8596, "upperarm_r": 0.8596, "neck_01": 1.2, "neck_02": 1.2, "head": 1.2}, abs=1e-4)
    made = fit.lengthened(theirs, parents, shares)
    assert made["upperarm_l"][:3, 3] == pytest.approx((17.0, 0.0, 142.0)) and made["upperarm_r"][:3, 3] == pytest.approx((-17.0, 0.0, 142.0)) and made["head"][2, 3] == pytest.approx(164.0)
    assert made["neck_01"][2, 3] == pytest.approx(152.0) and made["pelvis"][:3, 3].tolist() == [0.0, 0.0, 95.0]
    for bone, above in parents.items():
        if above is not None:
            # EVERY BONE STILL POINTS WHERE THE MANNEQUIN'S DOES: only its length is another, and the arm below a shoulder keeps its own.
            was, now = theirs[bone][:3, 3] - theirs[above][:3, 3], made[bone][:3, 3] - made[above][:3, 3]
            assert np.cross(was, now) == pytest.approx((0.0, 0.0, 0.0), abs=1e-9) and now == pytest.approx(was * shares.get(bone, 1.0))
    with pytest.raises(RuntimeError, match="times the mannequin's"):
        fit.own_lengths(theirs, parents, {**ours, "head": table((0, 7, 200))})


def test_the_trunks_skin_keeps_the_shape_it_was_drawn_in_and_a_limbs_is_turned():
    ours = {"thigh_l": table((10, 0, 90)), "thigh_r": table((-10, 0, 90)), "upperarm_l": table((20, 4, 140)), "upperarm_r": table((-20, 4, 140))}
    theirs = {"thigh_l": table((10, 1, 89)), "thigh_r": table((-10, 1, 89)), "upperarm_l": table((19, -2, 140)), "upperarm_r": table((-19, -2, 140))}
    way = fit.trunk_way(ours, theirs)
    assert (way["from"], way["to"]) == (90.0, 140.0) and way["low"].tolist() == [0.0, 1.0, -1.0] and way["high"].tolist() == [0.0, -6.0, 0.0]
    ways, slopes = fit.lifted(np.array([80.0, 115.0, 140.0, 170.0]), way)
    assert ways == pytest.approx(np.array([(0, 1, -1), (0, -2.5, -0.5), (0, -6, 0), (0, -6, 0)]))             # no further below the hips or above the shoulders
    assert slopes == pytest.approx(np.array([(0, 0, 0), (0, -0.14, 0.02), (0, 0, 0), (0, 0, 0)]))
    # TWO BONES: the spine's skin stays as drawn, the arm's is turned a quarter round the upright and moved.
    quarter = np.array([[0.0, -1.0, 0.0, 1.0], [1.0, 0.0, 0.0, 2.0], [0.0, 0.0, 1.0, 3.0], [0.0, 0.0, 0.0, 1.0]])
    stack, drawn = np.array([np.eye(4) * 7.0, quarter]), np.array([True, False])                # what the spine's own table says is never read
    points = np.array([(5.0, 3.0, 115.0), (5.0, 3.0, 115.0), (5.0, 3.0, 115.0), (5.0, 3.0, 150.0)])
    bones, shares = np.array([[0, 1], [1, 0], [0, 1], [0, 1]]), np.array([[1.0, 0.0], [1.0, 0.0], [0.5, 0.5], [1.0, 0.0]])
    moved, turns = fit.turned_and_drawn(points, bones, shares, stack, drawn, way)
    assert moved[0] == pytest.approx((5.0, 0.5, 114.5)) and moved[1] == pytest.approx((-3.0 + 1.0, 5.0 + 2.0, 118.0)) and moved[2] == pytest.approx((moved[0] + moved[1]) / 2)
    assert moved[3] == pytest.approx((5.0, -3.0, 150.0))
    assert turns[0] == pytest.approx(np.array([[1, 0, 0], [0, 1, -0.14], [0, 0, 1.02]])) and turns[1] == pytest.approx(quarter[:3, :3]) and turns[3] == pytest.approx(np.eye(3))
    # WHAT STANDS ON THE SKIN: on the arm it turns with the arm; on the trunk, which leans further forward the higher it is, what faced
    # forward now faces a little upward, and what faced up still does.
    corners = np.array([[0, 0, 1]])
    stands = fit.stands_turned(np.array([[(0.0, 0.0, 1.0), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)]]), corners, turns)
    assert stands[0, 0] == pytest.approx((0.0, 0.0, 1.0)) and stands[0, 2] == pytest.approx((0.0, 1.0, 0.0))
    assert stands[0, 1] == pytest.approx(np.array((0.0, 1.0, 0.14 / 1.02)) / np.linalg.norm((0.0, 1.0, 0.14 / 1.02)))


def test_an_end_is_stood_as_the_middle_stands_feet_on_its_feet_and_skull_on_its_skull():
    points = np.array([(0.0, 0.0, 0.0), (3.0, 1.0, 85.0), (0.0, 0.0, 170.0), (0.0, 0.0, 200.0)])
    stood = fit.leans(points, {"feet": np.array((0.0, 2.0, 0.0)), "skull": np.array((0.0, -4.0, 0.0)), "high": 170.0})
    assert stood == pytest.approx(np.array([(0.0, -2.0, 0.0), (3.0, 2.0, 85.0), (0.0, 4.0, 170.0), (0.0, 4.0, 200.0)]))


def test_an_ends_elbows_knees_hands_and_feet_stay_on_the_middles_joints_and_its_shoulders_as_drawn():
    joints, parents = a_skeleton()
    order = list(joints)
    limbs = fit.limbs_of(order, parents, joints)
    names = {name: {key: {bone for bone, yes in zip(order, limb[key], strict=True) if yes} for key in ("upper", "lower", "end")} for name, limb in limbs.items()}
    assert names["arm_l"] == {"upper": {"upperarm_l", "upperarm_twist_01_l"}, "lower": {"lowerarm_l", "hand_l", "index_01_l"}, "end": {"hand_l", "index_01_l"}}
    assert names["leg_r"] == {"upper": {"thigh_r"}, "lower": {"calf_r", "foot_r", "ball_r"}, "end": {"foot_r", "ball_r"}}
    assert [limb["stands"] for limb in limbs.values()] == [False, False, True, True] and limbs["arm_l"]["joints"].tolist() == [[20, 0, 143], [50, 0, 143], [80, 0, 143]]
    assert fit.along(np.array([(10.0, 9.0, 143.0), (35.0, 0.0, 150.0), (99.0, 0.0, 0.0)]), *limbs["arm_l"]["joints"][:2]).tolist() == [0.0, 0.5, 1.0]
    # ONE ARM. On the spine; high on the upper arm; low on it; two round the elbow; half way down the lower arm; the hand and a finger.
    on = ["spine_05", "upperarm_l", "upperarm_l", "upperarm_twist_01_l", "lowerarm_l", "lowerarm_l", "hand_l", "index_01_l"]
    points = np.array([(0, 0, 130), (25, 0, 143), (45.5, 0, 143), (49, -2, 143), (51, 2, 143), (65, 0, 143), (82, 0, 143), (90, 0, 143)], float)
    delta = np.array([(0, 0, 9), (0, 0, 1), (0, 0, 3), (0, 0, 3), (0, 0, 5), (1, 0, 5), (2, 0, 6), (4, 0, 6)], float)
    bones, shares = np.array([[order.index(bone)] for bone in on]), np.ones((len(on), 1))
    assert fit.share_on(bones, shares, limbs["arm_l"]["lower"]).tolist() == [0, 0, 0, 0, 1, 1, 1, 1]
    at_elbow, at_hand = fit.limb_offsets(delta, points, bones, shares, limbs["arm_l"])
    assert at_elbow.tolist() == [0.0, 0.0, 4.0] and at_hand.tolist() == [3.0, 0.0, 6.0]
    kept = fit.on_the_joints(delta, points, bones, shares, {"arm_l": limbs["arm_l"]}, {"arm_l": (at_elbow, at_hand)})
    assert kept[0].tolist() == [0.0, 0.0, 9.0] and kept[1].tolist() == [0.0, 0.0, 1.0]               # the trunk and the shoulder: as drawn
    assert kept[2] == pytest.approx((0.0, 0.0, 3.0 - 4.0 * (0.85 - fit.UNDER_THE_FOLD) / (1.0 - fit.UNDER_THE_FOLD)))
    assert kept[5] == pytest.approx((1.0 - 1.5, 0.0, 0.0))                                           # half way from the elbow's move to the hand's
    assert kept[6] == pytest.approx((-1.0, 0.0, 0.0)) and kept[7] == pytest.approx((1.0, 0.0, 0.0)) and (kept[6] + kept[7]) == pytest.approx((0.0, 0.0, 0.0))
    # A FOOT IS HELD BY ITS SOLE: a thinner foot's middle lies lower, its lowest point does not.
    on = ["calf_l", "foot_l", "ball_l"]
    points = np.array([(10, 0, 49), (10, 0, 6), (10, -12, 0)], float)
    delta = np.array([(0, 0.4, 0), (0, 1, -2), (0, 1, 0.5)], float)
    bones, shares = np.array([[order.index(bone)] for bone in on]), np.ones((len(on), 1))
    at_knee, at_foot = fit.limb_offsets(delta, points, bones, shares, limbs["leg_l"])
    assert at_knee.tolist() == [0.0, 0.4, 0.0] and at_foot.tolist() == [0.0, 1.0, 0.5]
    with pytest.raises(RuntimeError, match="without skin"):
        fit.limb_offsets(delta, points, bones, shares, limbs["leg_r"])


def ring(middle, first, second, radius: float, count: int = 60) -> np.ndarray:
    turn = np.linspace(0.0, 2.0 * math.pi, count, endpoint=False)[:, None]
    return np.asarray(middle, float) + radius * (np.cos(turn) * np.asarray(first, float) + np.sin(turn) * np.asarray(second, float))


def test_round_a_ring_of_skin_is_measured_round_its_outline_however_it_lies():
    slanted = np.array((0.6, 0.0, -0.8))
    assert fit.round_of(ring((30, 0, 130), (0.8, 0.0, 0.6), (0, 1, 0), 5.0)) == pytest.approx(2 * math.pi * 5.0, abs=0.02)
    thick = np.concatenate([ring((30, 0, 130), (0.8, 0.0, 0.6), (0, 1, 0), 5.0) + step * slanted for step in (-1.0, 0.0, 1.0)])
    assert fit.round_of(thick) == pytest.approx(2 * math.pi * 5.0, abs=0.02)                         # 2 cm along the arm make it no wider
    assert fit.round_of(np.concatenate([thick, ring((30, 0, 130), (0.8, 0.0, 0.6), (0, 1, 0), 2.0)])) == pytest.approx(2 * math.pi * 5.0, abs=0.02)      # skin inside the outline does not count


def a_figure() -> tuple:
    """(the body's points, the head's, the body's weights, the head's, the bones, the joints, the limbs, which bones stay as drawn)."""
    joints, parents = a_skeleton()
    order = list(joints)
    limbs = fit.limbs_of(order, parents, joints)
    drawn = np.array([bone.startswith(fit.DRAWN) for bone in order])
    high, low = 143.0, 90.0
    parts = [("spine_05", [(0, -8, 146), (0, -10, 130), (0, 9, 149)])]                      # the body's front in the middle ends at 146; its back higher
    for side, sign in (("l", 1), ("r", -1)):
        parts.append((f"clavicle_{side}", [(15 * sign, 0, 147), (15 * sign, 0, 144), (9 * sign, 0, 149)]))
        parts.append((f"upperarm_{side}", [(30 * sign, 0, 143), (31 * sign, 0, 150)]))
        at = np.array((20 * sign + 0.25 * 30 * sign, 0, 143))
        parts.append((f"upperarm_{side}", ring(at, (0, 1, 0), (0, 0, 1), 5.0).tolist()))
    for share, (wide, deep) in zip(fit.CHEST.values(), ((30, 24), (36, 28), (32, 25)), strict=True):
        parts.append(("spine_05", ring((0, 0, high - share * (high - low)), (wide / 2, 0, 0), (0, deep / 2, 0), 1.0, 80).tolist()))
    body = np.array([point for _, points in parts for point in points], float)
    bones = np.array([[order.index(bone)] for bone, points in parts for _ in points])
    head = np.array([(0, -9, 152), (0, -9, 160), (0, 9, 150), (3, -9, 151)], float)          # the chin; the brow; the nape, lower; beside the chin, lower
    head_bones = np.full((len(head), 1), order.index("head"))
    return body, head, (bones, np.ones((len(body), 1))), (head_bones, np.ones((len(head), 1))), order, joints, limbs, drawn


def test_the_shape_is_measured_at_the_same_points_of_skin_in_the_drawing_and_on_the_skeleton():
    body, head, weights, head_weights, order, joints, limbs, drawn = a_figure()
    marks = fit.marks_of(body, head, weights, head_weights, order, joints, limbs, drawn)
    assert head[marks["chin"]].tolist() == [[0, -9, 152]] and body[marks["notch"]].tolist() == [[0, -8, 146]]
    assert body[marks["top_l"]].tolist() == [[15, 0, 147]] and body[marks["out_r"]].tolist() == [[-30, 0, 143]] and len(marks["arm_l"]) == 60
    assert [len(marks[name]) for name in fit.CHEST] == [80, 80, 80]
    shape = fit.shape_of(body, head, marks)
    assert shape == pytest.approx({"the neck, from the chin down to the notch between the collar bones": 6.0, "the shoulders' tops under the chin": 5.0, "across the shoulders": 60.0,
                                   "round the upper arm at its top": 31.4, "the chest's width at the armpits": 30.0, "the chest's depth at the armpits": 24.0,
                                   "the chest's width at the nipples": 36.0, "the chest's depth at the nipples": 28.0, "the chest's width under the bust": 32.0,
                                   "the chest's depth under the bust": 25.0}, abs=0.02)
    assert all(any(name.startswith(words) for words in fit.LIMITS_OF_SHAPE) for name in shape)
    # WHAT A SKELETON THAT STANDS OTHERWISE DID TO THE FIRST BODIES: the shoulders 2 cm up, the head 3 cm down. The same points say so.
    hunched = body.copy()
    hunched[[int(marks["top_l"][0]), int(marks["top_r"][0])], 2] += 2.0
    now = fit.shape_of(hunched, head - (0.0, 0.0, 3.0), marks)
    assert now["the shoulders' tops under the chin"] == pytest.approx(0.0) and now["the neck, from the chin down to the notch between the collar bones"] == pytest.approx(3.0)
    # LEANING FORWARD CHANGES NO MEASURE: the trunk's skin is moved forward by its height, never made wider or deeper.
    # (An arm is never leant: its skin is turned with its bone, which keeps how far it is round.)
    leaning = body + np.outer(body[:, 2], (0.0, -0.1, 0.0))
    leaning[marks["arm_l"]], leaning[marks["arm_r"]] = body[marks["arm_l"]], body[marks["arm_r"]]
    assert fit.shape_of(leaning, head + np.outer(head[:, 2], (0.0, -0.1, 0.0)), marks) == pytest.approx(shape, abs=0.02)


def test_a_joint_goes_with_the_skin_round_it_moved_turned_and_grown_but_never_sheared():
    chance = np.random.default_rng(11)
    # A TRUNK, AN ARM AND A HAND of skin, and a joint in each; the last joint lies a metre away from all skin.
    was = np.concatenate([chance.normal((0.0, 0.0, 100.0), 5.0, (400, 3)), chance.normal((30.0, 0.0, 120.0), 3.0, (300, 3)), chance.normal((60.0, 0.0, 100.0), 2.0, (200, 3))])
    joints = np.array([(0.0, 0.0, 100.0), (30.0, 0.0, 121.0), (60.0, 0.0, 101.0), (0.0, 0.0, 250.0)])
    assert fit.joints_with_the_skin(joints, was, was) == pytest.approx(joints, abs=1e-9)
    # THE WHOLE BODY LARGER, TURNED AND ELSEWHERE: every joint that has skin goes along exactly; the one without stays.
    angle = math.radians(20.0)
    turn = np.array([[math.cos(angle), 0.0, math.sin(angle)], [0.0, 1.0, 0.0], [-math.sin(angle), 0.0, math.cos(angle)]])
    moved = fit.joints_with_the_skin(joints, was, 1.1 * was @ turn.T + (2.0, -3.0, 5.0))
    assert moved[:3] == pytest.approx((1.1 * joints @ turn.T + (2.0, -3.0, 5.0))[:3], abs=1e-9) and moved[3].tolist() == joints[3].tolist()
    # ONLY THE HAND MOVED: its joint goes with it, the trunk's and the arm's stay.
    longer = was.copy()
    longer[700:] += (4.0, 0.0, 0.0)
    moved = fit.joints_with_the_skin(joints, was, longer)
    assert moved[:2] == pytest.approx(joints[:2], abs=1e-9) and moved[2] == pytest.approx(joints[2] + (4.0, 0.0, 0.0), abs=1e-9)
    # A THIGH TWICE AS THICK ROUND ITS OWN MIDDLE: the joint in its middle stays there.
    thick = was.copy()
    thick[:400] = (was[:400] - (0.0, 0.0, 100.0)) * (2.0, 2.0, 1.0) + (0.0, 0.0, 100.0)
    assert fit.joints_with_the_skin(joints, was, thick)[0] == pytest.approx(joints[0], abs=1.0)
    assert set(fit.JOINTS_FROM) == {f"Epic_{name}" for name in ends.EPIC} and set(fit.JOINTS_FROM.values()) <= set(ends.TOLD)


def band(around: int, low: float, high: float, radius: float) -> tuple:
    """(points, triangles) of a band of skin round the neck: a ring at `low`, one at `high`."""
    turn = np.arange(around) * 2 * math.pi / around
    ring = np.stack([radius * np.cos(turn), radius * np.sin(turn)], axis=1)
    points = np.concatenate([np.column_stack([ring, np.full(around, low)]), np.column_stack([ring, np.full(around, high)])])
    corners = [(number, (number + 1) % around, around + number) for number in range(around)]
    corners += [((number + 1) % around, around + (number + 1) % around, around + number) for number in range(around)]
    return points, np.array(corners)


def test_the_heads_rim_lies_on_the_bodys_point_for_point_or_on_its_edge_and_stays_there_in_every_mix():
    body, body_corners = band(8, 140.0, 150.0, 6.0)
    head, head_corners = band(16, 150.0, 158.0, 6.0)            # the head's rim is finer: every second point lies between two of the body's
    head[1:16:2, :2] *= math.cos(math.pi / 8)                    # ... on the body's straight edge
    lies = fit.seam(body, body_corners, head, head_corners)
    assert lies["same"] == {2 * number: 8 + number for number in range(8)} and sorted(lies["on"]) == list(range(1, 16, 2)) and lies["farthest cm"] < 1e-9
    assert all(share == pytest.approx(0.5) and {a, b} == {8 + number // 2, 8 + (number // 2 + 1) % 8} for number, (a, b, share) in lies["on"].items())
    assert fit.gap(head, body, lies) == pytest.approx(0.0, abs=1e-9)
    # ANOTHER BODY, wider and higher at the neck: the head's rim is open until it is laid on, and closed after, in every mix of the two.
    other = body * (1.3, 1.2, 1.0) + (0.0, 0.5, 2.0)
    assert fit.gap(head, other, lies) > 1.0
    laid = fit.closed(head, other, lies)
    assert fit.gap(laid, other, lies) == 0.0 and laid[16:] == pytest.approx(head[16:])
    half = 0.5 * (fit.closed(head, body, lies) + laid)
    assert fit.gap(half, 0.5 * (body + other), lies) == pytest.approx(0.0, abs=1e-12)
    # RIMS THAT DO NOT MEET are not a neck.
    with pytest.raises(ValueError, match="do not meet"):
        fit.seam(body, body_corners, head + (0.0, 0.0, 3.0), head_corners)


def test_only_what_the_heads_joint_alone_carries_and_the_crown_count_as_the_skull():
    order = ["neck", "head"]
    points = np.array([(0.0, 0.0, 150.0), (0.0, 0.0, 160.0), (0.0, 0.0, 165.0), (0.0, 0.0, 175.0)])
    bones, shares = np.array([[0, 1], [1, 0], [1, 0], [0, 1]]), np.array([[1.0, 0.0], [0.6, 0.4], [1.0, 0.0], [0.5, 0.5]])
    cut = {which: {"points": points.copy(), "bones": bones, "shares": shares} for which in (fit.MIDDLE, *fit.ENDS)}
    cut["Weight_High"]["points"][0] += (0.0, 2.0, 0.0)             # the neck's own point may move as it likes
    assert fit.skull_moves(cut, order) == {"only the head's joint": 0.0, "the crown": 0.0, "points only the head's joint carries": 1}
    cut["Muscle_Low"]["points"][2] += (0.0, 0.0, 0.3)
    cut["Weight_Low"]["points"][3] += (0.4, 0.0, 0.0)              # 10 cm over the lowest point of the skull: the crown
    assert fit.skull_moves(cut, order) == {"only the head's joint": 0.3, "the crown": 0.4, "points only the head's joint carries": 1}


SHAPES = pathlib.Path(os.environ.get("CATACLYSM_PLAYER_SHAPES", "C:/pc1_shots/bodies/shapes"))
NAMES = ("the neck, from the chin down to the notch between the collar bones", "the shoulders' tops under the chin", "across the shoulders", "round the upper arm at its top",
         "the chest's width at the armpits")


def a_record() -> dict:
    level = {"read back": {"farthest cm": ["hand_l", 0.01], "missing": []}, "morph targets in the file": sorted(fit.ENDS), "morph targets off what was written, cm": 0.0,
             "shapes": {"Middle": {"turned over": 0, "turned over at": {}}}}
    head = {"most open, cm": 0.0, "the skull moves against its joint, cm": {"only the head's joint": 0.8, "the crown": 0.02}}
    return {"sexes": {"Man": {"exact": True, "collar bones shorter than the mannequin's, cm": 0.0, "finger joints off the mannequin's, cm": 0.0, "levels": [level],
                              "the shape against the drawing, cm": {"Middle": {name: [20.0, 20.4, 0.4] for name in NAMES}}, "tall, cm": {"Middle": 180.3},
                              "the soles from the floor, cm": {"Middle": -0.1},
                              "faces": {"ManB": {"levels": [head]}}, "a level's points off the finest skin, cm": {"body": {1: 0.1}, "heads": {"ManB": {1: 0.2}}}}}}


def test_the_record_names_everything_the_game_cannot_take():
    assert fit.outside_the_limits(a_record()) == []
    bad = a_record()
    here = bad["sexes"]["Man"]
    here["exact"] = False
    here["levels"][0]["read back"]["farthest cm"] = ["hand_l", 0.4]
    here["levels"][0]["morph targets in the file"] = ["Weight_Low"]
    here["levels"][0]["shapes"]["Middle"] = {"turned over": 3, "turned over at": {"hand_l": 3}}
    here["faces"]["ManB"]["levels"][0] = {"most open, cm": 0.05, "the skull moves against its joint, cm": {"only the head's joint": 0.8, "the crown": 0.2}}
    here["a level's points off the finest skin, cm"]["heads"]["ManB"][1] = 1.9
    said = fit.outside_the_limits(bad)
    assert [words.split(":")[0] for words in said] == ["Man", "Man L0", "Man L0", "Man L0 Middle", "ManB L0", "ManB L0", "Man"]
    assert "NOT EXACT" in said[0] and "a joint ['hand_l', 0.4] cm off" in said[1] and "morph targets ['Weight_Low']" in said[2] and "3 triangles turned over" in said[3]
    assert "the neck is open by 0.05 cm" in said[4] and "the skull moves" in said[5] and "1.9 cm off the finest skin" in said[6]


def test_the_record_names_a_shape_that_left_the_drawing():
    """The limits the coordinator set on 2026-12-31, after the first bodies stood with their shoulders at their mouths."""
    assert fit.LIMITS_OF_SHAPE == {"the neck": 0.5, "the shoulders' tops": 0.8, "across the shoulders": 1.0, "the chest": 0.7, "round the upper arm": 1.0}
    assert (fit.TALL_CM, fit.TALL_WITHIN) == (180.5, 0.3)
    for name, apart in zip(NAMES, (0.6, -0.9, 1.1, -1.1, 0.8), strict=True):
        bad = a_record()
        bad["sexes"]["Man"]["the shape against the drawing, cm"]["Middle"][name] = [20.0, 20.0 + apart, apart]
        assert fit.outside_the_limits(bad) == [f"Man Middle: {name} is {20.0 + apart} cm on the skeleton and 20.0 in the drawing, more than {abs(apart) - 0.1:.1f} apart"]
    bad = a_record()
    bad["sexes"]["Man"]["tall, cm"]["Middle"], bad["sexes"]["Man"]["the soles from the floor, cm"]["Middle"] = 178.8, -1.4
    assert fit.outside_the_limits(bad) == ["Man Middle: stands 178.8 cm tall, not 180.5 within 0.3", "Man Middle: the soles lie -1.4 cm from the floor"]
    bad = a_record()
    del bad["sexes"]["Man"]["the shape against the drawing, cm"]
    assert fit.outside_the_limits(bad) == ["Man: the shape was not measured against the drawing, because the sex's first face was not made"]


def test_the_bodies_made_on_this_machine_keep_the_drawings_shape_at_all_five_ends():
    """Holds the record of the last run of `player_slider_bodies.py` on this machine to every limit. The record holds measures only;
    Epic's bodies themselves never come into the repository."""
    record = SHAPES.parent / fit.FILES / "slider_bodies.json"
    if not record.is_file():
        pytest.skip(f"{record} is not there: tools/models/player_slider_bodies.py has not run on this machine")
    said = json.loads(record.read_text(encoding="utf-8"))
    assert said["sexes"], "the record holds no sex"
    assert fit.outside_the_limits(said) == []
    for sex, here in said["sexes"].items():
        assert set(here["the shape against the drawing, cm"]) == set(ends.ENDS), sex
        assert set(here["tall, cm"]) == set(ends.ENDS) and all(len(found) == 10 for found in here["the shape against the drawing, cm"].values()), sex


def test_the_underclothes_are_painted_by_height_on_the_middle_body_shorts_for_both_and_a_top_for_a_woman():
    """No picture that could reach the owner shows a figure bare, and the cloth must go along with the sliders: it is told on the
    middle body, by shares of its own lengths, and an arm that hangs beside the hips is never cloth."""
    order = ["pelvis", "spine_03", "thigh_l", "thigh_r", "upperarm_l", "upperarm_r", "hand_l"]
    joints = {bone: np.eye(4) for bone in order}
    for bone, high in (("thigh_l", 93.0), ("thigh_r", 93.0), ("upperarm_l", 146.0), ("upperarm_r", 146.0)):
        joints[bone][2, 3] = high
    # A LADDER OF POINTS up the trunk, one every centimetre, and a hand that hangs at the hips' height.
    heights = np.arange(60.0, 150.0)
    trunk = np.column_stack([np.zeros(len(heights)), np.zeros(len(heights)), heights])
    points = np.vstack([trunk, [[45.0, 0.0, 90.0]]])
    bones = np.zeros((len(points), 2), int)
    bones[-1, 0] = order.index("hand_l")
    shares = np.column_stack([np.ones(len(points)), np.zeros(len(points))])
    man = fit.underclothes(points, bones, shares, order, joints, woman=False)
    woman = fit.underclothes(points, bones, shares, order, joints, woman=True)
    shorts = (heights > 93.0 - 0.18 * 93.0) & (heights < 93.0 + 0.09 * 93.0)
    top = (heights > 146.0 - 0.49 * 53.0) & (heights < 146.0 - 0.17 * 53.0)
    assert (man[:-1] > 0.5).tolist() == shorts.tolist() and (woman[:-1] > 0.5).tolist() == (shorts | top).tolist()
    assert shorts.sum() > 20 and top.sum() > 12 and not (shorts & top).any() and man.min() == 0.0 and man.max() == 1.0
    # A HALF AT THE HEM, and from there evenly: the game draws the hem between two points where the colour passes a half.
    hem = 93.0 + 0.09 * 93.0
    assert fit.underclothes(np.array([[0.0, 0.0, hem], [0.0, 0.0, hem - 1.0], [0.0, 0.0, hem + 1.0]]), bones[:3], shares[:3], order, joints, False) == pytest.approx(
        [0.5, 0.5 + 1.0 / (2 * 0.03 * 93.0), 0.5 - 1.0 / (2 * 0.03 * 93.0)])
    # THE HAND HANGS AT THE SHORTS' HEIGHT and stays skin; carried by the pelvis it would be cloth.
    assert man[-1] == woman[-1] == 0.0 and fit.underclothes(points, np.zeros_like(bones), shares, order, joints, woman=False)[-1] == 1.0
    assert fit.CLOTH == "Cloth" and fit.SHORTS[0] < 0 < fit.SHORTS[1] and fit.TOP[0] > fit.TOP[1] > 0
