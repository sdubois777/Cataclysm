"""The camp of War's battlefield: what an army has beside its engines, each thing by itself and in ready groups that fill the ground between the great pieces.

Barrels, crates, fire basket, standard, shields, helmets, spears and the command table are the approved pictures' own (`war_field.py` of the pictures' scripts:
`stores`, `fire_basket`, `standard`, `left_behind`, `command`), the cart and the sacks are measured after the supply wagon (`wagon_shapes.py`, `wagon_cloth.py`), and every
cloth was let fall by the same simulation. Centimetres; the origin is the middle of a thing's place on the ground, the camera stands on its -y side.

    python war_piece_camp.py                 counts triangles and says how large each piece is
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import placed_parts as placed  # noqa: E402
import wagon_cloth as wagon  # noqa: E402
import war_piece_camp_set as camp_set  # noqa: E402
import war_piece_set as wood_set  # noqa: E402
from cloth import Box, Cloth, Floor, woven  # noqa: E402
from field import noise  # noqa: E402
from war_piece_body import Body, clod, turn  # noqa: E402
from war_piece_large import LIE_X, Yard, low_mud, sheet_of  # noqa: E402

LEVEL = np.eye(3)
DRY = 0.04


def yaw(a):
    return turn(0, 0, a)


#: Where the game's own flames and smoke belong: piece -> places (x, y, z) and how wide the fire is. Filled while a piece is built.
FIRES: dict = {}


@functools.cache
def filled_sack(k):
    """A full sack that lies: wide and flat where it rests, pinched where it is tied, a tuft beyond; its lowest place at 0. Ten corners round, nine rings. After the wagon's (`wagon_cloth.sack`)."""
    t = np.array((0.02, 0.10, 0.28, 0.50, 0.70, 0.84, 0.92, 0.955, 1.0))
    fat = np.array((0.10, 0.62, 0.95, 1.0, 0.92, 0.66, 0.30, 0.17, 0.26))
    a = 2 * np.pi * np.arange(11) / 10
    c, s = np.cos(a), np.sin(a)
    y = np.sign(c) * np.abs(c) ** 0.8 * 20
    z = np.where(s > 0, 13.5, 9.5) * np.sign(s) * np.abs(s) ** 0.75
    p = np.stack(np.broadcast_arrays((t[:, None] - 0.5) * 74, fat[:, None] * y[None], fat[:, None] ** 0.8 * z[None]), -1).copy()
    # IT HAS SETTLED: dents, and its tied end hangs.
    p[:, :-1] += 2.6 * np.stack([noise(p[:, :-1], 17, 60 + 7 * k + n) for n in range(3)], -1) * np.minimum(1, 2 * fat)[:, None, None]
    p[..., 2] -= 7 * np.clip(t - 0.72, 0, 1)[:, None] / 0.28
    p[:, -1] = p[:, 0]
    p[..., 2] = np.maximum(p[..., 2] - p[..., 2].min() - 2.5, 0)
    lies = np.stack(np.broadcast_arrays(t[:, None] * 74, (a / (2 * np.pi) * 84)[None]), -1)
    return p, lies


@functools.cache
def hanging(seed, wide, long, push, rags):
    """A cloth that hangs from a bar along x, the wind behind it (towards -y): places and where each lay when it was flat."""
    columns = 46
    x = np.linspace(-wide / 2, wide / 2, columns)
    deep = long * placed.ragged(columns, seed, 0.12, rags) if rags else np.full(columns, long)
    held = np.linspace(0, columns - 1, 5).astype(int).tolist()
    return placed.hung(np.c_[x, 0 * x, 0 * x], deep, 1.12, 60, held=held, out=(0, -1, 0), tears=((11, 0.62), (29, 0.44)), push=push, waves=6, seed=seed, seconds=2.2)


@functools.cache
def fallen(size, seed, over, cell=9.0):
    """A sailcloth thrown over boxes (middle and size), as long along x and y as `size` says; gathered a little, so that it lies in folds."""
    n, m = (round(k / cell) + 1 for k in size)
    x, y = np.meshgrid(np.arange(n) * cell, np.arange(m) * cell, indexing="ij")
    flat = np.stack((x - size[0] / 2, y - size[1] / 2, 0 * x), -1)
    top = max(at[2] + half[2] / 2 for at, half in over)
    q = flat * (0.90, 0.90, 1) + np.stack((4 * noise(flat, 30, seed), 4 * noise(flat, 30, seed + 1), top + 12 + 9 * noise(flat, 26, seed + 2) + 4 * noise(flat, 12, seed + 3)), -1)
    cloth = Cloth(q.reshape(-1, 3), woven(n, m, lies=np.stack((x, y), -1), stiff=0.10))
    cloth.fall(1.6, [Floor(0.5), *(Box(*box, 1.6) for box in over)], calm=0.94, grip=0.8)
    return cloth.p.reshape(n, m, 3), np.stack((x, y), -1)


