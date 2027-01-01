"""Shell and thorns, look 5 of the worn gear: all seven pieces on a body.

`build(body, trousers)` answers `player_shell.Parts.all`. Runs inside Blender. What is a shell or a thorn is made in `player_shell.py`; here is where
each one lies, and what it lies on. THE SEVEN PIECES: HEAD (Casque: one domed shell with a middle ridge and a blunt horn, a small
nape shell, two cheek shells, black behind every gap), SHOULDERS (Spaulders: three shells a side, five thorns), CHEST (Carapace: two wing cases,
a breast shell, five belly bands, all on a close jerkin laced at the sides; the sleeve with three narrow bands on the upper arm; the wound
neck cloth), HANDS (Cerements: linen wound to the elbow, one long shell on the outer forearm, a sting on each knuckle), BELT (Baldric: belt,
a slanting strap, a clasp like closed jaws), PANTS (Faulds: close leather trousers, two shells on the OUTSIDE of each thigh hung on straps, a
knee shell) and BOOTS (Treads: leather, a ridged shell on shin and toe, one spur).

Lengths are centimetres, front -Y, left +X. The right side is made on the body turned over, with other seeds.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import player_mail_laid as ml  # noqa: E402
import player_shell as ps  # noqa: E402
from player_shell import Shell, bump, by_length, calmed, cubic, eased, pitted, quiet, rough, stiff, unit  # noqa: E402

try:
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
except ImportError:
    Vector = BVHTree = None

SLOTS = ("HEAD", "SHOULDERS", "CHEST", "HANDS", "BELT", "PANTS", "BOOTS")
BOOT_TOP = 42.0
ARM_BANDS = ((24.0, 29.6), (28.0, 33.4), (31.8, 37.0))          # the narrow bands on the sleeve, cm along shoulder and arm


def cloth(parts, slot, name, kind, points, inside, side=1, lift=ps.UNDER, folds=0.16, size=0.25, seed=5):
    """A close garment on a table of points: a little uneven, looking away from `inside` (points that fit the table)."""
    n = ps.normals_of_grid(points)
    n = n * np.sign((n * (points - inside)).sum())
    u, v = np.meshgrid(np.arange(points.shape[1]) * size, np.arange(points.shape[0]) * size)
    points = points + n * (folds * rough(u, 1.8 * v, 7.0, seed, 3) + lift)[..., None]
    parts.add(slot, name, kind, points.reshape(-1, 3), ml.outward(points.reshape(-1, 3), Shell.quads(*points.shape[:2]), n.reshape(-1, 3)), side=side)
    return points


def finer(table, rows, columns):
    i, j = np.meshgrid(np.linspace(*rows), np.linspace(*columns), indexing="ij")
    return cubic(table, i, j)


# ---------------------------------------------------------------- CHEST, SHOULDERS


def jerkin(parts, m):
    """Close dark leather with laced sides, and the wound neck cloth."""
    low = ps.LINES[m.sex]["belt"] - 7.0
    table = m.trunk_points(calmed(m.trunk, 3))
    p = finer(table, (low - m.zs[0], 63, 280), (0, len(m.turns) - 1, 420))
    cloth(parts, "CHEST", "jerkin", "leather", p, p.mean((1), keepdims=True))
    for side in (1, -1):
        flat = table[:63] * (side, 1, 1)
        points, lengths = by_length(flat if side > 0 else table[:63], int(np.argmin(np.abs(m.turns))))
        ground = points + ps.normals_of_grid(points) * np.sign((ps.normals_of_grid(points) * (points - points.mean(1, keepdims=True))).sum()) * 0.5
        at = 21.5 * ps.LINES[m.sex]["wide"] * side
        zs = np.arange(ps.LINES[m.sex]["belt"] + 5.0, 131.0, 2.3)
        for way in (1, -1):
            x = at + 1.3 * way * np.where(np.arange(len(zs)) % 2, 1, -1)
            q = np.linspace(0, len(zs) - 1, 220)
            line = cubic(ground, np.interp(q, np.arange(len(zs)), zs) - m.zs[0], np.interp(q, np.arange(len(zs)), x) - lengths[0])
            parts.add("CHEST", f"lace{side}{way}", "strap", *ml.rod(line, 0.16))
    turns, high = np.meshgrid(np.linspace(0, len(m.turns) - 1, 500), np.linspace(0, 1, 150))
    slant = 0.10 * np.sin(np.radians(3.0 * turns) + 0.7) + 0.05 * np.sin(np.radians(6.0 * turns))
    a = np.interp(turns, np.arange(len(m.turns)), m.turns)
    z = 148.5 + 9.3 * high
    r = cubic(calmed(m.trunk, 4)[:, :, None], z - m.zs[0], turns)[..., 0]
    r = r + 0.35 + 0.7 * np.abs(np.sin(np.pi * 3.0 * (high + slant))) ** 0.7 + 0.25 * rough(12 * np.cos(a), 12 * np.sin(a) + 30 * high, 3.0, 77) + 0.35 * (1 - high) ** 2
    p = np.stack([np.sin(a) * r, np.interp(z, m.zs, m.middle) + np.cos(a) * r, z], 2)
    cloth(parts, "CHEST", "neckcloth", "linen", p, p.mean(1, keepdims=True), size=0.2)


def breast(m, table, side, seed):
    """One of the two plates of a beetle's underside. They meet on a low keel, the left one a centimetre over the right; lines of growth run
    outward and down from the keel, and the lower edges make a shallow V over the first band. One smooth curve over the bust, no cups."""
    points, lengths = by_length(table[:63], table.shape[1] // 2)
    high, low = ps.LINES[m.sex]["breast"]
    wide, over = 17.6 * ps.LINES[m.sex]["wide"], side > 0
    waist = 0.66 if m.sex == "Woman" else 0.80
    down = np.linspace(0, 1, 201)
    edge = calmed(np.interp(down, (0, 0.18, 0.42, 0.62, 1.0), (0.84, 0.90, 1.0, 0.98, waist))[:, None], 300)[:, 0]

    def where(s, t):
        u, d = (s + 1) / 2, (t + 1) / 2
        inner = (-1.3 + 0.7 * d if over else -0.5 + 0.35 * d) + 0.18 * quiet(d * 24, 0 * d, 7.0, seed + 1)
        outer = wide * np.interp(d, down, edge) + (0.0 if over else 0.35 * np.sin(5 * d))
        x = inner + u * (outer - inner)
        z = high - (0.6 + 1.9 * u**2) + (0.0 if over else 0.35) - d * (high - low - 1.9 * u**2 - 0.6 + (2.3 if over else 1.5) * np.clip(1 - u, 0, 2) ** 1.2 - 1.3 * u**2)
        return cubic(points, z - m.zs[0], side * x - lengths[0])

    def sculpt(x, y, s, t):
        u = (s + 1) / 2 * wide
        keel = np.exp(-np.clip(u - 0.9, 0, None) / 1.5) * eased(1 - np.abs(t), 0.03, 0.35)
        run = -y + 0.55 * u - 0.012 * u**2 + 0.55 * quiet(x, y, 6.0, seed + 2)                 # the lines of growth: outward and down
        rng = np.random.default_rng(seed + 3)
        edges = np.cumsum(rng.uniform(0.7, 2.5, 40)) - 22.0
        k = np.clip(np.searchsorted(edges, run), 1, 39)
        saw = (run - edges[k - 1]) / (edges[k] - edges[k - 1])
        reach = rng.uniform(0.35, 1.0, 41)[k] * eased(quiet(x, y, 5.5, seed + 4), -0.9, 0.2) * eased(u, 0.8, 2.6)
        step = reach * eased(saw, 0.0, 0.12) * (1 - eased(saw, 0.25, 1.0))
        pits = pitted(x, y, 0.60, seed + 5) * eased(quiet(x, y, 5.0, seed + 6), -0.1, 0.8) * eased(u, 2.0, 5.0)
        hollow = bump(u - 3.2 - 0.4 * t, 1.5) * eased(1 - np.abs(t), 0.1, 0.5)
        return 0.62 * keel - 0.16 * hollow + 0.085 * step - 0.030 * pits, np.maximum(0.6 * reach * (1 - eased(saw, 0.0, 0.07)), 0.8 * pits), np.maximum(0.8 * keel, 0.5 * step)

    def off(s, t):
        dome = np.clip(1 - s**2, 0, 1) * np.clip(1 - t**2, 0, 1)
        return 0.85 + 0.45 * dome + 1.15 * eased(t, 0.0, 1.0) + (1.0 * (1 - eased(s, -0.8, 0.6)) if over else 0.0)
    plate = Shell("breast", (wide / 2 + 0.3, (high - low) / 2 + 0.8), where, off, sculpt, seed, corner=3.0 if over else 3.4, chips=5, step=0.075, edge=0.34, square=True, inside=(0.0, m.middle[40], 133.0), spots=5, pale=lambda s, t: 0.8 * (1 - eased(t, -0.2, 0.6)))
    there = np.where(np.abs(plate.points[:, 0]) > 4.5, plate.points[:, 1], 99.0).argmin()          # no blotch on the foremost place of the breast
    plate.marks["spot"] = plate.marks["spot"] * eased(np.linalg.norm(plate.points - plate.points[there], axis=1), 4.2, 5.6)
    return plate


def arm_band(m, table, number, seed):
    """A narrow band on the outer side of the upper arm."""
    points, lengths = by_length(table[:44], int(np.argmin(np.abs(m.rounds))))
    start, end = ARM_BANDS[number]
    wide = (7.8, 7.3, 6.8)

    def sculpt(x, y, s, t):
        fold = bump(y + 0.3 * quiet(x, 0 * x, 4.0, seed + 1), 0.55)
        return 0.16 * fold - 0.018 * np.clip(quiet(x, y, 0.34, seed + 2), 0.35, 1), 0.5 * bump(np.abs(y) - 1.0, 0.2), 0.7 * fold
    return Shell(f"armband{number}", (wide[number], (end - start) / 2), lambda s, t: cubic(points, start + (t + 1) / 2 * (end - start) + 0.5 * s**2, s * wide[number] - lengths[0]),
                 lambda s, t: 0.75 + 1.0 * eased(t, -1, 1), sculpt, seed, corner=4.0, chips=3, step=0.065, outward=-1, spots=1)


def shoulder(parts, m, side, own):
    table = m.arm_points(stiff(m.shoulder, 12))
    rng = np.random.default_rng(71 + own)
    for k in range(3):
        shell = ps.spaulder(m, table, k, 201 + 10 * k + own)
        thorns = []
        for i, (_, t, s, long, broken) in enumerate([q for q in ps.SPIKES if q[0] == k]):
            x, y = (s + rng.uniform(-0.05, 0.05)) * ps.SPAULDER[k][1], (t + rng.uniform(-0.06, 0.06)) * (ps.SPAULDER[k][0][1] - ps.SPAULDER[k][0][0]) / 2
            long = long * (rng.uniform(0.9, 1.0) if long > 6.5 else rng.uniform(0.9, 1.12))
            shell.swell(x, y, 1.0 + 0.19 * long, 0.18 + 0.085 * long)
            at, out = shell.nearest_to(x, y)
            thorns.append(ps.spike(at - out * 0.30, unit(out + (0.45, 0.45 + 0.25 * s, 0.0)), np.array([0.1, 1.0, 0.25]), long, 301 + 10 * k + i + own, broken, root=shell.place_at(x, y)))
        parts.shell("SHOULDERS", shell, side, thorns)


def chest(parts, m, side, own):
    parts.shell("CHEST", ps.wing_case(m, m.trunk_points(stiff(m.trunk, 26, True)), 101 + own), side)
    p = finer(m.arm_points(calmed(m.sleeve, 2) + 0.12), (8, len(m.path) - 1, 260), (0, len(m.rounds) - 1, 200))
    cloth(parts, "CHEST", f"sleeve{side}", "linen", p, p.mean(1, keepdims=True), side, size=0.2)
    table = m.arm_points(stiff(m.sleeve, 8, True))
    for k in range(3):
        parts.shell("CHEST", arm_band(m, table, k, 601 + 10 * k + own), side)
    line, outs = [], []                                     # the strap that joins breast shell and wing case over the shoulder
    for a in np.radians(np.linspace(-74, 62, 60)):
        way = np.array([0.0, np.sin(a), np.cos(a)])
        hit = m.whole_tree.ray_cast(Vector((8.6, m.middle[52], 136.0)) + Vector(way) * 40, -Vector(way), 40)
        if hit[0] is not None:
            line.append(np.array(hit[0]) + way * (0.35 - 0.9 * eased(hit[0][2], 147.6, 149.6)))             # deeper where the neck cloth lies over it
            outs.append(way)
    parts.add("CHEST", f"holder{side}", "strap", *ml.strap(calmed(np.array(line), 0) * (side, 1, 1), np.array(outs), 2.6, 0.05, 0.25))
    if side > 0:
        skin = m.p                              # thin linen right on the skin, so that none shows between jerkin and sleeve
        outs = np.zeros_like(skin)
        for a, b, c in ((0, 1, 2), (0, 2, -1)):
            f = m.faces[:, (a, b, c)]
            n = np.cross(skin[f[:, 1]] - skin[f[:, 0]], skin[f[:, 2]] - skin[f[:, 0]])
            for k in range(3):
                np.add.at(outs, f[:, k], n)
        near = (np.abs(skin[:, 0]) < 32) & (skin[:, 2] > 112) & (skin[:, 2] < 150)
        parts.add("CHEST", "shirt", "linen", skin + 0.12 * unit(outs), m.faces[near[m.faces].all(1)])
        jerkin(parts, m)
        front = m.trunk_points(stiff(m.trunk, 26, True))
        half = front.shape[1] // 2                         # laid out anew with the front's middle, where the table closes, in its middle
        front = np.concatenate([front[:, half:-1], front[:, : half + 1]], 1)
        for way, seed in ((1, 451), (-1, 471)):
            plate = breast(m, front, way, seed)
            parts.add("CHEST", f"breast{way}", "shell", plate.points, plate.faces, plate.marks, plate.place)
        for k in range(5):
            parts.shell("CHEST", ps.belly_band(m, front, k, 401 + 10 * k))
        points, lengths = by_length(m.trunk_points(calmed(m.trunk, 4))[:63], int(np.argmin(np.abs(m.turns))))
        rng = np.random.default_rng(9)
        z, x = rng.uniform(ps.LINES[m.sex]["belt"] + 2, 146, 3000), rng.normal(0, 0.75, 3000)
        kept = eased(quiet(z, 0 * z, 3.0, 3), -0.7, 0.3) > rng.uniform(0, 1, len(z)) * 0.9
        at = cubic(points, z[kept] - m.zs[0], x[kept] - lengths[0])
        parts.add("CHEST", "hair", "hair", *ps.hairs(at + (0, ps.UNDER, 0), np.tile((0.0, 1.0, 0.0), (len(at), 1)), 1.25, 4))


# ---------------------------------------------------------------- HEAD


NECK = 157.8                        # the top of the wound cloth in the nape
#: the casque is ONE shell of strips that run from its front edge over its middle to its back edge; the strips go from the crown (0) down
#: over the ear to the tip at the chin's corner (1). Places: (degrees round from the front, height: 0 the chin, 1 the eye), or on the cap
#: (degrees round, degrees up from the head's middle)
STRIPS = (0.0, 0.20, 0.38, 0.52, 0.66, 0.80, 0.92, 1.0)
FRONT = (("up", 0, 0), ("up", 27, 3.0), ("up", 52, -2.0), ("at", 69, 1.16), ("at", 77, 0.86), ("at", 68, 0.57), ("at", 47, 0.33), ("at", 27, 0.215))
MIDDLE = (("over", 0, 0), ("over", 0, 38), ("over", 0, 66), ("at", 97, 1.10), ("at", 99, 0.76), ("at", 84, 0.42), ("at", 54, 0.21), ("at", 31, 0.145))
BACK = (("back", 180, 3.0), ("back", 152, 1.0), ("back", 134, -6.0), ("at", 127, 0.92), ("at", 121, 0.60), ("at", 101, 0.25), ("at", 62, 0.06), ("at", 31, 0.06))
#: a stag beetle's two pincers on the brow: (to the side, up, cm) in their own leaning plane, and the tooth (share of the length, cm); not alike
PINCERS = {1: (((1.9, -0.6), (2.7, 1.3), (5.0, 3.0), (7.9, 4.8), (9.3, 7.2), (8.9, 9.5), (7.0, 11.0), (5.0, 11.4)), 0.66, 2.3),
           -1: (((1.9, -0.6), (2.8, 1.2), (5.2, 2.7), (7.9, 4.3), (9.0, 6.6), (8.4, 8.8), (6.6, 10.2), (4.6, 10.3)), 0.63, 1.9)}


def casque(parts, body):
    """One shell for cap, temple and cheek, as on a burgonet, that ends in a point at the chin's corner; two stag beetle pincers that grow out of it
    over the brow; three narrow bands in the nape. The face stays open: eyes, nose, mouth and chin are the person's own."""
    face = ml.face_of(body)
    zs = np.arange(face["chin"] - 2.9, body.corners[:, 2].max() - 1.5, 0.75)
    turn = np.linspace(-np.pi, np.pi, 97)                       # from the nape over the right cheek to the front (0), and on over the left
    far, mids = np.zeros((len(zs), 97)), np.zeros(len(zs))
    for i, z in enumerate(zs):
        mid, r = ml.head_outline(body, z)
        mids[i], far[i] = mid[1], np.interp(turn % (2 * np.pi), np.arange(97) / 96 * 2 * np.pi, np.append(r, r[0]))
    mids = calmed(mids[:, None], 6)[:, 0]

    def round_(r):
        return np.stack([np.sin(turn) * r, mids[:, None] - np.cos(turn) * r, np.broadcast_to(zs[:, None], r.shape)], 2)

    def row(z):
        return (z - zs[0]) / 0.75
    middle = np.array([0.0, mids[len(mids) // 2] + 0.3, face["eye"] + 0.3])
    brow = float(np.degrees(np.arcsin((face["brow"] + 0.9 - middle[2]) / 9.3)))
    outline = round_(np.maximum(calmed(far, 3, True), far))

    def way_to(kind, a, b):
        if kind == "over":
            return np.array([np.sin(np.radians(b)), 0.06, np.cos(np.radians(b))])
        if kind == "at":
            p = cubic(outline, np.array([row(face["chin"] + b * (face["eye"] - face["chin"]))]), np.array([(a + 180.0) / 360 * 96]))[0]
            return unit(p - middle)
        a, b = np.radians(a), np.radians(b + (brow if kind == "up" else 0.0))
        return np.array([np.sin(a) * np.cos(b), -np.cos(a) * np.cos(b), np.sin(b)])
    v, u = np.linspace(-1.08, 1.08, 173), np.linspace(-1.16, 1.16, 93)                # a margin all round: a grown edge reaches a little past its line
    lines = []
    for own in (FRONT, MIDDLE, BACK):                           # each edge as ways from the head's middle, along all strips
        knots = np.array([way_to(*k) for k in own])
        knots = np.vstack([knots, knots[-1] + 1.25 * (knots[-1] - knots[-2])])
        q = np.stack([np.interp(np.abs(v), (*STRIPS, 1.10), knots[:, k]) for k in range(3)], 1) * np.stack([np.sign(v), 0 * v + 1, 0 * v + 1], 1)
        held = q[[0, -1]].copy()
        for _ in range(26):
            q[1:-1] = 0.25 * q[:-2] + 0.5 * q[1:-1] + 0.25 * q[2:]
            q[[0, -1]] = held
        if own is FRONT:
            q[:, 2] -= 0.065 * bump(v, 0.05)                    # a small point between the brows
        lines.append(unit(q))
    f, m_, k_ = (q[:, None] for q in lines)
    ways = unit(f * (u * (u - 1) / 2)[None, :, None] + m_ * (1 - u**2)[None, :, None] + k_ * (u * (u + 1) / 2)[None, :, None])
    r = np.full(ways.shape[:2], np.nan)
    for i, j in np.ndindex(r.shape):
        hit = body.skin_tree.ray_cast(Vector(middle + ways[i, j] * 15), Vector(-ways[i, j]), 15)          # from close by: the shoulders are not meant
        if hit[0] is not None:
            r[i, j] = 15 - hit[3]
    r = ps.filled(r)
    r = 0.5 * (r + r[::-1])
    skin_ = calmed(r, 2)
    for _ in range(60):                                         # the ear is taken up into one long swelling, no pad of its own: a cloth drawn taut over it
        r = np.maximum(calmed(r, 4), skin_)
    r = calmed(r, 10)
    r = r + calmed(np.maximum(skin_ - r, 0), 6)
    net = middle + ways * r[..., None]
    tall = 0.5 / 1.16 * np.linalg.norm(np.diff(net, axis=1), axis=2).sum(1)
    along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(net[:, 46], axis=0), axis=1))])
    along = along - along[86]

    def read(table, s, t):
        return cubic(table, (s + 1.08) / 2.16 * 172, (t + 1.16) / 2.32 * 92)

    def where(s, t):
        return read(net, s, t)

    def laid(s, t):
        return np.interp(s, v, along), t * np.interp(s, v, tall)

    def shield_sculpt(x, y, s, t):
        front = 1 - eased(y, -9.0, 3.0)
        cheek = eased(np.abs(s), 0.42, 0.66)
        ridge = bump(x + 0.15 * quiet(y, 0 * y, 5.0, 711), 0.65 + 0.9 * front) * eased(1 - np.abs(t), 0.02, 0.2)
        pit = bump(np.hypot((np.abs(x) - 4.2 - 0.25 * np.sign(x)) / 1.6, (y + 1.0 - 0.5 * np.sign(x)) / 3.2), 1.0)
        creased = pit * np.abs(quiet(x + 0.4 * y, 0.35 * y, 0.55, 713))                    # wrinkled, as beside a rhinoceros beetle's horn
        lines = y + 0.035 * x**2 + 0.5 * quiet(x, y, 5.0, 714)
        edges = np.cumsum(np.random.default_rng(715).uniform(0.5, 1.9, 60)) - 34.0
        k = np.clip(np.searchsorted(edges, lines), 1, 59)
        saw = (lines - edges[k - 1]) / (edges[k] - edges[k - 1])
        reach = eased(quiet(x, y, 4.5, 716), -0.5, 0.5) * eased(np.abs(x), 1.0, 2.2) * (1 - pit) * eased(y, -4.0, 0.0) * (1 - cheek)
        step = reach * eased(saw, 0.0, 0.15) * (1 - eased(saw, 0.3, 1.0))
        keel = bump(t + 0.10 + 0.05 * quiet(x, 0 * x, 6.0, 717), 0.20) * eased(np.abs(s), 0.30, 0.55) * (1 - eased(np.abs(s), 0.86, 0.99))       # one low keel runs from the temple into the tip
        return 0.48 * ridge - 0.38 * pit + 0.15 * creased + 0.032 * step + 0.20 * keel, np.maximum(0.55 * creased, 0.15 * reach * (1 - eased(saw, 0, 0.1))), np.maximum(0.9 * ridge, 0.7 * keel)
    cap = Shell("shield", (float(np.interp(1.0, v, along)), float(tall[86])), where, lambda s, t: 0.78 + 0.35 * np.clip(1 - s**2 / 0.25, 0, 1) - 0.15 * eased(np.abs(s), 0.8, 1.0) - 0.38 * eased(t, 0.45, 0.95) * (1 - eased(np.abs(s), 0.3, 0.5)), shield_sculpt, 701, corner=3.2, chips=6, step=0.07, inside=middle, spots=9, laid=laid, turned_in=lambda s: np.clip(np.interp(s, v, tall) / 4.0 - 0.15, 0.12, 1.0))
    flat_y = -0.55 * float(tall[86])
    at, out = cap.nearest_to(0.0, flat_y)
    at, out = at * (0, 1, 1), unit(out * (0, 1, 1))
    root = cap.place_at(0.0, flat_y)
    rise = unit(out + (0, 0, 0.45))

    def foot(c):
        return 1.25 * (1 - 0.05 * c) + 0.85 * np.exp(-c / 0.8)
    cap.grow_out(at - 0.2 * rise, rise, foot, 721, top=1.7, half=2.3)
    parts.shell("HEAD", cap, 1)
    print(f"## built casque: half width {np.abs(cap.points[:, 0]).max():.1f} cm, the ears {np.abs(body.corners[body.corners[:, 2] > face['chin'] + 2][:, 0]).max():.1f}, at the ear {2 * np.interp(0.60, v, tall):.1f} broad, at the tip {2 * np.interp(0.96, v, tall):.1f}")
    for side, (marks, share, long_) in PINCERS.items():
        q = np.linspace(0, 1, 300)
        flat = calmed(np.stack([np.interp(q, np.linspace(0, 1, len(marks)), k) for k in np.array(marks).T], 1)[:, :, None].reshape(300, 2), 0)
        for _ in range(500):
            flat[1:-1] = 0.25 * flat[:-2] + 0.5 * flat[1:-1] + 0.25 * flat[2:]
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(flat, axis=0), axis=1))])
        flat = np.stack([np.interp(q * run[-1], run, k) for k in flat.T], 1)
        lean = np.radians(14 - 56 * eased(flat[:, 1], 0.5, 11.0))                                # forward at the foot, then swept up and back: the game looks down from in front, and they must stand clear of the cap there
        up = np.maximum(flat[:, 1], 0)
        ahead = np.interp(up, *(lambda h: (h, np.concatenate([[0], np.cumsum(np.tan(np.interp(h, np.maximum.accumulate(flat[:, 1] + 1e-6 * np.arange(300)), lean))[1:] * np.diff(h))])))(np.linspace(0, 12, 200)))
        line = at + np.stack([side * flat[:, 0], -ahead, flat[:, 1]], 1) + 0.5 * rise
        way = unit(np.gradient(line, axis=0))
        across = unit(np.cross(way, np.array([0.0, 1.0, 0.0])))
        across = across * np.sign(across[150, 0] * side)
        full = (1.50 - 0.72 * q**0.9 + 0.16 * bump(q - share, 0.06)) * np.clip((1 - q) / 0.20, 0, 1) ** 0.65 * ps.round_end(q, 0.985) + 0.02
        parts.add("HEAD", f"pincer{side}", "horn", *ps.grown(line, across, full, (0.84 - 0.10 * q) * full, 0.57 + 0.43 * eased(q, 0.0, 0.8), 741 + side, root, 2.2))
        k, e = int(share * 299), np.linspace(0, 1, 90)
        tooth = line[k] - across[k] * full[k] * 0.35 + (-across[k] + 0.25 * way[k])[None] * (e * (long_ + 0.5 * full[k]))[:, None] + way[k][None] * (0.35 * long_ * e**2)[:, None]
        thin = (0.56 * (1 - e) ** 0.8 + 0.34 * np.exp(-e / 0.15)) * ps.round_end(e, 0.95) + 0.02
        parts.add("HEAD", f"pincertooth{side}", "horn", *ps.grown(tooth, np.broadcast_to(way[k], (90, 3)), thin, 0.72 * thin, 0.80 + 0.2 * e, 751 + side, root, 0.4))
        print(f"## built pincer {side}: {run[-1]:.1f} cm, widest {np.abs(line[:, 0]).max():.1f}, tip {abs(line[-1, 0]):.1f}")
    # dark leather inside the edge, and a piece in the nape
    a, b = np.meshgrid(np.linspace(-0.955, 0.955, 220), np.linspace(-0.90, 0.93, 90), indexing="ij")
    p = read(middle + ways * np.minimum(skin_ + 0.55, r + 0.25)[..., None], a, b)
    parts.add("HEAD", "lining0", "leather", *ml.sheet(p, away=p - middle))
    close = round_(np.maximum(calmed(far, 2, True), far) + 0.25)
    close = np.concatenate([close[:, 48:-1], close[:, :49]], 1)[:, 29:68]
    close = finer(close, (row(NECK + 6.3), row(face["eye"] + 4.0), 40), (0, 38, 60))
    parts.add("HEAD", "lining1", "leather", *ml.sheet(close, away=close - middle * (1, 1, 0) - close * (0, 0, 1)))
    cheek = round_(stiff(far, 5, True))
    nape, lengths_ = by_length(np.concatenate([cheek[:, 48:-1], cheek[:, :49]], 1), 48)
    high, low = face["eye"] + 2.6, NECK + 5.0
    shares = ((0.0, 0.54), (0.36, 0.77), (0.63, 1.0))
    for k, (one, two) in enumerate(shares):                     # the upper lies over the lower; each a little narrower
        top, tall = high + (low - high) * one + (0.0 if k else 2.3), (high - low) * (two - one) + (0.0 if k else 2.3)          # the first goes well up under the cap: its rim must not show
        wide = 9.3 - 0.5 * k
        parts.shell("HEAD", Shell(f"nape{k}", (wide, tall / 2), lambda s, t, top=top, tall=tall, wide=wide, k=k: cubic(nape, row(top - tall * (t + 1) / 2 - 0.35 * (1 - s**2) * (1 + 0.5 * (k % 2)) + 0.15 * s * (-1) ** k), s * wide - lengths_[0]), lambda s, t, k=k: 0.58 - 0.06 * k + 0.40 * eased(t, -0.5, 1.0),
                                  lambda x, y, s, t: (0.12 * bump(x, 0.8), 0 * x, 0.6 * bump(x, 0.6)), 781 + 9 * k, corner=3.4, chips=3, step=0.055, rim=0.12, inside=middle, spots=1, dull=0.6))


