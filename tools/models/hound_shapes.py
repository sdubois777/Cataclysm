"""The four Hellhounds as shapes: numbers only, no Blender. One list of bones for all four, so that a movement is drawn once.

A `Hound` stands as a dog stands that has just stopped: its forepaws under the elbows, the hind feet upright. What is uneven is the body and not the stand;
the walking stand for a picture comes from `hound_rig.py`. The front is towards minus y, the creature's left is plus x, lengths are centimetres.
"""

from __future__ import annotations

from dataclasses import dataclass

import imp_pictures as pictures
import numpy as np
from field import Ball, Cone, Field, Tube, bone_weights, noise, sides_for, spline
from imp_shapes import Grown
from sentinel_shapes import Loft, slab, unit, v

PARENT = {"root": None, "pelvis": "root", "loin": "pelvis", "waist": "loin", "chest": "waist", "neck_1": "chest", "neck_2": "neck_1", "head": "neck_2", "jaw": "head", "tail_1": "pelvis", "tail_2": "tail_1", "tail_3": "tail_2", "tail_4": "tail_3"}
SIDE = {"blade": "chest", "upperarm": "blade", "forearm": "upperarm", "hand": "forearm", "claws": "hand", "thigh": "pelvis", "calf": "thigh", "foot": "calf", "toes": "foot"}
BONES = (*PARENT, *(f"{name}_{s}" for s in "lr" for name in SIDE))
#: The bones along the back, from the tail's tip to the skull; each moves what lies between it and the next one towards the head.
ALONG = ("tail_4", "tail_3", "tail_2", "tail_1", "pelvis", "loin", "waist", "chest", "neck_1", "neck_2")
STEP = 0.8


def parent(bone):
    name, _, s = bone.rpartition("_")
    if s in ("l", "r") and name in SIDE:
        above = SIDE[name]
        return f"{above}_{s}" if above in SIDE else above
    return PARENT[bone]


@dataclass
class Bone:
    """A bare bone: rib or spine, flat like a real one. `wide` along `across`, `flat` the other way. `splinter`: how far its broken end is torn out, 0 if it runs into
    the flesh; behind the splinters it is hollow. `lit`: how strongly the fire inside shines on it at its beginning and at its end."""

    row: np.ndarray
    wide: np.ndarray
    flat: np.ndarray
    across: np.ndarray
    seed: int
    splinter: float = 0.0
    shown: tuple = (0.2, 0.9)
    lit: tuple = (0.0, 0.0)
    #: On which bone it hangs; empty: on those of the back, by its place. And how many rings it is made of.
    bone: str = ""
    rings: int = 8


class Hound:
    """One body: its flesh, what grows out of it, where it is hot, where the hide is torn, and its joints."""

    def __init__(self, name, seed, low, high, middle, side, tail_end):
        self.name, self.rng = name, np.random.default_rng(seed)
        self.joints = {"root": v(0, 0, 0)} | {k: v(*p) for k, p in middle.items()} | {f"{k}_{s}": v(*p) * (sign, 1, 1) for s, sign in (("l", 1), ("r", -1)) for k, p in side.items()}
        self.tail_end = v(*tail_end)
        self.flesh = Field(low, high, STEP)
        self.grown, self.bones, self.hot, self.eyes, self.torn, self.crust, self.bare = [], [], [], [], [], [], []

    def add(self, shape, soft, bone="back"):
        self.flesh.add(shape, soft, bone)

    def muscle(self, bone, *points, thick, soft=1.0):
        """A long body that runs into a cord at both ends."""
        self.add(Tube(spline(np.array(points, float), 9), thick * np.array((0.35, 0.62, 0.88, 1.0, 1.0, 0.86, 0.62, 0.42, 0.30))), soft, bone)

    def cord(self, bone, *points, thick, soft=0.5):
        self.add(Tube(spline(np.array(points, float), 5), thick), soft, bone)

    def coal(self, place, far, heat=1.0):
        self.hot.append((np.asarray(place, float), far, heat))

    def horn(self, points, thick, bone, kind="horn", shown=(0.0, 1.0)):
        self.grown.append(Grown(kind, np.array(points, float), np.array(thick, float), bone, shown))

    def eye(self, place, ahead, size, socket):
        """A coal deep in a socket that is open a little upward, so that it is seen from the game's camera."""
        place, ahead = np.asarray(place, float), unit(ahead)
        self.flesh.cut(Cone(place - ahead * size * 0.4, place + (ahead + (0, 0, 0.35)) * size * 3.0, size * 1.25, size * socket), 0.8)
        self.eyes.append(place)
        turn = np.radians(np.linspace(18, 162, 9))
        self.horn(place - np.cos(turn)[:, None] * 1.05 * size * ahead, np.sin(turn) * 1.05 * size, "head", "eye")


# bare bones --------------------------------------------------------------------------------------------------------------


