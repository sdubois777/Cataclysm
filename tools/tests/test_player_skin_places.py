"""The skin's twelve places (tools/models/player_skin_places.py): names and order, every triangle once, where the cuts lie.

Every mesh here is made in this file out of tubes. No point of Epic's bodies is in this repository: what is held of them is
heights in cm (`CUTS`, `LINEN`), nothing else.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(REPO_ROOT / "tools"), str(REPO_ROOT / "tools" / "models")]

import player_skin_places as sp

RING_CM = 1.0       # how far apart the rings of a tube made here lie


def tube(first, last, radius: float, around: int = 16, every: float = RING_CM) -> tuple:
    """A tube of triangles from `first` to `last`, open at both ends: (points, corners)."""
    first, last = np.asarray(first, float), np.asarray(last, float)
    way = last - first
    rings = round(float(np.linalg.norm(way)) / every) + 1
    side = np.cross(way, (0.0, 1.0, 0.0) if abs(way[1]) < 0.9 * np.linalg.norm(way) else (1.0, 0.0, 0.0))
    side /= np.linalg.norm(side)
    other = np.cross(way / np.linalg.norm(way), side)
    turns = 2.0 * np.pi * np.arange(around) / around
    points = np.concatenate([first + way * ring / (rings - 1) + radius * (np.cos(turns)[:, None] * side + np.sin(turns)[:, None] * other) for ring in range(rings)])
    corners = []
    for ring in range(rings - 1):
        for turn in range(around):
            a, b = ring * around + turn, ring * around + (turn + 1) % around
            corners += [(a, b, a + around), (b, b + around, a + around)]
    return points, np.array(corners)


ALONG = np.array([0.5, 0.0, -np.sqrt(0.75)])            # the way an arm of the figure hangs: outwards and down
UPPER, FORE = 28.0, 27.0                                # the lengths of its upper arm and its forearm
ORDER = ["spine_03", "upperarm_l", "upperarm_r", "thigh_l", "thigh_r"]


def joints_of() -> dict:
    found = {}
    for side, turned in (("l", 1.0), ("r", -1.0)):
        way = ALONG * (turned, 1.0, 1.0)
        shoulder = np.array([20.0 * turned, 0.0, 144.0])
        found.update({f"upperarm_{side}": shoulder, f"lowerarm_{side}": shoulder + UPPER * way, f"hand_{side}": shoulder + (UPPER + FORE) * way})
    return found


def figure(every: float = RING_CM, around: int = 16) -> dict:
    """A figure of five tubes that do not touch: a trunk from under the crotch to the neck's rim, two legs under it, and two
    straight arms that begin just beyond the shoulder seat. Each tube is held by one bone."""
    joints = joints_of()
    parts = [(tube((0, 0, 79), (0, 0, 150), 14.0, around, every), "spine_03"), (tube((10, 0, 0), (10, 0, 78), 7.0, around, every), "thigh_l"),
             (tube((-10, 0, 0), (-10, 0, 78), 7.0, around, every), "thigh_r")]
    for side in "lr":
        shoulder, way = joints[f"upperarm_{side}"], (joints[f"lowerarm_{side}"] - joints[f"upperarm_{side}"]) / UPPER
        parts.append((tube(shoulder + 12.5 * way, shoulder + (UPPER + FORE + 9.5) * way, 4.0, around, every), f"upperarm_{side}"))
    points, corners, bones, count = [], [], [], 0
    for (here, triangles), bone in parts:
        points.append(here)
        corners.append(triangles + count)
        bones += [ORDER.index(bone)] * len(here)
        count += len(here)
    points = np.concatenate(points)
    return {"points": points, "corners": np.concatenate(corners), "bones": np.array(bones)[:, None], "shares": np.ones((len(points), 1)), "order": ORDER, "joints": joints}


def placed(made: dict, sex: str = "Man") -> np.ndarray:
    return sp.places_of(made["points"], made["corners"], made["bones"], made["shares"], made["order"], made["joints"], sp.CUTS[sex])


def of(place: np.ndarray, made: dict, name: str) -> np.ndarray:
    """The middles of the triangles of one place."""
    return made["points"][made["corners"][place == sp.PLACES.index(name)]].mean(axis=1)


def test_the_twelve_places_have_the_names_and_the_order_the_game_reads():
    assert sp.PLACES == ("Neck", "Chest", "Trunk", "Hips", "UpperArms", "Forearms", "Wrists", "Hands", "Thighs", "Knees", "Shins", "Feet")
    assert sp.NAMES[0] == "PlayerBodySkin_Neck" and sp.NAMES[-1] == "PlayerBodySkin_Feet" and len(set(sp.NAMES)) == 12
    assert all(name.startswith("PlayerBodySkin_") for name in sp.NAMES)
    # the head's neck takes the head's skin, never the body's: the game puts the body's material on every name that holds PlayerBodySkin
    assert sp.HEAD_NECK == "PlayerHeadSkin_Neck" and "PlayerBodySkin" not in sp.HEAD_NECK
    assert set(sp.CUTS) == {"Man", "Woman"} and set(sp.CUTS["Man"]) == set(sp.CUTS["Woman"])


def test_every_triangle_has_one_place_and_every_place_is_one_piece_on_the_trunk_and_two_on_the_limbs():
    made = figure()
    for sex in ("Man", "Woman"):
        place = placed(made, sex)
        assert place.shape == (len(made["corners"]),) and place.min() == 0 and place.max() == len(sp.PLACES) - 1
        assert sp.wrong_with(place, made["corners"]) == []
        assert np.bincount(place, minlength=12).sum() == len(made["corners"]) and (np.bincount(place, minlength=12) > 0).all()


def test_the_trunk_and_the_legs_are_cut_at_the_heights_that_are_written_down():
    made = figure()
    for sex in ("Man", "Woman"):
        place, cuts = placed(made, sex), sp.CUTS[sex]
        for above, below, name in (("Chest", "Trunk", "chest|trunk"), ("Trunk", "Hips", "trunk|hips"), ("Thighs", "Knees", "thighs|knees"), ("Knees", "Shins", "knees|shins"),
                                   ("Shins", "Feet", "shins|feet")):
            assert of(place, made, above)[:, 2].min() == pytest.approx(cuts[name], abs=RING_CM), name
            assert of(place, made, below)[:, 2].max() == pytest.approx(cuts[name], abs=RING_CM), name
        line = sp.cut_lines(place, made["corners"], made["points"])["Knees|Shins"]
        assert line["low"] == pytest.approx(cuts["knees|shins"], abs=RING_CM) and line["high"] - line["low"] < 1e-6       # evened to a ring of the tube
        assert line["long"] == pytest.approx(2 * 2 * np.pi * 7.0, rel=0.03)                                                # round both legs


def test_the_neck_is_the_ring_of_skin_under_the_bodys_upper_rim():
    made = figure()
    place = placed(made)
    neck = of(place, made, "Neck")
    assert neck[:, 2].max() > 149.0 and neck[:, 2].min() == pytest.approx(150.0 - sp.NECK_RING_CM, abs=RING_CM)
    assert np.abs(neck[:, 0]).max() < 15.0            # on the trunk only: an arm's or a leg's open end is no neck


def test_an_arm_is_cut_along_its_own_line_and_the_elbow_is_the_forearms():
    made = figure()
    place, cuts = placed(made), sp.CUTS["Man"]
    shoulder, elbow, wrist = (made["joints"][f"{bone}_l"] for bone in ("upperarm", "lowerarm", "hand"))
    upper, fore = UPPER, FORE
    far = {name: sp.along_the_arm(here[here[:, 0] > 0], shoulder, elbow, wrist) for name in sp.ARM_PLACES for here in [of(place, made, name)]}
    assert far["UpperArms"].max() == pytest.approx(upper - cuts["above the elbow"], abs=RING_CM)
    assert far["Forearms"].min() == pytest.approx(upper - cuts["above the elbow"], abs=RING_CM)
    assert far["Forearms"].min() < upper < far["Forearms"].max()                                                    # the elbow lies in the forearm's place
    assert far["Wrists"].min() == pytest.approx(upper + fore - cuts["above the wrist"], abs=RING_CM)
    assert far["Hands"].min() == pytest.approx(upper + fore, abs=RING_CM)
    assert sp.along_the_arm(np.array([shoulder, elbow, wrist, wrist + (wrist - elbow)]), shoulder, elbow, wrist) == pytest.approx([0.0, upper, upper + fore, upper + 2 * fore])


def test_skin_the_arms_bones_do_not_hold_is_never_an_arms_place():
    made = figure()
    made["bones"][:] = ORDER.index("spine_03")
    place = placed(made)
    assert not np.isin(place, [sp.PLACES.index(name) for name in sp.ARM_PLACES]).any()


def test_a_coarser_level_takes_its_places_from_the_level_above_it():
    fine, coarse = figure(), figure(every=2.0, around=8)
    above = placed(fine)
    place = sp.places_from_above(coarse["points"], coarse["corners"], fine["points"], fine["corners"], above)
    assert sp.wrong_with(place, coarse["corners"]) == []
    for name in ("Trunk", "Knees", "Shins", "Forearms"):
        mine, theirs = of(place, coarse, name), of(above, fine, name)
        assert mine[:, 2].min() == pytest.approx(theirs[:, 2].min(), abs=2.0) and mine[:, 2].max() == pytest.approx(theirs[:, 2].max(), abs=2.0), name
    # the very same mesh gets the very same places
    assert np.array_equal(sp.places_from_above(fine["points"], fine["corners"], fine["points"], fine["corners"], above), above)


def test_a_triangle_that_stands_out_and_a_loose_piece_are_given_to_the_place_round_them():
    points, corners = tube((0, 0, 0), (0, 0, 20), 5.0)
    high = points[corners].mean(axis=1)[:, 2]
    labels = (high > 10.0).astype(np.int64)
    stray, loose = int(np.flatnonzero(high < 2.0)[0]), np.flatnonzero((high > 15.0) & (high < 16.0))[:2]
    labels[stray], labels[loose] = 1, 0
    evened, changed = sp.evened(labels, corners, points)
    assert np.array_equal(evened, (high > 10.0).astype(np.int64)) and changed >= 3
    assert sp.evened(evened, corners, points)[1] == 0                # and what is even stays as it is


def test_what_is_wrong_with_places_is_said():
    made = figure()
    place = placed(made)
    assert sp.wrong_with(place[:-1], made["corners"]) == [f"{len(place) - 1} places for {len(place)} triangles"]
    none = place.copy()
    none[none == sp.PLACES.index("Wrists")] = sp.PLACES.index("Forearms")
    assert sp.wrong_with(none, made["corners"]) == ["Wrists is 0 pieces of triangles and not 2"]
    torn = place.copy()
    torn[np.flatnonzero(place == sp.PLACES.index("Trunk"))[0]] = sp.PLACES.index("Feet")
    assert "Feet is 3 pieces of triangles and not 2" in sp.wrong_with(torn, made["corners"])
    assert sp.wrong_with(np.full(len(place), 12), made["corners"])[0].startswith("a triangle has the place")


def test_the_engine_holds_a_point_once_more_for_each_further_place_it_lies_in():
    points, corners = tube((0, 0, 0), (0, 0, 20), 5.0, around=16)
    place = (points[corners].mean(axis=1)[:, 2] > 10.0).astype(np.int64)
    smooth = [np.zeros((len(corners), 3, 3)), np.zeros((len(corners), 3, 2))]           # one direction and one picture place a point
    assert sp.engine_points(np.zeros(len(corners), np.int64), corners, smooth) == {"as one place": len(points), "in places": len(points), "more": 0}
    assert sp.engine_points(place, corners, smooth) == {"as one place": len(points), "in places": len(points) + 16, "more": 16}       # the ring of the cut


def test_a_heads_neck_reaches_over_the_throat_on_every_level_and_holds_nothing_of_its_eyes():
    points, corners = tube((0, 0, 140), (0, 0, 180), 6.0)
    eye, eye_corners = tube((3, -6, 150), (3, -6, 152), 1.0, around=6)                  # an eye that happens to hang low: not skin
    both, skin = np.concatenate([points, eye]), np.concatenate([np.ones(len(corners), bool), np.zeros(len(eye_corners), bool)])
    all_corners = np.concatenate([corners, eye_corners + len(points)])
    neck = sp.head_neck(both, all_corners, skin, neck_01_high=155.0)
    high = both[all_corners].mean(axis=1)[:, 2]
    line = 155.0 + sp.NECK_UP_TO
    assert sp.NECK_UP_TO >= 7.0 + 0.5                                   # a closed head piece ends at most 7 cm over the joint (`gear_line.md`)
    assert not neck[~skin].any() and neck[skin & (high < line - RING_CM)].all() and not neck[skin & (high > line + RING_CM)].any()
    # a coarse level is asked the same way, and its large triangles leave no skin under that height to the head, which a helm hides
    coarse, coarse_corners = tube((0, 0, 140), (0, 0, 180), 6.0, around=8, every=4.0)
    below = sp.head_neck(coarse, coarse_corners, np.ones(len(coarse_corners), bool), neck_01_high=155.0)
    assert below.any() and coarse[coarse_corners[~below]][:, :, 2].min() >= line and coarse[coarse_corners[below]][:, :, 2].max() < line + 4.0 + 1e-6


def test_a_narrow_place_is_kept_on_a_level_whose_triangles_are_wider_than_it():
    fine, coarse = figure(), figure(every=6.0, around=6)
    above = placed(fine)
    place = sp.places_from_above(coarse["points"], coarse["corners"], fine["points"], fine["corners"], above)
    count = np.bincount(place, minlength=12)
    assert count[sp.PLACES.index("Neck")] > 0 and count[sp.PLACES.index("UpperArms")] > 0 and count.sum() == len(coarse["corners"])
    assert sp.wrong_with(place, coarse["corners"]) == []


def test_a_cut_that_left_its_number_is_named():
    made = figure()
    place = placed(made)
    lines = sp.cut_lines(place, made["corners"], made["points"])
    cuts = {name: number for name, number in sp.CUTS["Man"].items() if name != "hips|thighs"}        # the figure's legs do not hang on its trunk
    assert sp.lines_wrong(lines, cuts) == [] and sp.lines_wrong(lines, sp.CUTS["Man"]) == ["Hips and Thighs do not touch"]
    moved = {**cuts, "trunk|hips": sp.CUTS["Man"]["trunk|hips"] + sp.LINE_CM + RING_CM}
    assert sp.lines_wrong(lines, moved) == [f"the cut Trunk|Hips lies from {lines['Trunk|Hips']['low']:.1f} to {lines['Trunk|Hips']['high']:.1f} cm and not within {sp.LINE_CM} of {moved['trunk|hips']}"]
    assert sp.lines_wrong({name: line for name, line in lines.items() if name != "Knees|Shins"}, cuts) == ["Knees and Shins do not touch"]


def test_the_cuts_lie_inside_the_linens_edges_by_number():
    """Heights on the middle body. A cut follows the mesh's own triangles, so its line lies up to LINE_CM about its number;
    `lines_wrong` refuses a body whose lines lie further off, and `skin_places.json` of a run holds where each came to lie."""
    for sex in ("Man", "Woman"):
        cuts, linen = sp.CUTS[sex], sp.LINEN[sex]
        # the shirt hides Trunk: under its neck slit and armholes by 2 cm and more, and over its hem
        assert cuts["chest|trunk"] + sp.LINE_CM <= min(linen["shirt's neck slit, lowest"], linen["shirt's armholes, lowest"]) - 2.0
        assert cuts["trunk|hips"] - sp.LINE_CM >= linen["shirt's hem, highest"] + 2.0
        # the trousers hide Hips, Thighs and Knees: under their upper edge by 2 cm and more, and over their ends
        assert cuts["trunk|hips"] + sp.LINE_CM <= linen["trousers' upper edge"] - 2.0
        assert cuts["knees|shins"] - sp.LINE_CM >= linen["trousers' ends"]
        # THE WRAPS DO NOT COVER SHINS WHOLE: their upper edge dips under the cut, which is why the linen's wraps hide nothing
        assert linen["wraps' upper edge, lowest"] < cuts["knees|shins"] - sp.LINE_CM
        assert cuts["shins|feet"] - sp.LINE_CM >= linen["wraps close round the leg from"] + 1.0
        assert cuts["hips|thighs"] + sp.LINE_CM < linen["crotch"] and cuts["thighs|knees"] - sp.LINE_CM > linen["knee joint"] > cuts["knees|shins"] + sp.LINE_CM
        assert cuts["chest|trunk"] > cuts["trunk|hips"] > cuts["hips|thighs"] > cuts["thighs|knees"] > cuts["knees|shins"] > cuts["shins|feet"] > 0.0


def test_a_bodys_levels_are_placed_one_after_the_other_and_a_level_of_the_same_triangles_has_the_same_places():
    fine, coarse, known = figure(), figure(every=2.0, around=8), []
    cuts = sp.CUTS["Woman"]
    first = sp.of_a_level(known, fine["points"], fine["corners"], fine["bones"], fine["shares"], fine["order"], fine["joints"], cuts)
    assert np.array_equal(first, placed(fine, "Woman")) and len(known) == 1
    moved = fine["points"] + (0.0, 0.0, 40.0)                # another shape of the same triangles: one of the sliders' ends
    assert sp.of_a_level(known, moved, fine["corners"], fine["bones"], fine["shares"], fine["order"], fine["joints"], cuts) is first and len(known) == 1
    below = sp.of_a_level(known, coarse["points"], coarse["corners"], coarse["bones"], coarse["shares"], coarse["order"], coarse["joints"], cuts)
    assert len(known) == 2 and np.array_equal(below, sp.places_from_above(coarse["points"], coarse["corners"], fine["points"], fine["corners"], first))
    told = sp.said(below, coarse["points"], coarse["corners"], [np.zeros((len(below), 3, 3))])
    assert list(told["triangles by place"]) == list(sp.PLACES) and sum(told["triangles by place"].values()) == len(below) and told["wrong"] == []
    assert told["points the engine holds"]["more"] > 0 and set(told["cuts, cm: lowest, highest, length"]) >= {"Chest|Trunk", "Trunk|Hips", "Knees|Shins"}
    assert sp.said(first, fine["points"], fine["corners"], [], cuts)["wrong"] == ["Hips and Thighs do not touch"]          # the figure's legs do not hang on its trunk
