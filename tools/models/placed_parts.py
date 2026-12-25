"""What the last six placed things share: limbs that grow thinner, straps with sharp bends, cloth that hangs as one torn piece. Numbers only, no Blender.

Lengths are centimetres, z is up.
"""

from __future__ import annotations

import numpy as np
from cloth import Cloth, Threads, looks, woven
from field import noise, sides_for
from war_parts import LONG_CM, smooth_way, turn, unit


def rows_and_columns(p, points, places, surface, inside_out=False, closed=False, shade=None, round_=True, alpha=None):
    """A sheet of rows x columns corners as faces of pile `p`. `places` are in cm along and across the surface's strip."""
    rows, columns = points.shape[:2]
    low, tall = p.strip(surface)
    v = np.abs((places[..., 1] + 40 * tall) % (2 * tall) - tall)
    spots = np.stack((places[..., 0] / LONG_CM, low + v / LONG_CM), -1).reshape(-1, 2)
    faces = []
    for i in range(rows - 1):
        for j in range(columns if closed else columns - 1):
            k = (j + 1) % columns
            face = (i * columns + j, i * columns + k, (i + 1) * columns + k, (i + 1) * columns + j)
            faces.append(face[::-1] if inside_out else face)
    first = len(p.faces)
    p.add(points.reshape(-1, 3), faces, [spots[list(f)] for f in faces], shade=None if shade is None else np.asarray(shade).ravel())
    if round_ and hasattr(p, "round"):
        p.round.update(range(first, len(p.faces)))


def limb(p, points, radii, surface, every=8.0, sides=0, squash=1.0, soft=0.05, up=(0.31, 0.2, 0.93), seed=0, blunt=0.45, many=0):
    """A round thing along a way that is as thick as `radii` say, closed at both ends."""
    long = np.linalg.norm(np.diff(np.asarray(points, float), axis=0), axis=1).sum()
    count = max(4, int(long / every) + 1)
    way = smooth_way(points, count)
    ahead = unit(np.gradient(way, axis=0))
    side = [unit(np.cross(ahead[0], up if abs(unit(up) @ ahead[0]) < 0.95 else (1, 0.1, 0)))]
    for d in ahead[1:]:
        side.append(unit(side[-1] - d * (side[-1] @ d)))
    side = np.array(side)
    r = np.interp(np.linspace(0, 1, count), np.linspace(0, 1, len(radii)), radii)
    # `many` SIDES and no more, for what is flat, bent or so thin that nobody sees its corners.
    many = many or max(sides, sides_for(r.max()))
    a = np.arange(many) / many * 2 * np.pi
    ring = np.cos(a)[None, :, None] * side[:, None] + squash * np.sin(a)[None, :, None] * np.cross(ahead, side)[:, None]
    lumps = 1 + soft * noise((way[:, None] + ring * r[:, None, None]).reshape(-1, 3), 7, seed).reshape(count, many)
    rings = way[:, None] + ring * (r[:, None] * lumps)[..., None]
    # ITS ENDS ARE ROUNDED by one more, smaller ring.
    rings = np.concatenate(((way[0] - ahead[0] * r[0] * blunt + ring[0] * r[0] * 0.45)[None], rings, (way[-1] + ahead[-1] * r[-1] * blunt * 1.6 + ring[-1] * r[-1] * 0.35)[None]))
    first = len(p.faces)
    p.loft(rings, surface, surface)
    if hasattr(p, "round"):
        p.round.update(range(first, len(p.faces) - 2))
    return way, ahead, r


def strap(p, way, aside, wide, thick, surface="iron", wear=0.35):
    """Flat iron along straight pieces with sharp bends between them. `aside`: the way its width runs, the same everywhere."""
    way, aside = np.asarray(way, float), unit(aside)
    ahead = unit(np.diff(way, axis=0))
    out = unit(np.cross(aside, ahead))
    rings = []
    for k in range(len(way)):
        a, b = out[max(k - 1, 0)], out[min(k, len(out) - 1)]
        away = unit(a + b)
        away = away / max(away @ a, 0.4)
        half = aside * wide / 2
        rings.append((way[k] - half, way[k] + half, way[k] + half + away * thick, way[k] - half + away * thick))
    p.loft(np.array(rings), surface, surface, own_sides=True, wear=(0.1, wear, wear, wear))


