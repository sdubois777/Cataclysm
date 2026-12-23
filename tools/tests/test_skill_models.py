"""The models for what one sees when a skill is used: what they promise about their shapes and their movement, without Blender.

`skill_mouth.ush` and `skill_eye.ush` move them in the game. They are read here and worked out in Python, corner by corner, so
that the game moves them the way the pictures of `skill_models.py` show them.
"""

from __future__ import annotations

import math
import pathlib
import re
import sys

import pytest

np = pytest.importorskip("numpy")
MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
sys.path.insert(0, str(MODELS))

import skill_shapes as shapes  # noqa: E402

MIRROR = np.array((1.0, -1.0, 1.0))  # Unreal's y runs the other way


# a few lines of HLSL in Python --------------------------------------------------------------------------------------------------


class Row:
    """A float2, float3 or float4 with its swizzles."""

    def __init__(self, *values):
        flat = []
        for value in values:
            flat += value.v if isinstance(value, Row) else [float(value)]
        object.__setattr__(self, "v", flat)

    def __getattr__(self, name):
        if name.startswith("_") or set(name) - set("xyzwrgba"):
            raise AttributeError(name)
        picked = [self.v["xyzwrgba".index(letter) % 4] for letter in name]
        return picked[0] if len(picked) == 1 else Row(*picked)

    def __setattr__(self, name, value):
        given = value.v if isinstance(value, Row) else [value] * len(name)
        for letter, one in zip(name, given, strict=True):
            self.v["xyzwrgba".index(letter) % 4] = float(one)

    def _with(self, other, do):
        other = other.v if isinstance(other, Row) else [other] * len(self.v)
        return Row(*(do(a, b) for a, b in zip(self.v, other, strict=True)))

    def __add__(self, o):
        return self._with(o, lambda a, b: a + b)

    def __sub__(self, o):
        return self._with(o, lambda a, b: a - b)

    def __rsub__(self, o):
        return self._with(o, lambda a, b: b - a)

    def __mul__(self, o):
        return self._with(o, lambda a, b: a * b)

    def __truediv__(self, o):
        return self._with(o, lambda a, b: a / b)

    __radd__, __rmul__ = __add__, __mul__


def each(do):
    return lambda x: Row(*map(do, x.v)) if isinstance(x, Row) else do(x)


WORDS = {
    "float2": Row, "float3": Row, "sin": each(math.sin), "cos": each(math.cos), "abs": each(abs), "radians": each(math.radians),
    "saturate": each(lambda x: min(max(x, 0.0), 1.0)), "lerp": lambda a, b, t: a + (b - a) * t,
    "normalize": lambda a: a / math.sqrt(sum(x * x for x in a.v)), "Row": Row,
}


def parted(text):
    """`a = f(x, y), b = 2` as its two halves: commas inside brackets part nothing."""
    out, depth, last = [], 0, 0
    for k, letter in enumerate(text):
        depth += (letter in "([{") - (letter in ")]}")
        if letter == "," and not depth:
            out.append(text[last:k])
            last = k + 1
    return [*out, text[last:]]


def as_python(text):
    text = re.sub(r"//.*", "", text)
    text = re.sub(r"= ([PN])(?=[,;])", r"= Row(\1)", text)  # HLSL copies here, and Python does not
    text = re.sub(r"([\w.]+) >= 0 \? 1 : -1", r"(1 if \1 >= 0 else -1)", text)
    lines, deep = [], 0
    for piece in re.findall(r"[{}]|[^{};]+;?", text):
        piece = piece.strip()
        if not piece:
            continue
        if piece == "{":
            deep += 1
            continue
        if piece == "}":
            deep -= 1
            continue
        inline = 0
        if piece.startswith("if"):
            depth, end = 1, piece.index("(") + 1
            while depth:
                depth += (piece[end] == "(") - (piece[end] == ")")
                end += 1
            lines.append("    " * deep + piece[:end] + ":")
            piece, inline = piece[end:].strip(), 1
        elif piece == "else":
            lines.append("    " * deep + "else:")
            continue
        for one in parted(re.sub(r"^float[23]? ", "", piece.rstrip(";"))) if piece else []:
            lines.append("    " * (deep + inline) + re.sub(r"^return ", "Moved = ", one.strip()))
    return "\n".join(lines)


