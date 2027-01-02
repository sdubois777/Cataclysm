"""The light bodies War's battlefield is built from: boards, trunks, wickerwork, baskets, earth. They wear the set of `war_piece_set.py`.

Centimetres; four-sided faces only. Slot 0 wears the set of wood, slot 1 the one of iron (`war_piece_iron_set.py`), slot 2 the
one of the camp (`war_piece_camp_set.py`). Each corner carries a tone (0.5 leaves
the picture as it is), how deep it stands in mud and how badly it is burnt (0 to 1), and how far its embers glow.
"""

from __future__ import annotations

import pathlib
import sys
from collections import Counter

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import war_piece_set as made  # noqa: E402
from field import noise  # noqa: E402
from void_town_parts import turns  # noqa: E402
from war_field_parts import frames  # noqa: E402

PANELS, WIDE = made.PANELS, made.WIDE
LEVEL = np.eye(3)


def turn(x=0.0, y=0.0, z=0.0):
    return turns(*(np.array([float(a)]) for a in (x, y, z)))[0]


class Body:
    def __init__(self, seed=0):
        self.rng = np.random.default_rng(seed)
        self.corners, self.faces, self.laid, self.tone, self.soil, self.slot, self.glow, self.many, self.count = [], [], [], [], [], [], [], 0, Counter()
        #: What can be had by itself, by its name: which of the entries above it is (`Yard.part`).
        self.parts = {}
        #: Where fire has been: gives 0 to 1 for corners (n, 3).
        self.fire = None

    def add(self, name, corners, faces, laid, tone=0.5, soil=0.0, slot=0, glow=0.0):
        corners, faces = np.asarray(corners, float).reshape(-1, 3), np.asarray(faces, int).reshape(-1, 4)
        tone, soil = (np.broadcast_to(np.asarray(v, float), (len(corners),)) for v in (tone, soil(corners) if callable(soil) else soil))
        # A CORNER THAT NO FACE HAS is not in the piece: where cloth is torn away its corners would still count as how far the piece reaches, and the engine drops them.
        held, faces = np.unique(faces, return_inverse=True)
        corners, tone, soil, faces = corners[held], tone[held], soil[held], faces.reshape(-1, 4)
        self.corners.append(corners)
        self.faces.append(faces + self.many)
        self.laid.append(np.asarray(laid, float).reshape(-1, 4, 2))
        self.tone.append(tone)
        self.soil.append(soil)
        self.slot.append(np.full(len(faces), int(slot)))
        self.glow.append(np.full(len(corners), float(glow)))
        self.many += len(corners)
        self.count[name] += 2 * len(faces)

    def grid(self, name, p, place, tone=0.5, soil=0.0, slot=0, glow=0.0):
        """A surface of n by m corners `p` whose places on the pictures are `place` (n, m, 2)."""
        n, m = p.shape[:2]
        faces = made.faces_of(n, m)
        self.add(name, p, faces, np.asarray(place, float).reshape(-1, 2)[faces], tone if np.isscalar(tone) else np.ravel(tone), soil, slot, glow)

    def take(self, other, at=(0.0, 0.0), yaw=0.0):
        """All of another body, turned about its own origin and set down at `at`. What fire did to it is not taken."""
        corners = np.vstack(other.corners) @ turn(0, 0, yaw).T + (*at, 0.0)
        self.corners.append(corners)
        self.faces.append(np.vstack(other.faces) + self.many)
        for name in ("laid", "tone", "soil", "slot", "glow"):
            getattr(self, name).append(np.concatenate(getattr(other, name)))
        self.many += len(corners)
        self.count.update(other.count)

    def all(self):
        """Corners, faces, tone, mud, places on the set in cm."""
        return np.vstack(self.corners), np.vstack(self.faces), np.clip(np.concatenate(self.tone), 0, 1), np.clip(np.concatenate(self.soil), 0, 1), np.vstack(self.laid)

    def burnt(self):
        corners = np.vstack(self.corners)
        return np.zeros(len(corners)) if self.fire is None else np.clip(self.fire(corners), 0, 1)

    def looks(self, sharp=48.0):
        """Where each face's four corners look (n, 4, 3): smooth over every edge flatter than `sharp` degrees, also over a seam where two pieces of a surface only touch."""
        corners, faces = np.vstack(self.corners), np.vstack(self.faces)
        q = corners[faces]
        wide = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        flat = wide / np.maximum(np.linalg.norm(wide, axis=1, keepdims=True), 1e-9)
        _, place = np.unique((corners / 0.05).round().astype(np.int64), axis=0, return_inverse=True)
        place, face = place.ravel()[faces.ravel()], np.repeat(np.arange(len(faces)), 4)
        order = np.argsort(place, kind="stable")
        place, face = place[order], face[order]
        out, near, k = wide[face].copy(), np.cos(np.radians(sharp)), 1
        while (place[k:] == place[:-k]).any():
            same = np.nonzero(place[k:] == place[:-k])[0]
            a, b = same, same + k
            like = (flat[face[a]] * flat[face[b]]).sum(1) > near
            out[a[like]] += wide[face[b[like]]]
            out[b[like]] += wide[face[a[like]]]
            k += 1
        back = np.empty_like(out)
        back[order] = out
        return (back / np.maximum(np.linalg.norm(back, axis=1, keepdims=True), 1e-9)).reshape(-1, 4, 3)

    def slots(self):
        return np.concatenate(self.slot)

    def triangles(self):
        return sum(self.count.values())


