"""The leather outfit, second design: garments cut close to one body, which FALL onto it and are then read.

    B = python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --geometry --background --factory-startup --python tools/models/player_leather.py --
    B fall <bodies' folder> <work folder> <Sex>_<which> [only=trousers,jacket] [bend=5] [tag=b5]

HOW (the linen's way, `player_clothes.py`): every garment is a grid of rows and columns with constant counts. START is that grid as it
stands before it falls: each row round the body where the leather will lie (`LIES`), with the room the garment is to have there laid in
as more girth (`EASE_LEG`, the jacket's `rooms`), and with shallow waves where a fold belongs (`folds`). Blender's cloth lets it fall
onto the skin IN THE LENGTHS OF START, and what fell is read. Nothing here is a point of the skin pushed outward.

BLENDER 5.3.1 IGNORES A CLOTH'S REST SHAPE KEY. Until 2026-12-31 this file made a second shape, the cut, and gave it to the cloth as its
rest shape; measured on the fallen nets it never acted (fallen edges against START -0.4 to +1.9 %, against that cut -13.6 to +3.7 %,
5th to 95th of all edges, no correlation with it). So there is one shape, START, and every length that matters is in it.

The first design was shells standing 1.7 to 3 cm off an evened body: the owner called it rigid, not form fitting, and
disliked its tails. So: no tails, no tube round the legs, the jacket ends at most 6 cm under the belt line.

Lengths are centimetres, front -Y, left +X. What is written lies in the work folder outside git (`leather_<Sex>_<which><tag>.npz`).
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
    from mathutils.bvhtree import BVHTree
except ImportError:
    BVHTree = None

# ------------------------------------------------------------------ counts that never depend on a body (the game's net; the net that falls is `f` times finer)
HIPS, RISE, BRIDGE, LEG = 56, 9, 7, 30  # trousers: columns round the hips, rows to the crotch, columns between the legs, rows of a leg
WAIST_AT = {"Man": 105.0, "Woman": 106.0}       # the trousers' band; the jacket lies over it
BELT_AT = 100.0                                  # the belt line of both sets
ANKLE_AT = 10.0
ROUND, UNDER, OVER, SLEEVE = 72, 24, 14, 12     # jacket: columns round, rows from hem to armhole, rows from armhole to shoulder, rows of a sleeve
QUARTER, GAP, NECK = ROUND // 4, 2, 7           # columns of a quarter, of half the armhole's floor, of half the neck
HEM_AT = 95.5                                    # the jacket's hem: 6 cm under the belt line, and it follows the hip
OVER_TROUSERS = 0.75                             # where the belt holds the jacket: this far off the skin, over the trousers
SLEEVE_END = 1.0                                 # the sleeve ends at this share of the way from shoulder to elbow
FRONT_SLOPE = 0.4                                # under the bust the front falls back at most this much for each cm down: leather does not creep under it
BETWEEN = 0.6                                    # each thigh's skin is kept this far from the middle, so that two leathers find room there
LIES = 0.3                                       # leather that lies on the skin lies this far off it: the body's 0.10 and the cloth's 0.2 (`CLOTH`, `fall`)
#: THE LEGS' ROOM: how much more round than leather that lies on the skin, by height: (height, share more round). It is laid into
#: START as girth. With none the trousers lay on like rubber leggings and the calf's muscles showed (first falls, 2026-12-31).
EASE_LEG = ((10.0, 0.04), (22.0, 0.08), (35.0, 0.09), (44.0, 0.10), (50.5, 0.12), (58.0, 0.09), (68.0, 0.055), (78.0, 0.055))
CLOTH = {"quality": 12, "mass": 0.4, "stiff": 40, "shear": 12, "bend": 5.0, "gap": 0.002, "self": 0.0015, "friction": 5.0}
FRAMES = 110


def window(z, low, high, soft=2.0):
    return pc.smooth((np.asarray(z, float) - low) / soft) * pc.smooth((high - np.asarray(z, float)) / soft)


def apart(body, room=BETWEEN):
    """The skin the leather falls on: thighs that touch are kept `room` from the middle (`player_clothes.under_skin` with its own room)."""
    c = body.corners.copy()
    leg = (c[:, 2] < 90) & body.trunk
    side = np.where(body.held(("thigh", "calf"), "_l") >= body.held(("thigh", "calf"), "_r"), 1, -1)
    c[:, 0] = np.where(leg & (np.abs(c[:, 1]) < 40), side * np.maximum(c[:, 0] * side, room * pc.smooth(90 - c[:, 2], 0, 8)), c[:, 0])
    return c


def outline(cut, room, middle_x=0.0):
    """A tape's outline round the points `cut` (x, y), `room` further out: from the front's middle over +X, with the way run and the tape's length."""
    line, _ = pc.outline_from_front(cut - [middle_x, 0])
    tape = float(np.linalg.norm(np.diff(line, axis=0), axis=1).sum())
    mid = 0.5 * (line.min(0) + line.max(0))
    out = line - mid
    line = line + out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-6) * room + [middle_x, 0]
    return line, np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]), tape


