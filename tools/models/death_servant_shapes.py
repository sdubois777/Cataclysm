"""The four servants of Death that share one skeleton, dressed: numbers only, no Blender in here.

    BarrowGuard      a broad skeleton in rusted iron with half a grave lid as its shield and a rusted sword
    Husk             a dried corpse: skin over its bones, black earth on it, a rusted bell round its neck
    BoneReaper       a thin giant of bones from many bodies, with a long rusted scythe
    SkeletalMage     a narrow skeleton in torn grey linen, its jaw wide open

ALL FOUR STAND ON THE SAME JOINTS and are made in the size of the player's body; the game gives each its height (`HEIGHTS`). What a corner
knows stands in `death_body_shapes.py`. They wear a set of pictures of their own, `BOXES`, because skin, stone and sheet iron have no room
in that of `death_shapes.py`: what was made for that one is moved over by `moved`.
"""

from __future__ import annotations

import death_grave_shapes as graves
import death_shapes as shapes
import numpy as np
from death_body_shapes import BONES, SKULL, at, human, hung, spine_line
from death_shapes import TAU, _open_grid, hose, long_bone, numbered, placed, sheet, skull_place
from field import noise, ridges
from skill_shapes import Body, join, step

BOXES = {
    "shaft": (0.0, 0.875, 1.0, 0.125),
    "iron": (0.0, 0.75, 0.5, 0.125),
    "horn": (0.5, 0.8125, 0.5, 0.0625),
    "rope": (0.5, 0.75, 0.5, 0.0625),
    "skull": (0.0, 0.5, 0.25, 0.25),
    "teeth": (0.25, 0.5, 0.25, 0.125),
    "marrow": (0.25, 0.625, 0.125, 0.125),
    "blade": (0.375, 0.625, 0.125, 0.125),
    "wood": (0.5, 0.625, 0.25, 0.125),
    "earth": (0.5, 0.5, 0.25, 0.125),
    "linen": (0.75, 0.25, 0.25, 0.5),
    "hide": (0.0, 0.0, 0.5, 0.5),
    "plate": (0.5, 0.25, 0.25, 0.25),
    "stone": (0.5, 0.0, 0.25, 0.25),
    "face": (0.75, 0.0, 0.25, 0.25),
}
#: How tall each stands in the game, in centimetres. The player's body is 180.
HEIGHTS = {"BarrowGuard": 205, "Husk": 165, "BoneReaper": 290, "SkeletalMage": 185}
#: By how many degrees the scythe's blade is tilted about its own length. The game's camera looks down on it: with 0 it sees only the edge.
BLADE_TILT = 40


def moved(one: Body) -> Body:
    """The same thing with its picture places in this set."""
    out = []
    for places in one.places:
        u, v = np.array(places).T
        for name, (x, y, w, h) in shapes.BOXES.items():
            if name in BOXES and x - 1e-9 <= u.min() and u.max() <= x + w + 1e-9 and y - 1e-9 <= v.min() and v.max() <= y + h + 1e-9:
                a, b, c, d = BOXES[name]
                out.append(tuple(zip((a + (u - x) / w * c).tolist(), (b + (v - y) / h * d).tolist(), strict=True)))
                break
        else:
            raise ValueError("a face lies in no picture that the servants have too")
    one.places = out
    return one


def only(one: Body, keep) -> Body:
    """The part of a thing whose corners are all wanted."""
    from skill_shapes import ALONE

    keep = np.asarray(keep, bool)
    new = np.cumsum(keep) - 1
    pairs = [(tuple(int(new[k]) for k in f), p) for f, p in zip(one.faces, one.places, strict=True) if keep[list(f)].all()]
    row = {name: getattr(one, name)[keep] for name in (*ALONE, "root")}
    return Body(one.open[keep], one.shut[keep], [f for f, _ in pairs], [p for _, p in pairs], **row)


def shared(one: Body, first, second, share) -> Body:
    """Hang every corner on two bones: `share` of it on the second."""
    count = len(one.open)
    one.part[:] = [BONES.index(b) for b in np.broadcast_to(first, count)]
    one.late[:] = [BONES.index(b) for b in np.broadcast_to(second, count)]
    one.sway[:] = share
    return one


def shell(grid, middle, thick, box, u=(0.02, 0.98), v=(0.02, 0.98)) -> Body:
    """A bent plate: rows and columns of points, its front away from `middle`, with sharp edges. `v` is two numbers, or one for each point."""
    grid = np.asarray(grid, float)
    r, c = np.gradient(grid, axis=0), np.gradient(grid, axis=1)
    away = np.cross(r, c)
    away /= np.linalg.norm(away, axis=-1, keepdims=True) + 1e-9
    if ((grid - middle) * away).sum() < 0:
        away = -away
    back = grid - away * thick
    us = np.linspace(*u, grid.shape[1])
    vs = np.repeat(np.linspace(*v, grid.shape[0])[:, None], grid.shape[1], 1) if np.ndim(v) == 1 else np.asarray(v)
    way = away.mean((0, 1))
    middle_of = grid.mean((0, 1))
    parts = [graves.facing(grid, us[None], vs, BOXES[box], way) if np.linalg.norm(way) > 0.2 else sheet(grid, us[None], vs, BOXES[box])]
    # THE FRONT decides: when it was laid the wrong way round, so is everything.
    if np.einsum("ijk,ijk", _faces(parts[0]), _near(parts[0], grid, away)) < 0:
        parts[0] = sheet(grid, us[None], vs, BOXES[box], flip=True)
    front = parts[0].faces[0]
    flip = _turn(parts[0].open, front) @ away[0, 0] > 0
    other = sheet(back, us[None], vs, BOXES[box])
    if _turn(other.open, other.faces[0]) @ away[0, 0] > 0:
        other = sheet(back, us[None], vs, BOXES[box], flip=True)
    parts.append(other)
    assert flip
    for row in (0, -1):
        parts.append(graves.facing(np.stack((grid[row], back[row])), us[None], np.stack((vs[row], np.clip(vs[row] + (0.06 if vs[row].mean() < 0.5 else -0.06), 0, 1))), BOXES[box], grid[row].mean(0) - middle_of))
        parts.append(graves.facing(np.stack((grid[:, row], back[:, row]), 1), np.array((us[row], us[row] + (0.06 if row == 0 else -0.06)))[None], vs[:, [row]], BOXES[box], grid[:, row].mean(0) - middle_of))
    return join(parts)


def _turn(points, face):
    a, b, c = (points[k] for k in face[:3])
    return np.cross(b - a, c - a)


def _faces(one):
    return np.array([[_turn(one.open, f)] for f in one.faces])


def _near(one, grid, away):
    """For each face of a sheet the way out at its first corner."""
    flat = away.reshape(-1, 3)
    return np.array([[flat[f[0]]] for f in one.faces])