class Camp(Yard):
    def __init__(self, seed, soil=None):
        super().__init__(seed, soil or low_mud(12.0, 0.80, DRY))
        self.fires = []

    def placed(self, at, spin=LEVEL):
        """A thing of its own frame inside this one: `with yard.placed(at, spin):`"""
        yard = self

        class Frame:
            def __enter__(self):
                self.old = yard.at, yard.turn
                yard.at, yard.turn = yard.p(*at), yard.turn @ spin

            def __exit__(self, *_):
                yard.at, yard.turn = self.old

        return Frame()

    # cloth --------------------------------------------------------------------------------------------------------------------------

    def skin(self, name, p, place, panel, tone=0.5, both=True, gone=None, inner=0.30, out=None, soil=None):
        """A thin cloth: rows of corners and their places on the panel. Both its sides are there, for the engine draws no back. `out`: a point its front looks away from."""
        where, slot = sheet_of(panel)
        n, m = p.shape[:2]
        faces = wood_set.faces_of(n, m)
        q = self.many(p.reshape(-1, 3))
        a, b = q[faces[:, 2]] - q[faces[:, 0]], q[faces[:, 3]] - q[faces[:, 1]]
        normal = np.cross(a, b)
        if out is not None and (normal * (q[faces].mean(1) - self.p(*out))).sum() < 0:
            faces, normal = faces[:, [0, 3, 2, 1]], -normal
        uv = (np.clip(place, (0.8, 0.8), (where.wide - 0.8, where.high - 0.8)) + (where.left, where.low)).reshape(-1, 2)
        if gone is not None:
            faces, normal = faces[~gone.ravel()], normal[~gone.ravel()]
        soil = self.soil if soil is None else soil
        self.body.add(name, q, faces, uv[faces], tone, soil, slot)
        if both:
            each = np.zeros_like(q)
            for k in range(4):
                np.add.at(each, faces[:, k], normal)
            each /= np.maximum(np.linalg.norm(each, axis=1, keepdims=True), 1e-9)
            back = faces[:, [0, 3, 2, 1]]
            self.body.add(name, q - each * 0.9, back, uv[back], np.asarray(tone) * inner / 0.5 if np.isscalar(tone) else inner, soil, slot)

    def sack(self, at, angle, k=None, tone=None, lean=(0.0, 0.0)):
        rng = self.rng
        k = int(rng.integers(3)) if k is None else k
        q, uv = filled_sack(k)
        place = uv + (rng.uniform(0, 322), rng.uniform(1, 6))
        with self.placed(at, turn(*lean, angle)):
            self.skin("sack", q, place, "sacking", rng.uniform(0.34, 0.47) if tone is None else tone, False, out=(0, 0, q[..., 2].max() * 0.45))

    # wood ---------------------------------------------------------------------------------------------------------------------------

    def face(self, name, r, z, spin_about=LEVEL, at=(0, 0, 0), around=12, tone=0.5, panel="boards", up=True, shift=None):
        """A round face: one piece of boards, its rim a ring of corners."""
        where, slot = sheet_of(panel)
        a = 2 * np.pi * np.arange(around) / around
        ring = np.stack((np.cos(a), np.sin(a)), 1) * r
        p = self.many(np.c_[ring, np.full(around, z)] @ spin_about.T + np.asarray(at, float))
        faces = np.array([(i, i + 1, around - 2 - i, around - 1 - i) for i in range(around // 2 - 1)])
        faces = faces if up else faces[:, ::-1]
        rng = self.rng
        middle = np.array((rng.uniform(r + 1, where.wide - r - 1), rng.uniform(r + 1, max(where.high - r - 1, r + 1.1)) if shift is None else shift)) + (where.left, where.low)
        self.body.add(name, p, faces, (ring * 0.985 + middle)[faces], tone, self.soil, slot)

    def barrel(self, at, spin=LEVEL, size=1.0, tone=None, open_=False, around=14):
        """`spin` turns it about its middle, which is at `at`; it is 88 cm high."""
        rng = self.rng
        tone = rng.uniform(0.42, 0.62) if tone is None else tone
        high = 44.0 * size
        wide = lambda z: (25 + 6.5 * (1 - (z / high) ** 2)) * size  # noqa: E731
        rings = np.array((-1, -0.5, 0, 0.5, 1)) * high
        where, slot = sheet_of("staves")
        start = rng.uniform(0, where.wide - 2 * high - 1)
        with self.placed(at, spin):
            for k in range(around):
                # EACH STAVE wears one board of the picture, so that its seams are the barrel's.
                a = 2 * np.pi * (k + np.array((0.0, 1.0))) / around
                p = np.stack((wide(rings) * np.cos(a)[:, None], wide(rings) * np.sin(a)[:, None], np.broadcast_to(rings, (2, 5))), -1)
                low = where.low + (k * 5 % camp_set.STAVES) * camp_set.STAVE
                place = np.stack(np.broadcast_arrays(where.left + start + (rings + high)[None], low + np.array((13.6, 0.4))[:, None]), -1)
                self.body.grid("stave", self.many(p.reshape(-1, 3)).reshape(p.shape), place, tone * rng.uniform(0.90, 1.10), self.soil, slot)
            for z in (-0.86, -0.42, 0.42, 0.86):
                z *= high
                self.lathe("hoop", [(wide(z - 3) + 0.1, z - 2.6), (wide(z - 3) + 1.1, z - 2.4), (wide(z + 3) + 1.1, z + 2.4), (wide(z + 3) + 0.1, z + 2.6)], (0, 0, 0), LEVEL, around, "strap", 0.5)
            r, deep = wide(high), (4.0 if not open_ else 30.0) * size
            for s in (1, -1) if not open_ else (1,):
                lip = [(r, high), (r * 0.90, high), (r * 0.88, high - deep)]
                self.lathe("rim", lip if s > 0 else [(a, -z) for a, z in lip[::-1]], (0, 0, 0), LEVEL, around, "staves", tone * 0.95 if not open_ else (tone, tone * 0.9, 0.12))
                self.face("lid", r * 0.885, s * (high - deep), around=around, tone=tone * 0.74 if not open_ else 0.12, up=s > 0)

    def crate(self, at, spin=LEVEL, s=30.0, open_=False, tone=None, lid=True):
        """Slats on four posts; its middle at `at`, 2 s wide and 1.64 s high. Between the slats it is dark."""
        rng = self.rng
        tone = rng.uniform(0.44, 0.60) if tone is None else tone
        more = lambda: tone * rng.uniform(0.86, 1.14)  # noqa: E731
        high = 0.82 * s
        with self.placed(at, spin):
            if lid:
                self.block("dark", (0, 0, -1), (s - 2.5, s - 2.5, high - 2), None, "beams", 0.07, True)
            for axis in (0, 1):
                for side in (-1, 1):
                    for k in range(3):
                        half, p = np.array((s, s, high / 3 - 0.7)), np.zeros(3)
                        half[axis], p[axis], p[2] = 1.3, side * s, (k - 1) * high * 2 / 3
                        self.block("slat", p, half, turn(0, 0, rng.normal(0, 0.006)), "boards", more())
            for x in (-1, 1):
                for y in (-1, 1):
                    self.block("post", (x * (s + 1.2), y * (s + 1.2), 0), (3.0, 3.0, high + 0.6), None, "beams", more())
            if lid:
                for k in range(5):
                    self.block("slat", ((k - 2) * s * 0.4, 0, high + 1.2), (s * 0.2 - 0.6, s + 0.5, 1.2), turn(0, 0, rng.normal(0, 0.012)), "boards", more())
                for y in (-1, 1):
                    self.block("batten", (0, y * (s - 5), high + 3.4), (s + 1, 3.2, 1.1), None, "boards", more())
            elif open_:
                self.block("floor", (0, 0, -high + 2), (s - 2, s - 2, 1), None, "boards", 0.2)

    def spoked(self, at, spin=LEVEL, r=48.0, lost=(), rim=(0.0, 1.0)):
        """The wagon's wheel: ten spokes, a rim of bent blocks, a tyre. It turns about its own z. `rim`: how much of its round is left."""
        rng = self.rng
        tone = rng.uniform(0.42, 0.58)
        around = max(4, round(20 * (rim[1] - rim[0])))
        with self.placed(at, spin):
            self.lathe("rim", [(r - 7, 3.2), (r - 7, -3.2), (r - 0.4, -3.4), (r - 0.4, 3.4), (r - 7, 3.2)], (0, 0, 0), LEVEL, around, "staves", tone, arc=rim)
            self.lathe("tyre", [(r - 0.6, -3.6), (r + 1.0, -3.4), (r + 1.0, 3.4), (r - 0.6, 3.6)], (0, 0, 0), LEVEL, around, "strap", 0.5, arc=rim)
            self.lathe("hub", [(0.5, -11), (6.0, -11), (8.5, -5), (8.5, 5), (6.0, 11), (0.5, 11)], (0, 0, 0), LEVEL, 8, "staves", tone * 0.9)
            self.lathe("hub", [(6.4, 7), (7.3, 7.4), (7.3, 10), (6.2, 10.4)], (0, 0, 0), LEVEL, 8, "strap", 0.5)
            for k in range(10):
                a = 2 * np.pi * (k + 0.3) / 10
                far = r - 6 if k not in lost else r * rng.uniform(0.35, 0.6)
                self.block("spoke", ((7 + far) / 2 * np.cos(a), (7 + far) / 2 * np.sin(a), rng.normal(0, 0.3)), ((far - 7) / 2, 2.0, 1.7), yaw(a), "staves", tone * rng.uniform(0.9, 1.1))

    # arms ---------------------------------------------------------------------------------------------------------------------------

    def rod(self, points, r, panel="strap", tone=0.5, around=5):
        self.rope(points, r, tone, panel, around)

    def round_shield(self, at, spin=LEVEL, r=37.0, panel="boards", back=False, tone=None):
        """Boards, a rim of iron, a boss. `back`: it lies face down and one sees the grip."""
        tone = self.rng.uniform(0.40, 0.56) if tone is None else tone
        with self.placed(at, spin):
            around = 16
            self.face("shield", r, 1.0, around=around, tone=tone, panel=panel, shift=63.0 if panel == "paint" else None)
            self.face("shield", r, -1.0, around=around, tone=tone * 0.7, up=False)
            self.lathe("shield rim", [(r - 2.6, -1.4), (r + 0.9, -1.4), (r + 0.9, 1.6), (r - 2.6, 1.6)], (0, 0, 0), LEVEL, around, "strap", 0.46)
            if back:
                self.block("grip", (0, 0, -2.6), (r * 0.62, 2.2, 1.4), None, "boards", tone)
            self.lathe("boss", [(11.5, 1.1), (11, 2.2), (7.6, 3.4), (5.8, 7.4), (2.6, 9.6), (0.3, 10)], (0, 0, 0), LEVEL, 10, "great", (0.5, 0.56, 0.5, 0.56, 0.66, 0.66))

    def long_shield(self, at, spin=LEVEL, tone=None, torn=0.0):
        """The tall bent shield of War's line: 62 wide, 112 high, two pale bars, a boss. It stands along its own y and bulges along z."""
        rng = self.rng
        tone = rng.uniform(0.46, 0.58) if tone is None else tone
        a = np.linspace(-0.62, 0.62, 7)
        y = np.array((-56.0, -20, 20, 56))
        x, z = 53 * np.sin(a), 53 * (np.cos(a) - 1) + 9
        p = np.stack(np.broadcast_arrays(x[:, None], y[None], z[:, None]), -1).copy()
        if torn:
            p[:, -1, 1] -= rng.uniform(0, 1, 7) ** 2 * 60 * torn
        start = rng.uniform(0, 280)
        place = np.stack(np.broadcast_arrays(start + (y + 56)[None], 32 + (53 * (a + 0.62))[:, None]), -1)
        with self.placed(at, spin):
            self.skin("long shield", p, place, "paint", tone, True, inner=0.34, out=(0, 0, -60))
            for k in (0, -1):
                edge = p[k] + (0, 0, 0.4)
                self.rod(edge, 1.7, around=4)
            for k in (0,) if torn else (0, -1):
                self.rod(p[:, k] + (0, 0, 0.4), 1.7, around=4)
            self.lathe("boss", [(10, 8.2), (9.4, 10), (6.4, 12.6), (2.6, 14.4), (0.3, 14.8)], (0, 2, 0), LEVEL, 10, "great", (0.5, 0.56, 0.6, 0.66, 0.66))

    def helmet(self, at, spin=LEVEL, tone=0.56):
        """A kettle hat, 26 high; it stands on its rim."""
        with self.placed(at, spin):
            self.lathe("helmet", [(9.4, -1.4), (15.5, -0.6), (15.9, 0.4), (11.4, 3.2), (11.6, 8), (10.4, 14), (7.2, 18.6), (3.0, 20.6), (0.3, 21)], (0, 0, 0), LEVEL, 12, "great", tone * np.array((0.5, 0.9, 1.1, 0.9, 0.9, 1.0, 1.1, 1.2, 1.2)))
            self.lathe("helmet", [(0.5, 1.2), (11.0, 1.4)], (0, 0, 0), turn(np.pi), 12, "great", 0.05)

    def spear(self, a, b, head=True, snapped=False, tone=None):
        """A shaft from `a` to `b` and its leaf of steel beyond `b`."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        self.round_wood(a, b, 1.9, 5, 1, thinner=0.1, ends=(False, snapped), name="shaft", bark=0, tone=self.rng.uniform(0.40, 0.60) if tone is None else tone)
        if head:
            way = (b - a) / np.linalg.norm(b - a)
            spin = yaw(np.arctan2(way[1], way[0])) @ turn(0, np.arccos(np.clip(way[2], -1, 1)))
            self.lathe("spear head", [(2.6, -9), (2.7, 0), (1.9, 4), (4.9, 12), (3.4, 21), (0.2, 36)], b, spin, 6, "great", (0.5, 0.5, 0.5, 0.64, 0.66, 0.7), squash=0.38)

    # fire ---------------------------------------------------------------------------------------------------------------------------

    def coals(self, at, r, high, lumps=9):
        """A heap of embers: a low dome and lumps on it. They shine by the corner value `glow`; the flames are the game's own."""
        rng = self.rng
        where, slot = sheet_of("ember")
        t = np.array((1.0, 0.8, 0.5, 0.05))
        a = 2 * np.pi * np.arange(11) / 10
        p = np.stack(np.broadcast_arrays(r * t[None] * np.cos(a)[:, None], r * t[None] * np.sin(a)[:, None], high * (1 - t[None] ** 2)), -1).copy()
        p[:-1, :, 2] += rng.uniform(-0.12, 0.12, (10, 4)) * high
        p[-1] = p[0]
        size = min(r * 2.4, 56)
        place = (p[..., :2] / (2 * r) + 0.5) * (size, size) + (rng.uniform(1, 399 - size), 1)
        with self.placed(at):
            q = self.many(p.reshape(-1, 3)).reshape(p.shape)
            self.body.grid("coals", q, place + (where.left, where.low), 0.5, 0.0, slot, 1.0)
            for _ in range(lumps):
                c, s = rng.uniform(0, 6.28), rng.uniform(0.14, 0.22) * r
                far = r * 0.8 * rng.random() ** 0.5
                self.block("ember", (far * np.cos(c), far * np.sin(c), high * (1 - (far / r) ** 2) + s * 0.3), (s * 1.5, s, s * 0.8), turn(*rng.uniform(-0.5, 0.5, 2), c), "ember", 0.5, True, 0.0)
                self.body.glow[-1][:] = 0.8
        self.fires.append((*self.p(*at), r))

    def fire_basket(self, at=(0, 0, 0)):
        with self.placed(at, yaw(self.rng.uniform(0, 6))):
            for k in range(3):
                c, s = np.cos(2.1 * k + 0.4), np.sin(2.1 * k + 0.4)
                self.rod([(34 * c, 34 * s, -3), (13 * c, 13 * s, 52), (23 * c, 23 * s, 93)], 1.7)
            for r, h in ((14, 54), (18.5, 70), (23, 90)):
                self.lathe("basket hoop", [(r - 0.6, h - 1.9), (r + 1.0, h - 1.9), (r + 1.0, h + 1.9), (r - 0.6, h + 1.9), (r - 0.6, h - 1.9)], (0, 0, 0), LEVEL, 14, "strap", 0.44)
            for a in np.linspace(0, 6.28, 10)[:-1]:
                self.rod([(6 * np.cos(a), 6 * np.sin(a), 52), (15 * np.cos(a), 15 * np.sin(a), 58), (23 * np.cos(a), 23 * np.sin(a), 91)], 1.2, around=4)
            self.face("basket floor", 14, 54, around=10, tone=0.3, panel="strap")
            self.coals((0, 0, 60), 19, 15)
            for k in range(3):
                c, s = np.cos(2.0 * k + 1), np.sin(2.0 * k + 1)
                self.beam((-15 * c, -15 * s, 66 + 2 * k), (19 * c, 19 * s, 78 + 3 * k), 6.5, 6.0, (True, True), 0.10, "burnt log")

    def standard(self, at=(0, 0, 0), high=300.0, wide=92.0, long=190.0, seed=5, lean=(0.04, -0.05), angle=0.0, stays=True, push=52.0):
        """A pole with a crossbar, and War's cloth on it: the approved sword between two bars, a mark of this game and of no army that ever was."""
        made, lies = hanging(seed, wide, long, push, ((0.80, 0.20, 0.16), (0.35, 0.12, 0.10)))
        with self.placed(at, turn(*lean, angle)):
            self.round_wood((0, 0, -20), (0, 0, high + 20), 3.5, 7, 3, name="pole", bark=0, tone=0.44)
            self.round_wood((-wide / 2 - 10, -5, high - 6), (wide / 2 + 10, -5, high - 6), 2.3, 6, 2, name="bar", bark=0, tone=0.48)
            self.lathe("tip", [(3.6, -14), (3.9, 0), (2.4, 4), (7.0, 14), (5.0, 28), (0.2, 50)], (0, 0, high + 20), LEVEL, 8, "great", (0.44, 0.44, 0.5, 0.62, 0.62, 0.7), squash=0.36)
            for k in range(5):
                self.lathe("tie", [(2.3, -1.6), (3.9, -0.8), (3.9, 0.8), (2.3, 1.6)], ((k - 2) * wide * 0.245, -5, high - 6), LIE_X, 6, "rope")
            columns, rows = np.unique(np.r_[0, np.arange(2, 46, 4), 11, 12, 29, 30, 45]), np.r_[0, 4, np.arange(10, 60, 7), 59]
            q, uv = made[np.ix_(rows, columns)] + (0, -5, high - 9), lies[np.ix_(rows, columns)]
            gone = np.zeros((len(rows) - 1, len(columns) - 1), bool)
            for column, share in ((11, 0.62), (29, 0.44)):
                k, first = int(np.searchsorted(columns, column)), int(np.searchsorted(rows, share * 59))
                gone[first:, k] = True
                q[first, k : k + 2] = q[first, k : k + 2].mean(0)
            place = np.stack((uv[..., 0] / uv[..., 0].max() * camp_set.SIGN[0], camp_set.SIGN[1] - uv[..., 1] / long * camp_set.SIGN[1] * 0.97), -1)
            self.skin("standard", q, place, "sign", 0.40, True, gone, inner=0.32, out=(0, 60, high - 90), soil=DRY)
            top = self.p(0, 0, high * 0.7)
        if stays:
            for x, y in ((92, -70), (-92, -60)):
                foot = self.p(at[0] + x, at[1] + y, 0)
                middle = (top + foot) / 2 - (0, 0, 5)
                old = self.at, self.turn
                self.at, self.turn = np.zeros(3), LEVEL
                self.rope([top, middle, foot], 1.1, 0.5, "rope", 4)
                self.round_wood(foot - (0, 0, 12), foot + np.array((np.sign(x) * 3, 0, 12)), 2.2, 5, name="peg")
                self.at, self.turn = old


# single things ------------------------------------------------------------------------------------------------------------------------


def one(seed, build, soil=None):
    def made():
        yard = Camp(seed, soil)
        build(yard)
        return yard

    return made


def heap_of_balls(yard, files, ranks, r, at=(0, 0), loose=3, layers=3):
    """Shot in a square heap, each layer in the hollows of the one below."""
    rng = yard.rng
    for k in range(layers):
        for i in range(files - k):
            for j in range(ranks - k):
                if k == layers - 1 and rng.random() < 0.35:
                    continue
                x, y = (i - (files - k - 1) / 2) * 2 * r, (j - (ranks - k - 1) / 2) * 2 * r
                yard.shot((at[0] + x + rng.normal(0, 1), at[1] + y + rng.normal(0, 1), r * 0.9 + k * 1.41 * r), r * rng.uniform(0.95, 1.02), rng.uniform(0.27, 0.39))
    for k in range(loose):
        a = rng.uniform(-2.6, 0.4) + k * 0.3
        far = (max(files, ranks) + 1.6 + 1.2 * k) * r
        yard.shot((at[0] + far * np.cos(a), at[1] + far * np.sin(a) * 0.9, r * 0.82), r, rng.uniform(0.27, 0.39))


def planks(yard, at=(0, 0), many=5, angle=0.3, long=(50, 105), z=2.5):
    for k in range(many):
        q = yard.rng.normal(0, 16, 2)
        yard.plank((at[0] + q[0], at[1] + q[1], z + 3.6 * (k // 2)), (yard.rng.uniform(*long), yard.rng.uniform(9, 11.4), 1.9), turn(yard.rng.normal(0, 0.03), yard.rng.normal(0, 0.03), angle + yard.rng.normal(0, 0.45)), segs=2, strips=2)


def ridge_tent(yard, at=(0, 0, 0), long=300.0, half=125.0, high=205.0):
    """Two slopes of sailcloth over a ridge; its front, towards the camera, hangs open on one side and is dark within."""
    rng = yard.rng
    with yard.placed(at):
        y = np.linspace(-long / 2, long / 2, 9)
        t = np.linspace(0, 1, 6)
        sag = 9 * np.sin(np.pi * np.linspace(0, 1, 9))
        for s in (-1, 1):
            p = np.stack(np.broadcast_arrays(s * half * t[None], y[:, None], (high - 6) * (1 - t[None])), -1).copy()
            p[..., 2] -= sag[:, None] * (1 - t[None]) + 9 * np.sin(np.pi * t)[None] + 2.5 * rng.normal(0, 1, (9, 6)) * (t[None] > 0)
            p[..., 0] += s * (3 * np.cos(y / 14)[:, None] * t[None])
            p[:, -1, 2] = np.where(np.arange(9) % 2 == 0, 1.0, 9.0)
            place = np.stack(np.broadcast_arrays((y + long / 2)[:, None] + rng.uniform(1, 90), (half**2 + high**2) ** 0.5 * t[None] + rng.uniform(1, 80)), -1)
            yard.skin("tent", p, place, "sail", 0.56, True, inner=0.10, out=(0, 0, 0))
        for end, flap in ((1, ()), (-1, (1,))):
            # THE BACK is closed; of the front one half is drawn aside.
            for s in (-1, 1):
                u = np.linspace(0, 1, 5)
                open_ = s in flap
                p = np.stack(np.broadcast_arrays(s * half * 0.98 * u[None], np.array((0.0, 0.5, 1.0))[:, None], 0 * u[None]), -1).copy()
                top = (high - 10) * (1 - u)
                p[..., 2] = top[None] * np.array((1, 0.5, 0.0))[:, None] + 1
                p[..., 1] = end * (long / 2 - 1 + 5 * np.sin(6 * u)[None] * np.array((0, 0.5, 1))[:, None])
                if open_:
                    p[1:, :, 0] = s * half * (0.62 + 0.36 * u[None]) * np.array((0.86, 1.0))[:, None]
                    p[..., 1] -= 8 * np.array((0, 1, 1.4))[:, None]
                place = np.stack((p[..., 0] + half + 10, p[..., 2] + 20), -1)
                yard.skin("tent", p, place, "sail", 0.52, True, inner=0.12, out=(0, 0, 60))
        yard.round_wood((0, -long / 2 - 16, high - 4), (0, long / 2 + 14, high - 4), 4.0, 6, 2, name="ridge")
        for end in (-1, 1):
            yard.round_wood((0, end * (long / 2 + 2), -15), (0, end * (long / 2 + 3), high + 14), 4.4, 6, 2, name="tent pole")
            yard.rope([(0, end * (long / 2 + 5), high - 2), (0, end * (long / 2 + 46), high * 0.5), (0, end * (long / 2 + 98), 2)], 1.1, 0.5, "rope", 4)
            yard.round_wood((0, end * (long / 2 + 96), -10), (0, end * (long / 2 + 101), 12), 2.2, 5, name="peg")
        for s in (-1, 1):
            for q in (-0.48, 0, 0.48):
                yard.rope([(s * half * 0.62, q * long, high * 0.36), (s * (half + 42), q * long, 3)], 1.0, 0.5, "rope", 4)
                yard.round_wood((s * (half + 40), q * long, -10), (s * (half + 45), q * long, 11), 2.2, 5, name="peg")


def round_tent(yard, r=165.0, high=285.0):
    """A captain's tent: one pole, a wall as high as a man's hip, a roof that hangs in between its ropes, a door held open towards the camera."""
    n = 24
    a = 2 * np.pi * np.arange(n + 1) / n - np.pi / 2
    t = np.array((0.03, 0.25, 0.5, 0.75, 1.0))
    wave = np.cos(a * n / 2)
    far = r * 1.06 * t[None] * (1 - 0.04 * (1 - wave[:, None]) * t[None])
    z = 105 + (high - 105) * (1 - t[None]) ** 1.25 - 6 * (1 - wave[:, None]) * np.sin(np.pi * t)[None]
    p = np.stack((far * np.cos(a)[:, None], far * np.sin(a)[:, None], z), -1)
    place = np.stack((180 + far * np.cos(a)[:, None] * 0.98, 165 + far * np.sin(a)[:, None] * 0.9), -1)
    yard.skin("tent", p, place, "sail", 0.58, False, out=(0, 0, 80))
    # ITS HEM hangs a hand over the wall, in points: the roof's own canvas, turned down at its edge.
    hem = np.stack((p[:, -1], p[:, -1] * (1.005, 1.005, 1) - np.c_[0 * a, 0 * a, np.where(np.arange(n + 1) % 2 == 0, 24.0, 12.0)]), 1)
    yard.skin("hem", hem, np.stack((place[:, -1], (180.0, 165.0) + (place[:, -1] - (180.0, 165.0)) * 0.87), 1), "sail", 0.55, False, out=(0, 0, 100))
    door = np.abs(np.arange(n) - (n - 1) / 2) > (n - 1) / 2 - 1
    wall = np.stack([np.stack((r * (0.97 + 0.02 * np.cos(a * 12)) * np.cos(a), r * (0.97 + 0.02 * np.cos(a * 12)) * np.sin(a), np.full(n + 1, h)), -1) for h in (0.0, 52.0, 106.0)], 1)
    yard.skin("tent", wall, np.stack(np.broadcast_arrays((np.arange(n + 1) * 16.3)[:, None], np.array((2.0, 52, 104))[None]), -1), "sail", 0.50, True, np.repeat(door[:, None], 2, 1), 0.08, (0, 0, 50))
    yard.face("tent floor", r * 0.9, 1.0, around=16, tone=0.08, panel="sail", shift=160.0)
    for s in (-1, 1):
        u = np.linspace(0, 1, 4)
        flap = np.stack([np.stack((s * (44 + 8 * np.sin(5 * u) + 20 * u), -r * 0.96 - 5 - 26 * u, np.full(4, h)), -1) for h in (1.0, 50.0, 104.0)], 1)
        yard.skin("tent", flap, np.stack(np.broadcast_arrays((u * 60)[:, None] + 30, np.array((2.0, 52, 104))[None]), -1), "sail", 0.54, True, inner=0.4)
    yard.lathe("tent top", [(9, high - 14), (11, high - 8), (7, high + 4), (4, high + 6), (4, high + 30), (0.4, high + 34)], (0, 0, 0), LEVEL, 8, "boards", 0.5)
    for k in range(0, n, 3):
        if k == 0:
            continue
        c, s = np.cos(a[k]), np.sin(a[k])
        yard.rope([(r * 1.05 * c, r * 1.05 * s, 104), (r * 1.55 * c, r * 1.55 * s, 2)], 1.1, 0.5, "rope", 4)
        yard.round_wood((r * 1.54 * c, r * 1.54 * s, -10), (r * 1.58 * c, r * 1.58 * s, 12), 2.3, 5, name="peg")


def stores(yard, at=(0, 0, 0)):
    """Crates and barrels under sailcloth, roped down; sacks that did not fit lean at its foot."""
    rng = yard.rng
    with yard.placed(at):
        for x, y, z in ((-42, 20, 25), (22, 24, 25), (-10, 22, 76)):
            yard.crate((x, y, z), yaw(rng.normal(0, 0.06)), 30, tone=0.5)
        yard.barrel((84, 16, 44), yaw(1.0))
        box = (((-10, 22, 29), (132, 70, 58)), ((-10, 22, 78), (70, 70, 62)), ((84, 16, 46), (64, 64, 92)))
        q, lies = fallen((352.0, 272.0), 23, box)
        lies = lies + (6, 6)
        # ITS HEM is frayed, and its corners are torn off.
        n, m = q.shape[0] - 1, q.shape[1] - 1
        i, j = np.meshgrid(np.minimum(np.arange(n), np.arange(n)[::-1]), np.minimum(np.arange(m), np.arange(m)[::-1]), indexing="ij")
        gone = np.minimum(i, j) + 1.3 * noise(np.stack((lies[:-1, :-1, 0], lies[:-1, :-1, 1], 0 * i), -1).astype(float), 30, 5) < 0.35
        gone |= i + j < 4
        yard.skin("sailcloth", q + (0, 0, 1.2), lies, "sail", 0.60, False, gone, out=(0, 20, -400))
        top = lambda x, y: float(q[..., 2][np.hypot(q[..., 0] - x, q[..., 1] - y) < 11].max(initial=0)) + 2.6  # noqa: E731
        for x0 in (-44, 26):
            line = [(x0 + 3 * np.sin(y / 30), y, top(x0, y)) for y in np.linspace(-84, 112, 17)]
            yard.rope(line, 1.7)
            yard.round_wood((*line[0][:2], -8), (line[0][0], line[0][1] - 5, 16), 2.6, 5, name="peg")
        for k, (x, y, a) in enumerate(((-96, -46, 0.3), (-54, -76, 2.2), (-80, -64, 2.6), (52, -66, 0.9), (92, -50, 2.0))):
            yard.sack((x, y, -1.5 if k != 2 else 20), a, (0, 2, 1, 0, 1)[k])


def broken_cart(yard, at=(0, 0, 0)):
    """The supply wagon after the road got it (`wagon_shapes.py`: its bed 2.6 m long, wheels of 52 and 45): a front wheel is off, the bed lies on that corner, its load has slid out."""
    rng = yard.rng
    back, front, half, floor = wagon.BACK, wagon.FRONT, wagon.HALF, wagon.FLOOR
    with yard.placed(at):
        with yard.placed((0, 0, -13), turn(0.20, 0.17)):
            for y in (-33, 33):
                yard.beam((back - 4, y, 66), (front + 8, y, 66), 10, 13)
            for k in range(9):
                # THE FLOOR lies across the beams.
                x = back + (k + 0.5) * (front - back) / 9
                if k != 6:
                    yard.plank((x, 0, floor - 3), (half, 13.6, 2.0), yaw(np.pi / 2 + rng.normal(0, 0.012)), name="floor", segs=1, strips=1)
            for s in (-1, 1):
                for k, z in enumerate((88, 108)):
                    if s < 0 and k == 1:
                        yard.beam((back, s * (half + 2), z), (back + 118, s * (half + 5), z), 3.6, 17, (False, True), name="side board")
                        continue
                    yard.beam((back, s * (half + 2 + 3 * k), z), (front, s * (half + 2 + 3 * k), z), 3.6, 17, name="side board")
                for x in (back + 14, -6, front - 14):
                    if not (s < 0 and x > 90):
                        yard.beam((x, s * (half + 5), 62), (x, s * (half + 13), 128), 6, 6, name="post")
            yard.beam((back + 2, -half, 88), (back + 2, half, 88), 3.6, 19, name="side board")
            for x, r in ((-84, 52), (80, 45)):
                yard.beam((x, -72, r), (x, 72, r), 10, 10, name="axle")
            yard.spoked((-84, 78, 52), turn(np.pi / 2), 52)
            yard.spoked((-84, -78, 52), turn(np.pi / 2), 52)
            yard.spoked((80, 78, 45), turn(np.pi / 2), 45)
            # TWO HOOPS of the cover still stand, with a rag between them.
            lines = []
            for x in (-121, -46):
                line = wagon.hoop_line(x, 120)[np.linspace(0, 119, 11).astype(int)]
                lines.append(line)
                yard.rope(line, 2.2, 0.5, "staves", 4)
            shares = np.linspace(0, 1, 5)
            p = np.stack([(1 - t) * lines[0][2:10] + t * lines[1][2:10] - (0, 0, 13 * np.sin(np.pi * t)) for t in shares])
            p[1:-1, -1] += (0, 6, -14)
            place = np.stack(np.broadcast_arrays((shares * 76)[:, None] + 150, (np.arange(8) * 24.0)[None] + 60), -1)
            gone = np.zeros((4, 7), bool)
            gone[2:, 0] = gone[1:3, 4] = True
            yard.skin("rag", p, place, "sail", 0.58, True, gone, 0.2, (-84, 0, 90))
            yard.beam((front + 4, 0, 60), (front + 92, -14, 26), 9, 9, (False, True), name="drawbar")
            yard.sack((-96, 14, floor - 1), 0.4, 0)
            yard.sack((-58, -18, floor - 1), 1.9, 1)
            yard.barrel((-20, 20, floor + 27), turn(np.pi / 2, 0, 0.3), 0.85)
        yard.spoked((118, -142, 7.5), turn(0.05, 0.09, 0.6), 45, (3, 4))
        yard.barrel((58, -152, 29), yaw(0.5) @ turn(0, np.pi / 2), 0.95)
        yard.crate((6, -122, 22), turn(0.10, 0.24, 0.5), 28, True, lid=False)
        for x, y, a in ((-44, -112, 0.4), (-12, -168, 1.5), (-84, -148, 2.5), (176, -60, 0.9)):
            yard.sack((x, y, -1.5), a)
        for _ in range(3):
            yard.shot((rng.uniform(40, 180), rng.uniform(-108, -70), 11), 13)


def hearth(yard, at, r, stones=9, size=15.0):
    for k in range(stones):
        a = 2 * np.pi * (k + yard.rng.uniform(-0.2, 0.2)) / stones
        clod(yard.body, "hearth stone", yard.p(at[0] + r * np.cos(a), at[1] + r * np.sin(a), size * 0.22), size * yard.rng.uniform(0.8, 1.15), 0.30, 0.32, panel="ball")


def bench(yard, at, angle, long=95.0):
    """Half a trunk on two blocks."""
    with yard.placed(at, yaw(angle)):
        yard.plank((0, 0, 41), (long, 15, 3.6), name="bench", segs=2, strips=2)
        for s in (-1, 1):
            yard.round_wood((s * long * 0.66, 0, -6), (s * long * 0.66, 0, 38), 12, 8, name="bench foot")


def kitchen(yard):
    """A cook's fire: a kettle on a chain under three poles, two benches, a cask, sacks, bowls."""
    hearth(yard, (0, 0), 46)
    yard.coals((0, 0, 1), 36, 9, 10)
    for k in range(3):
        a = 2.1 * k + 0.6
        yard.round_wood((86 * np.cos(a), 86 * np.sin(a), -6), (-7 * np.cos(a), -7 * np.sin(a), 196), 4.0, 6, 2, name="tripod", tone=0.44)
    yard.lathe("rope", [(5, -8), (10, -6), (10, 6), (5, 8)], (0, 0, 182), LEVEL, 8, "rope")
    yard.rod([(0, 0, 180), (1, 0, 130), (0, 0, 92)], 1.5, around=4)
    yard.lathe("kettle", [(0.5, 30), (16, 32), (27, 42), (30, 56), (28, 70), (31, 74), (31, 77), (27, 77), (25, 68), (0.5, 66)], (0, 0, 0), LEVEL, 14, "gun", (0.3, 0.3, 0.36, 0.42, 0.46, 0.62, 0.70, 0.62, 0.3, 0.3))
    yard.rod([(29, 0, 74), (16, 0, 92), (0, 0, 97), (-16, 0, 92), (-29, 0, 74)], 1.2, around=4)
    bench(yard, (-22, -142, 0), 0.10)
    bench(yard, (-152, 6, 0), 1.44, 84)
    yard.barrel((138, 62, 44), yaw(0.4))
    yard.barrel((150, 2, 30), yaw(0.3), 0.68, open_=True)
    yard.sack((112, 118, -1.5), 0.5)
    yard.sack((62, 138, -1.5), 2.2)
    yard.sack((92, 128, 21), 1.2)
    yard.crate((146, -62, 22), yaw(0.3), 27)
    for x, y, z in ((-60, -142, 45), (10, -138, 45), (138, -70, 49)):
        yard.lathe("bowl", [(0.5, 0), (6, 0), (10, 6), (9, 6.4), (5, 2), (0.5, 1.6)], (x, y, z), LEVEL, 10, "staves", (0.5, 0.5, 0.6, 0.66, 0.3, 0.25))
    for k in range(4):
        yard.round_wood((-96 + 13 * k, 112, 7), (-82 + 13 * k, 176, 8), 6.5, 7, ends=(True, True), name="firewood")
    for k in range(3):
        yard.round_wood((-90 + 13 * k, 112, 18), (-76 + 13 * k, 172, 19), 6.0, 7, ends=(True, True), name="firewood")


def smithy(yard):
    """A field smithy: an anvil on a stump, a forge of stacked stone with its bellows, a tub, blades that wait against a rack."""
    rng = yard.rng
    for k in range(3):
        # THE FORGE: rings of rough stone blocks.
        for i in range(10):
            a = 2 * np.pi * (i + 0.5 * (k % 2)) / 10
            yard.block("forge stone", (-82 + 47 * np.cos(a), 40 + 47 * np.sin(a), 12 + 23 * k), (14.5, 10, 11.4), turn(rng.normal(0, 0.03), rng.normal(0, 0.03), a + np.pi / 2 + rng.normal(0, 0.05)), "ball", rng.uniform(0.26, 0.42), k < 2)
    yard.face("forge bed", 45, 58, at=(-82, 40, 0), around=12, tone=0.06)
    yard.coals((-82, 40, 58), 34, 12, 10)
    # THE BELLOWS: two boards and the leather between them, on a trestle.
    with yard.placed((-176, 70, 66), turn(0, 0.05, -0.24)):
        for z, lean in ((-11, 0.0), (11, 0.10)):
            yard.plank((0, 0, z), (48, 21, 2.2), turn(0, -lean), name="bellows", segs=2, strips=2, tone=0.5)
        for k, (wide, high) in enumerate(((27, 9.0), (31, 3.6), (31, -3.6), (27, -9.0))):
            # ITS LEATHER stands out in folds.
            yard.plank((-9, 0, high), (40, wide, 3.4), name="bellows leather", segs=2, strips=2, tone=0.16 + 0.05 * (k % 2))
        yard.rod([(44, 0, 0), (62, 0, -2), (84, -2, -4)], 3.4, "gun", 0.5, 6)
        yard.beam((-46, 0, 14), (-84, 0, 26), 5, 5)
    for x in (-204, -150):
        for s in (-1, 1):
            yard.beam((x, 74 + s * 26, -6), (x, 72 + s * 15, 54), 6, 6)
        yard.beam((x, 52, 50), (x, 94, 50), 6, 6)
    # THE ANVIL.
    yard.round_wood((34, -36, -10), (34, -36, 50), 25, 12, 2, ends=(False, True), name="stump")
    with yard.placed((34, -36, 50), yaw(0.35)):
        yard.block("anvil", (0, 0, 4), (17, 11, 4), None, "gun", 0.5)
        yard.block("anvil", (0, 0, 13), (9, 7, 6), None, "gun", 0.42)
        yard.block("anvil", (2, 0, 24), (24, 9.5, 6), None, "gun", 0.74)
        yard.lathe("anvil horn", [(8.5, 0), (7, 10), (3.5, 21), (0.4, 26)], (-22, 0, 24), turn(0, -np.pi / 2), 8, "gun", (0.66, 0.66, 0.72, 0.76), squash=0.9)
        yard.beam((4, 4, 34), (36, 15, 37), 3.4, 3.4, name="hammer")
        yard.block("hammer", (3, 4, 34.5), (4, 8.5, 4), yaw(0.33), "gun", 0.6)
    yard.barrel((112, 6, 30), yaw(0.2), 0.78, open_=True)
    # THE RACK: blades and spears that wait for an edge.
    for x in (-18, 132):
        yard.beam((x, 142, -8), (x, 126, 112), 8, 8)
    yard.beam((-30, 127, 104), (144, 127, 104), 7, 7)
    for k in range(5):
        x = 2 + 27 * k + rng.normal(0, 3)
        if k % 2:
            yard.spear((x, 78, 2), (x + 6, 128, 168))
            continue
        with yard.placed((x, 84, 3), turn(-0.36, rng.normal(0, 0.04))):
            yard.ribbon("blade", [(0, 0, 0), (0, 0, 12), (0, 0, 78)], [(0, -1, 0)] * 3, (1, 0, 0), 3.6, 1.2, "great", 0.66)
            yard.block("hilt", (0, 0, 80), (12, 1.8, 1.8), None, "great", 0.5)
            yard.block("hilt", (0, 0, 91), (1.7, 1.7, 9), None, "hide", 0.5)
    yard.crate((-52, -104, 22), yaw(0.5), 27, lid=False, open_=True)
    for _ in range(5):
        yard.beam((-66 + rng.uniform(-4, 14), -112 + rng.uniform(-8, 16), 12), (-40 + rng.uniform(-4, 14), -92 + rng.uniform(-8, 16), 56), 2.6, 2.6, name="iron bar", tone=0.3)
    yard.round_shield((108, -104, 3), turn(0.06, 0.05), 37, "paint")
    yard.helmet((70, -128, 2), turn(0.3, 0.2))


def spears(yard):
    """Spears set together by the block that sleeps beside them, shields at their foot, a helmet on one."""
    rng, n = yard.rng, 9
    for k in range(n):
        a = 2 * np.pi * (k + rng.uniform(-0.15, 0.15)) / n
        foot = np.array((62 * np.cos(a), 62 * np.sin(a), -6))
        top = np.array((-17 * np.cos(a + 0.5), -17 * np.sin(a + 0.5), rng.uniform(222, 246)))
        yard.spear(foot, top)
    yard.lathe("rope", [(10, -7), (14, -5), (14, 5), (10, 7)], (0, 0, 178), LEVEL, 10, "rope")
    for a, kind in ((-2.35, 0), (-1.35, 1), (-0.35, 0), (1.5, 1)):
        c, s = np.cos(a), np.sin(a)
        spin = yaw(a + np.pi / 2) @ turn(np.pi / 2 - 0.42)
        if kind:
            yard.round_shield((84 * c, 84 * s, 34), spin, 37, "paint" if a < 0 else "boards")
        else:
            yard.long_shield((88 * c, 88 * s, 51), spin)
    yard.helmet((-20, -142, 2), turn(0.1, 0.1))
    yard.helmet((28, -150, 6), turn(1.7, 0.2, 0.4))
    yard.helmet((142, 20, 2), turn(0.1, -0.2))


def standard_heap(yard):
    """A standard planted in a heap of earth and stones, the shields and helmets of a block laid at its foot."""
    rng = yard.rng
    for k in range(26):
        a, far = rng.uniform(0, 6.28), 58 * rng.random() ** 0.6
        clod(yard.body, "heap", yard.p(far * np.cos(a), far * np.sin(a), 40 * max(0, 1 - far / 64) - 3), rng.uniform(13, 24), 0.35, panel="earth" if k % 4 else "ball", tone=None if k % 4 else 0.36)
    yard.standard((0, 0, 20), 320, 104, 205, 7, angle=0.08, stays=False)
    for a, kind in ((-2.5, "long"), (-1.75, "round"), (-1.0, "long"), (-0.2, "paint"), (2.6, "round")):
        c, s = np.cos(a), np.sin(a)
        spin = yaw(a + np.pi / 2) @ turn(np.pi / 2 - 0.62)
        if kind == "long":
            yard.long_shield((82 * c, 82 * s, 45), spin)
        else:
            yard.round_shield((80 * c, 80 * s, 30), spin, 37, "paint" if kind == "paint" else "boards")
    for x, y in ((-26, -128), (22, -122), (74, -110), (-88, -106)):
        yard.helmet((x, y, 2), turn(rng.normal(0, 0.2), rng.normal(0, 0.2)))
    yard.spear((-126, -92, 3), (72, -148, 4))
    yard.spear((-104, 62, 3), (96, 84, 5), False, True)


def ridden_down(yard):
    """Where a block was ridden down: shields split and face down, spears snapped, planks of what they stood behind. Arms only."""
    rng = yard.rng
    planks(yard, (-30, 20), 6, 0.5, (60, 110), 3)
    planks(yard, (72, -36), 4, -0.6, (45, 85), 3)
    for x, y, z, kind, lean in ((-92, -46, 9, 0, (0.12, 0.1)), (-30, -66, 15, 1, (0.3, -0.12)), (34, 8, 16, 0, (-0.25, 0.2)), (96, 42, 6, 2, (0.1, 0.06)), (-70, 66, 12, 1, (-0.16, 0.24)), (26, -116, 5, 2, (0.05, 0.1)), (4, 84, 8, 0, (0.1, -0.2)),
                                (128, -62, 5, 1, (0.08, -0.1))):
        spin = turn(*lean, rng.uniform(0, 6.28))
        if kind == 0:
            yard.long_shield((x, y, z), spin, torn=0.9 if x < 20 else 0.0)
        else:
            yard.round_shield((x, y, z), spin @ (turn(np.pi) if kind == 2 and x > 50 else LEVEL), 37, "paint" if kind == 1 else "boards", back=kind == 2)
    for k in range(9):
        a = rng.normal(0.5, 0.6)
        q, long = np.array((rng.uniform(-110, 110), rng.uniform(-90, 90))), rng.uniform(50, 110)
        way = np.array((np.cos(a), np.sin(a))) * long
        yard.spear((*(q - way), rng.uniform(3, 14)), (*(q + way), rng.uniform(4, 24)), k % 3 != 2, True)
    # TWO STILL STAND in the ground.
    yard.spear((-58, 30, -12), (-96, 62, 138))
    yard.spear((62, -4, -12), (104, 26, 96), False, True)
    for x, y in ((-120, 14), (-4, -24), (74, 88), (64, -98)):
        yard.helmet((x, y, 6), turn(rng.uniform(-1.9, 1.9), rng.uniform(-0.6, 0.6), rng.uniform(0, 6)))
    yard.spoked((-118, 112, 9), turn(0.12, 0.1), 46, (2, 3, 4), (0.42, 1.24))


def barrels(yard):
    """As behind the catapult of picture 2: four barrels, one that lies, two crates and the fire basket."""
    rng = yard.rng
    for x, y in ((-96, 62), (-34, 70), (-66, 8), (-6, 14)):
        yard.barrel((x + rng.normal(0, 2), y + rng.normal(0, 2), 43), yaw(rng.uniform(0, 6)))
    yard.barrel((52, -48, 31), yaw(0.25) @ turn(0, np.pi / 2))
    yard.crate((-82, -66, 31), yaw(0.16), 37)
    yard.crate((-2, -104, 22), yaw(-0.35), 27)
    yard.fire_basket((146, -70, 0))


def balls(yard):
    """Shot for the bombard, in a heap beside its loading poles; some have rolled off."""
    heap_of_balls(yard, 4, 4, 23, (18, 22), 4)
    for k in range(4):
        yard.round_wood((-108 + 9 * k, -112 + yard.rng.normal(0, 8), 4), (-96 + 8 * k, 118 + yard.rng.normal(0, 8), 5), 3.0, 6, name="handspike", bark=0)


def log_pile(yard):
    """Trunks for the palisade that nobody has set yet, an axe in one, stakes already pointed."""
    for k, n in enumerate((4, 3, 2)):
        for i in range(n):
            x = (i - (n - 1) / 2) * 29
            yard.round_wood((x, -128 + yard.rng.normal(0, 8), 13 + 24 * k), (x + yard.rng.normal(0, 3), 128 + yard.rng.normal(0, 8), 13 + 24 * k), 14, 9, 2, ends=(True, True), name="log")
    for s in (-1, 1):
        for y in (-70, 74):
            yard.round_wood((s * 62, y, -14), (s * 62, y, 46), 5, 6, ends=(False, True), name="stake")
    for k in range(5):
        yard.round_wood((104 + 15 * k, -60 + yard.rng.normal(0, 6), 7), (112 + 14 * k, 84, 9), 7.0, 7, pointed=26, ends=(True, False), name="pointed stake")
    yard.round_wood((-112, -58, -6), (-112, -58, 44), 21, 10, ends=(False, True), name="stump")
    with yard.placed((-112, -58, 44), turn(0.5, -0.2, 0.4)):
        yard.beam((0, 2, 6), (0, 62, 9), 3.6, 4.4, name="axe", tone=0.56)
        yard.block("axe", (0, 2, 2), (1.6, 7, 10), None, "great", 0.66)
    for _ in range(9):
        a = yard.rng.uniform(0, 6.28)
        yard.plank((-112 + 44 * np.cos(a), -58 + 40 * np.sin(a), 1.4), (8, 3, 0.8), yaw(yard.rng.uniform(0, 3)), name="chip", segs=1, strips=1, tone=0.66)


def table(yard):
    """The board on which War plans the fall of the city: a skin with the land on it, the city as a ring of stones, his companies as rows of iron."""
    rng, top = yard.rng, 84.0
    for k in range(7):
        yard.plank((-136 + 45.4 * k, 0, top), (98 + rng.uniform(-5, 3), 22.2, 4.5), yaw(np.pi / 2 + rng.normal(0, 0.004)), name="table board", segs=3, strips=2, tone=rng.uniform(0.44, 0.62))
    for x in (-132, 0, 132):
        for y in (-74, 74):
            yard.beam((x, y, -4), (x, y, top - 4), 15)
        yard.beam((x, -90, top - 10), (x, 90, top - 10), 12)
    yard.beam((-140, 0, 26), (140, 0, 26), 12)
    for y in (-94, 94):
        yard.beam((-160, y, top + 3), (160, y, top + 3), 11, 9)
    s, t = np.meshgrid(np.array((-1, -0.96, -0.9, -0.5, 0, 0.5, 0.9, 0.96, 1)), np.linspace(-1, 1, 6), indexing="ij")
    curl = 900 * np.clip(np.abs(s) - 0.90, 0, 1) ** 2
    skin = np.stack((s * 124 - 6, t * 80, top + 6.0 + 0.8 * noise(np.stack((s * 124, t * 80, 0 * s), -1), 40, 4) + curl), -1)
    yard.skin("map", skin, np.stack(((s + 1) / 2 * 262, (t + 1) / 2 * 176), -1), "map", 0.5, True, inner=0.3, out=(0, 0, 0), soil=0.0)
    a = np.linspace(0, 2 * np.pi, 27)[:-1]
    far = 34 * (1 + 0.12 * np.cos(2 * a + 1) + 0.06 * np.cos(3 * a))
    for k, (b, r) in enumerate(zip(a, far, strict=True)):
        q = (38 + r * np.cos(b), 14 + r * np.sin(b), top + 9.8)
        yard.block("small wall", q, (4.2, 2.3, 4.4), yaw(b + np.pi / 2), "ball", rng.uniform(0.40, 0.56), True, 0.0)
        if k % 4 == 0:
            yard.lathe("small tower", [(3.9, -5), (3.7, 8), (4.5, 8.4), (4.5, 11), (0.4, 11)], q, LEVEL, 7, "ball", 0.54)
    spots = rng.uniform(-28, 28, (80, 2))
    for x, y in spots[np.hypot(*spots.T) < 26]:
        yard.block("small house", (38 + x, 14 + y, top + 8), (rng.uniform(1.6, 2.8), rng.uniform(1.5, 2.4), rng.uniform(1.8, 3.6)), yaw(rng.uniform(0, 3)), "staves", rng.uniform(0.34, 0.6), True, 0.0)
    for k, (x, y) in enumerate([(-104 + 15 * i, -8 + 17 * j) for i in range(4) for j in range(-3, 4)]):
        if k not in (5, 12, 20):
            yard.block("iron piece", (x + rng.normal(0, 0.6), y + rng.normal(0, 0.6), top + 8.6), (1.8, 5.2, 2.4), yaw(rng.normal(0, 0.05)), "gun", 0.5, True, 0.0)
    for x, y in ((-34, -34), (-30, 2), (-32, 40)):
        yard.block("small engine", (x, y, top + 13), (3.4, 3.4, 8), None, "staves", 0.5, True, 0.0)
        yard.block("small engine", (x + 4.4, y, top + 22), (0.6, 2.8, 3.4), None, "staves", 0.56, False, 0.0)
    with yard.placed((98, -48, top + 4), turn(0.12, 0.42)):
        yard.block("dagger", (0, 0, 9), (1.9, 0.5, 9), None, "great", 0.7)
        yard.block("dagger", (0, 0, 19), (6.5, 1.1, 1.1), None, "gun", 0.5)
        yard.rod([(0, 0, 19), (0, 0, 31)], 1.5, "hide", 0.5)
    for x, y in ((-128, 62), (-120, 69), (128, 60)):
        yard.lathe("candle", [(5.2, 5), (4.2, 6.2), (2.2, 7), (2.0, 14), (0.3, 14.4)], (x, y, top), LEVEL, 7, "map", 0.9)


# trodden in ------------------------------------------------------------------------------------------------------------------------------
# One walks over these: nothing in them is higher than 22 cm, nothing stops a body, and mud lies on all of it.

FLAT = 22.0


def pressed(yard, places):
    """Mud that was pressed up round what lies there: low lumps, half in the ground."""
    rng = yard.rng
    for x, y in places:
        size = rng.uniform(9, 19)
        clod(yard.body, "pressed mud", yard.p(x, y, -size * 0.10), size, 0.9, flat=0.30)


def scattered(yard, many, reach=165.0):
    a, far = yard.rng.uniform(0, 2 * np.pi, many), reach * yard.rng.random(many) ** 0.5
    return np.c_[far * np.cos(a), far * np.sin(a)]


def trodden_engine(yard):
    """An engine that fell apart: its throwing arm and two beams, a windlass, its ropes, a wheel that broke along its boards."""
    yard.beam((-176, 62, 1), (128, 104, 4), 20, 18, (False, True), name="throwing arm")
    yard.bands((-176, 62, 2), (128, 104, 4), 12.6, 3, rope=True)
    yard.beam((-150, -92, 2), (40, 34, 5), 19, 17, (True, False))
    yard.beam((20, -128, 1), (172, -24, 3), 18, 16, (True, True))
    yard.beam((-164, -24, 2), (-86, 148, 3), 15, 15, (True, False))
    yard.round_wood((96, 20, 3), (150, 128, 4), 9, 8, ends=(True, True), name="windlass")
    with yard.placed((-64, -52, 4), turn(0.03, 0.05, 0.5)):
        # THE WHEEL of three boards has split; a third of its tyre is gone.
        for k, (shift, lean) in enumerate(((-3.5, 0.02), (0, -0.03), (4.5, 0.09))):
            yard.plank((1.5 * k, (k - 1) * 30 + shift, 1 + k % 2), ((34, 45, 31)[k], 14.2, 4), turn(0, 0, lean), name="wheel board", segs=2, strips=2)
        for low, high, x in ((0.04, 0.40, 2.0), (0.52, 0.80, -3.5)):
            yard.lathe("tyre", [(44, -4), (48, -4), (48, 4.6), (44, 4.6), (44, -4)], (x, 0, 1), LEVEL, 7, "strap", 0.5, arc=(low, high))
        yard.lathe("hub", [(9, 2), (8.6, 10), (5.5, 11), (0.5, 10)], (0, 0, 0), LEVEL, 8, "staves", 0.44)
    a = np.linspace(0, 4.4 * np.pi, 34)
    yard.rope(np.c_[84 + (16 + 2.1 * a) * np.cos(a), -74 + (13 + 1.9 * a) * np.sin(a), 1.6 + 0.9 * np.sin(2.3 * a)], 2.3, 0.44)
    x = np.linspace(-60, 150, 16)
    yard.rope(np.c_[x, 58 + 20 * np.sin(x / 30), 1.5 + 0 * x], 2.3, 0.44)
    planks(yard, (-20, 138), 3, 0.15, (35, 60), 1)
    pressed(yard, [(-150, 78), (-60, 88), (30, 78), (118, 88), (-120, -74), (-30, -28), (60, -108), (150, -44), (-142, 20), (-96, 110), (-20, -84), (-104, -30), (112, 60), (136, 110), *scattered(yard, 7)])


def trodden_cart(yard):
    """The bed of a cart lies flat, a side beside it, one wheel, and the sailcloth that covered it."""
    rng = yard.rng
    with yard.placed((-40, 24, 0), turn(0.015, 0.02, 0.22)):
        for y in (-34, 34):
            yard.beam((-138, y, -2), (124, y, 1), 10, 9, (False, y > 0))
        for k in range(9):
            if k not in (2, 6):
                yard.plank((-122 + 29 * k, rng.normal(0, 2), 5.5 + 0.6 * (k % 2)), (rng.uniform(47, 55), 13, 1.9), yaw(np.pi / 2 + rng.normal(0, 0.05)), name="floor", segs=2, strips=1)
    yard.beam((-116, -98, 2), (70, -128, 4), 17, 3.6, (False, True), name="side board")
    yard.beam((-112, -118, 1), (36, -142, 3), 17, 3.6, (True, False), name="side board")
    for k in range(3):
        yard.beam((-90 + 62 * k, -88 - 10 * k, 5), (-96 + 62 * k, -142 - 6 * k, 6), 6, 5, name="post")
    yard.beam((98, -62, 1), (164, 92, 3), 10, 10, name="axle")
    yard.spoked((112, -96, 4), turn(0.04, 0.05, 0.8), 48, (2, 6), (0.06, 0.94))
    # THE SAILCLOTH over one end of it: its folds trodden flat.
    q, lies = fallen((216.0, 192.0), 31, (((-30, 10, 3), (120, 90, 6)),), 9.0)
    q = q.copy()
    q[..., 2] = np.minimum(13 * np.tanh(q[..., 2] / 13), 14)
    # ITS EDGE is torn in long bites, and runs out into the mud.
    u, v = (lies[..., k] / lies[..., k].max() * 2 - 1 for k in (0, 1))
    rim = np.maximum(np.abs(u), np.abs(v))
    q[..., :2] *= (1 - 0.34 * rim**6 * np.clip(0.5 + 1.1 * noise(np.stack((u * 90, v * 90, 0 * u), -1), 32, 9), 0, 1))[..., None]
    mud = np.clip(0.26 + 0.42 * rim**4 + 0.34 * noise(q * (1, 1, 0), 40, 76), 0.05, 0.9).ravel()
    with yard.placed((48, 50, 0.8), yaw(-0.35)):
        yard.skin("sailcloth", q, lies + (100, 90), "sail", 0.46, False, None, out=(0, 0, -900), soil=mud)
    yard.sack((-92, -40, -6), 0.5, 0, 0.34)
    pressed(yard, [(-150, -20), (-168, 40), (-60, -66), (20, -86), (-20, -146), (76, -138), (150, -60), (150, 30), (-120, 88), (-20, 110), (150, 110), *scattered(yard, 7)])


def trodden_standard(yard):
    """A standard that fell: its pole broken, its cloth spread over the mud and walked on."""
    yard.round_wood((168, -118, 2), (6, 8, 3), 3.5, 7, 3, name="pole", bark=0, tone=0.40, ends=(True, True))
    yard.round_wood((-8, 22, 2), (-106, 100, 4), 3.4, 7, 2, name="pole", bark=0, tone=0.42, ends=(True, False))
    with yard.placed((-106, 100, 4), yaw(np.arctan2(78, -98)) @ turn(0, np.pi / 2)):
        yard.lathe("tip", [(3.9, 0), (2.4, 4), (7.0, 14), (5.0, 28), (0.2, 50)], (0, 0, 0), yaw(np.pi / 2), 8, "great", (0.44, 0.5, 0.62, 0.62, 0.7), squash=0.36)
    yard.round_wood((-136, 30, 3), (-50, 130, 5), 2.4, 6, 2, name="bar", bark=0, tone=0.44)
    n, m = 21, 13
    t, s = np.meshgrid(np.linspace(0, 1, n), np.linspace(-1, 1, m), indexing="ij")
    flat = np.stack((s * 50, -t * 196, 0 * s), -1)
    lie = 2.6 + 2.4 * noise(flat * (1, 0.55, 1), 17, 71) + 1.4 * noise(flat, 8, 72) + 2.2 * np.exp(-(((s * 50 + 8) / 9) ** 2)) * (t < 0.7)
    p = np.stack((s * 50 * (1 - 0.10 * t) + 7 * noise(flat, 60, 73) + 14 * t**2, -t * 184 + 5 * noise(flat, 40, 74), np.maximum(lie, 0.6)), -1)
    deep = placed.ragged(m - 1, 15, 0.14, ((0.75, 0.24, 0.16), (0.3, 0.14, 0.12)))
    gone = np.linspace(0, 1, n - 1)[:, None] > deep[None]
    gone[5:7, 9] = gone[11:14, 3] = True
    place = np.stack(((s * 0.5 + 0.5) * camp_set.SIGN[0], camp_set.SIGN[1] * (1 - 0.97 * t)), -1)
    with yard.placed((-92, 82, 1), yaw(0.86)):
        yard.skin("fallen cloth", p, place, "sign", 0.27, False, gone, out=(0, -90, -900), soil=lambda q: np.clip(0.44 + 0.34 * noise(q, 46, 75), 0.12, 0.85))
        for k in range(4):
            yard.lathe("tie", [(2.4, -1.6), (3.8, -0.8), (3.8, 0.8), (2.4, 1.6)], ((k - 1.5) * 29, 2, 3), LIE_X, 6, "rope")
    x = np.linspace(0, 1, 14)
    yard.rope(np.c_[-6 + 150 * x, 14 + 88 * x + 16 * np.sin(6 * x), 1.4 + 0 * x], 1.5, 0.42)
    yard.round_shield((92, 72, 1), turn(0.05, -0.06, 0.4), 37, "paint", tone=0.46)
    yard.helmet((-84, -112, -7), turn(0.25, 0.3))
    yard.spear((-168, -52, 1), (-20, -136, 2), True, False)
    pressed(yard, [(150, -96), (70, -36), (-30, 60), (-128, 62), (60, 44), (126, 98), (-60, -96), (-112, -128), (-140, -50), (30, -70), *scattered(yard, 7)])


def trodden_shields(yard):
    """A flat heap of shields and spears that a whole army has walked over."""
    rng = yard.rng
    for x, y, z, kind, lean in ((-104, -34, 0, 0, (0.03, 0.05)), (-30, 44, 1, 0, (-0.05, 0.03)), (62, -62, 0, 0, (0.04, -0.04)), (112, 46, 0, 1, (0.05, 0.03)), (-116, 84, 1, 2, (0.04, 0.05)), (-26, -74, 1, 1, (-0.04, 0.05)), (44, 112, 1, 1, (0.06, 0.02)),
                                (130, -118, 1, 2, (0.03, 0.06)), (-96, -136, 1, 1, (0.05, -0.04))):
        spin = turn(*lean, rng.uniform(0, 6.28))
        if kind == 0:
            yard.long_shield((x, y, z), spin, torn=0.9 if x < 0 else 0.0, tone=0.44)
        else:
            yard.round_shield((x, y, z + (2 if kind == 2 else 0)), spin @ (turn(np.pi) if kind == 2 and x > 0 else LEVEL), 37, "paint" if kind == 1 else "boards", back=kind == 2, tone=0.44)
    for k in range(12):
        a, q, long = rng.normal(0.35, 0.75), rng.uniform(-112, 112, 2), rng.uniform(34, 72)
        way = np.array((np.cos(a), np.sin(a))) * long
        yard.spear((*(q - way), 1.5), (*(q + way), rng.uniform(2, 11)), k % 2 == 0, True)
    planks(yard, (10, 0), 3, 0.5, (45, 80), 1)
    for x, y in ((-152, 22), (18, -24), (88, 148)):
        yard.helmet((x, y, -7), turn(rng.uniform(-0.5, 0.5), rng.uniform(-0.4, 0.4), rng.uniform(0, 6)))
    pressed(yard, [(-140, -10), (-70, 10), (-70, -66), (10, 70), (20, -110), (92, -24), (140, 20), (82, 80), (-76, 110), (-150, 100), (-60, -150), (150, -90), (100, -140), *scattered(yard, 8)])


def tall(yard, **more):
    yard.standard(**more)
    for k in range(7):
        a = 0.9 * k
        clod(yard.body, "clod", yard.p(17 * np.cos(a), 17 * np.sin(a), 1), yard.rng.uniform(7, 12), 0.4)


#: Mud lies on all that was trodden in, and thickly where it meets the ground.
SUNK = low_mud(9.0, 0.95, 0.40)

#: TWO BY TWO CELLS: groups and single things set round one place, a piece's name, where its own origin stands and its turn. `war_field_export.py` takes what stops a body from here.
LARGE = {
    "large_smithy": (("group_smithy", (40, 130), 0.05), ("group_logs", (-215, -165), 0.25), ("group_barrels", (175, -215), -0.3), ("wheel", (20, -120), 0.4), ("crate", (-265, 210), 0.3), ("sack", (-205, 150), 0.9)),
    "large_kitchen": (("group_kitchen", (-150, -130), 0.10), ("group_stores", (165, 190), 0.12), ("group_barrels", (-215, 215), 0.35), ("balls", (200, -160), 0.2), ("planks", (40, 60), 0.5)),
    "large_train": (("group_cart", (-170, 190), 0.16), ("group_stores", (190, -170), -0.25), ("group_barrels", (-195, -185), 0.5), ("wheel", (40, 20), 0.2), ("crate_open", (250, 130), 0.5), ("sack", (190, 190), 0.4), ("sack", (165, 235), 1.6), ("barrel", (255, 245), 0.0)),
    "large_arms": (("group_standard", (170, 180), -0.15), ("group_spears", (-190, 160), 0.30), ("group_balls", (-205, -195), 0.10), ("group_ridden_down", (185, -170), 0.40), ("planks", (0, 10), 1.1)),
    "large_tent_ridge": (("tent_ridge", (-120, 60), 0.10), ("group_barrels", (220, -190), -0.15), ("group_stores", (205, 190), 1.35), ("sack", (80, -215), 0.5), ("crate", (-230, -275), 0.3), ("shield_long", (-90, -255), 0.3)),
    "large_tent_round": (("tent_round", (-90, 90), 0.20), ("group_spears", (235, -220), 0.20), ("barrel", (235, 110), 0.0), ("barrel", (255, 175), 0.6), ("crate", (230, 245), 0.35), ("sack", (200, 40), 0.9), ("crate_open", (-250, -250), 0.2), ("barrel_lying", (-130, -265), 0.5), ("sack", (-195, -185), 1.9)),
}


def together(name):
    def made():
        yard = Camp(0)
        for part, at, angle in LARGE[name]:
            other = CATALOGUE[part]()
            yard.body.take(other.body, at, angle)
            yard.fires += [(*(yaw(angle) @ np.array(f[:3]) + (*at, 0.0)), f[3]) for f in other.fires]
        return yard

    return made


CATALOGUE = {
    # READY GROUPS, each within 2 by 2 cells of 4 m.
    "group_barrels": one(401, barrels), "group_balls": one(402, balls), "group_stores": one(403, stores), "group_standard": one(404, standard_heap), "group_spears": one(405, spears),
    "group_cart": one(406, broken_cart), "group_smithy": one(407, smithy), "group_kitchen": one(408, kitchen), "group_ridden_down": one(409, ridden_down), "group_logs": one(410, log_pile),
    # TRODDEN IN, about 4 by 4 m: one walks over them.
    "trodden_engine": one(411, trodden_engine, SUNK), "trodden_cart": one(412, trodden_cart, SUNK), "trodden_standard": one(413, trodden_standard, SUNK), "trodden_shields": one(414, trodden_shields, SUNK),
    # SINGLE THINGS.
    "barrel": one(421, lambda y: y.barrel((0, 0, 43))), "barrel_lying": one(422, lambda y: y.barrel((0, 0, 31), turn(0, np.pi / 2))), "crate": one(423, lambda y: y.crate((0, 0, 24))),
    "crate_open": one(424, lambda y: y.crate((0, 0, 24), open_=True, lid=False)), "sack": one(425, lambda y: y.sack((0, 0, -1.5), 0.3, 0)), "balls": one(426, lambda y: heap_of_balls(y, 3, 3, 24, loose=2)),
    "ball": one(427, lambda y: y.shot((0, 0, 20), 25)), "fire_basket": one(428, lambda y: y.fire_basket()), "standard_1": one(429, lambda y: tall(y, seed=5)), "standard_2": one(430, lambda y: tall(y, high=330.0, wide=104.0, long=205.0, seed=11, lean=(-0.05, 0.06))),
    "tent_ridge": one(431, ridge_tent), "tent_round": one(432, round_tent), "shield_round": one(433, lambda y: y.round_shield((0, 0, 2.5), turn(0.07, 0.05))), "shield_long": one(434, lambda y: y.long_shield((0, 0, 1), turn(0.05, 0.04))),
    "helmet": one(435, lambda y: y.helmet((0, 0, 4), turn(1.5, 0.3))), "spear": one(436, lambda y: y.spear((-105, 0, 2), (80, 0, 3))), "wheel": one(437, lambda y: y.spoked((0, 0, 7), turn(0.06, 0.07))), "planks": one(438, planks),
    "table": one(439, table),
    **{name: together(name) for name in LARGE},
}


def piece(name) -> Body:
    yard = CATALOGUE[name]()
    if yard.fires:
        FIRES[name] = [tuple(round(float(v), 1) for v in f) for f in yard.fires]
    return yard.body


if __name__ == "__main__":
    whole = 0
    for name in CATALOGUE:
        body = piece(name)
        corners, _, _, _, laid = body.all()
        whole += body.triangles()
        outside = int(((laid < 0) | (laid > 819.2)).any(-1).sum())
        if name.startswith("trodden") and corners[:, 2].max() > FLAT:
            raise SystemExit(f"{name} is {corners[:, 2].max():.1f} cm high: one walks over it, so 22 is the most")
        size = "  ".join(f"{a} {corners[:, k].min():5.0f} {corners[:, k].max():5.0f}" for k, a in enumerate("xyz"))
        print(f"{name:18s} {body.triangles():6,}  {size}  off {outside}  slots {sorted({int(s) for s in body.slots()})}  {dict(body.count.most_common(6))}")
    print("fires:", FIRES)
    print(f"{len(CATALOGUE)} pieces, {whole:,} triangles")
