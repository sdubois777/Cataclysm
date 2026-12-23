"""The whip and the wand as the player holds them, for every Cataclysm, as numbers only: no Blender in here.

THE LENGTH POINTS ALONG +Z AND THE HAND HOLDS THE ORIGIN, in centimetres, because the grip socket's +Z is where a weapon points
(`UCataclysmWeaponMeshes`). So both need no turn and no grip point in `game/Data/WeaponMeshes.csv`.

THE WHIP'S COILS HANG STRAIGHT DOWN however the hand is turned. Each corner of a coil therefore knows where it lies as seen from
the place the coils hang at (`shut`: along the handle, across it, up), and how much it follows that (`late`, 0 to 1). The material
in `weapon_import.py` puts it there. As the model lies in its file, up is +X.
"""

from __future__ import annotations

import numpy as np
from field import noise, ridges, spline
from skill_shapes import HANDLE_FROM, HANDLE_TO, PLAIT_TURN, WAND_FROM, WAND_TO, Body, _rod, body, handle_place, join, step
from weapon_hang import HANG

#: Where each part lies in the one shared picture: left, bottom, wide, high.
BOXES = {"handle": (0.0, 0.58, 1.0, 0.40), "wand": (0.0, 0.29, 1.0, 0.27), "plait": (0.0, 0.02, 1.0, 0.25)}
#: The four coils, ALL IN ONE PLANE as a coiled whip lies: how far down each reaches, how broad it is, by how many degrees it hangs askew
#: within that plane, and where its top lies. The third has slipped out of the bundle: it is the longest, the narrowest and the most askew.
COILS = ((57, 25, 3, (1.4, -2.7, 0.8)), (45, 31, -6, (-1.6, -0.9, -1.4)), (70, 20, 15, (0.8, 2.9, -2.4)), (51, 22, -1, (-0.6, 1.0, 1.6)))


def upright(corners):
    """From lying along +X to standing along +Z: a turn, so what faced outward still does."""
    p = np.asarray(corners, float)
    return np.stack((p[..., 1], p[..., 2], p[..., 0]), -1)


def standing(one: Body) -> Body:
    one.open = one.shut = upright(one.open)
    return one


# the whip ---------------------------------------------------------------------------------------------------------------------

HANDLE_STOPS = (-11, -10.7, -9.6, -8.2, -7.4, -6.9, -3.0, 1.0, 5.5, 8.4, 8.8, 10.3, 10.8, 16.4, 16.8, 17.9, 19.0)


def coil_line(count=420):
    """The lash's middle line from the handle's end over four coils to its loose end: along the handle, across it, up; and how far it hangs."""
    rng = np.random.default_rng(77)
    points = [(HANDLE_TO - HANG - 0.8, 0, 0), (HANDLE_TO - HANG + 3.0, 0.2, 0.4), (HANDLE_TO - HANG + 4.6, 0.8, -2.2), (3.8, 1.4, -3.6)]
    for k, (deep, broad, askew, top) in enumerate(COILS):
        way = np.array((np.cos(np.radians(askew)), 0, np.sin(np.radians(askew))))
        down = np.array((way[2], 0, -way[0]))
        after = COILS[min(k + 1, len(COILS) - 1)][3][1]
        for share in np.arange(0, 1, 0.125):
            a = 2 * np.pi * share
            # A COIL HANGS NARROW at its top and broad at its bottom, and no quarter of it is like another.
            out = broad / 2 * np.sin(a) * (0.58 - 0.42 * np.cos(a)) * (1 + rng.uniform(-0.12, 0.12)) - 1.3 * np.sin(a) ** 2
            points.append(np.array(top) + way * out + (0, 0.5 * share * (after - top[1]) + rng.uniform(-0.25, 0.25), 0) + down * deep / 2 * (1 - np.cos(a)))
    # THE LOOSE END hangs out at the other side of the bundle and curls at its tip.
    points += [(-1.6, 2.4, 1.2), (-5.2, 3.0, -5), (-9.0, 3.3, -15), (-14.5, 3.2, -26), (-16.5, 3.0, -38), (-13.6, 3.4, -48), (-15.4, 3.8, -57), (-19.6, 3.9, -61)]
    line = spline(points, 2400)
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    s = np.linspace(0, far[-1], count)
    return np.stack([np.interp(s, far, line[:, k]) for k in range(3)], 1), s


def lash_thickness(share):
    """From the handle's end to the loose cord behind the last knot."""
    return np.interp(share, (0, 0.03, 0.60, 0.90, 0.915, 0.925, 0.94, 0.99, 1), (1.45, 1.30, 0.98, 0.72, 0.72, 1.15, 0.50, 0.34, 0.08))