def in_the_game(one: shapes.Body, which, kind="mouth", Open=1.0, Look=(0.0, 0.0), LooksUp=0.0):
    """Where the game's material puts some corners, turned back into the model's own directions, and which way they face."""
    code = compile(as_python((MODELS / f"skill_{kind}.ush").read_text(encoding="utf-8")), kind, "exec")
    rows, facing = shapes.further_places(one, kind), shapes.directions(one.open, one.faces) * MIRROR
    # Which picture places the material gives to which word: the head of each text says so.
    given = {"A": 3, "B": 4, "C": 5} if kind == "mouth" else {"A": 1}
    at, ways = [], []
    for k in which:
        start = one.open[k] * MIRROR
        names = WORDS | {"P": Row(*start), "N": Row(*facing[k]), "Open": Open, "Look": Row(*Look), "LooksUp": LooksUp}
        names |= {word: Row(*rows[place - 1][k]) for word, place in given.items()}
        exec(code, names)  # noqa: S102 - our own file
        at.append((start + names["Moved"].v) * MIRROR)
        ways.append(np.array(names["Facing"].v) * MIRROR)
    return np.array(at), np.array(ways)


def some(one, count=60):
    return np.random.default_rng(3).choice(len(one.open), min(count, len(one.open)), replace=False)


# the movement ---------------------------------------------------------------------------------------------------------------------


@pytest.mark.parametrize("share", [1.0, 0.7, 0.3, 0.0])
def test_the_game_shuts_a_mouth_as_the_pictures_show_it(share):
    one = shapes.mouth(shapes.SWALLOW, 1)
    which = some(one)
    at, _ = in_the_game(one, which, Open=share)
    assert at == pytest.approx(one.at(share)[which], abs=0.01)


def test_a_shut_mouths_corners_face_as_its_shut_faces_do():
    one = shapes.mouth(shapes.SWALLOW, 2)
    which = some(one)
    _, ways = in_the_game(one, which, Open=0.0)
    assert (ways * shapes.directions(one.shut, one.faces)[which]).sum(1).min() > 0.999


@pytest.mark.parametrize("make", [shapes.large_eye, shapes.small_eye])
def test_the_game_shuts_an_eye_as_the_pictures_show_it(make):
    one = make(1)
    which = some(one, 90)
    at, _ = in_the_game(one, which, "eye", Open=0.35)
    assert at == pytest.approx(one.at(0.35)[which], abs=0.01)


@pytest.mark.parametrize(("make", "front", "up"), [(shapes.large_eye, 0, 2), (shapes.small_eye, 2, 0)])
def test_only_the_ball_turns_when_an_eye_looks_aside(make, front, up):
    one = make(1)
    ball = np.nonzero(one.part == 1)[0]
    pupil = ball[one.open[ball, front].argmax()]
    which = [pupil, *np.nonzero(one.part != 1)[0][::9]]  # the thin second lid is among them
    still, _ = in_the_game(one, which, "eye", LooksUp=float(front == 2))
    risen, _ = in_the_game(one, which, "eye", LooksUp=float(front == 2), Look=(30.0, 0.0))
    aside, _ = in_the_game(one, which, "eye", LooksUp=float(front == 2), Look=(0.0, 30.0))
    far = 0.4 * abs(still[0][front])
    assert abs(risen[0] - still[0])[up] > far
    # Toward Unreal's +Y, which is the model's own -Y.
    assert (aside[0] - still[0])[1] < -far
    assert np.allclose(risen[1:], still[1:]) and np.allclose(aside[1:], still[1:])


