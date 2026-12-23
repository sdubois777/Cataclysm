"""The bones of Death's servants on the joints of the player's own skeleton, as numbers only: no Blender in here.

ONE SKELETON for the Barrow Guard, the Husk, the Bone Reaper and the Skeletal Mage, so that they can share their clips. Its joints are read
from a file that Unreal wrote (`joints_from`); that skeleton is the engine's and is not in git, and neither is that file.

DIRECTIONS HERE are Blender's: the front is -Y, the left hand is at +X, up is +Z, in centimetres. Unreal's file has +Y in front. `at` takes
side, forward and up, so nothing below has to think of it. The pictures and what a corner knows are those of `death_shapes.py`, and:

    `part`   the number of the bone a corner hangs on, in `BONES`: always one bone alone, for bone does not bend
    `late`   the second bone a corner of cloth or skin hangs on, and `sway` how much of it, 0 to 1. For bone that is 0
    `along`  how loose a corner is: 0 on bone, iron and stone, and up to 1 at the lower end of a strip of linen
    `glow`   the lower jaw is 1: it turns about the line from side to side through `jaw_hinge`
"""

from __future__ import annotations

import json
import pathlib

import numpy as np
from death_grave_shapes import between, facing
from death_shapes import TAU, _lid, hose, long_bone, numbered, placed, sheet, skull_place
from skill_shapes import Body, join

FINGERS = ("index", "middle", "ring", "pinky")
BONES = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"]
BONES += [f"{name}_{s}" for s in "lr" for name in (
    "clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "ball", "thumb_01", "thumb_02", "thumb_03",
    *(f"{finger}_{k}" for finger in FINGERS for k in ("metacarpal", "01", "02", "03")))]
FEW = (-4.0, 1.5, 9, 26, 54, 80, 90, 97, 102.5)
#: Where the skull's middle lies, seen from the joint of the head: to the side, forward and up.
SKULL = (0.0, 2.2, 8.4)
HINGE = (-1.7, 0.0, -3.4)  # of the jaw, from the skull's middle, the skull looking along +X


def at(side, forward, up):
    return np.stack(np.broadcast_arrays(np.asarray(side, float), -np.asarray(forward, float), np.asarray(up, float)), -1)


def joints_from(path) -> dict[str, np.ndarray]:
    """Every joint's place, from `{name: [x, y, z]}` as Unreal has them."""
    return {name: np.array((x, -y, z)) for name, (x, y, z) in json.loads(pathlib.Path(path).read_text(encoding="utf-8")).items()}


def hung(one: Body, bone) -> Body:
    """Hang a piece on one bone, or each corner on its own."""
    one.part[:] = [BONES.index(b) for b in bone] if isinstance(bone, list) else BONES.index(bone)
    return one


def rod(line, thick, bone, sides=5, start=0.25, flat=1.0) -> Body:
    line = np.asarray(line, float)
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))] / 110
    return hung(hose(line, thick, sides, "shaft", np.clip(start + far, 0, 0.98), flat), bone)


def spine_line(joints, z):
    """The middle of the backbone at a height: it lies behind the joints the body bends about."""
    names = ("pelvis", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "head")
    where = np.array([joints[n] for n in names])
    behind = np.array((5.0, 3.5, 5.5, 7.2, 6.4, 1.6, -0.4))
    return np.stack((0 * np.asarray(z, float), np.interp(z, where[:, 2], where[:, 1] + behind), z), -1)


def back_bone(size, rng) -> Body:
    """One bone of the back in 29 triangles: a drum along X, its thorn toward +Z and one to each side. `death_shapes.vertebra` is the fine one."""
    parts = [hose(np.array(((-1.7, 0, 0), (1.6, 0, 0))), np.array((2.5, 2.35)), 5, "shaft", np.array((0.0, 0.07)))]
    for tip, root, thick in (((-3.8, 0.3, 8.2), (0.2, 0, 1.2), 1.15), ((-0.6, 5.6, 2.6), (0.2, 0.9, 0.9), 0.95), ((-1.0, -5.3, 2.9), (0.1, -0.9, 0.9), 0.9)):
        root, tip = np.array(root), np.array(tip) * rng.uniform(0.86, 1.08)
        way = (tip - root) / np.linalg.norm(tip - root)
        one = np.cross(way, (1.0, 0, 0))
        one /= np.linalg.norm(one)
        a = TAU * np.arange(3) / 3
        ring = root + thick * (np.cos(a)[:, None] * one + np.sin(a)[:, None] * np.cross(way, one))
        parts.append(_lid(ring, tip, "shaft", 0.82))
    return placed(join(parts), np.eye(3) * size)


