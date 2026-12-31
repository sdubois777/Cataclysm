"""The sums of `tools/models/player_sliders_check.py`: how the game mixes the five bodies, and what the check measures on the mix."""

import math
import os
import pathlib
import sys

import numpy as np
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))
import player_sliders_check as check  # noqa: E402

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import metahuman_bodies as bodies  # noqa: E402


def tube(radius: float, rings: int = 9, around: int = 48, long: float = 8.0, along=(0.0, 0.0, 1.0)):
    """A round tube about the z axis (or, with `along` the x axis, lying): its points and its edges."""
    points, edges = [], []
    for ring in range(rings):
        for step in range(around):
            angle = 2 * math.pi * step / around
            flat = (radius * math.cos(angle), radius * math.sin(angle), long * ring / (rings - 1) - long / 2)
            points.append(flat if along[2] else (flat[2], flat[0], flat[1]))
            edges.append((ring * around + step, ring * around + (step + 1) % around))
            if ring:
                edges.append(((ring - 1) * around + step, ring * around + step))
    return np.array(points), np.array(edges)


def test_the_nine_places_are_the_middle_the_four_ends_and_the_four_corners():
    assert len(check.PLACES) == len(set(check.PLACES)) == 9 and set(check.PLACES) == {(w, m) for w in (-1, 0, 1) for m in (-1, 0, 1)}
    assert sorted(place for place in check.PLACES if check.is_corner(*place)) == [(-1, -1), (-1, 1), (1, -1), (1, 1)]
    assert check.place_name(1, -1) == "weight +1, muscle -1"


def test_the_ends_it_mixes_are_the_five_the_sums_make_of_what_the_body_tool_is_told():
    assert check.SEXES == tuple(bodies.SLIDER_FACES) and ("Middle", *check.ENDS) == check.ends.ENDS
    assert all(check.ends.FACES[sex][0] == face for sex, face in bodies.SLIDER_FACES.items())


def test_a_place_is_the_middle_plus_each_sliders_own_end_as_the_games_morph_targets_give_it():
    middle = np.array([[0.0, 0.0, 0.0], [1.0, 2.0, 3.0]])
    shapes = {"Middle": middle, "Weight_Low": middle + (-1.0, 0.0, 0.0), "Weight_High": middle + (4.0, 0.0, 0.0),
              "Muscle_Low": middle + (0.0, -2.0, 0.0), "Muscle_High": middle + (0.0, 3.0, 0.5)}
    assert check.mixed(shapes, 0, 0) == pytest.approx(middle)
    for which, place in (("Weight_Low", (-1, 0)), ("Weight_High", (1, 0)), ("Muscle_Low", (0, -1)), ("Muscle_High", (0, 1))):
        assert check.mixed(shapes, *place) == pytest.approx(shapes[which])
    # A CORNER IS THE SUM OF BOTH DIFFERENCES, and a slider half-way takes half of its own end and nothing of the other.
    assert check.mixed(shapes, 1, 1) == pytest.approx(middle + (4.0, 3.0, 0.5))
    assert check.mixed(shapes, -1, 1) == pytest.approx(middle + (-1.0, 3.0, 0.5))
    assert check.mixed(shapes, 0.5, -0.25) == pytest.approx(middle + (2.0, -0.5, 0.0))


def test_a_tape_round_a_tube_is_its_circumference_wherever_and_however_the_tube_lies():
    for along in ((0.0, 0.0, 1.0), (1.0, 0.0, 0.0)):
        points, edges = tube(5.0, along=along)
        assert check.girth(points, edges, np.array(along) * 0.7, along) == pytest.approx(2 * math.pi * 5.0, rel=0.002)
    points, edges = tube(5.0)
    # Points that may not be cut are not: a second, wider tube round the first changes nothing when it does not count.
    wide, wide_edges = tube(9.0)
    both, both_edges = np.concatenate([points, wide]), np.concatenate([edges, wide_edges + len(points)])
    counts = np.arange(len(both)) < len(points)
    assert check.girth(both, both_edges, (0, 0, 0.7), (0, 0, 1)) == pytest.approx(2 * math.pi * 9.0, rel=0.002)
    assert check.girth(both, both_edges, (0, 0, 0.7), (0, 0, 1), counts) == pytest.approx(2 * math.pi * 5.0, rel=0.002)
    assert check.girth(both, both_edges, (0, 0, 0.7), (0, 0, 1), reach=7.0) == pytest.approx(2 * math.pi * 5.0, rel=0.002)
    assert check.girth(points, edges, (0, 0, 30.0), (0, 0, 1)) == 0.0             # the plane misses the tube