def coils(sides=5, rows=98) -> Body:
    line, s = coil_line()
    # MORE ROWS WHERE IT TURNS SHARPLY, at the coils' tops.
    way = np.gradient(line, s, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    bends = np.linalg.norm(np.gradient(way, s, axis=0), axis=1)
    want = np.cumsum(1 + 9 * np.minimum(bends, 0.35))
    pick = np.interp(np.linspace(want[0], want[-1], rows), want, s)
    middle, way = (np.stack([np.interp(pick, s, k[:, c]) for c in range(3)], 1) for k in (line, way))
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.cross(way[0], (0, 1, 0))
    rings = []
    for k in range(rows):
        side = side - way[k] * (side @ way[k])
        side /= np.linalg.norm(side)
        a = 2 * np.pi * np.arange(sides) / sides
        r = lash_thickness(pick[k] / s[-1]) * (1 + 0.07 * np.sin(k * 2.3))
        rings.append(middle[k] + r * (np.cos(a)[:, None] * side + np.sin(a)[:, None] * np.cross(way[k], side)))
    hung = np.concatenate(rings)
    x0, y0, wide, high = BOXES["plait"]
    # THE PICTURE RUNS TO AND FRO along the lash; a row lies exactly at each turning, or a face would run past the picture's end.
    turns = np.abs((pick / PLAIT_TURN + 1) % 2 - 1)
    faces, places = [], []
    for i in range(rows - 1):
        for j in range(sides):
            n = (j + 1) % sides
            faces.append((i * sides + j, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + j))
            u, v = [x0 + wide * (0.006 + 0.988 * turns[k]) for k in (i, i + 1)], [y0 + high * (0.05 + 0.90 * k / sides) for k in (j, j + 1)]
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    down = np.maximum(-hung[:, 2], 0)
    made = body(as_it_lies(hung), hung, faces, places, along=np.repeat(pick / s[-1], sides))
    made.late = np.repeat(step(pick, 1.0, 13.0), sides)
    made.sway = np.clip(down / 68, 0, 1) ** 1.5
    made.phase = np.repeat((pick / s[-1] * 0.8) % 1.0, sides)
    return made


def as_it_lies(hung):
    """From the coils' own directions (along the handle, across, up) into the model's file: up is +X there."""
    return np.stack((hung[:, 2], -hung[:, 1], hung[:, 0] + HANG), 1)


def strap() -> Body:
    """A thong wound twice round the handle and the coils' tops, so that they do not fall off."""
    parts = []
    for k, (place, big, lean) in enumerate(((-1.1, 3.05, 0.25), (0.9, 2.85, -0.18))):
        def ring(turn, share, lift=0.0, place=place, big=big, lean=lean, k=k):
            a, b = 2 * np.pi * np.asarray(share), -np.asarray(turn)
            r = big * (1 + 0.10 * np.sin(2 * a + k)) + 0.42 * np.cos(b)
            return np.stack((0.95 * r * np.cos(a) - 0.4, r * np.sin(a), HANG + place + 0.62 * np.sin(b) + lean * r * np.cos(a)), -1), None
        x, y, w, h = BOXES["handle"]
        one = _rod(ring, (x + 0.42 * w, y, 0.18 * w, h), np.linspace(0, 1, 9), 4)
        one.along[:] = 0
        parts.append(one)
    return join(parts)


def whip() -> Body:
    grip = standing(_rod(handle_place, BOXES["handle"], (np.array(HANDLE_STOPS) - HANDLE_FROM) / (HANDLE_TO - HANDLE_FROM), 7))
    grip.along[:] = 0
    return join([grip, strap(), coils()])


def hanging(one: Body, turn, place=(0, 0, 0), coils=1.0):
    """The corners as the game's material draws them: `turn` is the hand's own turn as a 3 by 3 matrix, `coils` 1 to draw them and 0 to hide them. The same steps stand in `weapon_import.py`."""
    p, here = one.open @ np.asarray(turn).T + place, np.array((0, 0, HANG)) @ np.asarray(turn).T + place
    along = np.asarray(turn) @ (0.6, 0, 1.0)
    along[2] = 0
    along /= max(np.linalg.norm(along), 1e-3)
    up = np.array((0, 0, 1.0))
    axes = np.stack((along, np.cross(up, along), up))
    return p + one.late[:, None] * (here + coils * one.shut @ axes - p)


# the wand ---------------------------------------------------------------------------------------------------------------------

WAND_STOPS = (-9.0, -8.7, -7.4, -6.2, -5.4, -4.4, -2.0, 1.0, 4.0, 6.4, 6.9, 8.6, 9.2, 11.5, 14.0, 16.0, 18.5, 21.5, 24.0, 24.5, 25.5, 26.3, 27.3, 28.6, 29.7, 30.6, 31.0)
WAND_THICK = (0.2, 1.05, 1.62, 1.35, 1.02, 1.22, 1.36, 1.46, 1.30, 1.18, 1.68, 1.62, 1.16, 1.10, 1.38, 1.04, 0.98, 1.02, 1.16, 1.50, 1.45, 1.55, 2.25, 2.55, 2.15, 1.10, 0.10)


def wand_place(turn, share, lift=0.0):
    """A crooked branch of dark wood: an iron band over the grip, another under the tip, and a knuckle of old bone on it."""
    turn, share = np.broadcast_arrays(np.asarray(turn, float), np.asarray(share, float))
    x = WAND_FROM + (WAND_TO - WAND_FROM) * share
    off = np.stack((0.55 * np.sin(x / 5.1 + 0.4) + 0.25 * np.sin(x / 2.3), 0.70 * np.sin(x / 7.3 + 2.0) + 0.20 * np.sin(x / 2.9 + 1)), -1)
    iron = ((x > 6.6) & (x < 8.9)) | ((x > 24.2) & (x < 26.0))
    bone = x >= 26.0
    r = np.interp(x, WAND_STOPS, WAND_THICK)
    own = np.where(bone, 1 + 0.24 * np.sin(2 * turn + 0.6) + 0.10 * np.sin(3 * turn + 1.4 * x), 1 + 0.11 * np.sin(2 * turn + 0.45 * x) + 0.07 * np.sin(3 * turn - 0.7 * x + 1))
    r = r * np.where(iron, 1 + 0.04 * np.sin(3 * turn + x), own) + lift
    return np.stack((x, r * np.cos(turn) + off[..., 0], r * np.sin(turn) + off[..., 1]), -1), (iron, bone)


def twig(turn, reach, seed) -> Body:
    """One of the roots of wood that grew over the bone and hold it."""
    rng = np.random.default_rng(seed)
    at = (22.0, 24.6, 27.0, 28.9, 28.9 + reach)
    out = np.array((0.5, 1.75, 2.75, 2.65, 1.5 + rng.uniform(-0.3, 0.6)))
    a = turn + np.array((-0.35, -0.12, 0.05, 0.22, 0.45)) * rng.uniform(0.7, 1.3)
    line = spline(np.stack((at, out * np.cos(a) + 0.2, out * np.sin(a) - 0.3), 1), 7)
    thick = np.interp(np.linspace(0, 1, 7), (0, 0.4, 0.85, 1), (0.62, 0.52, 0.34, 0.05))

    def place(b, share, lift=0.0):
        k = np.round(np.asarray(share) * 6).astype(int)
        round_ = np.array((np.cos(turn), np.sin(turn)))
        off = np.stack((0 * b, np.cos(b) * round_[0] - np.sin(b) * round_[1], np.cos(b) * round_[1] + np.sin(b) * round_[0]), -1)
        return line[k] + thick[k][:, None] * off, None

    x, y, w, h = BOXES["wand"]
    return _rod(place, (x + 0.50 * w, y, 0.26 * w, h), np.linspace(0, 1, 7), 4)


def wand() -> Body:
    rod = _rod(wand_place, BOXES["wand"], (np.array(WAND_STOPS) - WAND_FROM) / (WAND_TO - WAND_FROM), 8)
    made = standing(join([rod, twig(0.5, 1.6, 1), twig(2.7, 0.8, 2), twig(4.6, 2.2, 3)]))
    made.late[:] = made.sway[:] = made.along[:] = 0
    return made


def fine_wand(around=420, down=2000):
    t, a = (x.ravel() for x in np.meshgrid(np.linspace(0, 1, down), np.linspace(0, 2 * np.pi, around, endpoint=False), indexing="ij"))
    _, (iron, bone) = wand_place(a, t)
    x = WAND_FROM + (WAND_TO - WAND_FROM) * t
    at = np.stack((x, 1.4 * np.cos(a), 1.4 * np.sin(a)), -1)
    grain = ridges(at * (0.13, 0.8, 0.8) + 0.05 * np.sin(at[:, ::-1] * 3), 0.40, 21, 3)
    knots = np.zeros(len(t))
    for where, side, size in ((-3.2, 1.1, 0.60), (3.1, 4.0, 0.50), (13.8, 2.2, 0.80), (19.4, 5.1, 0.50)):
        far = np.hypot(x - where, 1.3 * ((a - side + np.pi) % (2 * np.pi) - np.pi)) / size
        knots = np.maximum(knots, np.exp(-((far - 0.8) ** 2) / 0.10))
    dents, pores = 0.045 * noise(at, 0.7, 8), np.clip(noise(at, 1.1, 31) - 0.40, 0, 1)
    seams = ridges(at, 1.6, 33, 2)
    lift = np.where(iron, dents, np.where(bone, 0.10 * (seams - 0.6) - 0.22 * pores, 0.20 * (grain - 0.62) + 0.13 * knots))
    corners, _ = wand_place(a, t, lift)
    dark = np.where(bone, 0.8 * pores + 0.5 * np.clip(0.42 - seams, 0, 1), np.clip(0.55 - grain, 0, 1)) * ~iron
    sheet = np.arange(down * around).reshape(down, around)
    near, far_ = sheet[:-1], sheet[1:]
    faces = np.stack((near, far_, np.roll(far_, -1, 1), np.roll(near, -1, 1)), -1).reshape(-1, 4)[:, ::-1]
    return corners, faces, {"open": np.clip(1 - 2.0 * dark, 0, 1), "rim": np.where(iron, np.clip(dents * 10 + 0.35, 0, 1), step(grain, 0.6, 0.85)), "iron": iron.astype(float), "tip": bone * (0.55 + 0.45 * step(noise(at, 1.5, 35), -0.3, 0.4))}