def board(body, name, middle, half, at=LEVEL, segs=3, strips=2, soil=0.0, tone=None, torn=(1.5, 1.5), ends=True, row=None):
    """A board: `half` is half its length, width and thickness, its broad side looks along its own z. Worn: its width wanders, its ends are split."""
    rng, (long, wide, thick) = body.rng, half
    row = int(rng.integers(made.BOARDS)) if row is None else row
    tone = rng.uniform(0.38, 0.62) if tone is None else tone
    x, y = np.linspace(-1, 1, segs + 1), np.linspace(-1, 1, strips + 1)
    px = np.broadcast_to(x[:, None] * long, (segs + 1, strips + 1)).copy()
    for e, t in ((0, torn[0]), (-1, torn[1])):
        px[e] += (1 if e == 0 else -1) * rng.uniform(0, t, strips + 1) * 2
    edge = 1 + rng.normal(0, 0.035, (segs + 1, 2))
    py = y[None] * wide * np.where(y[None] < 0, edge[:, :1], edge[:, 1:])
    bow = rng.normal(0, 0.0022) * long * (x**2 - 0.4)
    pz = thick + bow[:, None] + rng.normal(0, 0.16, px.shape) * (strips > 1)
    start, size = rng.uniform(0, max(WIDE - 2 * long - 3, 0.1)), min(1.0, (WIDE - 3) / (2 * long))
    low = PANELS["boards"].low + row * made.BOARD + made.EDGE
    room = made.BOARD - 2 * made.EDGE
    squeeze = min(1.0, room / (2 * wide * 1.07))
    left = PANELS["boards"].left + start

    def lay(u, v):
        return np.stack(np.broadcast_arrays(left + (u + long) * size, low + np.clip((v + wide) * squeeze + (room - 2 * wide * squeeze) * 0.5, 0, room)), -1)

    put = lambda q: np.asarray(q) @ np.asarray(at, float).T + middle  # noqa: E731
    top = np.stack((px, py, pz), -1)
    body.grid(name, put(top), lay(px, py), tone, soil)
    for s in (0, -1):
        line = top[:, s]
        under = line - (0, 0, 2 * thick)
        p = np.stack((under, line) if s == 0 else (line, under), 1)
        v = np.array((0, 2 * thick)) + (2.0 if s == 0 else room - 2 * thick - 2.0)
        place = np.stack(np.broadcast_arrays(left + (line[:, None, 0] + long) * size, low + v[None]), -1)
        body.grid(name, put(p), place, tone * 0.92, soil)
    if ends:
        for s in (0, -1):
            line = top[s]
            under = line - (0, 0, 2 * thick)
            p = np.stack((line, under) if s == 0 else (under, line), 1)
            place = np.stack(np.broadcast_arrays(left + 5 + np.array((0, 2 * thick))[None] + (0 if s == 0 else 30), low + (line[:, None, 1] + wide) * squeeze), -1)
            body.grid(name, put(p), np.clip(place, None, [[left + WIDE, low + room]]), tone * 0.72, soil)


