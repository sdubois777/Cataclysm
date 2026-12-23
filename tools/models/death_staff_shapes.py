"""Three ideas for the Skeletal Mage's staff: numbers only, no Blender in here.

    spine    a bent human backbone tied with sinew and grey linen; at its top the ribs open like a claw round a skull that hangs in them
    post     a split post from a grave with rusted iron bands; on a short chain an iron cage with a skull in it
    horns    thigh bones tied end to end, an ox's skull with two uneven horns, linen and finger bones hanging down

EACH IS 190 CM LONG: the zero point lies in the grip, the foot 105 below it, the top 85 above it. +Z runs to the head, +X is where the skull looks.
They wear the servants' pictures (`death_servant_shapes.BOXES`) and know the same things in their corners, so they need no material of their own.
"""

from __future__ import annotations

import death_grave_shapes as graves
import numpy as np
from death_body_shapes import back_bone, hung
from death_body_shapes import head as body_head
from death_servant_shapes import BOXES, dead_skull, moved, root_of, snapped, strip
from death_shapes import TAU, hose, link, long_bone, numbered, placed
from field import noise, spline
from skill_shapes import Body, join

FOOT, TOP, MOST_TRIANGLES = -105.0, 85.0, 1500
HAND = "hand_r"
_TO_FRONT = np.array(((0, 1.0, 0), (-1.0, 0, 0), (0, 0, 1.0)))


def _ways(looks, top=(0, 0, 1.0)):
    ahead = np.asarray(looks, float) / np.linalg.norm(looks)
    side = np.cross(top, ahead)
    side /= np.linalg.norm(side)
    return np.stack((ahead, side, np.cross(ahead, side)), 1)


def screaming(place, looks, size, rng, roll=0.0, open_=30.0, dirt=0.25) -> list[Body]:
    """A skull with its jaw let down: both parts look the same way."""
    upper = dead_skull(place, looks, size, HAND, (11, 6), roll, dirt=dirt)
    lower = moved(body_head({"head": np.zeros(3)}, rng, open_, 7.0)[1])
    from death_servant_shapes import SKULL, at

    a, ways = np.radians(roll), _ways(looks)
    side, above = np.cos(a) * ways[:, 1] + np.sin(a) * ways[:, 2], np.cos(a) * ways[:, 2] - np.sin(a) * ways[:, 1]
    lower = placed(lower, _TO_FRONT.T, -_TO_FRONT.T @ at(*SKULL))
    return [upper, hung(placed(lower, np.stack((ways[:, 0], side, above), 1) * size, place), HAND)]


def eyes(place, looks, size, roll=0.0):
    """Where the two small lights stand: deep in the sockets."""
    a, ways = np.radians(roll), _ways(looks)
    side, above = np.cos(a) * ways[:, 1] + np.sin(a) * ways[:, 2], np.cos(a) * ways[:, 2] - np.sin(a) * ways[:, 1]
    return [np.asarray(place, float) + size * (6.6 * ways[:, 0] + s * 3.2 * side - 1.2 * above) for s in (1, -1)]


def tube(line, thick, sides, box, u=(0.05, 0.9), dirt=0.3, **more) -> Body:
    line = np.asarray(line, float)
    one = hose(line, np.broadcast_to(np.asarray(thick, float), (len(line),)) if np.ndim(thick) < 2 else thick, sides, BOXES[box], np.linspace(*u, len(line)), **more)
    one.fold[:] = dirt
    return hung(one, HAND)


def winding(middle, away, turns, high, thick, rng, many=8, box="rope") -> Body:
    """A cord wound round the haft, rising by `high`."""
    c = np.linspace(0, TAU * turns, round(many * turns) + 1)
    r = away * (1 + 0.10 * np.sin(2.3 * c + rng.uniform(0, 6)))
    return tube(np.asarray(middle, float) + np.stack((r * np.cos(c), r * np.sin(c), np.linspace(-high / 2, high / 2, len(c)) + 0.5 * np.sin(c)), 1), thick, 3, box, (0.05, 0.8), 0.35)


def bone_from(start, end, thick, kind, sides=5) -> Body:
    one = moved(long_bone(kind, sides, (-4.0, 2.0, 10, 28, 74, 90, 97, 102.5)))
    return hung(graves.between(one, start, end, thick, (0.3, 1.0, 0.2)), HAND)