def strip(line, side, wide, piece, rng, bones, share, second, rows=(0.0, 1.0)) -> Body:
    """Torn linen that hangs down a line: `piece` is one of the picture's three, `rows` which part of its length. It is seen from both sides."""
    line = np.asarray(line, float)
    t = np.linspace(0, 1, len(line))
    across = np.array((-0.5, 0.0, 0.5))
    side = np.broadcast_to(np.asarray(side, float), line.shape)
    belly = np.cross(np.gradient(line, axis=0), side)
    belly /= np.linalg.norm(belly, axis=1, keepdims=True) + 1e-9
    wide = np.broadcast_to(np.asarray(wide, float), t.shape)
    corners = line[:, None] + (across[None] * wide[:, None])[..., None] * side[:, None] + (0.10 * wide * np.sin(t * 7 + rng.uniform(0, 6)))[:, None, None] * np.array((1.0, -0.6, 1.0))[None, :, None] * belly[:, None]
    down = 1 - (rows[0] + (rows[1] - rows[0]) * t)
    one = sheet(corners, (piece % 3 + 0.03 + 0.94 * (across[None] + 0.5)) / 3, down[:, None], BOXES["linen"], along=t)
    return shared(one, bones, second, np.repeat(np.broadcast_to(share, t.shape), 3))


def lump(place, size, rng, bone, box="earth") -> Body:
    """A clod: uneven, with few corners."""
    x = np.array((-0.85, -0.3, 0.35, 0.85)) * size
    middle = np.stack((x, rng.uniform(-0.12, 0.12, 4) * size, rng.uniform(-0.12, 0.12, 4) * size), 1)
    one = hose(middle, np.array((0.5, 0.95, 0.9, 0.45))[:, None] * size * rng.uniform(0.72, 1.15, (4, 6)), 6, BOXES[box], np.linspace(0.1, 0.5, 4) + rng.uniform(0, 0.4), 0.8)
    a, b = rng.uniform(0, TAU, 2)
    turn = np.array(((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1))) @ np.array(((1, 0, 0), (0, np.cos(b), -np.sin(b)), (0, np.sin(b), np.cos(b))))
    return hung(placed(one, turn, place), bone)


def grip(joints):
    """Where the right hand holds a shaft, the way the shaft runs (toward the thumb), and the way the knuckles look."""
    j = joints
    where = (j["middle_02_r"] + j["thumb_03_r"]) / 2
    way = j["index_01_r"] - j["pinky_01_r"]
    way /= np.linalg.norm(way)
    out = j["middle_01_r"] - j["hand_r"]
    out -= (out @ way) * way
    return where, way, out / np.linalg.norm(out)


def around(joints, z, turn, more=1.2):
    """A point just outside the ribs, by height and by degrees from the front toward the left."""
    z, turn = np.broadcast_arrays(np.asarray(z, float), np.radians(np.asarray(turn, float)))
    top = joints["spine_05"][2] + 7.5
    t = np.clip((top - z) / 30.5, -0.2, 1.15)
    wide = 7.8 + 8.0 * np.sin(np.pi * np.clip(0.13 + 0.62 * t, 0.04, 1))
    middle = -spine_line(joints, z)[..., 1] + 9.2
    return at((wide + more) * np.sin(turn), middle + (10.0 + more) * np.cos(turn), z)


def sockets(joints) -> dict[str, dict]:
    """Where the eyes, the mouth and the neck are in the standing pose, as Unreal counts: +Y in front, the left at +X, centimetres."""
    middle = joints["head"] + at(*SKULL)
    spots = {"eye_l": ("head", middle + at(3.2, 6.6, -1.2)), "eye_r": ("head", middle + at(-3.2, 6.6, -1.2)), "mouth": ("head", middle + at(0, 6.5, -9.5)), "neck": ("neck_01", joints["neck_01"] + at(0, 2.0, 1.0))}
    return {name: {"bone": bone, "at": [round(float(k), 3) for k in where * (1, -1, 1)]} for name, (bone, where) in spots.items()}


# the four -------------------------------------------------------------------------------------------------------------------------------