def trunk(body, name, a, b, r, around=8, segs=3, pointed=0.0, ends=(True, True), soil=0.0, tone=None, thinner=0.15, bark=None, bent=0.007):
    """A round log from `a` to `b`: sawn at its ends, or cut to a point with an axe over the last `pointed` cm."""
    rng, a, b = body.rng, np.asarray(a, float), np.asarray(b, float)
    long = np.linalg.norm(b - a)
    way, side, up = (q[0] for q in frames((b - a)[None]))
    tone = rng.uniform(0.38, 0.62) if tone is None else tone
    t = np.linspace(0, 1, segs + 1) * (1 - pointed / long)
    bend = np.sin(np.pi * t)[:, None] * (rng.normal(0, bent) * side + rng.normal(0, bent) * up) * long
    c = 2 * np.pi * np.arange(around + 1) / around
    size = r * (1.05 - thinner * t[:, None]) * (1 + np.pad(rng.normal(0, 0.035, (segs + 1, around)), ((0, 0), (0, 1)), "wrap"))
    ring = np.cos(c)[:, None] * side + np.sin(c)[:, None] * up
    p = a + t[:, None, None] * (b - a) + bend[:, None] + size[..., None] * ring[None]
    k = bark if bark is not None else (int(rng.integers(3)) if 2 * np.pi * r < 57 else 3 + int(rng.integers(2)))
    start, share = rng.uniform(0, max(WIDE - long - 2, 0.1)), min(1.0, (WIDE - 2) / long)
    u, v = PANELS["bark"].left + start + t * long * share, PANELS["bark"].low + made.strip_of(k) + made.ROUND[k] * np.arange(around + 1) / around
    body.grid(name, p, np.stack(np.broadcast_arrays(u[:, None], v[None]), -1), tone, soil)
    if pointed:
        facets = int(rng.integers(3, 5)) if around >= 8 else 3
        face = np.cos(((c * facets / (2 * np.pi)) % 1 - 0.5) * 2 * np.pi / facets)
        last, end = size[-1], p[-1].mean(0) * 0 + a + t[-1] * (b - a) + bend[-1]
        rows = [last * 1.0, np.minimum(last * 0.97, last * 0.56 / face), last * 0.09]
        q = np.stack([end + way * z * pointed + h[:, None] * ring for h, z in zip(rows, (0.0, 0.45, 1.0), strict=True)])
        cut = PANELS["cut"]
        u0 = cut.left + made.DISCS * made.DISC + rng.uniform(3, 120)
        place = np.stack(np.broadcast_arrays(u0 + np.array((0, 0.45, 1.0))[:, None] * pointed, cut.low + 2 + 22 * np.arange(around + 1)[None] / around), -1)
        body.grid(name, q, place, tone * 0.84, soil)
    for which, (e, s) in enumerate(((0, -1), (-1, 1))):
        if not ends[which] or (pointed and which == 1):
            continue
        q = p[e, :-1] + way * s * 0.4
        faces = [(0, i, i + 1, i + 2) for i in range(1, around - 2, 2)]
        if s > 0:
            faces = [f[::-1] for f in faces]
        cut, d = PANELS["cut"], int(rng.integers(made.DISCS))
        spin = rng.uniform(0, 6.28)
        disc = np.stack((np.cos(spin - c[:-1] * s), np.sin(spin - c[:-1] * s)), 1) * min(r, 12.2) + (cut.left + (d + 0.5) * made.DISC, cut.low + made.DISC / 2)
        body.add(name, q, faces, disc[np.array(faces)], tone * 0.66, soil)