def test_nothing_moves_when_a_mouth_and_an_eye_are_wide_open():
    for one, kind in ((shapes.mouth(shapes.FLOOR, 1), "mouth"), (shapes.large_eye(1), "eye")):
        which = some(one, 30)
        at, _ = in_the_game(one, which, kind)
        assert at == pytest.approx(one.open[which], abs=0.001)


# what each corner tells the game's material ---------------------------------------------------------------------------------------


@pytest.mark.parametrize("plan", [shapes.SWALLOW, shapes.FLOOR], ids=["swallow", "floor"])
def test_a_tooths_corners_know_their_root_and_their_ring_and_the_flesh_knows_none(plan):
    one = shapes.mouth(plan, 1)
    rows = shapes.further_places(one, "mouth")
    root, ring = np.c_[rows[0], rows[1][:, 0]] * 100 * MIRROR, rows[1][:, 1]
    tooth = ring >= 0
    assert sorted(set(ring)) == [-1.0, *range(len(plan.teeth))]
    assert np.all(rows[0][~tooth] == 0) and np.all(rows[1][~tooth] == (0, -1))
    far = np.linalg.norm(one.open - root, axis=1)
    for k, (_, _, long, *_) in enumerate(plan.teeth):
        # No corner lies further from the root than the longest tooth of its ring reaches.
        assert 0.4 * long < far[ring == k].max() / plan.size * 100 < 1.25 * long
    assert one.pale[~tooth].max() == 0 and one.pale[tooth].max() > 0.9


def test_an_eyes_parts_are_told_apart_and_both_lids_meet():
    for make in (shapes.large_eye, shapes.small_eye):
        one = make(1)
        assert set(one.part) == ({0.0, 1.0, 2.0, 3.0, 4.0} if make is shapes.large_eye else {0.0, 1.0, 2.0, 3.0})
        assert np.all(one.lid[one.part == 2] > 0) and np.all(one.lid[one.part == 3] < 0) and np.all(one.lid[one.part == 1] == 0)
        assert one.glow[one.part == 1].max() == 1 and one.glow[one.part != 1].max() == 0


def test_every_number_of_a_colour_lies_between_none_and_full():
    for one in (shapes.mouth(shapes.SWALLOW, 1), shapes.large_eye(1), shapes.arm(1)):
        colours = shapes.corner_colours(one)
        assert colours.shape == (len(one.open), 4) and colours.min() >= 0 and colours.max() <= 1


def test_an_arms_rings_stand_evenly_so_that_it_bends_evenly():
    one = shapes.arm(1)
    heights = np.unique(one.along.round(6))
    assert len(heights) >= 31 and np.ptp(np.diff(heights[:-1])) < 1e-4


# the shapes -----------------------------------------------------------------------------------------------------------------------


LIMITS = [
    ("swallow", lambda seed: shapes.mouth(shapes.SWALLOW, seed), 4000), ("floor mouth", lambda seed: shapes.mouth(shapes.FLOOR, seed), 600),
    ("neck", shapes.necked_mouth, 4000), ("eye", shapes.large_eye, 4000), ("small eye", shapes.small_eye, 600), ("arm", shapes.arm, 1000),
    ("small arm", lambda seed: shapes.arm(seed, 50.0, 0.30, 6, 16), 600),
    ("lash", shapes.lash, 1000), ("edge", shapes.edge_teeth, 4000),
    ("spear", shapes.spear, 1000), ("leech", shapes.leech, 600), ("moon", shapes.moon, 4000),
]


@pytest.mark.parametrize(("make", "most"), [row[1:] for row in LIMITS], ids=[row[0] for row in LIMITS])
def test_every_seed_stays_inside_the_limit_of_triangles_and_gives_another_shape(make, most):
    made = [make(seed) for seed in (1, 1, 2, 3)]
    assert max(one.triangles() for one in made) <= most
    assert np.array_equal(made[0].open, made[1].open) and np.array_equal(made[0].shut, made[1].shut)
    assert len(made[0].open) != len(made[2].open) or not np.allclose(made[0].open, made[2].open)