def barrow_guard(joints) -> Body:
    rng = np.random.default_rng(4101)
    j, parts = joints, [moved(human(joints, 1, 1.42, 7.0, ((4, -1), (7, 1))))]
    # THE HELMET: a dome of iron, dented, its rim, and the bar over the nose. A piece is broken out over the right brow.
    middle = j["head"] + at(*SKULL)
    turn, up = np.linspace(-180, 180, 15), np.array((14.0, 30.0, 50.0, 70.0, 86.0))
    face, _ = skull_place(turn[None], np.maximum(up, 14)[:, None])
    way = face / np.linalg.norm(face, axis=-1, keepdims=True)
    r = 1 / np.linalg.norm(way / np.array((10.6, 8.3, 9.4)), axis=-1)
    dome = way * (r * (1 + 0.03 * np.sin(np.radians(turn) * 3 + 1)))[..., None]
    dome[0, :, 2] += 3.2 * np.exp(-(((turn + 42) / 26) ** 2)) - 1.6 * step(np.abs(turn), 80, 150)
    to_front = np.array(((0, 1.0, 0), (-1.0, 0, 0), (0, 0, 1.0)))
    dome = dome @ to_front.T + middle
    parts.append(hung(shell(dome, middle, 0.5, "plate"), "head"))
    parts.append(hung(placed(hose(dome[0], np.full(15, 0.75), 5, BOXES["iron"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 15))), tips=False)), "head"))
    parts.append(hung(hose([middle + at(0.2, 10.2, 5.6), middle + at(0.2, 10.9, 1.5), middle + at(0.1, 11.2, -3.6)], np.array((0.9, 0.75, 1.1)), 5, BOXES["iron"], np.array((0.1, 0.2, 0.3))), "head"))
    ridge = [middle + at(0, 10.4 * np.cos(a), 9.6 * np.sin(a)) for a in np.radians((20, 45, 75, 105, 135, 160))]
    parts.append(hung(hose(ridge, np.array((0.7, 1.0, 1.1, 1.1, 1.0, 0.7)), 4, BOXES["iron"], np.linspace(0.1, 0.6, 6)), "head"))
    # THE BREASTPLATE, rusted through: most of it still hangs on the left side.
    zs, turns = np.linspace(0, 1, 6), np.linspace(-34, 88, 8)
    low = np.array((131.0, 127.5, 122.0, 118.5, 120.5, 118.0, 121.0, 126.0))
    top = np.array((139.0, 144.5, 146.0, 145.0, 146.5, 147.0, 143.0, 137.0))
    parts.append(hung(shell(around(j, top[None] + (low - top)[None] * zs[:, None], turns[None], 2.2 + 0.7 * np.sin(zs * np.pi)[:, None]), at(0, 0, 132), 0.6, "plate"), "spine_05"))
    parts.append(hung(shell(around(j, np.array((141.0, 134.0, 125.0))[:, None] + np.array((1.0, -1.5, 2.0, -3.0))[None], np.array((-178.0, -150.0, -122.0, -98.0))[None], 2.4), at(0, 0, 132), 0.6, "plate"), "spine_05"))
    # SHOULDERS: three plates over each other on the left, one bent one on the right.
    for s, side, many in (("l", 1, 3), ("r", -1, 2)):
        ball, elbow = j[f"upperarm_{s}"], j[f"lowerarm_{s}"]
        down = (elbow - ball) / np.linalg.norm(elbow - ball)
        front = at(0, 1, 0) - (at(0, 1, 0) @ down) * down
        front /= np.linalg.norm(front)
        out = np.cross(down, front)
        out *= np.sign(out[0] * side)
        for k in range(many):
            a = np.radians(np.linspace(-82, 84, 6) + rng.uniform(-6, 6))
            t = np.array((-4.4, 0.6, 5.6)) + 5.2 * k
            big = (9.4 - 0.9 * k) * np.array((0.55 if k == 0 else 0.86, 0.98, 1.10))
            grid = ball + down * t[:, None, None] + big[:, None, None] * (np.sin(a)[None, :, None] * front + np.cos(a)[None, :, None] * out)
            grid[-1] += down * rng.uniform(-1.3, 1.3, 6)[:, None]
            parts.append(hung(shell(grid, ball + down * 4, 0.55, "plate", (0.05, 0.75), (0.1 + 0.25 * k, 0.4 + 0.25 * k)), f"upperarm_{s}" if k else f"clavicle_{s}"))
    # A SPLINT on the right forearm and one on the left shin.
    for first, last, bone, wide, look in (("lowerarm_r", "hand_r", "lowerarm_r", 4.6, at(-1, 0.4, 0.3)), ("calf_l", "foot_l", "calf_l", 6.0, at(0.1, 1, 0)), ("calf_r", "foot_r", "calf_r", 6.0, at(0.1, 1, 0))):
        a, b = j[first], j[last]
        way = (b - a) / np.linalg.norm(b - a)
        look = look - (look @ way) * way
        look = look / np.linalg.norm(look)
        beside = np.cross(way, look)
        turn = np.radians(np.linspace(-95, 95, 6))
        t = np.array((0.16, 0.5, 0.88)) if bone != "calf_r" else np.array((0.42, 0.62, 0.9))
        grid = a + (b - a) * t[:, None, None] + (wide * np.array((1.08, 0.92, 0.80)))[:, None, None] * (np.cos(turn)[None, :, None] * look + np.sin(turn)[None, :, None] * beside)
        grid[0] += way * rng.uniform(-2.0, 2.0, 6)[:, None]
        parts.append(hung(shell(grid, (a + b) / 2, 0.5, "plate", (0.1, 0.7), (0.1, 0.8)), bone))
        for near in (t[0] + 0.12, t[2] - 0.1):
            c = np.linspace(0, TAU, 9)
            ring = a + (b - a) * near + wide * (1.12 - 0.22 * near) * (np.cos(c)[:, None] * look + np.sin(c)[:, None] * beside)
            parts.append(hung(hose(ring, np.full(9, 0.42), 4, BOXES["rope"], np.linspace(0.1, 0.4, 9), tips=False), bone))
    # A BELT with plates hanging from it, some lost.
    hips = j["pelvis"]
    c = np.linspace(0, TAU, 15)
    belt = at(13.6 * np.sin(c), -spine_line(j, hips[2])[1] + 6.2 + 10.6 * np.cos(c), hips[2] + 9.0 + 1.2 * np.cos(c * 2 + 1))
    parts.append(hung(hose(belt, np.full(15, 1.15), 5, BOXES["iron"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 15))), 0.6, tips=False), "pelvis"))
    for k, turn in enumerate((-64, -33, -3, 29, 62, 98, 150, 205)):
        a = np.radians(turn + np.array((-13.0, 0.0, 13.0)))
        far = np.array((1.03, 1.10, 1.19))[:, None]
        long = rng.uniform(13, 21)
        grid = at(13.8 * np.sin(a)[None] * far, -spine_line(j, hips[2])[1] + 6.2 + 10.8 * np.cos(a)[None] * far, hips[2] + 8.4 - long * np.array((0.0, 0.5, 1.0))[:, None] + np.array((-1.0, 0.6, -1.0))[None] * np.array((0, 0, 1.2))[:, None])
        side = "l" if turn % 360 < 180 else "r"
        one = shell(grid, hips, 0.5, "plate", (0.1 + 0.08 * k, 0.32 + 0.08 * k), (0.2, 0.6))
        parts.append(shared(one, "pelvis", f"thigh_{side}", np.clip((hips[2] + 8 - one.open[:, 2]) / 40, 0, 0.45)))
    # THE SHIELD: half a grave lid, broken across, held along the left forearm.
    a, b = j["lowerarm_l"], j["hand_l"]
    way = (b - a) / np.linalg.norm(b - a)
    look = at(1.0, 0.55, 0.35)
    look = look - (look @ way) * way
    look = look / np.linalg.norm(look)
    up = np.cross(look, way)
    up *= np.sign(up[2])
    columns = np.linspace(-1, 1, 7)
    broken = np.array((-37.0, -30.0, -34.5, -24.0, -27.0, -15.0, -19.5))
    crown = 44 - 9.0 * np.abs(columns) ** 3
    grid = (a + b) / 2 + look * 7.8 + np.linspace(0, 1, 6)[:, None, None] * 0 + (columns * 29)[None, :, None] * way + (crown[None] + (broken - crown)[None] * np.linspace(0, 1, 6)[:, None])[..., None] * up
    parts.append(hung(shell(grid, (a + b) / 2 - look * 30, 6.0, "stone", v=0.02 + 0.96 * (crown[None] + (broken - crown)[None] * np.linspace(0, 1, 6)[:, None] + 37) / 81), "lowerarm_l"))
    for near in (0.2, 0.75):
        c = np.linspace(0, TAU, 9)
        ring = a + (b - a) * near + look * 1.6 + 4.6 * (np.cos(c)[:, None] * look + np.sin(c)[:, None] * up)
        parts.append(hung(hose(ring, np.full(9, 0.8), 4, BOXES["rope"], np.linspace(0.1, 0.45, 9), tips=False), "lowerarm_l"))
    # THE SWORD: broad, short and eaten by rust.
    where, way, out = grip(j)
    parts.append(hung(hose(where + np.array((-9.0, -3.0, 4.0, 9.0))[:, None] * way, np.array((1.4, 1.15, 1.15, 1.3)), 6, BOXES["horn"], np.linspace(0.1, 0.4, 4)), "hand_r"))
    parts.append(hung(hose(where + 9.6 * way + np.array((-9.0, 0.0, 8.0))[:, None] * out, np.array((1.1, 1.5, 1.0)), 5, BOXES["iron"], np.array((0.1, 0.3, 0.5)), 0.7), "hand_r"))
    x = np.array((10.0, 20, 32, 44, 55, 64, 71, 75))
    half = np.array((3.5, 3.4, 3.0, 3.4, 3.1, 2.9, 1.9, 0.15))
    flat = np.cross(way, out)
    blade = where + x[:, None] * way
    chips = np.array((0, 0.2, -0.5, 0.1, -0.7, 0.2, 0, 0))
    edge_a, edge_b = blade + (half + chips)[:, None] * out, blade - half[:, None] * out
    faces = [graves.facing(np.stack((edge_a, blade + sign * 0.55 * flat * np.linspace(1, 0.3, 8)[:, None], edge_b), 1), np.array((0.02, 0.5, 0.98))[None], (0.05 + 0.9 * (x - 10) / 65)[:, None], BOXES["plate"], sign * flat) for sign in (1, -1)]
    parts.append(hung(join(faces), "hand_r"))
    return _finished(parts, rng)


