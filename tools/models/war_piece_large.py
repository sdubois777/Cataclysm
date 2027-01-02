"""The large things of War's battlefield: the giant's sword, the palisade with its corners and gate, and the four engines, each also broken.

Bombard, trebuchet and catapult are the approved pictures' own (`war_field_engines.py` of the pictures' scripts: the same timbers at the same places),
built from light parts; the roofed ram is new, after the sheds at Les Baux and Laupen: a steep roof on posts, a trunk in ropes, an iron head far before it.
An engine's origin is the middle of its place on the ground, its face looks to +y, away from the camera. Lengths are centimetres.

    python war_piece_large.py                 counts triangles and says how large each piece is
"""

from __future__ import annotations

import contextlib
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import war_piece_camp_set as camp_set  # noqa: E402
import war_piece_iron_set as iron_set  # noqa: E402
import war_piece_set as wood_set  # noqa: E402
from field import noise  # noqa: E402
from war_piece_body import PANELS, WIDE, Body, board, clod, trunk, turn  # noqa: E402

IRON, CAMP = iron_set.PANELS, camp_set.PANELS
LIE_X, LIE_Y = turn(0, np.pi / 2), turn(-np.pi / 2)


def sheet_of(panel):
    """A panel's place, and the slot whose pictures it is on."""
    for slot, panels in ((1, IRON), (2, CAMP)):
        if panel in panels:
            return panels[panel], slot
    return PANELS[panel], 0


def low_mud(reach=26.0, most=0.85, least=0.05):
    return lambda p: least + (most - least) * np.exp(-np.clip(p[:, 2], 0, None) / reach)


