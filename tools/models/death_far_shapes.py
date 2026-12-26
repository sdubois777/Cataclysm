"""Nine things of Death's Spear and Crossbow: a spine that pushes a spearhead out, a reaper's blade of bone on a longer spine, a coffin nail, a bolt, two broken coffin boards and
three grave candles.

Lengths are centimetres, +x is the front, z is up. What a corner knows is the same as in `death_arms_shapes.py`: the second picture place says how far it lies from the thing's fixed
end, and the number of its piece. A VERTEBRA IS STIFF: all its corners say one place along the spine, because the material moves each vertebra as one.
The two spines are the shared real bones and need Blender; the others do not.
"""

from __future__ import annotations

import numpy as np
from death_far_surfaces import STRIPS
from death_grips_shapes import KINDS, Grips, stalk
from grave_parts import NOWHERE, shared
from war_parts import LONG_CM, smooth_way, unit

#: So many triangles at most.
MOST = {"reach": 3300, "reaper": 5000, "nail": 200, "nail_bolt": 260, "nail_board": 200, "nail_board_2": 200, "candle_1": 420, "candle_2": 420, "candle_3": 420}
#: How far the spearhead's spine reaches, and the reaper's: `PUSHES` and `SCYTHES` in `generate_death_signs.py` count with these.
PUSHED, SPINE, WHOLE = 300.0, 480.0, 700.0
FLAME = 8.5
X, Y, Z = np.eye(3)


class Far(Grips):
    strips = STRIPS

    def ended(self, name):
        if self.triangles() > MOST[name]:
            raise SystemExit(f"{name} has {self.triangles()} triangles and may have {MOST[name]}")
        return self.fixed(lambda c: np.concatenate(self.far))

    def skin(self, rings, surface, far, ends=None, soft=True):
        """A skin whose corners lie as far from the fixed end as `far` says; `soft` lets it look round."""
        first, faces = self.piece(), len(self.faces)
        self.loft(rings, surface, ends)
        for colour in self.colours[faces:]:
            colour[:, 2] = 0.8
        if soft:
            self.round.update(range(faces, len(self.faces)))
        self.goes(first, far)
        return first


# the spines ------------------------------------------------------------------------------------------------------------------