def both_sides(cut):
    return np.vstack([cut, cut * [-1, 1]])


def standing_off(tape):
    """How far START stands off the skin where no room of its own is given: the same share of every girth."""
    return float(np.clip(0.011 * tape, 0.3, 1.0))


class Cut:
    """A garment as it stands before it falls: its net (START), and the points that are held where they stand."""

    def __init__(self, net):
        self.net, self.held = net, {}


def trousers_cut(m: pc.Measure, skin: pb.Body, f: int):
    """Close trousers from the band to the ankle: `Cut`, and the places of its rows."""
    b, sex = skin, skin.sex
    top_z, low_z = WAIST_AT[sex] + 0.8, m.crotch + 1.5
    net = pc.Net()
    cut = Cut(net)
    zones = trousers_folds(m.crotch)
    around, h, k = HIPS * f, HIPS * f // 2, BRIDGE * f
    ring = np.zeros((RISE * f + 1, around), int)
    for j, z in enumerate(np.linspace(top_z, low_z, RISE * f + 1)):
        body = both_sides(b.cut(z, b.trunk))
        tape = pb.round_of(pb.hull(body))
        room = 0.35 + (standing_off(tape) - 0.35) * pc.smooth((top_z - z) / 5.0)
        line, way, tape = outline(body, room)
        p = pc.along(line, way, np.arange(around) / around)
        p = waved(p, folds(zones, p, z, 1))
        for i in range(around):
            ring[j, i] = net.add((p[i, 0], p[i, 1], z))
    ends = net.points[ring[-1, 0]], net.points[ring[-1, h]]
    dip = 3.5
    bridge = [ring[-1, h]] + [net.add(ends[1] + (ends[0] - ends[1]) * t - np.array([0, 0, dip * np.sin(np.pi * t) ** 0.6])) for t in np.arange(1, k) / k] + [ring[-1, 0]]
    for j in range(RISE * f):
        for i in range(around):
            o = (i + 1) % around
            net.faces.append((ring[j + 1, i], ring[j + 1, o], ring[j, o], ring[j, i]))
    legs = {}
    count = h + k
    zs = np.linspace(low_z, ANKLE_AT, LEG * f + 1)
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
            mid_x = 0.5 * (hull[:, 0].min() + hull[:, 0].max())
            tape = pb.round_of(hull)
            # the leg's room is laid into START itself: where the leather lies, and the ease as more girth
            line, way, tape = outline(body, 0.3 if j > len(zs) - 4 else LIES + float(np.interp(z, *zip(*EASE_LEG, strict=True))) * tape / (2 * np.pi), mid_x)
            line[:, 0] = np.maximum(line[:, 0], 0.3)
            way = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
            mid_y = 0.5 * (line[:, 1].min() + line[:, 1].max())
            turn = np.arctan2(line[:, 0] - mid_x, -(line[:, 1] - mid_y)) % (2 * np.pi)
            start = way[np.argmin(np.abs(turn - (2 * np.pi - 0.75)))] / way[-1]
            blend, keep = pc.smooth(j / (9 * f)), 1 - pc.smooth(j / (4 * f))
            q = pc.along(line, way, (start + share_d * (1 - blend) + np.arange(count) / count * blend) % 1.0)
            straight = d[:, :2] * keep + q * (1 - keep)
            straight = waved(straight, folds(zones, straight, z, 2 if side > 0 else 3))
            straight[:, 0] = np.maximum(straight[:, 0], 0.3)
            for i in range(count):
                grid[j, i] = net.add((side * straight[i, 0], straight[i, 1], z + keep * (d[i, 2] - low_z)))
        for j in range(len(zs) - 1):
            for i in range(count):
                o = (i + 1) % count
                quad = (grid[j + 1, i], grid[j + 1, o], grid[j, o], grid[j, i])
                net.faces.append(quad if side > 0 else quad[::-1])
        legs[side] = grid
    net.done()
    for row in ring[: f + 1]:
        cut.held |= {int(i): net.points[i] for i in row}
    for side in (1, -1):
        for row in legs[side][-3:]:
            cut.held |= {int(i): net.points[i] for i in row}
    cut.crotch = m.crotch
    return cut, {"ring": ring, "left": legs[1], "right": legs[-1], "zs": zs}


