"""The embroidered robes ("the Star-Reader's coat"): a close wool coat with four free tails over full trousers, cut and FALLEN.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_robes.py --
    B fall <bodies' folder> <work folder> <Sex>_<which> ... [only=trousers,coat] [bend=1.5] [tag=_a]

HOW (the way of `player_clothes.py`): every garment is a grid of rows and columns with constant counts that begins standing
round the body it is for and carries the seed of each fold as shallow, uneven waves, set by a seed and not by the body, so that folds
begin at the same places on all bodies. The shape it starts in IS the cut: each row as long as the tape measures round lying cloth, plus
ease. Where a fold belongs the cloth grows by a few hundredths as it falls (`grow`), and the slack buckles. (Blender 5.3.1 pays no heed
to the cloth's rest shape key: a tube of radius 10 cut to 8 stayed 10, 2026-12-31. So nothing here has a second shape.)

THE COAT is one net: trunk from the sash up, shoulders laid as patches, sleeves to the wrist round a bent arm, and four tails which are
grids of their own, sewn to the sash's row: slits in front, at both sides and behind. It is never closed round the legs.

Lengths are centimetres, front -Y, left +X. What is written lies in the work folder outside git (`robe_<Sex>_<which><tag>.npz`).
"""

from __future__ import annotations

import pathlib
import sys
import time

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_clothes as pc  # noqa: E402
import player_clothes_body as pb  # noqa: E402

try:
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:
    BVHTree = None

# ------------------------------------------------------------------ counts that never depend on a body (the game's net; what falls is `f` times finer)
HIPS, RISE, BRIDGE, LEG = 56, 9, 7, 32          # trousers: columns round the hips, rows to the crotch, columns between the legs, rows of a leg
ROUND, UNDER, OVER, SLEEVE, TAIL = 72, 14, 14, 30, 26    # coat: columns round, rows from sash to armhole, armhole to shoulder, of a sleeve, of a tail
QUARTER, GAP, NECK = ROUND // 4, 2, 7           # columns of a quarter, of half the armhole's floor, of half the neck
COLLAR = 4                                      # rows of the standing collar
# ------------------------------------------------------------------ places
BAND_AT = {"Man": 105.0, "Woman": 106.0}        # the trousers' band
SASH_AT = {"Man": 103.0, "Woman": 107.0}        # where the coat is held; the tails begin here
SLIT_AT = {"Man": (101.0, 93.0, 91.0), "Woman": (105.0, 95.0, 92.0)}        # where the slits begin: in front, at the sides, behind
HEM_AT = (44.5, 35.5)                           # the hem in front and behind: the front tails end nine cm higher
HEM_HALF = {"Man": (27.5, 20.0), "Woman": (25.0, 19.0)}    # half the hem's width and depth
OPEN = (20.0, 6.6, 11.5)                        # half of each opening at the hem: in front, at the sides, behind
CORNER, FORWARD = 8.0, 0.022                    # how much the front tails' inner corners are cut away; the side slits run forward by this share of the round
TIE_AT, ANKLE_AT = 42.0, 9.5                    # the trousers are tied below the knee and end at the ankle
LIES = 0.3                                      # cloth on the skin lies this far off it
BETWEEN = 0.6                                   # each thigh's skin is kept this far from the middle
FRONT_SLOPE = 0.75                              # under the bust the front falls back at most this much for each cm down
EASE_LEG = ((10.0, 0.05), (20.0, 0.07), (32.0, 0.08), (39.0, 0.10), (43.0, 0.22), (47.0, 0.34), (56.0, 0.30), (66.0, 0.24), (78.0, 0.15))
EASE_HIPS = ((82.0, 0.12), (92.0, 0.07), (100.0, 0.02), (106.0, 0.0))
WOOL = {"quality": 10, "mass": 0.4, "stiff": 30, "shear": 8, "bend": 1.5, "gap": 0.002, "self": 0.002, "friction": 5.0}
FRAMES = 110
SEED = 0.6                                      # how much of a fold is laid into the beginning; the rest comes from the cloth's growth
TAILS = ("front_left", "back_left", "back_right", "front_right")


# ------------------------------------------------------------------ measuring and cutting (as `player_leather.py` of the second set does it)


def table(z, rows):
    return np.interp(z, *zip(*rows, strict=True))


def window(z, low, high, soft=2.0):
    return pc.smooth((np.asarray(z, float) - low) / soft) * pc.smooth((high - np.asarray(z, float)) / soft)


def apart(body, room=BETWEEN):
    c = body.corners.copy()
    leg = (c[:, 2] < 90) & body.trunk
    side = np.where(body.held(("thigh", "calf"), "_l") >= body.held(("thigh", "calf"), "_r"), 1, -1)
    c[:, 0] = np.where(leg & (np.abs(c[:, 1]) < 40), side * np.maximum(c[:, 0] * side, room * pc.smooth(90 - c[:, 2], 0, 8)), c[:, 0])
    return c


def outline(cut, room, middle_x=0.0):
    """A tape's outline round the points `cut`, `room` further out, from the front's middle over +X: line, way run, the tape's length."""
    line, _ = pc.outline_from_front(cut - [middle_x, 0])
    tape = float(np.linalg.norm(np.diff(line, axis=0), axis=1).sum())
    out = line - 0.5 * (line.min(0) + line.max(0))
    line = line + out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-6) * room + [middle_x, 0]
    return line, way_of(line), tape


def way_of(line):
    return np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])