def spine(p, thick, long, most):
    """Vertebrae in a row along +x, `thick` cm wide each. What stands out behind a body stands up and leans back toward the hand. Dried sinew runs from one to the next."""
    at = np.concatenate(([0], np.cumsum(thick / thick.sum() * long)))
    for k, wide in enumerate(thick):
        stiff = (at[k] + at[k + 1]) / 2 / long
        c = shared()[KINDS[min(k * len(KINDS) // len(thick), len(KINDS) - 1)]][0]
        mid, body = (c[:, 0].min() + c[:, 0].max()) / 2, c[c[:, 1] < c[:, 1].min() + 2.6]
        size, low, high = wide / np.ptp(c[:, 0]), body[:, 2].min(), body[:, 2].max()
        heart, tall = body[:, 1].mean(), (at[k + 1] - at[k]) * 0.95
        # NO TWO SIT ALIKE: each is turned a little about the way and shifted off it.
        spun, off = np.radians(p.rng.uniform(-13, 13)), p.rng.uniform(-0.05, 0.05, 2) * wide

        def how(q, k=k, mid=mid, low=low, high=high, tall=tall, heart=heart, size=size, spun=spun, off=off):
            along = (q[:, 2] - low) / (high - low)
            along = np.clip(along, 0, 1) + 0.45 * (along - np.clip(along, 0, 1))
            y, z = (q[:, 0] - mid) * size, (q[:, 1] - heart) * size
            return np.stack((at[k] + along * tall, y * np.cos(spun) - z * np.sin(spun) + off[0], y * np.sin(spun) + z * np.cos(spun) + off[1]), 1)

        p.goes(p.bones((KINDS[min(k * len(KINDS) // len(thick), len(KINDS) - 1)],), most, how, size=size, pale=0.18), stiff)
        p.goes(stalk(p, [(at[k] - 0.8 * (k > 0), 0, 0), (at[k + 1] + 0.8, 0, 0)], 0.20 * wide, 4), stiff)
    return at


def reach():
    """The spine and the spear's own head, forged of black iron, on its end."""
    p = Far(1301)
    spine(p, np.linspace(11.5, 8.5, 30), PUSHED, 84)
    a = np.arange(8) / 8 * 2 * np.pi
    # ITS SOCKET is driven over the last bone.
    p.skin([X * x + r * np.stack((0 * a, np.cos(a), np.sin(a)), 1) for x, r in ((PUSHED - 5, 3.1), (PUSHED - 3.6, 3.7), (PUSHED - 2, 3.0), (PUSHED + 9, 2.0), (PUSHED + 13, 1.5))], "iron", 1.0)
    # THE BLADE is a long leaf with a ridge on both sides; its edge is nicked.
    way, half, thick = np.array((9, 13, 18, 25, 33, 41, 46.0)), np.array((1.6, 4.4, 6.0, 5.4, 4.0, 2.1, 0.12)), np.array((1.5, 1.6, 1.5, 1.3, 1.0, 0.7, 0.10))
    bite = 1 - np.abs(p.rng.normal(0, 0.06, (len(way), 2)))
    bite[-1] = 1
    rings = [[(PUSHED + x, h * b[0], 0), (PUSHED + x, 0.22 * h, 0.55 * t), (PUSHED + x, 0, t), (PUSHED + x, -0.22 * h, 0.55 * t), (PUSHED + x, -h * b[1], 0), (PUSHED + x, -0.22 * h, -0.55 * t),
              (PUSHED + x, 0, -t), (PUSHED + x, 0.22 * h, -0.55 * t)] for x, h, t, b in zip(way, half, thick, bite, strict=True)]
    p.skin(rings, "iron", 1.0, "iron", soft=False)
    return {"reach": (p.ended("reach"), (-170, 0, 80), NOWHERE)}


def reaper():
    """A spine, and hinged on its end one curved blade grown out of bone: a thick knobbed back, a hollow side, a broken edge that looks to -y."""
    p = Far(1302)
    spine(p, np.linspace(16.5, 11.0, 38), SPINE, 84)
    p.number = 1
    far = lambda c: np.hypot(c[:, 0] - SPINE, c[:, 1]) / (WHOLE - SPINE)  # noqa: E731
    n = 36
    at = np.linspace(0, 1, n)
    way = smooth_way([(SPINE - 7, 6, 0), (SPINE + 28, 19, 0), (SPINE + 95, 20, 0), (SPINE + 165, -6, 0), (WHOLE, -56, 0)], n)
    ahead = unit(np.gradient(way, axis=0))
    edge = np.cross(ahead, Z)
    wide = np.interp(at, (0, 0.06, 0.16, 0.30, 0.55, 0.8, 0.94, 1), (9, 13, 25, 31, 28, 19, 9, 0.4))
    back = np.interp(at, (0, 0.05, 0.2, 0.6, 0.9, 1), (6.0, 6.6, 4.6, 3.6, 1.9, 0.2)) * (1 + 0.10 * np.sin(23 * at) + p.rng.uniform(-0.06, 0.06, n))
    # BROKEN AND NOT SAWN: a few deep bites and many small ones.
    bite = wide * np.abs(p.rng.normal(0, 0.045, n))
    bite[[10, 11, 18, 23, 24, 29]] += np.array((6.5, 2.5, 4.0, 2.0, 6.0, 3.0))
    bite[[0, 1, -1]] = 0
    rings = []
    for k in range(n):
        o, e, b, w = way[k], edge[k], back[k], wide[k] - bite[k]
        # A THICK ROUND BACK, then a step down into a thin hollow leaf, and a bevel along its edge that catches the light.
        half = ((0.55, 1.0), (1.35, 0.92), (1.75, 0.34), (0.70 * w / b, 0.24))
        upper = [o + e * (x - 1) * b + Z * z * b for x, z in half[:3]] + [o + e * half[3][0] * b + Z * half[3][1] * b]
        lower = [q - 2 * (q - o) @ Z * Z for q in upper]
        rings.append([o - e * b, *upper, o + e * w, *lower[::-1]])
    rings = np.array(rings)
    if np.cross(rings[4, 1] - rings[4, 0], rings[4, 2] - rings[4, 1]) @ ahead[4] < 0:
        rings = rings[:, ::-1]
    p.skin(rings, "bone", far, "bone", soft=False)
    # THE JOINT it folds about: the ball of a thigh bone, bound on with sinew.
    first = p.long_bone((SPINE - 2, 0, -9), (SPINE + 1, 1, 9), "leg_femur.l", thick=1.6, most=150)
    p.goes(first, far)
    a = np.linspace(0, 3.2 * 2 * np.pi, 30)
    p.goes(stalk(p, np.stack((SPINE + 16 + 5 * np.sin(1.7 * a), 12 + 10.5 * np.cos(a), 7.6 * np.sin(a)), 1), 0.75, 4), far)
    # THREE SPURS on its back, no two alike.
    for k, long in ((9, 19.0), (16, 11.0), (25, 15.0)):
        root, out = way[k] - edge[k] * 0.4 * back[k], unit(-edge[k] - 0.75 * ahead[k])
        side, r = np.cross(out, Z), 0.80 * back[k]
        ring = np.stack([np.cos(t) * side + np.sin(t) * Z for t in np.arange(6) / 6 * 2 * np.pi])
        p.skin([root + r * ring, root + out * 0.5 * long + 0.55 * r * ring, root + out * long + ahead[k] * -1.5 + 0.06 * r * ring], "bone", far)
    return {"reaper": (p.ended("reaper"), (-330, 0, 80), NOWHERE)}


# nails and boards ------------------------------------------------------------------------------------------------------------


def forged(p, rows, bent=0.0, turned=0.0):
    """Four sides along +x, from (place, half as thick) to (place, half as thick), hammered and never quite straight."""
    rings = []
    for x, half in rows:
        a = np.radians(45 + turned) + np.arange(4) * np.pi / 2
        beside = bent * np.sin((x + 25) / 50 * np.pi)
        r = half * 1.41 * (1 + p.rng.uniform(-0.07, 0.07, 4))
        rings.append(np.stack((np.full(4, x), r * np.cos(a) + beside, r * np.sin(a) + 0.5 * beside), 1))
    return rings


def nail():
    """Forged square, bent once; its head was beaten flat from four sides. IT IS THICKER THAN A REAL ONE: from the game's camera one of 1 cm is not seen."""
    p = Far(1303)
    far = lambda c: (c[:, 0] + 25) / 50  # noqa: E731
    p.skin(forged(p, ((-23.5, 1.9), (-19, 1.85), (-10, 1.75), (2, 1.6), (13, 1.2), (21, 0.65), (25, 0.06)), 1.2), "iron", far, "iron", soft=False)
    p.skin(forged(p, ((-25, 1.7), (-24.4, 3.4), (-23.2, 4.7), (-22.4, 4.5), (-21.9, 2.2)), 0, 9), "iron", far, "iron", soft=False)
    return {"nail": (p.ended("nail"), (0, 0, 110), NOWHERE)}


def nail_bolt():
    """A short black bolt: a four-sided head, a thick shaft, three stiff vanes of iron cut from one sheet."""
    p = Far(1304)
    far = lambda c: (c[:, 0] + 24) / 48  # noqa: E731
    a = np.arange(6) / 6 * 2 * np.pi
    p.skin([X * x + r * np.stack((0 * a, np.cos(a), np.sin(a)), 1) for x, r in ((-24, 1.2), (-23, 1.45), (0, 1.45), (11, 1.35))], "iron", far, "iron")
    p.skin(forged(p, ((9.5, 1.5), (12, 2.9), (14, 2.7), (24, 0.05))), "iron", far, "iron", soft=False)
    for turn in (90, 210, 335):
        out = np.array((0, np.cos(np.radians(turn)), np.sin(np.radians(turn))))
        side = np.cross(X, out) * 0.28
        flat = [(-22.5, 1.1), (-23.5, 5.4), (-19.5, 5.1), (-9, 1.1)]
        corners = np.array([X * x + out * r + s * side for s in (-1, 1) for x, r in flat])
        faces = [(3, 2, 1, 0), (4, 5, 6, 7), *[(j, (j + 1) % 4, 4 + (j + 1) % 4, 4 + j) for j in range(4)]]
        first = p.piece()
        p.add(corners, faces, [p.flat(corners[list(f)], "iron") for f in faces], shade=np.full(8, 0.6))
        p.goes(first, far)
    return {"nail_bolt": (p.ended("nail_bolt"), (0, 0, 110), NOWHERE)}


def board(name, seed, ends, wide, bow):
    """A plank of a coffin, broken off at both ends along its grain. The nail goes through its nought; it stands across the nail."""

    def made():
        p = Far(seed)
        across = np.array((-1, -0.62, -0.2, 0.25, 0.66, 1)) * wide / 2
        n = 5
        rings = []
        for k in range(n):
            u = k / (n - 1)
            torn = [ends[0][j] * (k == 0) + ends[1][j] * (k == n - 1) for j in range(6)]
            y = np.array([(-1 + 2 * u) * 27 + t for t in torn])
            warp = bow * (y / 45) ** 2 + 0.6 * np.sin(across / 5 + k)
            half = 1.55 * np.array((0.6, 1, 1, 1, 1, 0.6)) * (0.55 if k in (0, n - 1) else 1)
            front = np.stack((warp + half, y, across), 1)
            rings.append(np.concatenate((front, np.stack((warp - half, y - 1.5 * (k in (0, n - 1)) * np.sign(y), across), 1)[::-1])))
        rings = np.array(rings)
        normal = np.cross(rings[2, 5] - rings[2, 0], rings[2, 6] - rings[2, 5])
        if normal[1] < 0:
            rings = rings[:, ::-1]
        p.skin(rings, "wood", lambda c: (c[:, 1] + 50) / 100, "wood", soft=False)
        # THE NAIL'S BRUISE: a splintered lip round the place it went through.
        for turn in p.rng.uniform(0, 2 * np.pi, 5):
            out = np.array((0, np.cos(turn), np.sin(turn)))
            side = np.cross(X, out)
            foot, tip = X * 1.3 + out * 4.6, X * p.rng.uniform(3.0, 5.0) + out * 2.6
            p.skin([[foot - side * 1.7, foot + side * 1.7, foot - X * 0.8], [tip - side * 0.2, tip + side * 0.2, tip - X * 0.4]], "wood", 0.5, soft=False)
        return {name: (p.ended(name), (0, 0, 110), NOWHERE)}

    return made


nail_board = board("nail_board", 1305, ((-9, -21, -13, -3, -8, 2), (13, 6, 19, 22, 9, -2)), 23.0, 2.6)
nail_board_2 = board("nail_board_2", 1306, ((4, -4, -15, -19, -11, -1), (-3, 4, 1, 12, 5, 16)), 19.0, -2.0)


# candles ---------------------------------------------------------------------------------------------------------------------


def candle(name, seed, high, lean):
    """A thick candle burnt down unevenly: tallow has run down one side of it and stands round its foot, its mouth is hollow. Its flame is piece 1."""

    def made():
        p = Far(seed)
        around = 12
        a = np.arange(around) / around * 2 * np.pi
        run = np.clip(np.cos(a - 1.1) * 0.8 + 0.6 * np.cos(3 * a + seed), 0, 1)
        lip = min(1.6, 0.10 * high) * np.cos(a - 1.1 + np.pi)
        rows = ((0, 6.4, 1.5), (0.6, 5.6, 1.5), (2.2, 4.0, 1.0), (0.45 * high, 3.4, 0.9), (0.82 * high, 3.25, 0.8), (high - 0.7, 3.2, 0.5), (high, 2.8, 0.3), (high - 0.4, 2.2, 0.0), (high - 1.7, 1.1, 0.0))
        rings = []
        for z, r, more in rows:
            u = z / high
            r = r + more * run + p.rng.uniform(-0.12, 0.12, around)
            rings.append(np.stack((r * np.cos(a) + lean * u * u, r * np.sin(a) + 0.4 * lean * u, np.full(around, z) + lip * u * (z > 0.8 * high)), 1))
        first = p.skin(rings, "tallow", 0.0)
        base = p.count - around * len(rows)
        mouth = [base + (len(rows) - 1) * around + k for k in range(around)]
        p.faces.append(tuple(mouth))
        p.places.append(p.flat(rings[-1], "tallow"))
        p.colours.append(np.tile((0.0, 0.0, 0.3, 1.0), (around, 1)))
        middle = np.array((lean, 0.4 * lean, 0))
        # THE WICK, burnt black, is bent.
        p.goes(stalk(p, [middle + Z * (high - 2), middle + Z * (high + 0.8), middle + Z * (high + 2.0) + X * 0.5], 0.38, 4), 0.0)
        for colour in p.colours[-3:]:
            colour[:, 2] = 0.0
        p.number, foot = 1, high + 0.6
        shape = ((0, 0.35), (0.10, 1.15), (0.26, 1.62), (0.45, 1.42), (0.68, 0.80), (0.87, 0.30), (1, 0.03))
        b = np.arange(7) / 7 * 2 * np.pi
        flame = [middle + Z * (foot + h * FLAME) + 1.15 * r * np.stack((np.cos(b), np.sin(b), 0 * b), 1) for h, r in shape]
        faces = len(p.faces)
        p.skin(flame, "flame", lambda c: (c[:, 2] - foot) / FLAME)
        low, tall = p.strip("flame")
        start = p.count - 7 * len(shape)
        for k in range(faces, len(p.faces)):
            row = np.array([(j - start) // 7 for j in p.faces[k]])
            # ITS HEIGHT IS ITS PLACE in the strip, dark at its foot.
            p.places[k] = np.stack((np.full(len(row), 0.3) + 0.01 * np.arange(len(row)), low + np.array([shape[j][0] for j in row]) * tall / LONG_CM), 1)
        assert first == 0
        return {name: (p.ended(name), (0, 0, 0), NOWHERE)}

    return made


candle_1, candle_2, candle_3 = candle("candle_1", 1307, 31.0, 1.6), candle("candle_2", 1308, 20.0, -1.0), candle("candle_3", 1309, 11.0, 0.5)

FAR = {name: (make, 0.0) for name, make in (("reach", reach), ("reaper", reaper), ("nail", nail), ("nail_bolt", nail_bolt), ("nail_board", nail_board), ("nail_board_2", nail_board_2),
                                            ("candle_1", candle_1), ("candle_2", candle_2), ("candle_3", candle_3))}
#: What is looked at from 1.5 m by itself: which place, from which side.
PIECES = {"reach": (reach, (120, 0, 80), (0.3, -0.7, 1)), "reaper": (reaper, (260, -10, 80), (0.2, -0.4, 1)), "nail": (nail, (0, 0, 110), (0.6, -1, 0.6)), "nail_bolt": (nail_bolt, (0, 0, 110), (-0.4, -1, 0.6)),
          "nail_board": (nail_board, (0, 0, 110), (1, -0.5, 0.4)), "nail_board_2": (nail_board_2, (0, 0, 110), (1, -0.5, 0.4)), "candle_1": (candle_1, (0, 0, 18), (1, -0.4, 0.6)),
          "candle_2": (candle_2, (0, 0, 13), (1, -0.4, 0.6)), "candle_3": (candle_3, (0, 0, 9), (1, -0.4, 0.6))}