# ---------------------------------------------------------------- HANDS


def hands(parts, body, m, side, own):
    made = ml.Kit()
    ml.glove(made, body, side, "_l" if side > 0 else "_r")
    for name, part in made.parts.items():
        if part["kind"] == "leather":
            parts.add("HANDS", name, "linen" if name.startswith("glove") else "leather", part["points"], part["faces"])
    flip = np.array([side, 1, 1])
    elbow, out = m.at["lowerarm_l"], ml.back_of_hand(body, side) * flip
    along = np.array([0, *np.cumsum(np.linalg.norm(np.diff(m.path, axis=0), axis=1))])
    first = along[np.argmin(np.linalg.norm(m.path - elbow, axis=1))] + 3.5
    last = len(m.path) - 1.0
    i, j = np.meshgrid(np.linspace(first, last - 0.8, 240), np.linspace(0, len(m.rounds) - 1, 220), indexing="ij")
    r = calmed(m.sleeve, 2, True)
    a = np.radians(j * 4.0 - 180)
    turns = (i - first) / 2.7 + a / (2 * np.pi) + 0.06 * np.sin(2 * a + 0.5 * i)                        # one long strip, wound
    at = turns % 1.0
    lift = 0.68 + 0.26 * eased(at, 0.0, 0.14) * (1 - 0.75 * at) + 0.05 * rough(i, 6 * np.sin(a) + 2 * np.cos(a), 1.6, 803 + own, 2)
    p = cubic(m.arm_points(r), i, j)
    middle = cubic(np.repeat(m.path[:, None], 2, 1), i, 0 * j)
    p = p + unit(p - middle) * lift[..., None]
    parts.add("HANDS", f"wrap{side}", "linen", p.reshape(-1, 3), ml.outward(p.reshape(-1, 3), Shell.quads(*p.shape[:2]), (p - middle).reshape(-1, 3)), side=side)
    table = m.arm_points(stiff(m.sleeve, 6, True) + 0.55)
    k = len(m.path) - 6
    best = int(np.argmax([m.ways(k, np.array(q)) @ out for q in m.rounds]))           # the shell's middle lies over the back of the hand
    points, lengths = by_length(np.roll(table[:, :-1], 45 - best, 1), 45)
    start, end = first - 2.0, last - 0.6

    def sculpt(x, y, s, t):
        ridge = bump(x + 0.2 * quiet(y, 0 * y, 5.0, 811 + own), 0.55) * eased(1 - np.abs(t), 0.03, 0.3)
        beside = bump(np.abs(x) - 2.0 + 0.6 * t, 0.35) * eased(1 - np.abs(t), 0.1, 0.5)
        return 0.30 * ridge + 0.14 * beside - 0.018 * np.clip(quiet(x, y, 0.34, 812 + own), 0.35, 1), 0.5 * bump(np.abs(x) - 1.1, 0.2), 0.8 * ridge
    wide = 4.3
    parts.shell("HANDS", Shell("forearm", (wide, (end - start) / 2), lambda s, t: cubic(points, np.clip(start + (t + 1) / 2 * (end - start), 0, last - 0.01), s * wide * (1.06 - 0.24 * (t + 1) / 2) - lengths[0]),
                                lambda s, t: 0.55 + 0.45 * (1 - s**2) * (1 - np.abs(t) ** 3) + 0.35 * eased(-t, 0.5, 1.0), sculpt, 801 + own, corner=2.8, chips=4, step=0.065, outward=-1, spots=2, pale=lambda s, t: 0.6 * (1 - eased(t, -0.3, 0.6))), side)
    for n in range(3):                                          # two straps hold the forearm's shell, one closes the glove
        k = int(round((first + 3.5, first + 12.0, last - 1.0)[n]))
        ring = m.arm_points(r + 1.0)[k]
        parts.add("HANDS", f"forestrap{n}{side}", "strap", *ml.strap(ring[:-1] * flip, (ring[:-1] - m.path[k]) * flip, 1.5, 0.0, 0.25, True))
    for n, name in enumerate(("index", "middle", "ring", "pinky")):
        joint = body.at[f"{name}_01{'_l' if side > 0 else '_r'}"]
        way = ml.back_of_hand(body, side)
        hit = body.skin_tree.ray_cast(Vector(joint), Vector(way), 4.0)
        at = joint + way * ((hit[3] if hit[0] is not None else 1.2) + 0.1)
        back = unit(body.at["hand_l" if side > 0 else "hand_r"] - joint)
        p, f, marks, place = ps.spike(at, unit(way - 0.25 * back), back, 1.7 - 0.15 * (n == 3), 821 + n + own, thick=0.85)
        parts.add("HANDS", f"sting{n}{side}", "horn", p, f, marks, place)


