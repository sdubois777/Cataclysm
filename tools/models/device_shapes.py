"""The common trap and the common gadget as models of several parts, as numbers only: the iron jaw and the lantern staff.

The coordinator chose both on 2026-12-23 from the six ideas of `device_ideas.py`. They serve every Cataclysm, so nothing on them belongs to
one: forged iron, dark wood, leather. THE SKILL INSIDE shows as embers, and the third picture's blue says where; the game's material
gives them the skill's own colour.

In centimetres, looking along +X, the foot at Z = 0. EACH PART HAS ITS TURNING POINT AT NOUGHT; `PARTS` says where it hangs, and how it is
turned while the device waits and while it works.
"""

from __future__ import annotations

import numpy as np
from death_shapes import TAU, _around, _grid, _open_grid, frames, hose, placed, sheet, to_and_fro
from field import noise, ridges, spline
from skill_shapes import Body, join, step

#: Where each part lies in the devices' own shared picture: left, bottom, wide, high.
BOXES = {
    "iron": (0.0, 0.75, 1.0, 0.25),
    "wood": (0.0, 0.5, 1.0, 0.25),
    "leather": (0.0, 0.375, 1.0, 0.125),
    "bone": (0.0, 0.3125, 0.5, 0.0625),
    "embers": (0.0, 0.0, 0.3125, 0.3125),
}
#: How many centimetres of a bar, a pole, a strap and a splinter their pictures hold, and how thick the pieces were that were photographed.
LONG = {"iron": 60.0, "wood": 150.0, "leather": 60.0, "bone": 12.0}
THICK = {"iron": 1.6, "wood": 3.6, "leather": 0.8, "bone": 0.9}


def rod(points, thick, of="iron", sides=6, rows=None, flat=1.0, start=0.0, tips=True) -> Body:
    """A bar along some points. `flat` squeezes it, which makes a strap of it; `start` is where in the picture it begins, 0 to 1."""
    points = np.asarray(points, float)
    line = spline(points, rows or 4 * len(points)) if len(points) > 2 else points[0] + np.linspace(0, 1, rows or 2)[:, None] * (points[1] - points[0])
    share = np.linspace(0, 1, len(line))
    thick = np.interp(share, np.linspace(0, 1, len(np.atleast_1d(thick))), np.atleast_1d(np.asarray(thick, float)))
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    return hose(line, thick, sides, BOXES[of], to_and_fro(start + gone / LONG[of]), flat, tips=tips)


def lump(at, size, of="iron", sides=7, tall=0.9) -> Body:
    """A forged knob."""
    b = np.radians((-62, -20, 25, 64))
    corners_at = np.stack((0 * b, 0 * b, np.sin(b) * size * tall), 1)
    return placed(hose(corners_at, np.cos(b) * size, sides, BOXES[of], 0.3 + 0.03 * np.arange(4)), move=at)


def wound(at, way, thick, wide, turns=4, sides=4) -> Body:
    """A strap wound round a pole."""
    line = np.asarray(at, float) + np.linspace(-0.5, 0.5, 3)[:, None] * wide * np.asarray(way, float) / np.linalg.norm(way)
    one, two = frames(line)
    a = np.linspace(0, TAU * turns, 7 * turns + 1)
    middle = np.asarray(at, float) + np.outer((a / a[-1] - 0.5) * wide, np.asarray(way, float) / np.linalg.norm(way))
    middle = middle + thick * (1 + 0.05 * np.sin(a * 1.7))[:, None] * (np.cos(a)[:, None] * one[1] + np.sin(a)[:, None] * two[1])
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(middle, axis=0), axis=1))]
    return hose(middle, np.full(len(a), wide / turns * 0.60), sides, BOXES["leather"], to_and_fro(gone / LONG["leather"]), 0.75)