def linen(start, long, wide, piece, rng, side=(0.2, 1.0, 0), sway=(0, 0)) -> Body:
    t = np.linspace(0, 1, 6)
    line = np.asarray(start, float) + np.stack((sway[0] * t + 1.8 * np.sin(5 * t + piece), sway[1] * t + 1.4 * np.sin(4 * t + 2 * piece), -long * t), 1)
    return strip(line, side, wide * np.array((0.55, 0.95, 1.0, 0.92, 0.8, 0.55)), piece, rng, HAND, 0.0, HAND)


def spine():
    rng = np.random.default_rng(5101)
    knots = np.array(((0.5, 0, -66), (3.6, 1.5, -44), (2.4, 2.2, -22), (0, 0, 0), (-3.6, -2.0, 20), (-3.4, -1.4, 38), (1.0, 0.6, 54)))
    line = spline(knots, 200)
    parts, far = [], np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    ahead = np.gradient(line, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    at_ = 1.0
    while at_ < far[-1]:
        k = int(np.searchsorted(far, at_))
        size = np.interp(at_ / far[-1], (0, 0.45, 1), (1.12, 1.28, 1.75))
        if not -8.5 < line[k, 2] < 8.5:  # the hand needs room
            a = np.radians(rng.uniform(-14, 14) + 20 * np.sin(at_ / 17))
            back = np.array((-np.cos(a), np.sin(a), 0))
            back -= (back @ ahead[k]) * ahead[k]
            back /= np.linalg.norm(back)
            one = moved(back_bone(size, rng))
            one.fold[:] = np.clip(0.34 + 0.3 * noise(one.open + 9 * k, 4, 3) - 0.02 * one.open[:, 2], 0.05, 0.8)
            parts.append(hung(placed(one, np.stack((1.38 * ahead[k], np.cross(back, ahead[k]), back), 1), line[k]), HAND))
        at_ += 5.5 * size
    parts.append(tube(np.array([line[k] for k in (0, 45, 90, 130, 165, 199)]), (1.5, 1.6, 1.9, 1.8, 1.9, 2.2), 5, "hide", (0.05, 0.8), 0.6))
    # ITS FOOT: two bones of an arm, and a rusted iron point.
    parts += [bone_from((-0.9, -1.2, -96), (0.6, 1.0, -58), 0.80, 1, 4), bone_from((1.3, 1.0, -92), (0.2, -1.6, -52), 0.66, 2, 4)]
    parts.append(tube(((0.3, 0, -86), (0.2, 0, -94), (0, 0, -99), (0, 0, FOOT)), (3.3, 3.0, 1.8, 0.35), 5, "iron", (0.1, 0.5), 0.35))
    parts += [winding((0.6, 0.2, -63), 3.6, 1.6, 6, 0.8, rng, 6), winding((-0.3, 0, 52), 4.6, 1.2, 5, 0.9, rng, 7)]
    # THE GRIP: grey linen, wound thick and unevenly.
    parts.append(tube(spline(((1.1, 0.6, -11), (0, 0, 0), (-2.0, -0.9, 12)), 6), rng.uniform(2.2, 2.9, (6, 6)), 6, "linen", (0.05, 0.5), 0.35, tips=False, v=(0.45, 0.95)))
    # THE RIBS open like a claw. Those in front are missing, so that the skull can look out; two have broken off.
    for turn, wide, high, broken in ((52, 18, 80, 0), (84, 22, 85, 0), (118, 23, 74, 1), (156, 17, 84, 0), (-150, 20, 79, 0), (-104, 22.5, 83, 0), (-66, 21, 70, 1)):
        a = np.radians(turn)
        out = np.array((np.cos(a), np.sin(a), 0))
        shape = np.array(((1.0, 47), (9.0, 47.5), (wide * 0.86, 55), (wide, 65), (wide * 0.90, 75), (wide * 0.52, high)))
        if broken:
            shape = shape[:5] * (1, 1)
            shape[4, 1] = high
        path = shape[:, :1] * out + shape[:, 1:] * (0, 0, 1.0) + rng.uniform(-0.8, 0.8, (len(shape), 3)) + np.cross(out, (0, 0, 1.0)) * np.linspace(0, rng.uniform(-5, 5), len(shape))[:, None]
        path = spline(path, 8)
        thick = np.array((2.0, 1.7, 1.6, 1.75, 1.85, 1.75, 1.35, 0.45))
        one = tube(path, np.full(8, 1.7) if broken else thick, 3, "shaft", (0.22, 0.44), 0.25, flat=0.62)
        parts.append(snapped(one, path, 3, 1.3, rng) if broken else one)
    head, looks, size = np.array((3.0, 0.8, 68.0)), (1.0, 0.12, 0.10), 1.06
    parts += screaming(head, looks, size, rng, 11, 34)
    parts.append(tube((head + (-3, 0, 8), (-3, 1, 78), (-7.5, 7, 81)), 0.6, 3, "rope", (0.1, 0.3)))
    parts += [linen((-2, -4.5, 50), 34, 6.0, 0, rng, sway=(-3, -5)), linen((-3.2, 3.5, 47), 22, 5.0, 1, rng, (1, 0.3, 0), (-4, 3))]
    return parts, eyes(head, looks, size, 11)


def post():
    rng = np.random.default_rng(5102)
    z = np.array((FOOT, -97, -80, -52, -24, -9, 9, 26, 48, 66))
    thick = np.array((1.6, 3.0, 3.6, 3.5, 3.1, 2.35, 2.35, 3.4, 4.3, 4.4))[:, None] * np.array((1.12, 0.86, 1.08, 0.90, 1.14, 0.84))[None] * rng.uniform(0.90, 1.10, (10, 6))
    parts = [tube(np.stack((1.6 * np.sin(z / 37), 1.2 * np.sin(z / 29 + 1), z), 1) * (z[:, None] != 0), thick, 6, "wood", (0.02, 0.95), 0.35)]
    # THE TOP IS SPLIT along its grain into three.
    for x, y, high, wide in ((-2.0, 1.6, TOP - 2.5, 2.3), (1.4, -1.8, 76, 2.0), (1.6, 2.0, 71, 1.5)):
        path = np.array(((x * 0.8, y * 0.8, 60), (x * 1.25, y * 1.3, 69), (x * 1.6, y * 1.7, high)))
        parts.append(snapped(tube(path, (wide, wide * 0.95, wide * 0.55), 4, "wood", (0.5, 0.9), 0.35), path, 4, 1.5, rng))
    for high, wide, tilt in ((-88, 4.2, 0.10), (30, 4.4, 0.12), (57, 5.5, -0.10)):
        middle = np.array((1.6 * np.sin(high / 37), 1.2 * np.sin(high / 29 + 1), high))
        parts.append(tube(middle + np.array((-2.0, -1.9, 1.9, 2.0))[:, None] * (tilt, -tilt, 1.0), (wide * 0.8, wide, wide * 1.04, wide * 0.8), 7, "iron", (0.1, 0.32), 0.3))
        a = rng.uniform(0, TAU)
        way = np.array((np.cos(a), np.sin(a), 0.12))
        parts.append(tube(middle + np.array((2.0, wide + 3.4, wide + 4.0))[:, None] * way, (0.55, 0.7, 1.25), 4, "iron", (0.4, 0.5)))
    # A RUSTED ARM, nailed on and bent, carries the chain.
    arm = spline(((-4, 0, 63), (4, 0.4, 67), (15, 1.2, 74), (22, 1.8, 73.5), (24.5, 2.0, 68), (21, 1.8, 65.5)), 9)
    parts.append(tube(arm, (1.6, 1.6, 1.5, 1.4, 1.35, 1.3, 1.2, 1.1, 0.6), 4, "iron", (0.05, 0.9)))
    hang, down = np.array((23.0, 1.9, 66.5)), np.array((0.16, -0.05, -1.0))
    down /= np.linalg.norm(down)
    for k in range(3):
        one = moved(link(k, 3, 8))
        a = np.radians(90 * (k % 2) + rng.uniform(-14, 14))
        side = np.array((np.cos(a), np.sin(a), 0.0))
        side -= (side @ down) * down
        side /= np.linalg.norm(side)
        one = placed(one, np.stack((down, side, np.cross(down, side)), 1) * 0.36, hang + down * (3.0 + 5.4 * k))
        one.fold[:] = 0.35
        parts.append(hung(one, HAND))
    # THE CAGE: bars that bulge, bent apart in front where something was reached for, and three rings.
    top = hang + down * 17.5
    one, two = np.array((1.0, 0, 0.16)), np.array((0, 1.0, -0.05))
    shape = np.array(((0.6, 0), (6.5, 3.0), (11.0, 11.0), (9.6, 21.0), (4.0, 26.5)))
    for turn in (32, 88, 148, -156, -92, -34):
        a = np.radians(turn + rng.uniform(-5, 5))
        out = np.cos(a) * one + np.sin(a) * two
        parts.append(tube(top + shape[:, :1] * out * rng.uniform(0.93, 1.07, (5, 1)) + shape[:, 1:] * down, 0.75, 3, "iron", (0.05, 0.5)))
    for r, low in ((6.4, 2.8), (11.2, 12.0), (5.6, 25.2)):
        c = np.linspace(0, TAU, 10)
        parts.append(tube(top + r * (np.cos(c)[:, None] * one + np.sin(c)[:, None] * two) + (low + 0.5 * np.sin(2 * c + low))[:, None] * down, 0.85, 3, "iron", (0.05, 0.9), tips=False))
    head, looks, size = top + down * 14.0, (1.0, -0.22, 0.18), 0.92
    parts += screaming(head, looks, size, rng, -16, 20, 0.35)
    parts.append(tube(np.stack((1.1 * np.sin(np.arange(6)), 0.5 * np.cos(np.arange(6)), np.linspace(-11, 11, 6)), 1) * (0.4, 0.4, 1), rng.uniform(2.6, 3.0, (6, 6)), 6, "linen", (0.05, 0.5), 0.4, tips=False, v=(0.45, 0.95)))
    parts += [linen((-1.5, -4, 57), 40, 7.0, 0, rng, sway=(-4, -4)), winding((0.4, 0.8, 20), 3.6, 1.4, 5, 0.8, rng, 6)]
    parts += [root_of(np.array((x, y, -70)) + np.outer(np.linspace(0, 1, 5), (3 * x, 3 * y, -16)) + rng.uniform(-1, 1, (5, 3)), 0.6, HAND) for x, y in ((2.6, 1.2), (-2.0, -2.4))]
    return parts, eyes(head, looks, size, -16)


def horns():
    rng = np.random.default_rng(5103)
    parts = []
    for start, end, thick, kind in (((0.4, 0.8, -99), (1.6, -0.6, -57), 1.20, 0), ((-1.6, 1.8, -64), (0.9, 0.8, -19), 1.10, 1), ((0.0, -1.4, -26), (0.0, 1.2, 25), 1.12, 2), ((-1.8, 0.4, 16), (0.4, -0.6, 59), 1.30, 0)):
        one = bone_from(start, end, thick, kind)
        one.fold[:] = np.clip(0.28 + 0.12 * kind + 0.4 * noise(one.open, 9, 11), 0.05, 0.7)
        parts.append(one)
    parts.append(tube(((0.3, 0.6, -92), (0.1, 0.4, -99), (0, 0, FOOT)), (3.4, 2.2, 0.5), 5, "iron", (0.1, 0.4), 0.4))
    for low, high, wide in ((-68, -52, 4.2), (-29, -15, 3.9), (13, 27, 4.0)):
        z = np.linspace(low, high, 5)
        parts.append(tube(np.stack((0 * z - 0.1, 0 * z + 0.4, z), 1), wide * np.array((0.62, 1.0, 0.86, 1.04, 0.62))[:, None] * rng.uniform(0.86, 1.12, (5, 6)), 6, "hide", (0.05, 0.4), 0.45))
        parts.append(winding((0, 0.4, (low + high) / 2), wide * 1.02, 1.2, 4, 0.75, rng, 6))
    # THE OX'S SKULL: broad behind the eyes, narrow before them, its nose open and one side of it broken.
    x = np.array((-9.0, -5.0, 1.0, 5.5, 9.0, 15.0, 22.0, 28.0, 30.5))
    wide = np.array((5.5, 8.2, 8.6, 9.4, 7.0, 5.2, 4.6, 5.2, 3.4))
    high = np.array((4.5, 6.6, 7.0, 6.8, 6.2, 5.2, 4.0, 3.2, 1.8))
    turn = TAU * np.arange(10) / 10
    corners = np.stack(np.broadcast_arrays(x[:, None], wide[:, None] * np.cos(turn), high[:, None] * np.where(np.sin(turn) > 0, 0.80, 1.0) * np.sin(turn) - 0.012 * (x[:, None] + 9) ** 2 * 0.35), -1)
    corners[3, [1, 4]] *= (1, 0.62, 0.55)  # the sockets
    corners[3, [0, 5]] *= (1, 0.74, 1)
    corners[2, [1, 4], 2] += 1.6  # the brow over them
    corners[4, [1, 4], 2] += 0.8
    corners[7:, 2:4, 2] -= 1.9  # the open nose
    corners[8, 5:8, 0] -= 5.0
    from death_shapes import sheet

    one = sheet(corners, np.linspace(0.08, 0.72, 9)[:, None], np.linspace(0.05, 0.95, 11)[None], BOXES["bone"], True, (corners[0].mean(0), corners[-1].mean(0) - (3.0, 0, 0)))
    dirt = np.clip(0.18 + 0.45 * noise(corners.reshape(-1, 3), 6, 5) + 0.05 * np.maximum(-corners[..., 2].ravel(), 0), 0.03, 0.8).reshape(9, 10)
    dirt[3, [0, 1, 4, 5]], dirt[7:, 2:4] = 1.0, 0.95
    one.fold[:] = [*dirt.ravel(), 0.8, 1.0]
    looks, size, head = (1.0, 0.10, -0.38), 1.0, np.array((0.5, 0, 64.0))
    ways = _ways(looks)
    a = np.radians(7.0)
    ways = np.stack((ways[:, 0], np.cos(a) * ways[:, 1] + np.sin(a) * ways[:, 2], np.cos(a) * ways[:, 2] - np.sin(a) * ways[:, 1]), 1)
    parts.append(hung(placed(one, ways * size, head), HAND))
    to = lambda p: head + size * (np.asarray(p, float) @ ways.T)  # noqa: E731
    # ONE HORN is whole and turns up and in, the other hangs lower and has broken off.
    whole = spline(to(((-4.5, 5, 3.5), (-6, 14, 5.5), (-9, 21.5, 9), (-7, 25, 16), (0, 22, 21))), 10)
    broken = spline(to(((-4.5, -5, 3.5), (-6, -13, 4.0), (-7, -19, 1.5), (-4, -23, -3.5))), 7)
    parts.append(tube(whole, np.linspace(3.5, 0.25, 10) * (1 + 0.05 * np.sin(np.arange(10) * 2.4)), 6, "horn", (0.02, 0.98), 0.15))
    parts.append(snapped(tube(broken, np.linspace(3.6, 2.3, 7), 6, "horn", (0.02, 0.6), 0.2), broken, 6, 1.7, rng))
    parts.append(winding((0.2, 0, 57), 4.6, 2, 7, 0.8, rng, 7))
    for start, long, piece, side in ((to((-3, 13, 3)), 36, 0, (1, 0.2, 0)), (to((-4, -12, 2)), 27, 1, (1, -0.3, 0)), ((-2.5, 2.5, 54), 30, 2, (0.2, 1, 0))):
        parts.append(linen(start, long, 6.0, piece, rng, side, (-2, 0)))
    for k, (start, long) in enumerate(((to((-6, 19.5, 7)), 14), (to((-6, 17, 6)), 22), (to((-6, -16, 1)), 17))):
        start = np.asarray(start, float)
        end = start + (0.8 * k, 0.6, -long)
        parts.append(tube((start, (start + end) / 2 + (0.5, 0.3, 0), end), 0.4, 3, "rope", (0.1, 0.3)))
        for low in (0.0, 5.0):
            path = end - (0.3, 0, low) + np.array((0.4, -0.8, -2.4, -4.4))[:, None] * (0.12 * (-1) ** k, 0.1, 1)
            parts.append(tube(path, np.array((0.6, 1.2, 0.75, 1.0)) * (1.1 - 0.05 * low), 3, "shaft", (0.02, 0.12), 0.25))
    parts.append(tube(np.stack((0 * np.arange(6), -0.1 + 0.2 * np.arange(6) / 5, np.linspace(-10, 10, 6)), 1), rng.uniform(2.5, 2.9, (6, 6)), 6, "linen", (0.05, 0.5), 0.35, tips=False, v=(0.45, 0.95)))
    return parts, [to((5.9, s * 5.7, 2.2)) for s in (1, -1)]


IDEAS = {"spine": spine, "post": post, "horns": horns}


def made(name) -> tuple[Body, list]:
    """The staff as one body, every piece with a number of its own, and where its two lights stand."""
    parts, lights = IDEAS[name]()
    rng = np.random.default_rng(5100)
    one = join([numbered(k, n, rng) for n, k in enumerate(parts)])
    hard = [BOXES[k] for k in ("shaft", "skull", "teeth", "horn", "iron", "bone", "wood", "hide")]
    for face, places in zip(one.faces, one.places, strict=True):
        u, v = np.mean(places, axis=0)
        if any(x <= u <= x + w and y <= v <= y + h for x, y, w, h in hard):
            one.along[list(face)] = 0
    return one, lights