def hurdle(body, name, left, right, foot, y, soil=0.0, tone=0.5, first=0, wander=3.0):
    """Wickerwork that looks to -y. `first`: how many steps of half a stake along the panel it begins."""
    lu, lv, lz = made.weave_grid(made.HURDLE)
    step = lu[1, 0]
    n = int(round((right - left) / step)) + 1
    at = (np.arange(n) + first) % (len(lu) - 1)
    u = lu[0] * 0 + (np.arange(n) * step)[:, None] + left
    flat = np.stack((u, 0 * u, lv[at] + 90.0 * first), -1)
    own = wander * noise(flat + body.rng.uniform(0, 5e3, 3), 130, 3)
    p = np.stack((u, y - lz[at] + own, foot + lv[at]), -1)
    # A RUN ends where the panel does: the places go on and the panel begins anew.
    for a, b in _runs(n, first, len(lu) - 1):
        place = np.stack((PANELS["hurdle"].left + (np.arange(a, b + 1) + first - ((a + first) // (len(lu) - 1)) * (len(lu) - 1))[:, None] * step + 0 * lv[: b - a + 1], PANELS["hurdle"].low + lv[: b - a + 1]), -1)
        body.grid(name, p[a : b + 1], place, tone, soil)
    # ITS TOP is a hand wide: one looks down on the last rods.
    edge = p[:, -1]
    back = edge + (0, 5.5, 0) + np.c_[0 * edge[:, 0], body.rng.normal(0, 0.6, n), body.rng.normal(-0.5, 0.8, n)]
    for a, b in _runs(n, first, len(lu) - 1):
        u0 = PANELS["hurdle"].left + (np.arange(a, b + 1) + first - ((a + first) // (len(lu) - 1)) * (len(lu) - 1)) * step
        place = np.stack((np.stack((u0, u0), 1), np.broadcast_to(PANELS["hurdle"].low + np.array((120.0, 126.0)), (b - a + 1, 2))), -1)
        body.grid(name, np.stack((edge, back), 1)[a : b + 1], place, tone, soil)
    top = p[:, -1].mean(0)[2]
    for k in range(0, n, 2):
        x, yy = p[k, -1, :2]
        if k in (0, n - 1):
            continue
        trunk(body, name, (x, yy + 2.5, top - 9), (x + body.rng.normal(0, 2), yy + 2.5 + body.rng.normal(0, 2), top + body.rng.uniform(3, 20)), body.rng.uniform(2.2, 3.0), 6, 1, soil=soil, ends=(False, True))


def _runs(n, first, period):
    a, out = 0, []
    while a < n - 1:
        b = min(n - 1, a + period - (a + first) % period)
        out.append((a, b))
        a = b
    return out


def earth(body, name, p, soil=0.35, tone=0.5, shift=None):
    """A surface of dug earth: n by m corners, its picture as long as it is. Along m it may be longer than the panel is high: then the panel begins anew."""
    p = np.asarray(p, float)
    u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=-1).mean(1))]
    v = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=1), axis=-1).mean(0))]
    panel, at = PANELS["earth"], body.rng.uniform(0, 1, 2) if shift is None else shift
    u = u * min(1.0, panel.wide / max(u[-1], 1e-6))
    u = u + at[0] * (panel.wide - u[-1])
    times = int(np.ceil(v[-1] / panel.high - 0.15))
    cuts = np.unique(np.round(np.linspace(0, len(v) - 1, max(times, 1) + 1)).astype(int))
    for a, b in zip(cuts[:-1], cuts[1:], strict=True):
        own = v[a : b + 1] - v[a]
        own = own * min(1.0, panel.high / max(own[-1], 1e-6))
        own = own + at[1] * (panel.high - own[-1])
        place = np.stack(np.broadcast_arrays(panel.left + u[:, None], panel.low + own[None]), -1)
        body.grid(name, p[:, a : b + 1], place, tone, soil)


def clod(body, name, at, size, soil=0.3, tone=None, around=6, flat=0.75, panel="earth"):
    """A lump of earth: 40 triangles, no under side."""
    rng = body.rng
    c = 2 * np.pi * (np.arange(around) + rng.uniform(-0.25, 0.25, around)) / around + rng.uniform(0, 6)
    rings = [np.c_[np.cos(c) * s, np.sin(c) * s, np.full(around, z)] * rng.uniform(0.8, 1.15, (around, 1)) for s, z in ((0.80, -0.5), (1.0, 0.05), (0.80, 0.62), (0.34, 0.95))]
    p = np.stack(rings) * (size, size * rng.uniform(0.75, 1.0), size * flat) @ turn(rng.normal(0, 0.2), rng.normal(0, 0.2), rng.uniform(0, 6)).T + at
    panel = PANELS[panel]
    left, low = panel.left + rng.uniform(2, 380 - 4 * size), panel.low + rng.uniform(2, max(panel.high - 4 * size - 2, 2.1))
    i = np.arange(around)
    faces = [(k * around + a, k * around + (a + 1) % around, (k + 1) * around + (a + 1) % around, (k + 1) * around + a) for k in (0, 1, 2) for a in i]
    top = 3 * around
    faces += [(top, top + 1, top + 2, top + 3), (top, top + 3, top + 4, top + 5)]
    flat_ = np.concatenate([np.stack((np.cos(c) * s, np.sin(c) * s), 1) * size * 1.5 for s in (1.3, 0.95, 0.65, 0.25)]) + (left + 2 * size, low + 2 * size)
    body.add(name, p.reshape(-1, 3), faces, flat_[np.array(faces)], rng.uniform(0.4, 0.6) if tone is None else tone, soil)


