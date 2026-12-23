"""Three rough shapes for the Imp, to choose one from: the runner on its knuckles, the croucher and the broken back.

    python blender_slot.py --background --factory-startup --python imp_ideas.py -- <folder> [names]

THESE ARE NOT MODELS FOR THE GAME: nothing here counts triangles, has a picture of its surface or a bone. All of it is made from nothing, on
joints written down here. The front is towards minus y, the creature's left is plus x, the lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys
from dataclasses import dataclass

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from field import Ball, Cone, Field, Tube, noise, shards, spline, tube_mesh  # noqa: E402


def v(*p):
    return np.array(p, float)


@dataclass
class Idea:
    """The joints of the middle line and of the left side, and how heavy each part is. `right` changes joints of the right side."""

    middle: dict
    side: dict
    right: dict
    chest: tuple = (15.0, 17.0)  # how wide, and how deep below the backbone
    arm: tuple = (1.0, 1.0)  # how thick, left and right
    claw: float = 15.0
    head: float = 1.0
    pitch: float = 14.0  # how far the head looks down, in degrees
    gape: float = 30.0
    jaw: float = 17.0
    horns: tuple = ()  # rows of points in the head's own directions: side, ahead, up; and how thick at the root
    tail: tuple = ()
    spikes: float = 5.0
    open_back: float = 0.0
    seed: int = 1


IDEAS = {
    # LOW AND LONG: it runs on its knuckles like an ape, the back is the highest point, the head hangs in front of it.
    "runner": Idea(
        {"pelvis": v(0, 24, 44), "s1": v(0, 20, 57), "s2": v(1, 9, 75), "s3": v(0, -7, 84), "neck": v(-1, -19, 82), "head": v(0, -27, 80)},
        {"shoulder": v(19, -8, 80), "elbow": v(35, 3, 50), "hand": v(27, -23, 15), "hip": v(9, 23, 42), "knee": v(20, 4, 36), "heel": v(15, 25, 16), "toe": v(17, 11, 4)},
        {"elbow": v(-34, 7, 51), "hand": v(-31, -9, 14), "knee": v(-19, 11, 32), "heel": v(-14, 33, 18), "toe": v(-16, 21, 4)},
        (16.0, 17.0), claw=16, head=1.12, pitch=24, gape=36, jaw=15.5,
        horns=(((6, -3, 5), (10, -12, 9), (12, -22, 8), (11, -30, 13), 2.3), ((-6, -3, 5), (-10, -11, 10), (-13, -20, 11), (-13, -25, 17), 2.3)),
        tail=(v(0, 29, 43), v(2, 37, 41), v(5, 45, 35)), spikes=6.5, seed=3),
    # ON TWO LEGS, FOLDED: a starved chest over bent legs, claws beside the shins, long horns, the jaw wide open.
    "croucher": Idea(
        {"pelvis": v(0, 13, 55), "s1": v(0, 13, 67), "s2": v(1, 8, 81), "s3": v(0, -4, 93), "neck": v(1, -15, 99), "head": v(2, -23, 104)},
        {"shoulder": v(17, -5, 94), "elbow": v(33, 6, 66), "hand": v(29, -17, 38), "hip": v(9, 13, 53), "knee": v(19, -11, 38), "heel": v(14, 15, 19), "toe": v(16, 0, 4)},
        {"elbow": v(-31, 10, 64), "hand": v(-33, -8, 33), "knee": v(-18, -6, 34), "heel": v(-14, 21, 20), "toe": v(-15, 8, 4)},
        (14.5, 15.0), claw=20, head=1.0, pitch=2, gape=44, jaw=15,
        horns=(((6, -2, 5), (13, -5, 11), (17, -12, 20), (13, -17, 30), 2.7), ((-6, -2, 5), (-12, -6, 12), (-17, -14, 19), (-19, -20, 24), 2.7)),
        tail=(v(0, 19, 54), v(-4, 31, 46), v(-13, 42, 30), v(-8, 55, 18), v(5, 62, 17)), spikes=4.0, seed=7),
    # THE HEAD LOWER THAN THE SHOULDERS: the back has burst like cooled lava, one arm is much the heavier.
    "broken_back": Idea(
        {"pelvis": v(0, 15, 50), "s1": v(-1, 17, 62), "s2": v(-3, 11, 80), "s3": v(-3, -4, 90), "neck": v(-1, -17, 82), "head": v(1, -26, 74)},
        {"shoulder": v(18, -5, 84), "elbow": v(29, 5, 57), "hand": v(24, -14, 35), "hip": v(9, 15, 48), "knee": v(17, -4, 33), "heel": v(13, 18, 16), "toe": v(15, 5, 4)},
        {"shoulder": v(-21, -5, 86), "elbow": v(-37, 2, 54), "hand": v(-33, -20, 19), "knee": v(-16, 2, 31), "heel": v(-13, 25, 17), "toe": v(-14, 13, 4)},
        (17.0, 16.0), arm=(0.85, 1.7), claw=16, head=1.05, pitch=20, gape=40, jaw=16.5,
        horns=(((6, -2, 4), (12, -4, 5), (17, 3, 3), (17, 11, 6), 2.6), ((-6, -2, 4), (-11, -5, 6), (-14, -2, 8), (-14, 2, 9), 3.0)),
        spikes=11.0, open_back=1.0, seed=11),
}


def sides(idea):
    """The joints of both sides; the right one is the left one turned over, with its own changes."""
    left = dict(idea.side)
    return {"l": (1, left), "r": (-1, {n: p * (-1, 1, 1) for n, p in left.items()} | idea.right)}


class Head:
    """The head's own directions: side, ahead and up, in centimetres from the joint at the back of the skull."""

    def __init__(self, idea):
        self.at, self.size, self.pitch = idea.middle["head"], idea.head, idea.pitch
        a = np.radians(idea.pitch)
        self.ways = np.array(((1, 0, 0), (0, -np.cos(a), -np.sin(a)), (0, -np.sin(a), np.cos(a))))

    def __call__(self, side, ahead, up):
        return self.at + self.size * (np.array((side, ahead, up), float) @ self.ways)

    def ball(self, place, radii, pitch=0.0):
        return Ball(self(*place), np.array(radii, float) * self.size, (self.pitch + pitch, 0, 0))

    def jaw(self, idea, x, along, up=0.0):
        """A point of the lower jaw: how far to the side, how far from the hinge, how far above its line."""
        a = np.radians(idea.gape)
        return self(x, -3 + along * np.cos(a) + up * np.sin(a), -2.0 - along * np.sin(a) + up * np.cos(a))


