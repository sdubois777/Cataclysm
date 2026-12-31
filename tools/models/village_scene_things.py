# TAKEN OVER from `tools/models/death_village_things.py` of the branch feat/world-sample, 1b9f7bb55: the look sample the owner was shown on 2026-12-24. Only what the village uses.
"""What stands and lies in Death's village: the road's bare footprints, the open graves, the workplaces, and the edge of the land.

Every function takes the `Village` of `death_village.py` first. Lengths are centimetres, places on the plan metres. The bones are those of the Blender
Studio's skeleton (CC0), read from `human_bones.npz`.
"""

from __future__ import annotations

import numpy as np
from field import noise, spline
from village_parts import CUBES, LIGHT, Heap, beam, blocks, lathe, planks, rocks, tube, turns


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def flat_turn(angle):
    return turns(np.zeros(1), np.zeros(1), np.array([angle]))[0]


# the road's ground ---------------------------------------------------------------------------------------------------------------------


#: A bare foot from above, in centimetres: how far along it, its outer side, its inner side, how deep it presses there
SOLE = np.array([(-13.0, 0.4, 0.0, 0.7), (-12.0, 2.3, -2.1, 1.0), (-10.0, 3.2, -3.1, 1.0), (-7.0, 3.4, -2.3, 0.9), (-3.5, 3.5, 0.5, 0.62), (0.0, 3.9, 0.1, 0.62), (3.0, 4.5, -3.4, 0.9), (6.0, 4.6, -4.5, 1.0), (7.8, 3.6, -4.3, 0.95), (8.8, 1.2, -2.6, 0.7)])
TOES = ((11.3, -3.2, 2.0, 1.6), (12.4, -0.7, 1.3, 1.0), (11.7, 1.2, 1.2, 0.95), (10.5, 2.8, 1.1, 0.9), (9.0, 4.2, 1.0, 0.85))


def foot(q, left):
    """How deep a bare foot has pressed at places `q` (along the foot, across it), 0 to 1; toes at +along."""
    # A LITTLE LARGER THAN LIFE, 29 cm: the game's camera is 8 m away. Heel, narrow outer edge and ball are one piece; the toes stand apart.
    u, v = q[..., 0] / 1.1, q[..., 1] * np.where(left, 1.0, -1.0) / 1.1
    outer, inner, deep = (np.interp(u, SOLE[:, 0], SOLE[:, k]) for k in (1, 2, 3))
    out = deep * np.clip(np.minimum(outer - v, v - inner) / 0.9, 0, 1) * ((u > -13) & (u < 8.8))
    for a, b, long, wide in TOES:
        out = np.maximum(out, 0.9 * np.clip(2.2 - 2.0 * np.sqrt(((u - a) / long) ** 2 + ((v - b) / wide) ** 2), 0, 1))
    return out


def hand(q, left):
    """The same for a hand that has pulled somebody out: palm, thumb and four fingers, slid back a little; fingers at +along."""
    u, v = q[..., 0] / 1.15, q[..., 1] * np.where(left, 1.0, -1.0) / 1.15
    out = np.clip(1.8 - 1.7 * np.sqrt((np.maximum(np.abs(u + 4) - 4, 0) / 4.6) ** 2 + (v / 4.6) ** 2), 0, 1)
    for a, b, turn, long in ((0.5, -4.2, -0.85, 6.0), (3.8, -2.9, -0.22, 8.4), (4.4, -0.9, -0.05, 9.4), (4.0, 1.2, 0.10, 8.8), (3.2, 3.1, 0.28, 7.0)):
        along, across = (u - a) * np.cos(turn) + (v - b) * np.sin(turn), -(u - a) * np.sin(turn) + (v - b) * np.cos(turn)
        off = np.hypot(np.maximum(np.maximum(-along, along - long), 0), across)
        out = np.maximum(out, 0.9 * np.clip((1.25 - off) / 0.6, 0, 1))
    return out


def dragged(q):
    """Where a foot was not lifted: a shallow groove behind the heel."""
    u, v = q[..., 0], q[..., 1]
    return 0.42 * np.clip((3.0 - np.abs(v)) / 1.5, 0, 1) * np.clip((u + 44) / 14, 0, 1) * np.clip((-11 - u) / 3, 0, 1)


#: What a row of prints is: a right and a left foot, a right and a left hand, and feet with a drag mark behind them
RIGHT, LEFT, HAND_RIGHT, HAND_LEFT, DRAG_RIGHT, DRAG_LEFT = range(6)


def walk(line, rng, lame=0.0, aside=0.0, stride=0.66):
    """Bare feet along a line of points (metres), in the line's own direction, left and right in turn: rows of x, y, angle, kind."""
    line = np.asarray(line, float)
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    s = np.arange(0.35, far[-1], stride)
    if len(s) < 2:
        return np.zeros((0, 4))
    s = s + rng.normal(0, 0.03, len(s))
    p = np.stack([np.interp(s, far, line[:, i]) for i in (0, 1)], 1)
    ahead = np.stack([np.interp(s + 0.35, far, line[:, i]) - np.interp(s - 0.35, far, line[:, i]) for i in (0, 1)], 1)
    ahead /= np.maximum(np.linalg.norm(ahead, axis=1, keepdims=True), 1e-6)
    beside = np.stack((-ahead[:, 1], ahead[:, 0]), 1)
    left = np.arange(len(s)) % 2 == 0
    # The way to the lane on the road is made over the first four metres.
    sway = aside * np.clip((s - 4) / 4, 0, 1) + 0.10 * np.sin(s / 4.1 + aside * 9) + np.where(left, 0.09, -0.09) + rng.normal(0, 0.012, len(s))
    p = p + beside * sway[:, None]
    # ONE FOOT DRAGS on those who are lame, and always the same.
    drag = (left == (lame > 0)) & (rng.random(len(s)) < abs(lame))
    return np.c_[p, np.arctan2(ahead[:, 1], ahead[:, 0]) + np.where(left, 0.10, -0.10) + rng.normal(0, 0.05, len(s)), np.where(drag, DRAG_RIGHT, RIGHT) + left]


def mark_quads(prints):
    """Every print (x, y in metres, angle, kind) as a mark of two triangles: its four corners in cm on level ground, and their places on `print_picture`."""
    kind = np.rint(prints[:, 3]).astype(int)
    box = np.array([MARKS["hand"] if k in (HAND_LEFT, HAND_RIGHT) else MARKS["drag"] if k in (DRAG_LEFT, DRAG_RIGHT) else MARKS["foot"] for k in kind], float).reshape(-1, 4)
    row = np.where(kind >= DRAG_RIGHT, 1, np.where(kind >= HAND_RIGHT, 2, 0))
    mirror = np.where(kind % 2 == 1, 1.0, -1.0)
    ahead = np.stack((np.cos(prints[:, 2]), np.sin(prints[:, 2])), -1)
    beside = np.stack((-ahead[:, 1], ahead[:, 0]), -1)
    corners, places = [], []
    for a, b in ((0, 2), (1, 2), (1, 3), (0, 3)):
        corners.append(prints[:, :2] * 100 + box[:, a, None] * ahead + box[:, b, None] * beside)
        places.append(np.c_[(box[:, a] - MARK_BOX[0]) / (MARK_BOX[1] - MARK_BOX[0]), (row + (mirror * box[:, b] - MARK_BOX[2]) / (MARK_BOX[3] - MARK_BOX[2])) / 3])
    return np.stack(corners, 1), np.stack(places, 1)


def footprints(village, road):
    """Few tracks, each to be read by itself: from the rim of an open grave, where two hands have pulled, to the road, and five of them down it to the city."""
    rng = np.random.default_rng(village.seed + 31)
    c = np.array((np.cos(village.CITY), np.sin(village.CITY)))
    down, side = road[::-1], np.array((-c[1], c[0]))
    lanes, tracks, taken = [-1.15, 0.62, -0.42, 1.25, 0.10], [], {}
    opened = [g for g in village.graves if g[2] == 1]
    # THE NEAREST TO THE ROAD FIRST, the front rank before the others.
    away = [abs(((np.array(g[:2]) - down[np.argmin(np.linalg.norm(down - g[:2], axis=1))]) @ side)) for g in opened]
    for k in np.lexsort((away, [round((g[1] - 44.3) / 3.1) for g in opened])):
        p, rank = np.array(opened[k][:2]), round((opened[k][1] - 44.3) / 3.1)
        start = p + c * 2.30
        joins = int(np.argmin(np.abs((down - start) @ c)))
        way = np.sign((down[joins] - start) @ side)
        # EACH ITS OWN WAY to the road: before the front rank there is room for four on a side, between two ranks for one.
        place = taken.get((rank, way), 0)
        if away[k] > 19 or place >= (4 if rank == 0 else 1):
            continue
        taken[rank, way] = place + 1
        free = start + c * (0.55 + 0.62 * place if rank == 0 else 0.42)
        reach = (down[joins] - free) @ side
        line = [start, start + c * 0.3 + side * 0.10 * way, free + side * 0.8 * way] + [free + side * reach * f for f in (0.45, 0.75)]
        goes = rank < 2 and bool(lanes) and place % 2 == 0
        aside = lanes.pop(0) if goes else rng.uniform(-0.4, 0.4)
        line += list(down[joins + 3 :: 3]) if goes else [down[joins + 3]]
        line = spline(np.array(line), 80 + 6 * len(line))
        tracks.append(walk(line, rng, rng.choice((0, 0.75, -0.75), p=(0.5, 0.25, 0.25)), aside, rng.uniform(0.61, 0.70)))
        outward = np.arctan2(c[1], c[0])
        hands = [(*(start + side * s * rng.uniform(0.24, 0.32) + c * rng.uniform(0.02, 0.10)), outward + s * rng.uniform(-0.1, 0.3), kind) for s, kind in ((1, HAND_LEFT), (-1, HAND_RIGHT))]
        tracks.append(np.array(hands))
    # WHO WALKED LATER trod on nobody's print: two on one place read as neither.
    out = []
    for track in tracks:
        if out and len(track):
            before = np.vstack(out)[:, :2]
            track = track[np.linalg.norm(track[:, None, :2] - before[None], axis=-1).min(1) > 0.30]
        out.append(track)
    return np.vstack(out)