def both_sides(cut):
    return np.vstack([cut, cut * [-1, 1]])


def standing(tape, ease, more=0.0):
    """How far a row stands off the skin so that it is `ease` longer than cloth that lies on it (and on `more` cm worn beneath)."""
    return LIES + 0.05 + more + ease * tape / (2 * np.pi)


def round_of(points):
    return float(np.linalg.norm(points - np.roll(points, -1, 0), axis=1).sum())


def sides_of(p):
    """How much each point of a row lies in front, behind and at the side (0 to 1 each)."""
    x, y = p[:, 0] - 0.5 * (p[:, 0].min() + p[:, 0].max()), p[:, 1] - 0.5 * (p[:, 1].min() + p[:, 1].max())
    far = max(np.abs(y).max(), 1e-6)
    return np.clip(-y / far, 0, 1), np.clip(y / far, 0, 1), np.abs(x) / max(np.abs(x).max(), 1e-6)


def folds(zones, p, z, seed=0):
    """Where a fold belongs: for a row at the height `z`, by how much the cloth grows there as it falls, and how far it stands out at
    the beginning, so that the slack buckles outward. Zones: (from, to, folds, growth by (front, back, side), slant)."""
    sides = sides_of(p)
    extra, out = np.zeros(len(p)), np.zeros(len(p))
    for n, (low, high, count, share, slant) in enumerate(zones):
        wide = (high - low) / count
        at = z - slant * np.abs(p[:, 0]) + 0.3 * wide * pc.waves(7 * seed + n, len(p), (1, 2, 3))
        more = share(*sides) * window(at, low, high, 1.0) * (1 + 0.35 * pc.waves(7 * seed + n + 50, len(p), (2, 3, 5)))
        extra += more
        out += SEED * wide / np.pi * np.sqrt(more) * (1 - np.cos(2 * np.pi * (at - low) / wide))
    return extra, out


def waved(p, out):
    way = p - p.mean(0)
    return p + way / np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-6) * out[:, None]


# ------------------------------------------------------------------ the trousers


def trousers_folds(crotch):
    """Pulls from the crotch to the hip, cloth sinking on the thigh, the bag over the tie below the knee, creases on the shin."""
    return ((crotch - 7.0, crotch + 3.0, 2, lambda front, back, side: 0.07 * front + 0.04 * back, 0.6),
            (57.0, 71.0, 2, lambda front, back, side: 0.03 + 0.03 * back, 0.25),
            (TIE_AT + 1.5, 56.0, 1, lambda front, back, side: 0.10 + 0 * side, 0.0),
            (ANKLE_AT + 2.0, ANKLE_AT + 14.0, 2, lambda front, back, side: 0.09 + 0 * side, 0.15))


def trousers_cut(m: pc.Measure, b: pb.Body, f: int):
    """Wool trousers: full at the thigh, tied below the knee, close to the ankle."""
    top_z, low_z = BAND_AT[b.sex] + 0.8, m.crotch + (0.0 if b.sex == "Man" else 1.0)
    net, grows = pc.Net(), {}
    zones = trousers_folds(m.crotch)
    around, h, k = HIPS * f, HIPS * f // 2, BRIDGE * f
    ring = np.zeros((RISE * f + 1, around), int)
    for j, z in enumerate(np.linspace(top_z, low_z, RISE * f + 1)):
        body = both_sides(b.cut(z, b.trunk))
        ease = float(table(z, EASE_HIPS))
        tape = pb.round_of(pb.hull(body))
        line, way, _ = outline(body, standing(tape, ease))
        p = pc.along(line, way, np.arange(around) / around)
        more, out = folds(zones, p, z, 1)
        p = waved(p, out)
        for i in range(around):
            ring[j, i] = net.add((p[i, 0], p[i, 1], z))
        grows |= dict(zip(ring[j].tolist(), more, strict=True))
    ends = net.points[ring[-1, 0]], net.points[ring[-1, h]]
    bridge = [ring[-1, h]] + [net.add(ends[1] + (ends[0] - ends[1]) * t - np.array([0, 0, 3.5 * np.sin(np.pi * t) ** 0.6])) for t in np.arange(1, k) / k] + [ring[-1, 0]]
    for j in range(RISE * f):
        for i in range(around):
            o = (i + 1) % around
            net.faces.append((ring[j + 1, i], ring[j + 1, o], ring[j, o], ring[j, i]))
    legs, count = {}, h + k
    zs = np.linspace(low_z, ANKLE_AT, LEG * f + 1)
    tie = int(np.abs(zs - TIE_AT).argmin())
    for side in (1, -1):
        first = [ring[-1, i] for i in range(h + 1)] if side > 0 else [ring[-1, (-i) % around] for i in range(h + 1)]
        first = np.array(first + bridge[1:-1])
        grid = np.zeros((len(zs), count), int)
        grid[0] = first
        d = pc.net_points(net, first)
        d[:, 0] *= side
        run = np.linalg.norm(np.diff(np.vstack([d, d[:1]]), axis=0), axis=1)
        share_d = np.concatenate([[0], np.cumsum(run)[:-1]]) / run.sum()
        mask = b.trunk & (b.corners[:, 0] * side > 0)
        for j, z in enumerate(zs[1:], 1):
            body = b.cut(min(z, m.crotch - 1.0), mask)
            body[:, 0] *= side
            hull = pb.hull(body)
            mid_x, tape = 0.5 * (hull[:, 0].min() + hull[:, 0].max()), pb.round_of(hull)
            ease = float(table(z, EASE_LEG))
            tied = max(float(window(z, TIE_AT - 1.6, TIE_AT + 1.6, 1.2)), float(j > len(zs) - 4))
            line, _, _ = outline(body, standing(tape, ease) * (1 - tied) + 0.35 * tied, mid_x)
            line[:, 0] = np.maximum(line[:, 0], 0.3)
            way = way_of(line)
            turn = np.arctan2(line[:, 0] - mid_x, -(line[:, 1] - 0.5 * (line[:, 1].min() + line[:, 1].max()))) % (2 * np.pi)
            start = way[np.argmin(np.abs(turn - (2 * np.pi - 0.75)))] / way[-1]
            blend, keep = pc.smooth(j / (9 * f)), 1 - pc.smooth(j / (4 * f))
            q = pc.along(line, way, (start + share_d * (1 - blend) + np.arange(count) / count * blend) % 1.0)
            straight = d[:, :2] * keep + q * (1 - keep)
            more, out = folds(zones, straight, z, 2 if side > 0 else 3)
            pleats = 0.28 * (1 + pc.waves(31 + side, count, (9, 11, 13, 16))) * tied * (j < len(zs) - 6)
            straight = waved(straight, out * (1 - tied) + pleats)
            straight[:, 0] = np.maximum(straight[:, 0], 0.3)
            for i in range(count):
                grid[j, i] = net.add((side * straight[i, 0], straight[i, 1], z + keep * (d[i, 2] - low_z)))
            grows |= dict(zip(grid[j].tolist(), more * (1 - tied), strict=True))
        for j in range(len(zs) - 1):
            for i in range(count):
                o = (i + 1) % count
                quad = (grid[j + 1, i], grid[j + 1, o], grid[j, o], grid[j, i])
                net.faces.append(quad if side > 0 else quad[::-1])
        legs[side] = grid
    net.done()
    held = np.unique(np.concatenate([*ring[: f + 1], *(g[r] for g in legs.values() for r in (tie - 1, tie, tie + 1, -2, -1))]))
    return net, held, grows, {"ring": ring, "left": legs[1], "right": legs[-1], "zs": zs, "tie": tie}