def nearest(joints, z, names):
    """The highest of these bones that begins below a height."""
    found = names[0]
    for name in names:
        if joints[name][2] <= z:
            found = name
    return found


def head(joints, rng, open_=9.0, askew=0.0) -> list[Body]:
    """The skull, broken in at the back, and its jaw let down by so many degrees and hanging lower at its left by `askew`."""
    to_front = np.array(((0, 1.0, 0), (-1.0, 0, 0), (0, 0, 1.0)))
    middle = joints["head"] + at(*SKULL)
    round_ = np.array((-180, -145, -112, -84, -62, -46, -33, -20, -9, 0, 9, 20, 33, 46, 62, 84, 112, 145), float)
    up = np.array((-60, -44, -30, -18, -8, 3, 13, 26, 41, 56, 71), float)
    corners, _ = skull_place(round_[None], up[:, None])
    tips = [skull_place(0.0, k)[0] for k in (-89.0, 89.0)]
    made = sheet(corners, (np.r_[round_, 180.0] + 180)[None] / 360, (up[:, None] + 90) / 180, "skull", True, tips)
    y, z = made.open[:, 1], made.open[:, 2]
    made.fold[:] = np.clip(1.3 * np.exp(-(((np.abs(y) - 3.2) / 1.7) ** 2) - ((z + 1.2) / 1.6) ** 2) * (made.open[:, 0] > 2), 0, 1)
    parts = [placed(made, to_front, middle)]
    # THE JAW: a bow from hinge to hinge, taller at its chin, with a row of teeth on it.
    a = np.radians(np.array((-104, -80, -52, -26, 0, 26, 52, 80, 104)))
    bow = np.stack((8.3 * np.cos(a) - 0.4, 5.3 * np.sin(a), np.interp(np.abs(a), (0, 0.9, 1.4, 1.82), (-11.6, -11.0, -9.4, -3.6))), 1)
    # A PLATE OF BONE and not a bow of even thickness: high at the chin, low at the side, broad where it turns up to the hinge.
    out = np.stack((np.cos(a), np.sin(a), 0 * a), 1)
    edge = np.array(((-0.86, 0, 0.5), (-0.42, 0, 0.91), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (-0.42, 0, 0.91), (-0.86, 0, 0.5)))
    c = TAU * np.arange(6) / 6
    high = np.array((1.5, 2.5, 1.65, 1.5, 2.1, 1.6, 1.45, 2.4, 1.35))[:, None] * (np.cos(c) - 0.22 * (np.cos(c) < 0))
    deep = np.array((0.55, 0.62, 0.75, 0.85, 1.15, 0.85, 0.75, 0.62, 0.55))[:, None] * np.sin(c) + 0.5 * (np.cos(c) < -0.4) * np.array((0, 0, 0, 0.4, 1.0, 0.4, 0, 0, 0))[:, None]
    jaw = sheet(bow[:, None] + high[..., None] * edge[:, None] + deep[..., None] * out[:, None], np.linspace(0.3, 0.55, 9)[:, None], np.linspace(0, 1, 7)[None], "shaft", True, (bow[0], bow[-1]))
    # EARTH clings to its lower rim and inside it, and one side of it is browner than the other.
    jaw.fold[:] = np.clip(0.20 + 0.30 * (np.cos(c) < -0.4) + 0.22 * (np.sin(c) < -0.5) + np.linspace(0.22, -0.02, 9)[:, None], 0, 1).ravel().tolist() + [0.5, 0.5]
    b = np.linspace(-1.05, 1.05, 7)
    root = np.stack((8.2 * np.cos(b) - 0.6, 5.2 * np.sin(b), np.full(7, -10.7)), 1)
    row = np.stack((root, root + (0.15, 0, 2.3)))
    share = np.linspace(0, 1, 7)[None]
    teeth = [facing(row + (off, 0, 0), share, np.array((0.03, 0.97))[:, None], "teeth", (way, 0, 0)) for off, way in ((0.35, 1), (-0.35, -1))]
    lower = join([jaw, *teeth])
    lower.glow[:] = 1
    t = np.radians(open_)
    hinge = np.array(HINGE)
    lower = placed(lower, np.eye(3), -hinge)
    lower = placed(lower, np.array(((np.cos(t), 0, np.sin(t)), (0, 1, 0), (-np.sin(t), 0, np.cos(t)))), 0 * hinge)
    t = np.radians(askew)
    lower = placed(lower, np.array(((np.cos(t), np.sin(t), 0), (-np.sin(t), np.cos(t), 0), (0, 0, 1))) @ np.array(((1, 0, 0), (0, np.cos(t), np.sin(t)), (0, -np.sin(t), np.cos(t)))), hinge)
    parts.append(placed(lower, to_front, middle))
    return [hung(one, "head") for one in parts]