def test_the_tape_spans_a_hollow_as_a_real_tape_does():
    assert check.hull_length([(0, 0), (4, 0), (4, 3), (2, 0.5), (0, 3)]) == pytest.approx(4 + 3 + 4 + 3)
    assert check.hull_length([(0, 0), (1, 1)]) == 0.0


TALL = check.ends.TALL
BUST_AT, WAIST_AT, HIP_AT = 0.73 * TALL, 0.63 * TALL, 0.52 * TALL


def figure(ribs=(14.0, 11.6), waist=(12.5, 10.0), hip=(19.5, 12.0), bust=(15.5, 13.5), belt=None, hand=None) -> tuple:
    """(points, which of them no arm holds) of a trunk made of level rings half a centimetre apart, each an ellipse: (half the width,
    half the depth) at the bust, under it (`ribs`), at the waist, 7.5 cm under it (`belt`), 15 cm under it (`hand`) and at the hip,
    straight between them; and two arms beside it, which no tape may go round."""
    marks = sorted([(0.0, hip), (HIP_AT, hip), (WAIST_AT, waist), (BUST_AT - check.UNDER_THE_BUST, ribs), (BUST_AT, bust), (150.0, ribs),
                    *([(WAIST_AT - 7.5, belt)] if belt else []), *([(WAIST_AT - 15.0, hand)] if hand else [])])
    heights = np.arange(0.0, 150.01, 0.5)
    across, deep = (np.interp(heights, [mark[0] for mark in marks], [mark[1][axis] for mark in marks]) for axis in range(2))
    turn = np.linspace(0.0, 2 * math.pi, 96, endpoint=False)
    trunk = np.stack([np.outer(across, np.cos(turn)), np.outer(deep, np.sin(turn)), np.repeat(heights[:, None], 96, axis=1)], axis=2).reshape(-1, 3)
    arm = np.stack([4.0 * np.cos(turn), 4.0 * np.sin(turn)], axis=1)
    arms = np.array([(side * 32.0 + x, y, height) for side in (-1, 1) for height in np.arange(80.0, 140.0, 0.5) for x, y in arm])
    return np.concatenate([trunk, arms]), np.arange(len(trunk) + len(arms)) < len(trunk)


def around(half_width: float, half_depth: float) -> float:
    """The length of an ellipse (Ramanujan's second sum)."""
    share = ((half_width - half_depth) / (half_width + half_depth)) ** 2
    return math.pi * (half_width + half_depth) * (1 + 3 * share / (10 + math.sqrt(4 - 3 * share)))


def test_the_trunk_is_measured_level_with_the_floor_at_its_own_bust_waist_and_hip_and_no_arm_counts():
    points, no_arm = figure()
    for sex in ("Woman", "Man"):
        found = check.trunk_shape(points, no_arm, sex)
        assert set(found) == {*check.TRUNK, "hip width"} and check.TRUNK == ("bust", "under the bust", "waist", "7.5 under", "15 under", "hip")
        # WIDTH, DEPTH AND THE TAPE of each level, and the height it lies at: a woman's bust where she stands out most, a man's at 0.728.
        for name, (half_width, half_depth), height in (("bust", (15.5, 13.5), BUST_AT), ("under the bust", (14.0, 11.6), BUST_AT - 7.9), ("waist", (12.5, 10.0), WAIST_AT),
                                                       ("hip", (19.5, 12.0), HIP_AT)):
            width, depth, tape, at = found[name]
            assert (width, depth) == pytest.approx((2 * half_width, 2 * half_depth), abs=0.5) and tape == pytest.approx(around(half_width, half_depth), rel=0.015), (sex, name)
            assert at == pytest.approx(height, abs=1.0) or name == "hip"
        assert found["7.5 under"][3] == pytest.approx(found["waist"][3] - 7.5) and found["15 under"][3] == pytest.approx(found["waist"][3] - 15.0)
        assert found["waist"][2] < found["7.5 under"][2] < found["15 under"][2] < found["hip"][2] and found["hip width"] == pytest.approx(39.0, abs=0.3)
    # WITH THE ARMS COUNTED the tape goes round all three: that is what `no_arm` keeps out.
    assert check.trunk_shape(points, np.ones(len(points), bool), "Man")["bust"][0] > 70.0
    # Where nothing lies there is nothing to measure.
    assert all(math.isnan(value) for value in check.level(points, no_arm, 170.0))