def body(idea):
    """The skin as a field, and what stands on it as tubes: kind, row of points, thickness at each."""
    m, two = idea.middle, sides(idea)
    f = Field((-66, -78, -3), (66, 92, 142), 0.55)
    rng = np.random.default_rng(idea.seed)
    grown = []
    # THE BACKBONE with a knob at each joint, and what little hangs on it.
    line = spline([m[n] for n in ("pelvis", "s1", "s2", "s3", "neck", "head")], 40)
    ahead = np.gradient(line, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    under = np.cross((1.0, 0, 0), ahead)
    under *= np.sign((under * (0, -0.6, -1)).sum(1))[:, None]
    f.add(Tube(line, np.interp(np.arange(40), (0, 8, 20, 30, 39), (5.0, 3.6, 4.4, 4.6, 4.2))), 3)
    wide, deep = idea.chest
    # THE CHEST: a cage that stands clear of a sunken belly. The ribs lie outside a thin core, so that each one shows.
    for k, share in ((21, 0.82), (25, 1.0), (29, 0.92)):
        f.add(Ball(line[k] + under[k] * deep * 0.48, (wide * share * 0.66, deep * 0.50, deep * 0.44)), 3)
    for k in range(8):
        i = 14.5 + 2.2 * k
        p = np.array([np.interp(i, np.arange(40), line[:, n]) for n in range(3)])
        d, h = under[int(i)], ahead[int(i)]
        grow = np.interp(k, (0, 2, 5, 7), (0.80, 0.98, 1.0, 0.74))
        for side in (1, -1):
            a = np.radians(np.linspace(8, (118, 128, 150, 158, 160, 160, 158, 150)[k] + rng.uniform(-6, 6), 9))
            rib = p + side * (wide * grow * np.sin(a))[:, None] * v(1, 0, 0) + (deep * grow * 0.60 * (1 - np.cos(a)))[:, None] * d - (4.0 * np.sin(a / 1.6))[:, None] * h
            f.add(Tube(rib, np.array((1.4, 1.4, 1.35, 1.3, 1.3, 1.25, 1.2, 1.05, 0.8)) * rng.uniform(0.9, 1.15)), 0.8)
    f.add(Ball(line[8] + under[8] * 2.5, (6.0, 5.0, 7.0)), 4)
    f.add(Ball(m["pelvis"] + (0, 0, -1), (9.0, 6.0, 5.5)), 4)
    for side in (1, -1):
        f.add(Tube(m["pelvis"] + np.array(((side * 2, 5, 5), (side * 8, 3, 7), (side * 11, -4, 3))), (1.8, 2.2, 1.6)), 2)
    for k in range(13):
        i = 3 + int(2.65 * k)
        here = line[i] - under[i] * (4.0 + 0.6 * (k % 2))
        big = np.interp(k, (0, 4, 8, 12), (0.6, 1.0, 1.25, 0.6)) * rng.uniform(0.75, 1.25)
        f.add(Cone(line[i], here, 2.6, 2.1), 1.6)
        tip = here - under[i] * idea.spikes * big + ahead[i] * -idea.spikes * 0.55 * big + v(rng.uniform(-1, 1), 0, 0)
        grown.append(("horn", np.array((here + under[i] * 1.5, (here + tip) / 2 - under[i] * 0.4, tip)), np.array((2.0, 1.3, 0.2)) * (0.7 + 0.05 * idea.spikes)))
    if idea.open_back:
        # THE BACK HAS BURST along its middle: a deep split, and plates of crust that stand up on both sides of it.
        split = line[17:31] - under[17:31] * 5.0 + v(1.5, 0, 0) * np.sin(np.arange(14) * 0.9)[:, None]
        for k in range(9):
            i, side = 17 + int(1.5 * k), 1 if k % 2 else -1
            root = line[i] + v(side * rng.uniform(5, 9), 0, 0) - under[i] * 3
            tip = root - under[i] * rng.uniform(9, 17) + v(side * rng.uniform(3, 7), 0, 0) - ahead[i] * rng.uniform(2, 7)
            f.add(Cone(root, root * 0.4 + tip * 0.6, 4.2, 2.6), 2.0)
            f.add(Cone(root * 0.4 + tip * 0.6, tip, 2.6, 0.6), 1.0)
        f.cut(Tube(split, np.interp(np.arange(14), (0, 6, 13), (1.0, 3.4, 1.0))), 1.5)
    # THE LIMBS: bone and sinew, thick only at the joints.
    for n, (side, j) in enumerate(two.values()):
        t = idea.arm[n]
        up, low, hand = j["shoulder"], j["elbow"], j["hand"]
        f.add(Cone(m["s3"] + v(side * 5, 4, 3), up + v(-side * 2, 5, 3), 2.8, 3.4), 3)
        f.add(Ball(m["s3"] * 0.45 + up * 0.55 + v(0, 9, 1), (7.0, 2.6, 8.5), (24, 0, side * 14)), 3)
        f.add(Ball(up, np.array((5.0, 5.2, 5.0)) * (0.5 + 0.5 * t)), 4)
        f.add(Tube(np.array((up, up * 0.62 + low * 0.38 + v(side * 0.8, 1, 0), low)), np.array((3.9, 3.5, 2.3)) * t), 2.5)
        f.add(Ball(low + v(0, 1.2, 0), 3.3 * (0.35 + 0.65 * t)), 1.8)
        way = (hand - low) / np.linalg.norm(hand - low)
        f.add(Tube(np.array((low, low * 0.7 + hand * 0.3 + v(side * 1.0, 0.8, 0), low * 0.3 + hand * 0.7, hand)), np.array((2.5, 3.5, 2.3, 2.0)) * t), 2)
        f.add(Tube(np.array((low + v(-side * 1.8, 1, 0), hand + v(-side * 1.4, 0, 0.5))), np.array((1.2, 1.0)) * t), 1.2)
        f.add(Ball(hand + way * 2.5, np.array((3.8, 4.0, 3.4)) * (0.4 + 0.6 * t)), 2)
        # A HAND of three long claws and a thumb: they run forward to the floor when it is near, and hang down when it is not.
        near = hand[2] < 24
        for k, across in enumerate((-1.0, -0.1, 0.85, 1.25)):
            thumb = k == 3
            long = idea.claw * (0.62 if thumb else (0.9, 1.08, 0.95)[k]) * (0.75 + 0.25 * t) * rng.uniform(0.92, 1.08)
            goes = v(across * side * (0.42 if not thumb else -0.8), -0.9 if near else -0.42, -0.35 if near else -0.9)
            goes /= np.linalg.norm(goes)
            root = hand + way * 3.0 + v(across * 2.4 * side * (1 if not thumb else -1), 0, 0) * (0.5 + 0.5 * t)
            knuckle = root + goes * long * 0.42 + v(0, 0, 1.6)
            joint = root + goes * long * 0.78
            tip = joint + goes * long * 0.55 + v(0, 0.5 if near else 1.0, -long * 0.24)
            for p, least in ((knuckle, 2.4), (joint, 1.8), (tip, 0.5)):
                p[2] = max(p[2], least)
            f.add(Tube(np.array((root, knuckle, joint)), np.array((2.1, 1.75, 1.35)) * (0.45 + 0.55 * t)), 1.2)
            grown.append(("claw", spline((joint + (knuckle - joint) * 0.25, joint * 0.5 + tip * 0.5 + v(0, 0, 1.1), tip), 7), np.array((1.35, 1.3, 1.15, 0.95, 0.7, 0.42, 0.10)) * (0.4 + 0.6 * t)))
        hip, knee, heel, toe = (j[k] for k in ("hip", "knee", "heel", "toe"))
        f.add(Tube(np.array((hip, hip * 0.6 + knee * 0.4 + v(side * 1.0, 1.5, 0), knee)), (5.0, 5.0, 2.7)), 3)
        f.add(Ball(knee + v(0, -0.8, 0.4), (3.0, 3.2, 3.5)), 1.8)
        f.add(Tube(np.array((knee, knee * 0.65 + heel * 0.35 + v(0, 1.4, 0), heel)), (2.6, 3.1, 1.7)), 2)
        f.add(Ball(heel, (2.1, 2.6, 2.2)), 1.5)
        f.add(Cone(heel, toe + v(0, 2, 0), 1.9, 2.2), 1.8)
        for across in (-1, 0.05, 1):
            root, tip = toe + v(across * 1.6, 0, -0.4), toe + v(across * 5.0, -9.5 + abs(across) * 2, 0)
            tip[2] = 1.4
            f.add(Tube(np.array((root, (root + tip) / 2 + v(0, 0, 1.6), tip)), (2.0, 1.7, 1.3)), 1.2)
            grown.append(("claw", spline((tip + v(0, 1, 0.3), tip + v(across * 0.8, -3, 0.8), tip + v(across * 1.4, -6.5, -1.0)), 5), (1.2, 1.1, 0.85, 0.5, 0.08)))
    # THE HEAD: a small skull and a long face that is mostly jaw.
    h, jaw = Head(idea), idea.jaw
    f.add(h.ball((0, -1.5, 3.6), (6.0, 7.6, 5.0)), 3)
    f.add(Tube(np.array((h(0, 2, 3.4), h(0, 9, 2.0), h(0, jaw - 3.5, 0.4))), np.array((5.0, 3.7, 2.7)) * h.size), 2.5)
    f.add(Cone(h(-2.0, jaw - 3, 1.2), h(2.0, jaw - 3, 1.2), 1.7, 1.7), 1.4)
    hinge = -3.0
    for side in (1, -1):
        f.add(Tube(np.array((h(side * 1.4, 9.5, 4.4), h(side * 4.4, 6.0, 6.0), h(side * 7.0, 1.5, 5.0))), (1.3, 1.9, 1.4)), 1.2)
        f.add(Tube(np.array((h(side * 3.4, 9.5, 0.2), h(side * 6.6, 4.5, -0.2), h(side * 7.2, -2.5, 0.2))), (1.2, 1.6, 1.5)), 1.4)
        f.add(Tube(np.array((h(side * 6.4, hinge, 1.5), h.jaw(idea, side * 6.4, 1.5), h.jaw(idea, side * 5.4, 0.45 * jaw), h.jaw(idea, side * 2.2, 0.98 * jaw))), np.array((2.0, 2.5, 2.0, 1.5)) * h.size), 1.8)
        # SKIN is still stretched between the jaws at their corner.
        f.add(Tube(np.array((h(side * 5.6, 3.6, -1.4), h.jaw(idea, side * 5.7, 0.40 * jaw, 1.0))), (1.1, 1.0)), 1.6)
    f.add(Cone(h.jaw(idea, -2.0, 0.98 * jaw), h.jaw(idea, 2.0, 0.98 * jaw), 1.7 * h.size, 1.7 * h.size), 1.4)
    f.add(Tube(np.array((m["neck"] + v(0, -1, -3), h.jaw(idea, 0, 0.35 * jaw, -1.0))), (3.0, 1.8)), 2.5)
    for side in (1, -1):
        f.cut(h.ball((side * 4.4, 5.4, 3.0), (2.4, 3.0, 1.9)), 0.7)
        f.cut(h.ball((side * 1.1, jaw - 1.6, 2.4), (0.6, 1.6, 0.9)), 0.4)
    # TEETH: long, thin, of any length, and not one row like a comb's.
    for lower in (False, True):
        for side in (1, -1):
            for k in range(7):
                t = (k + rng.uniform(0.15, 0.85)) / 7
                if rng.random() < 0.1:
                    continue
                along = 3.5 + (jaw - 4.5) * t
                x = side * np.interp(t, (0, 0.7, 1), (5.0, 3.2, 1.1))
                long = rng.uniform(2.6, 4.6) * (1.55 if k in (5, 6) and rng.random() < 0.6 else 1) * (0.8 if t < 0.3 else 1)
                if lower:
                    root, tip = h.jaw(idea, x, along + 2.5, 0.6), h.jaw(idea, x * 1.12, along + 3.4, 1.6 + long)
                else:
                    root, tip = h(x * 0.98, along, -1.2), h(x * 1.08, along + 0.9, -2.0 - long)
                bend = (root + tip) / 2 + v(side * 0.5, -0.4, 0)
                grown.append(("tooth", np.array((root, bend, tip)), (0.85, 0.62, 0.08)))
    for *row, thick in idea.horns:
        points = spline([h(*p) for p in row], 16)
        share = np.linspace(0, 1, 16)
        grown.append(("horn", points, thick * (1 - share**1.3 * 0.95) * (1 + 0.09 * np.sin(share * 34))))
        f.add(Cone(points[0], points[2], thick * 1.5, thick * 1.05), 1.6)
    if idea.tail:
        points = spline(idea.tail, 30)
        share = np.linspace(0, 1, 30)
        f.add(Tube(points, 3.1 * (1 - share) ** 0.8 * (1 + 0.16 * np.sin(share * 40)) + 0.7), 2)
        end = points[-1] - points[-3]
        end /= np.linalg.norm(end)
        grown.append(("horn", np.array((points[-1] - end, points[-1] + end * 4 + v(0, 0, 1), points[-1] + end * 9)), (1.3, 1.1, 0.1)))
    return f, grown


def crust(f, corners, seed, hot):
    """Skin like burnt crust: plates with cracks between them. Answers the moved corners and the layers for the material."""
    away = f.slope(corners)
    warped = corners + 2.6 * np.stack([noise(corners, 6, seed + k) for k in range(3)], 1) + 0.9 * np.stack([noise(corners, 2.2, seed + 40 + k) for k in range(3)], 1)
    face, gap = shards(warped * (1, 1, 0.8), 6.0, seed)
    small, thin = shards(warped, 2.4, seed + 5)
    shade = f.shade(corners, away)
    # NOT EVERYWHERE THE SAME: over the back and the limbs' outer side the crust is thick, in the folds the skin is bare.
    thick = np.clip(0.35 + 0.8 * noise(corners, 16, seed + 9) + 0.6 * away[:, 2], 0.1, 1)
    lift = thick * (0.60 * face + 0.25 * small) - thick * (0.80 * np.exp(-gap / 0.30) + 0.35 * np.exp(-thin / 0.2))
    # THE HEAT SITS IN THE CHEST and in the throat and is lost on the way out: a dull glow between the ribs, thin lines near it, nothing beyond.
    near = np.min([np.linalg.norm((corners - place) / size, axis=1) for place, size in hot], 0)
    heat = np.clip(1.35 - near, 0, 1)
    lines = np.exp(-((gap / 0.26) ** 2)) * np.clip(0.55 + 1.3 * noise(corners, 9, seed + 21), 0, 1) * np.clip(1.25 - 0.62 * near, 0, 1)
    inside = np.clip((0.50 - shade) * 3.2, 0, 1) * heat * np.clip(0.55 + 0.7 * noise(corners, 4, seed + 2), 0, 1)
    glow = np.maximum(0.55 * lines, inside)
    return corners + away * lift[:, None], {"open": shade, "thick": thick, "glow": glow, "ash": np.clip(away[:, 2] * 1.1 + 0.35 * small, 0, 1) * thick}


def materials(kit):
    n = kit.Nodes("imp_skin")
    fine, wide = n.noise(0.9, 6, 0.65), n.noise(9, 4)
    colour = n.mix((0.030, 0.011, 0.007), (0.020, 0.016, 0.015), n.fit(n.layer("thick"), 0.15, 0.6))
    colour = n.mix(colour, (0.150, 0.128, 0.112), n.math("MULTIPLY", n.layer("ash"), n.fit(fine, 0.36, 0.66, 0.15, 0.95)))
    colour = n.mix(colour, (0.110, 0.030, 0.014), n.math("MULTIPLY", n.fit(wide, 0.5, 0.68), 0.55))
    colour = n.mix((0.006, 0.003, 0.002), colour, n.fit(n.layer("open"), 0.10, 0.75))
    n.set(Base_Color=colour, Roughness=n.fit(fine, 0.3, 0.7, 0.55, 0.9), Normal=n.bump(fine, 0.16))
    n.set(Emission_Color=n.mix((0.55, 0.030, 0.004), (1.0, 0.16, 0.018), n.layer("glow")), Emission_Strength=n.math("MULTIPLY", n.layer("glow"), 0.55))
    out = {"skin": n.material}
    for name, root, tip, rough in (("horn", (0.022, 0.017, 0.014), (0.125, 0.100, 0.078), 0.52), ("claw", (0.020, 0.016, 0.014), (0.200, 0.165, 0.120), 0.42), ("tooth", (0.150, 0.085, 0.040), (0.460, 0.375, 0.240), 0.42)):
        n = kit.Nodes(f"imp_{name}")
        streak = n.noise(0.8, 5)
        n.set(Base_Color=n.mix(root, tip, n.math("MULTIPLY", n.fit(n.layer("along"), 0.1, 0.95), n.fit(streak, 0.25, 0.65, 0.45, 1.0))), Roughness=rough, Normal=n.bump(streak, 0.10))
        out[name] = n.material
    return out


def build(kit, idea):
    """The surfaces of one idea, worked out once: what, corners, faces, layers."""
    f, grown = body(idea)
    head = Head(idea)
    hot = [(idea.middle["s3"] * 0.5 + idea.middle["s2"] * 0.5 + v(0, -4, -7), 17.0), (head(0, 1.5, -2.5), 8.0)]
    if idea.open_back:
        hot.append((idea.middle["s3"] * 0.5 + idea.middle["s2"] * 0.5 + v(0, 2, 6), 17.0))
    corners, faces = kit.quads_of(f)
    corners, layers = crust(f, corners, idea.seed, hot)
    made = [("skin", corners, faces, layers)]
    for kind, row, thick in grown:
        points, quads, along = tube_mesh(row, thick, 8 if kind != "tooth" else 6)
        made.append((kind, points, quads, {"along": along}))
    print(f"SM1 imp {corners.shape[0]} corners of skin, {len(grown)} pieces, height {corners[:, 2].max():.0f}, long {np.ptp(corners[:, 1]):.0f}, wide {np.ptp(corners[:, 0]):.0f}", flush=True)
    return made


def put(kit, made, wears, place=(0, 0, 0), turn=0.0):
    import math

    for kind, corners, faces, layers in made:
        thing = kit.new_mesh(kind, corners, faces)
        for name, values in layers.items():
            kit.paint(thing, name, values)
        thing.data.materials.append(wears[kind])
        thing.location, thing.rotation_euler = place, (0, 0, math.radians(turn))


def main():
    import blender_kit as kit
    import skill_models

    folder, *names = sys.argv[sys.argv.index("--") + 1 :]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    made = {name: build(kit, IDEAS[name]) for name in names or IDEAS}
    for floor in ("dark", "light"):
        skill_models.stage(floor == "light")
        wears = materials(kit)
        for k, one in enumerate(made.values()):
            put(kit, one, wears, (-190 + 130 * k, 0, 0), (-28, -20, -34)[k % 3])
        kit.person(place=(195, 0, 0))
        kit.game_camera(800, (0, 0, 45))
        kit.picture(folder / f"game_{floor}.png", (2560, 1440), (0.26, 0.28, 0.76, 0.76))
    for name, one in made.items():
        skill_models.stage(False)
        put(kit, one, materials(kit))
        kit.person(place=(-75, 60, 0))
        for view, place in (("front", (120, -230, 135)), ("side", (290, -10, 75)), ("back", (-130, 215, 165))):
            kit.camera(place, (0, 4, 54), 40)
            kit.picture(folder / f"{name}_{view}.png", (1000, 1000))


if __name__ == "__main__":
    main()