def pressed(village, sub, prints, first, last):
    """The prints as one grid over the cells `first` to `last`, with `sub` points to a step of the ground: how deep, 0 to 1, and the earth pushed up around them."""
    s = village.step / sub
    grid = np.zeros((last - first) * sub + 2, np.float32)
    n = int(46 / s)
    i, j = np.meshgrid(np.arange(-n, n + 1), np.arange(-n, n + 1), indexing="ij")
    for x, y, angle, left in prints:  # `left`: what it is, RIGHT to DRAG_LEFT
        a = (np.array((x, y)) - village.low) * 100 / s - first * sub
        k = np.round(a).astype(int)
        if k.min() < n + 1 or k[0] > grid.shape[0] - n - 2 or k[1] > grid.shape[1] - n - 2:
            continue
        q = np.stack(((i + k[0] - a[0]) * s, (j + k[1] - a[1]) * s), -1)
        turned = np.stack((q[..., 0] * np.cos(angle) + q[..., 1] * np.sin(angle), -q[..., 0] * np.sin(angle) + q[..., 1] * np.cos(angle)), -1)
        kind = int(round(left))
        press = (hand if kind in (HAND_LEFT, HAND_RIGHT) else foot)(turned, kind % 2 == 1)
        if kind in (DRAG_LEFT, DRAG_RIGHT):
            press = np.maximum(press, dragged(turned))
        ring = 0.24 * np.exp(-(((np.sqrt((turned[..., 0] / 17.5) ** 2 + (turned[..., 1] / 8.0) ** 2) - 1) / 0.22) ** 2))
        part = grid[k[0] - n : k[0] + n + 1, k[1] - n : k[1] + n + 1]
        part[...] = np.where(press > 0.05, np.maximum(np.maximum(part, 0), press), part - ring * (part <= 0))
    return grid


# bones ---------------------------------------------------------------------------------------------------------------------------------


def light_bones():
    """A thigh bone of 96 triangles and a skull of 192 with three dark hollows, made by formula for the game: no file is read for them.

    The thigh bone lies along x and is 46.6 cm long like the sample's; the skull stands on z = 0 and looks towards -y, 14 cm wide, 20 deep, 21 high.
    """
    shaft, rng = Heap(), np.random.default_rng(5)
    # Two knuckles at the knee, a bowed shaft, and the ball on its neck to one side: without them a stack of these reads as firewood.
    line = np.array([(-23.3, 0.0, 0), (-20.6, 0.0, 0), (-16.0, 0.4, 0), (-5.0, 1.4, 0), (8.0, 1.3, 0), (16.5, 0.2, 0), (19.8, -2.0, 0), (22.6, -3.9, 0)])
    tube(shaft, "bone", rng, line, np.array((2.2, 3.6, 1.9, 1.45, 1.5, 2.1, 2.3, 2.5)), 12)
    femur, faces, _ = shaft.all()
    unit, sides = CUBES[4]
    way = unit / np.linalg.norm(unit, axis=1, keepdims=True)
    head = way * (7.1, 10.0, 10.7) + (0, 0, 10.7)
    low = np.clip((11.5 - head[:, 2]) / 9.0, 0, 1)
    # THE FACE is narrower than the brain case and ends higher at the back than at the teeth.
    head[:, 0] *= 1 - 0.34 * low
    head[:, 1] -= 2.2 * low * (head[:, 1] > 0)
    head[:, 2] += 5.5 * low * np.clip(head[:, 1] / 8.0, 0, 1)
    hollows = np.array([[(s * 1.3, -9.9, 9.6), (s * 5.2, -9.4, 9.2), (s * 5.4, -9.6, 12.6), (s * 1.6, -10.2, 12.8)][:: int(s)] for s in (1, -1)] + [[(-1.2, -9.6, 5.4), (1.2, -9.6, 5.4), (0.5, -10.4, 8.4), (-0.5, -10.4, 8.4)]], float)
    return (femur.astype(float), faces), (head, sides), (hollows.reshape(-1, 3), np.arange(12).reshape(3, 4))


class Bones:
    def __init__(self, path):
        if LIGHT[0]:
            (femur, faces), self.skull, self.hollows = light_bones()
            self.femur, self.stacked = (femur * (1.0, 1.15, 1.15), faces), (femur * (1.0, 1.9, 1.9), faces)
            # A BONE UNDER OTHERS shows its two ends only: its shaft, the middle three of its seven rings of faces, is left out.
            self.stub = self.stacked[0], np.vstack((faces[:12], faces[30:]))
            return
        kept = np.load(path)
        self.femur = kept["leg_femur|corners"].astype(float), kept["leg_femur|faces"]
        p = self.femur[0] - self.femur[0].mean(0)
        # ALONG its own longest way: x.
        way = np.linalg.svd(p, full_matrices=False)[2]
        way[2] = np.cross(way[0], way[1])
        self.femur = p @ way.T * (1.0, 1.15, 1.15), self.femur[1]
        # TWICE AS THICK as a man's, or a stack of them looks like twigs from the game's camera.
        self.stacked = p @ way.T * (1.0, 1.9, 1.9), self.femur[1]
        corners, faces, count = [], [], 0
        for k in range(32):
            c, f = kept[f"skull_{k:02}|corners"].astype(float), kept[f"skull_{k:02}|faces"]
            if len(f):
                corners.append(c)
                faces.append(f + count)
                count += len(c)
        c = np.vstack(corners)
        self.skull = c - (0, c[:, 1].mean(), c[:, 2].min()), np.vstack(faces)

    def put(self, heap, which, rng, places, turn):
        p, faces = getattr(self, which)
        places = np.atleast_2d(np.asarray(places, float))
        heap.add(which, np.einsum("nij,vj->nvi", turn, p) + places[:, None], faces, rng.random(len(places)))


def femur_stack(village, x, y, angle, wide=200.0, high=92.0):
    """Thigh bones laid like firewood, all one way, their round ends to whoever comes: a low pile before a high one, a few skulls in it, the top slipped."""
    rng, heap, own = village.rng, village.heap("bone"), flat_turn(angle)
    foot_ = village.at(x, y, 6)
    for u in (-wide / 2 - 9, wide / 2 + 9):
        for v, up in ((-46, high * 0.62), (24, high + 24)):
            beam(village.heap("wood"), rng, foot_ + own @ (u, v, -30), foot_ + own @ (u * 1.04, v, up), 9, name="stake")
    for v in (-50, 26):
        beam(village.heap("wood"), rng, foot_ + own @ (-wide / 2, v, -2), foot_ + own @ (wide / 2, v, -2), 8, name="sleeper")
    places, angles, tips, heads, under = [], [], [], [], []
    for middle, top in ((-36, high * 0.45), (14, high)):
        rows = int(top / 10.4)
        for row in range(rows):
            u = np.arange(-wide / 2 + 6 + 6.2 * (row % 2), wide / 2 - 3, 12.6)
            u = u + rng.normal(0, 0.7, len(u))
            last = row == rows - 1
            if last:
                # THE TOP HAS SLIPPED: gaps, and what is left lies askew.
                u = u[(rng.random(len(u)) < 0.55) & (u < wide * 0.28)]
            up = np.full(len(u), 6 + 10.4 * row) + rng.normal(0, 0.6, len(u))
            skull = rng.random(len(u)) < (0.05 if row else 0)
            heads.append(np.c_[u, np.full(len(u), middle - 15.0), up - 6][skull])
            keep = ~skull
            places.append(np.c_[u, middle + rng.normal(0, 1.6, len(u)), up][keep])
            angles.append((np.where(rng.random(len(u)) < 0.5, 0, np.pi) + np.pi / 2 + rng.normal(0, 0.28 if last else 0.035, len(u)))[keep])
            tips.append(rng.normal(0, 0.09 if last else 0.02, len(u))[keep])
            under.append(np.full(int(keep.sum()), LIGHT[0] and row < rows - 2))
    p, a, tip, low = np.vstack(places), np.concatenate(angles), np.concatenate(tips), np.concatenate(under)
    each = own @ turns(rng.uniform(0, 6, len(p)), tip, a)
    for which, part in (("stacked", ~low), ("stub", low)):
        if part.any():
            village.bones.put(heap, which, rng, foot_ + p[part] @ own.T, each[part])
    h = np.vstack((*heads, [(-wide * 0.30, -36, high * 0.45 - 3), (wide * 0.12, 8, high - 1), (wide * 0.34, 10, high - 9)]))
    skulls(village, foot_ + h @ own.T, angle - np.pi / 2)
    # What has slid down lies before it, still nearly the same way.
    n = 8
    q = own @ np.c_[rng.uniform(wide * 0.05, wide * 0.55, n), rng.uniform(-125, -80, n), np.zeros(n)].T
    p = np.array([village.at(x + a / 100, y + b / 100, 4.5) for a, b in q[:2].T])
    village.bones.put(heap, "stacked", rng, p, own @ turns(rng.uniform(0, 6, n), rng.normal(0, 0.05, n), np.pi / 2 + rng.normal(0, 0.6, n)))


def skulls(village, places, face):
    rng = village.rng
    n = len(places)
    turn = turns(rng.normal(-0.16, 0.07, n), rng.normal(0, 0.08, n), np.full(n, face + np.pi / 2) + rng.normal(0, 0.16, n))
    village.bones.put(village.heap("bone"), "skull", rng, places, turn)
    if LIGHT[0]:
        village.bones.put(village.heap("dark"), "hollows", rng, places, turn)


# cracks in stones -----------------------------------------------------------------------------------------------------------------------

#: The stones that may be cracked, and the direction through each (None: the one in which all of them are equally thick)
CRACKED = {"wall stone": None, "step": 2, "flag": 2, "gravestone": 1}