def test_the_arms_points_are_those_the_arms_bones_hold():
    skin = {"spine_03": (np.array([0, 1]), np.array([1.0, 0.5])), "upperarm_l": (np.array([1, 2]), np.array([0.5, 0.4])), "hand_r": (np.array([3]), np.array([1.0])),
            "clavicle_l": (np.array([2]), np.array([0.6])), "lowerarm_twist_01_l": (np.array([2]), np.array([0.2]))}
    assert check.arm_share(skin, 5).tolist() == pytest.approx([0.0, 0.5, 0.6, 1.0, 0.0])
    assert (check.arm_share(skin, 5) < check.NO_ARM).tolist() == [True, False, False, False, True]


def nine(shape) -> dict:
    """The nine places, each a trunk of its own: `shape(weight, muscle)` gives what `figure` takes."""
    return {place: check.trunk_shape(*figure(**shape(*place)), "Woman") for place in check.PLACES}


def grown(weight: int, muscle: int, more: dict | None = None) -> dict:
    """A trunk every measure of which grows with weight and a little with muscle."""
    add = 3.0 * weight + 0.5 * muscle
    return {"ribs": (14.0 + add, 11.6 + add), "waist": (12.5 + add, 10.0 + add), "hip": (19.5 + add, 12.0 + add), "bust": (15.5 + add, 13.5 + add), **(more or {})}


def test_a_womans_ribs_are_held_between_round_and_flat_at_every_place():
    """The owner, 2026-12-30: "now their ribs are way too wide? it's weird, especially on the skinnier ones." Told girths gave 1.4 to 1.6."""
    assert check.RIBS == (1.10, 1.35) and check.ribs_faults(nine(grown)) == []
    wide = check.ribs_faults(nine(lambda weight, muscle: grown(weight, muscle, {"ribs": (16.5, 11.0)} if weight < 0 else None)))
    assert len(wide) == 3 and all(fault.startswith("weight -1, muscle") and fault.endswith("as wide as deep, not 1.10 to 1.35") and fault.split()[7] > "1.35" for fault in wide)
    barrel = check.ribs_faults(nine(lambda weight, muscle: grown(weight, muscle, {"ribs": (12.5, 12.5)} if (weight, muscle) == (1, 1) else None)))
    assert len(barrel) == 1 and barrel[0].startswith("weight +1, muscle +1: the ribs are 1.0") and barrel[0].endswith("as wide as deep, not 1.10 to 1.35")


def test_the_line_from_waist_to_hip_grows_with_weight_at_every_muscle():
    """The owner, 2026-12-31: "There's something weird with the womens' waist/hips. Like they aren't changing proportions correctly"."""
    assert check.weight_faults(nine(grown)) == []
    # THE THIN ONE IS WIDER 7.5 CM UNDER HER WAIST THAN THE MIDDLE ONE.
    crosses = check.weight_faults(nine(lambda weight, muscle: grown(weight, muscle, {"belt": (17.0, 11.0)} if weight < 0 else None)))
    assert [fault.split(":")[0] for fault in crosses] == ["7.5 under"] * 3 and all("does not grow with weight at muscle" in fault for fault in crosses)
    assert check.weight_faults(nine(lambda weight, muscle: grown(weight if muscle < 1 else 0, muscle)))[0].startswith("waist: does not grow with weight at muscle +1")