# ------------------------------------------------------------------ the coat


class Hang:
    """What the tails hang over: hips and trousers. From each height down no tail lies further in than the furthest place above it."""

    def __init__(self, b, over, sash):
        self.zs = np.arange(sash, HEM_AT[1] - 1, -1.0)
        box = []
        for z in self.zs:
            own = over[np.abs(over[:, 2] - z) < 1.2]
            box.append([np.abs(own[:, 0]).max(), own[:, 1].min(), own[:, 1].max()])
        box = np.array(box) + (0.7, -0.7, 0.7)
        t = (sash - self.zs) / (sash - HEM_AT[0])
        down = (pc.smooth(t, 0.12, 1.0) * 0.45 + 0.55 * t)[:, None]
        half = HEM_HALF[b.sex]
        box = box * (1 - down) + np.array([half[0], 1.0 - half[1], 1.5 + half[1]]) * down if len(box) else box
        wide = np.array([np.abs(over[:, 0]).max(), over[:, 1].min(), over[:, 1].max()])
        low = np.array([[np.abs(own[:, 0]).max() + 1.0, own[:, 1].min() - 2.2, own[:, 1].max() + 1.5] if len(own := over[(over[:, 2] < z + 1) & (over[:, 2] > z - 6)]) else wide for z in self.zs])
        s = np.array([1, -1, 1])
        box = np.maximum.accumulate(np.maximum(box * s, low * s), axis=0) * s
        for _ in range(12):
            box[1:-1] = 0.25 * box[:-2] + 0.5 * box[1:-1] + 0.25 * box[2:]
        self.box = box

    def at(self, z):
        a, y0, y1 = (np.interp(-z, -self.zs, self.box[:, k]) for k in range(3))
        line, _ = pc.oval(a, 0.5 * (y1 - y0), 2.25)
        return line + [0, 0.5 * (y0 + y1)]