def husk(joints) -> Body:
    rng = np.random.default_rng(4102)
    j, parts = joints, [moved(human(joints, 2, 1.0, 12.0, ((6, 1),)))]
    # SKIN DRIED ONTO THE BONES: at every height and to every side as far out as the bones there, and sunk in where there are none.
    z = np.array((153.0, 150.0, 146.0, 140.0, 134.0, 128.0, 122.0, 116.0, 110.0, 104.0, 98.0, 91.0))
    turn = np.linspace(0, 360, 19)
    trunk = np.isin(parts[0].part, [BONES.index(b) for b in ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "clavicle_l", "clavicle_r")])
    bone = parts[0].open[trunk]
    bone = bone[np.abs(bone[:, 0]) < 18]
    rows = []
    for k, height in enumerate(z):
        middle = spine_line(j, height) + at(0, 7.5, 0)
        out = np.stack((np.sin(np.radians(turn[:-1])), -np.cos(np.radians(turn[:-1])), 0 * turn[:-1]), 1)
        near = bone[np.abs(bone[:, 2] - height) < 5] - middle
        reach = near @ out.T
        beside = np.abs(near @ np.stack((-out[:, 1], out[:, 0], out[:, 2]), 1).T)
        far = np.where(beside < 4.5, reach, 0).max(0)
        hollow = np.interp(height, (91, 100, 108, 116, 124), (9.0, 7.0, 5.0, 6.0, 9.0)) * np.array(0.85 + 0.25 * np.abs(out[:, 0]))
        far = np.maximum(far + 0.7, hollow)
        far = 0.5 * far + 0.25 * (np.roll(far, 1) + np.roll(far, -1)) + 0.5
        far *= 1 - 0.36 * np.exp(-(((height - 109) / 6.5) ** 2)) * np.clip(np.cos(np.radians(turn[:-1])) + 0.35, 0, 1)
        far = np.maximum(far, 0) * (0.62 if k == 0 else 1.0) * (1 + 0.035 * np.sin(np.radians(turn[:-1]) * 5 + k * 1.7))
        ring = middle + far[:, None] * out
        rows.append(np.concatenate((ring, ring[:1])))
    grid = np.array(rows)
    skin = graves.facing(grid[:, ::1], (turn / 360)[None], 1 - np.linspace(0.02, 0.98, len(z))[:, None], BOXES["hide"], (0, 0, 0))
    inner = _out(skin, spine_line(j, 125.0) + at(0, 7, 0))
    first, second, share = zip(*(_spine_share(j, p[2]) for p in inner.open), strict=True)
    parts.append(shared(inner, np.array(first), np.array(second), np.array(share)))
    # AND ROUND THE LIMBS, thin, a little open at the joints.
    for s in "lr":
        for a, b, bone, thick in (("thigh", "calf", "thigh", (2.6, 5.0, 4.1, 3.1, 3.0, 4.9, 2.6)), ("calf", "foot", "calf", (2.4, 4.7, 3.9, 3.0, 2.5, 3.4, 1.9)), ("upperarm", "lowerarm", "upperarm", (1.8, 3.4, 2.7, 2.2, 2.2, 3.0, 1.7)), ("lowerarm", "hand", "lowerarm", (1.7, 3.0, 2.7, 2.2, 1.9, 2.3, 1.3))):
            start, end = j[f"{a}_{s}"], j[f"{b}_{s}"]
            t = np.array((-0.05, 0.02, 0.22, 0.52, 0.80, 0.95, 1.01))
            line = start + (end - start) * t[:, None] + at(0, (0.0, 0.2, 0.5, 0.4, 0.1, 0.0, 0.0), 0)
            width = np.array(thick)[:, None] * rng.uniform(0.88, 1.12, (7, 8))
            first = rng.uniform(0, 0.5)
            low = rng.uniform(0.05, 0.45)
            parts.append(hung(hose(line, width, 8, BOXES["hide"], low + 0.45 * np.clip(t, 0, 1), tips=False, v=(first, first + 0.45)), f"{bone}_{s}"))
    # THE FACE is that of the starved souls, drawn onto this skull; its jaw is let down as the bone's is.
    mask = shapes.face(1)
    mask = only(mask, np.floor(mask.phase) == 0)
    mask = placed(mask, np.diag((0.56, 0.62, 0.50)))
    mask.glow[:] = np.clip(mask.glow, 0, 1)
    to_front = np.array(((0, 1.0, 0), (-1.0, 0, 0), (0, 0, 1.0)))
    parts.append(hung(moved(placed(mask, to_front, j["head"] + at(*SKULL) + at(0, 2.6, -2.6))), "head"))
    # A FEW STRANDS OF HAIR and earth: nothing on it is clean.
    for k in range(7):
        a = rng.uniform(80, 280)
        way = at(np.sin(np.radians(a)), np.cos(np.radians(a)), 0)
        root = j["head"] + at(*SKULL) + way * 6.5 + at(0, 0, 5.5)
        line = [root, root + way * 2.6 + at(0, 0, -5), root + way * 2.9 + at(0, 0, -13), root + way * rng.uniform(1.5, 4) + at(0, 0, -rng.uniform(18, 27))]
        parts.append(strip(line, np.cross(way, (0, 0, 1.0)), (2.4, 2.2, 1.8, 1.0), k, rng, "head", 0.0, "head", (0.55, 1.0)))
    for bone, place, size in (("clavicle_l", at(14, -4, 149), 4.6), ("clavicle_r", at(-12, -5, 148.5), 5.6), ("clavicle_r", at(-17, -2, 147), 3.2), ("spine_05", at(3, -14.5, 140), 6.2), ("spine_05", at(-6, -14.0, 133), 5.0), ("spine_04", at(5, -12.5, 124), 4.4),
                              ("head", j["head"] + at(*SKULL) + at(-3.2, -5.6, 4.6), 3.4), ("pelvis", at(8, -9, 101), 4.8), ("pelvis", at(-9, -8, 98), 4.2), ("calf_l", at(12.5, 5.5, 50), 3.6), ("foot_r", at(-15.5, 2.5, 7.5), 4.0), ("foot_l", at(14.5, 4, 7), 3.4), ("lowerarm_r", at(-37, 1.5, 119.5), 3.0)):
        parts.append(lump(place, size, rng, bone))
    # THE BELL on a rope round its neck.
    neck = j["neck_01"]
    c = np.linspace(0, TAU, 17)
    fore = 0.5 + 0.5 * np.cos(c)
    chest = -parts[1].open[np.abs(parts[1].open[:, 2] - 140) < 1, 1].min() + 2.6
    rope = at(9.0 * np.sin(c), -neck[1] - 7.5 + (chest + neck[1] + 7.5) * fore**0.9, neck[2] + 3.0 - (neck[2] + 3.0 - 141.0) * fore**1.6)
    parts.append(hung(hose(rope, np.full(17, 0.8), 5, BOXES["rope"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 17))), tips=False), "neck_01"))
    parts.append(hung(placed(moved(graves.bell()), np.array(((1, 0, 0), (0, 0.956, 0.292), (0, -0.292, 0.956))) * 0.86, rope[0] + at(0, 0.9, -0.6)), "spine_05"))
    # WHAT IS LEFT OF ITS BURIAL LINEN.
    parts += _skirt(j, rng, (-70, -20, 25, 74, 140, 215), (22, 44), 1)
    return _finished(parts, rng)