def test_muscle_may_take_two_centimetres_off_a_girth_of_the_line_and_no_more():
    """Decided on 2026-12-31: a woman with little muscle is a little softer just above the hip, and 1.8 cm less at the middle is natural."""
    assert check.AGAINST_MUSCLE == 2.0 and check.muscle_faults(nine(grown)) == []

    def soft(drop: float):
        """Little muscle makes the hand under the waist `drop` cm longer round than it is at the middle."""
        return nine(lambda weight, muscle: grown(weight, muscle, {"belt": (15.2 + 3.0 * weight + 0.5 * muscle, 10.8 + 3.0 * weight + 0.5 * muscle),
                                                                  "hand": (17.3 + 3.0 * weight + (drop / 2.9 if muscle < 0 else 0.0), 11.6 + 3.0 * weight)}))

    places = soft(1.8)
    falls = places[(0, -1)]["15 under"][2] - places[(0, 0)]["15 under"][2]
    assert 1.2 < falls < 2.0 and check.muscle_faults(places) == []
    much = check.muscle_faults(soft(4.0))
    assert [fault.split(":")[0] for fault in much] == ["15 under"] * 3 and "gets smaller with muscle by more than 2.0 cm at weight -1" in much[0]


def test_a_mans_hips_are_narrower_than_a_womans_at_every_place_and_not_far_over_his_waist():
    """The owner, 2026-12-31: "Men generally have more narrow hips, so keep that in mind"."""
    women = nine(grown)
    men = nine(lambda weight, muscle: grown(weight, muscle, {"hip": (17.0 + 3.0 * weight, 12.0 + 3.0 * weight), "waist": (14.5 + 3.0 * weight, 10.5 + 3.0 * weight)}))
    assert check.MANS_HIP == 1.27 and check.mens_hip_faults(men, women) == []
    assert check.mens_hip_faults(women, women)[0] == f"the man's hip is {women[(0, 0)]['hip'][2] / women[(0, 0)]['waist'][2]:.3f} of his waist at the middle, more than 1.27"
    wide = {**men, (-1, 1): women[(0, 0)]}
    assert check.mens_hip_faults(wide, women) == [f"weight -1, muscle +1: the man's hips are {women[(0, 0)]['hip width']:.1f} cm wide, the woman's {women[(-1, 1)]['hip width']:.1f}"]


def test_a_neck_that_gapes_and_a_skull_that_changes_are_named():
    closed = {"WomanB": dict.fromkeys(check.PLACES, 0.0), "WomanA": {**dict.fromkeys(check.PLACES, 0.001), (1, -1): 0.031}}
    assert check.SEAM == 0.02 and check.seam_faults(closed) == ["WomanA, weight +1, muscle -1: the neck's seam gapes 0.031 cm"]
    # A HEAD: its crown, two ears, and a chin that may do what it likes.
    head = np.array([(0.0, 0.0, 180.5), (-8.0, 0.0, 168.0), (8.0, 0.0, 168.0), (0.0, -9.0, 158.0)])
    stiff = np.array([0, 1, 2])
    moved = {"Middle": head, "Weight_High": head + (0.0, 2.0, -1.5), "Muscle_Low": head + np.array([(0, 0, 0), (0, 0, 0), (0, 0, 0), (0.0, -1.0, -2.0)])}
    assert check.skull_moved(moved, stiff) == pytest.approx(0.0)
    larger = {**moved, "Weight_Low": head * 1.03}
    assert check.skull_moved(larger, stiff) == pytest.approx(12.5 * 0.03) and check.SKULL == 0.1
    assert check.skull_faults({"ManB": 0.0, "ManC": 0.375}) == ["ManC: the crown moves 0.38 cm against the ears between the five ends"]


def test_every_rule_is_asked_of_what_was_measured_and_a_rule_between_the_sexes_waits_for_both():
    women = {"trunk": nine(grown), "seam": {"WomanB": dict.fromkeys(check.PLACES, 0.0)}, "skull": {"WomanB": 0.0}}
    assert len(check.RULES) == 6 and check.rules({"Woman": women}) == dict.fromkeys(check.RULES, [])
    men = {"trunk": nine(lambda weight, muscle: grown(-weight, muscle)), "seam": {"ManB": dict.fromkeys(check.PLACES, 0.5)}, "skull": {"ManB": 0.3}}
    broken = check.rules({"Man": men, "Woman": women})
    assert [rule for rule, faults in broken.items() if faults] == [check.RULES[1], check.RULES[3], check.RULES[4], check.RULES[5]]
    assert all(fault.startswith("Man, ") for fault in broken[check.RULES[1]]) and len(broken[check.RULES[4]]) == 9