# ---------------------------------------------------------------- BELT


def belt(parts, m):
    z = ps.LINES[m.sex]["belt"]
    r = stiff(m.trunk, 8, True)
    high = np.linspace(-3.5, 3.5, 24)
    i, j = np.meshgrid(z + high - m.zs[0], np.linspace(0, len(m.turns) - 1, 420), indexing="ij")
    edge = np.clip(1 - np.abs(high) / 3.5, 0, 0.12)[:, None] / 0.12
    worn_ = m.trunk_points(r + 0.45)
    p = cubic(worn_, i, j)
    n = unit((p - p.mean(1, keepdims=True)) * (1, 1, 0))
    p = p + n * (0.12 + 0.28 * edge**0.5 - 0.05 * bump(np.abs(high)[:, None] - 2.7, 0.18) + 0.03 * rough(j * 0.3, i, 2.0, 903))[..., None]
    parts.add("BELT", "belt", "strap", p.reshape(-1, 3), ml.outward(p.reshape(-1, 3), Shell.quads(*p.shape[:2]), n.reshape(-1, 3)))
    a = np.linspace(-np.pi * 0.96, -np.pi * 0.10, 90)              # the slanting strap: from the clasp over the right hip up to the back
    drop = z - 2.0 - 6.5 * np.sin(np.linspace(0, np.pi, 90)) ** 0.8 * (1 - np.linspace(0, 0.35, 90))
    line = cubic(m.trunk_points(r + 0.55), np.maximum(drop - m.zs[0], 0.01), (a + np.pi) / (2 * np.pi) * 120)
    outs = np.stack([np.sin(a), np.cos(a), 0 * a], 1)
    parts.add("BELT", "slant", "strap", *ml.strap(line, outs, 2.8, 0.30, 0.3))
    front = cubic(worn_, np.array([z - m.zs[0]]), np.array([119.9]))[0] + (0, -0.55, -0.9)        # the clasp: two jaws that close, teeth between them
    t = np.linspace(0, 1, 60)
    for side in (1, -1):
        u = np.radians(-62 + 150 * t)
        line = front + np.stack([side * (0.2 + 2.35 * np.cos(u) * (1 - 0.1 * t) - 0.35 * eased(t, 0.9, 1)), -0.45 - 0.25 * np.sin(np.pi * t), 2.7 * np.sin(u) - 0.25 * side * t], 1)
        parts.add("BELT", f"jaw{side}", "bronze", *ml.rod(line, 0.85 * (1 - 0.72 * t**1.6) + 0.05 * (t < 0.1), sides=16))
        for k, at in enumerate((0.34, 0.54, 0.74) if side > 0 else (0.44, 0.64)):
            root = line[int(at * 59)]
            tooth = np.linspace(0, 1, 12)[:, None]
            parts.add("BELT", f"tooth{side}{k}", "bronze", *ml.rod(root + tooth * (np.array([-side * (2.0 - 0.4 * k), -0.1, 0.25])), 0.36 * (1 - 0.9 * tooth[:, 0]), sides=10))
    u = np.linspace(0, 2 * np.pi, 48, endpoint=False)
    rings = np.stack([front + np.stack([k * 3.0 * np.cos(u), 0 * u - 0.25 + 0.2 * (k > 0.99), k * 2.6 * np.sin(u)], 1) for k in (0.02, 0.5, 0.93, 1.0)])
    parts.add("BELT", "plate", "strap", *ml.sheet(rings, True, np.array([0.0, -1.0, 0.0])))