class Stones(Heap):
    """Stones of which about every eighth has a crack: one or two lines that start at one of its edges. See `crack_lines` in the surfaces."""

    def __init__(self, seed=0, share=0.125):
        super().__init__()
        self.crack, self.dice, self.share, self.frame, self.cracked = [], np.random.default_rng(4300 + seed), share, np.eye(3), 0

    def add(self, name, corners, faces, tone, grain=None, own=None, long=None):
        super().add(name, corners, faces, tone, grain, own, long)
        p = np.asarray(corners, float)
        p = (p[None] if p.ndim == 2 else p) @ self.frame
        out = np.zeros(p.shape, np.float32)
        out[..., 0], out[..., 1], out[..., 2] = 1e3, -1, 1e3
        if name in CRACKED and len(p):
            low, long = p.min(1), np.ptp(p, axis=1)
            through = CRACKED[name] if CRACKED[name] is not None else int(np.argmin(long[:, :2].std(0) if len(p) > 1 else long[0, :2]))
            a, b = (k for k in range(3) if k != through)
            some = self.dice.permutation(len(p))[: round(len(p) * self.share)] if len(p) > 11 else np.flatnonzero(self.dice.random(len(p)) < self.share)
            for i in some:
                out[i] = self.lines(p[i][:, (a, b)] - low[i, [a, b]], long[i, [a, b]])
                self.cracked += 1
        self.crack.append(out.reshape(-1, 3))

    def lines(self, p, size):
        dice = self.dice
        # A LONG EDGE cracks sooner than a short one.
        edge = int(dice.random() > size[0] / size.sum())
        start = np.zeros(2)
        start[edge] = size[edge] * dice.uniform(0.22, 0.78)
        side = -1.0 if dice.random() < 0.5 else 1.0
        start[1 - edge] = 0.0 if side > 0 else size[1 - edge]
        far = size[1 - edge] * dice.uniform(0.45, 1.05)
        out = np.full((len(p), 3), 1e3)
        lean, aside = dice.uniform(-0.5, 0.5), 1 if start[edge] < size[edge] / 2 else -1
        for k in range(1 + int(dice.random() < 0.35)):
            way = np.zeros(2)
            way[edge], way[1 - edge] = np.sin(lean), side * np.cos(lean)
            away = p - start
            out[:, 2 * k] = away @ (-way[1], way[0])
            if k == 0:
                out[:, 1] = 1 - away @ way / far
            # A SECOND ONE leads away from the first.
            start[edge] += size[edge] * dice.uniform(0.14, 0.26) * aside
            lean += aside * dice.uniform(0.05, 0.4)
        return out


# the chapel's walls ---------------------------------------------------------------------------------------------------------------------

#: How far from its edge a hewn stone has its rows of points, in cm, and at most which share of its half size
ROWS = {2: ((0, 1e3), (0, 1)), 6: ((0, 2.0, 7.0, 1e3), (0, 0.20, 0.55, 1)), 12: ((0, 1.3, 3.0, 5.6, 10.0, 17.0, 1e3), (0, 0.10, 0.22, 0.38, 0.56, 0.78, 1))}


def hewn(heap, name, rng, middle, half, turn, k=6):
    """Stones cut by hand: flat faces, and edges broken off in flat pieces, here a finger deep and there not at all."""
    n = len(middle)
    if LIGHT[0]:
        k = 2
    unit, faces = CUBES[k]
    row = np.rint((1 - np.abs(unit)) * k / 2).astype(int)
    cm, share = (np.array(v, float) for v in ROWS[k])
    p = np.sign(unit)[None] * (half[:, None] - np.minimum(cm[row][None], share[row][None] * half[:, None]))
    seed = p + rng.uniform(-5e3, 5e3, (n, 1, 3))
    # FACES are dressed, not smooth.
    out = np.abs(np.abs(p) - half[:, None]) < 1e-6
    rough = 0.55 * noise(seed, 9.0, 3) + 0.75 * noise(seed, 26.0, 4)
    chip = 0.5 + 5.0 * np.clip(1.9 * noise(seed, 10.0, 5) - 0.30, 0, 1) + 5.5 * np.clip(1.9 * noise(seed, 31.0, 6) - 0.45, 0, 1)
    chip = np.minimum(chip, 0.55 * half.min(1)[:, None])
    way = np.where(p < 0, -1.0, 1.0)
    for a, b in ((0, 1), (1, 2), (0, 2)):
        left = half[:, None] - np.abs(p)
        cut = np.clip(chip - left[..., a] - left[..., b], 0, None) / 2
        p[..., a] -= way[..., a] * cut
        p[..., b] -= way[..., b] * cut
    p -= way * out * (rough[..., None] + 0.3)
    # NO SIDE IS QUITE STRAIGHT.
    tip = rng.normal(0, 0.022, (n, 2, 1))
    p[..., 0] *= 1 + tip[:, 0] * p[..., 2] / half[:, None, 2]
    p[..., 2] += tip[:, 1] * p[..., 0]
    heap.add(name, p @ np.swapaxes(turn, 1, 2) + middle[:, None], faces, rng.random(n))


def courses(rng, long, high, top, skip):
    """The stones of one wall: (left, right, lower, upper) in cm. Four heights of course, thin ones among them, and stones from a hand to a metre long."""
    out, z, last = [], 0.0, 0
    while z < (top if callable(high) else high):
        # NEVER THE SAME HEIGHT TWICE, but a thin course may lie on a thin one.
        kind = rng.choice([k for k in range(4) if k != last or k == 0], p=None)
        last, h = kind, rng.uniform(*((9, 14), (18, 24), (27, 34), (38, 47))[kind])
        s, end = -35.0 + rng.normal(0, 1.2), long + 35.0 + rng.normal(0, 1.2)
        while s < end - 1:
            w = rng.uniform(*((20, 34), (38, 58), (62, 104))[rng.choice(3, p=(0.28, 0.44, 0.28))]) * (1.15 if kind == 0 else 1.0)
            w = end - s if end - s - w < 18 else w
            m = min(max(s + w / 2, 0), long)
            limit = high(m) if callable(high) else high
            if z + h * 0.6 < limit and not any(u0 < m < u1 and z + h / 2 < z1 - 0.9 * abs(m - (u0 + u1) / 2) for u0, u1, z1 in skip):
                if kind == 3 and w < 60 and rng.random() < 0.45:
                    # TWO SMALL ONES where no large one was at hand.
                    part = z + h * rng.uniform(0.36, 0.62)
                    out += [(s, s + w, z, part), (s, s + w, part, z + h)]
                else:
                    out.append((s, s + w, z, z + h))
            s += w
        z += h
    return np.array(out)


def masonry(stone, mortar, rng, a, b, high, top, skip=(), fine=False):
    """One wall of hewn stones from `a` to `b` with old mortar 2 to 3 cm behind their faces, crumbled out in places."""
    long = np.linalg.norm(b - a)
    way = (b - a) / long
    turn = np.array(((way[0], -way[1], 0), (way[1], way[0], 0), (0, 0, 1.0)))
    foot = np.r_[a, 0.0]
    s0, s1, z0, z1 = courses(rng, long, high, top, skip).T
    n = len(s0)
    joint = rng.uniform(0.7, 1.7, (4, n))
    s0_, s1_, z0_, z1_ = s0 + joint[0], s1 - joint[1], z0 + joint[2], z1 - joint[3]
    middle = np.c_[(s0_ + s1_) / 2, np.zeros(n), (z0_ + z1_) / 2]
    half = np.c_[(s1_ - s0_) / 2, 35.5 + rng.uniform(-1.0, 1.4, n), (z1_ - z0_) / 2]
    each = turns(rng.normal(0, 0.006, n), rng.normal(0, 0.006, n), rng.normal(0, 0.006, n))
    if LIGHT[0]:
        # LIGHT: every stone a box without the face it lies on, 10 triangles, or 8 where stones of the next course lie on all of it;
        # and the mortar behind it the two faces of another, which the joints show. The joints between the stones stay real.
        above = np.abs(z0[None] - z1[:, None]) < 3.0
        covered = (np.clip(np.minimum(s1[None], s1[:, None]) - np.maximum(s0[None], s0[:, None]), 0, None) * above).sum(1) >= 0.97 * (s1 - s0)
        for under in (False, True):
            blocks(stone, "wall stone", rng, foot + middle[covered == under] @ turn.T, half[covered == under], (turn @ each)[covered == under], 1.0, 0.8, 1, no_bottom=True, no_top=under)
        blocks(mortar, "core", rng, foot + np.c_[middle[:, 0], np.zeros(n), (z0 + z1) / 2] @ turn.T, np.c_[half[:, 0] + 1.5, np.full(n, 30.0), (z1 - z0) / 2 + 1.5], np.repeat(turn[None], n, 0), 0, 0, 1, keep=(1,))
        return
    hewn(stone, "wall stone", rng, foot + middle @ turn.T, half, turn @ each, 12 if fine else 6)
    # THE CORE: mortar in the depth of the wall, which one sees between the stones beside a door.
    core = np.c_[half[:, 0] - 2.4, np.full(n, 23.0), (z1 - z0) / 2]
    blocks(mortar, "core", rng, foot + np.c_[middle[:, 0], np.zeros(n), (z0 + z1) / 2] @ turn.T, core, np.repeat(turn[None], n, 0), 0, 0, 1)
    step = 2.6 if fine else 5.0
    low, wide, tall = s0.min() - step, int((s1.max() - s0.min()) / step) + 3, int(z1.max() / step) + 3
    there = np.zeros((wide - 1, tall - 1), bool)
    for u0, u1, v0, v1 in zip(s0, s1, z0, z1, strict=True):
        there[int(np.ceil((u0 + 0.6 - low) / step)):int((u1 - 0.6 - low) / step), int(np.ceil((v0 + 0.4) / step)):max(int((v1 - 0.4) / step), 0)] = True
    # A JOINT IS WALL TOO when there is a stone on both sides of it.
    for axis in (0, 1):
        for reach in (1, 2):
            before, after = np.zeros_like(there), np.zeros_like(there)
            cut = [slice(None)] * 2
            ahead = list(cut)
            cut[axis], ahead[axis] = slice(reach, None), slice(None, -reach)
            before[tuple(cut)] = there[tuple(ahead)]
            after[tuple(ahead)] = there[tuple(cut)]
            there = there | (before & after)
    u, v = np.meshgrid(low + step * np.arange(wide), step * np.arange(tall), indexing="ij")
    number = np.arange(wide * tall).reshape(wide, tall)
    f = np.stack((number[:-1, :-1], number[1:, :-1], number[1:, 1:], number[:-1, 1:]), -1)[there]
    for side in (-1, 1):
        flat = np.c_[u.ravel(), np.full(u.size, 900.0 * side + 13 * abs(a[0])), v.ravel()]
        gone = smooth((noise(flat, 52.0, 21) - 0.22) / 0.16) * (0.6 + 0.4 * noise(flat, 9.0, 22))
        deep = 33.0 + 0.7 * noise(flat, 8.0, 23) + 0.7 * noise(flat, 30.0, 24) - 8.0 * np.clip(gone, 0, 1)
        used, new = np.unique(f, return_inverse=True)
        p = np.c_[u.ravel(), side * deep, v.ravel()][used]
        g = new.reshape(f.shape)
        mortar.add("mortar", foot + p @ turn.T, g if side < 0 else g[:, ::-1], rng.random())