# ------------------------------------------------------------------------------------------------ the ends that stand on this machine

#: Where the ends stand that `tools/metahuman_bodies.py --shapes S` made: Epic's MetaHuman files, outside every repository.
SHAPES = pathlib.Path(os.environ.get("CATACLYSM_PLAYER_SHAPES", "C:/pc1_shots/bodies/shapes"))


@pytest.fixture(scope="module")
def made():
    """{sex: the ends the sums make, now, of the parts that stand on this machine}: what the rules are asked of. A change of the sums
    is seen here before any file is written again."""
    missing = [name for sex in check.SEXES for name in check.ends.missing(SHAPES, sex)]
    if missing:
        pytest.skip(f"no parts of the body's sliders at {SHAPES / 'parts'} ({missing[0]} is missing): tools/metahuman_bodies.py --shapes S makes them")
    return {sex: check.ends.ends_of(SHAPES / "parts", sex)[0] for sex in check.SEXES}


@pytest.fixture(scope="module")
def stand(made):
    """What `measured` finds on those ends, and which rules they break."""
    found = check.measured(SHAPES, ends_made=made)
    return found, check.rules(found)


def test_the_file_of_each_sex_holds_what_the_sums_make_of_the_parts_that_stand(made):
    """The game's bodies are made from the file. One that is older than the sums would be measured by nothing."""
    for sex, now in made.items():
        file = check.ends.file_of(SHAPES, sex)
        assert file.is_file(), f"{file} is missing: python tools/models/player_slider_ends.py {SHAPES} makes it"
        held = np.load(file)
        assert set(held.files) == set(now) and max(float(np.abs(held[name] - now[name]).max()) for name in now) < 1e-6, f"{file} is older than the sums: make it again"


def test_the_ends_that_stand_have_a_womans_ribs_between_round_and_flat_at_all_nine_places(stand):
    found, broken = stand
    assert broken[check.RULES[0]] == [] and len(found["Woman"]["trunk"]) == 9


def test_the_ends_that_stand_grow_from_waist_to_hip_with_weight_at_every_muscle(stand):
    assert stand[1][check.RULES[1]] == []


def test_the_ends_that_stand_lose_at_most_two_centimetres_of_a_girth_to_muscle(stand):
    assert stand[1][check.RULES[2]] == []


def test_the_ends_that_stand_give_a_man_narrower_hips_than_a_woman_at_all_nine_places(stand):
    assert stand[1][check.RULES[3]] == []


def test_the_ends_that_stand_have_a_closed_neck_for_every_face_at_all_nine_places(stand):
    found, broken = stand
    assert broken[check.RULES[4]] == [] and {face for here in found.values() for face in here["seam"]} == set(bodies.FACES)


def test_the_ends_that_stand_have_one_skull_a_face(stand):
    found, broken = stand
    assert broken[check.RULES[5]] == [] and {face for here in found.values() for face in here["skull"]} == set(bodies.FACES)


def test_limbs_are_cut_square_to_their_bones_and_only_the_left_sides_points_count():
    arm, edges = tube(4.0, long=30.0, along=(1.0, 0.0, 0.0))
    right = arm * (-1.0, 1.0, 1.0)
    points, both = np.concatenate([arm + (20.0, 0, 0), right - (20.0, 0, 0)]), np.concatenate([edges, edges + len(arm)])
    held_by = ["upperarm_twist_01_l"] * len(arm) + ["upperarm_twist_01_r"] * len(arm)
    joints = {"upperarm_l": (6.0, 0, 0), "lowerarm_l": (34.0, 0, 0)}
    found = check.limb_girths(points, both, joints, held_by)
    assert found["upper arm"] == pytest.approx(2 * math.pi * 4.0, abs=0.1) and found["thigh"] is None
    assert set(found) == set(check.CUTS)