# ---------------------------------------------------------------- PANTS, BOOTS


class Leg:
    """One leg, always as if it were the left one: tables of points round it by height, from the front (0) over the outside (+90) to the back."""

    def __init__(self, body, side, trousers):
        flip = np.array([side, 1.0, 1.0])
        tail = "_l" if side > 0 else "_r"
        self.hip, self.knee, self.ankle = (body.at[k + tail] * flip for k in ("thigh", "calf", "foot"))
        self.zs = np.arange(5.0, 104.0, 1.0)
        knots = np.array([self.ankle + (0, 0, -self.ankle[2]), self.ankle, self.knee, self.hip, self.hip + (0, 0, 20)])
        self.middle = np.stack([np.interp(self.zs, knots[:, 2], knots[:, k]) for k in range(2)], 1)
        self.turns = np.radians(np.arange(-180, 181, 5.0))
        self.skin = self.table(body.corners * flip, body.faces)
        self.cloth = self.table(trousers[0] * flip, trousers[1])

    def table(self, points, faces):
        own = (points[faces].mean(1)[:, 0] > 0) & (points[faces].mean(1)[:, 2] < 112)
        tree = BVHTree.FromPolygons(points.tolist(), np.asarray(faces)[own].tolist())
        r = np.full((len(self.zs), len(self.turns)), np.nan)
        for i, z in enumerate(self.zs):
            for j, a in enumerate(self.turns):
                hit = tree.ray_cast(Vector((*self.middle[i], z)), Vector((np.sin(a), -np.cos(a), 0)), 24)
                if hit[0] is not None:
                    r[i, j] = hit[3]
        return ps.filled(r)

    def points(self, r):
        return np.stack([self.middle[:, :1] + np.sin(self.turns) * r, self.middle[:, 1:] - np.cos(self.turns) * r, np.broadcast_to(self.zs[:, None], r.shape)], 2)

    def patch(self, r, middle_at, low=0.0):
        """(table by length, lengths) with its middle column at the angle `middle_at`, degrees. Below the height
        `low` the table is not used: a thin ankle would make every row as short as its own."""
        p = self.points(r)[:, :-1]
        p[self.zs < low] = p[self.zs >= low][0]
        k = int(round((middle_at + 180) / 5.0))
        return by_length(np.roll(p, 36 - k, 1), 36)