@pytest.mark.parametrize("make", [row[1] for row in LIMITS], ids=[row[0] for row in LIMITS])
def test_each_corner_of_each_face_has_its_place_in_the_picture(make):
    one = make(1)
    assert [len(face) for face in one.faces] == [len(place) for place in one.places]
    spots = np.array([spot for place in one.places for spot in place])
    assert spots.min() >= 0 and spots.max() <= 1
    assert max(max(face) for face in one.faces) < len(one.open)


@pytest.mark.parametrize("sides", [4, 5, 6, 9])
def test_no_face_of_an_arm_runs_across_the_seam_of_the_picture(sides):
    # The first feelers had four sides, and one face of each showed the whole picture turned over.
    one = shapes.arm(1, sides=sides)
    high = shapes.BOXES["arm"][3]
    for face in one.places:
        assert face[1][1] - face[0][1] == pytest.approx(0.94 * high / sides)


@pytest.mark.parametrize("plan", [shapes.SWALLOW, shapes.FLOOR], ids=["swallow", "floor"])
def test_the_lips_meet_when_the_mouth_shuts_and_leave_it_wide_when_it_is_open(plan):
    m = shapes.Mouth(plan, 1)
    turn = np.linspace(0.3, np.pi - 0.3, 60)
    # Where the rim is torn a gap may stay.
    turn = turn[np.maximum(m.marks(turn, m.tears), m.marks(-turn, m.tears)) < 0.05]
    inner = m.share_at(plan.line[plan.lip - 1][1])
    (upper, upper_shut), (lower, lower_shut) = m.place(turn, inner), m.place(-turn, inner)
    assert ((upper - lower)[:, 1]).min() > 0.35 * plan.size
    assert (upper_shut - lower_shut)[:, 1].max() < 0.06 * plan.size


@pytest.mark.parametrize("seed", [1, 2, 3])
def test_the_teeth_stand_in_closed_rings_and_point_into_the_mouth(seed):
    """The project owner, 2026-12-23: "Make the teeth make sense and have a ton of them circling the entire inside of the mouth"."""
    m = shapes.Mouth(shapes.SWALLOW, seed)
    teeth = shapes.mouth_teeth(m)
    assert len(teeth) >= 100
    rings = {}
    for one in teeth:
        root, tip = one.open[:3].mean(0), one.open[-1]
        assert np.hypot(*tip[1:]) < np.hypot(*root[1:]), "it points out of the mouth"
        if one.ring[0] == 0:
            # SHUT, the first ring comes out from between the lips: its root lies behind its tip.
            assert one.shut[-1][0] > one.shut[:3].mean(0)[0] + 5
        rings.setdefault(round(float(one.late[0]), 3), []).append(np.arctan2(root[2], root[1]))
    assert len(rings) == len(shapes.SWALLOW.teeth)
    for turns in rings.values():
        turns = np.sort(turns)
        assert np.diff(np.r_[turns, turns[0] + 2 * np.pi]).max() < 0.95


def volume(one: shapes.Body) -> float:
    """What the faces enclose; below nought when they look inward."""
    p = one.open
    return sum(p[f[0]] @ np.cross(p[f[k]], p[f[k + 1]]) for f in one.faces for k in range(1, len(f) - 1)) / 6


@pytest.mark.parametrize("make", [shapes.spear, shapes.leech], ids=["spear", "leech"])
def test_spear_and_leech_face_outward(make):
    assert volume(make(1)) > 0