def jaw_hinge(joints):
    """The middle of the line about which the jaw turns."""
    return joints["head"] + at(*SKULL) + at(0, HINGE[0], HINGE[2])


def backbone(joints, rng, stout, lean=1.0) -> list[Body]:
    parts, z = [], joints["pelvis"][2] + 1.5
    top = joints["head"][2] + 1.0
    names = BONES[:9]
    while z < top:
        t = (z - joints["pelvis"][2]) / (top - joints["pelvis"][2])
        size = np.interp(t, (0, 0.35, 0.75, 1), (1.18, 0.98, 0.72, 0.62)) * (0.9 + 0.1 * stout)
        step_ = 3.6 * size
        middle = spine_line(joints, z)
        ahead = spine_line(joints, z + 1) - spine_line(joints, z - 1)
        ahead /= np.linalg.norm(ahead)
        back = np.cross(ahead, (1.0, 0, 0))  # +Y, which is behind
        # The drum lies along X with its thorn up: X goes upward here and the thorn backward.
        one = back_bone(size, rng)
        one.open = one.open * (1, lean, lean)
        one = placed(one, np.stack((ahead, np.cross(back, ahead), back), 1), middle + at(*rng.uniform(-0.25, 0.25, 3)))
        parts.append(hung(one, nearest(joints, z, names[:-1])))
        z += step_
    return parts


def cage(joints, rng, stout, broken=(), lean=1.0) -> list[Body]:
    """Ten pairs of ribs, the breastbone, the collar bones and the shoulder blades. `broken` are ribs that end early: pair and side."""
    parts = []
    chest = joints["spine_05"]
    ends = {}
    for k in range(10):
        t = k / 9
        high = chest[2] + 7.5 - 30.5 * t
        root = spine_line(joints, high)
        wide = (7.8 + 8.0 * np.sin(np.pi * (0.13 + 0.62 * t))) * (0.93 + 0.07 * stout)
        for side in (-1, 1):
            end = np.interp(k, (0, 6, 7, 8, 9), (172, 171, 146, 112, 84)) + rng.uniform(-3, 3)
            if (k, side) in broken:
                end = rng.uniform(62, 100)
            a = np.radians(np.linspace(10, end, 6))
            deep = np.interp(k, (0, 3, 9), (7.6, 10.2, 9.2))
            forward = -root[1] + deep * 0.92 - deep * np.cos(a)
            line = at(side * (wide * np.sin(a) + 0.4), forward, high - (5.0 + 5.5 * t) * (1 - np.cos(a)) / 2 - 1.2 * np.sin(a) + rng.uniform(-0.5, 0.5))
            ends[k, side] = line[-1]
            thick = np.array((1.0, 0.72, 0.86, 0.92, 0.86, 0.62)) * (0.75 + 0.25 * stout) * lean
            parts.append(rod(line, thick, "spine_05" if k < 7 else "spine_04", 4, rng.uniform(0.15, 0.45)))
    # THE BREASTBONE lies where the upper ribs of both sides come together.
    meets = [(ends[k, 1][1] + ends[k, -1][1]) / 2 for k in (0, 3, 6)]
    line = np.stack((np.array((0.2, -0.2, 0.1, 0.0)), np.array((*meets, meets[-1] + 0.8)) - 0.2, np.array([ends[k, 1][2] for k in (0, 3, 6)] + [ends[6, 1][2] - 5.5]) + (2.0, 0, 0, 0)), 1)
    front = -meets[0]
    parts.append(rod(line, np.array((2.3, 1.7, 1.9, 0.9)) * lean, "spine_05", 6, 0.3, 0.42))
    for s, side in (("l", 1), ("r", -1)):
        arm = joints[f"upperarm_{s}"]
        start = at(side * 1.6, front - 0.4, line[0, 2] + 0.6)
        end = arm + at(-side * 1.0, 1.2, 3.6)
        middle = [start + (end - start) * t + at(0, 1.9 * np.sin(np.pi * 2 * t), 0.5 * np.sin(np.pi * t)) for t in (0, 0.3, 0.65, 1)]
        parts.append(rod(middle, np.array((1.25, 0.8, 0.85, 1.2)) * (0.8 + 0.2 * stout) * lean, f"clavicle_{s}", 5, 0.4))
        # THE SHOULDER BLADE: a thin three-sided plate behind the ribs, with a crest that runs out over the arm's ball.
        behind = -spine_line(joints, chest[2])[1] - 2.6
        top, tip, joint = at(side * 6.0, behind, chest[2] + 3.0), at(side * 7.4, behind + 0.6, chest[2] - 12.0), arm + at(-side * 2.0, -2.0, -0.5)
        grid = np.array([[top + (joint - top) * u + (tip - (top + (joint - top) * u)) * v for u in (0, 0.5, 1)] for v in (0, 0.45, 0.94)])
        grid[1, 1] += at(0, -0.9, 0)
        u, v = 0.62 + 0.05 * np.arange(3)[None], np.array((0.2, 0.45, 0.7))[:, None]
        blade = [facing(grid + at(0, way * 0.35, 0), u, v, "shaft", at(0, way, 0)) for way in (1, -1)]
        crest = rod([top + (joint - top) * 0.05 + at(0, -0.8, -2.0), top + (joint - top) * 0.6 + at(0, -2.2, 0.4), arm + at(side * 0.8, -1.6, 3.6)], np.array((0.5, 0.9, 1.15)) * lean, f"clavicle_{s}", 4, 0.5)
        rim = rod([joint, tip, top], np.array((1.25, 0.8, 0.6)) * lean, f"clavicle_{s}", 4, 0.3)
        parts += [hung(join(blade), f"clavicle_{s}"), crest, rim]
    return parts