def bare_bone(m, one: Bone):
    """A rib or a spine: flat, no two rings alike; a broken end is torn into splinters of different length round a hollow."""
    rng, rows = np.random.default_rng(one.seed), one.rings
    line = spline(np.column_stack((one.row, one.wide, one.flat)), rows)
    row, wide, flat = line[:, :3], np.maximum(line[:, 3], 0.25), np.maximum(line[:, 4], 0.2)
    sides = max(7, sides_for(wide.max()))
    along = np.gradient(row, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    across = one.across - along * (along @ one.across)[:, None]
    across /= np.linalg.norm(across, axis=1, keepdims=True)
    up = np.cross(along, across)
    a = np.arange(sides) / sides * 2 * np.pi
    rough = 1 + rng.uniform(-0.09, 0.09, (rows, sides))
    ring = np.sign(np.cos(a)) * np.abs(np.cos(a)) ** 0.8, np.sign(np.sin(a)) * np.abs(np.sin(a)) ** 0.8  # a little square
    points = row[:, None] + (rough * wide[:, None] * ring[0])[..., None] * across[:, None] + (rough * flat[:, None] * ring[1])[..., None] * up[:, None]
    if one.splinter:
        jag = one.splinter * rng.uniform(-0.75, 0.55, sides)
        jag[rng.integers(sides)] = one.splinter
        points[-1] += jag[:, None] * along[-1]
        inner = row[-1] + 0.55 * (points[-1] - row[-1] - jag[:, None] * along[-1]) + (0.45 * jag - 0.55 * one.splinter)[:, None] * along[-1]
        points = np.concatenate((points, inner[None], np.broadcast_to(row[-1] - 1.1 * one.splinter * along[-1], (1, sides, 3))))
    x, y, long, high = pictures.STRIPS["horn"]
    many = len(points)
    t = np.linspace(0, 1, many)
    u, w = x + long * np.interp(t, (0, 1), one.shown), y + high * (0.03 + 0.94 * np.arange(sides + 1) / sides)
    faces, places = [], []
    for k in range(many - 1):
        for s in range(sides):
            n = (s + 1) % sides
            quad, spot = [k * sides + s, k * sides + n, (k + 1) * sides + n, (k + 1) * sides + s], [(u[k], w[s]), (u[k], w[s + 1]), (u[k + 1], w[s + 1]), (u[k + 1], w[s])]
            if one.splinter and k == many - 2:  # the bottom of the hollow is one place
                quad, spot = quad[:3], spot[:3]
            faces.append(tuple(quad))
            places.append(tuple(spot))
    lit = np.interp(np.repeat(np.minimum(np.arange(many), rows - 1), sides) / (rows - 1), (0, 0.45, 1), (one.lit[0], 0.4 * one.lit[0], one.lit[1]))
    inside = np.repeat(np.arange(many) >= rows, sides)
    lit = lit * np.tile(np.clip(0.30 + 0.75 * np.abs(np.cos(a)), 0, 1), many) * np.clip(0.75 + 0.6 * noise(points.reshape(-1, 3), 5, 916), 0.2, 1.2)  # the light comes out of the gaps beside it
    return points.reshape(-1, 3), faces, places, lit, inside


# legs ---------------------------------------------------------------------------------------------------------------------


def paw(m: Hound, bone, ball, s, ways, long, thick, claw):
    """Toes of a dog that has walked its paws open: each has a knuckle that stands up, and a claw worn blunt on stone."""
    for k, degrees in enumerate(ways):
        a = np.radians(degrees + m.rng.uniform(-4, 4))
        way = v(np.sin(a) * s, -np.cos(a), 0)
        out = long * (0.86, 1.05, 1.0, 0.84)[k] * m.rng.uniform(0.92, 1.08)
        root = ball + v(np.sin(a) * s * thick * 1.1, 0, 0.6)
        knuckle, end = root + way * out * 0.42 + v(0, 0, thick * 1.05), root * (1, 1, 0) + way * out + v(0, 0, thick * 0.72)
        m.add(Tube((root, knuckle, end), (thick * 0.86, thick * 0.92, thick * 0.66)), 0.8, bone)
        m.add(Ball(knuckle + v(0, 0, 0.2), thick * np.array((0.98, 1.05, 0.9))), 0.6, bone)
        m.add(Ball(end + v(0, 0, -0.25 * thick) + way * -0.2 * thick, thick * np.array((0.85, 1.05, 0.55))), 0.6, bone)  # the pad
        m.horn((end - way * 2 + v(0, 0, 0.8), end + way * claw * 0.38 + v(0, 0, 2.0), end + way * claw * 0.8, end + way * claw * 1.02 - v(0, 0, thick * 0.75)), np.array((0.62, 0.60, 0.42, 0.05)) * thick, bone, "claw")
    m.add(Ball(ball + v(0, 1.5, -ball[2] + 0.42 * thick), thick * np.array((1.5, 1.3, 0.5))), 1.0, bone)


def foreleg(m: Hound, s, k=1.0, claws=(-34, -11, 13, 36)):
    """Shoulder blade, elbow, wrist and the cords behind them as a real dog has them. `k`: how thick all of it is."""
    x, side = v(1 if s == "l" else -1, 1, 1), 1 if s == "l" else -1
    top, up, low, hand, ball = (m.joints[f"{n}_{s}"] for n in ("blade", "upperarm", "forearm", "hand", "claws"))

    def off(*p):
        return v(*p) * x * k

    # THE BLADE: a flat bone whose upper edge stands above the back, with a ridge down its middle and a hollow on both sides of the ridge.
    along = unit(top - up)
    pitch = np.degrees(np.arctan2(-along[1], along[2]))
    m.add(Ball((top + up) / 2 + off(0.4, 1.5, 1), np.array((2.5 * k, 8.2 * k, 0.56 * np.linalg.norm(top - up))), (pitch, 0, 0)), 1.6, f"blade_{s}")
    m.cord(f"blade_{s}", top + off(1.6, 1, 2), (top + up) / 2 + off(3.6, 0, 0), up + off(2.6, 0.5, 4), thick=np.array((1.5, 1.5, 1.6, 1.8, 2.0)) * k, soft=0.6)
    # THE UPPER ARM: the point of the shoulder, one mass behind the bone down to the elbow, and a thinner one before it.
    m.add(Ball(up + off(0.8, -0.6, 0), 4.2 * k), 1.6, f"upperarm_{s}")
    m.add(Tube((up, up * 0.45 + low * 0.55, low), np.array((4.6, 4.2, 3.6)) * k), 2.0, f"upperarm_{s}")
    m.muscle(f"upperarm_{s}", top * 0.72 + up * 0.28 + off(0.6, 8, 0), top * 0.25 + up * 0.35 + low * 0.4 + off(2.4, 8.5, 0), low + off(0.8, 5.6, 5), thick=5.0 * k)
    m.muscle(f"upperarm_{s}", top * 0.45 + up * 0.55 + off(1.0, 8, 0), up * 0.4 + low * 0.6 + off(3.4, 5, 3), low + off(1.6, 4.6, 4), thick=3.6 * k, soft=0.7)
    m.muscle(f"upperarm_{s}", up + off(1.6, -2.6, 1), up * 0.45 + low * 0.55 + off(2.0, -3.6, 0), low + off(0.6, -2.4, -4), thick=3.0 * k, soft=0.8)
    # THE ELBOW: its point stands out behind the joint.
    m.add(Ball(low + off(0.4, 0.4, 0), np.array((3.7, 3.5, 3.6)) * k), 1.0, f"forearm_{s}")
    m.add(Tube((low + off(0, 1, -3), low + off(0.2, 5.2, 1.6), low + off(0.2, 5.4, 4.2)), np.array((2.2, 2.3, 1.7)) * k), 0.8, f"forearm_{s}")
    # THE FOREARM: bone in front, a muscle on its outer side that is gone by the middle, and only cords further down.
    at = lambda t: low * (1 - t) + hand * t  # noqa: E731
    m.add(Tube((low, at(0.3), at(0.7), hand), np.array((3.4, 2.8, 1.8, 2.0)) * k), 1.0, f"forearm_{s}")
    m.muscle(f"forearm_{s}", at(-0.03) + off(2.0, -2.4, 1), at(0.24) + off(2.2, -2.4, 0), at(0.62) + off(1.0, -2.0, 0), thick=2.9 * k, soft=0.7)
    m.muscle(f"forearm_{s}", at(0.02) + off(0.2, 4.0, 0), at(0.24) + off(0.6, 3.4, 0), at(0.6) + off(0.2, 2.9, 0), thick=2.9 * k, soft=0.7)
    m.cord(f"forearm_{s}", at(0.48) + off(0.4, 3.0, 0), at(0.75) + off(0.3, 3.7, 0), hand + off(0.2, 4.4, 1.6), thick=1.0 * k, soft=0.3)  # it stands free behind the bone
    m.cord(f"forearm_{s}", at(0.5) + off(0.9, -1.9, 0), at(0.8) + off(0.8, -1.7, 0), hand + off(0.6, -2.3, 0), thick=0.85 * k, soft=0.3)
    # THE WRIST with the small bone behind it on which the cord ends.
    m.add(Ball(hand + off(0, -0.2, 0), np.array((2.9, 2.5, 2.8)) * k), 0.8, f"hand_{s}")
    m.add(Ball(hand + off(0.2, 3.7, 0.8), np.array((1.4, 2.1, 1.7)) * k), 0.6, f"hand_{s}")
    m.add(Tube((hand, hand * 0.5 + ball * 0.5, ball + v(0, 0.6, 2.0)), np.array((1.9, 1.6, 2.3)) * k), 0.8, f"hand_{s}")
    m.cord(f"hand_{s}", hand + off(0.2, 3.6, -0.6), hand * 0.5 + ball * 0.5 + off(0.1, 1.8, 0), ball + off(0, 2.4, 0.4), thick=np.array((1.1, 0.8, 0.7, 0.85, 1.1)) * k, soft=0.3)
    for degrees in claws:  # a cord to each toe
        a = np.radians(degrees)
        m.cord(f"hand_{s}", hand + off(np.sin(a) * 3.0, -1.7, -1.5), hand * 0.5 + ball * 0.5 + off(np.sin(a) * 3.1, -1.0, 0), ball + off(np.sin(a) * 4.6, -2.6, 2.8), thick=0.95 * k, soft=0.3)
    paw(m, f"claws_{s}", ball, side, claws, 9.6 * k, 2.9 * k, 6.4 * k)


def hindleg(m: Hound, s, k=1.0, claws=(-30, -10, 12, 32)):
    """Thigh, knee and heel of a dog: the cord to the heel stands free behind the shin."""
    x, side = v(1 if s == "l" else -1, 1, 1), 1 if s == "l" else -1
    hip, knee, hock, ball = (m.joints[f"{n}_{s}"] for n in ("thigh", "calf", "foot", "toes"))

    def off(*p):
        return v(*p) * x * k

    m.add(Tube((hip, hip * 0.5 + knee * 0.5, knee), np.array((5.6, 5.4, 4.0)) * k), 3, f"thigh_{s}")
    # THREE MASSES with hollows between them: before the bone, on it, and behind it.
    m.muscle(f"thigh_{s}", hip + off(0.5, -7, 9), hip * 0.5 + knee * 0.5 + off(2.6, -4.5, 1), knee + off(0.8, -2.6, 3), thick=5.4 * k)
    m.muscle(f"thigh_{s}", hip + off(0, 8, 6), hip * 0.45 + knee * 0.55 + off(3.0, 7.5, 1), knee + off(1.6, 4.6, -1), thick=5.6 * k)
    m.muscle(f"thigh_{s}", hip + off(-2.6, 11, 4), hip * 0.4 + knee * 0.6 + off(-0.6, 13, -2), knee + off(-1.4, 8, -9), thick=4.0 * k, soft=0.8)
    # THE KNEE with its cap, and the strap below it.
    m.add(Ball(knee + off(0, -0.6, 0), np.array((3.7, 3.7, 4.1)) * k), 1.0, f"calf_{s}")
    m.add(Ball(knee + off(0.2, -3.5, 1.4), np.array((1.8, 1.5, 2.3)) * k), 0.6, f"calf_{s}")
    at = lambda t: knee * (1 - t) + hock * t  # noqa: E731
    heel = hock + off(0, 4.0, 7.2)
    m.add(Tube((knee, at(0.35), at(0.75), hock), np.array((3.3, 2.6, 1.7, 2.0)) * k), 1.0, f"calf_{s}")
    m.muscle(f"calf_{s}", knee + off(1.2, 0.4, -1), at(0.26) + off(2.2, -0.6, 0), at(0.6) + off(0.9, -0.6, 0), thick=2.7 * k, soft=0.7)
    m.muscle(f"calf_{s}", knee + off(0.6, 5, 1), knee * 0.72 + heel * 0.28 + off(0.8, 4.4, 1), knee * 0.4 + heel * 0.6 + off(0.2, 2.2, 1), thick=3.7 * k, soft=0.7)
    m.cord(f"calf_{s}", knee * 0.55 + heel * 0.45 + off(0.2, 2.6, 1), knee * 0.25 + heel * 0.75 + off(0.1, 1.4, 1), heel, thick=1.05 * k, soft=0.3)
    # THE HEEL stands up behind the joint; below it the foot is bone and cords.
    m.add(Ball(hock, np.array((2.6, 2.7, 2.7)) * k), 0.7, f"foot_{s}")
    m.add(Tube((hock + off(0, 1.8, -2), heel), np.array((1.8, 1.6)) * k), 0.6, f"foot_{s}")
    m.add(Tube((hock, hock * 0.45 + ball * 0.55, ball + v(0, 0.6, 2.2)), np.array((2.0, 1.5, 2.2)) * k), 0.8, f"foot_{s}")
    m.cord(f"foot_{s}", heel + off(0, 0.2, -1), hock * 0.5 + ball * 0.5 + off(0, 1.7, 0), ball + off(0, 2.4, 0.6), thick=np.array((1.2, 0.9, 0.7, 0.85, 1.1)) * k, soft=0.3)
    for degrees in claws:
        a = np.radians(degrees)
        m.cord(f"foot_{s}", hock + off(np.sin(a) * 2.6, -1.4, -1.5), hock * 0.45 + ball * 0.55 + off(np.sin(a) * 3.0, -0.9, 0), ball + off(np.sin(a) * 4.4, -2.4, 2.8), thick=0.95 * k, soft=0.3)
    paw(m, f"toes_{s}", ball, side, claws, 8.8 * k, 2.7 * k, 5.8 * k)


# heads --------------------------------------------------------------------------------------------------------------------


class Skull:
    """The directions of a head: side, ahead, up, from a place at its back; `down` is how far it looks down, `gape` how far the mouth is open."""

    def __init__(self, at, down, size=1.0, gape=20.0):
        a = np.radians(down)
        self.at, self.size, self.gape, self.down = np.asarray(at, float), size, gape, down
        self.ways = np.array(((1, 0, 0), (0, -np.cos(a), -np.sin(a)), (0, -np.sin(a), np.cos(a))))

    def __call__(self, side, ahead, up):
        return self.at + self.size * (v(side, ahead, up) @ self.ways)

    def ball(self, place, radii):
        return Ball(self(*place), np.array(radii, float) * self.size, (self.down, 0, 0))

    def jaw(self, side, along, up=0.0):
        a = np.radians(self.gape)
        return self(side, along * np.cos(a) + up * np.sin(a), -6 - along * np.sin(a) + up * np.cos(a))


def teeth(m: Hound, h: Skull, rows, jaw=False):
    for side, along, long, r in rows:
        if jaw:
            root = h.jaw(side, along, 1.0)
            way = unit(h.jaw(side * 1.12, along + 1.5, 10) - root)
        else:
            root = h(side, along, -4)
            way = unit(0.95 * -h.ways[2] + 0.15 * h.ways[1])
        m.horn((root - 0.8 * way, root + h.size * long * way), (r * h.size, 0.15), "jaw" if jaw else "head", "tooth")


# D, the starved one ---------------------------------------------------------------------------------------------------------

#: The chest and the waist: along y, half how wide, the middle, the top and the underside.
STARVED = np.array(((-57, 7.0, 90, 101, 77), (-45, 10.5, 88, 108, 65), (-28, 15.5, 88, 110, 59), (-9, 17.0, 89, 109.5, 60), (8, 15.0, 92, 108, 67), (24, 8.6, 97, 106, 83), (40, 7.4, 97, 104.5, 87), (58, 6.4, 92, 98.5, 82)), float)


def round_the_chest(y, turn, s, out, rows=STARVED):
    """A place on the chest: `turn` from the spine down to the breastbone. A rib runs outward and back, then forward again."""
    a = np.radians(turn)
    y = y + 11 * np.sin(a) - 5 * (1 - np.cos(a)) / 2
    wide, mid, top, low = (np.interp(y, rows[:, 0], rows[:, k]) for k in (1, 2, 3, 4))
    return np.stack((s * (wide + out) * np.sin(a), y, mid + np.where(np.cos(a) > 0, top - mid + out, mid - low + out) * np.cos(a)), -1)


def starved():
    """Thin, high on its legs and fast. The hide has torn off between the ribs and one sees the fire inside, from every side; the mouth is split to the breast; four eyes."""
    m = Hound("starved", 35, (-34, -140, -3), (34, 106, 142),
              {"pelvis": (0, 48, 96), "loin": (0, 33, 99.5), "waist": (0, 14, 101.5), "chest": (0, -7, 100.5), "neck_1": (0, -48, 98), "neck_2": (0, -69, 94), "head": (0, -90, 83), "jaw": (0, -90, 76),
               "tail_1": (0, 58, 92), "tail_2": (0, 71, 86), "tail_3": (0, 81, 73), "tail_4": (0, 87, 58)},
              {"blade": (7.5, -30, 112), "upperarm": (12.5, -51, 84), "forearm": (14, -29, 65), "hand": (14.5, -33, 27), "claws": (15, -39, 4.4), "thigh": (9, 50, 90), "calf": (14.5, 31, 65), "foot": (13.5, 67, 35), "toes": (14.5, 62, 4.4)}, (0, 91, 42))
    f, rng = m.flesh, m.rng
    m.add(Loft(tuple(map(tuple, STARVED))), 1)
    m.add(Tube((v(0, -46, 98), v(0, -68, 95), v(0, -88, 83)), (8.6, 6.8, 7.0)), 5)
    ribs = np.array((-40, -30.2, -20.4, -10.6, -0.8, 9.0, 18.0), float)
    for s in (1, -1):
        for k in range(len(ribs) - 1):  # THE FIRE: the flesh between two ribs is gone, widest beside the spine, so that it is seen from above too
            hidden = k == 0 and s == -1
            ends = (np.array((13, 15, 12, 16, 13, 18))[k] + rng.uniform(-2, 3), (96, 134, 139, 134, 118, 100)[k] + rng.uniform(-9, 6))
            turns = np.linspace(*ends, 13)
            y = (ribs[k] + ribs[k + 1]) / 2 + rng.uniform(-0.5, 0.5)
            wide = np.interp(np.arange(13), (0, 1.5, 4, 8, 10.5, 12), (2.2, 4.2, 4.1, 3.6, 3.3, 1.0)) * rng.uniform(0.92, 1.05) * (0.8 if hidden else 1)
            f.cut(Tube(round_the_chest(y, turns, s, 0.8), wide), 0.5)
            f.cut(Tube(round_the_chest(y, turns[1:-1], s, -3.0), 0.75 * wide[1:-1]), 0.5)
            for turn in turns[1:-1:2]:  # coals of every size at the bottom
                m.add(Ball(round_the_chest(y + rng.uniform(-1, 1), turn + rng.uniform(-2, 2), s, -7.0), rng.uniform(2.0, 3.8, 3)), 0.5)
                m.coal(round_the_chest(y, turn, s, -4.0), 6.8, 1.0)
        for k, y in enumerate(ribs):  # THE RIBS, bare where the hide is gone
            end = (150, 152, 150, 146, 138, 126, 112)[k]
            broken = {(3, 1): 88, (5, -1): 72, (1, -1): 104}.get((k, s))
            turn = np.linspace(6, broken or end, 9)
            sunk = np.where(turn > 0.86 * end, -2.4, 0.5) if k > 1 else np.where(turn > 78, -2.4, 0.5)  # its end goes under the hide
            row = round_the_chest(y, turn, s, sunk) + rng.uniform(-0.35, 0.35, (9, 3))
            size = (1.0 if k < 5 else 0.85) * rng.uniform(0.92, 1.08)
            wide = np.interp(turn, (6, 24, 60, 110, 150), (1.3, 1.45, 2.0, 2.05, 1.5)) * size
            m.bones.append(Bone(row, wide, 0.62 * wide + 0.25, v(0, 1, 0), 40 + 2 * k + (s > 0), 3.4 if broken else 0.0, (0.42, 0.78), (0.36, 0.05)))
        # THE NECK: two thin cords on each side.
        m.muscle("back", v(5 * s, -88, 88), v(7 * s, -68, 99), v(9 * s, -42, 105), thick=3.7)
        m.muscle("back", v(6.5 * s, -86, 78), v(7.6 * s, -68, 84), v(10 * s, -51, 84), thick=3.3)
        m.muscle("back", v(3 * s, -60, 76), v(6 * s, -52, 74), v(10 * s, -44, 70), thick=3.4)  # breast to arm
        # THE HIPS: the edge of the hip bone, the point of the seat, a hollow between them.
        m.cord("back", v(3 * s, 33, 105), v(8.6 * s, 38, 106), v(9.6 * s, 47, 98), thick=np.array((1.8, 2.5, 2.7, 2.5, 2.0)), soft=1.2)
        m.add(Ball(v(5.0 * s, 60, 92), (2.4, 3.2, 2.8)), 1.4)
        f.cut(Ball(v(9.6 * s, 54, 102), (4.0, 6.0, 4.0)), 2.0)
        f.cut(Ball(v(11.0 * s, 27, 95), (4.0, 7.0, 9.0)), 2.5)  # behind the last rib nothing is left
        foreleg(m, "l" if s > 0 else "r", 0.94)
        hindleg(m, "l" if s > 0 else "r", 0.94)
    # THE BREASTBONE stands out like a keel, with the end of a rib at each of its knots.
    keel = spline(np.array(((0, -59, 88), (0, -52, 70), (0, -34, 59), (0, -12, 58.5), (0, 4, 63)), float), 13)
    m.add(Tube(keel, 1.7 + 0.5 * np.cos(np.arange(13) * np.pi)), 1.0)
    for s in (1, -1):
        f.cut(Tube(keel[2:-1] + v(4.6 * s, 0, 1.5), 1.8), 1.6)
    # THE BACKBONE: one knob for each vertebra, uneven, a little free of the flesh.
    line = spline(np.array(((0, -46, 107.5), (0, -22, 110), (0, 8, 107.5), (0, 34, 104.5), (0, 56, 97)), float), 17)
    for k, p in enumerate(line):
        tall, a = np.interp(k, (0, 5, 9, 13, 16), (2.5, 3.6, 3.0, 4.0, 2.4)) * rng.uniform(0.7, 1.25), rng.uniform(-0.7, 0.7)
        m.add(Tube((p - v(0, 1, 3), p + v(a, 1.4, tall)), (2.5, 1.25)), 0.9)
    # WHAT STANDS ABOVE IT: eight broken spines, flat as those of a vertebra, no two alike, none like a horn.
    line = spline(np.array(((0, -80, 91), (0, -62, 101), (0, -42, 109), (0, -12, 111), (0, 16, 108.5), (0, 40, 105.5), (0, 56, 97)), float), 8)
    for k, (p, tall, lean) in enumerate(zip(line, (10, 18, 13, 20.5, 11, 17, 8, 11), (-2, 1.5, 2, -1, 3, -2.5, 1, -1), strict=True)):
        way = v(lean, 0.62 * tall, 0.85 * tall)
        row = np.array((p - v(0, 1, 4), p + 0.30 * way, p + 0.66 * way * (1, 0.8, 1) + v(0.6 * (-1) ** k, 0, 0), p + way))
        wide = np.array((2.9, 2.5, 2.2, 2.0)) * rng.uniform(0.88, 1.12)
        m.bones.append(Bone(row, wide, np.array((1.5, 1.05, 0.9, 0.8)), v(0, 1, -0.6), 70 + k, 0.30 * tall, (0.15, 0.6), (0.14, 0.0)))
        for s in (1, -1):  # the hide is torn round its foot
            f.cut(Ball(p + v(1.9 * s, -3.2, 1.2), (1.5, 2.2, 2.6)), 0.5)
        m.coal(p + v(0, -3.2, -0.6), 4.0, 0.8)
    m.add(Tube(spline(np.array((m.joints["tail_1"], m.joints["tail_2"], m.joints["tail_3"], m.joints["tail_4"], m.tail_end), float), 13), np.array((4.0, 3.2, 2.7, 2.5, 2.3, 2.2, 2.0, 1.9, 1.7, 1.6, 1.4, 1.2, 0.6))), 2.0)
    for k, p in enumerate(spline(np.array((m.joints["tail_1"], m.joints["tail_2"], m.joints["tail_3"], m.joints["tail_4"], m.tail_end), float), 12)[1:-1]):
        r = np.interp(k, (0, 9), (3.4, 1.7))  # its joints stand out under the hide
        m.add(Ball(p, (r * 0.95, r * 1.05, 0.62 * r), (np.interp(k, (0, 4, 9), (60, 25, 8)), 0, 0)), 0.6)
    # THE NAPE: the joints of the neck stand up in a row, beside them the hide has sunk between the cords and is split in long tears over raw strings.
    line = spline(np.array(((0, -86, 91.5), (0, -70, 100), (0, -52, 106.5)), float), 7)
    for p in line:
        m.add(Tube((p - v(0, 0.6, 2), p + v(rng.uniform(-0.6, 0.6), 1.0, rng.uniform(1.6, 3.0))), (2.7, 1.3)), 0.7)
    for s, tears in ((1, ((-84, -70, 3.6), (-66, -53, 4.4))), (-1, ((-79, -58, 3.9),))):
        f.cut(Tube(line[:, :] + v(3.9 * s, 0, 0.4), 1.5), 1.2)
        for back, front, out in tears:
            y = np.linspace(back, front, 6)
            high = np.interp(y, (-86, -70, -52), (89.5, 98.5, 105.0))
            row = np.column_stack((s * (out + 1.2 + rng.uniform(-0.5, 0.5, 6)), y, high))
            f.cut(Tube(row, np.array((0.5, 1.5, 2.0, 1.8, 1.4, 0.4))), 0.3)
            for n in range(2):  # strings that still hold the two edges together
                p = row[2 + n]
                m.add(Tube((p + v(-2.4 * s, rng.uniform(-1, 1), 0.3), p + v(0, 0, -0.5), p + v(2.4 * s, rng.uniform(-1, 1), -1.4)), (0.75, 0.5, 0.75)), 0.3)
            m.torn.append((tuple(row[2]), 6))
            m.torn.append((tuple(row[4]), 5))
    _starved_head(m)
    # ONE ELBOW is torn open: the bone shows and what is left of the hide hangs down in shreds.
    e = m.joints["forearm_r"]
    f.cut(Ball(e + v(-3.6, 0.6, 1.5), (1.6, 4.2, 4.6)), 0.4)
    for y, long in ((-3.0, 5.5), (0.2, 8.5), (3.2, 4.0)):
        m.add(Tube((e + v(-3.6, y, -2.0), e + v(-4.4, y + 0.4, -2 - 0.55 * long), e + v(-3.9, y + 0.9, -2 - long)), (0.95, 0.8, 0.35)), 0.4, "forearm_r")
    # CRUST only on the shoulders, in small broken plates.
    for s, seeds in ((1, (4, 9)), (-1, (12, 7))):
        for place, way, wide, long, lean, seed in ((v(12.5 * s, -44, 97), (s, -0.1, 0.5), 6.5, 9, 14 * s, seeds[0]), (v(8.0 * s, -32, 111), (s, 0.1, 1.0), 5.5, 8, -16 * s, seeds[1])):
            slab(f, place, way, wide, long, lean, 1.3, 0.7, seed)
            m.crust.append((place, 7.5))
    m.torn = [(v(9, -64, 90), 10), (v(-9, -70, 84), 10), (v(15, -46, 80), 9), (v(-15, -50, 88), 8), (v(16, 44, 78), 9), (v(4, 34, 90), 9), (v(-5, 20, 88), 9), (v(16, -8, 88), 21), (v(-16, -4, 88), 21), (v(13, 14, 94), 12), (v(-14, -30, 80), 12), (v(12, 40, 84), 10), (v(-13, 46, 86), 9), (v(-14, 32, 68), 9), (v(16, -30, 70), 9), (v(-15, -26, 64), 8), (v(15, -34, 46), 7), (v(8, -68, 86), 8), (v(-7, -76, 92), 7),
              (v(0, -56, 74), 9), (v(14, 60, 42), 9), (v(-9, -58, 98), 9), (v(9, -52, 104), 8), (v(15, 32, 74), 10), (v(-14, -33, 32), 6), (v(9, 56, 98), 7), (v(-10, 30, 100), 7)]
    h = m.skull
    m.torn += [(h(7, 24, -1), 11), (h(-6, 28, -1), 10), (h(-10, 2, -3), 8), (h.jaw(7, 16, -1), 10), (h.jaw(-7, 24, -1), 8)]
    return m


def _starved_head(m: Hound):
    """Long and flat, the mouth split to the breast, four eyes, one ear; along the bridge of the muzzle the hide is burnt away to the bone and the lips have drawn back."""
    f, rng = m.flesh, m.rng
    h = m.skull = Skull((0, -90, 82), 17, 1.12, 32)
    z = h.size
    m.add(h.ball((0, 6, 3), (10.0, 14, 7.6)), 3, "head")
    m.add(Tube((h(0, 14, 3), h(0, 25, 0), h(0, 35, -1)), np.array((6.8, 5.2, 4.6)) * z), 1.6, "head")
    for s in (1, -1):
        m.add(Tube((h(4.6 * s, 12, 0), h(5.4 * s, 24, -1), h(3.2 * s, 35, -2)), np.array((4.4, 3.7, 3.7)) * z), 1.0, "head")
        m.add(Tube((h(2.6 * s, 21, 5.6), h(7.6 * s, 17, 8.6), h(11 * s, 6, 8.2)), np.array((1.6, 2.4, 1.8)) * z), 0.7, "head")
        m.add(Tube((h(9 * s, -4, -2), h.jaw(8.6 * s, 2, -1), h.jaw(7.4 * s, 20, 0), h.jaw(2.8 * s, 34, 1)), np.array((3.4, 4.0, 3.2, 3.0)) * z), 1.0, "jaw")
        for k in (0, 1):  # what is left of the cheek: two strings across the split
            m.add(Tube((h((8.6 - 0.6 * k) * s, 3 + 5 * k, -2), h((9.6 - 0.6 * k) * s, 3 + 5 * k, -6), h.jaw((8.8 - 0.6 * k) * s, 4 + 5 * k, 1)), (1.3, 0.9, 1.3)), 0.6, "jaw")
        m.add(Tube((h(8 * s, -2, -8), v(6.5 * s, -78, 74), v(5 * s, -62, 74)), (2.4, 2.2, 1.2)), 1.0)
        # THE LIP is drawn up off the teeth into folds and torn in three places.
        along = np.linspace(9, 33, 11)
        side = np.interp(along, (6, 20, 30, 35), (9.0, 8.2, 6.9, 5.0))
        lift = 0.2 + rng.uniform(-0.3, 1.5, 11)
        lift[[3 + (s > 0), 8]] += 2.0
        m.add(Tube(np.array([h(a * s, b, c - 1.0) for a, b, c in zip(side, along, lift, strict=True)]), rng.uniform(0.75, 1.35, 11)), 0.45, "head")
        for n in (2, 6, 9):  # shreds of it hang between the teeth
            a = h(side[n] * s, along[n], -1.6)
            m.add(Tube((a, a + z * (-2.6 * h.ways[2] + rng.uniform(-0.8, 0.8) * h.ways[1] + 0.5 * s * h.ways[0]), a - z * rng.uniform(4.2, 6.5) * h.ways[2]), (0.9, 0.6, 0.35)), 0.4, "head")
        m.eye(h(6.8 * s, 16.5, 5.2), 0.8 * h.ways[1] + 0.9 * s * h.ways[0] + 0.4 * h.ways[2], 2.3, 1.7)
        m.eye(h(8.8 * s, 7.5, 6.0), 0.3 * h.ways[1] + s * h.ways[0] + 0.5 * h.ways[2], 1.7, 1.6)
        # THE BRIDGE IS BONE: the hide ends in a torn edge high on the cheeks; between, a deep step down and two narrow nose bones with a seam, open and broken off in front.
        f.cut(Tube((h(3.0 * s, 17.5, 7.2), h(3.7 * s, 23, 5.6), h(3.9 * s, 29, 4.4), h(3.2 * s, 36, 3.0)), np.array((0.9, 1.7, 1.9, 1.7)) * z), 0.4)
        m.add(Tube((h(1.2 * s, 15, 6.9), h(1.35 * s, 22, 5.6), h(1.4 * s, 28, 4.4), h(1.2 * s, 33.0 - 1.6 * s, 3.7)), np.array((1.2, 1.35, 1.3, 1.0)) * z), 0.25, "head")
        for n in range(6):  # the torn edge itself
            y = 18 + 3.2 * n + rng.uniform(-0.8, 0.8)
            a = h(np.interp(y, (17, 24, 30, 36), (4.6, 5.6, 5.7, 4.6)) * s, y, np.interp(y, (17, 36), (6.4, 2.2)) + rng.uniform(-0.3, 0.6))
            m.add(Tube((a - 1.4 * z * h.ways[1], a + z * v(-0.5 * s, 0, rng.uniform(0.2, 0.9)), a + 1.4 * z * h.ways[1]), (0.5, rng.uniform(0.8, 1.2), 0.5)), 0.4, "head")
        f.cut(h.ball((1.5 * s, 37.0, 0.8), (1.3, 4.2, 2.6)), 0.3)
        for jaw, first, last, count, tall in ((False, 6, 34.5, 9, (5, 5, 5.5, 5, 7, 6, 5.5, 11, 7)), (True, 7, 33.5, 9, (4.5, 5, 5, 6, 5, 6.5, 5, 11, 6))):
            along = np.linspace(first, last, count) + rng.uniform(-0.5, 0.5, count)
            side = np.interp(along, (6, 20, 30, 35), (8.0, 6.9, 5.2, 2.9)) if not jaw else np.interp(along, (6, 20, 30, 34), (8.2, 7.0, 4.8, 2.4))
            teeth(m, h, [(x * s, a, long * rng.uniform(0.85, 1.12), 1.15 + 0.06 * long) for x, a, long in zip(side, along, tall, strict=True)], jaw)
    # ONE EAR, a leaf of hide laid back, hollow in front and torn along its edge; the other is a stump.
    m.add(Tube((h(6.5, 1, 8), h(10.5, -8, 13), h(12, -22, 14)), np.array((2.6, 3.2, 0.8)) * z), 0.9, "head")
    f.cut(Tube((h(9.4, -2.5, 12.6), h(12.2, -9, 15.6), h(13.0, -18, 16.2)), np.array((1.2, 2.5, 1.2)) * z), 0.4)
    f.cut(Tube((h(14.6, -13, 12), h(12.2, -14.5, 14.5)), 0.9), 0.3)
    f.cut(Tube((h(8.0, -15, 16), h(11.0, -16.5, 13.5)), 0.7), 0.3)
    m.add(Tube((h(-6.5, 1, 8), h(-9.5, -4, 11)), np.array((2.8, 2.0)) * z), 0.9, "head")
    f.cut(h.ball((-11, -5.5, 12.5), (2.4, 2.6, 2.2)), 0.4)
    f.cut(Tube((h(0, 20, -6), h(0, 2, -8), v(0, -76, 73), v(0, -62, 73)), (4.4, 4.6, 4.4, 2.6)), 0.8)
    # IN THE SPLIT a wall of raw flesh and the burning gullet close the view from one side to the other: one sees fire there and never the floor.
    lip, floor = (h(0, 11, -3), h(0, 2, -4), v(0, -79, 84), v(0, -64, 86)), (h.jaw(0, 13, 0), h.jaw(0, 2, 0), v(0, -78, 71), v(0, -62, 73))
    for share in (0.0, 0.3, 0.6, 0.95):
        m.add(Tube(spline(np.array([np.array(a) * (1 - share) + np.array(b) * share for a, b in zip(lip, floor, strict=True)], float), 7), (1.5, 1.9, 2.3, 2.5, 2.4, 2.4, 2.2)), 1.2)
    for p in (h(0, 9, -7), h(0, 0, -8), v(0, -78, 77), v(0, -66, 78)):
        m.coal(p, 7.5, 1.0)
    slab(f, h(0, 4, 10), h.ways[2] - 0.15 * h.ways[1], 11, 13, 8, 1.6, 0.3, 4)
    m.crust.append((h(0, 3, 10), 10.0))
    m.bare = [(h(0, 20, 5.5), 4.6), (h(0, 28, 4), 4.6), (h(0, 35, 2), 4.4)]


# which bone moves what ----------------------------------------------------------------------------------------------------


def along_the_back(m: Hound, points):
    """The share of each bone of `ALONG` in each point, by where along the back it lies: soft over a hand's breadth at every joint."""
    line = np.array([m.tail_end, *(m.joints[k] for k in ALONG), m.joints["head"]])
    long = np.linalg.norm(np.diff(line, axis=0), axis=1)
    begins = np.concatenate(((0,), np.cumsum(long)))
    best, where = np.full(len(points), 1e9), np.zeros(len(points))
    for k in range(len(long)):
        way = (line[k + 1] - line[k]) / long[k]
        t = (points - line[k]) @ way
        t = np.clip(t, 0 if k else -9, long[k])
        gap = np.linalg.norm(points - line[k] - t[:, None] * way, axis=1)
        nearer = gap < best
        best, where = np.where(nearer, gap, best), np.where(nearer, begins[k] + t, where)
    # A BONE MOVES WHAT LIES BEHIND ITS JOINT, seen from the pelvis: the tail's towards the tip, the neck's towards the skull.
    edges, out = begins, np.zeros((len(points), len(ALONG)))
    tail, trunk = ALONG.index("pelvis"), len(ALONG)
    reach = [(edges[k], edges[k + 1]) for k in range(tail)] + [(edges[tail], edges[tail + 2])] + [(edges[k + 1], edges[k + 2]) for k in range(tail + 1, trunk)]
    for k, (a, b) in enumerate(reach):
        soft = 0.28 * (b - a)
        rises = 1.0 if k == 0 else np.clip((where - a) / (2 * max(soft, 0.28 * (reach[k - 1][1] - reach[k - 1][0]))) + 0.5, 0, 1)
        falls = 0.0 if k == trunk - 1 else np.clip((where - b) / (2 * max(soft, 0.28 * (reach[k + 1][1] - reach[k + 1][0]))) + 0.5, 0, 1)
        out[:, k] = np.clip(rises - falls, 0, 1)
    return out / out.sum(1, keepdims=True)


def weights(m: Hound, corners, faces=None):
    """The share of each bone of `BONES` in each corner: legs and head by the shape that is nearest, the back by where along it a corner lies."""
    names, share = bone_weights(m.flesh.hung, corners, 2.2, 99)
    if faces is not None:
        pairs = np.array([(f[k], f[(k + 1) % len(f)]) for f in faces for k in range(len(f))])
        for _ in range(3):
            total, many = share.copy(), np.ones(len(share))
            for a, b in (pairs.T, pairs.T[::-1]):
                np.add.at(total, a, share[b])
                np.add.at(many, a, 1)
            share = total / many[:, None]
    out = np.zeros((len(corners), len(BONES)))
    for k, name in enumerate(names):
        if name != "back":
            out[:, BONES.index(name)] = share[:, k]
    out[:, [BONES.index(n) for n in ALONG]] += share[:, [names.index("back")]] * along_the_back(m, corners)
    limit = np.sort(out, 1)[:, -4][:, None]
    out = np.where((out >= limit) & (out > 0.02), out, 0)
    return out / out.sum(1, keepdims=True)
