"""The Voidling: a small eldritch horror, all of its surface made from nothing by this script.

Black wet skin that runs into pale flesh round one wide mouth, which opens where a head would be; eyes on its back; thin
tentacles in place of fingers, on its back and from its hips. It is built on the joints of a skeleton that a file outside
the repository names, so it walks and strikes with that skeleton's clips. The front is towards minus y and the lengths are
centimetres, before the game makes it 0.7 of its size.

TWO PARTS. `skin(joints)` is the same for every Voidling, so its pictures are made once. `dress(skin, seed)` says where eyes,
teeth and tentacles go, and every seed gives another one: each is a small finished piece that is set down on the skin, so a
new Voidling needs no new picture and no new material.
"""

from __future__ import annotations

import json
import pathlib
from dataclasses import dataclass, field

import numpy as np
from field import Ball, Cone, Field, Tube, spline
from pieces import frame

FINGERS = ("thumb", "index", "middle", "ring", "pinky")
MOUTH_MIDDLE = np.array((0.0, -7.0, 138.0))
MOUTH_TILT = 44.0
MOUTH_WIDE, MOUTH_HIGH = 23.0, 15.5
#: The rings of teeth from the lip inward: how many, how deep below the lip, how long, and how much wider than high the ring is.
TEETH = ((30, 1.0, 10.5, 1.5), (34, 4.6, 8.6, 1.5), (36, 8.6, 7.2, 1.5), (32, 12.4, 6.2, 1.5), (26, 16.0, 5.2, 1.45))


def joints_from(path) -> dict[str, np.ndarray]:
    """Joint places from a file written outside the repository; its y is turned round, as Unreal's is the other way.

    Only the joints the body today has a bone for: the skeleton names more, but a point that hangs on one of those stays
    behind when the body moves. The places of the others are kept under `more/<name>`, to shape things after them.
    """
    rows = json.loads(pathlib.Path(path).read_text())
    return {("" if row.get("in_body", True) else "more/") + row["name"]: np.array([row["pos"][0], -row["pos"][1], row["pos"][2]]) for row in rows}


def mouth_axes():
    """Where the mouth looks, the direction to its upper lip, and its side."""
    t = np.radians(MOUTH_TILT)
    return np.array((0, -np.sin(t), np.cos(t))), np.array((0, np.cos(t), np.sin(t))), np.array((1.0, 0, 0))


def lip(turn, scale=1.0, sink=0.0):
    """A point of the lip: `turn` 0 is the left corner, half a circle later the right one, the upper lip between them."""
    out, back, side = mouth_axes()
    turn = np.asarray(turn, float)[..., None]
    uneven = 1 + 0.08 * np.sin(3 * turn + 0.7) + 0.06 * np.sin(5 * turn)
    ring = MOUTH_WIDE * np.cos(turn) * side + MOUTH_HIGH * np.sin(turn) * back
    return MOUTH_MIDDLE + scale * uneven * ring + out * (1.7 * np.sin(turn * 4 + 1.0) + 0.9 * np.sin(turn * 7) - sink)


@dataclass
class Piece:
    """One finished piece set down on the skin."""

    kind: str
    place: np.ndarray
    out: np.ndarray
    size: float
    turn: float = 0.0
    bone: str | None = None
    path: np.ndarray | None = None
    hung: list = field(default_factory=list)
    sway: float = 0.0


def in_mouth(p):
    """Whether a point of the skin lies on the lip or in the mouth, where neither an eye nor a tentacle may grow."""
    out, back, side = mouth_axes()
    off = np.asarray(p) - MOUTH_MIDDLE
    if off @ out > -9:
        return np.hypot(off @ side / MOUTH_WIDE, off @ back / MOUTH_HIGH) < 1.28
    # DEEPER DOWN ONLY THE HOLLOW COUNTS: the creature's back lies behind it.
    return min(float(shape(np.asarray(p)[None])[0]) for shape in mouth_hollow()) < 1.5


def mouth_hollow():
    """The two hollows of the mouth: the wide one the teeth stand in and the throat below it, which goes on into the dark."""
    out, _, _ = mouth_axes()
    return (Ball(MOUTH_MIDDLE - out * 6, (MOUTH_WIDE * 0.84, MOUTH_HIGH * 0.86, 14), (MOUTH_TILT, 0, 0)),
            Ball(MOUTH_MIDDLE - out * 18, (10.5, 7.5, 13), (MOUTH_TILT, 0, 0)))