def hung(top, lengths, wide=1.2, rows=45, held=None, out=(1, 0, 0), tears=(), push=0.0, waves=5.0, seed=0, seconds=2.0, under=(), stiff=0.10, broad=0.9):
    """One heavy cloth that hangs from a line and falls by its own weight.

    `top`: the line, one place for each column. `lengths`: how long the cloth is at each column. `wide`: how much more cloth there is than line, which makes the folds.
    `held`: the columns that are tied, all without it. `tears`: (column, from which share of the length on). Gives rows x columns places and where each lay while it was flat."""
    top, lengths, out = np.asarray(top, float), np.asarray(lengths, float), unit(out)
    columns = len(top)
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(top, axis=0), axis=1)))) * wide
    t = np.linspace(0, 1, rows)
    lies = np.stack((np.broadcast_to(far, (rows, columns)), t[:, None] * lengths[None]), -1)
    threads = []
    for one in woven(rows, columns, lies=lies, stiff=stiff, shear=0.15, broad=broad):
        for a, b, long in one.groups:
            whole = np.ones(len(a), bool)
            for column, share in tears:
                left, right = np.minimum(a % columns, b % columns), np.maximum(a % columns, b % columns)
                whole &= ~((left <= column) & (right > column) & (np.maximum(a, b) // columns / (rows - 1) >= share))
            if whole.any():
                threads.append(Threads(np.column_stack((a, b))[whole], long[whole], one.soft))
    along = unit(top[-1] - top[0])
    rng = np.random.default_rng(seed)
    a = far / far[-1] * 2 * np.pi
    bend = np.sin(waves / 2 * a + rng.uniform(0, 6)) + 0.6 * np.sin(waves * 0.83 * a + rng.uniform(0, 6))
    corners = top[None] + (bend[None] * np.clip(t * 4, 0, 1)[:, None] * 5.0)[..., None] * out
    corners[..., 2] -= lies[..., 1] * 0.97
    weight = np.ones(rows * columns)
    weight[np.arange(columns) if held is None else np.asarray(held)] = 0
    low = np.repeat(t, columns)[:, None]
    cloth = Cloth(corners.reshape(-1, 3), threads, weight)
    ripple = np.tile(bend, rows)[:, None]

    def air(p, v):
        return low * (out * push * (1 + 0.6 * noise(p, 60, seed)[:, None]) + out * ripple * 90 + along * 40 * noise(p, 80, seed + 1)[:, None]) - 1.8 * v

    cloth.fall(seconds, push=air, under=under, rounds=16, calm=0.97)
    cloth.fall(0.5, push=air, under=under, rounds=22, calm=0.88)
    return cloth.p.reshape(rows, columns, 3), lies


def sheet(p, made, surface, every=(3, 3), tears=(), thick=0.8, shade=None, along=0.0):
    """The simulated cloth as both sides of a light skin. A tear is a wedge that begins in a point."""
    full, lies = made
    n = looks(full.reshape(-1, 3), *full.shape[:2])
    rows, columns = (np.unique(np.append(np.arange(0, size, step), size - 1)) for size, step in zip(full.shape[:2], every, strict=True))
    pick = np.ix_(rows, columns)
    points, n, flat = full[pick], n[pick], lies[pick]
    edge = np.ones(points.shape[:2])
    edge[0] = edge[-1] = edge[:, 0] = edge[:, -1] = 0.0
    gone = np.zeros((len(rows) - 1, len(columns) - 1), bool)
    points = points.copy()
    for column, share in tears:
        k = int(np.searchsorted(columns, column, side="right")) - 1
        first = int(np.searchsorted(rows, share * (full.shape[0] - 1)))
        gone[first:, k] = True
        edge[first:, k : k + 2] = 0.0
        # BOTH SIDES of a tear run together at its upper end.
        if first < len(rows):
            points[first, k : k + 2] = points[first, k : k + 2].mean(0)
    places = np.stack((flat[..., 1] + along, flat[..., 0]), -1)
    low, tall = p.strip(surface)
    v = np.abs((places[..., 1] + 40 * tall) % (2 * tall) - tall)
    spots = np.stack((places[..., 0] / LONG_CM, low + v / LONG_CM), -1).reshape(-1, 2)
    many = points.shape[1]
    for side in (1, -1):
        faces = []
        for i in range(len(rows) - 1):
            for j in range(many - 1):
                if gone[i, j]:
                    continue
                face = (i * many + j, i * many + j + 1, (i + 1) * many + j + 1, (i + 1) * many + j)
                faces.append(face[::-1] if side > 0 else face)
        corners = (points + n * (side * thick / 2 * edge)[..., None]).reshape(-1, 3)
        used, new = np.unique(np.array(faces), return_inverse=True)
        faces = new.reshape(-1, 4)
        # WHICH WAY IT LOOKS is asked of the corners, so that no side is ever turned in.
        c = corners[used]
        if (np.cross(c[faces[:, 1]] - c[faces[:, 0]], c[faces[:, 2]] - c[faces[:, 0]]) * n.reshape(-1, 3)[used][faces[:, 0]]).sum() * side < 0:
            faces = faces[:, ::-1]
        first = len(p.faces)
        p.add(c, [tuple(f) for f in faces], [spots[used][list(f)] for f in faces], shade=np.full(len(used), 0.5) if shade is None else shade(c))
        if hasattr(p, "round"):
            p.round.update(range(first, len(p.faces)))


def ragged(columns, seed, deep=0.12, bites=()):
    """How much of its length a torn cloth has at each column: uneven everywhere, with a few large bites (where, how deep, how wide)."""
    x = np.linspace(0, 1, columns)
    out = 1 - deep * (0.5 + 0.5 * noise(np.column_stack((x * 100, 0 * x, 0 * x)), 14, seed)) - 0.4 * deep * (0.5 + 0.5 * noise(np.column_stack((x * 100, 0 * x, 0 * x)), 5, seed + 1))
    for at, much, broad in bites:
        out -= much * np.clip(1 - np.abs(x - at) / broad, 0, 1) ** 0.8
    return np.clip(out, 0.15, 1.0)


def mound(p, radius, high, seed=0, around=26, hole=0.0, surface="earth", clods=6, middle=(0, 0, 0)):
    """Earth trodden down round the foot of something: a low, uneven heap whose edge runs out into the floor. A few crumbs lie on it."""
    a = np.arange(around) / around * 2 * np.pi
    ring = np.column_stack((np.cos(a), np.sin(a), 0 * a))
    reach = radius * (1 + 0.17 * noise(ring * 10, 9, seed) + 0.05 * noise(ring * 10, 4, seed + 1))
    middle, rings = np.asarray(middle, float), []
    for share, up in ((1.0, -0.06), (0.84, 0.16), (0.64, 0.50), (0.42, 0.84), (0.20, 1.0)):
        r = np.maximum(reach * share, hole)
        spots = ring * r[:, None]
        spots[:, 2] = high * up * (1 + 0.45 * noise(spots, 17, seed + 2) + 0.25 * noise(spots, 7, seed + 3)) if up > 0 else -1.2
        rings.append(spots + middle)
    rings = np.array(rings)
    flat = np.stack((rings[..., 0] + 100, rings[..., 1]), -1)
    rows_and_columns(p, rings, flat, surface, closed=True)
    corners = rings.reshape(-1, 3)
    low, tall = p.strip(surface)
    top = tuple(range(4 * around, 5 * around))
    p.faces.append(tuple(int(k) + p.count - len(corners) for k in top))
    p.places.append(np.column_stack(((corners[list(top), 0] + 100) / LONG_CM, low + np.abs((corners[list(top), 1] + 40 * tall) % (2 * tall) - tall) / LONG_CM)))
    p.colours.append(np.tile(p.colours[-1][:1], (around, 1)))
    for _ in range(clods):
        b, r = p.rng.uniform(0, 2 * np.pi), radius * p.rng.uniform(0.55, 1.12)
        size = p.rng.uniform(0.05, 0.11) * radius
        p.clod(middle + (np.cos(b) * r, np.sin(b) * r, max(0.0, high * (1 - r / radius)) + size * 0.3), size, surface)


def wrapped(p, middle, axis, radius, high, surface="linen", turns=3, around=13, loose=()):
    """Torn cloth wound tightly round something, one turn over the other. `loose`: ends that hang (angle, how long)."""
    axis = unit(axis)
    steps = np.linspace(-0.5, 0.5, 2 * turns + 1)
    profile = [(s * high, radius + (0.3 if k % 2 == 0 else 2.0) + p.rng.uniform(-0.3, 0.3)) for k, s in enumerate(steps)]
    first = len(p.faces)
    p.turned(np.asarray(middle, float), axis, [(-0.5 * high - 0.6, radius * 0.8), *profile, (0.5 * high + 0.6, radius * 0.8)], surface, around, 0.05, False)
    # THE TURNS RUN ASLANT.
    if hasattr(p, "round"):
        p.round.update(range(first, len(p.faces)))
    for degrees, long in loose:
        a = np.radians(degrees)
        out = np.array((np.cos(a), np.sin(a), 0))
        start = np.asarray(middle, float) + out * (radius + 1.6)
        limb(p, [start, start + out * 2.4 - (0, 0, long * 0.3), start + out * 1.0 - (0, 0, long * 0.7), start + out * 2.0 - (0, 0, long)], (2.6, 2.9, 2.6, 1.2), surface, long / 4, 6, squash=0.22, up=out)


def slab(p, at, outline, thick, tilt, surface="stone"):
    """A broken floor slab that something pushed up: its outline in cm round its own middle, how thick, and how it is tilted (x, y, z in degrees)."""
    ring = np.asarray(outline, float)
    n = len(ring)
    inner = ring * (1 - 1.3 / np.linalg.norm(ring, axis=1, keepdims=True))
    rough = p.rng.uniform(-0.5, 0.5, (2, n))
    rows = [np.column_stack((ring * 0.95, np.full(n, -thick))), np.column_stack((ring, -1.4 + rough[0])), np.column_stack((inner, 0.3 * rough[1]))]
    rows = np.array(rows)
    for axis, degrees in zip(np.eye(3), tilt, strict=True):
        rows = turn(rows.reshape(-1, 3), axis, degrees).reshape(rows.shape)
    rows += np.asarray(at, float)
    around = np.append(0, np.cumsum(np.linalg.norm(np.roll(ring, -1, 0) - ring, axis=1)))
    low, tall = p.strip(surface)
    corners, faces, places = rows.reshape(-1, 3), [], []
    off = p.rng.uniform(0, 150)
    for i in range(2):
        for j in range(n):
            k = (j + 1) % n
            faces.append((i * n + j, i * n + k, (i + 1) * n + k, (i + 1) * n + j))
            v = (0, min(thick, tall * 0.9), min(thick + 1.4, tall * 0.95))
            places.append(np.array([((off + around[a]) / LONG_CM, low + v[b] / LONG_CM) for a, b in ((j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1))]))
    top = tuple(2 * n + j for j in range(n))
    size = min(1.0, tall / np.ptp(ring[:, 1]))
    faces.append(top)
    places.append(np.column_stack(((off + ring[:, 0] * size) / LONG_CM, low + (ring[:, 1] - ring[:, 1].min()) * size / LONG_CM)))
    wear = np.concatenate((np.zeros(n), np.full(n, 0.75), (0.25,)))
    p.add(corners, faces, places, wear=wear, shade=np.concatenate((np.full(n, 0.10), np.full(n, 0.38), np.full(n, 0.44))))


def burst_floor(p, radius, seed, slabs=3, high=11.0, hole=6.0):
    """Where something broke up through the floor: slabs of it lifted and leaning outward, black earth pressed out between them in tongues, crumbs that thin out."""
    rng = np.random.default_rng(seed)
    around = 30
    a = np.arange(around) / around * 2 * np.pi
    ring = np.column_stack((np.cos(a), np.sin(a), 0 * a))
    # TONGUES of very different length, never a round edge.
    reach = radius * np.clip(0.60 + 0.42 * noise(ring * 10, 6.5, seed) + 0.22 * noise(ring * 10, 3.0, seed + 1) + rng.uniform(-0.07, 0.07, around), 0.30, 1.15)
    rings = []
    for share, up in ((1.0, -0.12), (0.88, 0.05), (0.66, 0.34), (0.40, 0.78), (0.18, 1.0)):
        spots = ring * np.maximum(reach * share, hole)[:, None]
        spots[:, 2] = np.where(up > 0, high * up * (1 + 0.55 * noise(spots, 11, seed + 2) + 0.30 * noise(spots, 5, seed + 3)), -1.5)
        rings.append(spots)
    rings = np.array(rings)
    first = len(p.faces)
    rows_and_columns(p, rings, np.stack((rings[..., 0] + 100, rings[..., 1]), -1), "earth", closed=True, round_=False)
    for k in range(first, len(p.faces)):
        p.colours[k][:, 1] = 0
    turned = rng.uniform(0, 360)
    for k in range(slabs):
        b = np.radians(turned + 360 / slabs * k + rng.uniform(-22, 22))
        size = radius * (0.40, 0.25, 0.33, 0.22)[k % 4]
        n = 5 + k % 2
        c = np.sort(rng.uniform(0, 1, n) * 0.85 + np.arange(n)) / n * 2 * np.pi
        outline = np.column_stack((np.cos(c) * size * rng.uniform(0.62, 1.20, n), np.sin(c) * size * rng.uniform(0.85, 1.55, n)))
        lean = rng.uniform(15, 30)
        far = radius * rng.uniform(0.62, 0.80)
        # IT LEANS OUTWARD, its inner edge up.
        slab(p, (np.cos(b) * far, np.sin(b) * far, size * np.sin(np.radians(lean)) * 0.72 + 1.0), outline, rng.uniform(5, 7.5), (rng.uniform(-6, 6), lean, np.degrees(b)))
    for _ in range(11):
        b, r = rng.uniform(0, 2 * np.pi), radius * rng.uniform(0.60, 1.25)
        size = rng.uniform(1.6, 5.0) * (1.35 - 0.6 * r / radius)
        p.clod((np.cos(b) * r, np.sin(b) * r, size * 0.3), size, "earth" if rng.uniform() < 0.7 else "stone")