def hip_shell(leg, number, seed, sex):
    top = ps.LINES[sex]["belt"] - 3.0 - 13.0 * number
    tall, wide = (16.5, 15.0)[number], (8.6, 7.6)[number]
    points, lengths = leg.patch(stiff(leg.cloth, 14, True), 94.0, 60.0)

    def sculpt(x, y, s, t):
        rib = sum(bump(s - at - 0.05 * quiet(y, 0 * y, 6.0, seed + k), 0.07) for k, at in enumerate((-0.5, 0.02, 0.48))) * eased(1 - np.abs(t), 0.05, 0.35)
        return 0.20 * rib - 0.018 * np.clip(quiet(x, y, 0.36, seed + 5), 0.35, 1), 0.4 * bump(t - 0.72, 0.05), 0.7 * rib
    return Shell(f"hip{number}", (wide, tall / 2), lambda s, t: cubic(points, top - (t + 1) / 2 * tall - 0.8 * (1 - s**2) * eased(t, 0, 1) - leg.zs[0], s * wide * (0.86 + 0.14 * eased(t, -1, 0.3) - 0.12 * eased(t, 0.5, 1)) - lengths[0]),
                 lambda s, t: 1.0 + 0.7 * (1 - s**2) + (0.9 if number == 0 else 0.35) * eased(t, -0.4, 1.0), sculpt, seed, corner=2.9, chips=5, step=0.07, inside=(leg.middle[80][0], leg.middle[80][1], top - 8), spots=4)