# the edge of the land ------------------------------------------------------------------------------------------------------------------


def dry_wall(village, line, high=78.0, broken=0.55, name="field stone"):
    """A low wall of field stones without mortar, fallen in here and there; answers its top as rows of x, y, z."""
    rng, heap = village.rng, village.heap("stone")
    line = np.asarray(line, float)
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    if far[-1] < 1:
        return np.zeros((0, 3))
    where = lambda s: np.stack([np.interp(s, far, line[:, i]) for i in (0, 1)], -1)  # noqa: E731
    shift, z, tops = rng.uniform(0, 1e4), 0.0, []
    top = lambda s: high * np.clip(1.06 - broken * np.clip(1.9 * noise(np.stack((s * 100, 0 * s + shift, 0 * s), -1), 420, 3) + 0.15, 0, 1.4), 0.10, 1.1)  # noqa: E731
    middle, half, angle = [], [], []
    while z < high:
        h = rng.uniform(13, 20)
        s = np.cumsum(rng.uniform(0.26, 0.60, int(far[-1] / 0.36) + 4)) - 0.4
        w = np.diff(s)
        m = (s[:-1] + s[1:]) / 2
        keep = (m > 0) & (m < far[-1]) & (z + h * 0.55 < top(m))
        m, w = m[keep], w[keep]
        ahead = where(np.minimum(m + 0.2, far[-1])) - where(np.maximum(m - 0.2, 0))
        for side in (-1, 1):
            a = np.arctan2(ahead[:, 1], ahead[:, 0])
            q = where(m) + np.stack((-np.sin(a), np.cos(a)), -1) * side * (0.155 - 0.05 * z / high)
            middle.append(np.c_[q * 100, village.z(q) + z + h / 2 - 5])
            half.append(np.c_[w * 50 - 0.9, rng.uniform(13, 18, len(m)), np.full(len(m), h / 2 - 0.5) * rng.uniform(0.88, 1.04, len(m))])
            angle.append(a + rng.normal(0, 0.05, len(m)))
        z += h
        tops.append(np.c_[where(m) * 100, village.z(where(m)) + z - 5, m])
    middle, half, angle = np.vstack(middle), np.vstack(half), np.concatenate(angle)
    n = len(middle)
    if n:
        blocks(heap, name, rng, middle, half, turns(rng.normal(0, 0.045, n), rng.normal(0, 0.05, n), angle), 4.5, 3.2, 4)
    # WHAT HAS FALLEN lies on both sides of the gaps.
    s = rng.uniform(0, far[-1], int(far[-1] * 9))
    s = s[rng.random(len(s)) < np.clip(1.15 - top(s) / high, 0, 1)]
    if len(s):
        q = where(s) + rng.normal(0, 0.55, (len(s), 2))
        size = rng.uniform(9, 20, len(s))
        rocks(heap, "fallen stone", rng, np.c_[q * 100, village.z(q) + size * 0.25], size, 4, 0.7, 11)
    highest = {}
    for x, y, up, m in np.vstack(tops):
        k = int(m / 0.3)
        if k not in highest or up > highest[k][2]:
            highest[k] = (x, y, up)
    return np.array([highest[k] for k in sorted(highest)])


def thorns(village, line, high=135.0):
    """A hedge of dead thorn: long canes that bend over one another, each with short stiff spikes."""
    rng, heap = village.rng, village.heap("thorn")
    line = np.asarray(line, float)
    far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    for s in np.sort(rng.uniform(0, far[-1], int(far[-1] * 13))):
        p = np.array([np.interp(s, far, line[:, i]) for i in (0, 1)]) + rng.normal(0, 0.26, 2)
        foot_ = village.at(*p, -6)
        a, long, up = rng.uniform(0, 2 * np.pi), rng.uniform(70, 210), high * rng.uniform(0.45, 1.15)
        t = np.linspace(0, 1, 8)[:, None]
        bent = np.array((np.cos(a), np.sin(a), 0.0))
        cane = foot_ + bent * long * t**1.35 + np.array((0, 0, 1.0)) * up * np.sin(np.pi * (0.06 + 0.80 * t)) * 1.05 + np.cumsum(rng.normal(0, 2.6, (8, 3)), 0) * t
        r = rng.uniform(0.9, 2.0)
        tube(heap, "cane", rng, cane, r * (1 - 0.75 * t[:, 0]), 4)
        for k in range(1, 7):
            for _ in range(2):
                way = rng.normal(0, 1, 3)
                way /= np.linalg.norm(way)
                b = cane[k] + (cane[k + 1] - cane[k]) * rng.random()
                tube(heap, "thorn", rng, np.array((b, b + way * rng.uniform(5, 15), b + way * rng.uniform(16, 34) + rng.normal(0, 3, 3))), np.array((r * 0.42, r * 0.26, 0.10)), 4)