def basket(body, at, r=33.0, high=88.0, lean=(0.0, 0.0), soil=0.0, fill=1.0, torn=0.0, tone=0.5):
    """A basket of woven rods, full of earth. `torn`: how much of its rim is broken down, `fill`: how full it is."""
    rng = body.rng
    lu, lv, lz = made.weave_grid(made.BASKET)
    n = (len(lu) - 1) // 2
    half = int(rng.integers(2)) * n
    u, v, z = lu[half : half + n + 1], lv[half : half + n + 1], lz[half : half + n + 1]
    a = 2 * np.pi * np.arange(n + 1) / n
    belly = r * (1 + 0.07 * np.sin(np.pi * v / v.max()))
    rim = np.clip(np.cos(a - 1.2) - 1 + 0.9, 0, 1) * torn * 34 + np.pad(rng.uniform(0, 2.2, n), (0, 1), "wrap")
    far = v * high / v.max()
    far = np.minimum(far, high - rim[:, None] - (high - far) * 0.2)
    out = (belly + z) * (1 + 0.03 * np.sin(2 * a + rng.uniform(0, 6)))[:, None] + 9 * torn * np.clip((far - high * 0.5) / high, 0, 1) * (rim[:, None] > 5)
    at, lie = np.asarray(at, float), turn(lean[0], lean[1], rng.uniform(0, 6.28))
    put = lambda q: np.asarray(q) @ lie.T + at  # noqa: E731
    p = np.stack((out * np.cos(a)[:, None], out * np.sin(a)[:, None], far), -1)
    panel = PANELS["basket"]
    body.grid("basket", put(p), np.stack((panel.left + u, panel.low + v), -1), tone, soil)
    edge, ring = p[:, -1], np.stack((np.cos(a), np.sin(a), 0 * a), -1)
    inner = edge - ring * 5.0 - (0, 0, 1) * np.pad(rng.uniform(0, 1.5, n), (0, 1), "wrap")[:, None]
    deep = inner - ring * 0.6 - (0, 0, 13.0)
    place = np.stack((np.repeat((panel.left + u[:, :1]), 3, 1), np.broadcast_to(panel.low + np.array((60.0, 65.0, 78.0)), (n + 1, 3))), -1)
    body.grid("basket", put(np.stack((edge, inner, deep), 1)), place, tone * 0.9, soil)
    for k in range(1, n, 2):
        top = edge[k] - ring[k] * 2.5
        trunk(body, "basket", put(top - (0, 0, 7)), put(top + ring[k] * rng.normal(0.4, 1) + (0, 0, rng.uniform(3, 12) * (1 - 0.5 * torn))), rng.uniform(1.6, 2.1), 4, 1, ends=(False, False), tone=0.62, soil=soil, bark=int(rng.integers(3)))
    # THE EARTH in it: a low heap with lumps on it.
    m = 9
    b, heap = 2 * np.pi * np.arange(m + 1) / m, []
    for s, z in ((1.0, -9.0), (0.72, 1.0), (0.38, 4.5), (0.02, 6.0)):
        w = np.pad(rng.normal(0, 1.3, m), (0, 1), "wrap") * (s > 0.1)
        dip = np.interp(b, a, rim)
        heap.append(np.stack((np.cos(b) * s * (r - 1), np.sin(b) * s * (r - 1), high + z * fill - 20 * (1 - fill) + w - 0.8 * dip * s), -1))
    earth(body, "earth", put(np.stack(heap, 1)), 0.25, 0.5)
    for _ in range(7):
        q, c = (r - 10) * np.sqrt(rng.random()), rng.uniform(0, 6.28)
        size = np.clip(5.5 * (rng.random() + 0.05) ** (-1 / 2.4), 5.5, 12)
        clod(body, "clod", put((q * np.cos(c), q * np.sin(c), high - 20 * (1 - fill) + 4 * fill * (1 - (q / r) ** 2) - 0.8 * np.interp(c, a, rim) * q / r + size * 0.25)), size, 0.2)
    return put