class Yard:
    """Sets light parts down round one place. `turn` may lean: a frame that has sunk leans with all that is on it."""

    def __init__(self, seed, soil=None):
        self.body, self.at, self.turn = Body(seed), np.zeros(3), np.eye(3)
        self.rng, self.soil = self.body.rng, soil or low_mud()

    @contextlib.contextmanager
    def part(self, name):
        """What is added meanwhile can be had by itself: `war_siege_parts.py` cuts a weapon up by it. The piece stays as it is."""
        begun = len(self.body.corners)
        yield
        self.body.parts.setdefault(name, []).extend(range(begun, len(self.body.corners)))

    def p(self, *q):
        return self.at + self.turn @ np.asarray(q, float)

    def many(self, q):
        return np.asarray(q, float) @ self.turn.T + self.at

    def beam(self, a, b, wide, high=None, snapped=(False, False), tone=None, name="timber"):
        """A squared timber with worn edges; `snapped`: its end is torn off in splinters."""
        rng, high = self.rng, high or wide
        a, b = self.p(*a), self.p(*b)
        long = np.linalg.norm(b - a)
        way, up = (b - a) / long, self.turn[:, 2]
        if abs(way @ up) > 0.95:
            up = self.turn[:, 1]
        side = np.cross(way, up)
        side /= np.linalg.norm(side)
        up = np.cross(side, way)
        w, h, c = wide / 2, high / 2, min(1.7, wide * 0.10)
        ring = np.array(((w, c - h), (w, h - c), (w - c, h), (c - w, h), (-w, h - c), (-w, c - h), (c - w, -h), (w - c, -h)))
        tone = rng.uniform(0.38, 0.60) if tone is None else tone
        rows, t = [], (0.0, 0.5, 1.0) if long > 260 else (0.0, 1.0)
        for s in t:
            q = ring * rng.uniform(0.965, 1.03, (8, 1))
            along = np.full(8, s * long)
            for end, torn in ((0.0, snapped[0]), (1.0, snapped[1])):
                if torn and s == end:
                    along = along + (1 if end == 0 else -1) * rng.uniform(0, 1.5 * wide, 8)
            rows.append(a + along[:, None] * way + q[:, :1] * side + q[:, 1:] * up)
        p = np.stack(rows)
        panel, start = PANELS["beams"], rng.uniform(0, max(WIDE - long - 2, 0.1))
        share = min(1.0, (WIDE - 2) / long)
        corners, faces, laid, tones = p.reshape(-1, 3), [], [], np.full(8 * len(rows), tone)
        for k in range(len(rows) - 1):
            for j in range(8):
                i = (j + 1) % 8
                faces.append((k * 8 + j, (k + 1) * 8 + j, (k + 1) * 8 + i, k * 8 + i))
                # THE BROAD SIDES wear a strip each, the worn edges its rim.
                strip = panel.low + (j // 2 + k * 0 + int(tone * 97)) % wood_set.BEAMS * wood_set.BEAM
                size = min((high if j % 4 == 0 else wide) * 0.5, wood_set.BEAM / 2 - 0.8)
                v = (strip + 15 - size, strip + 15 + size) if j % 2 == 0 else (strip + 2, strip + 3.5)
                u = panel.left + start + np.array((t[k], t[k + 1])) * long * share
                laid.append(((u[0], v[0]), (u[1], v[0]), (u[1], v[1]), (u[0], v[1])))
        self.body.add(name, corners, faces, laid, tones, self.soil)
        for s, row in ((-1, 0), (1, -1)):
            torn = snapped[0 if s < 0 else 1]
            q = p[row]
            middle = q.mean(0) - s * way * (wide * 0.7 if torn else 0)
            corners = np.vstack((middle[None], q))
            faces = [(0, 1 + j, 1 + (j + 1) % 8, 1 + (j + 2) % 8) for j in range(0, 8, 2)]
            if s > 0:
                faces = [f[::-1] for f in faces]
            cut, d = PANELS["cut"], int(rng.integers(wood_set.DISCS))
            flat = np.vstack(((0, 0), ring)) * min(1, 11.5 / max(w, h)) + (cut.left + (d + 0.5) * wood_set.DISC, cut.low + wood_set.DISC / 2)
            self.body.add(name, corners, faces, flat[np.array(faces)], tone * (0.8 if torn else 0.62), self.soil)

    def block(self, name, middle, half, spin=None, panel="strap", tone=None, without_under=False, soil=None):
        """A plain box: iron bands, boxes of boards."""
        spin = self.turn if spin is None else self.turn @ spin
        place, slot = sheet_of(panel)
        half, rng = np.asarray(half, float), self.rng
        tone = rng.uniform(0.42, 0.58) if tone is None else tone
        corners, faces, laid = [], [], []
        for axis in range(3):
            for s in (-1, 1):
                if without_under and axis == 2 and s < 0:
                    continue
                i, j = (axis + 1) % 3, (axis + 2) % 3
                four = np.zeros((4, 3))
                four[:, axis] = s * half[axis]
                four[:, i], four[:, j] = half[i] * np.array((-1, 1, 1, -1)) * s, half[j] * np.array((-1, -1, 1, 1))
                swap = half[j] > half[i]
                size = np.array((half[i], half[j]))[:: -1 if swap else 1] * 2
                size = np.minimum(size, (place.wide - 2, place.high - 1.5))
                left, low = rng.uniform(0, place.wide - size[0]), (rng.integers(0, 5) * wood_set.BEAM if panel == "beams" else rng.uniform(0.7, place.high - size[1]))
                if panel in ("boards", "staves"):
                    # A SLAT wears one board of the picture and no seam.
                    wide = {"boards": wood_set.BOARD, "staves": camp_set.STAVE}[panel]
                    low = int(rng.integers(0, round(place.high / wide))) * wide + wood_set.EDGE if size[1] <= wide - 1 else low
                low = min(low, place.high - size[1])
                q = np.array(((0, 0), (1, 0), (1, 1), (0, 1))) if not swap else np.array(((0, 1), (0, 0), (1, 0), (1, 1)))
                faces.append(np.arange(4) + len(corners) * 4)
                corners.append(four)
                laid.append(q * size + (place.left + left, place.low + low))
        self.body.add(name, self.p(*middle) + np.vstack(corners) @ spin.T, faces, laid, tone, self.soil if soil is None else soil, slot)

    def bands(self, a, b, r, count, rope=False, wide=3.2, thick=1.0):
        a, b = np.asarray(a, float), np.asarray(b, float)
        way = (b - a) / np.linalg.norm(b - a)
        yaw, pitch = np.arctan2(way[1], way[0]), -np.arcsin(way[2])
        for t in np.linspace(0.12, 0.92, count):
            self.block("band", a + t * (b - a), (wide, r + thick, r + thick), turn(0, 0, yaw) @ turn(0, pitch), "rope" if rope else "strap")

    def lathe(self, name, profile, middle, spin, around=16, panel="strap", tone=0.5, torn=None, squash=1.0, arc=(0.0, 1.0), glow=0.0):
        """A profile (radius, height) turned round its axis. `torn(a)` moves the last two rows along the axis and outward: a burst rim."""
        profile = np.asarray(profile, float)
        place, slot = sheet_of(panel)
        a = 2 * np.pi * (arc[0] + (arc[1] - arc[0]) * np.arange(around + 1) / around)
        r, z = np.broadcast_to(profile[:, 0], (around + 1, len(profile))).copy(), np.broadcast_to(profile[:, 1], (around + 1, len(profile))).copy()
        if torn is not None:
            dz, dr = torn(a)
            for k, share in ((-2, 0.45), (-1, 1.0)):
                z[:, k] += dz * share
                r[:, k] += dr * share
        p = np.stack((r * np.cos(a)[:, None], r * np.sin(a)[:, None] * squash, z), -1)
        steps = np.hypot(*np.diff(profile, axis=0).T)
        run, high = np.r_[0, np.cumsum(steps)], place.high - 1.4
        u = (a - a[0]) / (2 * np.pi) * min(2 * np.pi * profile[:, 0].max(), place.wide - 2)
        tones = np.broadcast_to(np.asarray(tone, float), (len(profile),))
        start = self.rng.uniform(0, max(place.wide - u[-1] - 1, 0.1))
        q = p @ (self.turn @ spin).T + self.p(*middle)
        for k in range(len(steps)):
            size = min(steps[k], high)
            low = run[k] % high
            low = low if low + size <= high else high - size
            at = np.stack(np.broadcast_arrays(place.left + start + u[:, None], place.low + 0.7 + np.array((low, low + size))[None]), -1)
            # EACH BAND by itself: a hoop's rim stays sharp and keeps its own tone.
            self.body.grid(name, q[:, k : k + 2], at, np.repeat(((tones[k], tones[k + 1]),), around + 1, 0), self.soil, slot, glow)

    def ribbon(self, name, path, out, side, half, thick, panel="strap", tone=None):
        """A flat band along `path`, its back to where `out` points away from."""
        path, out, side = np.asarray(path, float), np.asarray(out, float), np.asarray(side, float)
        place, slot = sheet_of(panel)
        across = np.array(((-half, 0), (-half, thick), (half, thick), (half, 0)))
        p = path[:, None] + across[None, :, :1] * side + across[None, :, 1:] * out[:, None]
        # The far side of the band first when `side` and `out` would turn it inside out.
        way = path[1] - path[0]
        if np.cross(way, side) @ out[0] < 0:
            p = p[:, ::-1]
        u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
        v = np.array((0, thick, thick + 2 * half, 2 * thick + 2 * half))
        v = v * min(1, (place.high - 1) / v[-1])
        low = self.rng.uniform(0, place.high - v[-1]) if panel != "rope" else 0
        place = np.stack(np.broadcast_arrays(place.left + self.rng.uniform(0, 30) + u[:, None], place.low + low + v[None]), -1)
        self.body.grid(name, self.many(p.reshape(-1, 3)).reshape(p.shape), place, self.rng.uniform(0.42, 0.58) if tone is None else tone, self.soil, slot)

    def rope(self, points, r=1.6, tone=0.5, panel="rope", around=5):
        """One rope or thin rod: five-sided, along its points."""
        place, slot = sheet_of(panel)
        q = self.many(points)
        way = np.gradient(q, axis=0)
        way /= np.linalg.norm(way, axis=1, keepdims=True)
        ref = np.array((0.13, 0.0, 1.0)) if abs(way[:, 2]).max() < 0.9 else np.array((1.0, 0.2, 0.1))
        side = np.cross(way, ref)
        side /= np.linalg.norm(side, axis=1, keepdims=True)
        up = np.cross(side, way)
        a = 2 * np.pi * np.arange(around + 1) / around
        p = q[:, None] + r * (np.cos(a)[None, :, None] * side[:, None] + np.sin(a)[None, :, None] * up[:, None])
        u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        u *= min(1, 396 / u[-1])
        self.body.grid("rope", p, np.stack(np.broadcast_arrays(place.left + u[:, None], place.low + 0.5 + np.linspace(0, 7.0, around + 1)[None]), -1), tone, self.soil, slot)

    def round_wood(self, a, b, r, around=8, segs=1, **more):
        trunk(self.body, more.pop("name", "round wood"), self.p(*a), self.p(*b), r, around, segs, soil=self.soil, **more)

    def plank(self, middle, half, spin=None, **more):
        board(self.body, more.pop("name", "board"), self.p(*middle), half, self.turn if spin is None else self.turn @ spin, soil=self.soil, **more)

    def shot(self, middle, r, tone=None):
        """A stone ball out of six bulged squares."""
        rng, n = self.rng, 3
        tone = rng.uniform(0.34, 0.44) if tone is None else tone
        t = np.tan(np.linspace(-np.pi / 4, np.pi / 4, n + 1))
        spin = turn(*rng.uniform(0, 6, 3))
        place, shift = PANELS["ball"], None
        for axis in range(3):
            for s in (-1, 1):
                q = np.zeros((n + 1, n + 1, 3))
                q[..., axis], q[..., (axis + 1) % 3], q[..., (axis + 2) % 3] = s, t[:, None] * s, t[None]
                q /= np.linalg.norm(q, axis=-1, keepdims=True)
                # ONE lie of the surface for all six, so that they meet at their rims.
                own = rng.uniform(0, 1)
                shift = own if shift is None else shift
                q = q * (1 + 0.022 * noise(q * 40 + shift * 400, 34, 3))[..., None]
                size = min(1.5 * r, place.high - 4)
                at = np.array((place.left + rng.uniform(1, place.wide - size - 1), place.low + rng.uniform(1, place.high - size - 1)))
                uv = at + np.stack(np.meshgrid(*[np.linspace(0, size, n + 1)] * 2, indexing="ij"), -1)
                self.body.grid("ball", self.p(*middle) + r * q @ spin.T, uv, tone, np.maximum(self.soil(self.p(*middle) + r * q.reshape(-1, 3) @ spin.T), 0.22))

    def wheel(self, place, r=44.0, wide=9.0, spin=LIE_X, tone=0.48, hub=True):
        """A wheel out of three thick boards with an iron tyre; its axle runs along its own z, `spin` lays it."""
        around, rng = 18, self.rng
        a = 2 * np.pi * np.arange(around) / around
        ring = np.stack((np.cos(a), np.sin(a)), 1) * r
        boards, low, left = PANELS["boards"], int(rng.integers(0, 4)) * wood_set.BOARD, rng.uniform(50, 340)
        for s in (-1, 1):
            p = np.c_[ring, np.full(around, s * wide / 2)] @ (self.turn @ spin).T + self.p(*place)
            faces = [(i, i + 1, around - 2 - i, around - 1 - i) for i in range(around // 2 - 1)]
            faces = [f if s > 0 else f[::-1] for f in faces]
            self.body.add("wheel", p, faces, (ring * 0.99 + (boards.left + left, boards.low + low + 48))[np.array(faces)], tone, self.soil)
        self.lathe("tyre", [(r - 2.5, -wide / 2 - 0.7), (r + 2.2, -wide / 2 - 0.7), (r + 2.2, wide / 2 + 0.7), (r - 2.5, wide / 2 + 0.7)], place, spin, around)
        if hub:
            self.lathe("hub", [(0.5, -wide - 3), (6, -wide - 3), (9, -wide / 2), (9, wide / 2), (6, wide + 3), (0.5, wide + 3)], place, spin, 8)


# the sword --------------------------------------------------------------------------------------------------------------------------


def forged(line, wide, high, seed, blows=()):
    """`war_field_parts.forged` with eight corners round: ridge above and below, an edge at each side, flats between."""
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.cross(way, (0, 0, 1.0))
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    up = np.cross(side, way)
    a = 2 * np.pi * np.arange(9) / 8
    c, s = np.cos(a), np.sin(a)
    r = np.broadcast_to((np.abs(c) ** 1.12 + np.abs(s) ** 1.12) ** (-1 / 1.12), (len(line), 9)).copy()
    along = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    bare = np.broadcast_to(np.where(np.arange(9) % 2 == 0, 1.0, 0.0), r.shape).copy()
    for where, which, deep, long in blows:
        x = np.abs(along / along[-1] - where) * along[-1] / long
        hit = (np.clip(1 - x, 0, 1) ** 0.55)[:, None] * np.array([np.clip(1 - (min((k - 2 * which) % 8, (2 * which - k) % 8) / 2.0) ** 2, 0, 1) for k in range(9)])[None]
        r = r * (1 - deep * hit)
        bare = np.maximum(bare, hit)
    y, z = r * c * np.asarray(wide)[:, None], r * s * np.asarray(high)[:, None]
    p = line[:, None] + y[..., None] * side[:, None] + z[..., None] * up[:, None]
    p[:, 1:8] += noise(p[:, 1:8], 20, seed)[..., None] * (p[:, 1:8] - line[:, None]) * 0.07
    return p, along, bare


def sword():
    """The blade of a giant over a filled trench: ten and a half metres of it are walked on, hilt and guard lie before it. Origin where it crosses the trench's middle."""
    yard = Yard(201, low_mud(5.0, 0.75, 0.0))
    body, rng = yard.body, yard.rng
    lay = turn(0, 0, np.pi / 2)                       # its length runs along +y
    shift = np.array((-480.0, 0.0, 8.0))

    def put(q):
        q = np.asarray(q, float)
        return (q.reshape(-1, 3) + shift) @ lay.T

    upper, _, across = iron_set.blade()
    # ROWS where the edges turn: every notch keeps its two rims and its bottom.
    rows, edges = [0, len(upper) - 1], upper[:, (0, -1)][..., :2]
    while len(rows) < 104:
        rows.sort()
        worst, at = 0, None
        for i, j in zip(rows[:-1], rows[1:], strict=True):
            if j - i < 2:
                continue
            t = np.linspace(0, 1, j - i + 1)[:, None, None]
            off = np.abs(edges[i : j + 1] - (edges[i] + t * (edges[j] - edges[i]))).max((1, 2)) + 0.02 * (j - i)
            if off.max() > worst:
                worst, at = off.max(), i + int(off.argmax())
        if at is None:
            break
        rows.append(at)
    middle = int(np.abs(upper[:, 24, 0] - iron_set.CUT).argmin())
    rows = np.unique([*rows, middle])
    columns = np.array((0, 3, 9, 15, 18, 20, 23, 24, 27, 29, 32, 38, 44, 47))
    p, near = upper[np.ix_(rows, columns)], across[np.ix_(rows, columns)]
    cut = int(np.searchsorted(rows, middle))
    for name, part, start in (("blade_a", slice(0, cut + 1), 0.0), ("blade_b", slice(cut, None), iron_set.BLADE_LONG - iron_set.BLADE)):
        q, panel = p[part], IRON[name]
        place = q[..., :2] - (start, -80.0) + (panel.left, panel.low)
        body.grid("blade", put(q[:, ::1]).reshape(q.shape), place, 0.5 + 0.10 * np.clip((near[part] - 0.85) / 0.15, 0, 1), yard.soil, True)
        # ITS EDGE goes down into the mud, a little inward.
        for s, k in ((-1, 0), (1, -1)):
            rim = q[:, k]
            under = rim + (0, -s * 2.5, -11.0)
            pair = np.stack((under, rim) if s < 0 else (rim, under), 1)
            uv = np.stack((place[:, k] + (0, -s * 9), place[:, k] + (0, -s * 1.0)) if s < 0 else (place[:, k] + (0, -s * 1.0), place[:, k] + (0, -s * 9)), 1)
            body.grid("blade", put(pair).reshape(pair.shape), uv, 0.56, yard.soil, True)
    # THE BROKEN POINT: bright, grainy, slanting.
    rim = p[-1]
    under = rim - (4, 0, 14.0)
    pair = np.stack((rim, under), 1)
    uv = IRON["great"]
    body.grid("blade", put(pair).reshape(pair.shape), np.stack(np.broadcast_arrays(uv.left + 20 + np.array((0, 14.0))[None], uv.low + 75 + rim[:, None, 1] * 0.45), -1), 0.60, yard.soil, True)
    # GUARD AND BLOCK, as the approved one is forged.
    dice = np.random.default_rng(5)
    bent = lambda q: -20 + 46 * np.abs(q) ** 2.4  # noqa: E731
    bars = []
    for s in (-1, 1):
        t = np.linspace(-0.02, 1, 40)
        q = np.clip(t, 0, 1)
        line = np.c_[bent(q), s * 252 * t, -3.0 * q**2]
        wide = np.interp(q, (0, 0.10, 0.22, 0.55, 0.80, 0.93, 1), (33, 31, 23, 17.5, 18.5, 24, 9))
        high = np.interp(q, (0, 0.10, 0.22, 0.55, 0.80, 0.93, 1), (31, 29, 23, 18.5, 13.5, 7.5, 0.8))
        bars.append(forged(line, wide, high, 5 + 3 * s, [(dice.uniform(0.15, 0.92), int(dice.choice((0, 1, 1, 2))), dice.uniform(0.12, 0.30), dice.uniform(9, 16)) for _ in range(9)]))
        for way, size, long in ((1, 1.0, 74), (-1, 0.86, 60)):
            u = np.linspace(0, 1, 15)
            y = s * (196 + (long + 44) * (u - 0.30 * u**3))
            x = bent(np.minimum(np.abs(y) / 252, 1)) + way * (6.0 + 46 * u**1.6)
            bars.append(forged(np.c_[x, y, -3.0 + 7.0 * u**2], size * np.interp(u, (0, 0.25, 0.75, 1), (9.0, 16.5, 9.0, 1.2)), np.interp(u, (0, 0.25, 0.75, 1), (4.0, 7.4, 4.8, 1.0)), 12 + way + s, [(0.5, int(dice.choice((0, 2))), 0.3, 12)]))
    t = np.linspace(0, 1, 18)
    bars.append(forged(np.c_[-66 + 166 * t, 0 * t, 0 * t], np.interp(t, (0, 0.10, 0.30, 0.55, 1), (30, 34, 47, 40, 1.5)), np.interp(t, (0, 0.10, 0.30, 0.55, 1), (28, 31, 35, 28, 13.5)), 25, [(0.36, 1, 0.16, 14)]))
    panel = IRON["great"]
    for q, along, bare in bars:
        left = rng.uniform(0, max(0.1, panel.wide - along[-1] - 2))
        v = np.linspace(2, 146, 9)
        body.grid("guard", put(q).reshape(q.shape), np.stack(np.broadcast_arrays(panel.left + left + along[:, None], panel.low + v[None]), -1), 0.30 + 0.22 * np.clip(bare, 0, 1), yard.soil, True)
    # GRIP AND POMMEL: wire round wood, torn open in places.
    profile = [(0.5, -393), (13, -391), (15, -384), (17, -379), (32, -371), (43, -355), (45, -342), (42, -326), (32, -313), (22, -308), (21.5, -303)]
    for k, x in enumerate(np.arange(-300, -46, 12.7)):
        whole = noise(np.array([[x, 0.0, 0.0]]), 60, 3)[0] < 0.42
        big = 29.5 if abs(x + 176) < 8 else (26.8 - 1.8 * (k % 2)) if whole else 22.8
        profile += [(big, x), (22.0 if whole else 22.4, x + 6.3)]
    profile += [(23, -46), (22, -30)]
    tones = np.array([0.36 if r < 22.9 else 0.56 for r, _ in profile])
    yard.at, yard.turn = lay @ shift, lay
    yard.lathe("grip", profile, (0, 0, 0), turn(0, np.pi / 2), 14, "gun", tones)
    # BOARDS lead up to it from both sides, so that one walks over and not against it; logs keep it from rolling.
    for s, first in ((1, 430), (-1, 395)):
        for k in range(6):
            lean = turn(0, 0, np.pi / 2 + rng.normal(0, 0.03)) @ turn(0, s * (0.10 + rng.normal(0, 0.01)))
            yard.plank((first + 23.5 * k, s * (114 + 2 * (k % 2)), -4.2), (rng.uniform(52, 60), 11.2, 2.3), lean, name="ramp", segs=3, strips=2, tone=rng.uniform(0.30, 0.48))
    for x in (150, 262, 640, 730):
        for s in (-1, 1):
            yard.round_wood((x, s * 98, -7), (x + rng.normal(0, 9), s * 62, -6), 6.5, name="wedge")
    return body


# the four engines ---------------------------------------------------------------------------------------------------------------------


def straps(yard, r, x_low, y, axis_z, foot, half=5.5):
    """An iron band over a barrel and down to its bed."""
    t = np.linspace(0, np.pi, 11)
    path = np.r_[[(r + 1, y, foot)], np.c_[(r + 1) * np.cos(t), np.full(11, y), axis_z + (r + 1) * np.sin(t)], [(-r - 1, y, foot)]]
    out = np.r_[[(1, 0, 0)], np.c_[np.cos(t), 0 * t, np.sin(t)], [(-1, 0, 0)]]
    yard.ribbon("strap", path, out, (0, 1.0, 0), half, 1.5)


def cords(yard, r, y, axis_z):
    t = np.linspace(-0.35, np.pi + 0.35, 13)
    path = np.c_[r * np.cos(t), np.full(13, y) + 1.6 * np.sin(2 * t), axis_z + r * np.sin(t)]
    yard.ribbon("rope", path, np.c_[np.cos(t), 0 * t, np.sin(t)], (0, 1.0, 0), 5.5, 2.4, "rope", 0.5)


#: z along the barrel, as approved: the narrow chamber, then the wide barrel with a hoop every hand.
def _barrel(low=-178.0, high=219.0):
    line = [(0.5, -178), (13, -178), (20, -174), (29, -170), (29, -158), (25, -156)]
    for z in np.arange(-154, -52, 25.0):
        line += [(25, z + 19), (28.4, z + 20), (28.4, z + 24.5), (25, z + 25)]
    line += [(27, -48), (38, -40)]
    for k, z in enumerate(np.arange(-40, 190, 38.0)):
        out, wide = (43.5, 11.0) if k % 2 == 0 else (41.3, 6.0)
        line += [(37.5 + 0.6 * k, z + 37 - wide), (out + 0.6 * k, z + 37.6 - wide), (out + 0.6 * k, z + 37.4), (37.5 + 0.6 * k, z + 38)]
    line += [(44, 190), (49, 196), (50.5, 208), (49.5, 215), (46, 219), (28, 219), (25, 214), (25, 130), (0.5, 130)]
    return [q for q in line if low <= q[1] <= high or (q[0] <= 28 and q[1] >= 130 and high > 200)]


def _tones(line, bright=0.80, base=0.34):
    """Hoops and the mouth's rim are rubbed bare, the barrel between them is black from fire, its inside dark."""
    r = np.array([q[0] for q in line])
    z = np.array([q[1] for q in line])
    wide = np.interp(z, (-178, -50, -40, 190, 219), (25.5, 25.5, 38, 42, 43))
    tone = np.where(r > wide + 2.0, bright, base)
    tone[(z > 190) & (r > 43)] = 0.95
    last = int(np.argmax(z))
    tone[last + 1 :] = 0.10
    return tone


def bombard(broken=False):
    yard = Yard(211 + broken, low_mud(30))
    rng, body = yard.rng, yard.body
    if broken:
        body.fire = lambda p: 0.95 * np.clip(1.25 - np.hypot(p[:, 0], p[:, 1] - 30) / 150, 0, 1) * np.clip(1.2 - p[:, 2] / 130, 0.3, 1)
    for x in (-37, 37):
        if broken and x > 0:
            yard.beam((x, -196, 17), (x, 12, 15), 34, 38, (False, True))
            yard.beam((x + 16, 48, 10), (x + 44, 190, 17), 34, 38, (True, False))
            continue
        yard.beam((x, -196, 17), (x, 176, 17), 34, 38)
        yard.bands((x, -196, 17), (x, 176, 17), 18.5, 4, wide=4)
    for y in (-160, -60, 60, 150):
        yard.beam((-78, y, 10), (78 if not broken or y < 0 else 30, y, 10), 24, 20, (False, broken and y > 0))
    up = turn(-np.pi / 2 + 0.085)
    axis = np.array((0, 8, 74.0))
    if not broken:
        line = _barrel()
        yard.lathe("barrel", line, axis, up, 20, "gun", _tones(line))
        places = (-92, 24, 128)
    else:
        # BURST: the chamber lies where it was, torn open like a bud; the barrel has been thrown off its bed and lies aslant, its bore to the camera's side.
        places = (-92,)
        rear = [q for q in _barrel() if q[1] < 34]
        petals = lambda a: ((30 * np.cos(3 * a + 0.6) + 15 * np.cos(7 * a)) * 1.0 - 6, 15 + 16 * np.cos(3 * a + 0.9))  # noqa: E731
        rear += [(40, 30), (43, 46)]
        yard.lathe("barrel", rear, axis, up, 24, "gun", np.r_[_tones(rear)[:-2], 0.5, 0.72], petals)
        inner = [(40, 46), (30, 20), (26, -30), (0.5, -40)]
        yard.lathe("inside", inner, axis + up @ np.array((0, 0, 0.0)), up, 24, "gun", (0.3, 0.12, 0.08, 0.06))
        front = [q for q in _barrel() if q[1] > 72]
        torn = [(44, 48), (40, 72)]
        lie = turn(0, 0, -0.62) @ turn(-np.pi / 2 - 0.05) @ turn(0, 0, 1.0)
        at = np.array((118, 96, 47.0))
        last = [(0.5, 90), (34, 84)]
        whole = np.array([*last, *torn, *front], float)
        whole[:, 1] -= 140
        tones = np.r_[0.06, 0.14, 0.72, 0.5, _tones(front)]
        a_torn = len(body.corners)
        yard.lathe("barrel", whole, at, lie, 24, "gun", tones)
        for k in range(a_torn, len(body.corners)):
            # Its torn end is ragged as well.
            q = (body.corners[k] - at) @ lie
            near = np.clip((-80 - q[:, 2]) / 12, 0, 1)
            a = np.arctan2(q[:, 1], q[:, 0])
            q[:, 2] += near * (16 * np.cos(3 * a) + 8 * np.cos(8 * a + 1))
            body.corners[k] = q @ lie.T + at
        for _ in range(5):
            a = rng.uniform(0, 6.28)
            yard.ribbon("splinter", [(140 * np.cos(a) - 20, 120 * np.sin(a) + 30, 2), (140 * np.cos(a), 120 * np.sin(a) + 42, 9), (140 * np.cos(a) + 24, 120 * np.sin(a) + 48, 3)],
                        [(0, 0, 1.0)] * 3, (-0.4, 0.9, 0), rng.uniform(5, 9), 2.5, "gun", 0.6)
        t = np.linspace(0, 2 * np.pi, 15)
        ring = np.c_[-112 + 47 * np.cos(t), 92 + 45 * np.sin(t), 5 + 4 * np.sin(t + 1)]
        yard.ribbon("hoop", ring, np.c_[np.cos(t), np.sin(t), 0 * t], (0.05, 0.1, 1.0), 4.5, 3, "gun", 0.64)
    for y in places:
        c = axis + up @ np.array((0, 0, y))
        yard.beam((-62, c[1], 36), (62, c[1], 36), 24, 28)
        straps(yard, 30 if y < -30 else 46, 0, c[1], c[2], 22)
    for z in (-70, 78) if not broken else (-70,):
        c = axis + up @ np.array((0, 0, z))
        cords(yard, 30 if z < 0 else 45.5, c[1], c[2])
    # THE WALL for its kick.
    with yard.part("wall"):
        for k, x in enumerate(np.linspace(-66, 66, 5)):
            if broken and k in (3, 4):
                yard.round_wood((x, -214, -10), (x + 8, -226, 22 + 18 * (k == 3)), 14.5, 10, segs=1, ends=(False, True), name="kick post")
                continue
            yard.round_wood((x, -214 + rng.normal(0, 2), -20), (x + rng.normal(0, 3), -224, 84 + rng.normal(0, 7)), 14.5, 10, segs=2, ends=(False, True), name="kick post")
        yard.beam((-92, -196, 42), (92 if not broken else 24, -196, 42), 22, 26, (False, broken))
        for x in (-60, 60):
            yard.beam((x, -238, 58), (x * 1.1, -330, 0), 17, 17)
    return body


def _skein(yard, a, b, r=17.0, torn=False):
    """The twisted ropes that drive an arm: every length of it turns the ropes on by one."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    n, around, step = 9, 12, wood_set.ROPE
    t = np.linspace(0, 1, n)
    way = (b - a) / np.linalg.norm(b - a)
    side, up = np.cross(way, (0, 0, 1.0)), np.array((0, 0, 1.0))
    size = r * (1 - 0.28 * np.sin(np.pi * t))
    for k in range(n - 1):
        c = 2 * np.pi * (np.arange(around + 1)) / around
        twist = (t[k : k + 2] - 0.5) * 3.0 * (1 if k < (n - 1) / 2 else -1)
        ring = [a + t[k + i] * (b - a) + size[k + i] * (np.cos(c + twist[i])[:, None] * side + np.sin(c + twist[i])[:, None] * up) for i in (0, 1)]
        p = np.stack(ring)
        place = np.stack(np.broadcast_arrays(PANELS["rope"].left + np.array((0, 26.0))[:, None] + 26 * k, PANELS["rope"].low + (np.arange(around + 1) % 2)[None] * 2 * step + 2 * step * (k % 3)), -1)
        yard.body.grid("skein", yard.many(p.reshape(-1, 3)).reshape(p.shape), place, 0.5, yard.soil)


def catapult(broken=False):
    """A thrower with one arm: a heavy frame on four wheels, a thick skein of twisted rope, the arm drawn down and held by a hook."""
    yard = Yard(221 + broken, low_mud(28))
    body = yard.body
    if broken:
        # ONE FRONT WHEEL IS GONE and the frame has sunk to that corner.
        yard.turn, yard.at = turn(-0.055, 0.15, 0.10), np.array((0, 0, -17.0))
        body.fire = lambda p: 0.95 * np.clip(1.2 - np.hypot(p[:, 0] - 60, p[:, 1] - 60) / 170, 0, 1)
    for x in (-88, 88):
        lost = broken and x > 0
        yard.beam((x, -232, 50), (x, 222, 50), 27, 32)
        yard.bands((x, -232, 50), (x, 222, 50), 16.5, 4, wide=4)
        yard.beam((x, 30, 60), (x, 44, 262) if not lost else (x, 38, 176), 24, 24, (False, lost))
        yard.beam((x, -128, 64), (x, 30, 214) if not lost else (x, -30, 158), 17, 19, (False, lost))
        yard.beam((x, 206, 64), (x, 54, 226) if not lost else (x, 176, 96), 19, 21, (False, lost))
        yard.bands((x, 30, 60), (x, 44, 262) if not lost else (x, 38, 150), 12.5, 2, wide=4)
        for y in (-158, 162):
            if lost and y > 0:
                continue
            yard.wheel((x * 1.37, y, 42), 41)
        yard.lathe("washer", [(1, -5), (24, -5), (26, -2), (26, 2), (24, 5), (15, 5), (15, 12), (1, 12)], (x * 1.22, 0, 60), LIE_X @ turn(0, 0.0 if x > 0 else np.pi), 14, "gun", 0.56)
    for y, wide in ((-216, 26), (-92, 20), (112, 20), (206, 26)):
        yard.beam((-104, y, 50), (104, y, 50), wide, 26)
    for y in (-158, 162):
        yard.beam((-128, y, 40), (128 if not broken or y < 0 else 112, y, 40), 13, 13)
    if not broken:
        yard.beam((-112, 44, 256), (112, 44, 256), 30, 30)
        t = np.linspace(-34, 34, 7)
        yard.lathe("pad", [(4, -36), *[(17 + 2.5 * np.cos(v / 24), v) for v in t], (4, 36)], (0, 24, 258), LIE_X, 12, "hide", 0.5)
        for x in (-22, 0, 22):
            yard.lathe("rope", [(19.0, -2.6), (22.0, -1.2), (22.0, 1.2), (19.0, 2.6)], (x, 24, 258), LIE_X, 12, "rope")
    else:
        # The cross beam has come down over the frame, one end still on the post that stands.
        yard.beam((-112, 44, 258), (46, 70, 84), 30, 30, (False, True))
    _skein(yard, (-100, 0, 60), (100, 0, 60))
    bowl = [(1, -9), (17, -8), (31, 3), (36, 16), (38, 17), (37, 19), (33, 17), (27, 6), (14, -3), (1, -4)]
    shade = (0.5, 0.5, 0.5, 0.6, 0.66, 0.66, 0.42, 0.30, 0.26, 0.24)
    if not broken:
        end = np.array((0, -252, 120.0))
        back = end + (0, -30, 6)
        with yard.part("arm"):
            yard.beam((0, 14, 58), tuple(end), 21, 19)
            yard.bands((0, 14, 58), tuple(end), 10.4, 7, True, 4.5, 1.6)
            yard.lathe("bowl", bowl, back, turn(0.24), 16, "gun", shade)
        with yard.part("stone"):
            yard.shot(back + (0, 0, 21), 25.0)
    else:
        # THE ARM has snapped: its stump stands up out of the ropes, the rest with the bowl lies on the ground beside.
        yard.beam((0, 14, 58), (6, -60, 148), 21, 19, (False, True))
        yard.bands((0, 14, 58), (6, -60, 140), 10.4, 3, True, 4.5, 1.6)
        lean, at = yard.turn, yard.at
        yard.turn, yard.at = np.eye(3), np.zeros(3)
        yard.beam((-196, -18, 11), (-236, -212, 12), 21, 19, (True, False))
        yard.bands((-196, -18, 11), (-236, -212, 12), 10.4, 4, True, 4.5, 1.6)
        yard.lathe("bowl", bowl, (-243, -248, 24), turn(0.9, 0.5), 16, "gun", shade)
        yard.wheel((212, 232, 5.5), 41, spin=turn(0.05, 0.06))
        yard.shot((-150, -290, 16), 25.0)
        yard.turn, yard.at = lean, at
    # THE WINCH draws it down.
    yard.round_wood((-84, -214, 76), (84, -214, 76), 12, 8)
    for x in (-70, 70):
        for k in range(2):
            a = 0.5 + k * np.pi / 2 + (x > 0) * 0.3
            c, s = np.cos(a) * 46, np.sin(a) * 46
            yard.round_wood((x, -214 - c, 76 - s), (x, -214 + c, 76 + s), 2.8, 6, thinner=0.0)
    if not broken:
        with yard.part("hook"):
            for x in (-9, 9):
                yard.rope([(x, -216, 88), (x * 0.8, -226, 104), (x * 0.5, -240, 118)], 1.8)
    yard.lathe("rope", [(11, -14), (15, -12), (15, 12), (11, 14)], (0, -214, 76), LIE_X, 10, "rope")
    return body


def trebuchet(broken=False):
    """The largest of the four: an arm of ten metres on two high frames, with a box of earth and stones for its weight."""
    yard = Yard(231 + broken, low_mud(30))
    rng, body = yard.rng, yard.body
    if broken:
        body.fire = lambda p: 0.95 * np.clip(1.25 - np.hypot(p[:, 0] - 60, p[:, 1] + 20) / 210, 0, 1) * np.clip(1.35 - p[:, 2] / 420, 0.2, 1)
    for x in (-105, 105):
        lost = broken and x > 0
        yard.beam((x, -430, 22), (x, 330, 22), 30, 34)
        for y in (-250, 170):
            if lost:
                yard.beam((x, y, 36), (x * 0.93, y + (-40 - y) * (0.52 if y < 0 else 0.30), 36 + 604 * (0.52 if y < 0 else 0.30)), 25, 27, (False, True))
                continue
            yard.beam((x, y, 36), (x * 0.86, -40, 640), 25, 27)
        if not lost:
            yard.beam((x, -160, 230), (x, 90, 230), 17, 19)
            yard.beam((x * 0.94, -100, 430), (x * 0.94, 24, 430), 15, 17)
            yard.beam((x * 2.1, -40, 24), (x * 0.92, -40, 560), 18, 20)
        yard.bands((x, -430, 22), (x, 330, 22), 17.5, 6, wide=4)
    for y in (-420, -250, -40, 170, 320):
        yard.beam((-230 if y == -40 else -122, y, 22), (230 if y == -40 else 122, y, 22), 26, 26)
    low, middle = np.array((0, -596, 96.0)), np.array((0, -40, 646.0))
    way = (low - middle) / np.linalg.norm(low - middle)
    box = lambda c, spin=None, tone=None: [yard.block("weight", c, (74, 66, 62), spin, "boards", tone)] + [  # noqa: E731
        yard.block("weight band", np.asarray(c) + (np.eye(3) if spin is None else spin) @ np.array((0, 0, z)), (76, 68, 4.5), spin) for z in (-42, 2, 44)]
    if not broken:
        with yard.part("arm"):
            yard.lathe("axle", [(0.5, -120), (10, -120), (10, 120), (0.5, 120)], middle + (0, 0, 0), LIE_X, 10, "gun", 0.6)
            yard.beam(tuple(middle - way * 175), tuple(low), 27, 31)
            yard.beam(tuple(middle - way * 190), tuple(middle + way * 260), 38, 42)
            yard.bands(tuple(middle - way * 170), tuple(low), 17, 12, True, 6, 2)
        high = middle - way * 176
        with yard.part("weight"):
            box(high - (0, 0, 118))
            for x, y in rng.uniform(-52, 52, (11, 2)):
                clod(body, "weight stone", yard.p(*(high + (x, y, -55))), rng.uniform(13, 22), 0.05, panel="ball")
            for x in (-60, 60):
                yard.beam((x, high[1], high[2] - 60), (x * 0.35, high[1], high[2] + 6), 11, 11)
        with yard.part("sling"):
            yard.rope([tuple(low), (0, -560, 60), (0, -480, 42), (0, -260, 34)], 2.6)
            yard.shot((0, -236, 66), 32.0)
    else:
        # THE ARM has broken at its axle: the long half leans from the frame that stands down to the ground, the box has burst beside it.
        yard.lathe("axle", [(0.5, -90), (10, -90), (10, 90), (0.5, 90)], (-20, -40, 560), turn(0, np.pi / 2 + 0.62), 10, "gun", 0.6)
        yard.beam((-70, -70, 486), (74, -566, 20), 27, 31, (True, False))
        yard.bands((-70, -70, 486), (74, -566, 20), 17, 8, True, 6, 2)
        yard.beam((28, 34, 92), (190, 262, 30), 38, 42, (True, False))
        tip = turn(0.5, 0.25, 0.5)
        box((176, 236, 52), tip)
        for _ in range(15):
            x, y = rng.normal(0, 62, 2)
            s = rng.uniform(13, 23)
            clod(body, "weight stone", (232 + x, 306 + y * 0.7, s * 0.25), s, 0.35, panel="ball")
        yard.beam((106, -150, 14), (182, -430, 16), 25, 27, (True, False))
        yard.shot((-60, -330, 25), 32.0)
    for k in range(4):
        yard.plank((-34.5 + 23 * k, -210, 38), (196, 11.2, 3), turn(0, 0, np.pi / 2), name="trough", segs=2, strips=2)
    return body


def _gable(yard, ends, half, eaves, ridge, holes=(), sag=5.0):
    """A roof of hides on two sides of a ridge: folds hang between its rafters, its hem is torn."""
    rng, rows, n = yard.rng, 7, 15
    y = np.linspace(*ends, n)
    for s in (-1, 1):
        t = np.linspace(0, 1, rows)
        x, z = s * half * t, ridge + (eaves - ridge) * t
        normal = np.array((s * (ridge - eaves), 0, half)) / np.hypot(ridge - eaves, half)
        p = np.stack(np.broadcast_arrays(x[None], y[:, None], z[None]), -1).copy()
        p += (sag * (np.cos(y / 27.0)[:, None] - 0.6) * np.sin(np.pi * np.clip(t, 0.05, 1))[None] + 1.9 * rng.normal(0, 1, (n, rows)) * (t > 0))[..., None] * normal
        p[:, -1, 2] -= rng.uniform(-5, 17, n)
        p[:, 0] = np.c_[0 * y, y, np.full(n, ridge + 2.0)]
        hide = PANELS["hide"]
        start = rng.uniform(0, max(WIDE - (ends[1] - ends[0]) - 1, 0.1))
        place = np.stack(np.broadcast_arrays(hide.left + start + (y - y[0])[:, None] * min(1, (WIDE - 1) / (ends[1] - ends[0])), hide.low + 1 + 148 * (t if s > 0 else 1 - t)[None]), -1)
        faces = wood_set.faces_of(n, rows)
        middle = p.reshape(-1, 3)[faces].mean(1)
        keep = np.ones(len(faces), bool)
        for side, at, high, r in holes:
            if side == s:
                keep &= np.hypot(middle[:, 1] - at, (middle[:, 2] - high) * 1.2) > r * (1 + 0.3 * np.sin(5 * np.arctan2(middle[:, 2] - high, middle[:, 1] - at)))
        faces, laid = faces[keep], place.reshape(-1, 2)[faces[keep]]
        if s > 0:
            faces, laid = faces[:, ::-1], laid[:, ::-1]
        q = yard.many(p.reshape(-1, 3))
        yard.body.add("hides", q, faces, laid, rng.uniform(0.70, 0.80), yard.soil)
        # What one sees through a hole is the other side's underside: dark. Its faces are cut along the SAME diagonal, or it comes through the folds.
        back = [0, 3, 2, 1]
        yard.body.add("hides", q - yard.turn @ normal * 2.5, faces[:, back], laid[:, back], 0.14, yard.soil)


def ram(broken=False):
    """A trunk with an iron head, hung in ropes below a steep roof of hides on four wheels. The roof keeps those who swing it from arrows and fire."""
    yard = Yard(241 + broken, low_mud(28))
    body = yard.body
    if broken:
        yard.turn, yard.at = turn(0.055, -0.13, -0.06), np.array((0, 0, -14.0))
        body.fire = lambda p: np.clip(1.3 - np.hypot(p[:, 0] - 20, p[:, 1] - 20) / 190, 0, 1) * np.clip(0.35 + p[:, 2] / 160, 0.3, 1)
    half, eaves, ridge = 122.0, 148.0, 286.0
    posts = (-190, -20, 150)
    for s in (-1, 1):
        yard.beam((s * 92, -225, 56), (s * 92, 195, 56), 25, 30)
        yard.bands((s * 92, -225, 56), (s * 92, 195, 56), 15.5, 4, wide=4)
        for y in posts:
            lost = broken and s > 0 and y == 150
            yard.beam((s * 92, y, 66), (s * 84, y, 166 if not lost else 120), 17, 17, (False, lost))
        yard.beam((s * 84, -212, 168), (s * 84, 184 if not (broken and s > 0) else 30, 168), 15, 16, (False, broken and s > 0))
        for y in (-150, 128):
            if broken and s < 0 and y > 0:
                continue
            yard.wheel((s * 130, y, 48), 47, 11)
    for y in (-214, 184):
        yard.beam((-106, y, 56), (106, y, 56), 21, 24)
    for y in (-150, 128):
        yard.beam((-122 if not broken or y < 0 else -106, y, 46), (122, y, 46), 13, 13)
    # RAFTERS: they stand over the hides at the ridge and end below the hem.
    for y in np.linspace(-206, 178, 7):
        for s in (-1, 1):
            if broken and s > 0 and 60 < y < 130:
                yard.beam((s * 2, y, ridge - 8), (s * half * 0.42, y + 5, ridge - (ridge - eaves) * 0.42 - 8), 8, 10, (False, True))
                continue
            yard.beam((s * -7, y, ridge + 4), (s * (half + 5), y, eaves - 10), 8, 10)
    yard.beam((0, -232, ridge - 14), (0, 204, ridge - 14), 15, 17)
    holes = ((1, 84, 226, 78), (1, -70, 190, 34), (-1, 120, 236, 46)) if broken else ()
    _gable(yard, (-214, 186), half, eaves, ridge, holes)
    # BATTENS hold the hides down against the wind.
    for s in (-1, 1):
        for t in (0.40, 0.84):
            x, z = s * half * t, ridge + (eaves - ridge) * t
            torn = broken and s > 0
            yard.round_wood((x + s * 7, -220, z + 8), (x + s * 7, 192 if not torn else 8, z + 8), 4.2, 6, ends=(True, True), name="batten")
    # THE TRUNK: twice as long as the roof is wide, its head a cone of iron with bands behind it.
    a, b = ((0, -292, 118), (0, 318, 124)) if not broken else ((14, -272, 112), (52, 306, 22))
    a, b = np.array(a, float), np.array(b, float)
    if broken:
        lean, at = yard.turn, yard.at
    way = (b - a) / np.linalg.norm(b - a)
    for c, d in ((a, (a + b) / 2), ((a + b) / 2, b)):
        yard.round_wood(c, d, 24, 12, segs=2, ends=(c is a, False), bark=3, thinner=0.04, name="trunk")
    spin = turn(0, 0, np.arctan2(-way[0], way[1])) @ turn(-np.pi / 2 + np.arcsin(way[2]))
    head = [(25, -62), (28.5, -61), (28.5, -50), (25.5, -49), (25.5, -24), (29.5, -23), (29.5, -8), (27, -6), (31, 8), (33, 24), (30, 40), (21, 52), (9, 58), (0.5, 59)]
    yard.lathe("head", head, b, spin, 16, "gun", (0.5, 0.62, 0.62, 0.46, 0.46, 0.64, 0.64, 0.48, 0.52, 0.58, 0.64, 0.70, 0.74, 0.74))
    for y in (-190, -20, 150):
        t = (y - a[1]) / (b - a)[1]
        c = a + t * (b - a)
        yard.lathe("rope", [(23.5, -7), (26.5, -5.5), (26.5, 5.5), (23.5, 7)], c, spin, 12, "rope")
        if broken and y == 150:
            yard.rope([(30, y, 162), (34, y + 4, 132), (27, y - 3, 96)], 2.6)
            continue
        for s in (-1, 1):
            yard.rope([(s * 72, y, 166), (s * 46, y, c[2] + 34), tuple(c + (s * 24, 0, 4))], 2.6)
        yard.beam((-86, y, 167), (86, y, 167), 14, 15)
    if broken:
        yard.turn, yard.at = np.eye(3), np.zeros(3)
        yard.wheel((-196, 214, 6.5), 47, 11, spin=turn(-0.06, 0.07))
        for k in range(4):
            yard.beam((120 + 30 * k, 60 + 20 * k, 6), (170 + 14 * k, 150 - 24 * k, 8), 8, 10, (k % 2 == 0, True))
        yard.turn, yard.at = lean, at
    return body


# the palisade -------------------------------------------------------------------------------------------------------------------------


def _trunks(yard, a, b, high, rng, gone=(), lash=True, beams=True):
    """A row of pointed trunks from `a` to `b` on the ground, touching, and on its inner side (left of the way) two long poles tied to them."""
    a, b = np.array((*a, 0.0)), np.array((*b, 0.0))
    long = np.linalg.norm(b - a)
    way = (b - a) / long
    inner = np.array((way[1], -way[0], 0))
    sizes = []
    while sum(sizes) * 1.9 < long:
        sizes.append(rng.uniform(10.5, 14.5))
    sizes = np.array(sizes) * long / (sum(sizes) * 1.9)
    at = np.cumsum(sizes * 1.9) - sizes * 0.95
    for k, (x, w) in enumerate(zip(at, sizes, strict=True)):
        foot = a + x * way + rng.normal(0, 2.5) * inner
        if k in gone:
            yard.round_wood(foot + (0, 0, -20), foot + (rng.normal(0, 4), rng.normal(0, 4), high * rng.uniform(0.2, 0.45)), w, 8, ends=(False, True), name="stump")
            continue
        yard.round_wood(foot + (0, 0, -25), foot + np.r_[rng.normal(0, 5, 2), high + rng.normal(0, 13)], w, 8, 2, pointed=min(42, high * 0.35), ends=(False, False), name="trunk", tone=rng.uniform(0.36, 0.64))
    for z in (0.50, 0.90) if beams else ():
        p, q = a + inner * 17 - way * 4, b + inner * 17 + way * 4
        yard.round_wood(p + (0, 0, high * z * 0.9), q + (0, 0, high * z * 0.9 + rng.normal(0, 5)), 7.5, 8, 2, name="pole", thinner=0.08)
        if lash:
            for t in (0.18, 0.5, 0.82):
                c = p + t * (q - p) + (0, 0, high * z * 0.9)
                yard.block("lash", c - inner * 3, (4.5, 13, 9.5), np.stack((way, -inner, (0, 0, 1.0)), 1), "rope", 0.5)


def _clods_at(yard, a, b, many):
    for t in yard.rng.random(many):
        q = np.array(a) + t * (np.array(b) - np.array(a))
        s = yard.rng.uniform(7, 16)
        clod(yard.body, "clod", (*(q + yard.rng.normal(0, 7, 2) + (0, -14)), s * 0.2), s, 0.35)


def palisade(seed, high, gone=()):
    """4 m along x, its inner side to -y. Origin on the ground in the middle of its line: the floor sets that line near the cell's inner edge."""
    yard = Yard(seed, low_mud(34, 0.9, 0.04))
    _trunks(yard, (-200, 0), (200, 0), high, yard.rng, gone)
    _clods_at(yard, (-190, 0), (190, 0), 6)
    return yard.body


def corner(seed, high):
    """Two lengths of 2 m that meet at a thicker trunk at the origin: one comes from -x, one goes towards -y. Inner side between them."""
    yard = Yard(seed, low_mud(34, 0.9, 0.04))
    _trunks(yard, (-200, 0), (-14, 0), high, yard.rng)
    _trunks(yard, (0, -14), (0, -200), high, yard.rng)
    yard.round_wood((0, 0, -25), (2, -2, high * 1.16), 19, 10, 2, pointed=46, ends=(False, False), name="trunk")
    _clods_at(yard, (-190, 0), (-20, 0), 4)
    return yard.body


def gate():
    """The way to the next stretch, 8 m wide, its opening 4 m: two thick trunks with a beam over them, two wings of boards that stand open away from the camera."""
    yard = Yard(271, low_mud(34, 0.9, 0.04))
    rng = yard.rng
    _trunks(yard, (-400, 0), (-232, 0), 262, rng)
    _trunks(yard, (232, 0), (400, 0), 262, rng)
    for s in (-1, 1):
        for y, r, high in ((0, 23, 430), (52, 19, 398)):
            yard.round_wood((s * 214, y, -30), (s * 212, y, high), r, 12, 3, name="gate post", tone=0.5, ends=(False, True))
        for z in (120, 300):
            yard.lathe("gate band", [(23, -5), (25.5, -4.5), (25.5, 4.5), (23, 5)], (s * 213.5, 0, z), np.eye(3), 12)
        yard.beam((s * 214, 26, 372), (s * 214, 62, 372), 16, 18)
        # A WING: seven boards, two cross beams, three iron bands on its inner side.
        swing = turn(0, 0, -s * (np.pi / 2 - 0.34 - 0.10 * s))
        lean, at = yard.turn, yard.at
        yard.turn, yard.at = swing, np.array((s * 192, 24, 0.0))
        for k in range(8):
            x = -s * (13 + 24.2 * k)
            yard.plank((x, 0, 130 + rng.normal(0, 3)), (121 + rng.uniform(-7, 7), 11.6, 4), turn(np.pi / 2) @ turn(0, 0, np.pi / 2 + rng.normal(0, 0.008)), name="wing", segs=2, strips=2)
            yard.plank((x, 1, 130 + rng.normal(0, 3)), (121 + rng.uniform(-7, 7), 11.6, 4), turn(-np.pi / 2) @ turn(0, 0, np.pi / 2), name="wing", segs=1, strips=1)
        for z in (44, 130, 216):
            yard.beam((-s * 4, -9, z), (-s * 192, -9, z), 9, 15)
            yard.block("wing band", (-s * 98, -14.4, z), (94, 1.0, 3.6))
        yard.turn, yard.at = lean, at
    yard.round_wood((-262, 4, 404), (262, 4, 410), 17, 12, 3, name="lintel", ends=(True, True))
    yard.round_wood((-240, 46, 376), (240, 46, 380), 13, 8, 2, name="lintel", ends=(True, True))
    for s in (-1, 1):
        yard.lathe("rope", [(25, -14), (31, -11), (31, 11), (25, 14)], (s * 213, 3, 398), turn(0.3, np.pi / 2 + 0.5 * s), 12, "rope")
        # Boards nailed over it, sharpened stakes that lean out.
        yard.round_wood((s * 268, -20, -10), (s * 236, 2, 190), 10, 8, 2, name="prop", ends=(False, True))
    for k in range(4):
        x = -135 + 90 * k + rng.normal(0, 6)
        yard.round_wood((x, 20, 398), (x + rng.normal(0, 6), -6, 474 + rng.normal(0, 9)), 6.5, 8, 1, pointed=28, ends=(True, False), name="lintel stake")
    _clods_at(yard, (-390, 0), (-210, 0), 4)
    _clods_at(yard, (210, 0), (390, 0), 4)
    return yard.body


CATALOGUE = {
    "great_sword": sword,
    "bombard": bombard, "bombard_broken": lambda: bombard(True), "trebuchet": trebuchet, "trebuchet_broken": lambda: trebuchet(True),
    "catapult": catapult, "catapult_broken": lambda: catapult(True), "ram": ram, "ram_broken": lambda: ram(True),
    "palisade_1": lambda: palisade(251, 262), "palisade_2": lambda: palisade(252, 262, (6,)), "palisade_3": lambda: palisade(253, 262, (11, 12)),
    "palisade_low_1": lambda: palisade(254, 96), "palisade_low_2": lambda: palisade(255, 96, (4,)),
    "corner_1": lambda: corner(261, 262), "corner_2": lambda: corner(262, 96), "gate": gate,
}


def piece(name) -> Body:
    return CATALOGUE[name]()


if __name__ == "__main__":
    whole = 0
    for name in CATALOGUE:
        body = piece(name)
        corners, _, _, _, laid = body.all()
        whole += body.triangles()
        outside = int(((laid < 0) | (laid > 819.2)).any(-1).sum())
        size = "  ".join(f"{a} {corners[:, k].min():5.0f} {corners[:, k].max():5.0f}" for k, a in enumerate("xyz"))
        print(f"{name:18s} {body.triangles():6,}  {size}  off {outside}  {dict(body.count.most_common(7))}")
    corners = np.vstack([c for c, n in zip(piece("great_sword").corners, range(6), strict=False)])
    print("the blade's highest place on its walked strip:", round(float(corners[:, 2].max()), 1))
    print(f"{len(CATALOGUE)} pieces, {whole:,} triangles")