def shaft_line(joints, x):
    """The middle of the scythe's crooked shaft, `x` centimetres from the right hand toward the blade."""
    where, way, out = grip(joints)
    x = np.asarray(x, float)

    def bow(x):
        return 5.0 * np.sin((x + 58) / 159 * TAU) + 1.2 * np.sin(x / 9)

    return where + x[..., None] * way + (bow(x) - bow(0.0))[..., None] * out


def scythe_places(joints) -> dict[str, list[float]]:
    """For who draws its movements, in the standing pose as Unreal counts: where the hands go, where the shaft runs and how the blade lies."""
    _, way, out = grip(joints)
    side, tilt = np.cross(way, out), np.radians(BLADE_TILT)
    spots = {"right_hand": shaft_line(joints, 0.0), "left_hand_wide": shaft_line(joints, 44.0), "left_hand_near": shaft_line(joints, 26.0), "handle_below": shaft_line(joints, -36.0) + 11 * out + 2 * way, "blade_root": shaft_line(joints, 101.0) - 3 * way}
    ways = {"shaft_toward_blade": way, "blade_root_to_tip": out, "blade_cuts_toward": -(np.cos(tilt) * way + np.sin(tilt) * side), "blade_flat_side_up": np.sin(tilt) * way - np.cos(tilt) * side}
    return {name: [round(float(k), 3) for k in value * (1, -1, 1)] for name, value in (spots | ways).items()}


#: How much of the blade one half of its picture shows, in centimetres: the half at the root lies below, the half at the tip above it.
BLADE_HALF = 42.0


def blade_outline():
    """Where the blade's rows lie, as shares of its reach; how far along its bent back each is, in centimetres; how broad it is there."""
    t = np.array((0, 0.06, 0.14, 0.22, 0.30, 0.375, 0.395, 0.425, 0.49, 0.55, 0.66, 0.715, 0.73, 0.87, 0.95, 1))
    rise = 8 + 13 * np.sin(np.pi * t * 0.62) - 27 * t**2
    along = np.r_[0, np.cumsum(np.hypot(np.diff(74 * t), np.diff(rise)))]
    wide = np.interp(t, (0, 0.06, 0.16, 0.4, 0.7, 0.92, 1), (7.0, 15.5, 17.5, 15.0, 10.0, 4.4, 0.2))
    wide -= np.array((0, 0, 0.3, 0, 0.35, 0, 1.7, 0.5, 0.1, 0, 0.2, 0, 0.9, 0.3, 0, 0))  # what stones and bones broke out of it
    return t, rise, along, wide