@pytest.mark.parametrize("seed", [1, 2, 3])
def test_the_moon_is_a_closed_ball_of_four_metres_that_faces_outward_on_every_side(seed):
    one = shapes.moon(seed)
    skin = (one.part == 0) & (one.phase == 0) & (np.linalg.norm(one.open, axis=1) > 0)
    assert 390 < np.ptp(one.open[:, 1]) < 440 and 390 < np.ptp(one.open[:, 2]) < 440
    moon = [f for f in one.faces if len(f) == 4 and max(f) < 6 * 14 * 14 + 2 and all(skin[list(f)])]
    assert len(moon) == 6 * 14 * 14
    edges = {}
    for f in moon:
        for a, b in zip(f, (*f[1:], f[0]), strict=True):
            edges[a, b] = edges.get((a, b), 0) + 1
    assert max(edges.values()) == 1 and all((b, a) in edges for a, b in edges), "it has a gap, or a side that looks inward"
    assert volume(one) > 0


def test_the_moons_eye_stands_out_of_the_moon_and_its_skin_does_not_move_with_the_lids():
    one = shapes.moon(1)
    ball = one.open[one.part == 1]
    assert ball[:, 0].max() > one.open[(one.part == 0)][:, 0].max() - 25
    skin = slice(0, 6 * 14 * 14 + 2)  # the moon itself; the flesh round the eye goes a little with the lids
    assert np.allclose(one.at(0.0)[skin], one.open[skin])


def test_the_spears_hooks_point_backwards():
    one = shapes.spear(1)
    first = 26 * 7 + 7 * 6 + 1  # after the shaft and the point
    count = 4 * 6 + 1
    hooks = [one.open[first + k * count : first + (k + 1) * count] for k in range(9)]
    assert first + 9 * count == len(one.open)
    for k, hook in enumerate(hooks):
        assert np.hypot(*hook[-1][1:]) > np.hypot(*hook[:4].mean(0)[1:]) + 3
        assert hook[-1][0] < hook[8:12].mean(0)[0] - (1 if k == 5 else 3)  # the sixth is broken off, so it bends less


def test_the_teeth_of_a_holes_edge_hide_below_the_floor_and_bite_over_the_hole():
    one = shapes.edge_teeth(1)
    tooth = one.ring >= 0
    tips = np.nonzero(tooth & (np.linalg.norm(one.open - one.root, axis=1) > 18))[0]
    assert one.open[tooth, 2].max() < 6 and np.median(one.open[tips, 2]) < -12
    assert np.median(np.hypot(*one.shut[tips, :2].T)) < 0.85 * shapes.EDGE and one.shut[tips, 2].max() > 8


def test_a_lid_slides_over_the_ball_and_never_into_it():
    turn, share = np.meshgrid(np.linspace(0, 2 * np.pi, 60), np.linspace(0, 1, 30))
    for seed in (1, 2, 3):
        points, lid = shapes.lid_place(turn.ravel(), share.ravel(), seed)
        for part in (0.0, 0.5, 1.0):
            assert np.linalg.norm(shapes.about_y(points, lid * part), axis=1).min() > 1.0


def test_the_lash_is_as_long_as_an_arm_and_ends_in_a_claw_of_bone():
    one = shapes.lash(1)
    assert one.open[:, 2].min() == pytest.approx(0, abs=1) and one.open[:, 2].max() == pytest.approx(shapes.ARM_LONG, abs=1)
    bone = one.pale > 0.5
    assert one.open[bone, 2].min() > 0.9 * shapes.ARM_LONG and one.open[~bone, 2].max() < 0.95 * shapes.ARM_LONG


def test_the_whips_handle_is_thirty_centimetres_and_the_hand_grips_at_the_middle_of_its_axes():
    one = shapes.handle()
    assert np.ptp(one.open[:, 0]) == pytest.approx(30, abs=0.5) and one.open[:, 0].min() < -7 and one.open[:, 0].max() > 7
    assert one.triangles() <= 600