def skin(j) -> Field:
    """The body without what grows on it. One leg and one arm are thicker, there is no waist, and one side lies open."""
    f = Field((-78, -44, -4), (78, 46, 164), 0.5)
    # the trunk: a sagging sack from the shoulders to the hips
    f.add(Ball(j["pelvis"] + (1, 0, 0), (16, 12, 11)), 6, "pelvis")
    f.add(Ball((3, -3, 97), (18, 14.5, 15)), 8, "spine_01")
    f.add(Ball((0, 1, 110), (20, 15, 14)), 8, "spine_02")
    f.add(Ball((0, 5, 121), (25, 17, 17)), 8, "spine_03")
    f.add(Ball((-3, 13, 128), (19, 12, 13)), 8, "spine_03")
    f.add(Ball((0, -1, 130), (25, 17.5, 11)), 7, "neck_01")
    f.add(Ball((-1, 9, 139), (23, 9.5, 13), (-28, 0, 0)), 6, "head")
    f.add(Ball((-9, 14, 137), (9, 8, 9)), 4, "head")
    for x, y, z, r, long in ((9, -11, 88, 6.5, 11), (-3, -12, 83, 5, 10), (-11, -7, 86, 4.5, 8), (15, 2, 84, 6, 9)):
        f.add(Ball((x, y, z), (r, r * 0.9, long)), 4, "pelvis")
    for s, x in (("l", 1), ("r", -1)):
        up, low, hand = j[f"upperarm_{s}"], j[f"lowerarm_{s}"], j[f"hand_{s}"]
        arm = 1.18 if s == "r" else 0.9
        f.add(Cone((x * 12, 3, 125), up, 11, 7.5), 9, f"clavicle_{s}")
        f.add(Ball(up + (x * 1, 1, 1), np.array((8.5, 8.5, 7.5)) * arm), 6, f"upperarm_{s}")
        f.add(Cone(up, low, 6.4 * arm, 4.0 * arm), 5, f"upperarm_{s}")
        f.add(Ball(up * 0.45 + low * 0.55 + (x * 2, 3, 0), np.array((4.4, 4.2, 7)) * arm), 3, f"upperarm_{s}")
        f.add(Ball(low + (x, 3, 0), 3.7 * arm), 2, f"lowerarm_{s}")
        f.add(Cone(low, hand, 4.4 * arm, 3.6 * arm), 4, f"lowerarm_{s}")
        f.add(Ball(low * 0.6 + hand * 0.4 + (x * 2.0, 1.5, 0), np.array((5.2, 5.2, 11)) * arm, (0, -14 * x, 0)), 4, f"lowerarm_{s}")
        f.add(Ball(hand + (0, -1.5, -3), np.array((4.2, 6.2, 5.6)) * arm), 4, f"hand_{s}")
        # the legs: the left one swollen, the right one thin with a spur at its heel
        hip, knee, foot, toe = (j[f"{n}_{s}"] for n in ("thigh", "calf", "foot", "ball"))
        leg = 1.5 if s == "l" else 0.80
        # THE FLESH DOES NOT FOLLOW THE BONES: the knee stands out in front, and below it the leg goes back to a high heel
        # before it comes forward to the foot, so that it bends twice where a person's bends once.
        front = knee + (x * 2.5, -6.0, 3.0)
        heel = foot * 0.72 + knee * 0.28 + (x * 0.5, 10.5, 0)
        f.add(Cone(hip, front, 8.2 * leg, 4.0 * leg), 6, f"thigh_{s}")
        f.add(Ball(hip * 0.60 + knee * 0.40 + (x * 4, 2, 0), np.array((6, 7.5, 12)) * leg, (0, 9 * x, 0)), 4, f"thigh_{s}")
        f.add(Ball(front, np.array((3.4, 3.4, 4.4)) * leg), 2.5, f"calf_{s}")
        f.add(Cone(front, heel, 3.9 * leg, 2.5 * leg), 3, f"calf_{s}")
        f.add(Ball(front * 0.6 + heel * 0.4 + (x, 2.0, 0), np.array((3.6, 4.6, 8)) * leg, (-22, 0, 0)), 3, f"calf_{s}")
        f.add(Cone(heel, foot + (0, 0, -1), 2.6 * leg, 2.5 * leg), 2.5, f"calf_{s}")
        f.add(Tube(spline((heel, heel + (x * 0.5, 5, 3), heel + (x * 1.5, 8, 11)), 7), np.linspace(2.6, 0.5, 7) * (0.7 + 0.3 * leg)), 2, f"calf_{s}")
        if s == "l":
            for part, bone in (((9, 5, -8), "thigh_l"), ((6, 7, -20), "thigh_l"), ((10, -3, -17), "thigh_l")):
                f.add(Ball(hip + part, (5.5, 5.0, 6.5)), 3, bone)
        f.add(Cone(foot + (0, 3, -2.4), toe + (0, -1, 3.4), 3.2 * leg, 3.0 * leg), 3, f"foot_{s}")
        for side in (-1, 0, 1):
            start, tip = toe + (side * 2.6 * leg, -1, 3.2), toe + (side * 7.0 + x * 1.5, -14 + abs(side) * 3, 0.8)
            f.add(Tube(spline((start, (start + tip) / 2 + (0, 0, 2.6), tip), 6), np.linspace(2.5 * leg, 0.6, 6)), 1.4, f"ball_{s}")
    # the back: a row of knuckles that is not straight
    for k, z in enumerate(np.arange(80, 126, 5.4)):
        bone = "pelvis" if z < 88 else "spine_01" if z < 98 else "spine_02" if z < 110 else "spine_03"
        p, _ = f.hit((1.8 * np.sin(k * 1.1), 44, z), (0, -1, 0))
        f.add(Cone(p + (0, -1, 0.8), p + (0, 1.8 + k % 2, -1.2), 2.7, 1.4), 1.3, bone)
    # the open side: ribs that stand free over a hollow
    f.cut(Ball((-14, -13, 107), (11, 11, 13), (0, 12, 0)), 3)
    for k in range(5):
        z = 116 - 4.9 * k
        row = [(-20 + k * 0.4, 5, z + 2), (-23.5 + k * 0.5, -5, z), (-19 + k * 0.5, -14.5, z - 3.4), (-10 - k * 0.9, -17.5 + 0.7 * k, z - 6)]
        f.add(Tube(spline(row[: 4 if k % 2 else 3], 12), np.linspace(2.0, 0.8, 12)), 1.5, "spine_02" if k > 1 else "spine_03")
    # the lip stands out over the chest: a groove below it
    f.cut(Tube(lip(np.linspace(np.pi * 0.98, np.pi * 2.02, 20), 1.24, 8.5), 3.6), 3.0)
    # folds of the belly that hang over each other
    for x, y, z, wide, turn in ((4, -13, 99, 13, 8), (-2, -14, 91, 12, -10), (8, -12, 84, 10, 14)):
        f.add(Ball((x, y, z), (wide, 6.5, 5.0), (24, turn, 0)), 2.2, "spine_01" if z > 88 else "pelvis")
    # strands of flesh that run from the lip to the shoulders and the chest
    for turn, end, bone in ((0.35, (30, -1, 127), "clavicle_l"), (2.75, (-31, -1, 127), "clavicle_r"), (3.7, (-17, -11, 118), "spine_03"),
                            (4.3, (-6, -14, 108), "spine_03"), (5.0, (7, -15, 104), "spine_03"), (5.8, (19, -10, 114), "spine_03")):
        a = lip(turn, 1.02)
        mid = (a + np.array(end)) / 2 + mouth_axes()[0] * 1.5
        f.add(Tube(spline((a, mid, end), 9), 1.9 + 0.7 * np.sin(np.linspace(0, 6, 9))), 2.6, bone)
    # the mouth: the upper lip hangs on the head's bone, so it opens and closes with it
    out, _, _ = mouth_axes()
    for half, bone in ((np.linspace(-0.05, np.pi + 0.05, 18), "head"), (np.linspace(np.pi, 2 * np.pi, 18), "neck_01")):
        f.add(Tube(lip(half), 3.3 + 0.8 * np.sin(half * 5 + 1)), 3.5, bone)
    for shape, soft in zip(mouth_hollow(), (2.0, 3.0), strict=True):
        f.cut(shape, soft)
    return f