def pants(parts, body, leg, side, own, trousers):
    if side > 0:
        parts.add("PANTS", "trousers", "leather", *trousers)
    for k in range(2):
        parts.shell("PANTS", hip_shell(leg, k, 851 + 20 * k + own, body.sex), side)
    points, lengths = leg.patch(stiff(leg.cloth, 14, True), 94.0, 60.0)
    flip = np.array([side, 1, 1])
    top = ps.LINES[body.sex]["belt"]
    for n, x in enumerate((-4.2, 3.6)):                          # the straps they hang on, from the belt down
        z = np.linspace(top - 1.5, top - 8.0, 40)                # further down the shells hide them
        line = cubic(points, z - leg.zs[0], 0 * z + x - lengths[0])
        outs = unit((line - np.column_stack([np.repeat(leg.middle[80][None], 40, 0), z])) * (1, 1, 0))
        parts.add("PANTS", f"hang{n}{side}", "strap", *ml.strap((line + outs * 0.45) * flip, outs * flip, 2.2, 0.15 + 0.0 * n, 0.3))
    knee, far = leg.patch(stiff(leg.cloth, 8, True), 4.0, 35.0)
    z0 = leg.knee[2] + 1.0

    def sculpt(x, y, s, t):
        keel = bump(x, 0.8) * eased(1 - np.abs(t), 0.05, 0.5)
        rings = bump(np.hypot(x, y * 0.8) - 3.3 - 0.2 * quiet(x, y, 2.0, 881 + own), 0.35)
        return 0.35 * keel + 0.14 * rings, 0.4 * bump(np.hypot(x, y * 0.8) - 2.5, 0.25), np.maximum(keel, 0.6 * rings)
    parts.shell("PANTS", Shell("knee", (5.3, 5.8), lambda s, t: cubic(knee, z0 - 5.8 * t - leg.zs[0], s * 5.3 - far[0]), lambda s, t: 0.7 + 1.5 * np.clip(1 - s**2, 0, 1) * np.clip(1 - t**2, 0, 1), sculpt, 880 + own, corner=2.5, chips=3, step=0.06,
                                inside=leg.knee, spots=1), side)