def scythe(joints) -> list[Body]:
    """In the right hand, 2.6 metres when the body is 2.9 tall: a crooked shaft with a handle, a broad blade eaten by rust and ground pale at its edge."""
    _, way, out = grip(joints)
    parts = []
    x = np.array((-58.0, -36, -12, 10, 34, 60, 84, 101))
    line = shaft_line(joints, x)
    parts.append(hung(hose(line, np.array((1.5, 1.6, 1.45, 1.5, 1.6, 1.5, 1.7, 1.9)), 7, BOXES["wood"], np.linspace(0.02, 0.98, 8), v=(0.05, 0.4)), "hand_r"))
    parts.append(hung(hose(np.array((line[1], line[1] + 6 * out + 1.5 * way, line[1] + 11 * out + 2 * way)), np.array((1.2, 1.0, 1.3)), 5, BOXES["horn"], np.array((0.1, 0.3, 0.5))), "hand_r"))
    head, side = line[-1] - 3 * way, np.cross(way, out)
    tilt = np.radians(BLADE_TILT)
    up, flat = np.cos(tilt) * way + np.sin(tilt) * side, np.cos(tilt) * side - np.sin(tilt) * way
    t, rise, along, wide = blade_outline()
    back = head + (74 * t)[:, None] * out + rise[:, None] * up
    ahead = np.gradient(back, t, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    inward = np.cross(ahead, flat)
    inward *= np.sign(inward[4] @ -up)
    half = int(np.flatnonzero(along <= BLADE_HALF - 0.5)[-1])
    for sign in (1, -1):
        across = np.stack((0 * wide, 0.2 * wide, wide - 1.6 * np.minimum(1, wide / 6), wide), 1)
        thick = (1.0 - 0.8 * t)[:, None] * np.array((0, 1.0, 0.35, 0))
        grid = back[:, None] + across[..., None] * inward[:, None] + (sign * thick)[..., None] * flat
        # A DOT OF THE PICTURE is as long as it is broad: both ways are measured in centimetres of the blade.
        for part, start, row in ((slice(0, half + 1), 0.0, 0.0), (slice(half, None), along[half], 0.5)):
            parts.append(hung(graves.facing(grid[part], (along[part] - start + 0.4)[:, None] / BLADE_HALF, row + (across[part] + 0.4) / BLADE_HALF, BOXES["blade"], sign * flat), "hand_r"))
    c = np.linspace(0, TAU * 2.6, 19)
    parts.append(hung(hose(head + np.linspace(-2, 6, 19)[:, None] * way + 2.7 * (np.cos(c)[:, None] * out + np.sin(c)[:, None] * side), np.full(19, 0.6), 4, BOXES["rope"], np.linspace(0.05, 0.9, 19)), "hand_r"))
    return parts


def bone_reaper(joints) -> Body:
    rng = np.random.default_rng(4103)
    j, parts = joints, [moved(human(joints, 3, 0.92, 20.0, ((2, 1), (8, -1)), 0.66))]

    def tied(start, end, thick, bone, kind=1):
        """A bone of somebody else laid along one of its own and bound to it."""
        parts.append(hung(moved(graves.between(long_bone(kind, 6, (-4.0, 1.5, 9, 26, 54, 80, 90, 97, 102.5)), start, end, 0.68 * thick)), bone))
        way = (end - start) / np.linalg.norm(end - start)
        one = np.cross(way, (0.3, 0.5, 0.8))
        one /= np.linalg.norm(one)
        for near in (0.24, 0.74):
            c = np.linspace(0, TAU * 1.9, 15)
            ring = start + (end - start) * near + (2.3 + 0.2 * np.sin(3 * c))[:, None] * (np.cos(c)[:, None] * one + np.sin(c)[:, None] * np.cross(way, one)) + np.linspace(-1.6, 1.6, 15)[:, None] * way
            parts.append(hung(hose(ring, np.full(15, 0.46), 4, BOXES["rope"], np.linspace(0.1, 0.8, 15)), bone))

    for s, side in (("l", 1), ("r", -1)):
        tied(j[f"calf_{s}"] + at(side * 2.2, 1.2, 5), j[f"thigh_{s}"] + at(side * 2.9, 0.8, -7), 0.46, f"thigh_{s}", 1 + (side > 0))
        tied(j[f"lowerarm_{s}"] + at(side * 1.2, -1.8, 1), j[f"upperarm_{s}"] + at(side * 0.9, -2.3, -3), 0.36, f"upperarm_{s}")
    tied(j["foot_r"] + at(-2.0, 1.6, 5), j["calf_r"] + at(-1.5, 2.3, -6), 0.40, "calf_r", 2)
    # A SECOND SET OF RIBS thrust in behind the first, pointing outward and back like broken fence posts.
    for k in range(7):
        side = 1 if k % 2 else -1
        z = j["spine_05"][2] + 9 - 4.4 * k
        root = spine_line(j, z) + at(side * 1.5, -1.5, 0)
        long = rng.uniform(13, 24) * (1.15 - 0.05 * k)
        a = np.array((0.0, 0.35, 0.7, 1.0))
        line = root + at(side * long * 0.62 * a, -long * (0.8 * a - 0.35 * a**2), long * (0.15 * a + 0.55 * a**2))
        parts.append(hung(moved(hose(line, np.array((0.95, 0.76, 0.64, 0.2)), 5, "shaft", np.linspace(0.2, 0.45, 4))), "spine_05" if z > 133 else "spine_04"))
    # SKULLS of others at its hip and on its shoulder.
    round_, up = np.array((-180, -120, -62, -34, 0, 34, 62, 120), float), np.array((-52, -24, -6, 14, 48), float)
    corners, _ = skull_place(round_[None], up[:, None])
    for place, spin, bone in ((at(13.5, 9.5, 88.0), 35, "pelvis"), (at(16.5, 2.5, 82.0), 80, "pelvis"), (at(-15.5, 5.0, 86.5), -60, "pelvis"), (at(-15.0, -3.0, 153.5), -25, "clavicle_r")):
        one = sheet(corners, (np.r_[round_, 180.0] + 180)[None] / 360, (up[:, None] + 90) / 180, "skull", True, [skull_place(0.0, k)[0] for k in (-89.0, 89.0)])
        a = np.radians(spin - 90 + rng.uniform(-8, 8))
        tilt = np.radians(rng.uniform(-16, 16))
        matrix = np.array(((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1))) @ np.array(((np.cos(tilt), 0, np.sin(tilt)), (0, 1, 0), (-np.sin(tilt), 0, np.cos(tilt))))
        parts.append(hung(placed(moved(one), matrix * 0.72, place), bone))
        if bone == "pelvis":
            parts.append(hung(hose(np.array((place + at(0, 0, 5.4), place + at(-0.12 * place[0], 0, 11), at(place[0] * 0.8, -place[1] * 0.8, 104))), np.full(3, 0.5), 4, BOXES["rope"], np.array((0.1, 0.2, 0.35))), bone))
    parts += _skirt(j, rng, (-88, -46, -12, 31, 79, 128, 190, 236), (26, 62), 2)
    parts += scythe(j)
    return _finished(parts, rng)


def skeletal_mage(joints) -> Body:
    rng = np.random.default_rng(4104)
    j, parts = joints, [moved(human(joints, 4, 0.84, 34.0))]
    # LINEN over the shoulders: strips that cross the chest and hang down before and behind.
    for k, turn in enumerate((-52, -27, -6, 16, 40, 63, 118, 148, 176, 207, 238)):
        front = np.cos(np.radians(turn)) > 0
        long = rng.uniform(26, 52)
        t = np.linspace(0, 1, 7)
        z = 148.5 - long * t
        spot = around(j, np.maximum(z, 119.0), turn + 5 * np.sin(t * 4 + k), 1.4 + 1.3 * t)
        spot[:, 2] = z
        spot[0] = spot[0] * (0.72, 0.72, 1) + at(0, 0, 1.6)
        side = at(np.cos(np.radians(turn)), -np.sin(np.radians(turn)), 0)
        parts.append(strip(spot, side, (9.5, 11.5, 11.0, 10.5, 10.0, 9.0, 7.5), k, rng, "spine_05", np.clip((t - 0.45) * 1.2, 0, 0.6), "spine_03" if front else "spine_04"))
    # SLEEVES: from the forearms down.
    for s, side in (("l", 1), ("r", -1)):
        a, b = j[f"lowerarm_{s}"], j[f"hand_{s}"]
        for k, near in enumerate((0.02, 0.22, 0.42, 0.62, 0.82)):
            root = a + (b - a) * near + at(0, 0, 1.8)
            long = rng.uniform(20, 38)
            t = np.linspace(0, 1, 6)
            line = root + at(side * (1.8 * np.sin(t * 3 + k)), 1.5 * np.sin(t * 4 + 2 * k), -long * t)
            line[0] += at(0, 0, 0.4)
            way = (b - a) / np.linalg.norm(b - a)
            parts.append(strip(line, way * (1, 1, 0.2), (9.0, 9.5, 9.0, 8.5, 7.5, 6.0), k + 3, rng, f"lowerarm_{s}", 0.0, f"lowerarm_{s}"))
        # WRAPPED ROUND: upper arm, forearm and shin.
        for first, last, bone, thick in (("upperarm", "lowerarm", "upperarm", 2.6), ("lowerarm", "hand", "lowerarm", 3.0), ("calf", "foot", "calf", 3.6)):
            start, end = j[f"{first}_{s}"], j[f"{last}_{s}"]
            t = np.array((0.10, 0.16, 0.32, 0.48, 0.64, 0.80, 0.90, 0.95)) + (0.02 if bone == "calf" else 0)
            parts.append(hung(hose(start + (end - start) * t[:, None], thick * np.array((0.55, 1.05, 0.82, 1.12, 0.80, 1.06, 0.92, 0.50))[:, None] * rng.uniform(0.84, 1.16, (8, 7)), 7, BOXES["linen"], np.linspace(0.04, 0.50, 8), tips=False, v=(0.45, 0.95)), f"{bone}_{s}"))
    parts += _skirt(j, rng, (-96, -68, -41, -14, 12, 39, 67, 95, 126, 158, 190, 222), (46, 82), 3)
    # ROUND THE NECK, and a band about the brow whose end hangs down behind.
    neck = j["neck_01"]
    for k, height in enumerate((-0.5, 1.8, 4.2)):
        c = np.linspace(0, TAU, 11)
        ring = at((5.6 - 0.8 * k) * np.sin(c), -neck[1] - 0.6 + 0.5 * k + (5.8 - 0.8 * k) * np.cos(c), neck[2] + height + 1.5 * np.sin(c + 2.1 * k))
        parts.append(hung(hose(ring, 1.5 * rng.uniform(0.8, 1.2, (11, 5)), 5, BOXES["linen"], np.linspace(0.05, 0.40, 11), 1.0, tips=False, v=(0.35, 0.95)), "neck_01"))
    middle = j["head"] + at(*SKULL)
    turn = np.linspace(-180, 180, 15)
    rows = [skull_place(turn, height, 0.5)[0] for height in (16.0, 40.0)]
    band = np.stack(rows)
    band[..., 2] += (1.6 * np.sin(np.radians(turn) + 0.6))[None]
    to_front = np.array(((0, 1.0, 0), (-1.0, 0, 0), (0, 0, 1.0)))
    parts.append(hung(placed(sheet(band, np.array((0.04, 0.29))[:, None], np.linspace(0.36, 0.95, 15)[None], BOXES["linen"]), to_front, middle), "head"))
    for k, off in enumerate((-2.5, 2.0)):
        t = np.linspace(0, 1, 6)
        line = middle + at(off + 1.5 * np.sin(t * 4 + k), -9.6 - 2.5 * np.sin(t * 2.6), 3.5 - (24 + 9 * k) * t)
        parts.append(strip(line, at(1, 0, 0), (4.5, 5.0, 5.0, 4.6, 4.0, 3.0), k, rng, "head", np.clip(t * 0.5, 0, 0.4), "neck_01", (0.3, 1.0)))
    return _finished(parts, rng)


def _skirt(joints, rng, turns, long, kind) -> list[Body]:
    """Torn strips round the hips. The lower a corner hangs, the more it goes with the leg beside it."""
    parts, hips = [], joints["pelvis"]
    middle = -spine_line(joints, hips[2])[1] + 6.4
    for k, turn in enumerate(turns):
        a = np.radians(turn)
        side = "l" if np.sin(a) > 0 else "r"
        down = rng.uniform(*long)
        t = np.linspace(0, 1, 7)
        far = 1.04 + 0.16 * t + 0.03 * np.sin(t * 5 + k)
        line = at(13.4 * np.sin(a) * far, middle + 10.2 * np.cos(a) * far + 1.2 * np.sin(t * 4 + 2 * k), hips[2] + 8.0 - down * t)
        wide = np.array((8.0, 10.0, 10.5, 10.5, 10.0, 9.0, 7.0)) * rng.uniform(0.85, 1.1)
        parts.append(strip(line, at(np.cos(a), -np.sin(a), 0), wide, k + kind, rng, "pelvis", np.clip(t * down / 55, 0, 0.75) * (0.4 + 0.6 * abs(np.sin(a))), f"thigh_{side}"))
    c = np.linspace(0, TAU, 13)
    belt = at(13.6 * np.sin(c), middle + 10.6 * np.cos(c), hips[2] + 8.4 + 0.8 * np.sin(2 * c + kind))
    parts.append(hung(hose(belt, np.full(13, 0.95), 5, BOXES["rope"], 0.05 + 0.85 * (1 - np.abs(np.linspace(-1, 1, 13))), tips=False), "pelvis"))
    return parts


def _spine_share(joints, z):
    """The two bones of the back a height lies between, and how far it is toward the upper one."""
    names = ("pelvis", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01")
    middle = [joints[n][2] + 3 for n in names]
    k = int(np.clip(np.searchsorted(middle, z) - 1, 0, len(names) - 2))
    return names[k], names[k + 1], float(np.clip((z - middle[k]) / (middle[k + 1] - middle[k]), 0, 1))


def _out(one: Body, middle) -> Body:
    """Turn a skin so that it looks away from its middle line."""
    p = one.open
    total = sum(_turn(p, f) @ ((p[list(f)].mean(0) - middle) * (1, 1, 0)) for f in one.faces)
    if total < 0:
        one.faces, one.places = [f[::-1] for f in one.faces], [q[::-1] for q in one.places]
    return one


def _finished(parts, rng) -> Body:
    """The bones keep their numbers, and everything put on them gets the next ones: so all of it can fall apart."""
    last = int(np.floor(parts[0].phase.max())) + 1
    return join([parts[0], *(numbered(one, last + k, rng) for k, one in enumerate(parts[1:]))])


MOST_TRIANGLES = 12000
MODELS = {"BarrowGuard": barrow_guard, "Husk": husk, "BoneReaper": bone_reaper, "SkeletalMage": skeletal_mage}


# what is photographed -------------------------------------------------------------------------------------------------------------------


def hide_cover(u, v):
    """Where the skin is still whole, above nought. It meets itself where `u` is 0 and 1."""
    a = TAU * np.asarray(u, float)
    place = np.stack((9.5 * np.cos(a), 9.5 * np.sin(a), 60.0 * np.asarray(v, float)), -1)
    lie = place + 1.4 * np.stack((noise(place, 4, 401), noise(place, 4, 402), noise(place, 4, 403)), -1)
    return 0.62 - (noise(lie * (1, 1, 0.6), 7.5, 404) + 0.5 * noise(lie * (1, 1, 0.7), 2.6, 405) + 0.2 * noise(lie, 0.9, 406)), place


def flat_skin(box, wide, high, across=8, up=8) -> Body:
    x, y = np.linspace(-wide / 2, wide / 2, across), np.linspace(-high / 2, high / 2, up)
    corners = np.stack(np.broadcast_arrays(x[:, None], y[None], 0.0), -1)
    return graves.facing(corners, (x[:, None] + wide / 2) / wide, (y[None] + high / 2) / high, BOXES[box], (0, 0, 1))


#: Three directions at right angles, none along an axis: noise laid along its own grid shows as small squares.
ASLANT = np.linalg.qr(np.array(((0.62, 0.35, 0.70), (-0.51, 0.86, 0.12), (0.33, -0.44, 0.83))))[0]


def _flat(wide, high, many, more):
    u, v = (k.ravel() for k in np.meshgrid(np.linspace(0, 1, many), np.linspace(0, 1, more), indexing="ij"))
    return u, v, np.stack((u * wide, v * high, 0 * u), -1), _open_grid(many, more)


def fine_hide(many=1000):
    """Dried skin, 60 cm each way: drawn into cords, thin over the ribs, torn."""
    u, v, at_, faces = _flat(60, 60, many, many)
    cover, place = hide_cover(u, v)
    cords = ridges(place * (1, 1, 0.35), 3.4, 411, 3)
    fine = ridges(place, 0.9, 412, 2)
    # THE RIBS SHOW UNEVENLY, and run down toward the front, which is where `u` is 0.
    ribs = 0.5 + 0.5 * np.cos(v * TAU * 10 - 3.4 * np.cos(u * TAU) + 2.6 * noise(place, 11, 413))
    ribs = 0.5 + (ribs - 0.5) * step(noise(place, 9, 416) + 0.5 * noise(place, 3.5, 417), -0.55, 0.45)
    inside = step(v, 0.38, 0.48) * step(-v, -0.95, -0.85)
    edge = np.exp(-np.clip(cover, 0, 2) / 0.05)
    high = 0.75 * (cords - 0.6) + 0.12 * fine + 0.5 * ribs * inside + 0.5 * edge
    corners = at_ + np.stack((0 * u - 30, 0 * u - 30, high), -1)
    return corners, faces, {"open": np.clip(1 - 1.5 * np.clip(0.5 - cords, 0, 1) - 0.22 * (1 - ribs) * inside - 0.4 * edge, 0, 1), "rim": np.clip(0.55 * ribs * inside * step(cords, 0.4, 0.8) + 0.5 * step(cords, 0.75, 0.95), 0, 1),
                            "wet": step(noise(place, 13, 414) + 0.4 * noise(place, 4, 415), 0.0, 0.5), "inside": 0.7 * edge, "edge": np.clip(0.5 + 9 * cover, 0, 1)}


def fine_plate(many=900):
    """Sheet iron, 40 cm each way: beaten, eaten through in places, rust standing off in scales."""
    u, v, at_, faces = _flat(40, 40, many, many)
    dents = noise(at_, 5.5, 421) + 0.4 * noise(at_, 2.2, 422)
    scale = step(noise(at_, 3.4, 423) + 0.5 * noise(at_, 1.2, 424) + 0.25 * noise(at_, 0.5, 425), -0.12, 0.08)
    pits = np.clip(noise(at_, 0.8, 426) + 0.4 * noise(at_, 0.4, 427) - 0.35, 0, 1)
    scratch = step(ridges(at_ @ np.array(((0.9, 0.4, 0), (-0.4, 0.9, 0), (0, 0, 1.0))) * (0.06, 1, 1), 1.8, 428, 2), 0.93, 0.99)
    corners = at_ + np.stack((0 * u - 20, 0 * u - 20, 0.24 * dents + 0.09 * scale - 0.30 * pits - 0.05 * scratch), -1)
    return corners, faces, {"open": np.clip(1 - 1.4 * pits, 0, 1), "rim": np.maximum(step(dents, 0.25, 0.8) * (1 - scale), 0.7 * scratch * (1 - scale)), "iron": scale, "wet": 0 * u}


def fine_blade(many=1000):
    """Both halves of the scythe's blade above each other: black iron with pits, rust in patches, and an edge ground on a stone where it is still whole."""
    u, v, at_, faces = _flat(BLADE_HALF, BLADE_HALF, many, many)
    _, _, along, wide = blade_outline()
    half = along[np.flatnonzero(along <= BLADE_HALF - 0.5)[-1]]
    far = u * BLADE_HALF - 0.4 + (v > 0.5) * half
    deep = (v % 0.5) * BLADE_HALF - 0.4
    lie = np.stack((far, deep, 0 * u), 1) @ ASLANT
    fine = 0.6 * noise(lie, 1.0, 461) + 0.4 * noise(lie, 0.45, 462)
    from_edge = np.interp(far, along, wide) - deep
    band = 0.62 + 0.55 * noise(np.stack((far, 0 * far, 0 * far), 1) @ ASLANT, 3.6, 463) + 0.30 * fine
    ground = step(band - from_edge, -0.12, 0.12) * step(noise(lie, 4.4, 464) + 0.4 * noise(lie, 1.3, 465), -0.42, -0.22)
    rust = step(noise(lie, 6.5, 466) + 0.55 * noise(lie, 2.3, 467) + 0.75 * fine, 0.02, 0.62) * (1 - ground)
    pits = np.clip(noise(lie, 0.75, 468) + 0.5 * noise(lie, 1.8, 469) - 0.42, 0, 1)
    beaten = noise(lie, 4.0, 470)
    strokes = ridges(np.stack((far * 0.9 + deep * 0.5, 3 * deep, 0 * u), 1) @ ASLANT, 0.8, 471, 2)
    lift = 0.10 * beaten + 0.10 * rust * (0.6 + fine) - 0.28 * pits * (1 - ground) - 0.05 * ground + 0.02 * strokes * ground
    corners = at_ + np.stack((0 * u - BLADE_HALF / 2, 0 * u - BLADE_HALF / 2, lift), -1)
    return corners, faces, {"open": np.clip(1 - 1.3 * pits * (1 - ground), 0, 1), "rim": ground * np.clip(0.55 + 0.6 * strokes - 0.3, 0.2, 1), "iron": rust, "edge": ground, "wet": step(beaten + fine, 0.1, 0.8)}


def fine_stone(many=1000):
    """The lid of a grave, 60 by 90 cm: a worn border, lines that were letters once, cracks, lichen."""
    u, v, at_, faces = _flat(60, 60, many, many)
    lie = at_ * (1, 1.5, 1)
    rough = noise(lie, 7, 431) + 0.5 * noise(lie, 2.4, 432) + 0.3 * noise(lie, 0.8, 433)
    crack = step(ridges(lie + 2.2 * noise(lie, 8, 434)[:, None], 21, 435, 1), 0.965, 0.993)
    near = np.minimum(np.minimum(u, 1 - u) * 60, np.minimum(v, 1 - v) * 90) + 0.5 * noise(lie, 5, 436)
    border = np.exp(-(((near - 6.0) / 0.55) ** 2)) + 0.6 * np.exp(-(((near - 7.8) / 0.4) ** 2))
    line = np.abs((v * 9) % 1 - 0.5)
    letters = step(-line, -0.24, -0.17) * step(noise(np.stack((u * 60, np.floor(v * 9) * 7, 0 * u), -1), 1.6, 437), 0.05, 0.25) * (u > 0.24) * (u < 0.76) * (v > 0.3) * (v < 0.82)
    worn = step(noise(lie, 15, 438), -0.3, 0.4)
    lift = 0.35 * rough - 1.0 * crack - 0.7 * border * worn - 0.5 * letters * worn
    corners = at_ + np.stack((0 * u - 30, 0 * u - 30, lift), -1)
    return corners, faces, {"open": np.clip(1 - 0.9 * crack - 0.6 * border * worn - 0.55 * letters * worn, 0, 1), "rim": step(rough, 0.3, 0.9), "wet": step(noise(lie, 10, 439) + 0.6 * noise(lie, 2.2, 440), 0.25, 0.65), "inside": 0 * u}


def fine_earth(across=900, up=450):
    """Black grave earth with small stones and roots, 40 by 20 cm."""
    u, v, at_, faces = _flat(40, 20, across, up)
    clods = ridges(at_, 3.0, 441, 3)
    grains = noise(at_, 0.7, 442) + 0.5 * noise(at_, 0.35, 443)
    stones = step(noise(at_, 1.5, 444), 0.55, 0.68)
    roots = step(ridges(at_ + 1.5 * noise(at_, 5, 445)[:, None], 5.5, 446, 1), 0.975, 0.995)
    corners = at_ + np.stack((0 * u - 20, 0 * u - 10, 0.8 * (0.6 - clods) + 0.18 * grains + 0.3 * stones + 0.18 * roots), -1)
    return corners, faces, {"open": np.clip(1.15 - 0.9 * clods, 0, 1), "rim": np.maximum(stones, roots), "wet": 0 * u, "inside": 0 * u}