def _tentacle(rng, f, start, out, long, thick, droop, bone, sway, kind="tentacle", steps=14):
    """A tentacle that leaves the skin at `start` along `out`, sinks, waves and curls up at its end."""
    way = np.array(out, float) / np.linalg.norm(out)
    aside = np.cross(way, (0.02, 0.01, 1.0))
    aside /= np.linalg.norm(aside)
    row, p = [np.array(start, float) - way * thick * 1.0], np.array(start, float)
    phase, curl = rng.uniform(0, 2 * np.pi), rng.uniform(-1, 1)
    for k in range(steps):
        row.append(p)
        t = k / steps
        wave = np.sin(phase + t * 8.5) * (0.25 + 0.55 * t)
        way = way + aside * (curl * 0.15 + wave * 0.5) + np.array((0, 0, 1.0)) * (-droop * 0.34 * (1 - t) + 0.42 * t * t * droop)
        way /= np.linalg.norm(way)
        p = p + way * long / steps
        # not into the body: a step that would end inside the skin turns away from it
        deep = float(f.at(p[None])[0])
        if k > 1 and deep < thick * 1.2:
            push = f.slope(p[None])[0]
            p = p + push * (thick * 1.2 - deep)
            way = way + push * 0.35
            way /= np.linalg.norm(way)
    return Piece(kind, np.array(start, float), np.array(out, float), thick, 0.0, bone, spline(row, 40), [], sway)