def sides_of(p):
    """How much each point of a row lies in front, behind and at the side (0 to 1 each)."""
    x, y = p[:, 0] - 0.5 * (p[:, 0].min() + p[:, 0].max()), p[:, 1] - 0.5 * (p[:, 1].min() + p[:, 1].max())
    far = max(np.abs(y).max(), 1e-6)
    return np.clip(-y / far, 0, 1), np.clip(y / far, 0, 1), np.abs(x) / max(np.abs(x).max(), 1e-6)


def folds(zones, p, z, seed=0):
    """WHERE A FOLD BELONGS START is longer than the body: for a row's points `p` at the height `z`, how far START stands out there.
    Each zone is (from, to, folds, share longer by (front, back, side), how much higher its folds lie for each cm from the body's
    middle). START carries that length as shallow waves, so the slack begins where it belongs; laid flat it stayed pressed together in
    its own plane and never buckled (first and second fall, 2026-12-31). The waves slant and swell unevenly round the row, by `seed`
    and not by the body, so the folds begin in the same places on every body and differ from leg to leg. What they become is the
    fall's doing."""
    sides = sides_of(p)
    out = np.zeros(len(p))
    for n, (low, high, count, share, slant) in enumerate(zones):
        wide = (high - low) / count
        at = z - slant * np.abs(p[:, 0]) + 0.3 * wide * pc.waves(7 * seed + n, len(p), (1, 2, 3))
        more = share(*sides) * window(at, low, high, 1.0) * (1 + 0.3 * pc.waves(7 * seed + n + 50, len(p), (2, 3, 5)))
        out += wide / np.pi * np.sqrt(more) * (1 - np.cos(2 * np.pi * (at - low) / wide))
    return out


def waved(p, out):
    """A row's points (x, y) set `out` further from the row's middle."""
    way = p - p.mean(0)
    return p + way / np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-6) * out[:, None]


def trousers_folds(crotch):
    """Pulls that slant from the crotch up to the hip, creases behind and before the knee, cloth bunched where a boot ends, and above the ankle."""
    return ((crotch - 6.0, crotch + 3.0, 2, lambda front, back, side: 0.08 * front, 0.6),
            (48.0, 59.0, 2, lambda front, back, side: 0.14 * back + 0.08 * front + 0.05 * side, 0.0),
            (42.0, 48.0, 1, lambda front, back, side: 0.12 + 0 * side, 0.0),
            (ANKLE_AT + 1.0, ANKLE_AT + 10.0, 2, lambda front, back, side: 0.13 + 0 * side, 0.25))