def hips(joints, rng, stout, lean=1.0) -> list[Body]:
    """The two wings of the pelvis with their sockets, the bow in front and the triangle at the end of the backbone."""
    parts, base = [], joints["pelvis"]
    behind = -spine_line(joints, base[2])[1]
    for side in (-1, 1):
        socket = joints["thigh_l" if side > 0 else "thigh_r"]
        crest = at(side * np.array((2.6, 6.8, 11.6, 13.2, 11.6)), behind + np.array((-1.0, -0.6, 3.4, 9.0, 13.4)), base[2] + np.array((4.0, 9.6, 10.6, 8.4, 3.0)))
        low = at(side * np.array((3.2, 6.0, 8.6, 9.8, 10.4)), behind + np.array((0.4, 1.6, 4.0, 7.0, 9.8)), base[2] + np.array((-3.5, -1.8, -0.6, -0.2, 0.0)))
        plate = np.stack((crest, (crest + low) / 2 + at(side * 0.9, -0.4, 0), low))
        out = np.cross(plate[1, 2] - plate[0, 2], plate[1, 3] - plate[1, 1])
        out *= np.sign(out[0] * side) / np.linalg.norm(out)
        u, v = 0.42 + 0.045 * np.arange(5)[None], np.array((0.15, 0.4, 0.65))[:, None]
        wing = [facing(plate + way * out * 0.4, u, v, "shaft", way * out) for way in (1, -1)]
        ring = [
            rod(crest, np.array((1.3, 1.2, 1.35, 1.3, 1.0)) * (0.8 + 0.2 * stout) * lean, "pelvis", 5, 0.05),
            # THE SOCKET and the two bars from it: to the front, where both halves meet, and under it to the seat.
            rod(np.array((socket + at(-side * 2.4, 0, 3.4), socket + at(-side * 1.4, 0, 0.4), socket + at(-side * 2.2, 0, -3.6))), np.array((2.6, 3.7, 2.4)) * lean, "pelvis", 7, 0.0),
            rod(np.array((socket + at(-side * 2.0, 2.0, 1.0), socket + at(-side * 5.6, 5.6, -1.4), at(side * 0.7, -socket[1] + 7.2, socket[2] - 4.6))), np.array((1.5, 1.0, 1.5)) * lean, "pelvis", 5, 0.3),
            rod(np.array((socket + at(-side * 2.6, -0.6, -2.6), socket + at(-side * 3.8, -0.8, -8.0), socket + at(-side * 6.4, 2.6, -8.6), at(side * 0.9, -socket[1] + 6.6, socket[2] - 6.4))), np.array((1.6, 1.8, 0.9, 1.1)) * lean, "pelvis", 5, 0.4),
        ]
        parts += [hung(join(wing), "pelvis"), *ring]
    line = at(np.zeros(4), behind + np.array((0.4, -1.4, -1.2, 1.2)), base[2] + np.array((4.0, 0.0, -5.0, -9.5)))
    parts.append(rod(line, np.array((3.6, 3.3, 1.9, 0.5)) * lean, "pelvis", 6, 0.02, 0.5))
    return parts