def build_of(seed: int) -> dict[str, float]:
    """How heavy each part of one Voidling is, 1 being the body as the script draws it. No two of a pack are built alike."""
    # NOT DRAWN AT RANDOM: two random draws may fall close together. The square roots of primes spread any few numbers in
    # a row evenly over each range, so the creatures of one pack are always apart.
    share = iter(np.sqrt((2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37)) * seed % 1)

    def between(low, high):
        return float(low + (high - low) * next(share))

    heavy = between(-0.2, 0.2)
    out = {"mouth": between(0.76, 1.28), "hump": 1 + heavy + between(-0.08, 0.12), "belly": 1 + heavy + between(-0.12, 0.2)}
    # ONE ARM AND ONE LEG ARE ALWAYS CLEARLY THE STRONGER: two alike would make it a person again.
    for bit, limb, weak, strong in ((1, "arm", (0.60, 0.95), (1.25, 1.75)), (2, "leg", (0.70, 0.95), (1.05, 1.40))):
        sides = ("l", "r") if seed & bit else ("r", "l")
        out[f"{limb}_{sides[0]}"], out[f"{limb}_{sides[1]}"] = between(*strong), between(*weak)
    return out | {"rings": between(3.7, 5.4), "teeth": between(0.86, 1.14), "close": between(0.92, 1.12)}


def shaped(corners, share, names, j, seed: int) -> np.ndarray:
    """The corners moved to that build: each bone draws what hangs on it nearer to its own line or further from it.

    The line itself stays, so every clip still fits, and a corner between two bones moves by its share of both.
    """
    how, moved = build_of(seed), np.array(corners, float)
    line = {"pelvis": ("spine_01", "belly"), "spine_01": ("spine_02", "belly"), "spine_02": ("spine_03", "hump"), "spine_03": ("neck_01", "hump")}
    for s in ("l", "r"):
        line |= {f"upperarm_{s}": (f"lowerarm_{s}", f"arm_{s}"), f"lowerarm_{s}": (f"hand_{s}", f"arm_{s}"),
                 f"thigh_{s}": (f"calf_{s}", f"leg_{s}"), f"calf_{s}": (f"foot_{s}", f"leg_{s}")}
    for k, name in enumerate(names):
        if name in ("head", "neck_01"):
            away = corners - MOUTH_MIDDLE
            more = how["mouth"] - 1
        elif name in line:
            end, part = line[name]
            way = j[end] - j[name]
            way = way / np.linalg.norm(way)
            away = corners - j[name]
            away = away - np.outer(away @ way, way)
            more = how[part] - 1
        else:
            continue
        moved += share[:, k : k + 1] * away * more
    return moved