def embers(size, bulge, sides=12) -> Body:
    """A round bed of embers, seen from above."""
    r = np.array((1.0, 0.66, 0.33))
    a = TAU * np.arange(sides + 1) / sides
    corners = np.stack((r[:, None] * np.cos(a) * size, r[:, None] * np.sin(a) * size, np.broadcast_to(bulge * (1 - r[:, None] ** 2), (3, sides + 1))), -1)[:, :-1]
    u, v = 0.5 + 0.49 * r[:, None] * np.cos(a), 0.5 + 0.49 * r[:, None] * np.sin(a)
    made = sheet(corners, u, v, BOXES["embers"], True, (None, (0, 0, bulge)))
    x0, y0, w, h = BOXES["embers"]
    made.places = [(p[0], p[1], (x0 + w * 0.5, y0 + h * 0.5)) if len(f) == 3 else p for f, p in zip(made.faces, made.places, strict=True)]
    return made


# the iron jaw ------------------------------------------------------------------------------------------------------------------------

JAW_WIDE, JAW_DEEP = 27.0, 25.0


def jaw_frame() -> Body:
    """What lies on the floor: two crossed straps, the two springs at the sides, and a chain to an iron peg."""
    rng = np.random.default_rng(3101)
    parts = [rod(((-27, 0, 2.0), (-10, 0.4, 1.2), (10, -0.3, 1.2), (27, 0, 2.0)), (2.3, 2.6, 2.3), sides=6, rows=6, flat=0.42),
             rod(((0.4, -19, 1.8), (0, -8, 1.1), (0, 8, 1.1), (-0.4, 19, 1.8)), (1.7, 2.1, 1.7), sides=6, rows=6, flat=0.42, start=0.3)]
    for side in (1, -1):
        # A SPRING: a strap that comes out below the hinge, folds back on itself and holds both jaws from below.
        parts.append(rod(((side * 24, 1.6, 2.2), (side * 36, 2.0, 2.0), (side * 46, 1.0, 3.6), (side * 43, 0.2, 7.6), (side * 34, -0.6, 7.4), (side * 26.5, 0, 4.6)),
                         (2.4, 2.6, 2.7, 2.6, 2.4, 2.2), sides=6, rows=13, flat=0.34, start=0.2 + 0.3 * (side > 0)))
        parts += [lump((side * 27, 0, 4.0), 2.9), lump((side * 24.3, 0, 3.2), 1.9, sides=6)]
    # THE CHAIN lies as it fell.
    x, y = -47.0, 0.0
    for k in range(6):
        turn = np.radians(180 + (24, -30, 20, 34, -16, -28)[k])
        x, y = x + 5.6 * np.cos(turn) * 0.5, y + 5.6 * np.sin(turn) * 0.5
        a = TAU * (np.arange(9) % 8) / 8
        ring = np.stack((3.7 * np.cos(a), 2.1 * np.sin(a), 0 * a), 1)
        lay = np.array(((np.cos(turn), -np.sin(turn), 0), (np.sin(turn), np.cos(turn), 0), (0, 0, 1)))
        tilt = np.radians(74 if k % 2 else rng.uniform(4, 12))
        lay = lay @ np.array(((1, 0, 0), (0, np.cos(tilt), -np.sin(tilt)), (0, np.sin(tilt), np.cos(tilt))))
        parts.append(placed(rod_ring(ring, 0.72, 4), lay, (x, y, 2.7 if k % 2 else 1.3)))
        x, y = x + 5.6 * np.cos(turn) * 0.5, y + 5.6 * np.sin(turn) * 0.5
    parts += [rod(((x + 0.5, y, -4), (x - 1.2, y - 0.6, 5), (x - 2.0, y - 1, 11)), (1.0, 1.35, 1.5), rows=4), lump((x - 2.2, y - 1.1, 11.6), 2.4, tall=0.55)]
    return join(parts)