def jacket_cut(m: pc.Measure, skin: pb.Body, f: int):
    """A short close jacket with sleeves to the elbow as it stands before it falls: `Cut`, and the places of its rows. Its upper part is laid on the shoulders as the
    linen shirt's is (`player_clothes.shirt_cut`), with a neck that lies at the neck and an armhole at the arm's root."""
    from mathutils import Vector

    b, sex = skin, skin.sex
    n, g, k = QUARTER * f, GAP * f, NECK * f
    around, under, up = ROUND * f, UNDER * f, OVER * f
    under_z = m.armpit - 1.5
    zs = np.linspace(HEM_AT, under_z, under + 1)
    tapes = np.array([pb.round_of(pb.hull(both_sides(b.cut(z, b.trunk)))) for z in zs])
    waist = (zs > 105) & (zs < 122)
    rooms = np.interp(zs, [HEM_AT, BELT_AT - 1, BELT_AT + 1, WAIST_AT[sex] + 2, under_z - 8, under_z - 1], [1.0, OVER_TROUSERS, OVER_TROUSERS, 0.9, 0.9, 0.55])
    waist_z = float(zs[waist][tapes[waist].argmin()])
    net = pc.Net()
    cut = Cut(net)
    ring = np.zeros((under + 1, around), int)
    off = np.minimum(np.abs(np.arange(around) - n), np.abs(np.arange(around) - 3 * n))
    lines = []
    more_folds = max(1, f // 2)                     # A FINER NET CARRIES THE SAME LENGTH IN MORE AND SMALLER FOLDS: leather breaks into many small creases, and a net of 7 mm cannot hold them
    zones = ((BELT_AT + 2.0, waist_z + 6.0, 2 * more_folds, lambda front, back, side: 0.05 * (1 - pc.smooth(front, 0.15, 0.7)), 0.0),      # at the sides and the back of the waist
             (under_z - 7.0, under_z, more_folds, lambda front, back, side: 0.06 * side ** 2, 0.0))                          # under the arm
    for z, room in zip(zs, rooms, strict=True):
        line, way, _ = outline(both_sides(b.cut(z, b.trunk)), room)
        lines.append(pc.along(line, way, np.arange(around) / around))
    for j in range(under - 1, -1, -1):              # from the bust down to the waist the front is a line that falls, not the skin's own
        y, most = lines[j][:, 1], lines[j + 1][:, 1] + FRONT_SLOPE * (zs[j + 1] - zs[j])
        lines[j][:, 1] += pc.smooth(sides_of(lines[j])[0], 0.3, 0.7) * pc.smooth(zs[j], waist_z, waist_z + 6) * (np.minimum(y, most) - y)
    for j, z in enumerate(zs):
        p = waved(lines[j], folds(zones, lines[j], z, 4))
        floor = 1.2 * np.cos(np.pi / 2 * np.minimum(off / (1.6 * g), 1)) ** 2 * pc.smooth(z, under_z - 7, under_z)       # the armhole's floor hangs in a bow
        for i in range(around):
            ring[j, i] = net.add((p[i, 0], p[i, 1], z - floor[i]))
    # THE UPPER PART: front and back, each a patch between the row under the arms, armholes, neck and shoulder seam.
    joint = b.at["upperarm_l"]
    tip = m.ray((joint[0] - 1.5, joint[1], 165), (0, 0, -1)) + (0, 0, 0.5)
    neck = min(np.abs(b.cut(z, b.trunk)[:, 0]).max() for z in np.arange(152.0, 160.0, 0.5))
    side = m.ray((neck + 0.7, b.at["neck_01"][1] - 0.5, 160), (0, 0, -1)) + (0, 0, 0.5)
    front = m.ray((0, -60, b.at["clavicle_l"][2] + 1.0), (0, 1, 0)) + (0, -0.5, 0)
    back = m.ray((0, 60, b.at["neck_01"][2] - 2.0), (0, -1, 0)) + (0, 0.5, 0)
    print(f"## {sex} {b.which}: armpit {m.armpit:.1f}, waist {waist_z:.1f}, neck {neck:.1f}, seam from {side.round(1)} to {tip.round(1)}, front {front.round(1)}, back {back.round(1)}")
    seam = np.linspace(side, tip, n - g - k + 1)
    tops = {}
    for which, middle in (("front", front), ("back", back)):
        t = np.linspace(0, np.pi / 2, k + 1)
        curve = np.stack([side[0] * np.sin(t) ** 0.9, middle[1] + (side[1] - middle[1]) * (1 - np.cos(t)), middle[2] + (side[2] - middle[2]) * (1 - np.cos(t))], 1)
        top = np.vstack([curve, seam[1:]])
        low = pc.net_points(net, ring[-1, : n - g + 1]) if which == "front" else pc.net_points(net, ring[-1, [2 * n - i for i in range(n - g + 1)]])
        v = np.linspace(0, 1, up + 1)
        edge = low[-1] + (tip - low[-1]) * v[:, None]                  # the armhole's edge: up from its floor, a little inward, then out to the shoulder's tip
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
        for j in range(1, up):                      # first onto the breast or the back as it is seen from there, never onto the arm's side
            for i in range(n - g + 1):
                x, y, z = patch[j, i]
                hit = m.ray((x, 60 * way, z), (0, -way, 0))
                patch[j, i, 1] = way * max(y * way, hit[1] * way + 0.55) if abs(hit[1]) < 40 else y
        turns = 13 * f * f                          # (as many as carry as far on this net: evening reaches with the root of its turns)
        for turn in range(turns):                   # laid on the shoulder and drawn even: no place of the cut is crumpled
            even = patch.copy()
            even[1:-1, 1:-1] = 0.25 * (patch[:-2, 1:-1] + patch[2:, 1:-1] + patch[1:-1, :-2] + patch[1:-1, 2:])
            patch = even
            if turn % 4 == 3 or turn == turns - 1:
                patch[1:] = pc.pushed(patch[1:].reshape(-1, 3), m.tree, 0.55).reshape(patch[1:].shape)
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
                    own[j, c] = grid["front"][up, c]      # the shoulder's seam is one line of points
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
    # THE SLEEVES: from the armhole to the elbow. Every thread runs from its place on the armhole to the sleeve's end, so the rows
    # stand close under the arm and wide on the shoulder, as a sleeve's cap does.
    shoulder, elbow = b.at["upperarm_l"], b.at["lowerarm_l"]
    long = float(np.linalg.norm(elbow - shoulder))
    axis = (elbow - shoulder) / long
    e1 = np.array([0, -1.0, 0]) - axis * -axis[1]
    e1 /= np.linalg.norm(e1)
    e2 = np.cross(axis, e1)
    rows = SLEEVE * f
    loops = {1: [grid["front"][j, -1] for j in range(up + 1)] + [grid["back"][j, -1] for j in range(up - 1, -1, -1)] + [ring[-1, i] for i in range(n + g - 1, n - g, -1)],
             -1: [grid["front"][j, 0] for j in range(up + 1)] + [grid["back"][j, 0] for j in range(up - 1, -1, -1)] + [ring[-1, i] for i in range(3 * n - g + 1, 3 * n + g)]}
    count = len(loops[1])
    first = pc.net_points(net, loops[1])
    rel = first - shoulder
    s0 = rel @ axis
    across = rel - np.outer(s0, axis)
    turn = np.unwrap(np.arctan2(across @ e2, across @ e1))
    far0 = np.linalg.norm(across, axis=1)
    even = turn[0] + np.sign(turn[-1] - turn[0]) * 2 * np.pi * np.arange(count) / count
    sleeves = {1: np.zeros((rows + 1, count), int), -1: np.zeros((rows + 1, count), int)}
    told = {}
    for r in range(1, rows + 1):
        t = r / rows
        keep, blend = 1 - pc.smooth(r / (4 * f)), pc.smooth(r / (6 * f))
        s = s0 + (SLEEVE_END * long - s0) * t
        angle = turn * (1 - blend) + even * blend
        way = np.outer(np.cos(angle), e1) + np.outer(np.sin(angle), e2)
        base = shoulder + np.outer(s, axis)
        far = np.zeros(count)
        for i in range(count):
            hit = m.tree.ray_cast(Vector(base[i]), Vector(way[i]))
            far[i] = np.clip(hit[3] if hit[0] is not None else 8.0, 2.5, 8.0)
        for _ in range(2):                          # one ray's hollow is not the arm's outline
            far = np.maximum(far, 0.5 * (np.roll(far, 1) + np.roll(far, -1)))
        room = 0.3 if r > rows - 3 else 0.4
        more = 0.12 * float(window(t, 0.58, 0.96, 0.05))            # two cross folds above the elbow, all round the arm (four smaller ones on the finer net)
        fold = 0.19 / more_folds
        if more_folds == 1:
            room += fold * (SLEEVE_END * long - s0.mean()) / np.pi * np.sqrt(more) * (1 - np.cos(2 * np.pi * (t - 0.58) / fold)) if 0.58 < t < 0.96 else 0.0
        else:                                       # ON THE FINER NET THEY ARE NO RINGS: each slants round the arm, swells and fades, and no two lie the same way apart
            u = t + 0.6 * fold * pc.waves(61, count, (1, 2, 3)) + 0.25 * fold * np.sin(2 * np.pi * t / 0.31 + 1.3)
            share = 0.12 * window(u, 0.58, 0.96, 0.05) * np.clip(0.6 + 0.5 * pc.waves(67, count, (2, 3, 5)), 0.1, 1.2)
            room = room + fold * (SLEEVE_END * long - s0.mean()) / np.pi * np.sqrt(share) * (1 - np.cos(2 * np.pi * (u - 0.58) / fold))
        told[r] = base + way * (keep * far0 + (1 - keep) * (far + room))[:, None]
    for side_ in (1, -1):
        mirror = np.array([side_, 1, 1])
        sleeves[side_][0] = loops[side_]
        for r in range(1, rows + 1):
            sleeves[side_][r] = [net.add(q * mirror) for q in told[r]]
        q = sleeves[side_]
        for r in range(rows):
            for i in range(count):
                o = (i + 1) % count
                quad = (q[r, i], q[r, o], q[r + 1, o], q[r + 1, i])
                net.faces.append(quad if side_ > 0 else quad[::-1])
    net.done()
    middle = net.points[sleeves[1][rows // 2]]
    out = middle - middle.mean(0)
    if (pb.normals_of(net.points, net.faces)[sleeves[1][rows // 2]] * out).sum() < 0:      # the sleeves' faces look outward like all others
        first_face = len(net.faces) - 2 * rows * count
        net.faces[first_face:] = net.faces[first_face:, ::-1]
    seam_row = grid["front"][up]
    for i in np.concatenate([seam_row[half + k: half + k + 5 * f], seam_row[half - k - 5 * f + 1: half - k + 1]]):
        cut.held[int(i)] = net.points[i]
    for side_ in (1, -1):
        for row in sleeves[side_][-2:]:
            cut.held |= {int(i): net.points[i] for i in row}
    return cut, {"ring": ring, "front": grid["front"], "back": grid["back"], "sleeve_left": sleeves[1], "sleeve_right": sleeves[-1], "rows": zs, "waist": waist_z}


def drape(name, start, faces, held, colliders, frames, gather=2, **cloth):
    """Blender's cloth: `start` falls in its own lengths; the points `held` {number: place} stay. `player_clothes.drape` with the
    numbers of leather, and with the friction on what it falls on given (the linen's 12 held slack where START had put it)."""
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
        thing.collision.thickness_outer = thick * 0.01
        thing.collision.thickness_inner = 0.02
        thing.collision.cloth_friction = cloth["friction"]
        thing.collision.damping = 0.6
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((start * 0.01).tolist(), [], faces.tolist())
    thing = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(thing)
    thing.shape_key_add(name="Basis")
    to = thing.shape_key_add(name="to")
    goal = start.copy()
    for i, at in held.items():
        goal[i] = at
    to.data.foreach_set("co", (goal * 0.01).ravel())
    to.value = 0.0
    to.keyframe_insert("value", frame=1)
    to.value = 1.0
    to.keyframe_insert("value", frame=gather)
    group = thing.vertex_groups.new(name="held")
    group.add(list(held), 1.0, "REPLACE")
    mod = thing.modifiers.new("cloth", "CLOTH")
    s, hit = mod.settings, mod.collision_settings
    s.quality, s.mass = int(cloth["quality"]), cloth["mass"]
    s.bending_model = "ANGULAR"
    s.tension_stiffness = s.compression_stiffness = cloth["stiff"]
    s.shear_stiffness, s.bending_stiffness = cloth["shear"], cloth["bend"]
    s.tension_damping = s.compression_damping = 8
    s.shear_damping, s.bending_damping = 5, 0.5
    s.air_damping = 2.5
    s.vertex_group_mass = "held"
    s.pin_stiffness = 5
    hit.collision_quality = 3
    hit.distance_min = cloth["gap"]
    hit.use_self_collision = True
    hit.self_distance_min = cloth["self"]
    hit.self_friction = 5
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
    """How much longer each edge of the fallen net is than it stood in START."""
    e = np.unique(np.sort(np.vstack([faces[:, [k, (k + 1) % 4]] for k in range(4)]), 1), axis=0)
    now, before = (np.linalg.norm(q[e[:, 0]] - q[e[:, 1]], axis=1) for q in (p, start))
    return now / np.maximum(before, 1e-6) - 1


def inside(p, tree, far=6.0):
    """How many points lie inside the skin, and how deep the deepest."""
    from mathutils import Vector

    deep = []
    for q in p:
        at, n, _, _ = tree.find_nearest(Vector(q), far)
        if at is not None:
            deep.append((Vector(q) - at).dot(n))
    deep = np.array(deep)
    return int((deep < 0).sum()), float(-min(deep.min(), 0))


def fall(bodies, work, name, f=2, only=(), tag="", frames=FRAMES, **cloth):
    bodies, work = pathlib.Path(bodies), pathlib.Path(work)
    sex, which = name.split("_", 1)
    body = pb.Body(bodies, sex, which)
    m = pc.Measure(body)
    skin = pb.Body(bodies, sex, which, corners=apart(body))
    tree = BVHTree.FromPolygons(skin.corners.tolist(), skin.faces.tolist())
    file = work / f"leather_{name}{tag}.npz"
    told = {k: v for k, v in np.load(file).items() if not k.endswith("_cut")} if file.is_file() else {}       # (files of before 2026-12-31 hold a cut that never acted)
    numbers = CLOTH | cloth
    numbers["mass"] = numbers["mass"] * 4 / f ** 2
    numbers["self"] = numbers["self"] * 2 / f        # THE CLOTH KEEPS ITSELF APART BY LESS THAN ITS OWN EDGES ARE LONG: at 1.5 mm on a net of 3.5 mm every
    #                                                  edge shorter than 3 mm was pushed out to 3 (measured 2026-12-31: 5 to 9 % of the edges over 4 % longer than START)
    if not only or "trousers" in only:
        cut, places = trousers_cut(m, skin, f)
        net = cut.net
        start = pc.pushed(net.points, tree, 0.3)
        held = {i: start[i] for i in cut.held}
        print(f"## trousers start: {len(start)} points, inside the skin {inside(start, tree)}, held {len(held)}", flush=True)
        p = drape("trousers", start, net.faces, held, [(skin.corners, skin.faces, 0.10)], frames, gather=2, **numbers)
        more = stretched(p, start, net.faces)
        print(f"## trousers fallen: edges longer than in START by {np.percentile(more, [5, 50, 95, 99]).round(3)}, over 4 %: {(more > 0.04).mean():.3f}; inside the skin {inside(p, tree)}", flush=True)
        between = np.exp(-(p[:, 0] / 4.0) ** 2) * np.exp(-((p[:, 2] - m.crotch + 1.5) / 6.0) ** 2)
        done = pc.pushed(pc.evened(p, net.faces, between, 6 * f), tree, 0.15)
        told |= {"trousers": done, "trousers_fallen": p, "trousers_faces": net.faces, "trousers_start": start} | {f"trousers_{k}": v for k, v in places.items()}
    if not only or "jacket" in only:
        cut, places = jacket_cut(m, skin, f)
        net = cut.net
        under = [(skin.corners, skin.faces, 0.10), (told["trousers"], told["trousers_faces"], 0.15)]
        both = BVHTree.FromPolygons(np.vstack([skin.corners, told["trousers"]]).tolist(), skin.faces.tolist() + (told["trousers_faces"] + len(skin.corners)).tolist())
        start = pc.pushed(net.points, both, 0.3)
        held = {i: start[i] for i in cut.held}
        print(f"## jacket start: {len(start)} points, inside the skin {inside(start, tree)}, held {len(held)}", flush=True)
        p = drape("jacket", start, net.faces, held, under, frames, gather=2, **numbers)
        more = stretched(p, start, net.faces)
        print(f"## jacket fallen: edges longer than in START by {np.percentile(more, [5, 50, 95, 99]).round(3)}, over 4 %: {(more > 0.04).mean():.3f}; inside the skin {inside(p, tree)}", flush=True)
        told |= {"jacket": pc.pushed(p, both, 0.15), "jacket_fallen": p, "jacket_faces": net.faces, "jacket_start": start} | {f"jacket_{k}": v for k, v in places.items()}
    if not only or "trousers" in only:
        told["fine"] = f
    if not only or "jacket" in only:
        told["jacket_fine"] = f                     # the jacket may fall on a finer net than the trousers
    work.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(file, **told)
    print(f"## written {file}", flush=True)


if __name__ == "__main__" and "--" in sys.argv:
    words = sys.argv[sys.argv.index("--") + 1:]
    options = dict(w.split("=", 1) for w in words if "=" in w)
    plain = [w for w in words if "=" not in w]
    if plain[0] == "fall":
        cloth = {k: float(v) for k, v in options.items() if k in CLOTH}
        assert all(k in CLOTH or k in ("fine", "only", "tag", "frames") for k in options), options
        for name in plain[3:]:
            fall(plain[1], plain[2], name, int(options.get("fine", 2)), tuple(options.get("only", "").split(",")) if options.get("only") else (), options.get("tag", ""), int(options.get("frames", FRAMES)), **cloth)