def teeth(rng, f: Field, seed: int) -> list[Piece]:
    """Closed rings of teeth all round the mouth, one behind the other down into the throat, like a lamprey's.

    Every tooth stands on the wall of the mouth, points to the mouth's middle and a little down the throat, and is bent that
    way. Each ring is shorter and closer than the one before it and stands half a tooth further round. About one tooth in
    twelve is broken, crooked or missing; none is missing in the first ring, which has to look closed.
    """
    out, back, side = mouth_axes()
    how = build_of(seed)
    made = []
    round_ = np.linspace(0, 2 * np.pi, 97)
    rings = round(how["rings"])
    for ring, (count, sink, long, wide) in enumerate(TEETH[:rings]):
        count = round(count * how["close"])
        # EVEN STEPS ALONG THE GUM as it is, not of the angle: the mouth is an uneven oval, and its corners would get few teeth.
        ways = np.cos(round_)[:, None] * wide * side + np.sin(round_)[:, None] * back
        gum = np.array([f.hit(MOUTH_MIDDLE - out * sink, way)[0] for way in ways])
        # THE BODY'S OWN WAY OF STANDING draws its left corner apart, so more teeth stand there (seen 2026-12-23).
        stretch = 1 + 0.55 * np.exp(-((((round_[1:] + np.pi) % (2 * np.pi) - np.pi) / 0.75) ** 2))
        gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(gum, axis=0), axis=1) * stretch)]
        for k in range(count):
            turn = np.interp((k + 0.5 * (ring % 2) + rng.uniform(-0.12, 0.12)) / count % 1, gone / gone[-1], round_)
            fault = rng.random() * 36
            if fault < 1 and ring:
                continue
            middle = MOUTH_MIDDLE - out * (sink + rng.uniform(-0.4, 0.4))
            outward = np.cos(turn) * wide * side + np.sin(turn) * back
            root, wall = f.hit(middle, outward)
            inward = middle - root
            room = np.linalg.norm(inward)
            lean = inward / room - out * 0.38
            # IT GROWS OUT OF THE GUM and does not lie on it.
            lean = lean / np.linalg.norm(lean)
            lean = lean + wall * max(0.0, 0.55 - lean @ wall) + rng.normal(0, 0.30 if fault < 2 else 0.05, 3)
            lean = lean / np.linalg.norm(lean)
            size = min(long * how["teeth"], 0.64 * room) * rng.uniform(0.88, 1.12)
            broken = 2 <= fault < 3
            kind = "tooth_broken" if broken and ring < 2 else f"tooth_{5 if ring == rings - 1 else ring + 1}" if ring else "tooth"
            x, y, _ = frame(lean).T
            made.append(Piece(kind, root - lean * 0.12 * size, lean, size * (0.55 if broken and ring > 1 else 1), np.arctan2(out @ x, -(out @ y))))
    return made