def foot(joints, s, rng, lean=1.0, toes=(1.0, 1.0, 1.0, 1.0)) -> list[Body]:
    """`toes`: how long each is against its own usual length; 0 where one has broken off."""
    parts, side = [], 1 if s == "l" else -1
    j = {name[:-2]: place for name, place in joints.items() if name.endswith(f"_{s}")}
    ankle = j["foot"]
    # A FOOT: the heel, the lump under the ankle, and four rays with their toes.
    parts.append(rod(np.array([ankle + at(0, -5.6, -5.2), ankle + at(0, -3.4, -4.4), ankle + at(0, 0.4, -2.6), ankle + at(side * 0.4, 4.4, -3.4)]), np.array((1.7, 2.3, 2.5, 2.1)) * lean, f"foot_{s}", 6, 0.0))
    ball = j["ball"]
    ahead = ball - ankle
    ahead[2] = 0
    ahead /= np.linalg.norm(ahead)
    across = np.array((-ahead[1], ahead[0], 0)) * side
    across *= np.sign(across[0] * side)
    for k, wide in enumerate((-3.3, -1.1, 1.1, 3.2)):
        long = (7.2, 7.4, 6.4, 5.0)[k] * toes[k]
        line = np.array([ankle + ahead * 3.6 + across * wide * 0.45, ankle + ahead * 9 + across * wide * 0.8, ball + across * wide - ahead * (k * 0.8), ball + across * wide * 1.08 + ahead * long * 0.55, ball + across * wide * 1.1 + ahead * long])
        line[:, 2] = (ankle[2] - 3.6, 4.0, 1.5, 1.9 + rng.uniform(0, 0.5), 0.8)
        kept = 5 if toes[k] else 3
        one = rod(line[:kept], np.array((1.25, 0.8, 1.3 if k == 0 else 1.0, 0.7, 0.55))[:kept] * lean * toes[k] ** 0.5 if toes[k] else np.array((1.2, 0.8, 0.75)) * lean, f"foot_{s}", 4, 0.3)
        far = (one.open - ball) @ ahead
        parts.append(hung(one, [f"ball_{s}" if f > -0.8 - k * 0.8 else f"foot_{s}" for f in far]))
    return parts


def hand(joints, s, stout=1.0, lean=1.0, short=(), uneven=0.0) -> list[Body]:
    """`short`: fingers that lost their last bone. `uneven`: by which share one finger is thicker than the next."""
    parts = []
    j = {name[:-2]: place for name, place in joints.items() if name.endswith(f"_{s}")}
    wrist = j["hand"]
    way = (wrist - j["lowerarm"]) / np.linalg.norm(wrist - j["lowerarm"])
    # A HAND: the wrist's lump, and each finger one line of bones that turn at its joints.
    middle = (j["index_metacarpal"] + j["pinky_metacarpal"]) / 2
    parts.append(rod(np.array([wrist - way * 0.8, wrist + (middle - wrist) * 0.6, middle + (middle - wrist) * 0.35]), np.array((1.8, 2.7, 2.3)) * lean, f"hand_{s}", 6, 0.0, 0.55))
    for finger in (*FINGERS, "thumb"):
        names = ["thumb_01", "thumb_02", "thumb_03"] if finger == "thumb" else [f"{finger}_metacarpal", f"{finger}_01", f"{finger}_02", f"{finger}_03"]
        points = [j[n] for n in names]
        points.append(points[-1] + (points[-1] - points[-2]) * (0.85 if finger == "thumb" else 1.05))
        line, thick, bones = [], [], []
        if finger in short:
            points.pop()
        own = 1.0 + uneven * np.sin(2.4 * len(parts) + 0.5)
        for k in range(len(points) - 1):
            a, b = points[k], points[k + 1]
            line += [a, a + (b - a) * 0.5]
            thick += [0.88 if k else 0.85, 0.64]
            bones += [f"{names[k]}_{s}"] * 2
        line.append(points[-1])
        thick.append(0.34)
        bones.append(bones[-1])
        one = rod(np.array(line), np.array(thick) * own * (0.7 + 0.3 * stout) * lean * (0.86 if finger == "pinky" else 1.0), "pelvis", 4, 0.3)
        whose = [b for b in bones for _ in range(4)] + [bones[0], bones[-1]]
        parts.append(hung(one, whose))
    return parts