def boots(parts, body, leg, side, own):
    made = ml.shoe(body, 0.55)                                    # the left one; the body is the same on both sides here
    parts.add("BOOTS", f"shoe{side}", "leather", *ml.closed_shoe(made), side=side)
    low = made[made[..., 2] < 3.0]
    h = ml.pb.hull(low[:, :2])
    h = np.vstack([np.linspace(h[i], h[(i + 1) % len(h)], 6, endpoint=False) for i in range(len(h))])
    for _ in range(6):
        h = 0.25 * np.roll(h, 1, 0) + 0.5 * h + 0.25 * np.roll(h, -1, 0)
    way = unit(h - h.mean(0))
    rings = np.stack([np.column_stack([h + way * w, np.full(len(h), z)]) for w, z in ((-0.6, 0.0), (0.15, 0.0), (0.35, 0.15), (0.35, 1.0), (0.2, 1.15), (-0.7, 1.15))])
    rings[..., 2] += np.where(rings[..., 1] > leg.ankle[1] + 1, 0.0, 0.0)
    parts.add("BOOTS", f"sole{side}", "strap", *ml.sheet(rings, True), side=side)
    r = calmed(np.maximum(leg.skin, 0), 4, True) + 0.9
    i, j = np.meshgrid(np.linspace(0.5, BOOT_TOP - leg.zs[0], 240), np.linspace(0, len(leg.turns) - 1, 200), indexing="ij")
    z = i + leg.zs[0]
    r[:6] = np.minimum(r[:6], np.maximum(r[5], 0)[None] + 0.2)                # the shaft ends in the shoe, it does not follow the foot
    p = cubic(leg.points(r), i, j)
    a = np.radians(j * 5.0 - 180)
    creases = 0.30 * bump(z - 11.0 - 1.2 * np.cos(a) - 0.5 * quiet(3 * a, z, 2.0, 891), 0.8) + 0.24 * bump(z - 14.5 + 1.0 * np.sin(a) - 0.5 * quiet(3 * a, z, 2.0, 893), 0.9)
    middle = np.stack([np.interp(z, leg.zs, leg.middle[:, k]) for k in range(2)] + [z], 2)
    p = p + unit(p - middle) * (creases + 0.45 * eased(z, BOOT_TOP - 6, BOOT_TOP) + 0.35 * bump(z - BOOT_TOP + 0.6, 0.5))[..., None]
    cloth(parts, "BOOTS", f"shaft{side}", "leather", p, middle, side, lift=0.0, folds=0.10, seed=897 + own)
    flip = np.array([side, 1, 1])
    for n, high in enumerate((19.5, 35.0)):
        k = int(high - leg.zs[0])
        ring = leg.points(r + 0.15)[k, :-1]
        parts.add("BOOTS", f"shinstrap{n}{side}", "strap", *ml.strap(ring * flip, (ring - np.append(leg.middle[k], leg.zs[k])) * flip, 1.8, 0.15, 0.3, True))
    shin, far = leg.patch(stiff(r, 10, True), 6.0, 11.0)
    top, bottom, wide = BOOT_TOP + 1.5, 14.0, 5.6

    def sculpt(x, y, s, t):
        keel = bump(x + 0.25 * quiet(y, 0 * y, 7.0, 901 + own), 0.7) * eased(1 - np.abs(t), 0.03, 0.25)
        lines = (y + 0.9 * np.abs(x) * 0.5) / 3.6 + 0.12 * quiet(x, y, 5.0, 902 + own)
        step_ = (lines - np.floor(lines))
        return 0.38 * keel + 0.16 * (1 - step_) * eased(step_, 0.0, 0.08) * eased(1 - np.abs(s), 0.05, 0.3), 0.6 * bump(step_ - 0.98, 0.05), np.maximum(keel, 0.5 * bump(step_ - 0.12, 0.1))
    parts.shell("BOOTS", Shell("shin", (wide, (top - bottom) / 2), lambda s, t: cubic(shin, top - (t + 1) / 2 * (top - bottom) + 1.2 * (1 - s**2) * eased(-t, 0.4, 1.0) - leg.zs[0], s * wide * (1.0 - 0.22 * (t + 1) / 2) - far[0]),
                               lambda s, t: 0.65 + 0.5 * (1 - s**2) + 0.3 * eased(np.abs(t), 0.7, 1.0), sculpt, 900 + own, corner=3.0, chips=4, step=0.065, inside=np.append(leg.middle[22], 27.0), spots=3, pale=lambda s, t: 0.6 * (1 - eased(t, -0.3, 0.5))), side)
    half = made.shape[1] // 2
    upper, far_ = by_length(np.roll(made, half, 1)[30:86], half)
    length = float(np.linalg.norm(np.diff(upper[:, int(-far_[0])], axis=0), axis=1).sum())
    parts.shell("BOOTS", Shell("toe", (4.3, length * 0.30), lambda s, t: cubic(upper, 21.0 + (t + 1) / 2 * 33.0 + 3.0 * s**2 * eased(-t, 0, 1), s * 4.3 * (1 - 0.1 * eased(t, 0.3, 1)) - far_[0]), lambda s, t: 0.35 + 0.35 * (1 - s**2) + 0.2 * eased(-t, 0.4, 1),
                               lambda x, y, s, t: (0.22 * bump(x, 0.5) + 0.12 * bump(np.sin(y * 1.9 + 0.3 * quiet(x, y, 3.0, 911)), 0.35), 0.4 * bump(np.cos(y * 1.9), 0.2), 0.7 * bump(x, 0.5)), 910 + own, corner=2.8, chips=2, step=0.06,
                               inside=made.mean((0, 1)) - (0, 0, 2), spots=1), side)
    heel = np.array([made[2:12, :, 0].mean(), made[..., 1].max() - 0.35, 5.2])
    p, f, marks, place = ps.spike(heel, unit(np.array([0.0, 1.0, 0.12])), np.array([0.0, 0.2, 1.0]), 4.0, 921 + own)
    parts.add("BOOTS", f"spur{side}", "horn", p, f, marks, place, side)


def build(body, trousers, slots=SLOTS):
    """Every part of the pieces `slots` on this body. `trousers` is (points, faces) as they fell."""
    parts = ps.Parts()
    body.skin_tree = BVHTree.FromPolygons(body.corners.tolist(), body.faces.tolist())
    for side in (1, -1):
        own = 0 if side > 0 else 500
        if {"CHEST", "SHOULDERS", "HANDS", "BELT"} & set(slots):
            m = ps.Measured(body, side, over=trousers)
            if "SHOULDERS" in slots:
                shoulder(parts, m, side, own)
            if "CHEST" in slots:
                chest(parts, m, side, own)
            if "HANDS" in slots:
                hands(parts, body, m, side, own)
            if "BELT" in slots and side > 0:
                belt(parts, m)
        if {"PANTS", "BOOTS"} & set(slots):
            leg = Leg(body, side, trousers)
            if "PANTS" in slots:
                pants(parts, body, leg, side, own, trousers)
            if "BOOTS" in slots:
                boots(parts, body, leg, side, own)
    if "HEAD" in slots:
        casque(parts, body)
    return parts.all