def tails(net, b, over, hold, f):
    """The four tails, sewn to the row `hold` that the sash covers. Every tail is a grid (rows down, columns from front to back); where
    no slit is open yet, two tails share their edge."""
    n, around, rows = QUARTER * f, ROUND * f, TAIL * f
    sash = SASH_AT[b.sex]
    hang = Hang(b, over, sash)
    first = pc.net_points(net, hold)
    slits = SLIT_AT[b.sex]
    grids = {}
    for name, (c0, opens, closes) in {"front_left": (0, 0, 1), "back_left": (n, 1, 2), "back_right": (2 * n, 2, 1), "front_right": (3 * n, 1, 0)}.items():
        columns = np.arange(c0, c0 + n + 1)
        grid = np.zeros((rows + 1, n + 1), int)
        grid[0] = hold[columns % around]
        seed = {"front_left": 3, "back_left": 5, "back_right": 8, "front_right": 12}[name]
        u = np.linspace(0, 1, n + 1)
        many = 2.2 if "front" in name else 2.5
        warp = u + 0.05 * pc.waves(seed, n + 1, (1, 2, 3), closed=False)
        ragged = pc.waves(seed + 40, n + 1, (1, 2, 5), closed=False)
        for j in range(1, rows + 1):
            t = j / rows
            behind = np.clip(np.where(columns <= 2 * n, columns, 4 * n - columns) / (2 * n), 0, 1)
            inner = u if name == "front_left" else 1 - u if name == "front_right" else np.ones(n + 1)
            hem = np.where("front" in name, HEM_AT[0], HEM_AT[1]) + CORNER * np.clip(1 - inner / 0.6, 0, 1) ** 1.3 - 1.5 * ("back" in name) * behind
            z = sash - (sash - (hem + 0.7 * ragged)) * t
            here = float(z.mean())
            line = hang.at(here)
            way = way_of(line)
            room = []
            for slit in (opens, closes):            # how far this edge lies from the slit's middle
                down = np.clip((slits[slit] - here) / (slits[slit] - (HEM_AT[1] if slit == 2 else HEM_AT[0])), 0, 1)
                room.append(0.0 if down <= 0 else 0.15 + (OPEN[slit] - 0.15) * down ** 0.9)
            ahead = [FORWARD * pc.smooth(slits[1] - here, 0, 45) * {0.25: 1, 0.75: -1}.get(e, 0) for e in (c0 / around, c0 / around + 0.25)]
            low_, high_ = c0 / around + ahead[0] + room[0] / way[-1], c0 / around + 0.25 + ahead[1] - room[1] / way[-1]
            share = low_ + u * (high_ - low_)
            p = pc.along(line, way, share)
            over = pc.along(line, way, np.clip(share + 0.002, 0, 1)) - pc.along(line, way, np.clip(share - 0.002, 0, 1))
            out = np.column_stack([over[:, 1], -over[:, 0]])
            out /= np.linalg.norm(out, axis=1, keepdims=True)
            high = (1.6 if "front" in name else 2.4) * pc.smooth(t, 0.0, 0.8) * (0.75 + 0.35 * pc.waves(seed + 9, n + 1, (1, 2), closed=False))
            wave = np.cos(2 * np.pi * (many * warp + 0.06 * np.sin(5 * t + seed)))
            p = p + out * (high * (0.85 + wave))[:, None]                  # outward from what they hang over: a trough only touches it
            blend = pc.smooth(j / (6 * f))                             # the trunk's line runs on into the tail: no step at the sash
            p = first[columns % around, :2] * (1 - blend) + p * blend
            for c in range(n + 1):
                shared = None
                if c == 0 and room[0] == 0.0 and name != "front_left":
                    shared = grids[{"back_left": "front_left", "back_right": "back_left", "front_right": "back_right"}[name]][j, n]
                if c == n and room[1] == 0.0 and name == "front_right":
                    shared = grids["front_left"][j, 0]
                grid[j, c] = shared if shared is not None else net.add((p[c, 0], p[c, 1], z[c]))
        for j in range(rows):
            for c in range(n):
                net.faces.append((grid[j + 1, c], grid[j + 1, c + 1], grid[j, c + 1], grid[j, c]))
        grids[name] = grid
    return grids


def arm_line(b, rows):
    """The sleeve's middle from the shoulder over the bent elbow to the wrist: points at even ways, and the way's direction at each."""
    a, e, w = b.at["upperarm_l"], b.at["lowerarm_l"], b.at["hand_l"]
    w = w + (e - w) / np.linalg.norm(e - w) * 4.0          # the sleeve ends above the wrist: linen shows under the cuff
    fine = np.vstack([np.linspace(a, e, 60, endpoint=False), np.linspace(e, w, 60)])
    for _ in range(60):
        fine[1:-1] = 0.25 * fine[:-2] + 0.5 * fine[1:-1] + 0.25 * fine[2:]
    way = way_of(fine)
    elbow = float(np.interp(0.5, np.linspace(0, 1, 120), way) / way[-1])
    p = pc.along(fine, way, np.arange(rows + 1) / rows)
    axis = np.gradient(p, axis=0)
    return p, axis / np.linalg.norm(axis, axis=1, keepdims=True), way[-1], elbow