def test_the_wand_is_forty_centimetres_and_no_two_parts_of_the_picture_overlap():
    one = shapes.wand()
    assert np.ptp(one.open[:, 0]) == pytest.approx(40, abs=0.5) and one.triangles() <= 600 and shapes.plait().triangles() <= 600
    boxes = list(shapes.BOXES.values())
    for k, (x, y, wide, high) in enumerate(boxes):
        assert 0 <= x and x + wide <= 1 and 0 <= y and y + high <= 1
        for a, b, c, d in boxes[:k]:
            assert x + wide <= a or a + c <= x or y + high <= b + 1e-9 or b + d <= y + 1e-9


def test_the_thin_lid_hides_in_the_flesh_and_lies_over_the_iris_before_the_thick_lids_meet():
    one = shapes.large_eye(1, 1.0)
    film = one.part == 4
    side = lambda at: np.degrees(np.arctan2(at[film, 1], at[film, 0]))  # noqa: E731
    assert np.abs(side(one.open)).min() > 60
    across = side(one.at(0.35))
    assert across.min() < -shapes.IRIS and across.max() > shapes.IRIS
    assert np.linalg.norm(one.at(0.35)[film], axis=1).min() > 1.0


def test_an_eye_in_the_ground_has_no_strands_and_the_hanging_ones_are_of_different_length():
    assert shapes.large_eye(1, hangs=False).triangles() < shapes.large_eye(1).triangles()
    assert np.linalg.norm(shapes.large_eye(1, 1.0, False).open, axis=1).max() < 1.7


def test_no_two_arms_of_a_ring_are_alike():
    thick = [shapes.arm_thickness(np.linspace(0, 0.9, 30), seed) for seed in (1, 2, 3, 4)]
    for a in range(4):
        for b in range(a):
            assert np.abs(thick[a] / thick[b] - 1).max() > 0.08


def _fine_mouth(around, down):
    corners, faces, _, m = shapes.fine_mouth(shapes.SWALLOW, 1, around, down)
    return m.world(corners), faces


FINE = {
    "mouth": (_fine_mouth, lambda: shapes.mouth_skin(shapes.Mouth(shapes.SWALLOW, 1))), "arm": (lambda a, d: shapes.fine_arm(1, a, d), lambda: shapes.arm(1)),
    "lids": (lambda a, d: shapes.fine_lids(1, 0.0, a, d), lambda: shapes._lids(30, np.linspace(0, 1, 20), 1)), "neck": (shapes.fine_neck, lambda: shapes.neck_skin(1, 12, 30)),
    "film": (lambda a, d: shapes.fine_film(a, d), lambda: shapes._film(12, 8)), "ball": (shapes.fine_ball, lambda: shapes._ball(20, (10, 40, 80))), "tooth": (shapes.fine_tooth, lambda: shapes.body(*[shapes.tooth(6, (0, 0.2, 0.6))[k] for k in (0, 0, 1, 2)])),
    "handle": (shapes.fine_handle, shapes.handle), "wand": (shapes.fine_wand, shapes.wand),
}


@pytest.mark.parametrize("name", FINE)
def test_a_fine_shape_faces_the_same_way_as_the_light_one_it_is_photographed_onto(name):
    # The arm's, the neck's and the lids' once faced inward: their pictures then held normals from the wrong side, and they were black.
    fine, light = FINE[name][0](40, 80), FINE[name][1]()
    outward = [sum(np.dot(p[f[0]], np.cross(p[f[k]], p[f[k + 1]])) for f in faces for k in range(1, len(f) - 1)) for p, faces in (fine[:2], (light.open, light.faces))]
    assert outward[0] * outward[1] > 0


def test_a_direction_survives_being_folded_into_two_numbers():
    way = np.random.default_rng(1).normal(size=(200, 3))
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    two = shapes.eight_sided(way)
    high = 1 - np.abs(two).sum(1)
    back = np.c_[two, high]
    low = high < 0
    back[low, :2] = (1 - np.abs(two[low][:, ::-1])) * np.where(two[low] >= 0, 1, -1)
    back /= np.linalg.norm(back, axis=1, keepdims=True)
    assert np.allclose(back, way)