def limbs(joints, rng, stout, lean=1.0) -> list[Body]:
    parts = []
    for s, side in (("l", 1), ("r", -1)):
        j = {name[:-2]: place for name, place in joints.items() if name.endswith(f"_{s}")}
        # A LEG. `long_bone` has its two knuckles at 0 and its ball at 100, so the thigh runs from the knee up to the hip.
        knee, ankle = j["calf"], j["foot"]
        parts.append(hung(between(long_bone(0, 7, FEW), knee + at(0, 0.3, 0.6), j["thigh"] + at(-side * 0.6, 0, 1.0), 0.60 * stout * lean, at(side, 0.3, 0)), f"thigh_{s}"))
        parts.append(hung(between(long_bone(1, 7, FEW), knee + at(-side * 0.3, 0.4, -2.6), ankle + at(-side * 0.6, 0.4, 0.4), 0.54 * stout * lean, at(0, 1, 0)), f"calf_{s}"))
        thin = np.array([knee + at(side * 2.2, -1.6, -4.0), knee + (ankle - knee) * 0.5 + at(side * 1.9, -1.8, 0), ankle + at(side * 2.0, -0.6, -1.4)])
        parts.append(rod(thin, np.array((1.2, 0.75, 1.35)) * stout * lean, f"calf_{s}", 4, 0.3))
        parts.append(rod(np.array([knee + at(0, 3.6, 2.2), knee + at(0, 4.4, 0.6), knee + at(0, 3.8, -1.2)]), np.array((1.0, 1.9, 0.9)) * stout * lean, f"calf_{s}", 5, 0.02, 0.7))
        parts += foot(joints, s, rng, lean)
        # AN ARM: from the elbow up to the shoulder, and the two bones below it.
        elbow, wrist = j["lowerarm"], j["hand"]
        parts.append(hung(between(long_bone(0, 7, FEW), elbow + at(0, 0, 0.4), j["upperarm"], 0.47 * stout * lean, at(0, 0.4, 0) + at(side, 0, 0)), f"upperarm_{s}"))
        way = (wrist - elbow) / np.linalg.norm(wrist - elbow)
        beside = np.cross(way, at(side * 0.35, 0.6, 0.72))
        beside /= np.linalg.norm(beside)
        parts.append(hung(between(long_bone(1, 6, FEW), elbow - way * 1.6 + beside * 1.3, wrist + beside * 1.5, 0.34 * stout * lean), f"lowerarm_{s}"))
        parts.append(hung(between(long_bone(2, 6, FEW), wrist - beside * 1.3 - way * 0.4, elbow - beside * 1.5 + way * 1.4, 0.34 * stout * lean), f"lowerarm_{s}"))
        parts += hand(joints, s, stout, lean)
    return parts


def human(joints, seed=1, stout=1.0, jaw=9.0, broken=(), lean=1.0) -> Body:
    """A whole bare skeleton. Every bone is a piece of its own. `lean` makes the bones thinner, each at its place, without making the body narrower."""
    rng = np.random.default_rng(seed + 4000)
    parts = head(joints, rng, jaw) + backbone(joints, rng, stout, lean) + cage(joints, rng, stout, broken, lean) + hips(joints, rng, stout, lean) + limbs(joints, rng, stout, lean)
    made = join([numbered(one, k, rng) for k, one in enumerate(parts)])
    made.along[:] = 0
    return made