def coat_cut(m: pc.Measure, b: pb.Body, f: int, over):
    """The coat: its net, the points held, how much each grows, and the places of its rows. `over`: points of the trousers it hangs over."""
    sex = b.sex
    n, g, k = QUARTER * f, GAP * f, NECK * f
    around, under, up = ROUND * f, UNDER * f, OVER * f
    under_z, sash = m.armpit - 1.5, SASH_AT[sex]
    zs = np.linspace(sash, under_z, under + 1)
    tapes = np.array([pb.round_of(pb.hull(both_sides(b.cut(z, b.trunk)))) for z in zs])
    waist = zs < 122
    waist_z = float(zs[waist][tapes[waist].argmin()])
    ease = np.interp(zs, [sash, sash + 4, waist_z + 8, under_z - 4], [0.005, 0.008, 0.02, 0.03])
    rooms = np.array([standing(t, e, 0.35 * float(pc.smooth(BAND_AT[sex] + 2 - z, 0, 2))) for t, e, z in zip(tapes, ease, zs, strict=True)])
    net, grows = pc.Net(), {}
    ring = np.zeros((under + 1, around), int)
    off = np.minimum(np.abs(np.arange(around) - n), np.abs(np.arange(around) - 3 * n))
    lines = []
    zones = ((sash + 1.0, max(waist_z, sash + 5) + 6.0, 2, lambda front, back, side: 0.018 * (1 - 0.6 * pc.smooth(front, 0.2, 0.8)), -0.15),
             (under_z - 8.0, under_z, 1, lambda front, back, side: 0.07 * side ** 2, 0.0))
    for z, room in zip(zs, rooms, strict=True):
        line, way, _ = outline(both_sides(b.cut(z, b.trunk)), room)
        lines.append(pc.along(line, way, np.arange(around) / around))
    for j in range(under - 1, -1, -1):
        y, most = lines[j][:, 1], lines[j + 1][:, 1] + FRONT_SLOPE * (zs[j + 1] - zs[j])
        lines[j][:, 1] += pc.smooth(sides_of(lines[j])[0], 0.3, 0.7) * pc.smooth(zs[j], waist_z, waist_z + 6) * (np.minimum(y, most) - y)
    for j, z in enumerate(zs):
        more, out = folds(zones, lines[j], z, 4)
        p = waved(lines[j], out)
        floor = 1.2 * np.cos(np.pi / 2 * np.minimum(off / (1.6 * g), 1)) ** 2 * pc.smooth(z, under_z - 7, under_z)
        for i in range(around):
            ring[j, i] = net.add((p[i, 0], p[i, 1], z - floor[i]))
        grows |= dict(zip(ring[j].tolist(), more, strict=True))
    # THE UPPER PART: front and back, each a patch between the row under the arms, armholes, neck and shoulder seam.
    joint = b.at["upperarm_l"]
    tip = m.ray((joint[0] - 1.0, joint[1], 165), (0, 0, -1)) + (0, 0, 0.6)
    neck = min(np.abs(b.cut(z, b.trunk)[:, 0]).max() for z in np.arange(152.0, 160.0, 0.5))
    side = m.ray((neck + 0.4, b.at["neck_01"][1] - 0.5, 160), (0, 0, -1)) + (0, 0, 0.6)
    front = m.ray((0, -60, b.at["clavicle_l"][2] + 4.0), (0, 1, 0)) + (0, -0.7, 0)
    back = m.ray((0, 60, b.at["neck_01"][2] + 0.5), (0, -1, 0)) + (0, 0.7, 0)
    print(f"## {sex} {b.which}: armpit {m.armpit:.1f}, waist {waist_z:.1f}, crotch {m.crotch:.1f}, neck {neck:.1f}, seam {side.round(1)} to {tip.round(1)}, front {front.round(1)}, back {back.round(1)}")
    seam = np.linspace(side, tip, n - g - k + 1)
    tops = {}
    for which, middle in (("front", front), ("back", back)):
        t = np.linspace(0, np.pi / 2, k + 1)
        curve = np.stack([side[0] * np.sin(t) ** 0.9, middle[1] + (side[1] - middle[1]) * (1 - np.cos(t)), middle[2] + (side[2] - middle[2]) * (1 - np.cos(t))], 1)
        top = np.vstack([curve, seam[1:]])
        low = pc.net_points(net, ring[-1, : n - g + 1]) if which == "front" else pc.net_points(net, ring[-1, [2 * n - i for i in range(n - g + 1)]])
        v = np.linspace(0, 1, up + 1)
        edge = low[-1] + (tip - low[-1]) * v[:, None]
        edge[:, 0] -= 1.5 * np.sin(np.pi * v) ** 0.8
        edge[:, 1] += (-1.0 if which == "front" else 1.0) * 0.8 * np.sin(np.pi * v)
        centre = low[0] + (top[0] - low[0]) * v[:, None]
        u = np.linspace(0, 1, n - g + 1)
        patch = np.zeros((up + 1, n - g + 1, 3))
        for j in range(up + 1):
            across = (1 - v[j]) * low + v[j] * top
            straight = (1 - u)[:, None] * across[0] + u[:, None] * across[-1]
            sides = (1 - u)[:, None] * centre[j] + u[:, None] * edge[j]
            patch[j] = across + sides - straight
        way = -1.0 if which == "front" else 1.0
        for j in range(1, up):
            for i in range(n - g + 1):
                x, y, z = patch[j, i]
                hit = m.ray((x, 60 * way, z), (0, -way, 0))
                patch[j, i, 1] = way * max(y * way, hit[1] * way + 0.6) if abs(hit[1]) < 40 else y
        for turn in range(26 * f):
            even = patch.copy()
            even[1:-1, 1:-1] = 0.25 * (patch[:-2, 1:-1] + patch[2:, 1:-1] + patch[1:-1, :-2] + patch[1:-1, 2:])
            patch = even
            if turn % 4 == 3 or turn == 26 * f - 1:
                patch[1:] = pc.pushed(patch[1:].reshape(-1, 3), m.tree, 0.6).reshape(patch[1:].shape)
            patch[-1] = top
        tops[which] = patch
    half = n - g
    grid = {}
    for which in ("front", "back"):
        cols = np.arange(-half, half + 1)
        own = np.zeros((up + 1, len(cols)), int)
        for c, i in enumerate(cols):
            own[0, c] = ring[-1, i % around] if which == "front" else ring[-1, (2 * n - i) % around]
            for j in range(1, up + 1):
                if j == up and abs(i) >= k and which == "back":
                    own[j, c] = grid["front"][up, c]
                    continue
                x, y, z = tops[which][j, abs(i)]
                own[j, c] = net.add((x if i >= 0 else -x, y, z))
        grid[which] = own
    for j in range(under):
        for i in range(around):
            o = (i + 1) % around
            net.faces.append((ring[j, i], ring[j, o], ring[j + 1, o], ring[j + 1, i]))
    for which in ("front", "back"):
        q = grid[which]
        for j in range(up):
            for c in range(q.shape[1] - 1):
                quad = (q[j, c], q[j, c + 1], q[j + 1, c + 1], q[j + 1, c])
                net.faces.append(quad if which == "front" else quad[::-1])
    hung = tails(net, b, over, ring[0], f)
    sleeves = {}
    rows = SLEEVE * f
    line, axes, long, elbow = arm_line(b, rows)
    loops = {1: [grid["front"][j, -1] for j in range(up + 1)] + [grid["back"][j, -1] for j in range(up - 1, -1, -1)] + [ring[-1, i] for i in range(n + g - 1, n - g, -1)],
             -1: [grid["front"][j, 0] for j in range(up + 1)] + [grid["back"][j, 0] for j in range(up - 1, -1, -1)] + [ring[-1, i] for i in range(3 * n - g + 1, 3 * n + g)]}
    count = len(loops[1])
    first = pc.net_points(net, loops[1])
    e1 = np.array([0, -1.0, 0]) - axes[0] * -axes[0][1]
    e1 /= np.linalg.norm(e1)
    e2 = np.cross(axes[0], e1)
    rel = first - line[0]
    s0 = rel @ axes[0]
    across = rel - np.outer(s0, axes[0])
    turn = np.unwrap(np.arctan2(across @ e2, across @ e1))
    far0 = np.linalg.norm(across, axis=1)
    even = turn[0] + np.sign(turn[-1] - turn[0]) * 2 * np.pi * np.arange(count) / count
    told = {}
    slack = ((elbow - 0.13, elbow + 0.11, 3, 0.13), (0.80, 0.985, 2, 0.12), (0.10, 0.26, 1, 0.05))      # cross folds: at the elbow, above the wrist, under the shoulder
    for r in range(1, rows + 1):
        t = r / rows
        e1 = e1 - axes[r] * (e1 @ axes[r])
        e1 /= np.linalg.norm(e1)
        e2 = np.cross(axes[r], e1)
        keep, blend = 1 - pc.smooth(r / (5 * f)), pc.smooth(r / (7 * f))
        angle = turn * (1 - blend) + even * blend
        way = np.outer(np.cos(angle), e1) + np.outer(np.sin(angle), e2)
        back_by = s0 * (1 - t) ** 3                                       # the cap: threads begin where the armhole lies
        base = line[r] + np.outer(back_by, axes[0]) * (r < 12 * f)
        far = np.zeros(count)
        for i in range(count):
            hit = m.tree.ray_cast(Vector(base[i]), Vector(way[i]))
            far[i] = np.clip(hit[3] if hit[0] is not None else 8.0, 2.2, 8.0)
        for _ in range(3):
            far = np.maximum(far, 0.5 * (np.roll(far, 1) + np.roll(far, -1)))
        ease_ = float(np.interp(t, [0.15, elbow - 0.1, elbow + 0.1, 0.75, 1.0], [0.10, 0.14, 0.13, 0.07, 0.03]))
        tape = round_of(base + way * far[:, None])
        room = np.full(count, standing(tape, ease_)) if t < 0.96 else np.full(count, 0.4)
        more = np.zeros(count)
        inner = 0.5 + 0.5 * np.cos(angle - 0.0)                           # the elbow bends towards the front
        for s, (low, high, many, share) in enumerate(slack):
            wide = (high - low) / many
            at = t + 0.3 * wide * pc.waves(61 + s, count, (1, 2, 3)) - 0.25 * wide * np.cos(angle)
            longer = share * window(at, low, high, 0.02) * (1 + 0.35 * pc.waves(71 + s, count, (2, 3))) * (0.45 + 0.55 * inner if s == 0 else 1)
            more += longer
            room = room + SEED * wide * long / np.pi * np.sqrt(longer) * (1 - np.cos(2 * np.pi * (at - low) / wide)) * (t < 0.97)
        told[r] = (base + way * (keep * np.minimum(far0, far + 2.5) + (1 - keep) * (far + room))[:, None], more)
    for side_ in (1, -1):
        mirror = np.array([side_, 1, 1])
        sleeves[side_] = np.zeros((rows + 1, count), int)
        sleeves[side_][0] = loops[side_]
        for r in range(1, rows + 1):
            p, more = told[r]
            sleeves[side_][r] = [net.add(q * mirror) for q in p]
            grows |= dict(zip(sleeves[side_][r].tolist(), more, strict=True))
        q = sleeves[side_]
        for r in range(rows):
            for i in range(count):
                o = (i + 1) % count
                quad = (q[r, i], q[r, o], q[r + 1, o], q[r + 1, i])
                net.faces.append(quad if side_ > 0 else quad[::-1])
    net.done()
    middle = net.points[sleeves[1][rows // 2]]
    if (pb.normals_of(net.points, net.faces)[sleeves[1][rows // 2]] * (middle - middle.mean(0))).sum() < 0:
        begin = len(net.faces) - 2 * rows * count
        net.faces[begin:] = net.faces[begin:, ::-1]
    fast = [grid["front"][up], grid["back"][up, half - k: half + k + 1]] + [sleeves[s][r] for s in (1, -1) for r in (-1, -2)]
    held = np.unique(np.concatenate(fast))
    places = {"ring": ring, "front": grid["front"], "back": grid["back"], "sleeve_left": sleeves[1], "sleeve_right": sleeves[-1], "rows": zs, "waist": waist_z}
    return net, held, grows, places | hung


# ------------------------------------------------------------------ the fall


def drape(name, start, faces, held, grow, colliders, frames, **cloth):
    """Blender's cloth: `start` falls in its own lengths, longer by the share `grow` at each point; the points `held` stay where they are."""
    import bpy

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, frames
    for i, (c, fs, thick) in enumerate(colliders):
        mesh = bpy.data.meshes.new(f"under{i}")
        mesh.from_pydata((np.asarray(c) * 0.01).tolist(), [], np.asarray(fs).tolist())
        thing = bpy.data.objects.new(f"under{i}", mesh)
        scene.collection.objects.link(thing)
        thing.modifiers.new("hit", "COLLISION")
        thing.collision.thickness_outer, thing.collision.thickness_inner = thick * 0.01, 0.02
        thing.collision.cloth_friction, thing.collision.damping = cloth["friction"], 0.6
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((start * 0.01).tolist(), [], faces.tolist())
    thing = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(thing)
    group = thing.vertex_groups.new(name="held")
    group.add(held.tolist(), 1.0, "REPLACE")
    most = max(float(grow.max()), 1e-6)
    keeps = thing.vertex_groups.new(name="keeps")
    for i, share in enumerate(1 - np.maximum(grow, 0) / most):
        keeps.add([i], float(share), "REPLACE")
    mod = thing.modifiers.new("cloth", "CLOTH")
    s, hit = mod.settings, mod.collision_settings
    s.quality, s.mass = int(cloth["quality"]), cloth["mass"]
    s.bending_model = "ANGULAR"
    s.tension_stiffness, s.compression_stiffness = cloth["stiff"], cloth.get("press", cloth["stiff"])      # `press`: mail pulls taut and pushes together freely
    s.shear_stiffness, s.bending_stiffness = cloth["shear"], cloth["bend"]
    s.tension_damping = s.compression_damping = 8
    s.shear_damping, s.bending_damping = 5, 0.5
    s.air_damping = 2.5
    s.vertex_group_mass, s.pin_stiffness = "held", 5
    s.vertex_group_shrink, s.shrink_min, s.shrink_max = "keeps", -most, 0.0         # shrinking by less than nothing: the cloth grows (the least must be the lower number)
    hit.collision_quality, hit.distance_min = 3, cloth["gap"]
    hit.use_self_collision, hit.self_distance_min, hit.self_friction = True, cloth["self"], 5
    mod.point_cache.frame_start, mod.point_cache.frame_end = 1, frames
    began = time.time()
    for frame in range(1, frames + 1):
        scene.frame_set(frame)
    seen = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    p = np.zeros(len(start) * 3)
    seen.vertices.foreach_get("co", p)
    p = p.reshape(-1, 3) * 100.0
    print(f"## {name}: {len(p)} points, {frames} frames, {time.time() - began:.0f} s, moved {np.abs(p - start).max():.1f}, nan {np.isnan(p).sum()}", flush=True)
    return p


def stretched(p, start, faces):
    e = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    now, cut = (np.linalg.norm(q[e[:, 0]] - q[e[:, 1]], axis=1) for q in (p, start))
    return now / np.maximum(cut, 1e-6) - 1


def inside(p, tree, far=6.0):
    deep = [(Vector(q) - at).dot(way) for q in p for at, way, _, _ in [tree.find_nearest(Vector(q), far)] if at is not None]
    return int((np.array(deep) < 0).sum()), float(-min(min(deep), 0))


def tubes(told):
    """The trousers as the coat's tails meet them: each leg a smooth tube over its folds, with no ledge. Above the tie the folds hang over one
    another, and a tail's corner that slid into that pocket stayed in it and drew the hem up."""
    p = told["trousers"].copy()
    for side in ("left", "right"):
        grid = told[f"trousers_{side}"]
        q = p[grid]
        rows, count = grid.shape
        high = np.linspace(q[0, :, 2].mean(), q[-1, :, 2].mean(), rows)
        order = np.argsort(q[..., 2].mean(1))
        middle = np.column_stack([np.interp(high, q[..., 2].mean(1)[order], q[..., k].mean(1)[order]) for k in (0, 1)])
        every = q.reshape(-1, 3)
        far = np.zeros((rows, count))
        for j, z in enumerate(high):
            near = every[np.abs(every[:, 2] - z) < 2.5]
            off = near[:, :2] - middle[j]
            turn = np.round(np.arctan2(off[:, 1], off[:, 0]) / (2 * np.pi) * count).astype(int) % count
            np.maximum.at(far[j], turn, np.linalg.norm(off, axis=1))
            seen = np.nonzero(far[j])[0]
            far[j] = np.interp(np.arange(count), seen, far[j][seen], period=count)
        for j in range(rows - 2, -1, -1):                       # a leg never narrows upward by more than a hem can slide over
            far[j] = np.maximum(far[j], far[j + 1] - 0.15)
        for j in range(1, rows):
            far[j] = np.maximum(far[j], far[j - 1] - 0.15 * (high[j - 1] - high[j]))
        for _ in range(10):
            far[1:-1] = 0.25 * far[:-2] + 0.5 * far[1:-1] + 0.25 * far[2:]
            far = 0.25 * np.roll(far, 1, 1) + 0.5 * far + 0.25 * np.roll(far, -1, 1)
        first = np.arctan2(*(q[0, 0, :2] - middle[0])[::-1])
        way = np.sign(np.sum(np.sin(np.diff(np.unwrap(np.arctan2(q[0, :, 1] - middle[0, 1], q[0, :, 0] - middle[0, 0]))))))
        turn = first + way * np.arange(count) / count * 2 * np.pi
        own = np.stack([np.interp(turn / (2 * np.pi) * count, np.arange(count), r, period=count) for r in far])
        q[..., 0], q[..., 1] = middle[:, :1] + np.cos(turn) * own, middle[:, 1:] + np.sin(turn) * own
        q[..., 2] = high[:, None]
        p[grid[4:]] = q[4:]
    return p


def form(b, over):
    """The dress form under the tails, as a tailor has it: the surface they hang over, so that their openings stay as they were cut."""
    hang = Hang(b, over, SASH_AT[b.sex])
    zs = np.arange(SASH_AT[b.sex] - 14.0, HEM_AT[1] - 5.0, -1.0)
    rings = []
    for z in zs:
        line = hang.at(max(z, HEM_AT[1]))
        p = pc.along(line, way_of(line), np.arange(96) / 96)
        mid = p.mean(0)
        off = p - mid
        far = np.linalg.norm(off, axis=1, keepdims=True)
        rings.append(np.column_stack([mid + off * (1 - (0.6 + 2.5 * (1 - pc.smooth(zs[0] - z, 0, 10))) / far), np.full(96, z)]))
    p = np.array(rings)
    k = np.arange(p.size // 3).reshape(p.shape[:2])
    faces = np.stack([k[1:], np.roll(k, -1, 1)[1:], np.roll(k, -1, 1)[:-1], k[:-1]], -1).reshape(-1, 4)
    n = np.cross(p.reshape(-1, 3)[faces[0, 2]] - p.reshape(-1, 3)[faces[0, 0]], p.reshape(-1, 3)[faces[0, 3]] - p.reshape(-1, 3)[faces[0, 1]])
    return p.reshape(-1, 3), faces if n @ (p[0, 0] - p[0].mean(0)) > 0 else faces[:, ::-1]


def fall(bodies, work, name, f=2, only=(), tag="", frames=FRAMES, dry=False, **cloth):
    bodies, work = pathlib.Path(bodies), pathlib.Path(work)
    sex, which = name.split("_", 1)
    body = pb.Body(bodies, sex, which)
    m = pc.Measure(body)
    skin = pb.Body(bodies, sex, which, corners=apart(body))
    tree = BVHTree.FromPolygons(skin.corners.tolist(), skin.faces.tolist())
    file = work / f"robe_{name}{tag}.npz"
    told = dict(np.load(file)) if file.is_file() else {}
    numbers = WOOL | cloth
    numbers["mass"] = numbers["mass"] * 4 / f ** 2
    for piece in ("trousers", "coat"):
        if only and piece not in only:
            continue
        net, held, grows, places = trousers_cut(m, skin, f) if piece == "trousers" else coat_cut(m, skin, f, told["trousers"])
        grow = np.zeros(len(net.points))
        grow[list(grows)] = list(grows.values())
        under, all_under = [(skin.corners, skin.faces, 0.10)], tree
        if piece == "coat":
            under.append((tubes(told), told["trousers_faces"], 0.20))
            under.append((*form(skin, told["trousers"]), 0.10))
            all_under = BVHTree.FromPolygons(np.vstack([skin.corners, told["trousers"]]).tolist(), skin.faces.tolist() + (told["trousers_faces"] + len(skin.corners)).tolist())
        start = pc.pushed(net.points, all_under, 0.35)
        if piece == "coat":
            own = np.unique(np.concatenate([places[k][10 * f:].ravel() for k in TAILS]))      # above that the seat is smooth, and they are pushed clear of it
            start[own] = net.points[own]            # they begin clear of the trousers (`Hang`); pushing them out of the trousers' folds dented them
        faces = net.faces
        print(f"## {piece} start: {len(start)} points, inside {inside(start, tree)}, held {len(held)}, grows by up to {grow.max():.2f}", flush=True)
        p = start if dry else drape(piece, start, faces, held, grow, under, frames, **numbers)
        more = stretched(p, start, faces)
        print(f"## {piece} fallen: edges longer than at the start by {np.percentile(more, [1, 5, 50, 95, 99]).round(3)}; inside {inside(p, tree)}", flush=True)
        done = p
        if piece == "trousers":
            between = np.exp(-(p[:, 0] / 4.0) ** 2) * np.exp(-((p[:, 2] - m.crotch + 1.5) / 6.0) ** 2)
            done = pc.evened(p, faces, between, 6 * f)
        done = pc.pushed(done, tree, 0.15)          # out of the skin only: the trousers' folds have faces that look inward, and pushing by them dented the tails
        told = {k: v for k, v in told.items() if not k.startswith(piece)}
        told |= {piece: done, f"{piece}_faces": faces, f"{piece}_start": start, f"{piece}_grow": grow} | {f"{piece}_{k}": v for k, v in places.items()}
    told["fine"] = f
    work.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(file, **told)
    print(f"## written {file}", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    options = dict(w.split("=", 1) for w in words if "=" in w)
    plain = [w for w in words if "=" not in w]
    assert plain[0] == "fall" and all(k in WOOL or k in ("fine", "only", "tag", "frames", "dry") for k in options), words
    for who in plain[3:]:
        fall(plain[1], plain[2], who, int(options.get("fine", 2)), tuple(options["only"].split(",")) if "only" in options else (), options.get("tag", ""),
             int(options.get("frames", FRAMES)), "dry" in options, **{k: float(v) for k, v in options.items() if k in WOOL})