def rod_ring(line, thick, sides, start=0.1) -> Body:
    """A closed ring of bar: `line` ends where it begins."""
    line = np.asarray(line, float)
    ahead = np.roll(line[:-1], -1, 0) - np.roll(line[:-1], 1, 0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    normal = np.cross(ahead[0], ahead[len(ahead) // 4])
    normal /= np.linalg.norm(normal)
    side = np.cross(ahead, normal)
    b = TAU * np.arange(sides) / sides
    corners = line[:-1, None] + thick * (np.cos(b)[None, :, None] * side[:, None] + np.sin(b)[None, :, None] * normal)
    many = len(corners)
    corners = np.concatenate((corners, corners[:1]))
    share = np.linspace(0, 1, many + 1)
    round_ = np.linalg.norm(np.diff(line, axis=0), axis=1).sum()
    made = sheet(corners, start + to_and_fro(2 * share)[:, None] * min(round_ / 2 / LONG["iron"], 0.85), np.linspace(0, 1, sides + 1)[None], BOXES["iron"], True, flip=True)
    made.faces = [tuple(k % (many * sides) for k in f) for f in made.faces]
    for name in ("open", "shut", "late", "sway", "along", "part", "ring", "pale", "glow", "fold", "root", "lid", "phase"):
        setattr(made, name, getattr(made, name)[: many * sides])
    return made


def jaw(side: int) -> Body:
    """Half a ring with teeth, lying flat toward +y or -y; it turns about the X axis. No two teeth are alike, one is broken off."""
    rng = np.random.default_rng(3110 + side)
    a = np.linspace(0.04, np.pi - 0.04, 9)
    arc = np.stack((JAW_WIDE * np.cos(a), side * JAW_DEEP * np.sin(a), 0.5 * np.sin(3 * a + side)), 1)
    parts = [rod(arc, (1.9, 1.45, 1.6, 1.5, 1.65, 1.45, 1.9), sides=6, rows=15, start=0.25 * (side > 0))]
    for k in range(9):
        b = np.pi * (k + 0.8 + rng.uniform(-0.22, 0.22)) / 9.6
        root = np.array((JAW_WIDE * np.cos(b), side * JAW_DEEP * np.sin(b), 0.3))
        long = rng.uniform(6.0, 10.5) * (0.45 if k == (3 if side > 0 else 6) else 1)
        lean = np.array((-0.10 * np.cos(b), -0.12 * side * np.sin(b), 1.0)) + rng.normal(0, 0.07, 3) * (1, 1, 0)
        end = 0.9 if long < 5 else 0.12
        parts.append(rod((root, root + lean * long * 0.5 + (0.3 * np.cos(b), 0, 0), root + lean * long), (1.55, 1.05, end), sides=5, rows=3, start=rng.uniform(0, 0.8)))
    return join(parts)


def jaw_plate() -> Body:
    """The plate that one steps on: a shallow iron dish with embers in it."""
    r, z = np.array((4.0, 9.6, 10.6, 9.7, 8.3, 7.6)), np.array((-1.0, -0.8, 0.3, 1.5, 1.2, 0.2))
    a = TAU * np.arange(14) / 14
    r = r[:, None] * (1 + 0.025 * np.sin(3 * a + 1) + 0.015 * np.sin(5 * a))
    dish = np.stack((r * np.cos(a), r * np.sin(a), np.broadcast_to(z[:, None], r.shape)), -1)
    made = sheet(dish, np.array((0.0, 0.1, 0.13, 0.16, 0.19, 0.21))[:, None], np.linspace(0, 1, 15)[None], BOXES["iron"], True)
    return join([made, placed(embers(8.0, 1.3), move=(0, 0, 0.3))])


# the lantern staff ---------------------------------------------------------------------------------------------------------------------

HOOK = np.array((38.0, 0.0, 128.0))  # where the cage hangs


def staff() -> Body:
    """A crooked pole held in the floor by six iron claws, bound with leather, a few charms of bone on cords."""
    rng = np.random.default_rng(3120)
    line = ((0, 0, -4), (2.6, 1, 24), (3, 1, 44), (-1.5, -1.6, 66), (-3, -2, 86), (0, -1, 106), (4, 0, 122), (10, 0, 136), (19, 0, 144.5), (29, 0, 143.5), (35.5, 0, 137), (38, 0, 129.5))
    parts = [rod(line, (4.1, 3.7, 3.9, 3.3, 3.6, 3.1, 3.2, 2.9, 2.6, 2.3, 1.7, 1.0), "wood", 8, 26)]
    # THE STUB of a branch that was cut off, and an iron shoe at the hook's end.
    parts.append(rod(((-2.5, -1.5, 74), (-6.5, 1.5, 80), (-9, 3, 83)), (2.2, 1.6, 1.25), "wood", 6, 4, start=0.4))
    parts.append(rod(((34, 0, 139.3), (37, 0, 134), (38, 0, 128)), (2.6, 2.2, 1.5), rows=4, sides=7))
    for z, wide, turns in ((31, 9, 4), (86, 12, 5), (119, 8, 3)):
        at = np.array([np.interp(z, [p[2] for p in line[:8]], [p[k] for p in line[:8]]) for k in range(3)])
        parts.append(wound(at, (0.02, 0, 1), 3.8, wide, turns))
    for k in range(6):
        b = 1.05 * k + rng.uniform(-0.15, 0.15)
        out, far = np.array((np.cos(b), np.sin(b), 0)), rng.uniform(0.85, 1.2)
        parts.append(rod((out * 2.4 + (0, 0, 15), out * 5.5 * far + (0, 0, 11), out * 14 * far + (0, 0, 6.5), out * 20 * far + (0, 0, -3)), (1.5, 2.2, 1.9, 0.4), rows=6, start=0.15 * k))
    parts.append(rod_ring(np.stack((4.6 * np.cos(np.linspace(0, TAU, 11)) + 1, 4.6 * np.sin(np.linspace(0, TAU, 11)) + 0.5, np.full(11, 13.5)), 1), 1.0, 5))
    for k in range(4):
        x, y, z = -4.0 - 2.1 * k, 3.5 - 2.6 * k, 99.0 - 5.5 * k
        long = rng.uniform(8, 15)
        parts.append(rod(((-2, -1.5 + 0.5 * k, 104 - 3 * k), (x, y, z), (x - 0.3, y, z - long)), (0.42, 0.42, 0.42), "leather", 4, 6))
        parts.append(rod(((x - 0.3, y, z - long + 0.6), (x + 0.2, y + 0.3, z - long - 4.5), (x - 0.4, y, z - long - 10)), (0.75, 1.15, 0.12), "bone", 5, 4))
    return join(parts)


def cage() -> Body:
    """A chain of four links and a cage of bent bars round the skill's embers. It hangs from nought and swings about it."""
    rng = np.random.default_rng(3130)
    parts, z = [], 0.0  # the embers lie at -36.7: `LIGHTS`
    for k in range(4):
        a = TAU * (np.arange(9) % 8) / 8
        ring = np.stack((1.9 * np.sin(a), 0 * a, z - 2.6 + 3.3 * np.cos(a)), 1)
        turn = np.radians(90 * (k % 2) + rng.uniform(-12, 12))
        parts.append(placed(rod_ring(ring, 0.62, 4), ((np.cos(turn), -np.sin(turn), 0), (np.sin(turn), np.cos(turn), 0), (0, 0, 1))))
        z -= 4.3
    core, size = np.array((0.0, 0.0, z - 19.5)), 14.0
    bars = 7
    for k in range(bars):
        b = TAU * (k + rng.uniform(-0.12, 0.12)) / bars
        out = np.array((np.cos(b), np.sin(b), 0)) * size * rng.uniform(0.95, 1.06)
        parts.append(rod((core - (0, 0, size * 1.15), core + out * 0.62 - (0, 0, size * 0.92), core + out - (0, 0, size * 0.25), core + out * 0.86 + (0, 0, size * 0.55), core + out * 0.12 + (0, 0, size * 1.22)),
                         (0.7, 1.05, 1.0, 1.0, 0.85), sides=5, rows=8, start=0.13 * k))
    a = np.linspace(0, TAU, 15)
    parts.append(rod_ring(np.stack((size * 1.02 * np.cos(a), size * 1.02 * np.sin(a), core[2] - 2 + 0.5 * np.sin(2 * a)), 1), 1.05, 5))
    parts += [lump(core + (0, 0, size * 1.27), 3.0), lump(core - (0, 0, size * 1.17), 2.2, tall=1.5)]
    # THE EMBERS: an uneven ball, its picture from above and from below.
    ball = embers(8.6, 0.0, 12)
    r = np.hypot(ball.open[:, 0], ball.open[:, 1]) / 8.6
    high = 8.6 * np.sqrt(np.clip(1 - r**2, 0, 1))
    for sign in (1, -1):
        half = embers(8.6, 0.0, 12)
        half.open = half.open * (1, 1, 0) + np.stack((0 * r, 0 * r, sign * high), 1)
        half.open = half.open * (1 + 0.10 * noise(half.open, 6, 3131))[:, None] + core
        half.shut = half.open
        if sign < 0:
            half.faces, half.places = [f[::-1] for f in half.faces], [p[::-1] for p in half.places]
        parts.append(half)
    return join(parts)


#: Every part: how it is made, where its turning point hangs, and its turn in degrees about X, Y and Z while the device waits and works.
PARTS = {
    "IronJaw_frame": (jaw_frame, (0, 0, 0), (0, 0, 0), (0, 0, 0)),
    "IronJaw_plate": (jaw_plate, (0, 0, 3.0), (0, 0, 0), (0, 0, 0)),
    "IronJaw_jaw_left": (lambda: jaw(1), (0, 0, 4.0), (6, 0, 0), (84, 0, 0)),
    "IronJaw_jaw_right": (lambda: jaw(-1), (0, 0, 4.0), (-6, 0, 0), (-84, 0, 0)),
    "LanternStaff_staff": (staff, (0, 0, 0), (0, 0, 0), (0, 0, 0)),
    "LanternStaff_cage": (cage, tuple(HOOK), (0, 0, 0), (0, -42, 0)),
}

#: Where the skill's light burns, measured from the turning point of the part that carries it.
LIGHTS = {"IronJaw_plate": (0.0, 0.0, 4.0), "LanternStaff_cage": (0.0, 0.0, -36.7)}


def for_unreal(at, turns):
    """A place and a turn as Unreal takes them: its y runs the other way, and a turn is pitch, yaw and roll."""
    return [at[0], -at[1], at[2]], [-turns[1], -turns[2], turns[0]]


# what is photographed ----------------------------------------------------------------------------------------------------------------------


def straight(of, turn, share, lift=0.0):
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    r = THICK[of] + lift
    return np.stack((share * LONG[of], r * np.cos(turn), r * np.sin(turn)), -1)


def straight_skin(of, rows=50, sides=24) -> Body:
    turn, share = TAU * np.arange(sides) / sides, np.linspace(0, 1, rows)
    return sheet(straight(of, turn[None], share[:, None]), share[:, None], np.linspace(0, 1, sides + 1)[None], BOXES[of], True)


def fine_iron(around=420, down=2400):
    """Forged iron, dark, its edges rubbed bright, with rust in the hollows."""
    t, a = _around(down, around)
    smooth = straight("iron", a, t)
    dents, small = noise(smooth, 2.3, 141), noise(smooth, 0.9, 142)
    pits = np.clip(noise(smooth, 0.40, 143) - 0.30, 0, 1)
    scale = step(noise(smooth, 1.6, 144) + 0.5 * noise(smooth, 0.6, 145), 0.10, 0.25)
    corners = straight("iron", a, t, 0.10 * dents + 0.04 * small + 0.035 * scale - 0.12 * pits)
    return corners, _grid(down, around)[:, ::-1], {"open": np.clip(1 - 1.4 * pits, 0, 1), "rim": step(dents + 0.4 * small, 0.25, 0.8) * (1 - scale), "iron": scale}


def fine_wood(around=420, down=2600):
    """Dark root wood: twisted grain, long cracks, knots."""
    t, a = _around(down, around)
    smooth = straight("wood", a, t)
    twisted = straight("wood", a + 2.2 * t, t)
    grain = ridges(twisted * (0.06, 1, 1) + 0.25 * noise(smooth, 7, 151)[:, None], 1.5, 152, 3)
    crack = step(ridges(twisted * (0.05, 1, 1) + 0.3 * noise(smooth, 10, 153)[:, None], 3.6, 154, 1), 0.93, 0.99) * step(noise(smooth, 16, 155), -0.05, 0.3)
    knots = np.zeros(len(t))
    for where, side, size in ((17, 1.0, 1.5), (52, 4.1, 1.9), (88, 2.4, 1.3), (121, 5.3, 1.7)):
        far = np.hypot((smooth[:, 0] - where) * 0.8, THICK["wood"] * ((a - side + np.pi) % TAU - np.pi)) / size
        knots = np.maximum(knots, np.exp(-((far - 0.9) ** 2) / 0.14))
    corners = straight("wood", a, t, 0.42 * (grain - 0.6) - 0.55 * crack + 0.38 * knots)
    return corners, _grid(down, around)[:, ::-1], {"open": np.clip(1 - 1.6 * np.clip(0.5 - grain, 0, 1) - crack, 0, 1), "rim": np.clip(step(grain, 0.66, 0.9) + 0.4 * knots, 0, 1), "iron": 0 * t}


def fine_leather(around=260, down=2000):
    t, a = _around(down, around)
    smooth = straight("leather", a, t)
    cracks = ridges(smooth * (1.3, 1, 1), 0.7, 161, 3)
    corners = straight("leather", a, t, 0.07 * (cracks - 0.6) + 0.05 * noise(smooth, 1.4, 162))
    return corners, _grid(down, around)[:, ::-1], {"open": step(cracks, 0.25, 0.6), "rim": step(cracks, 0.7, 0.92), "iron": 0 * t}


def fine_splinter(around=260, down=900):
    t, a = _around(down, around)
    smooth = straight("bone", a, t)
    grain = ridges(smooth * (0.12, 1, 1), 0.5, 171, 3)
    corners = straight("bone", a, t, 0.08 * (grain - 0.6))
    return corners, _grid(down, around)[:, ::-1], {"open": step(grain, 0.2, 0.55), "rim": step(grain, 0.65, 0.9), "inside": 0 * t, "wet": 1 - step(t, 0.05, 0.3)}


def fine_embers(many=700):
    """Broken coals with light between them."""
    x, y = (k.ravel() for k in np.meshgrid(np.linspace(-10, 10, many), np.linspace(-10, 10, many), indexing="ij"))
    at = np.stack((x, y, 0 * x), -1)
    gap = step(ridges(at + 0.9 * noise(at, 2.4, 181)[:, None], 2.7, 182, 2), 0.76, 0.97)
    lumps = noise(at, 1.9, 183) + 0.4 * noise(at, 0.7, 184)
    heat = np.clip(gap**1.4 * (0.40 + 0.9 * step(noise(at, 5.5, 185), -0.4, 0.5)) + 0.16 * step(noise(at, 4.0, 187), -0.2, 0.6) * np.clip(0.6 + noise(at, 0.8, 186), 0, 1), 0, 1)
    return np.stack((x, y, 0.35 * lumps - 0.55 * gap), -1), _open_grid(many, many), {"open": np.clip(1 - gap, 0, 1), "rim": step(lumps, 0.3, 0.8), "throat": heat}


def embers_skin() -> Body:
    t = np.linspace(-10, 10, 5)
    corners = np.stack(np.broadcast_arrays(t[None], t[:, None], 0.0), -1)
    return sheet(corners, (t[None] + 10) / 20, (t[:, None] + 10) / 20, BOXES["embers"])