@pytest.mark.parametrize(("bone", "part"), [
    ("upperarm_twist_01_l", "arm_l"), ("hand_r", "arm_r"), ("index_03_bulge_l", "arm_l"), ("middle_metacarpal_r", "arm_r"), ("thumb_02_l", "arm_l"),
    ("clavicle_l", "trunk"), ("clavicle_pec_r", "trunk"), ("pelvis", "trunk"), ("spine_04", "trunk"), ("neck_01", "trunk"),
    ("thigh_twist_01_l", "leg_l"), ("calf_kneeBack_r", "leg_r"), ("indextoe_01_l", "leg_l"), ("middletoe_02_r", "leg_r"), ("ball_l", "leg_l")])
def test_every_bone_belongs_to_the_trunk_an_arm_or_a_leg(bone, part):
    assert check.part_name(bone) == part


def test_a_point_counts_only_when_it_is_deep_and_deeper_than_at_the_middle():
    depth, before = np.array([0.0, 0.9, 1.2, 1.2, 3.0, 3.0]), np.array([0.0, 0.0, 0.0, 0.5, 1.5, 2.5])
    assert check.newly_inside(depth, before).tolist() == [False, False, True, False, True, False]


def test_triangles_named_the_wrong_way_round_are_turned_outward():
    points = np.array([(0.0, 0, 0), (1.0, 0, 0), (0.0, 1, 0), (0.0, 0, 1)]) + 5.0
    out = np.array([(0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3)])
    assert check.outward(points, out).tolist() == out.tolist()
    assert check.outward(points, out[:, ::-1]).tolist() == out.tolist()


def test_the_report_names_every_place_its_trunk_every_rule_and_what_stands_inside_what():
    found = {"Woman": {"trunk": nine(grown), "seam": {"WomanB": dict.fromkeys(check.PLACES, 0.0004)}, "skull": {"WomanB": 0.0}}}
    broken = {**dict.fromkeys(check.RULES, []), check.RULES[1]: ["Woman, hip: does not grow with weight at muscle +0: [1.0, 1.0, 2.0]"]}
    inside = {"corner": True, "triangles that cut": "12 against 3 at the middle",
              "pairs": {"leg_l in leg_r": {"newly": 7, "deepest": 1.84}, "arm_l in trunk": {"newly": 0, "deepest": 0.0}}}
    limbs = {"Woman": {"places": {"weight +1, muscle +1": dict.fromkeys(check.CUTS, 30.5)}, "inside": {"weight +1, muscle +1": inside}}}
    text = check.report(found, broken, limbs)
    middle = found["Woman"]["trunk"][(0, 0)]
    assert f"{middle['hip'][2]:.1f}/{middle['hip'][0]:.1f}" in text and "1.21" in text and "WomanB 0.0004" in text and "WomanB 0.000" in text
    assert f"BROKEN  {check.RULES[1]}\n          Woman, hip: does not grow with weight at muscle +0" in text and f"HOLDS   {check.RULES[0]}" in text
    assert "weight +1, muscle +1 (corner): leg_l in leg_r: 7 / 1.84 | 12 against 3 at the middle" in text and "arm_l in trunk" not in text and "30.5" in text
    # WITHOUT BLENDER the limbs are left out, and nothing is said of them.
    assert "THE LIMBS" not in check.report(found, broken) and "INSIDE ANOTHER PART" not in check.report(found, broken)


def test_it_refuses_a_folder_inside_a_repository_and_says_which_ends_are_missing(tmp_path, capsys):
    (tmp_path / "repository" / ".git").mkdir(parents=True)
    assert check.main([str(tmp_path / "repository" / "bodies")]) == 2 and "REFUSED" in capsys.readouterr().out
    assert check.main([]) == 2 and check.main(["--blender"]) == 2
    away = tmp_path / "away"
    (away / "shapes" / "parts" / "ManB").mkdir(parents=True)
    (away / "shapes" / "Man_ends.npz").write_bytes(b"x")
    assert check.main([str(away)]) == 1
    said = capsys.readouterr().out
    assert "Woman_ends.npz" in said and "'Man_ends.npz'" not in said and "Base_Body.fbx" in said and not (away / "shapes" / "sliders").exists()
