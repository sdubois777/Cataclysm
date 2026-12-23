"""The models for what one sees when a skill is used: what they promise about their shapes and their movement, without Blender.

`skill_motion.ush` moves them in the game. It is read here and worked out in Python, corner by corner, so that the game moves
them the way the pictures of `skill_models.py` show them.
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


def hlsl_smoothstep(low, high, x):
    t = min(max((x - low) / (high - low), 0), 1)
    return t * t * (3 - 2 * t)


WORDS = {
    "float2": Row, "float3": Row, "sin": each(math.sin), "cos": each(math.cos), "abs": each(abs), "radians": each(math.radians),
    "saturate": each(lambda x: min(max(x, 0.0), 1.0)), "lerp": lambda a, b, t: a + (b - a) * t, "smoothstep": hlsl_smoothstep,
    "sign": lambda x: (x > 0) - (x < 0), "dot": lambda a, b: sum(x * y for x, y in zip(a.v, b.v, strict=True)), "min": min, "max": max,
    "normalize": lambda a: a / math.sqrt(sum(x * x for x in a.v)), "range": range, "Row": Row,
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
    define = re.search(r"#define TURNED\(q\) (.*)", text)
    text = text.replace(define.group(0), "")
    text = re.sub(r"([\w.]+) >= 0 \? 1 : -1", r"(1 if \1 >= 0 else -1)", text)
    text = re.sub(r"\bfalse\b", "False", re.sub(r"\btrue\b", "True", text))
    text = re.sub(r"for \(int k = 0; k < (\d+); k\+\+\)", r"for k in range(\1)", text)
    lines, deep, inline = [f"def TURNED(q): return {define.group(1)}"], 0, 0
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
        while head := re.match(r"(if|for)\b", piece):
            if head.group(1) == "for":
                first = piece.index(")") + 1
            else:
                depth = 0
                first = piece.index("(")
                while not first or depth or piece[first - 1] != ")":
                    depth += (piece[first] == "(") - (piece[first] == ")")
                    first += 1
            lines.append("    " * (deep + inline) + piece[:first] + ":")
            piece = piece[first:].strip()
            inline += bool(piece)
            if not piece:
                break
        if piece == "else":
            lines.append("    " * deep + "else:")
            continue
        if not piece:
            continue
        piece = re.sub(r"^(float[23]?|bool) ", "", piece.rstrip(";"))
        for one in parted(piece):
            one = one.strip()
            lines.append("    " * (deep + inline) + (one.replace("return ", "Moved = ") if one.startswith("return") else one))
        inline = 0
    return "\n".join(lines)


def in_the_game(one: shapes.Body, which, **numbers):
    """Where the game's material puts some corners, turned back into the model's own directions, and which way they face."""
    code = compile(as_python((MODELS / "skill_motion.ush").read_text()), "skill_motion", "exec")
    pairs, facing = shapes.further_places(one), shapes.directions(one.open, one.faces) * MIRROR
    known = {"Open": 1.0, "Look": (0, 0), "Turn": (0, 0, 0), "Grow": 1.0, "Reach": 1.0, "Sway": 0.0, "Beat": 0.0} | numbers
    known = {name: Row(*value) if isinstance(value, tuple) else value for name, value in known.items()}
    at, ways = [], []
    for k in which:
        start = one.open[k] * MIRROR
        names = dict(WORDS) | known | {"P": Row(*start), "N": Row(*facing[k]), "C": Row(one.sway[k], one.phase[k], one.kind[k], 1)}
        # `float3 p = P` copies in HLSL and not in Python.
        names |= {f"D{n + 1}": Row(*pair[k]) for n, pair in enumerate(pairs)}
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


@pytest.mark.parametrize(("parts", "grown", "reach"), [((20, 60, 200), 1.0, 1.0), ((-30, 90, -40), 0.6, 1.0), ((0, 0, 0), 0.3, 1.0), ((40, 10, 300), 1.0, 1.4)])
def test_the_game_bends_an_arm_as_the_pictures_show_it(parts, grown, reach):
    one = shapes.arm(2)
    which = some(one)
    at, ways = in_the_game(one, which, Turn=parts, Grow=grown, Reach=reach)
    wanted = shapes.bent(one.open, one.along, shapes.ARM_LONG, *parts, grown, reach)
    assert at == pytest.approx(wanted[which], abs=0.02)
    assert (ways * shapes.directions(wanted, one.faces)[which]).sum(1).mean() > 0.9


def test_the_game_bends_a_neck_with_its_mouth_as_the_pictures_show_it():
    one = shapes.necked_mouth(3)
    which = some(one, 90)
    at, _ = in_the_game(one, which, Turn=(-25, 60, -30), Reach=1.3, Open=0.4)
    wanted = shapes.bent(one.at(0.4), one.along, shapes.NECK_LONG, -25, 60, -30, 1.0, 1.3, "x")
    assert at == pytest.approx(wanted[which], abs=0.02)


@pytest.mark.parametrize("make", [shapes.large_eye, shapes.small_eye])
def test_the_game_shuts_an_eye_as_the_pictures_show_it(make):
    one = make(1)
    which = some(one, 90)
    at, _ = in_the_game(one, which, Open=0.35)
    assert at == pytest.approx(one.at(0.35)[which], abs=0.01)


@pytest.mark.parametrize(("make", "front", "up"), [(shapes.large_eye, 0, 2), (shapes.small_eye, 2, 0)])
def test_only_the_ball_turns_when_an_eye_looks_aside(make, front, up):
    one = make(1)
    ball = np.nonzero(one.kind > 0.5)[0]
    pupil = ball[one.open[ball, front].argmax()]
    lid = np.nonzero(one.kind < 0.5)[0][:5]
    still, _ = in_the_game(one, [pupil, *lid])
    risen, _ = in_the_game(one, [pupil, *lid], Look=(30.0, 0.0))
    aside, _ = in_the_game(one, [pupil, *lid], Look=(0.0, 30.0))
    assert abs(risen[0] - still[0])[up] > 0.4 * abs(still[0][front]) and abs(aside[0] - still[0])[1] > 0.4 * abs(still[0][front])
    assert np.allclose(risen[1:], still[1:]) and np.allclose(aside[1:], still[1:])


def test_nothing_moves_when_no_number_is_set():
    for one in (shapes.mouth(shapes.FLOOR, 1), shapes.arm(1), shapes.large_eye(1)):
        which = some(one, 30)
        at, _ = in_the_game(one, which)
        assert at == pytest.approx(one.open[which], abs=0.02)


# the shapes -----------------------------------------------------------------------------------------------------------------------


LIMITS = [
    ("swallow", lambda seed: shapes.mouth(shapes.SWALLOW, seed), 4000), ("floor mouth", lambda seed: shapes.mouth(shapes.FLOOR, seed), 600),
    ("neck", shapes.necked_mouth, 4000), ("eye", shapes.large_eye, 4000), ("small eye", shapes.small_eye, 600), ("arm", shapes.arm, 1000),
    ("small arm", lambda seed: shapes.arm(seed, 50.0, 0.30, 6, 16), 600),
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


@pytest.mark.parametrize("plan", [shapes.SWALLOW, shapes.FLOOR], ids=["swallow", "floor"])
def test_the_lips_meet_when_the_mouth_shuts_and_leave_it_wide_when_it_is_open(plan):
    m = shapes.Mouth(plan, 1)
    turn = np.linspace(0.3, np.pi - 0.3, 25)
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
        rings.setdefault(round(float(one.late[0]), 3), []).append(np.arctan2(root[2], root[1]))
    assert len(rings) == len(shapes.SWALLOW.teeth)
    for turns in rings.values():
        turns = np.sort(turns)
        assert np.diff(np.r_[turns, turns[0] + 2 * np.pi]).max() < 0.95


def test_a_lid_slides_over_the_ball_and_never_into_it():
    turn, share = np.meshgrid(np.linspace(0, 2 * np.pi, 60), np.linspace(0, 1, 30))
    for seed in (1, 2, 3):
        points, lid = shapes.lid_place(turn.ravel(), share.ravel(), seed)
        for part in (0.0, 0.5, 1.0):
            assert np.linalg.norm(shapes.about_y(points, lid * part), axis=1).min() > 1.0


def test_no_two_arms_of_a_ring_are_alike():
    thick = [shapes.arm_thickness(np.linspace(0, 0.9, 30), seed) for seed in (1, 2, 3, 4)]
    for a in range(4):
        for b in range(a):
            assert np.abs(thick[a] / thick[b] - 1).max() > 0.08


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