def edge(village, gates):
    """Round the whole land, 1.3 m inside where it ends: a broken wall and thorn by turns, and between them the bare drop, whose brink one sees."""
    a = np.radians(np.arange(0, 361, 1.0))
    way = np.stack((np.cos(a), np.sin(a)), -1)
    r = np.arange(22, 110, 0.25)
    rim = village.rim(np.array((1.0, 33.0)) + r[None, :, None] * way[:, None])
    at = r[len(r) - 1 - np.argmax((rim > 1.5)[:, ::-1], axis=1)]
    p = np.array((1.0, 33.0)) + way * at[:, None]
    ok = np.ones(len(p), bool)
    for x, y, wide in gates:
        ok &= np.linalg.norm(p - (x, y), axis=1) > wide
    ok &= village.near_house(p) > 0.8
    rng, start = village.rng, 0
    kinds = ("wall", "thorn", "wall", "bare", "thorn", "wall", "thorn", "bare")
    k = 0
    while start < len(p) - 3:
        long = int(rng.uniform(17, 31))
        piece = [i for i in range(start, min(start + long + 1, len(p)))]
        kind = kinds[k % len(kinds)]
        runs, now = [], []
        for i in piece:
            if ok[i]:
                now.append(i)
            elif now:
                runs.append(now)
                now = []
        for run in [*runs, now]:
            if len(run) > 3 and kind != "bare":
                (dry_wall if kind == "wall" else thorns)(village, p[run])
        start, k = start + (long if kind != "bare" else long // 2), k + 1


# cloth, bell, tools --------------------------------------------------------------------------------------------------------------------


def hung(village, a, b, drop, n=90):
    """Grave linen thrown over a line from `a` to `b`: it hangs in folds, torn at its lower edge."""
    rng, heap = village.rng, village.heap("linen")
    a, b = np.asarray(a, float), np.asarray(b, float)
    way = b - a
    long = np.linalg.norm(way)
    out = np.cross(way / long, (0, 0, 1.0))
    if LIGHT[0]:
        # A FOLD NEEDS A POINT EVERY 4.5 cm AND NO MORE: the sample gave a rag of 40 cm as many points as a sheet of 3 m.
        n = int(np.clip(long / 4.5, 8, n))
    m = max(int(n * drop / long), 6 if LIGHT[0] else 12)
    u, v = np.meshgrid(np.linspace(0, 1, n), np.linspace(-0.10, 1, m), indexing="ij")
    flat = np.stack((u * long, v * drop, 0 * u), -1).reshape(-1, 3) + (rng.uniform(0, 9e3), 0, 0)
    fold = noise(flat * (1, 0.18, 1), 17, 4).reshape(u.shape) * 9 + noise(flat * (1, 0.3, 1), 7, 5).reshape(u.shape) * 2.5
    fold = fold * np.clip(0.25 + v, 0, 1) + 5 * np.sign(v) * np.minimum(np.abs(v) * 8, 1)
    lower = 1 - 0.13 * np.abs(noise(flat * (1, 0, 1), 24, 6)).reshape(u.shape) - 0.05 * np.abs(noise(flat * (1, 0, 1), 5, 7)).reshape(u.shape)
    z = -np.abs(v) * lower * drop - 7 * np.sin(np.pi * u) * (1 - 0.3 * v)
    p = a + u[..., None] * way + fold[..., None] * out + z[..., None] * np.array((0, 0, 1.0))
    torn = noise(flat, 15, 8).reshape(u.shape) + 0.5 * noise(flat, 5, 9).reshape(u.shape) + 0.5 * np.clip((v - 0.75) / 0.25, 0, 1)
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    faces = np.stack((i, i + m, i + m + 1, i + 1), 1)
    faces = faces[(torn.ravel()[faces] < 0.86).all(1)]
    heap.add("linen", p.reshape(-1, 3), faces, rng.random())


def washing_line(village, a, b):
    """Two forked poles, a rope between them, and grey burial linen over it."""
    rng, wood = village.rng, village.heap("wood")
    a, b = village.at(*a), village.at(*b)
    for p, side in ((a, -1), (b, 1)):
        beam(wood, rng, p - (0, 0, 30), p + (side * 7, 0, 206), 9, name="line pole")
        beam(wood, rng, p + ((b - a) / np.linalg.norm(b - a)) * side * 95 - (0, 0, 10), p + (side * 5, 0, 170), 6, name="stay")
    t = np.linspace(0, 1, 15)[:, None]
    rope = a + (0, 0, 198) + (b - a) * t - np.array((0, 0, 1.0)) * 26 * np.sin(np.pi * t)
    tube(village.heap("rope"), "line", rng, rope, np.full(15, 0.9), 6)
    s = 0.06
    while s < 0.86:
        w = rng.uniform(0.15, 0.27)
        ends = [rope[0] + (rope[-1] - rope[0]) * k - np.array((0, 0, 1.0)) * 26 * np.sin(np.pi * k) for k in (s, min(s + w, 0.95))]
        hung(village, *ends, rng.uniform(110, 165))
        s += w + rng.uniform(0.02, 0.07)


def bell(village, x, y, face):
    """A hand bell on the arm of a post, as high as a hand reaches."""
    rng, own = village.rng, flat_turn(face)
    p = village.at(x, y)
    wood = village.heap("wood")
    beam(wood, rng, p - (0, 0, 40), p + (2, 3, 205), 15, name="bell post")
    beam(wood, rng, p + own @ (-14, 0, 188), p + own @ (66, 0, 190), 10, name="bell arm")
    beam(wood, rng, p + own @ (6, 0, 146), p + own @ (42, 0, 184), 7, name="bell brace")
    t = np.array([(1.2, 0), (6.0, -1), (8.2, -5), (9.0, -13), (10.2, -20), (13.2, -26), (14.2, -28), (12.6, -28.5), (9.5, -22), (8, -10)], float)
    lathe(village.heap("iron"), "bell", rng, t, p + own @ (56, 0, 178), None, 28)
    lathe(village.heap("iron"), "bell crown", rng, [(1.0, 6), (2.6, 5), (2.6, 0), (1.0, -1)], p + own @ (56, 0, 179), None, 12)
    tube(village.heap("rope"), "bell rope", rng, p + np.array(((56, 0, 156), (57, 1, 120), (55, 3, 84), (57, 2, 58)), float) @ own.T, np.array((0.8, 0.8, 0.8, 1.8)), 6)


def spade(village, p, angle, lean=0.22):
    """Stuck in the earth: ash shaft with a cross grip, an iron blade half in the ground."""
    rng = village.rng
    turn = flat_turn(angle) @ turns(np.array([lean]), np.array([rng.normal(0, 0.12)]), np.zeros(1))[0]
    p = np.asarray(p, float)
    tube(village.heap("wood"), "spade shaft", rng, np.array([p + turn @ np.array(q, float) for q in ((0, 0, 14), (0.6, 0, 50), (0, 0, 104))]), np.array((1.9, 1.7, 1.6)), 8)
    tube(village.heap("wood"), "spade grip", rng, np.array([p + turn @ np.array(q, float) for q in ((-7, 0, 105), (0, 0, 106), (7, 0, 105))]), np.array((1.5, 1.7, 1.5)), 8)
    blocks(village.heap("iron"), "spade blade", rng, p + turn @ (0, 0, 4), (9.5, 0.7, 16), turn[None], 0.6, 0.5, 6)


#: length, width and height beside a grown man's: four sizes, the last a child's
SIZES = np.array(((1.0, 1.0, 1.0), (1.12, 1.16, 1.08), (0.86, 0.90, 0.92), (0.56, 0.68, 0.70)))


def a_size(rng):
    return SIZES[rng.choice(4, p=(0.40, 0.18, 0.24, 0.18))] * rng.uniform(0.96, 1.04, 3)


def lid_boards(village, middle, turn, size=(1, 1, 1), nails=True, lost=0.0):
    """Three boards side by side in a coffin's shape, each with its own edge, height and tone, and nails in two rows."""
    rng, heap = village.rng, village.heap("coffin")
    turn = np.asarray(turn).reshape(3, 3)
    along, wide = np.array((-100.0, -38.0, 100.0)) * size[0], np.array((21.0, 35.0, 18.0)) * size[1]
    pins = []
    for k in range(3):
        if rng.random() < lost:
            continue
        a, b, up = -1 + 2 * k / 3, -1 + 2 * (k + 1) / 3, rng.normal(0, 0.55)
        ends = along * (1 + rng.normal(0, 0.012, 3)) + rng.normal(0, 1.2)
        gap = rng.uniform(0.5, 1.2, 2)
        left, right = wide * a + gap[0], wide * b - gap[1]
        rings = []
        for grow, z in ((0.0, -1.7), (0.0, 1.0), (0.8, 1.7)):
            rings.append(np.vstack((np.c_[ends, left + grow, np.full(3, z + up)], np.c_[ends[::-1], right[::-1] - grow, np.full(3, z + up)])))
        p = np.vstack(rings)
        faces = [(r * 6 + i, r * 6 + (i + 1) % 6, r * 6 + (i + 1) % 6 + 6, r * 6 + i + 6) for r in (0, 1) for i in range(6)] + [(12, 13, 16, 17), (13, 14, 15, 16), (5, 4, 1, 0), (4, 3, 2, 1)]
        heap.add("lid board", p @ turn.T + middle, np.array(faces), rng.random(), p * (0.05, 1, 1))
        for u in (-0.93, -0.40, 0.42, 0.93):
            w = np.interp(u * 100 * size[0], along, (left + right) / 2)
            pins.append((u * 98 * size[0] + rng.normal(0, 0.8), w + rng.normal(0, 1.2), 1.9 + up))
    if nails and pins:
        n = len(pins)
        blocks(village.heap("iron"), "nail", rng, np.array(pins) @ turn.T + middle, (0.75, 0.75, 0.35), np.repeat(turn[None], n, 0), 0.2, 0, 2)


def coffin(village, place, turn, lid=0.0, size=None, missing=0.0):
    rng = village.rng
    size = a_size(rng) if size is None else np.asarray(size, float)
    turn = np.asarray(turn).reshape(3, 3)
    high = 37.0 * size[2]
    line = np.array([(-97, -19.5), (-97, 19.5), (-38, 33), (97, 16.5), (97, -16.5), (-38, -33)], float) * size[:2]
    middle, half, angle = [], [], []
    for i in range(6):
        a, b = line[i], line[(i + 1) % 6]
        for row in range(2):
            if rng.random() < missing:
                continue
            lean = 0.955 + 0.045 * row
            middle.append((*((a + b) / 2 * lean), 1.5 + high * (0.25 + 0.5 * row)))
            half.append((np.linalg.norm(b - a) / 2 * lean + 0.4, 1.25, high * 0.25 - rng.uniform(0.25, 0.7)))
            angle.append(np.arctan2(*(b - a)[::-1]))
    n = len(middle)
    if n:
        blocks(village.heap("coffin"), "coffin board", rng, place + np.array(middle) @ turn.T, np.array(half), turn[None] @ turns(rng.normal(0, 0.02, n), rng.normal(0, 0.006, n), np.array(angle)), 0.5, 0.5, 4)
    lid_boards(village, place + turn @ (0, 0, 2.6), turn, size * (0.93, 0.90, 1), nails=False)
    if lid is not None:
        wag = turns(rng.normal(0, 0.012, 1), np.zeros(1), np.array([rng.normal(0, 0.035) + (rng.choice((-1, 1)) * 0.17 if lid else 0)]))[0]
        lid_boards(village, place + turn @ (rng.normal(0, 1.5), lid, high + 3.6), turn @ wag, size, lost=0.12 if lid else 0.04)


def loose_lid(village, middle, turn):
    """A coffin's lid by itself: three boards in the coffin's shape on two battens."""
    rng, heap = village.rng, village.heap("coffin")
    turn = np.asarray(turn).reshape(3, 3)
    lid_boards(village, np.asarray(middle, float), turn)
    for u, w in ((-62, 24), (52, 20)):
        blocks(heap, "lid batten", rng, middle + turn @ (u, 0, 3.2), (4.0, w, 1.6), turn[None], 0.6, 0.5, 4)


def torn_board(heap, rng, k, u0, u1, jag, size, move, up=0.0):
    """One of a lid's three boards from `u0` to `u1`; `jag` says how far its two ends are splintered, in centimetres. `move` places it."""
    along, wide = np.array((-100.0, -38.0, 100.0)) * size[0], np.array((21.0, 35.0, 18.0)) * size[1]
    n = 9
    across = np.linspace(-1 + 2 * k / 3, -1 + 2 * (k + 1) / 3, n)
    ends = [np.full(n, u0) + jag[0] * rng.uniform(0, 1, n), np.full(n, u1) - jag[1] * rng.uniform(0, 1, n)]
    rows = [ends[0], *([np.full(n, along[1])] if u0 + jag[0] < along[1] < u1 - jag[1] else []), ends[1]]
    gap = np.zeros(n)
    gap[0], gap[-1] = 0.5, -0.5
    top = np.array([np.c_[u, np.interp(u, along, wide) * across + gap, np.full(n, 1.6 + up)] for u in rows]).reshape(-1, 3)
    m, r = len(top), len(rows)
    p = np.vstack((top, top - (0, 0, 3.2)))
    faces = []
    for i in range(r - 1):
        for j in range(n - 1):
            a, b, d, e = i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1
            faces += [(a, b, d, e), (m + e, m + d, m + b, m + a)]
        for a, b in ((i * n, (i + 1) * n), ((i + 1) * n + n - 1, i * n + n - 1)):
            faces.append((a, m + a, m + b, b))
    for j in range(n - 1):
        a, b = j, (r - 1) * n + j
        faces += [(a, a + 1, m + a + 1, m + a), (b + 1, b, m + b, m + b + 1)]
    heap.add("torn board", move(p), np.array(faces), rng.random(), p * (0.05, 1, 1))


def broken_lid(village, middle, turn, kind, size=(1, 1, 1)):
    """A lid as it lies after somebody has come out through it: `whole`, `hole` (as wide as a fist), `half` (its upper part) or `rest` (the lower)."""
    rng, heap, turn = village.rng, village.heap("coffin"), np.asarray(turn).reshape(3, 3)
    middle = np.asarray(middle, float)
    move = lambda p: p @ turn.T + middle  # noqa: E731
    end, broken = 100.0 * size[0], rng.uniform(-14, 14)
    for k in range(3):
        up = rng.normal(0, 0.5)
        if kind == "hole" and k == 1:
            at = -46 * size[0]
            torn_board(heap, rng, k, -end, at - 7, (0, 9), size, move, up)
            torn_board(heap, rng, k, at + 6, end, (12, 0), size, move, up)
            # THE SPLINTERS stand outward: the blow came from inside.
            for _ in range(7):
                a = rng.uniform(0, 6.28)
                q = np.array((at + 8.5 * np.cos(a), 8 * np.sin(a), 1.5))
                beam(heap, rng, move(q), move(q + (4 * np.cos(a), 4 * np.sin(a), rng.uniform(5, 13))), rng.uniform(1.6, 3.4), 0.8, name="splinter")
            continue
        cut = broken + rng.uniform(-24, 24)
        if kind == "half":
            torn_board(heap, rng, k, -end, cut, (0, 16), size, move, up)
        elif kind == "rest":
            torn_board(heap, rng, k, cut, end, (16, 0), size, move, up)
        else:
            torn_board(heap, rng, k, -end * rng.uniform(0.98, 1), end * rng.uniform(0.98, 1), (0.6, 0.6), size, move, up)
    for u, w in ((-62, 24), (52, 20)):
        if (kind == "half" and u > 0) or (kind == "rest" and u < 0):
            continue
        blocks(heap, "lid batten", rng, middle + turn @ (u * size[0], 0, 3.2), (4.0, w * size[1], 1.6), turn[None], 0.6, 0.5, 4)


def dug_edge(village, x, y, angle, start, long, wide, deep):
    """Round a hole: clods on its heap and its rim, roots that hang in from its walls."""
    rng, own = village.rng, flat_turn(angle)

    def at(u, v, up):
        q = np.c_[u + start, v] @ own[:2, :2].T + (x, y)
        return np.c_[q * 100, village.z(q) + up]

    # FOR THE GAME fewer clods and roots: a view of dug graves holds eight of these and more.
    n = 28 if LIGHT[0] else 46
    u, v = rng.normal(0, 0.55 * long, n).clip(-1.1 * long, 1.1 * long), wide + 0.52 + rng.normal(0, 0.22, n)
    high = 30 * min(deep / 110, 1.15) * np.exp(-((u / (0.88 * long)) ** 2) - ((v - wide - 0.52) / 0.33) ** 2)
    rocks(village.heap("clod"), "clod", rng, at(u, v, high + 1.0), rng.lognormal(1.45, 0.42, n).clip(2, 10), 4, 0.8, 9)
    n = 34 if LIGHT[0] else 58
    a = rng.uniform(0, 2 * np.pi, n)
    k = 1 / np.maximum(np.abs(np.cos(a)), np.abs(np.sin(a)))
    off = rng.exponential(0.07, n) + 0.02
    rocks(village.heap("clod"), "clod", rng, at((long + off) * k * np.cos(a), (wide + off) * k * np.sin(a), 1.0), rng.lognormal(1.05, 0.45, n).clip(1.4, 7), 4, 0.8, 9)
    for _ in range(8 if LIGHT[0] else 15):
        u, s = rng.uniform(-0.9, 0.9) * long, rng.choice((-1, 1))
        inward = -s * own[:2, 1]
        a = at(np.array([u]), np.array([s * (wide + 0.03)]), -rng.uniform(7, 30))[0]
        reach, fall = rng.uniform(9, 24), rng.uniform(8, 34)
        t = np.linspace(0, 1, 6)[:, None]
        p = a + np.r_[inward, 0] * reach * t**0.7 - np.array((0, 0, 1.0)) * fall * t**2 + np.cumsum(rng.normal(0, 1.3, (6, 3)), 0) * t
        r = rng.uniform(0.5, 1.3)
        tube(village.heap("root"), "root", rng, p, r * (1 - 0.75 * t[:, 0]), 6)


def at_the_graves(village):
    """What became of each lid, no two alike side by side; spades in the heaps, clods and roots, and one grave that is just being broken from below."""
    rng, c = village.rng, np.array((np.cos(village.CITY), np.sin(village.CITY)))
    side = np.array((-c[1], c[0]))
    lay = {}
    for x, y, opened, *_ in village.graves:
        p, up = np.array((x, y)), lambda *q: turns(*(np.array([k]) for k in q))[0]
        rank, file = round((y - 44.3) / 3.1), round((x - 4.0 - 0.45 * round((y - 44.3) / 3.1)) / 2.75)
        near = village.near is None or np.linalg.norm(p - village.near) < 22
        if opened == 1:
            if near:
                dug_edge(village, x, y, village.CITY, 1.2, 1.02, 0.44, 165.0)
            others = {lay.get((rank, file - 1)), lay.get((rank - 1, file)), lay.get((rank, file - 2))}
            may = [k for k in ("split", "stands", "thrown", "hole", "leans", "splinters") if k not in others and (k != "thrown" or rank == 0)]
            kind = lay[rank, file] = may[rng.integers(len(may))]
            size = a_size(rng) if rng.random() < 0.5 else np.ones(3)
            own = flat_turn(village.CITY)
            if kind == "leans":
                q = p + c * 0.48 + side * rng.uniform(-0.25, 0.25)
                broken_lid(village, np.r_[q * 100, village.z(p) + 82 * size[0]], own @ up(0, 1.14, 0) @ up(0, 0, rng.normal(0, 0.08)), "hole" if rng.random() < 0.4 else "whole", size)
            elif kind == "stands":
                # ON ITS END in the grave, its head above the ground.
                q = p + c * rng.uniform(1.2, 1.9) + side * rng.uniform(-0.12, 0.12)
                broken_lid(village, np.r_[q * 100, village.z(q) - 26], own @ up(0, 0, rng.uniform(-0.7, 0.7)) @ up(0, rng.uniform(1.18, 1.40), 0), "whole", size)
            elif kind == "thrown":
                q = p + c * rng.uniform(3.6, 4.3) + side * rng.uniform(-0.5, 0.5)
                broken_lid(village, np.r_[q * 100, village.z(q) + 8], own @ up(rng.normal(0, 0.05), 0.05, rng.uniform(0.7, 2.2)), "hole" if rng.random() < 0.3 else "whole", size)
            elif kind == "hole":
                q = p + c * rng.uniform(1.0, 1.5) - side * rng.uniform(0.74, 0.90)
                broken_lid(village, np.r_[q * 100, village.z(q) + 9], own @ up(rng.normal(0.10, 0.04), 0, rng.uniform(-0.35, 0.35) + (np.pi if rng.random() < 0.5 else 0)), "hole", size)
            elif kind == "split":
                q = p + c * rng.uniform(0.9, 1.2) - side * rng.uniform(0.78, 0.92)
                broken_lid(village, np.r_[q * 100, village.z(q) + 8], own @ up(0.08, 0, rng.uniform(-0.5, 0.5)), "half", size)
                # The other part hangs into the hole.
                q = p + c * 1.75 - side * 0.30
                broken_lid(village, np.r_[q * 100, village.z(q) - 6], own @ up(-0.62, 0, rng.uniform(0.9, 1.6)), "rest", size)
            else:
                for _ in range(6):
                    q = p + c * rng.uniform(0.2, 2.3) - side * rng.uniform(0.55, 1.0)
                    turn = flat_turn(rng.uniform(0, 6)) @ up(rng.normal(0, 0.16), 0, 0)
                    a = rng.uniform(-70, 20)
                    torn_board(village.heap("coffin"), rng, rng.integers(3), a, a + rng.uniform(26, 70), (12, 12), size, lambda b, q=q, turn=turn: b @ turn.T + np.r_[q * 100, village.z(q) + 4])
            if rng.random() < 0.34:
                q = p + c * rng.uniform(0.7, 1.7) + side * 1.0
                spade(village, np.r_[q * 100, village.z(q) + 22], rng.uniform(0, 6))
        elif opened == 2:
            # BOARDS BROKEN FROM BELOW: they stand up around a black hole, splintered.
            q0 = p + c * 1.2
            for k in range(9):
                a = 2 * np.pi * k / 9 + rng.normal(0, 0.2)
                q = q0 + 0.30 * (np.cos(a) * c * 1.5 + np.sin(a) * side)
                way = np.array((*(np.cos(a) * c + np.sin(a) * side), rng.uniform(0.7, 2.0)))
                way /= np.linalg.norm(way)
                foot_ = np.r_[q * 100, village.z(q0) - 12]
                beam(village.heap("coffin"), rng, foot_, foot_ + way * rng.uniform(38, 74), rng.uniform(9, 15), 2.4, name="broken board")


# marks for the dead without stones, and what was left standing ---------------------------------------------------------------------------


def rag(village, p, turn, long=34.0, wide=9.0):
    """A strip of linen that hangs from `p`, torn at its end."""
    rng, n = village.rng, 16
    s, t = np.meshgrid(np.linspace(0, 1, n), np.linspace(-0.5, 0.5, 6), indexing="ij")
    ragged = 1 + 0.16 * rng.uniform(-1, 1, 6)
    wave = 3.0 * np.sin(5 * s + rng.uniform(0, 6)) * s + 1.4 * np.sin(9 * t + 3 * s)
    q = np.stack((t * wide * (1 - 0.25 * s), -6.5 + wave, -s * long * ragged[None]), -1).reshape(-1, 3)
    i = np.arange((n - 1) * 6).reshape(n - 1, 6)[:, :-1].ravel()
    village.heap("linen").add("rag", q @ np.asarray(turn).T + p, np.stack((i, i + 6, i + 7, i + 1), 1), rng.random())


def grave_board(village, foot_, turn, size, high):
    """An upright board under a small roof of two boards."""
    rng, wood = village.rng, village.heap("wood")
    blocks(wood, "grave board", rng, foot_ + turn @ (0, 0, high * 0.5), (13 * size, 2.2, high * 0.5), turn[None], 0.8, 0.6, 6)
    for s in (-1, 1):
        blocks(wood, "grave board's roof", rng, foot_ + turn @ np.array((s * 10.5 * size, 0, high + 3.0)), (15.5 * size, 10.5, 1.5), (turn @ turns(np.zeros(1), np.array([s * 0.72]), np.zeros(1))[0])[None], 0.6, 0.6, 4)
    for z in (0.46, 0.60, 0.72):
        blocks(village.heap("carved"), "letters", rng, foot_ + turn @ (rng.normal(0, 1.5), -2.25, high * z), (rng.uniform(5, 9) * size, 0.15, 0.6), turn[None], 0, 0, 1)


def grave_post(village, foot_, turn, high):
    """A plain post, crooked, with a rag tied to it or a bowl hung on it."""
    rng = village.rng
    lean = turn @ turns(np.array([rng.normal(0, 0.10)]), np.array([rng.choice((-1, 1)) * rng.uniform(0.10, 0.28)]), np.zeros(1))[0]
    t = np.linspace(0, 1, 6)[:, None]
    line = np.c_[2.5 * np.sin(3 * t + rng.uniform(0, 6)), 1.5 * np.sin(4 * t), high * t]
    tube(village.heap("wood"), "grave post", rng, foot_ + line @ lean.T, 5.4 * (1 - 0.22 * t[:, 0]), 8)
    at = foot_ + lean @ np.array((0, 0, high * 0.80))
    lathe(village.heap("rope"), "knot", rng, [(4.6, -2.5), (6.2, -1.5), (6.4, 1.0), (4.6, 2.2)], at, lean, 12)
    if rng.random() < 0.6:
        for k in range(2):
            rag(village, at + lean @ (4.0 * k - 2, 0, 0), turn @ flat_turn(rng.normal(0, 0.4)), rng.uniform(26, 44), rng.uniform(7, 11))
    else:
        bowl(village, at + lean @ (0, -9.5, -13), turn @ turns(np.array([1.25]), np.zeros(1), np.zeros(1))[0])
        tube(village.heap("rope"), "cord", rng, np.array([at + lean @ np.array(q, float) for q in ((0, -5, 0), (0, -8, -3), (0, -9, -6))]), np.full(3, 0.5), 6)


def bowl(village, p, turn=None, size=1.0):
    lathe(village.heap("ware"), "bowl", village.rng, np.array([(0.5, 1.6), (6.0, 2.4), (9.2, 5.6), (10.0, 8.0), (10.9, 8.2), (10.4, 5.0), (7.0, 0.9), (4.2, 0.0), (0.5, 0.0)]) * size, p, turn, 24)


def dropped_cloth(village, x, y, wide, long, angle=0.0):
    """Linen that has fallen to the ground, in folds."""
    rng, n = village.rng, 27 if LIGHT[0] else 54
    s, t = np.meshgrid(np.linspace(-0.5, 0.5, n), np.linspace(-0.5, 0.5, n), indexing="ij")
    own, shift = flat_turn(angle), rng.uniform(0, 9e3)
    flat = np.stack((s * wide, t * long, 0 * s), -1).reshape(-1, 3)
    fold = np.abs(noise(flat * (1, 0.35, 1) + shift, 17, 4)) * 15 + np.abs(noise(flat + shift, 6, 5)) * 4
    drawn = flat * (0.72, 0.9, 0) + np.c_[noise(flat + shift, 40, 6), noise(flat + shift, 40, 7), 0 * fold] * 11
    q = drawn[:, :2] @ own[:2, :2].T / 100 + (x, y)
    i = np.arange((n - 1) * n).reshape(n - 1, n)[:, :-1].ravel()
    faces = np.stack((i, i + n, i + n + 1, i + 1), 1)
    edge = np.maximum(np.abs(s), np.abs(t)).ravel()
    faces = faces[((edge + 0.05 * noise(flat + shift, 9, 8))[faces] < 0.485).all(1)]
    village.heap("linen").add("dropped cloth", np.c_[q * 100, village.z(q) + 1.6 + fold], faces, rng.random())


def evening_table(village, x, y, angle):
    """A meal outside that nobody finished: bowls still on the board, one bench thrown over."""
    rng, wood, own = village.rng, village.heap("wood"), flat_turn(angle)
    foot_ = village.at(x, y)
    planks(wood, "table top", rng, foot_ + (0, 0, 74), (92, 38, 2.4), own, 4, 1)
    for u in (-70, 70):
        for v in (-1, 1):
            beam(wood, rng, foot_ + own @ (u, v * 34, -4), foot_ + own @ (u, v * 20, 72), 7, name="table leg")
        beam(wood, rng, foot_ + own @ (u, -28, 30), foot_ + own @ (u, 28, 30), 5, name="table rail")
    for u, v, size in ((-58, -14, 1.15), (-14, 15, 1.0), (34, -16, 1.1)):
        bowl(village, foot_ + own @ (u, v, 76.4), None, size)
        tube(wood, "spoon", rng, np.array([foot_ + own @ np.array(q, float) for q in ((u + 13, v - 7, 77.5), (u + 20, v + 1, 78), (u + 27, v + 8, 77.4))]), np.array((1.9, 0.7, 0.7)), 6)
    # One has rolled over, and a jug lies in what ran out of it.
    bowl(village, foot_ + own @ (66, 14, 82), own @ turns(np.array([2.3]), np.array([0.3]), np.zeros(1))[0], 1.05)
    lathe(village.heap("ware"), "jug", rng, [(0.5, 0), (6.5, 0), (9.6, 7), (9.0, 15), (5.2, 21), (5.8, 25), (4.8, 25), (4.2, 20), (0.5, 18)], foot_ + own @ (4, -4, 84), own @ turns(np.array([1.42]), np.zeros(1), np.array([0.8]))[0], 22)
    for v, over in ((-70, True), (66, False)):
        tilt = own @ (turns(np.array([1.9]), np.zeros(1), np.array([0.32]))[0] if over else np.eye(3))
        at = foot_ + own @ (14 if over else 0, v - (22 if over else 0), 16 if over else 43)
        planks(wood, "bench", rng, at, (78, 14, 2.4), tilt, 1, 1)
        for u in (-58, 58):
            for s in (-1, 1):
                beam(wood, rng, at + tilt @ (u, 7 * s, -1), at + tilt @ (u + 5 * np.sign(u), 13 * s, -42), 5, name="bench leg")


def cradle(village, x, y, angle):
    """Tipped over on its side, the bedding half out of it."""
    rng, wood = village.rng, village.heap("wood")
    turn = flat_turn(angle) @ turns(np.array([1.42]), np.zeros(1), np.zeros(1))[0]
    at = village.at(x, y, 27)
    for s in (-1, 1):
        planks(wood, "cradle side", rng, at + turn @ (0, s * 25, 4), (46, 1.6, 17), turn @ turns(np.array([-0.24 * s]), np.zeros(1), np.zeros(1))[0], 3, 2, 0.5)
        planks(wood, "cradle end", rng, at + turn @ (s * 45, 0, 6 + 5 * (s > 0)), (1.8, 25, 21 + 6 * (s > 0)), turn, 4, 1, 0.4)
        a = np.linspace(-0.62, 0.62, 9)
        tube(wood, "rocker", rng, at + np.c_[np.full(9, s * 33), 52 * np.sin(a), 30 - 52 * np.cos(a)] @ turn.T, np.full(9, 2.6), 6)
    planks(wood, "cradle floor", rng, at + turn @ (0, 0, -13), (45, 21, 1.6), turn, 3, 1, 0.4)
    q = np.array((x, y)) + np.array((np.sin(angle), -np.cos(angle))) * 0.46
    dropped_cloth(village, *q, 74, 86, angle + 0.3)


def shoe(village, x, y, angle, up=0.0, roll=0.0):
    """One low shoe of leather."""
    n, m = 15, 16
    u = np.linspace(0, 1, n)
    wide = np.interp(u, (0, 0.08, 0.25, 0.45, 0.72, 0.92, 1), (1.2, 3.4, 3.9, 3.6, 5.2, 3.6, 1.0))
    high = np.interp(u, (0, 0.08, 0.35, 0.50, 0.75, 0.95, 1), (5.0, 8.8, 8.6, 8.0, 5.2, 3.4, 1.6))
    a = np.linspace(0, 2 * np.pi, m, endpoint=False)
    p = np.stack((np.repeat(u[:, None] * 29 - 14, m, 1), wide[:, None] * np.cos(a), np.maximum(high[:, None] / 2 * (1 + np.sin(a)), 0)), -1)
    # THE OPENING: the upper side of its back half is pressed in.
    mouth = (u[:, None] > 0.10) & (u[:, None] < 0.46) & (np.sin(a)[None] > 0.55)
    p[..., 2] -= 6.0 * mouth
    turn = flat_turn(angle) @ turns(np.array([roll]), np.zeros(1), np.zeros(1))[0]
    faces = [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for i in range(n - 1) for j in range(m)]
    village.heap("leather").add("shoe", (p.reshape(-1, 3) * 1.1) @ turn.T + village.at(x, y, 0.6 + up), np.array(faces), village.rng.random())


def torn_washing(village, a, b):
    """A line that has been run through: it holds at one pole, at the other it lies on the ground with what hung on it."""
    rng, wood = village.rng, village.heap("wood")
    a, b = village.at(*a), village.at(*b)
    way = (b - a) / np.linalg.norm(b - a)
    beam(wood, rng, a - (0, 0, 30), a + (-7, 0, 206), 9, name="line pole")
    beam(wood, rng, a - way * 95 - (0, 0, 10), a + (-5, 0, 170), 6, name="stay")
    beam(wood, rng, b - (0, 0, 30), b + way * 46 + (0, 0, 196), 9, name="line pole")
    long = np.linalg.norm(b - a)
    t = np.linspace(0, 1, 26)[:, None]
    rope = a + way * long * 0.80 * t
    rope[:, 2] = np.maximum(a[2] + 198 * (1 - t[:, 0]) ** 1.25, village.z(rope[:, :2] / 100) + 1.5)
    rope[:, :2] += np.stack((-way[1:2] * np.ones(26), way[0:1] * np.ones(26)), 1) * (18 * np.sin(5 * t) * t)
    tube(village.heap("rope"), "line", rng, rope, np.full(26, 0.9), 6)
    hung(village, rope[1], rope[7], 104)
    hung(village, rope[8], rope[12], 62, 60)
    for k, wide, deep in ((15, 95, 120), (20, 120, 80), (24, 70, 70)):
        q = rope[k, :2] / 100 + rng.normal(0, 0.15, 2)
        dropped_cloth(village, *q, wide, deep, rng.uniform(0, 6))


def bucket(village, x, y, angle):
    """Fallen over beside the well, its hoop and handle still on it."""
    turn = flat_turn(angle) @ turns(np.zeros(1), np.array([1.50]), np.zeros(1))[0]
    at, rng = village.at(x, y, 16), village.rng
    lathe(village.heap("wood"), "bucket", rng, [(1, -13), (12.5, -13), (13.5, -15), (16, 15), (14.6, 15), (12, -11), (1, -11)], at, turn, staves=13)
    for z in (-9, 9):
        r = 14.7 + 1.25 * z / 15
        lathe(village.heap("iron"), "hoop", rng, [(r - 0.8, z - 1.2), (r + 0.6, z - 1.2), (r + 0.7, z + 1.2), (r - 0.8, z + 1.2)], at, turn, 28)


def coffin_makers(village, x, y, angle):
    """Coffins half made on trestles, a stack of planks, a lid that waits."""
    rng, own, wood = village.rng, flat_turn(angle), village.heap("wood")

    def at(u, v, up=0.0):
        q = own @ (u, v, 0.0)
        return village.at(x + q[0] / 100, y + q[1] / 100, up)

    for number, (u, v) in enumerate(((0, 0), (20, 165))):
        for w in (-62, 62):
            for s in (-1, 1):
                for t in (-1, 1):
                    beam(wood, rng, at(u + w + 10 * t, v + 30 * s, -4), at(u + w, v + 25 * s, 60), 6, name="trestle leg")
            beam(wood, rng, at(u + w, v - 40, 63), at(u + w, v + 40, 63), 9, name="trestle")
        # HALF BUILT: one stands with every third board still missing.
        village.coffin(at(u, v, 68), own, None, SIZES[0] if number else SIZES[1], 0.0 if number else 0.40)
        if not number:
            loose_lid(village, at(u + 10, v - 92, 40), own @ turns(np.array([-1.15]), np.zeros(1), np.zeros(1))[0])
    for row in range(6):
        for k in range(5 - (row > 3)):
            v = -210 - 23 * k + rng.normal(0, 1.2)
            blocks(village.heap("coffin"), "stacked plank", rng, at(rng.normal(0, 7), v, 9 + 6.2 * row), (rng.uniform(112, 128), 10.5, 1.5), (own @ flat_turn(rng.normal(0, 0.015)))[None], 0.6, 0.5, 4)
        for u in (-80, 70):
            blocks(wood, "lath", rng, at(u, -256, 5.6 + 6.2 * row), (2.2, 57, 1.5), own[None], 0.4, 0.3, 4)


def chimney(village, heap, rng, x, high, wide=78.0, deep=52.0):
    """Field stones laid round a flue against a gable; it stands a little apart from the wall and its top has lost stones."""
    z = 0.0
    while z < high:
        h = rng.uniform(17, 27)
        grow = 1.0 if z > 210 else 1.38 - 0.0018 * z
        w, d = wide * grow, deep * grow
        for a, b, n in (((-d, -w), (d, -w), 3), ((d, -w), (d, w), 4), ((d, w), (-d, w), 3), ((-d, w), (-d, -w), 4)):
            a, b = np.array(a), np.array(b)
            cut = np.r_[0, np.sort(np.linspace(0, 1, n + 1)[1:-1] + rng.normal(0, 0.05, n - 1)), 1]
            for s, e in zip(cut, cut[1:], strict=False):
                if z > high - 60 and rng.random() < 0.38:
                    continue
                m = a + (b - a) * (s + e) / 2
                blocks(heap, "chimney stone", rng, (x + m[0], m[1], z + h / 2), (np.linalg.norm(b - a) * (e - s) / 2 + 4, 13, h / 2 - 0.6), turns(rng.normal(0, 0.03, 1), rng.normal(0, 0.03, 1), np.array([np.arctan2(*(b - a)[::-1])])), 4, 3, 4)
        z += h


# what the light ground has in place of fine shapes: pictures ----------------------------------------------------------------------------

#: The road's picture: 512 x 2048 points of one centimetre, across the road and along it; it comes again after 20.48 m.
ROAD_PICTURE = (512, 2048)
#: A print's mark in cm, from heel to toes and from side to side: the whole picture, then the part each kind of mark shows
MARK_BOX = (-56.0, 40.0, -24.0, 24.0)
MARKS = {"foot": (-18.0, 18.0, -8.0, 8.0), "drag": (-46.0, 18.0, -8.0, 8.0), "hand": (-18.0, 20.0, -14.0, 14.0)}


def comes_again(points, size, seed, after):
    """`noise` of `field`, but the same again `after` centimetres further along y: its lumps are fitted to that length."""
    cells = max(1, round(after / size))
    q = np.asarray(points, float) / (size, after / cells, size)
    i = np.floor(q).astype(np.int64)
    f = q - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros(q.shape[:-1])
    for corner in range(8):
        o = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
        k = i + o
        h = (k[..., 0] * 374761393 + (k[..., 1] % cells) * 668265263 + k[..., 2] * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
        h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
        out += np.prod(np.where(o, f, 1 - f), -1) * (((h ^ (h >> 16)) & 0xFFFF) / 32767.5 - 1.0)
    return out


def road_picture(lumpy=1.6):
    """The trodden road as the look sample's fine ground has it, as a picture: height in cm, how dark (ruts and what lies low), water.
    `lumpy`: how high its clods stand between the ruts; the sample's own is 1.6.

    Its clods, the three pairs of wheel ruts with crumbled edges and the dark water in the deepest are the formulas of `fine_ground`; only
    the ruts' wandering is 10 m long in place of 17, so that they cross within one picture.
    """
    wide, long = ROAD_PICTURE
    a, b = np.meshgrid(np.arange(wide) + 0.5 - wide / 2, np.arange(long) + 0.5, indexing="ij")
    flat = np.c_[a.ravel(), b.ravel(), np.zeros(a.size)]
    lumps, clods, crumbs = (comes_again(flat, size, seed, long).reshape(a.shape) for size, seed in ((21, 11), (8.5, 12), (3.6, 13)))
    on = smooth((235 - np.abs(a)) / 50)
    z = on * lumpy * (1.5 * lumps + 0.75 * clods + 0.35 * crumbs)
    line = lambda metres, seed: comes_again(np.c_[np.zeros(long), b[0], np.zeros(long)], metres * 100, seed, long)[None]  # noqa: E731
    cut = np.zeros(a.shape)
    for k in range(3):
        path = 0.70 * line(10.0, 60 + 5 * k) + 0.05 * line(2.3, 70 + k)
        for side in (-0.60, 0.60):
            deep = np.clip(1.5 * line(5.5, 81 + 7 * k + (side > 0)) + 0.62, 0, 1) * np.clip(1.6 * line(1.1, 95 + k) + 1.3, 0.45, 1)
            off = np.abs(a - 100 * (path + side)) + 2.6 * lumps + 1.7 * clods
            cut = np.maximum(cut, on * deep * smooth((6.2 - off) / 2.6))
            z += on * deep * 1.9 * np.exp(-(((off - 8.0) / 2.6) ** 2)) * (1 + clods)
    z -= 5.6 * cut
    water = smooth((cut - 0.80) / 0.10) * smooth((comes_again(flat, 120, 17, long).reshape(a.shape) + 0.02) / 0.10)
    z = z * (1 - water) - 4.7 * water
    # WHAT LIES LOWER THAN THE GROUND ROUND IT IS DARK: the game has no shadow inside a rut that is only a picture.
    around = sum(np.roll(np.roll(z, i, 0), j, 1) for i in range(-6, 7, 3) for j in range(-6, 7, 3)) / 25
    # A rut deep enough to lie in the moon's shadow is black, a shallow one is not: so the lines break off as the sample's do.
    dark = np.clip(0.95 * smooth((cut - 0.42) / 0.30) + 0.55 * np.clip((around - z) / 3.2, 0, 1), 0, 1) * (1 - water)
    return z, dark, water


def print_picture():
    """A bare foot, a foot that drags and a hand, one above the other: how deep each has pressed, 0 to 1, at 0.75 cm a point."""
    q = np.stack(np.meshgrid((np.arange(128) + 0.5) * 0.75 + MARK_BOX[0], (np.arange(64) + 0.5) * 0.75 + MARK_BOX[2], indexing="ij"), -1)
    sole = foot(q, True)
    return np.concatenate((sole, np.maximum(sole, dragged(q)), hand(q, True)), 1)