def dress(f: Field, j, seed: int) -> list[Piece]:
    """Where the eyes, teeth and tentacles of one Voidling sit. The same seed gives the same one."""
    rng = np.random.default_rng(seed)
    out, back, side = mouth_axes()
    pieces: list[Piece] = []
    pieces += teeth(rng, f, seed)
    # EYES: one large, a few of middle size, many small, none in a row
    taken: list[tuple[np.ndarray, float]] = []

    def eye(centre, turns, rises, size, bones=None):
        for _ in range(40):
            a, b = np.radians(rng.uniform(*turns)), np.radians(rng.uniform(*rises))
            towards = -np.array((np.sin(a) * np.cos(b), np.cos(a) * np.cos(b), np.sin(b)))
            try:
                p, n = f.hit(np.array(centre) - towards * 60, towards)
            except ValueError:
                continue
            if in_mouth(p):
                continue
            if all(np.linalg.norm(p - q) > (size + r) * 1.45 for q, r in taken):
                taken.append((p, size))
                kind = rng.choice(("eye_open", "eye_half", "eye_slit"), p=(0.5, 0.33, 0.17) if size > 1.6 else (0.4, 0.3, 0.3))
                pieces.append(Piece(kind if size < 4 else "eye_open", p, n + rng.normal(0, 0.1, 3), size, rng.uniform(-0.5, 0.5), bones))
                return

    hump = (-2, 8, 124)
    eye(hump, (-50, 50), (20, 55), rng.uniform(5.6, 6.6))
    for _ in range(int(rng.integers(3, 5))):
        eye(hump, (-125, 125), (0, 62), rng.uniform(3.0, 3.9))
    for _ in range(int(rng.integers(9, 14))):
        eye(hump, (-150, 150), (-20, 65), rng.uniform(1.2, 1.9))
    arm = rng.choice(("l", "r"))
    middle = j[f"lowerarm_{arm}"] * rng.uniform(0.3, 0.7) + j[f"upperarm_{arm}"] * 0.4
    eye(middle, (-150, 150), (0, 40), rng.uniform(1.4, 2.2))
    eye(j[f"lowerarm_{'r' if arm == 'l' else 'l'}"] * 0.6 + j[f"hand_{'r' if arm == 'l' else 'l'}"] * 0.4, (-180, 180), (-10, 30), rng.uniform(1.0, 1.7))
    # TENTACLES on the back
    count = int(rng.integers(9, 13))
    for k in range(count):
        turn = np.radians((k + 0.5) / count * 250 - 125 + rng.uniform(-10, 10))
        up = np.radians(rng.uniform(-5, 50))
        way = np.array((np.sin(turn) * np.cos(up), np.cos(turn) * np.cos(up), np.sin(up)))
        p, _ = f.hit(np.array((0, 7, 122)) + way * 60, -way)
        if any(np.linalg.norm(p - q) < r * 1.6 + 2 for q, r in taken):
            p, _ = f.hit(np.array((0, 7, 116)) + way * 60, -way)
        long = rng.uniform(40, 74)
        if in_mouth(p):
            continue
        pieces.append(_tentacle(rng, f, p, way + (0, 0, 0.35), long, 1.3 + long * 0.021, rng.uniform(0.7, 1.15), None, 1.0))
    # and from the hips, between and round the legs
    count = int(rng.integers(8, 11))
    for k in range(count):
        turn = np.radians(k / count * 360 + rng.uniform(-14, 14))
        way = np.array((np.sin(turn), np.cos(turn), -0.35))
        p, _ = f.hit(np.array((1, 0, rng.uniform(76, 92))) + way * 45, -way)
        long = rng.uniform(26, 56)
        pieces.append(_tentacle(rng, f, p, way * (0.6, 0.6, 1) + (0, 0, -0.5), long, 1.2 + long * 0.022, 1.0, None, 0.6, "strand"))
    # short strands of flesh from the lower lip
    for k in range(int(rng.integers(5, 8))):
        a = np.pi * (1.08 + 0.84 * (k + rng.uniform(0.2, 0.8)) / 7)
        p = lip(a, 1.1, 1.5)
        way = np.array((np.cos(a) * 0.5, -0.8, -0.5))
        pieces.append(_tentacle(rng, f, p, way, rng.uniform(13, 34), rng.uniform(1.3, 2.1), 1.3, "neck_01", 0.35, "strand", 9))
    # FINGERS: along the skeleton's own finger joints, on their bones or on the hand where the body has none
    for s in ("l", "r"):
        hand = j[f"hand_{s}"]
        arm_thick = 1.18 if s == "r" else 0.95
        for finger in FINGERS:
            names = [n for n in (f"{finger}_0{k}_{s}" for k in (1, 2, 3)) if n in j]
            more = [j[f"more/{finger}_0{k}_{s}"] for k in (1, 2, 3) if f"more/{finger}_0{k}_{s}" in j]
            spots = [j[n] for n in names] + more
            row = [hand + (spots[0] - hand) * 0.3, *spots]
            way = row[-1] - row[-2]
            way = way / np.linalg.norm(way)
            long = 21.0 * rng.uniform(0.7, 1.3) * (0.7 if finger == "thumb" else 1)
            curl, end = np.array((0, -1.0, 0.15)) * rng.uniform(0.2, 1.1), row[-1]
            for k in range(4):
                way = way + curl * 0.3 * (k + 0.5)
                way /= np.linalg.norm(way)
                end = end + way * long / 4
                row.append(end)
            hung = [(Cone(row[0], row[1], 1, 1), f"hand_{s}")]
            hung += [(Cone(j[a], j[b], 1, 1), a) for a, b in zip(names, names[1:], strict=False)]
            hung += [(Tube(row[len(names):], 1), names[-1])] if names else []
            pieces.append(Piece("tentacle", row[0], way, 2.1 * arm_thick, 0.0, None, spline(row, 40), hung, 0.3))
    return pieces
