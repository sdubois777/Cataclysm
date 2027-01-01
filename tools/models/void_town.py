"""A town that the Void is pulling under, built from its plan (`void_town_plan.py`) and seen by the game's camera.

    blender --background --factory-startup --python void_town.py -- <folder> <number> <where> <clay|full> [wide=2560] [samples=128] [name=...]

`<where>` is a place on the plan: `way:0.25` is a quarter of the way from the entrance, `way:0.25:+120:-60` the same moved aside in cm,
`end` is before the hole in the chapel. The figure stands there and the camera hangs over it as in the game. Only what this picture can show
is built, with what throws a shadow into it.

NOTHING HERE USES AN ART PACK. Lengths are centimetres.
"""

from __future__ import annotations

import json
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
import pieces  # noqa: E402
import void_town_brood as brood  # noqa: E402
import void_town_city as city  # noqa: E402
import void_town_looks as looks  # noqa: E402
import void_town_parts as parts  # noqa: E402
import void_town_plan as planning  # noqa: E402
from broken_ground import smooth  # noqa: E402
from field import Ball, Cone, Field, noise, ridges, shards, spline  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402
from void_town_parts import Heap, Opening, turns  # noqa: E402

bpy = kit.bpy
EAVES = 285.0
#: Where the main light goes: from the left and a little from the camera's side, so fronts and paving both get it; high enough that the street is not all shadow.
SUN = np.array((0.62, 0.24, -0.75))
START = time.time()


def say(*words):
    print("WS1", f"{time.time() - START:6.1f}s", *words, flush=True)


class View:
    """What the camera over `focus` can see of the ground, and a little more."""

    def __init__(self, focus):
        self.focus = np.array(focus, float)

    def near(self, p, more=0.0):
        d = np.asarray(p, float)[..., :2] - self.focus
        return (np.abs(d[..., 0]) < 1420 + more) & (d[..., 1] > -520 - more) & (d[..., 1] < 1050 + more)

    @property
    def box(self):
        return self.focus - (1450, 540), self.focus + (1450, 1080)

    @property
    def eye(self):
        return np.array((self.focus[0], self.focus[1] - 400, 783.0))

    def on_floor(self, p):
        """Where the line from the camera through a place meets the floor: what is seen through the hole meets it inside the hole."""
        p = np.asarray(p, float)
        return self.eye[:2] + (p[..., :2] - self.eye[:2]) * (self.eye[2] / np.maximum(self.eye[2] - p[..., 2:3], 1))


# from numbers to Blender -----------------------------------------------------------------------------------------------------


def fast_mesh(name, corners, faces, material, sharp=48.0, **layers):
    """One object out of many four-sided faces, quickly."""
    corners, faces = np.asarray(corners, np.float32), np.asarray(faces, np.int32)
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(corners))
    mesh.vertices.foreach_set("co", corners.ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(len(faces), dtype=np.int32) * faces.shape[1])
    mesh.update(calc_edges=True)
    mesh.validate()
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    if sharp:
        mesh.set_sharp_from_angle(angle=np.radians(sharp))
    for key, values in layers.items():
        mesh.attributes.new(key, "FLOAT", "POINT").data.foreach_set("value", np.asarray(values, np.float32))
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    if material is not None:
        mesh.materials.append(material)
    return thing


class Town:
    def __init__(self, plan, view, materials):
        self.plan, self.view, self.materials = plan, view, materials
        self.heaps = {}
        self.rng = np.random.default_rng(plan.seed + 4242)
        self.grown = None
        self.eyes_at = []
        self.cracks = self.make_cracks()
        self.sees_hole = view.near(plan.hole[0], 300)

    def make_cracks(self):
        """Cracks that run from the torn edge into the ground, fork, and grow thin. Rows of x, y and half their width."""
        rng, out = np.random.default_rng(self.plan.seed + 77), []
        low, high = self.view.box
        p = rng.uniform(low, high, (30000, 2))
        p = p[np.abs(self.plan.inside(p) - 5) < 5]
        starts = []
        for at in p:
            if len(starts) < 22 and all(np.linalg.norm(at - o) > 190 for o in starts):
                starts.append(at)
        for at in starts:
            slope = np.array([self.plan.inside(at + 9 * u) - self.plan.inside(at - 9 * u) for u in np.eye(2)])
            walkers = [(at, np.arctan2(slope[1], slope[0]) + rng.normal(0, 0.45), rng.uniform(5, 12), rng.uniform(140, 420))]
            while walkers:
                at, angle, wide, long = walkers.pop()
                gone, first = 0.0, wide
                while gone < long:
                    angle += rng.normal(0, 0.42)
                    leg = rng.uniform(12, 34)
                    way = np.array((np.cos(angle), np.sin(angle)))
                    for s in np.arange(0, leg, 3.0):
                        out.append((*(at + way * s), first * (1 - (gone + s) / (long + 34)) * (1 + 0.35 * np.sin(gone * 0.31 + s * 0.5))))
                    at, gone = at + way * leg, gone + leg
                    if rng.random() < 0.13 and long - gone > 60:
                        walkers.append((at, angle + rng.choice((-1, 1)) * rng.uniform(0.5, 1.1), first * (1 - gone / long) * 0.75, (long - gone) * rng.uniform(0.4, 0.9)))
        return np.array(out) if out else np.zeros((0, 3))

    def crack(self, p, least=0.0):
        """How far each place is from the nearest crack's side; below 0 in the crack. Only cracks at least twice `least` wide count."""
        p = np.asarray(p, float)[..., :2]
        flat, best = p.reshape(-1, 2).astype(np.float32), np.full(p.size // 2, 200.0, np.float32)
        lines = self.cracks[self.cracks[:, 2] > least].astype(np.float32)
        for k in range(0, len(lines), 60):
            part = lines[k : k + 60]
            low, high = part[:, :2].min(0) - 110, part[:, :2].max(0) + 110
            some = np.nonzero(((flat > low) & (flat < high)).all(1))[0]
            if len(some):
                gap = np.sqrt(((flat[some, None] - part[None, :, :2]) ** 2).sum(-1)) - part[None, :, 2]
                best[some] = np.minimum(best[some], gap.min(1))
        return best.reshape(p.shape[:-1])

    def heap(self, name) -> Heap:
        return self.heaps.setdefault(name, Heap(grain=name in ("wood", "sackcloth")))

    def held(self, p, by=14.0):
        """Whether the ground still holds a stone at a place: a little over the edge it does."""
        p = np.asarray(p, float)
        return self.plan.inside(p) > -by + 9 * noise(np.c_[p[:, :2], p[:, 2:] * 0 + 7], 60, 31)

    # the Void's reach -----------------------------------------------------------------------------------------------------

    def grow(self):
        """How near each place is to one of the arms: a coarse box of distances that everything reads its `void` from."""
        low, high = self.view.box
        f = Field((*low, -260), (*high, 520), 16.0)
        axes = [f.low[i] + f.step * np.arange(f.size[i]) for i in range(3)]
        p = np.stack(np.meshgrid(*axes, indexing="ij"), -1).reshape(-1, 3).astype(np.float32)
        far = np.full(len(p), 400.0, np.float32)
        for arm in self.plan.arms:
            if arm.kind == "deep" or not self.view.near(arm.path, 300).any():
                continue
            low_, high_ = arm.path.min(0) - 260, arm.path.max(0) + 260
            some = np.nonzero(((p > low_) & (p < high_)).all(1))[0]
            q = p[some]
            best = np.full(len(q), 400.0, np.float32)
            for at, thick in zip(arm.path[::3].astype(np.float32), arm.thick[::3], strict=True):
                best = np.minimum(best, np.sqrt(((q - at) ** 2).sum(1)) - thick)
            far[some] = np.minimum(far[some], best)
        f.d = far.reshape(f.size)
        self.grown = f

    def void(self, corners):
        """0 where the stone is clean, 1 where the Void's skin has closed over it."""
        far = self.grown.at(corners)
        wander = 42 * noise(corners, 120, 77) + 16 * noise(corners, 34, 78)
        near_edge = np.clip(1 - np.abs(self.plan.inside(corners)) / 160, 0, 1)
        return np.clip(1.05 - (far + wander) / (70 + 55 * near_edge), 0, 1)

    def finish(self):
        """Each heap becomes one object."""
        for name, heap in self.heaps.items():
            if not heap.count:
                continue
            corners, faces, tone = heap.all()
            material = self.materials.get(name) or self.materials["*"]
            thing = fast_mesh(name, corners, faces, material, 0 if name in ("grass", "cloth") else 48, tone=tone, void=self.void(corners))
            if heap.grain is not None:
                thing.data.attributes.new("grain", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.vstack(heap.grain).astype(np.float32).ravel())
        say("made", sum(h.count for h in self.heaps.values()), "corner points")

    # ground ---------------------------------------------------------------------------------------------------------------

    def ground(self, step=6.5, deep=720.0):
        """The plates: earth under the paving, then layers of rock, narrower the deeper, all of it broken."""
        low, high = self.view.box
        f = Field((*low, -deep), (*high, 14), step)
        x, y, z = (f.low[i] + f.step * np.arange(f.size[i]) for i in range(3))
        flat = np.stack(np.meshgrid(x, y, indexing="ij"), -1)
        whole = self.plan.inside(flat)
        cracked = np.minimum(whole, self.crack(flat, 6.2) - 3.0)
        hole, size = self.plan.hole
        # AT THE HOLE THE FLOOR IS THIN and hangs over, so that nothing stands between the camera and the city.
        thin = 1 + 3.2 * smooth(330, 60, (np.hypot(*np.moveaxis((flat - hole) / size, -1, 0)) - 1) * size.min())
        swell = 2.2 * noise(np.c_[flat.reshape(-1, 2), np.zeros(flat.size // 2)], 210, 5).reshape(whole.shape)
        d = np.empty(f.size, np.float32)
        for k, high_ in enumerate(z):
            down = -high_
            back = 14.0 if 26 < down < 95 else -3.0 if down <= 26 else 30 * ((down - 95) / 100) ** 1.45
            here = back * (thin if down > 26 else 1) - (cracked if down < 150 else whole)
            some = np.nonzero(np.abs(here) < 95)
            p = np.c_[flat[some], np.full(len(some[0]), high_)]
            if len(p):
                if down > 95:
                    layer = np.floor((down - 95) / 52 + 0.8 * noise(p * (1, 1, 0), 330, 8))
                    here[some] += 30 * noise(np.c_[p[:, :2], layer * 911], 210, 9) + 11 * noise(np.c_[p[:, :2], layer * 397], 60, 10)
                    here[some] += 21 * shards(p * (1, 1, 0.8), 88, 11)[0] + 8 * shards(p, 30, 12)[0]
                else:
                    rough = np.clip((self.crack(p) + 10) / 60, 0.25, 1)
                    here[some] += rough * (7 * noise(p, 44, 13) + 6 * shards(p, 26, 14)[0] + 4 * noise(p, 13, 15))
            d[:, :, k] = np.maximum(here, high_ + 5.5 - swell)
        f.d = np.clip(d, -9, 9).astype(np.float32)
        corners, faces = kit.quads_of(f)
        top = corners[:, 2] > -14
        corners[top, 2] += (1.1 * noise(corners[top], 26, 16) + 0.8 * noise(corners[top], 9, 17))
        fast_mesh("earth", corners, faces, self.materials.get("earth") or self.materials["*"], 38, tone=np.full(len(corners), 0.5), void=self.void(corners))
        say("ground", len(faces) * 2, "triangles")

    def settled(self, middle):
        """How far the stones at a torn edge have sunk and which way they lean: outward."""
        e = 12.0
        at = self.plan.inside(middle)
        slope = np.stack([self.plan.inside(middle + e * u) - self.plan.inside(middle - e * u) for u in np.eye(2)], 1) / (2 * e)
        near = np.clip(1 - at / 48, 0, 1) ** 1.6 * self.rng.random(len(middle))
        dip = np.maximum(0, noise(np.c_[middle, np.zeros(len(middle))], 230, 21) - 0.25) * 9
        # SOME STONES HAVE SUNK and some have tipped, more of them where the ground is soft; beside a crack all lean into it.
        soft = 0.5 + 0.5 * noise(np.c_[middle, np.zeros(len(middle))], 130, 22)
        sunk = (self.rng.random(len(middle)) < 0.05 + 0.22 * soft) * self.rng.uniform(1.2, 4.2, len(middle))
        tipped = (self.rng.random(len(middle)) < 0.05 + 0.20 * soft)[:, None] * self.rng.normal(0, 0.13, (len(middle), 2))
        beside = np.clip(1 - self.crack(middle) / 34, 0, 1) * self.rng.uniform(0.3, 1, len(middle))
        into = np.stack([self.crack(middle + e * u) - self.crack(middle - e * u) for u in np.eye(2)], 1) / (2 * e)
        return 7 * near + dip + sunk + 5.0 * beside, slope * near[:, None] * 0.50 + tipped + into * beside[:, None] * 0.26

    def paving(self):
        plan, view, rng = self.plan, self.view, self.rng
        square_at, square_far = plan.square
        chapel = plan.houses[0]
        kernel = np.ones(31) / 31
        padded = np.vstack((plan.way[:1] - (plan.way[1] - plan.way[0]) * np.arange(15, 0, -1)[:, None], plan.way,
                            plan.way[-1:] + (plan.way[-1] - plan.way[-2]) * np.arange(1, 16)[:, None]))
        line = np.stack([np.convolve(padded[:, k], kernel, "valid") for k in (0, 1)], 1)
        along = np.gradient(line, axis=0)
        along /= np.linalg.norm(along, axis=1, keepdims=True)
        aside = np.stack((-along[:, 1], along[:, 0]), 1)
        at = np.arange(len(line)) * 20.0

        def on_way(q):
            here = np.stack([np.interp(q[:, 1], at, line[:, k]) for k in (0, 1)], 1)
            side = np.stack([np.interp(q[:, 1], at, aside[:, k]) for k in (0, 1)], 1)
            return here + q[:, :1] * side

        def gone(p, more=0.0):
            # WHERE THE PAVING IS MISSING: whole patches, not single stones, and more of them near the torn edge.
            flat = np.c_[p, np.zeros(len(p))]
            return noise(flat, 290, 41) + 0.45 * noise(flat, 85, 42) + 0.25 * rng.random(len(p)) + more * np.clip(1 - plan.inside(p) / 160, 0, 1) > 0.72

        def lies(p):
            """A stone is there when the ground holds it, and at the edge some still hang half over."""
            return (plan.inside(p) > np.where(rng.random(len(p)) < 0.45, -7, 5)) & (self.crack(p) > 1.5)

        def in_houses(p, more=0.0):
            return np.any([h.far(p) < more for h in plan.houses], axis=0)

        near = np.nonzero(view.near(line, 700))[0]
        span = (at[near[0]], at[near[-1]]) if len(near) else (0, 1)

        def street(p):
            wide = 335 + 45 * noise(np.c_[p, np.zeros(len(p))], 340, 43)
            return (view.near(p, 60) & lies(p) & (np.linalg.norm(p - square_at, axis=1) > square_far) & (planning.to_line(p, line)[0] < wide)
                    & ~in_houses(p, 8) & ~gone(p, 0.35))

        cells = parts.rows(rng, (-430, 430), span)
        parts.paving(self.heap("sett"), "paving stone", rng, cells, on_way, street, drop=self.settled)
        # A ROW OF LONG PALE STONES on each side of the street, broken off here and there.
        for u in (-215.0, 215.0):
            cuts = span[0] + np.cumsum(rng.uniform(24, 56, int((span[1] - span[0]) / 24) + 1))
            kerb = np.stack((np.full(len(cuts) - 1, u - 9.5), np.full(len(cuts) - 1, u + 9.5), cuts[:-1], cuts[1:]), 1)
            parts.paving(self.heap("flag"), "kerb stone", rng, kerb, on_way, lambda p: street(p) & (noise(np.c_[p, p[:, :1] * 0], 150, 44) < 0.35), dome=4.2, lean=0.03,
                         drop=self.settled, square=7, tone=lambda r, c: r.uniform(0.6, 1.0, len(c)))
        # THE SQUARE is laid in rings round its fountain, with three wider rings of pale stone.
        def on_square(q):
            return square_at + q[:, 1:] * np.stack((np.cos(q[:, 0]), np.sin(q[:, 0])), 1)

        def disc(p):
            return view.near(p, 60) & lies(p) & ~in_houses(p, 8) & ~gone(p, 0.35)

        ring, r = [], 215.0
        while r < square_far:
            pale = any(abs(r - x) < 9 for x in (225, 470, 710))
            high = 21.0 if pale else rng.uniform(10, 15)
            wide = rng.uniform(25, 48, 700) if pale else rng.uniform(10, 24, 700)
            turn = np.cumsum(wide) / (r + high / 2)
            turn = np.r_[0, turn[turn < 2 * np.pi - 20 / r], 2 * np.pi] + rng.uniform(0, 6.28)
            ring.append((pale, np.stack((turn[:-1], turn[1:], np.full(len(turn) - 1, r), np.full(len(turn) - 1, r + high)), 1)))
            r += high
        for pale, heap, name in ((False, "sett", "paving stone"), (True, "flag", "ring stone")):
            cells = np.vstack([c for p, c in ring if p == pale])
            self.round_paving(heap, name, cells, on_square, disc, pale)
        # THE CHAPEL AND THE HOUSES have flat slabs, light and dark in turn in the chapel.
        for house in plan.houses:
            if not view.near(house.middle, house.reach + 100):
                continue
            hx, hy = house.half
            size = 62.0 if house is chapel else 34.0
            nx, ny = int(2 * hx / size), int(2 * hy / size)
            i, j = (a.ravel() for a in np.meshgrid(np.arange(nx), np.arange(ny), indexing="ij"))
            cells = np.stack((i * 2 * hx / nx - hx, (i + 1) * 2 * hx / nx - hx, j * 2 * hy / ny - hy, (j + 1) * 2 * hy / ny - hy), 1)
            dark = ((i + j) % 2).astype(float)
            # Some slabs have broken into two or four.
            cells, dark = split(rng, cells, dark, 0.46 if house is chapel else 0.2)
            pick = {tuple(c): v for c, v in zip(cells.round(3).tolist(), dark, strict=True)}

            def tone(r, c, pick=pick, house=house):
                own = np.array([pick[tuple(x)] for x in c.round(3).tolist()])
                return (0.85 - 0.70 * own if house is chapel else 0.35) + r.uniform(-0.15, 0.15, len(c))

            parts.paving(self.heap("flag"), "slab", rng, cells, house.world, lambda p, h=house: view.near(p, 60) & lies(p) & ~gone(p, 0.5), joint=0.9, dome=1.5,
                         around=20, lean=0.022, shake=1.2, square=14, tone=tone, drop=self.settled)
        say("paving", sum(self.heap(h).pieces[n] for h, n in (("sett", "paving stone"), ("flag", "slab"), ("flag", "kerb stone"), ("flag", "ring stone"))), "stones")

    def round_paving(self, heap, name, cells, world, keep, pale):
        """Paving in rings: the cells' first two numbers are angles, so their jitter has to be far smaller than for lengths."""
        # The angles are stretched to centimetres at the ring's own middle, and pressed back when the stone is placed.
        by = (cells[:, 2] + cells[:, 3]) / 2
        for r in np.unique(by.round(1)):
            here = np.abs(by - r) < 0.06
            c = cells[here].copy()
            c[:, :2] *= r
            parts.paving(self.heap(heap), name, self.rng, c, lambda q, r=r: world(np.c_[q[:, 0] / r, q[:, 1]]), keep, drop=self.settled, dome=3.4 if pale else 2.2,
                         square=7 if pale else 4.5, tone=(lambda g, x: g.uniform(0.6, 1.0, len(x))) if pale else None)

    def litter(self):
        """Gravel, broken stones, dry grass and leaves: thick in the corners and along walls, thin where people walk."""
        plan, view, rng = self.plan, self.view, self.rng
        low, high = view.box
        p = rng.uniform(low, high, (52000, 2))
        inside = plan.inside(p)
        flat = np.c_[p, np.zeros(len(p))]
        wall = np.min([np.abs(h.far(p)) for h in plan.houses], axis=0)
        way = plan.from_way(p)
        clump = noise(flat, 180, 51) + 0.5 * noise(flat, 60, 52)
        likely = 0.15 + 0.9 * np.exp(-wall / 70) + 0.35 * np.clip(way / 400, 0, 1) + 0.5 * clump
        there = (inside > 3) & (rng.random(len(p)) < likely * 0.55)
        q = p[there]
        size = np.clip(1.3 * (rng.random(len(q)) + 1e-3) ** (-1 / 2.4), 1.3, 9)
        parts.rocks(self.heap("rubble"), "gravel", rng, np.c_[q, -1.0 + size * 0.25], size, 2, 0.7, 7)
        self.stones_at(q[size > 6.5][:600] + 4, 5, 13)
        # GRASS stands where nobody walks and no stone covers the earth.
        want = (inside > 8) & (rng.random(len(p)) < 0.30 * np.clip(clump * 1.9 + 0.85 * np.exp(-wall / 60) + 0.55 * np.clip((way - 210) / 200, 0, 1) - 0.50, 0, 1.2))
        want &= ~np.any([(h.far(p) < 25) & (not h.low) for h in plan.houses], axis=0)
        parts.grass(self.heap("grass"), rng, np.c_[p[want], np.full(want.sum(), -4.0)], rng.uniform(9, 27, want.sum()), 20, 11)
        leaf = (inside > 3) & (plan.houses[0].far(p) > 0) & (rng.random(len(p)) < 0.10 * np.clip(0.2 + clump + 1.2 * np.exp(-wall / 90), 0, 1.5))
        q = p[leaf]
        n = len(q)
        turn = turns(rng.normal(0, 0.45, n), rng.normal(0, 0.45, n), rng.uniform(0, 6.28, n))
        parts.blocks(self.heap("grass"), "leaf", rng, np.c_[q, rng.uniform(1.2, 3.4, n)], np.c_[rng.uniform(1.6, 3.6, n), rng.uniform(1.0, 2.2, n), np.full(n, 0.12)], turn, 0.05, 0, 2,
                     tone=rng.uniform(0, 0.75, n))
        say("litter", int(there.sum()), "stones", int(want.sum()), "tufts", n, "leaves")

    def stones_at(self, p, small, large, k=4):
        rng = self.rng
        if len(p):
            size = np.clip(small * (rng.random(len(p)) + 0.02) ** (-1 / 2.0), small, large)
            p = np.asarray(p, float)
            there = self.view.near(p, 80) & (self.plan.inside(p) > 4)
            parts.rocks(self.heap("rubble"), "broken stone", rng, np.c_[p, size * 0.22][there], size[there], k)

    # houses ---------------------------------------------------------------------------------------------------------------

    def houses(self):
        for house in self.plan.houses[1:]:
            if self.view.near(house.middle, house.reach + 250):
                self.house(house)
        if self.view.near(self.plan.houses[0].middle, 1100):
            self.chapel(self.plan.houses[0])
        say("houses")

    def house(self, house):
        rng = np.random.default_rng(house.seed)
        stones, core = self.heap("wall"), self.heap("core")
        hx, hy = house.half
        corners = {k: house.world(np.array(v) * house.half) for k, v in {"a": (-1, -1), "b": (1, -1), "c": (1, 1), "d": (-1, 1)}.items()}
        ridge = EAVES + hy * 0.86
        # WHERE IT HAS FALLEN IN: round one corner, and everywhere for a low ruin.
        fallen = np.array((rng.choice((-1, 1)), rng.choice((-1, 1)))) * house.half * rng.uniform(0.8, 1.0)
        reach = rng.uniform(150, 300)

        def height(p, gable=0.0):
            """Not between 0.9 and 2.5 metres, except in the short steep line where a wall breaks off."""
            flat = np.c_[p, np.zeros(len(p))]
            stump = 46 + 32 * noise(flat, 95, house.seed % 97) + 14 * noise(flat, 30, 6)
            if house.low:
                return np.clip(stump, 14, 84)
            q = house.own(p)
            from_hole = np.linalg.norm(q - fallen, axis=1) - reach + 60 * noise(flat, 90, 8)
            # The walls end under the slates, so that no stone of them looks through the roof.
            full = EAVES - 34 + gable * np.clip(1 - np.abs(q[:, 1]) / hy, 0, 1) * (ridge - EAVES)
            return np.where(from_hole > 0, np.minimum(full, 262 + 3.4 * from_hole), np.clip(stump, 14, 84))

        door = planning.door_of(house)
        sides = (("a", "b", 0, self.openings(rng, 2 * hx, hx + door)), ("b", "c", 1, self.openings(rng, 2 * hy, None)), ("c", "d", 0, self.openings(rng, 2 * hx, None)),
                 ("d", "a", 1, self.openings(rng, 2 * hy, None)))
        for first, last, gable, holes in sides:
            a, b = corners[first], corners[last]
            way = (b - a) / np.linalg.norm(b - a)

            def along(u, a=a, way=way, gable=gable):
                u = np.asarray(u, float)
                return height(a + u.reshape(-1, 1) * way, gable).reshape(u.shape)

            keep = self.held
            parts.wall(stones, core, rng, a, b, 46, along, holes, keep=keep, rubble=self.heap("rubble"))
            for hole in holes:
                if self.held(np.r_[a + way * (hole.left + hole.right) / 2, 0][None])[0]:
                    parts.frame_stones(stones, rng, a, way, hole, 46, along)
                    self.fill(rng, a, way, hole, along, house.low)
            if not house.low:
                self.plaster(rng, a, way, np.linalg.norm(b - a), along, holes)
        # QUOINS: large pale stones up each corner, in turn long and short.
        for key, (sx, sy) in {"a": (-1, -1), "b": (1, -1), "c": (1, 1), "d": (-1, 1)}.items():
            z, k, top = -12.0, 0, float(height(corners[key][None])[0])
            while z < top - 12:
                h = rng.uniform(17, 26)
                half = np.array(((23, 15), (15, 23))[k % 2]) * rng.uniform(0.88, 1.1)
                at = house.world(np.array((sx * (hx + 24 - half[0]), sy * (hy + 24 - half[1]))))
                if self.held(np.r_[at, 0][None])[0]:
                    parts.blocks(stones, "corner stone", rng, (*at, z + h / 2), (*half, h / 2 - 0.7), turns(*np.zeros((2, 1)), np.array([house.angle + rng.normal(0, 0.01)])), 3, 1.6,
                                 tone=rng.uniform(0.6, 1.0))
                z, k = z + h, k + 1
        self.fallen_stones(rng, house, fallen, reach, height)
        if not house.low:
            self.roof(rng, house, fallen, reach, ridge)

    def openings(self, rng, long, door):
        """A door where the plan says, and windows between corner and corner with room between them."""
        out = [] if door is None else [Opening(door - 57, door + 57, -20, 206)]
        for u in np.arange(115, long - 100, rng.uniform(165, 215)):
            u = u + rng.uniform(-18, 18)
            if all(abs(u - (o.left + o.right) / 2) > 128 for o in out) and rng.random() < 0.8 and u < long - 95:
                out.append(Opening(u - 37, u + 37, 98, 196))
        return sorted(out, key=lambda o: o.left)

    def fill(self, rng, a, way, hole, height, low):
        """What hangs in a door or window: a door half open or fallen, shutters, one of them loose."""
        if low:
            return
        wood, iron = self.heap("wood"), self.heap("iron")
        angle = np.arctan2(way[1], way[0])
        side = np.array((-way[1], way[0]))
        wide, high = hole.right - hole.left, hole.high - hole.low
        if float(height(np.array((hole.left + hole.right) / 2.0))) < hole.high:
            return
        if hole.low < 0:
            swing = rng.uniform(0.5, 1.9)
            turn = turns(np.zeros(1), np.zeros(1), np.array([angle + swing]))[0]
            hinge = np.r_[a + way * (hole.left + 3), 0]
            parts.planks(wood, "door plank", rng, hinge + turn @ (wide / 2, 3, 103), (wide / 2 - 2, 2.4, 99), turn, 6, 0, 0.7, 0.05)
            for z in (45, 160):
                parts.blocks(wood, "door bar", rng, hinge + turn @ (wide / 2, -1.2, z), (wide / 2 - 5, 1.8, 7), turn[None], 0.7, 0.4)
                parts.blocks(iron, "hinge", rng, hinge + turn @ (wide * 0.36, -3.6, z), (wide * 0.32, 0.5, 2.2), turn[None], 0.3, 0.1)
            step = a + way * (hole.left + hole.right) / 2 - side * 46
            parts.blocks(self.heap("flag"), "door step", rng, (*step, 2), (68, 24, 9), turns(*np.zeros((2, 1)), np.array([angle + rng.normal(0, 0.03)])), 3, 2.2, tone=0.9)
            return
        for s in (-1, 1):
            if rng.random() < 0.25:
                continue
            swing = s * (np.pi - rng.uniform(0.05, 0.6)) if rng.random() < 0.7 else s * rng.uniform(0.3, 1.2)
            roll = rng.normal(0, 0.03) if rng.random() < 0.75 else rng.uniform(0.15, 0.4)
            hinge = np.r_[a + way * (hole.left if s < 0 else hole.right) - side * 25, (hole.low + hole.high) / 2]
            turn = turns(np.zeros(1), np.zeros(1), np.array([angle + (0 if s < 0 else np.pi) + swing * (1 if s < 0 else 1)]))[0] @ turns(np.zeros(1), np.array([roll]), np.zeros(1))[0]
            parts.planks(wood, "shutter plank", rng, hinge + turn @ (wide / 4, 0, 0), (wide / 4 - 1, 1.6, high / 2 - 1), turn, 3, 0, 0.6, 0.08)
            for z in (-0.3, 0.3):
                parts.blocks(wood, "shutter bar", rng, hinge + turn @ (wide / 4, -2.6, z * high), (wide / 4 - 2, 1.1, 3.4), turn[None], 0.5, 0.3)

    def plaster(self, rng, a, way, long, height, holes):
        """What is left of the plaster on the outside: large pale patches with broken edges, none low down where the wet has taken it."""
        step = 5.0
        u, z = np.meshgrid(np.arange(-6, long + 6, step), np.arange(6, EAVES + 2, step), indexing="ij")
        side = np.array((-way[1], way[0]))
        shift = rng.uniform(0, 1e4, 3)
        flat = np.stack((u, z, 0 * u), -1).reshape(-1, 3) + shift
        left = noise(flat, 130, 61) + 0.42 * noise(flat, 38, 62) + 0.18 * noise(flat, 12, 63) + 0.55 * smooth(20, 190, z.ravel()) - 0.36 > 0
        top = height(u.ravel())
        left &= z.ravel() < top - 14
        for hole in holes:
            left &= ~hole.holds(u.ravel(), z.ravel(), 13)
        bulge = 1.3 * noise(flat, 46, 64) + 0.5 * noise(flat, 11, 65)
        p = np.c_[a + u.reshape(-1, 1) * way - side * (26.8 + bulge[:, None]), z.ravel()]
        left &= self.held(np.c_[p[:, :2], p[:, 2] * 0])
        n, m = u.shape
        i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
        faces = np.stack((i, i + m, i + m + 1, i + 1), 1)
        faces = faces[left[faces].all(1)]
        if len(faces):
            # Its broken edge shows how thick it is: a second layer of points against the wall.
            back = p + np.r_[side, 0] * 3.4
            edges = border_edges(faces)
            rim = np.array([(x, y, y + len(p), x + len(p)) for x, y in edges]) if len(edges) else np.zeros((0, 4), int)
            self.heap("plaster").add("plaster", np.vstack((p, back)), np.vstack((faces, rim)), rng.uniform(0.3, 0.9))

    def fallen_stones(self, rng, house, fallen, reach, height):
        """The stones that are missing in the walls lie below them."""
        hx, hy = house.half
        t = rng.uniform(0, 4, 1900 if house.low else 1500)
        edge = np.where(t[:, None] < 1, np.c_[2 * t - 1, -np.ones_like(t)], np.where(t[:, None] < 2, np.c_[np.ones_like(t), 2 * (t - 1) - 1], np.where(t[:, None] < 3, np.c_[2 * (t - 2) - 1, np.ones_like(t)], np.c_[-np.ones_like(t), 2 * (t - 3) - 1])))
        spots = edge * house.half + rng.normal(0, 52, (len(t), 2)) * (1 + 0.7 * rng.random((len(t), 1)))
        missing = height(house.world(edge * house.half)) < 90
        heap = 0.5 + 0.5 * noise(np.c_[spots, spots[:, :1] * 0], 110, 9)
        there = missing & (rng.random(len(t)) < (0.55 if house.low else 0.95) * heap) & (self.plan.from_way(house.world(spots)) > 185)
        p = house.world(spots[there])
        good = self.plan.inside(p) > 6
        p, n = p[good], int(good.sum())
        if not n:
            return
        whole = rng.random(n) < 0.42
        pile = np.clip(38 * (heap[there][good] - 0.45), 0, 26) * rng.random(n)
        half = np.c_[rng.uniform(7, 17, n), rng.uniform(5.5, 10, n), rng.uniform(5.5, 9, n)]
        turn = turns(rng.normal(0, 0.5, n), rng.normal(0, 0.4, n), rng.uniform(0, 6.28, n))
        parts.blocks(self.heap("wall"), "fallen wall stone", rng, np.c_[p, half[:, 2] * 0.55 + pile][whole], half[whole], turn[whole], 3.5, 2.6)
        size = rng.uniform(3.5, 11, n)
        parts.rocks(self.heap("rubble"), "broken stone", rng, np.c_[p, size * 0.3 + pile * 0.7][~whole], size[~whole])
        around = np.repeat(p, 5, 0) + rng.normal(0, 26, (5 * n, 2))
        around = around[self.plan.inside(around) > 4]
        size = np.clip(1.6 * (rng.random(len(around)) + 1e-3) ** (-1 / 2), 1.6, 7)
        parts.rocks(self.heap("rubble"), "gravel", rng, np.c_[around, size * 0.3], size, 2, 0.7, 7)

    def roof(self, rng, house, fallen, reach, ridge):
        """Rafters, battens and slates; the slates are gone where the walls have fallen, where the arm lies, and in patches."""
        hx, hy = house.half
        wood, slates = self.heap("wood"), self.heap("slate")
        over = 34.0
        slope = np.arctan2(ridge - EAVES, hy)
        long = (hy + over) / np.cos(slope)

        def place(u, s, side, lift=0.0):
            """A place on the roof: `u` along the ridge, `s` down from it, on the front (-1) or the back (1)."""
            u, s = np.broadcast_arrays(np.asarray(u, float), np.asarray(s, float))
            q = house.world(np.stack((u, side * (s * np.cos(slope) + lift * np.sin(slope))), -1).reshape(-1, 2))
            sag = 9 * (1 - (u.ravel() / hx) ** 2)
            return np.c_[q, ridge - (s * np.sin(slope)).ravel() + lift * np.cos(slope) - sag * 0.8]

        def left(p, more=0.0):
            q = house.own(p[:, :2])
            bare = np.linalg.norm(q - fallen, axis=1) - reach * 1.12 + 70 * noise(np.c_[q, q[:, :1] * 0], 95, 71)
            patch = noise(np.c_[q, q[:, :1] * 0 + house.seed % 991], 150, 72) + 0.35 * noise(np.c_[q, q[:, :1] * 0], 42, 73)
            arm = self.grown.at(p)
            return (bare > -more) & (patch < 0.12 + 0.62 * house.whole + more / 260) & (arm > 14 - more * 0.12) & (self.plan.inside(p) > -95)

        turn_of = {side: turns(np.zeros(1), np.zeros(1), np.array([house.angle]))[0] @ turns(np.array([-side * slope]), np.zeros(1), np.zeros(1))[0] for side in (-1, 1)}
        for side in (-1, 1):
            turn = turn_of[side]
            for u in np.arange(-hx - 8, hx + 9, 58.0):
                u += rng.normal(0, 4)
                a, b = place(u, 4, side, -9)[0], place(u, long - rng.uniform(0, 14), side, -9)[0]
                middle = (a + b)[None] / 2
                if left(middle, 150)[0] or rng.random() < 0.3:
                    if not left(middle, 40)[0] and rng.random() < 0.6:
                        b = a + (b - a) * rng.uniform(0.25, 0.8)
                    if self.plan.inside(middle)[0] > -120:
                        parts.beam(wood, rng, a, b, 11, 13, "rafter")
            for s in np.arange(16, long, 25.0):
                cuts = np.arange(-hx - 26, hx + 26, 116.0)
                u = cuts + 58
                p = place(u, s, side, -1.4)
                there = left(p, 62) & (rng.random(len(p)) < 0.94)
                n = int(there.sum())
                if n:
                    wag = turns(np.zeros(n), rng.normal(0, 0.012, n), rng.normal(0, 0.02, n))
                    parts.blocks(wood, "batten", rng, p[there], (59, 2.2, 1.5), turn[None] @ wag, 0.4, 0.5, 4)
            # THE SLATES lie in rows, each over the joint of the two below it.
            row = 0
            for s in np.arange(long - 4, 6, -21.0):
                wide = rng.uniform(19, 31, int(2 * hx / 19) + 6)
                u = -hx - 30 + np.cumsum(wide) - wide / 2 - (row % 2) * 11
                good = u < hx + 30
                u, wide = u[good], wide[good]
                n = len(u)
                p = place(u, s + rng.normal(0, 1.4, n), side, 1.6 + 1.1 * rng.random(n))
                there = left(p) & (rng.random(n) > 0.035)
                m = int(there.sum())
                if m:
                    slip = rng.random(m) < 0.05
                    wag = turns(np.full(m, side * 0.055) + rng.normal(0, 0.018, m), rng.normal(0, 0.014, m), rng.normal(0, 0.03, m) + slip * rng.normal(0, 0.35, m))
                    parts.blocks(slates, "slate", rng, p[there], np.c_[wide[there] / 2 - 0.35, np.full(m, 17.0), rng.uniform(0.75, 1.15, m)], turn[None] @ wag, 0.5, 0.55, 4)
                row += 1
        u = np.arange(-hx - 20, hx + 22, 37.0)
        p = place(u, 0, 1, 3.5)
        there = left(p) & (rng.random(len(p)) > 0.08)
        n = int(there.sum())
        for lean in (-1, 1):
            if n:
                parts.blocks(slates, "ridge tile", rng, p[there] + np.c_[np.outer(np.full(n, lean * 8.5), turn_of[1][:2, 1] / np.cos(slope)), np.zeros(n)], (19.5, 11.5, 1.7),
                             turns(np.zeros(n), np.zeros(n), np.full(n, house.angle)) @ turns(np.full(n, -lean * slope * 0.9), rng.normal(0, 0.02, n), np.zeros(n)), 1, 0.7, tone=rng.uniform(0.5, 1, n))
        # WHAT FELL lies inside and before the house: slates in heaps, and ends of rafters.
        q = fallen + rng.normal(0, reach * 0.42, (420, 2))
        p = house.world(q)
        there = (self.plan.inside(p) > 6) & (self.plan.from_way(p) > 190)
        p, n = p[there], int(there.sum())
        parts.blocks(slates, "fallen slate", rng, np.c_[p, rng.uniform(1.5, 15, n) * np.exp(-np.linalg.norm(q[there] - fallen, axis=1) / reach)+1.5], np.c_[rng.uniform(7, 15, n), rng.uniform(8, 17, n), np.full(n, 0.9)],
                     turns(rng.normal(0, 0.28, n), rng.normal(0, 0.28, n), rng.uniform(0, 6.28, n)), 0.5, 1.2)
        for _ in range(5):
            at, angle = house.world(fallen * rng.uniform(0.3, 0.9) + rng.normal(0, 60, 2)), rng.uniform(0, 6.28)
            tip = at + rng.uniform(110, 210) * np.array((np.cos(angle), np.sin(angle)))
            if (self.plan.inside(np.array((at, tip))) > 5).all() and self.plan.from_way(np.array((at, tip))).min() > 190:
                parts.beam(wood, rng, (*at, 7), (*tip, rng.uniform(7, 42)), 11, 13, "fallen rafter")

    # the chapel -------------------------------------------------------------------------------------------------------------

    def chapel(self, house):
        """Half of a chapel: the wall to the left with tall windows still stands, the one to the right is gone with the ground under it."""
        rng = np.random.default_rng(house.seed)
        hx, hy = house.half
        stones, core = self.heap("wall"), self.heap("core")
        turn = turns(*np.zeros((2, 1)), np.array([house.angle]))

        def line(name, a, b, height, holes):
            a, b = house.world(np.array(a, float)), house.world(np.array(b, float))
            way = (b - a) / np.linalg.norm(b - a)
            parts.wall(stones, core, rng, a, b, 74, height, holes, (18, 29), (24, 62), self.held, name=name, rubble=self.heap("rubble"))
            for hole in holes:
                if self.held(np.r_[a + way * (hole.left + hole.right) / 2, 0][None])[0]:
                    parts.frame_stones(stones, rng, a, way, hole, 74, height)
            return a, way

        def tall(u):
            u = np.asarray(u, float)
            flat = np.stack((u, 0 * u, 0 * u), -1)
            # It stands only beside the hole and behind it. Towards the camera it breaks off in one steep line: there it would hide the floor.
            low = np.clip(44 + 26 * noise(flat, 80, 7) + 12 * noise(flat, 25, 7), 14, 85)
            full = 455 + 55 * noise(flat, 150, 5) + 25 * noise(flat, 40, 6)
            start = 1.36 * hy - 330 + 26 * noise(flat + 9, 60, 8)
            return np.where((u > start) & (u < 2 * hy * 0.93), np.minimum(full, 150 + 2.6 * (u - start)), low)

        def stump(u):
            u = np.asarray(u, float)
            flat = np.stack((u, 0 * u + 50, 0 * u), -1)
            return np.clip(44 + 30 * noise(flat, 110, 8) + 14 * noise(flat, 36, 9), 12, 85)

        windows = [Opening(u - 58, u + 58, 135, 285, 105) for u in np.arange(250, 2 * hy - 200, 330)]
        # From the far end to the near one, so that its outer side looks to the left.
        line("chapel wall stone", (-hx, hy), (-hx, -hy), lambda u: tall(2 * hy - np.asarray(u, float)), windows)
        line("chapel wall stone", (-hx, -hy), (hx, -hy), stump, [Opening(hx - 170, hx + 170, -20, 300)])
        line("chapel wall stone", (hx, -hy), (hx, hy), stump, [])
        line("chapel wall stone", (hx, hy), (-hx, hy), stump, [])
        for u in np.arange(85, 2 * hy, 330):
            if 2 * hy - u < 1.36 * hy - 240:
                continue
            for z, deep in ((55, 62), (165, 50), (270, 38)):
                at = house.world(np.array((-hx - 36 - deep / 2, hy - u)))
                if self.held(np.r_[at, 0][None], 30)[0]:
                    parts.blocks(stones, "buttress stone", rng, (*at, z), (deep, 34, 55), turn, 4, 3, 6)
        # TWO ROWS OF COLUMNS, all broken off below 0.9 metres: a whole one would hide floor on which an enemy can stand.
        for row, x in (("left", -0.52 * hx), ("right", 0.40 * hx)):
            for y in np.arange(-0.86 * hy, hy, 330):
                at = house.world(np.array((x, y)))
                if self.plan.inside(at) < 40 or np.hypot(*((at - self.plan.hole[0]) / (self.plan.hole[1] + 70))) < 1:
                    continue
                self.column(rng, at, house.angle, rng.uniform(26, 84))
                if row == "right":
                    for _ in range(3):
                        lie = at + rng.normal(0, 95, 2)
                        if self.plan.inside(lie) > 45 and abs(house.own(lie[None])[0, 0]) > 190:
                            roll = turns(np.array([np.pi / 2]), np.zeros(1), np.array([rng.uniform(0, 6.28)]))[0]
                            self.drum(rng, np.r_[lie, 27], roll, rng.uniform(24, 44))
        # BROKEN BENCHES pushed aside to the walls.
        for _ in range(16):
            at = np.array((rng.choice((-1, 1)) * rng.uniform(0.62, 0.86) * hx, rng.uniform(-0.85, 0.3) * hy))
            p = house.world(at)
            if self.plan.inside(p) > 60:
                self.bench(rng, p, house.angle + rng.normal(0, 0.7), rng.random() < 0.5)

        # ONE COLUMN LIES AS IT FELL, its drums in a line, the gaps wider the farther they rolled.
        at, along = np.array((0.26 * hx, -0.70 * hy)), 0.0
        for k in range(6):
            high = rng.uniform(33, 44)
            along += high
            lie = house.world(at + (0.55 * along + rng.normal(0, 3), 0.84 * along))
            if self.plan.inside(lie) > 40:
                roll = turns(np.array([np.pi / 2]), np.zeros(1), np.array([house.angle - 0.58 + rng.normal(0, 0.06 + 0.03 * k)]))[0]
                self.drum(rng, np.r_[lie, 28], roll, high)
            along += high + rng.uniform(3, 7 + 5 * k)

    def column_near(self, own, room=78.0):
        """Whether one of the chapel's columns stands near a place, in the chapel's own directions."""
        hx, hy = self.plan.houses[0].half
        return any(np.hypot(own[0] - x, own[1] - y) < room for x in (-0.52 * hx, 0.40 * hx) for y in np.arange(-0.86 * hy, hy, 330))

    def drum(self, rng, place, turn, high, r=29.0, broken=False):
        t = np.linspace(-1, 1, 5)
        a = np.arange(48) * 2 * np.pi / 48
        flute = 1 - 0.06 * np.abs(np.sin(a * 6)) ** 0.6
        rim = [(1.0, -high), (r - 2.5, -high)] + [(r, x * (high - 2)) for x in t] + [(share * (r - 2.5), high) for share in (1.0, 0.8, 0.6, 0.4, 0.2, 0.04)]
        p = np.array([(q * flute[k] * np.cos(a[k]), q * flute[k] * np.sin(a[k]), z) for q, z in rim for k in range(48)])
        p += (np.clip(noise(p + rng.uniform(0, 1e4, 3), 17, 3) - 0.1, 0, 1) * -5.0 + noise(p, 7, 4) * 0.5)[:, None] * p * (1, 1, 0.4) / np.maximum(np.linalg.norm(p, axis=1, keepdims=True), 1)
        if broken:
            # Where it broke off the stone is a rough slope with ledges, no even cut.
            q = np.c_[p[:, :2], 0 * p[:, :1]] + rng.uniform(0, 1e4, 3) * (1, 1, 0)
            slope = rng.normal(0, 0.28, 2)
            drop = 8 + p[:, :2] @ slope + 5 * noise(q, 26, 5) + 3.0 * shards(q, 15, 6)[0] + 1.0 * noise(q, 5, 7)
            p[:, 2] -= np.clip((p[:, 2] / high - 0.1) / 0.9, 0, 1) * np.clip(drop, 0, 0.8 * high)
        faces = [(i * 48 + j, i * 48 + (j + 1) % 48, (i + 1) * 48 + (j + 1) % 48, (i + 1) * 48 + j) for i in range(len(rim) - 1) for j in range(48)]
        self.heap("wall").add("column drum", p @ np.asarray(turn).T + place, np.array(faces), rng.uniform(0.55, 1.0))

    def column(self, rng, at, angle, high):
        flat = turns(*np.zeros((2, 1)), np.array([angle]))
        stones = self.heap("wall")
        parts.blocks(stones, "column foot", rng, (*at, 5), (46, 46, 11), flat, 2.5, 1.5, tone=0.8)
        parts.blocks(stones, "column foot", rng, (*at, 21), (38, 38, 6), flat, 4.5, 1.2, tone=0.9)
        z = 27.0
        while z < high:
            h = rng.uniform(33, 46)
            self.drum(rng, np.r_[at + rng.normal(0, 0.8, 2), z + h], turns(rng.normal(0, 0.006, 1), rng.normal(0, 0.006, 1), rng.uniform(0, 0.1, 1))[0], h, broken=z + 2 * h >= high)
            z += 2 * h

    # things ------------------------------------------------------------------------------------------------------------------

    def things(self):
        for t in self.plan.things:
            if self.view.near(t.place, 250):
                getattr(self, f"make_{t.kind}")(np.random.default_rng(t.seed), t)
        say("things")

    def make_barrel(self, rng, t):
        parts.barrel(self.heap("wood"), self.heap("iron"), rng, (*t.place, 43), turns(rng.normal(0, 0.03, 1), rng.normal(0, 0.03, 1), np.array([t.angle])), rng.uniform(0.86, 1.05))

    def make_barrel_lying(self, rng, t):
        parts.barrel(self.heap("wood"), self.heap("iron"), rng, (*t.place, 29), turns(np.array([np.pi / 2]), np.zeros(1), np.array([t.angle])), rng.uniform(0.86, 1.0))

    def make_crate(self, rng, t):
        size = rng.uniform(22, 32)
        parts.crate(self.heap("wood"), rng, np.array((*t.place, size * 0.84)), t.angle, size)
        if rng.random() < 0.35:
            parts.crate(self.heap("wood"), rng, np.array((*t.place, size * 1.68 + 19)), t.angle + rng.uniform(-0.5, 0.5), 21)

    def make_sack(self, rng, t):
        for k in range(int(rng.integers(1, 4))):
            at = np.array((*t.place, 0.0)) + (*rng.normal(0, 22, 2), 12 + 9 * (k == 2))
            unit, faces = parts.CUBES[12]
            way = unit / np.linalg.norm(unit, axis=1, keepdims=True)
            p = np.sign(way) * np.abs(way) ** 0.8 * (31, 20, 13)
            p += way * (2.4 * noise(p + rng.uniform(0, 1e4, 3), 12, 3) + 1.1 * ridges(p + 40, 8, 5, 2))[:, None]
            p[:, 2] = np.maximum(p[:, 2], -11.5)
            self.heap("sackcloth").add("sack", p @ turns(np.zeros(1), rng.normal(0, 0.12, 1), rng.uniform(0, 6.28, 1))[0].T + at, faces, rng.random())

    def make_jar(self, rng, t):
        s = rng.uniform(0.75, 1.1)
        rim = np.array([(1, 0), (11, 0), (18, 12), (20, 26), (17, 40), (9, 50), (8, 55), (11, 58), (9, 58), (7, 54), (1, 50)]) * s
        parts.lathe(self.heap("rubble"), "jar", rng, rim, (*t.place, 0), turns(rng.normal(0, 0.05, 1), rng.normal(0, 0.05, 1), np.zeros(1)), 22)

    def make_planks(self, rng, t):
        for k in range(int(rng.integers(3, 7))):
            turn = turns(np.zeros(1), rng.normal(0, 0.04, 1), np.array([t.angle + rng.normal(0, 0.22)]))
            parts.blocks(self.heap("wood"), "plank", rng, (*(t.place + rng.normal(0, 13, 2)), 2.0 + 3.1 * k), (rng.uniform(55, 105), rng.uniform(8, 12), 1.6), turn, 0.7, 0.8, 6)

    def make_wheel(self, rng, t):
        parts.wheel(self.heap("wood"), self.heap("iron"), rng, np.array((*t.place, 8.0)), turns(rng.normal(0, 0.10, 1), rng.normal(0, 0.10, 1), np.array([t.angle])), rng.uniform(38, 50))

    def make_post(self, rng, t):
        """A lamp post that has bent; its lamp is out."""
        lean = rng.normal(0, 0.11, 2)
        top = np.array((*(t.place + lean * 260), 262.0))
        parts.beam(self.heap("wood"), rng, (*t.place, -10), top, 13, name="post")
        way = np.array((np.cos(t.angle), np.sin(t.angle), 0))
        parts.beam(self.heap("wood"), rng, top - (0, 0, 16), top - (0, 0, 16) + way * 52, 7, name="post")
        at = top + way * 45 - (0, 0, 42)
        parts.lathe(self.heap("iron"), "lamp", rng, [(1, 16), (6, 15), (11, 11), (9, 10), (9, -9), (11, -10), (1, -12)], at, None, 6)
        parts.tube(self.heap("iron"), "chain", rng, np.array([at + (0, 0, 15), at + (0, 0, 24)]), 0.8, 6)
        self.stones_at(t.place + rng.normal(0, 24, (9, 2)), 6, 14)

    def make_rubble(self, rng, t):
        n = int(rng.integers(14, 34))
        p = t.place + rng.normal(0, 34, (n, 2))
        p = p[self.plan.from_way(p) > 175]
        self.stones_at(p, 6, 21)
        around = t.place + rng.normal(0, 60, (90, 2))
        around = around[(self.plan.inside(around) > 4) & (self.plan.from_way(around) > 120)]
        parts.rocks(self.heap("rubble"), "gravel", rng, np.c_[around, np.ones(len(around))], rng.uniform(1.5, 5, len(around)), 2, 0.7, 7)

    def make_slab(self, rng, t):
        """A large piece of a wall that lies as it fell, its stones still joined."""
        turn = turns(np.array([np.pi / 2 - 0.10]), np.zeros(1), np.array([t.angle]))[0]
        cells = parts.rows(rng, (-75, 75), (-48, 48), (13, 20), (16, 38))
        middle = np.c_[(cells[:, 0] + cells[:, 1]) / 2, np.zeros(len(cells)), (cells[:, 2] + cells[:, 3]) / 2]
        there = np.hypot(middle[:, 0] / 78, middle[:, 2] / 52) + 0.2 * rng.random(len(cells)) < 1
        half = np.c_[(cells[:, 1] - cells[:, 0]) / 2 - 0.9, np.full(len(cells), 13), (cells[:, 3] - cells[:, 2]) / 2 - 0.8]
        n = int(there.sum())
        parts.blocks(self.heap("wall"), "wall stone", rng, np.array((*t.place, 14.0)) + middle[there] @ turn.T, half[there], turn[None] @ turns(*rng.normal(0, 0.02, (3, n))), 3, 2.2)
        self.stones_at(t.place + rng.normal(0, 62, (26, 2)), 4, 15)

    def bench(self, rng, at, angle, over=False):
        turn = turns(np.array([np.pi / 2 * over * 1.05]), np.zeros(1), np.array([angle]))[0]
        base = np.array((*at, 22.0 if over else 0.0))
        for y, z in ((-9, 44), (9, 44)):
            parts.blocks(self.heap("wood"), "bench", rng, base + turn @ (0, y, z), (88, 8.3, 2.4), turn[None], 0.9, 0.8, 6)
        for x in (-70, 70):
            parts.blocks(self.heap("wood"), "bench", rng, base + turn @ (x, 0, 21), (3, 15, 21), turn[None], 0.9, 0.6)
        parts.blocks(self.heap("wood"), "bench", rng, base + turn @ (0, 18, 74), (88, 2.0, 11), turn[None], 0.9, 0.8, 6)

    def make_bench(self, rng, t):
        self.bench(rng, t.place, t.angle, rng.random() < 0.4)

    def make_cart(self, rng, t):
        """A cart that has lost a wheel and lies on its corner, with what it carried."""
        wood, iron = self.heap("wood"), self.heap("iron")
        turn = turns(np.array([0.0]), np.array([0.0]), np.array([t.angle]))[0] @ turns(np.array([0.23]), np.array([-0.05]), np.zeros(1))[0]
        base = np.array((*t.place, 44.0))
        parts.planks(wood, "cart plank", rng, base + turn @ (0, 0, 12), (112, 58, 2.2), turn, 7, 1, 0.9, 0.08)
        for y in (-58, 58):
            parts.planks(wood, "cart plank", rng, base + turn @ (0, y, 32), (112, 2.0, 17), turn, 2, 2, 5, 0.1)
            for x in (-104, -35, 35, 104):
                parts.blocks(wood, "cart post", rng, base + turn @ (x, y * 1.03, 28), (3.2, 2.6, 23), turn[None], 0.7, 0.5)
            parts.blocks(wood, "shaft", rng, base + turn @ (182, y * 0.62, 6), (88, 3.6, 4.0), turn[None] @ turns(np.zeros(1), np.array([0.13]), np.array([0.02])), 1.2, 0.8, 6)
        parts.blocks(wood, "axle", rng, base + turn @ (-18, 0, 2), (6, 74, 6), turn[None], 1.5, 0.8)
        upright = turn @ turns(np.array([np.pi / 2]), np.zeros(1), np.zeros(1))[0]
        parts.wheel(wood, iron, rng, base + turn @ (-18, 72, 2), upright, 52)
        parts.wheel(wood, iron, rng, np.array((*(t.place + (turn @ (-60, -118, 0))[:2]), 8.0)), turns(np.array([0.09]), np.array([0.05]), np.array([1.0])), 52)
        for x, y in ((-70, -18), (-25, 24), (35, -22)):
            if rng.random() < 0.8:
                parts.barrel(wood, iron, rng, base + turn @ (x, y, 48), turn @ turns(np.zeros(1), rng.normal(0, 0.1, 1), rng.uniform(0, 6, 1))[0], 0.74)
        parts.crate(wood, rng, base + turn @ (72, 16, 36), t.angle, 22, (0.23, -0.05))

    def make_stall(self, rng, t):
        """A market stall under a torn cloth."""
        wood = self.heap("wood")
        turn = turns(*np.zeros((2, 1)), np.array([t.angle]))[0]
        base = np.array((*t.place, 0.0))
        legs = {(x, y): 205 - 34 * (y < 0) - rng.uniform(0, 12) for x in (-118, 118) for y in (-78, 78)}
        for (x, y), z in legs.items():
            parts.beam(wood, rng, base + turn @ (x, y, -8), base + turn @ (x + rng.normal(0, 7), y, z), 8, name="stall post")
        for y in (-78, 78):
            parts.beam(wood, rng, base + turn @ (-124, y, legs[(-118, y)] - 4), base + turn @ (124, y, legs[(118, y)] - 4), 6, name="stall post")
        tilt = turn @ turns(np.array([0.21]), np.zeros(1), np.zeros(1))[0]
        parts.sheet(self.heap("cloth"), "stall cloth", rng, base + turn @ (0, 0, 196), tilt, 138, 98, 30)
        parts.planks(wood, "stall board", rng, base + turn @ (0, -30, 78), (106, 36, 2), turn, 4, 1, 0.8, 0.1)
        for x in (-88, 88):
            parts.blocks(wood, "stall post", rng, base + turn @ (x, -30, 38), (4, 30, 38), turn[None], 1, 0.6)
        for _ in range(5):
            x, y = rng.uniform(-95, 95), rng.uniform(-52, -10)
            parts.lathe(self.heap("rubble"), "bowl", rng, [(1, 1), (6, 0), (12, 7), (11, 7.5), (5, 2.5), (1, 2)], base + turn @ (x, y, 80.5), None, 18)
        for x in (-60, -5, 52):
            parts.crate(wood, rng, base + turn @ (x, 52 + rng.normal(0, 6), 17), t.angle + rng.normal(0, 0.2), 20)

    def make_well(self, rng, t):
        a = np.arange(22) / 22 * 2 * np.pi
        for row, z in enumerate((4, 21, 38, 55, 71)):
            b = a + 0.22 * (row % 2) + rng.normal(0, 0.02, 22)
            at = np.c_[t.place + 66 * np.stack((np.cos(b), np.sin(b)), 1), np.full(22, float(z))]
            parts.blocks(self.heap("wall"), "well stone", rng, at, (12, 9.3, 8.2), turns(0 * b, 0 * b, b), 2.4, 2)
        parts.lathe(self.heap("core"), "well", rng, [(54, 60), (54, -160), (1, -160)], (*t.place, 0), None, 28)
        turn = turns(*np.zeros((2, 1)), np.array([t.angle]))[0]
        for s in (-1, 1):
            parts.beam(self.heap("wood"), rng, (*(t.place + (turn @ (s * 70, 0, 0))[:2]), 0), (*(t.place + (turn @ (s * 66, 0, 0))[:2]), 178), 11, name="well post")
        parts.beam(self.heap("wood"), rng, np.r_[t.place, 0] + turn @ (-84, 0, 166), np.r_[t.place, 0] + turn @ (84, 0, 160), 12, name="well post")
        parts.lathe(self.heap("wood"), "bucket", rng, [(1, 1), (12, 0), (15, 27), (13.6, 27), (11, 3), (1, 3)], np.r_[t.place, 74] + turn @ (52, 34, 0), None, staves=9)

    def make_fountain(self, rng, t):
        """A dry fountain: a wide basin of curved stones, a broken pillar in the middle, and in its upper bowl an eye."""
        at, stones = t.place, self.heap("wall")
        n = 34
        for row, (r, z, half) in enumerate(((172, 7, (20, 15.7, 10)), (169, 27, (15, 15.3, 10)), (168, 46, (15, 15.2, 9)), (170, 61, (21, 15.6, 6)))):
            a = (np.arange(n) + 0.5 * (row % 2)) / n * 2 * np.pi
            there = np.ones(n, bool)
            if row:
                there = np.abs((a - 5.2 + np.pi) % (2 * np.pi) - np.pi) > 0.30 + 0.15 * row
            a = a[there]
            k = len(a)
            parts.blocks(stones, "basin stone", rng, np.c_[at + r * np.stack((np.cos(a), np.sin(a)), 1), np.full(k, float(z))], half, turns(rng.normal(0, 0.012, k), rng.normal(0, 0.02, k), a), 3.5, 2.0,
                         tone=rng.uniform(0.5, 1.0, k))
        parts.lathe(self.heap("core"), "basin floor", rng, [(158, 40), (152, 9), (60, 7), (1, 7)], (*at, 0), None, 60)
        p = at + rng.normal(0, 75, (120, 2))
        p = p[np.linalg.norm(p - at, axis=1) < 140]
        parts.rocks(self.heap("rubble"), "gravel", rng, np.c_[p, np.full(len(p), 9.0)], rng.uniform(1.5, 8, len(p)), 2)
        flat = turns(*np.zeros((2, 1)), np.array([0.3]))
        parts.blocks(stones, "basin stone", rng, (*at, 22), (40, 40, 16), flat, 4, 2)
        self.drum(rng, np.r_[at, 74], np.eye(3), 36, 23)
        rim = [(1, 104), (20, 104), (30, 110), (62, 126), (70, 136), (70, 143), (62, 143), (52, 134), (25, 124), (1, 122)]
        parts.lathe(stones, "upper bowl", rng, rim, (*at, 0), None, 44, tone=0.8)
        self.eyes_at.append((np.array((*at, 128.0)), np.array((0.05, -0.45, 1.0)), 9.5, "eye_open"))

    # what hangs below --------------------------------------------------------------------------------------------------------

    def through_hole(self, p, share=1.12):
        """Whether a place lies before the city, as the camera sees it."""
        if not self.sees_hole:
            return np.zeros(len(p), bool)
        hole, size = self.plan.hole
        return (p[:, 2] < -20) & (np.hypot(*((self.view.on_floor(p) - hole) / size).T) < share)

    def drifting(self):
        rng, count = self.rng, 0
        unit, faces = parts.CUBES[12]
        way = unit / np.linalg.norm(unit, axis=1, keepdims=True)
        for t in self.plan.drifting:
            if not self.view.near(t.place, 250 - 0.4 * t.place[2]):
                continue
            if self.through_hole(np.array(t.place, float)[None], 1.25)[0]:
                continue
            g = np.random.default_rng(t.seed)
            planes = g.normal(size=(12, 3)) * (1, 1, 0.55)
            planes /= np.linalg.norm(planes, axis=1, keepdims=True)
            off = g.uniform(0.55, 0.95, 12)
            out = np.minimum(np.where(way @ planes.T > 0.05, off / np.maximum(way @ planes.T, 0.05), 9).min(1), 1)
            p = way * out[:, None] * t.size
            p[:, 2] = np.where(p[:, 2] > 0, p[:, 2] * 0.02, p[:, 2] * 1.15 - 12)
            top = p[:, 2] >= 0
            q = p[top] + t.seed % 5000
            p[top, 2] += 0.05 * t.size * noise(q, 0.7 * t.size, 5) + 3.0 * noise(q, 21, 6) + 1.2 * noise(q, 8, 7)
            below = p[:, 2] < -14
            p[below] += way[below] * (0.11 * t.size * shards(p[below] + t.seed % 5000, 0.38 * t.size, 3)[0] + 5 * noise(p[below], 22, 4))[:, None]
            turn = turns(np.array([np.radians(t.lean[0])]), np.array([np.radians(t.lean[1])]), np.array([t.angle]))[0]
            self.heap("earth_loose").add("drifting rock", p @ turn.T + t.place, faces, 0.5)
            # The paving that was on it is still there.
            reach = np.max(np.linalg.norm(p[:, :2], axis=1))
            patch = g.uniform(0.35, 0.80)
            cells = parts.rows(g, (-reach, reach), (-reach, reach))
            small = Heap()
            angle = np.arctan2(p[~below, 1], p[~below, 0])
            bins = np.linspace(-np.pi, np.pi, 37)
            far = np.linalg.norm(p[~below, :2], axis=1)
            rim = np.array([far[(angle >= a) & (angle <= b)].max(initial=0) for a, b in zip(bins, bins[1:], strict=False)])

            def keep(q, rim=rim, g=g, patch=patch, shift=t.seed % 5000):
                own = rim[np.clip(((np.arctan2(q[:, 1], q[:, 0]) + np.pi) / (2 * np.pi) * 36).astype(int), 0, 35)]
                grown = 0.5 + 0.5 * noise(np.c_[q, 0 * q[:, :1]] + shift, 95, 3)
                return (np.linalg.norm(q, axis=1) < 0.95 * own) & (grown + 0.12 * g.random(len(q)) < patch)

            parts.paving(small, "paving stone", g, cells, lambda q: q, keep, around=12)
            if small.count:
                corners, own, tone = small.all()
                heap = self.heap("sett")
                heap.corners.append((corners @ turn.T + t.place).astype(np.float32))
                heap.faces.append(own + heap.count)
                heap.tone.append(tone)
                heap.count += len(corners)
            count += 1
        # DUST AND SPLINTERS between the pieces.
        low, high = self.view.box
        q = rng.uniform((*low, -330), (*high, -12), (2600, 3))
        far = -self.plan.inside(q)
        q = q[(far > 12) & (far < 420) & (rng.random(len(q)) < np.exp(-far / 170)) & (~self.through_hole(q) | (rng.random(len(q)) < 0.10))]
        size = np.clip(3.2 * (rng.random(len(q)) + 1e-3) ** (-1 / 1.8), 3, 34)
        parts.rocks(self.heap("rubble"), "drifting splinter", rng, q, size)
        say("drifting pieces", count)

    # the Void -------------------------------------------------------------------------------------------------------------------

    def arms(self):
        flesh = self.materials.get("flesh") or self.materials["*"]
        total = 0
        for arm in self.plan.arms:
            if not self.view.near(arm.path, 350 if arm.kind != "deep" else 1500).any():
                continue
            if arm.kind == "deep" and self.through_hole(arm.path, 1.3).any():
                continue
            corners, faces, open_, pale, spots = arm_shape(arm)
            fast_mesh(f"arm_{arm.kind}", corners, faces, self.materials.get("flesh_end", flesh) if arm.kind == "end" else flesh, 0, open=open_, pale=pale)
            total += 2 * len(faces)
            if arm.kind != "deep":
                g = np.random.default_rng(arm.seed)
                taken = []
                for at, out, thick in spots:
                    # EYES SIT IN GROUPS: now and then a large one, small ones near it, long stretches with none.
                    group = 0.5 + 0.5 * noise(at[None] + arm.seed % 5000, 120, 6)[0]
                    if not self.view.near(at) or at[2] < -240 or out[2] < 0.15 or g.random() > 1.5 * (group - 0.42):
                        continue
                    size = thick * g.choice((0.145, 0.085, 0.05, 0.032), p=(0.14, 0.22, 0.32, 0.32)) + 0.6
                    if any(np.linalg.norm(at - o) < 8.5 * (size + s) for o, s in taken):
                        continue
                    taken.append((at, size))
                    look = out + 0.35 * (self.view.eye - at) / np.linalg.norm(self.view.eye - at)
                    self.eyes_at.append((at - out * size * 1.7, look / np.linalg.norm(look), size, ("eye_open", "eye_half", "eye_half", "eye_slit", "eye_slit")[int(g.integers(5))]))
        total += self.giant(flesh)
        self.roots(flesh)
        say("arms", total, "triangles")

    def sunken(self):
        """Houses that have already gone down: whole pieces of the town, tilted, far below, seen only as dark shapes in the haze."""
        g = np.random.default_rng(self.plan.seed + 31)
        unit, faces = parts.CUBES[12]
        way = unit / np.linalg.norm(unit, axis=1, keepdims=True)
        for _ in range(9):
            deep = g.uniform(620, 1500)
            wide = 1.2 * (783 + deep)
            at = np.array((self.view.focus[0] + g.uniform(-1, 1) * wide, self.view.eye[1] + g.uniform(-0.05, 1.5) * wide, -deep))
            floor = self.view.on_floor(at[None])
            if self.plan.inside(floor)[0] > -40 or self.through_hole(at[None], 2.0)[0]:
                continue
            size = g.uniform(260, 420)
            p = way * size * (1.0 + 0.16 * shards(way * 200 + deep, 90, 3)[0])[:, None]
            p[:, 2] = np.where(p[:, 2] > 0, p[:, 2] * 0.03, p[:, 2] * 0.75)
            turn = turns(g.normal(0, 0.24, 1), g.normal(0, 0.24, 1), g.uniform(0, 6.28, 1))[0]
            self.heap("earth_loose").add("sunken piece", p @ turn.T + at, faces, 0.5)
            hx, hy, high = g.uniform(150, 190), g.uniform(110, 140), 270.0
            local = Heap()
            for x, y, a, b in ((0, -hy, hx, 20), (0, hy, hx, 20), (-hx, 0, 20, hy), (hx, 0, 20, hy)):
                h = high * (1 if g.random() < 0.7 else g.uniform(0.3, 0.6))
                parts.blocks(local, "sunken wall", g, (x, y, h / 2), (a, b, h / 2), None, 6, 3, 6)
            walls, own, tone = local.all()
            heap = self.heap("wall")
            heap.add("sunken wall", walls @ turn.T + at, own, 0.5)
            roof = Heap()
            city.gables(roof, "sunken roof", g, np.array([(0, 0, high)]), np.array([(hx + 24, hy + 30)]), np.array([hy * 0.95]), np.zeros(1), 0.4)
            corners, own, _ = roof.all()
            half = own[:1] if g.random() < 0.5 else own
            self.heap("slate").add("sunken roof", corners @ turn.T + at, half, 0.4)

    def giant(self, flesh):
        """The back of something that has no end: it lies under the town, thicker than its houses, with a row of plates along it."""
        g = np.random.default_rng(self.plan.seed + 41)
        x, y = self.view.focus
        s = g.choice((-1, 1))
        line = [(x - s * 3600, y - 300, -2300), (x - s * 1700, y + 250, -1650), (x - s * 200, y + g.uniform(300, 700), -1500), (x + s * 1300, y + 900, -1600), (x + s * 3300, y + 2100, -2300)]
        arm = planning.Arm(spline(line, 260), np.interp(np.linspace(0, 1, 260), (0, 0.3, 0.55, 1), (160, 400, 470, 150)), "deep", int(g.integers(1e6)))
        if self.through_hole(arm.path, 1.6).any():
            return 0
        corners, faces, open_, pale, _ = arm_shape(arm)
        fast_mesh("giant", corners, faces, flesh, 0, open=open_, pale=pale)
        plates = Heap()
        for k in range(12, 248, 9):
            tall = arm.thick[k] * g.uniform(0.32, 0.55)
            along = arm.path[k + 2] - arm.path[k - 2]
            angle = np.arctan2(along[1], along[0])
            parts.lathe(plates, "plate", g, [(tall * 0.55, -tall * 0.4), (tall * 0.42, 0), (tall * 0.22, tall * 0.55), (0.5, tall)], arm.path[k] + (0, 0, arm.thick[k] * 0.93),
                        turns(np.zeros(1), np.zeros(1), np.array([angle])) @ turns(np.zeros(1), np.array([-0.75 * s]), np.zeros(1)), 12)
        corners, own, _ = plates.all()
        fast_mesh("giant_plates", corners, own, flesh, 40, open=np.full(len(corners), 0.8), pale=np.full(len(corners), 0.1))
        return 2 * (len(faces) + len(own))

    def roots(self, flesh):
        """Thin black cords that run out from the arms over the stone, fork and end. They lie flat: nothing of them stands up."""
        rng, heap = self.rng, Heap()
        for arm in self.plan.arms:
            if arm.kind == "deep":
                continue
            touching = np.nonzero((np.abs(arm.path[:, 2]) < 50) & (self.plan.inside(arm.path) > 0) & self.view.near(arm.path, 100))[0]
            for k in touching[::3]:
                walkers = [(arm.path[k, :2] + rng.normal(0, 8, 2), rng.uniform(0, 6.28), arm.thick[k] * rng.uniform(0.07, 0.14) + 0.6, 0)]
                while walkers and len(heap.corners) < 1500:
                    at, angle, thick, depth = walkers.pop()
                    line, radii = [at], [thick]
                    for _ in range(int(rng.integers(8, 26))):
                        angle += rng.normal(0, 0.33)
                        at = at + 7.5 * np.array((np.cos(angle), np.sin(angle)))
                        thick *= 0.925
                        if self.plan.inside(at) < 3 or self.plan.from_way(at) < 215 or thick < 0.35:
                            break
                        line.append(at)
                        radii.append(thick)
                        if depth < 3 and rng.random() < 0.14:
                            walkers.append((at, angle + rng.choice((-1, 1)) * rng.uniform(0.4, 1.0), thick * 0.8, depth + 1))
                    if len(line) > 3:
                        line = np.array(line)
                        z = 1.2 + 0.35 * np.array(radii) + 0.9 * noise(np.c_[line, line[:, :1] * 0], 14, 5)
                        parts.tube(heap, "cord", rng, np.c_[line, z], np.array(radii), 6)
        if heap.count:
            corners, faces, _ = heap.all()
            fast_mesh("cords", corners, faces, flesh, 0, open=np.full(len(corners), 0.9), pale=np.zeros(len(corners)))
        self.heaps["cords"] = Heap()
        self.heaps["cords"].pieces, self.heaps["cords"].triangles = heap.pieces, heap.triangles

    def eyes_in_the_ground(self):
        """Where the Void's skin has closed over the stone, eyes open in it: never on the way."""
        rng = self.rng
        low, high = self.view.box
        p = rng.uniform(low, high, (9000, 2))
        p = p[(self.plan.inside(p) > 22) & (self.plan.from_way(p) > 230)]
        q = np.c_[p, np.full(len(p), 1.0)]
        q = q[self.void(q) > 0.86]
        taken = [at for at, *_ in self.eyes_at]
        for at in q[:1500]:
            size = rng.choice((0.9, 1.4, 2.2, 3.6), p=(0.42, 0.32, 0.18, 0.08))
            if all(np.linalg.norm(at - o) > 14 + 8 * size for o in taken):
                taken.append(at)
                self.eyes_at.append((at - (0, 0, 1.2 * size), np.array((*rng.normal(0, 0.25, 2), 1.0)), size, ("eye_open", "eye_half", "eye_open", "eye_slit")[int(rng.integers(4))]))
            if len(taken) > 70:
                break

    def eyes(self, clay=False):
        wear = {"skin": self.materials["flesh"], "eye": self.materials["flesh"] if clay else looks.dim_eye()}
        made = {}
        for at, out, size, kind in self.eyes_at:
            if kind not in made:
                made[kind] = [fast_mesh(f"{kind}_{k}", part.corners, part.faces, wear[part.look], 0, **part.layers).data for k, part in enumerate(pieces.fine_eye(kind, kit.quads_of))]
                for thing in [o for o in bpy.context.scene.objects if o.name.startswith(kind)]:
                    bpy.data.objects.remove(thing)
            m = Matrix(pieces.frame(out, 0).tolist()).to_4x4()
            for mesh in made[kind]:
                thing = bpy.data.objects.new("eye", mesh)
                thing.matrix_world = Matrix.Translation(Vector(at)) @ m @ Matrix.Scale(float(size), 4)
                bpy.context.scene.collection.objects.link(thing)
        say("eyes", len(self.eyes_at))

    def end(self, clay=False):
        """What the whole dungeon is for: through the hole one looks down on the city, arms let themselves down to it, and the brood waits round the rim."""
        at, size = self.plan.hole
        if not self.view.near(at, 300):
            return
        rng, chapel = np.random.default_rng(self.plan.seed + 99), self.plan.houses[0]
        deep_city, size_city = 6500.0, 10.4
        # Where the line from the camera through the hole's middle meets the city's ground.
        eye = self.view.eye
        middle = eye[:2] + (at - eye[:2]) * (eye[2] + deep_city) / eye[2]
        touched = []
        for turn in (0.5, 1.45, 2.4, 3.3, 5.75):
            way = np.array((np.cos(turn + rng.normal(0, 0.12)), np.sin(turn)))
            rim = at + way * size * 1.02
            down = deep_city
            goal = middle + size_city * rng.uniform(120, 290) * np.array((np.cos(turn + 0.5), np.sin(turn + 0.5)))

            touched.append((goal - middle) / size_city)

            def under(share, wide=0.0, middle=middle, rim=rim, way=way, goal=goal, down=down):
                """A place on the arm's way down: from the hole's rim towards its end in the city, held at the hole's side as the camera sees it."""
                z = -share * down
                floor = self.view.on_floor(np.r_[goal, -down][None])[0]
                seen = rim + (floor - rim) * min(1, share * 1.15) - way * wide
                return (*(self.view.eye[:2] + (seen - self.view.eye[:2]) * (self.view.eye[2] - z) / self.view.eye[2]), z)

            line = [(*(rim + way * 250), -8), (*(rim + way * 120), 14), (*(rim + way * 6), 10), under(0.03, 45), under(0.12, 85), under(0.36, 60), under(0.70), under(0.96), (*goal, 25 - down), (*(goal + size_city * rng.normal(0, 45, 2)), 5 - down)]
            thick = rng.uniform(33, 47)
            arm = planning.Arm(spline(line, 220), thick * np.interp(np.linspace(0, 1, 220), (0, 0.06, 0.2, 0.45, 0.8, 1), (0.15, 0.7, 1.15, 1.7, 3.0, 0.5)), "end", int(rng.integers(1e6)))
            self.plan.arms.append(arm)
        count = self.sacs(rng, chapel, at)
        stood = city.build(rng, middle, -deep_city, size_city, fast_mesh, np.array(touched), self.materials["*"] if clay else None)
        say("the end:", count, "sacs, a city of", stood[0], "houses,", stood[1], "triangles")

    def sacs(self, rng, chapel, at):
        shapes = [(k, k >= 6) for k in range(8)]
        meshes, wear = [], self.materials.get("egg") or self.materials["*"]
        for k, torn in shapes:
            corners, faces, layers = brood.sac(k, torn)
            thing = fast_mesh(f"egg_{k}", corners, faces, wear, 0, **layers)
            meshes.append(thing.data)
            bpy.data.objects.remove(thing)
        hx, hy = chapel.half

        def allowed(p, size):
            own = chapel.own(p[None])[0]
            return self.plan.inside(p) > 26 * size and abs(own[0]) > 215 and not self.column_near(own, 44 + 27 * size) and np.linalg.norm(p - self.view.focus) > 150 and abs(own[0]) < hx - 26 * size

        count, slimy = 0, Heap()
        for place, (side, y) in enumerate(((-1, -0.50), (-1, -0.22), (-1, 0.06), (-1, 0.40), (1, -0.42), (1, -0.10), (1, 0.2))):
            middle = chapel.world(np.array((side * rng.uniform(0.62, 0.80) * hx, (y + rng.normal(0, 0.03)) * hy)))
            spots = brood.clump(rng, middle, rng.uniform(52, 80), allowed)
            for k, (x, y_, size) in enumerate(spots):
                # One in every second clump has torn open, and what lay in it is gone.
                pick = 6 + place // 2 % 2 if k == 1 and place % 2 == 0 else int(rng.integers(6))
                thing = bpy.data.objects.new("egg", meshes[pick])
                thing.matrix_world = Matrix.Translation((x, y_, -4)) @ Matrix.Rotation(float(rng.normal(0, 0.22)), 4, "Z") @ Matrix.Diagonal((size * rng.uniform(0.92, 1.08), size * rng.uniform(0.92, 1.08), size * rng.uniform(0.86, 1.12), 1))
                bpy.context.scene.collection.objects.link(thing)
                count += 1
            for line, radii in brood.slime(rng, spots):
                parts.tube(slimy, "slime", rng, line, radii, 7)
        if slimy.count:
            corners, faces, _ = slimy.all()
            fast_mesh("slime", corners, faces, self.materials["flesh"], 0, open=np.full(len(corners), 0.9), pale=np.full(len(corners), 0.25))
        return count


def split(rng, cells, tone, share):
    """Some cells broken into two."""
    broken = rng.random(len(cells)) < share
    one = cells[broken]
    at = rng.uniform(0.3, 0.7, len(one))
    across = rng.random(len(one)) < 0.5
    first, second = one.copy(), one.copy()
    x, y = one[:, 0] + at * (one[:, 1] - one[:, 0]), one[:, 2] + at * (one[:, 3] - one[:, 2])
    first[across, 1], second[across, 0] = x[across], x[across]
    first[~across, 3], second[~across, 2] = y[~across], y[~across]
    return np.vstack((cells[~broken], first, second)), np.concatenate((tone[~broken], tone[broken], tone[broken]))


def border_edges(faces):
    """The edges that belong to one face only, in that face's direction."""
    edges = np.concatenate([faces[:, [k, (k + 1) % 4]] for k in range(4)])
    key = np.sort(edges, 1)
    _, first, many = np.unique(key[:, 0] * 10_000_000 + key[:, 1], return_index=True, return_counts=True)
    return edges[first[many == 1]]


def arm_shape(arm):
    """One arm as a thick skin of points: strands twisted round each other, folds across, two rows of suckers below. Also spots where an eye may sit."""
    rng = np.random.default_rng(arm.seed)
    deep = arm.kind == "deep"
    step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(arm.path, axis=0), axis=1))]
    fine = 14.0 if deep else 2.6
    around = 48 if deep else 84
    # THE RINGS lie farther apart the deeper they are, because they look smaller from the camera.
    apart = fine * (1.0 if deep else 1 + np.clip(-np.asarray(arm.path[:, 2], float), 0, None) / 700)
    rings = np.r_[0, np.cumsum(np.diff(step) / np.broadcast_to(apart, step.shape)[1:])]
    s = np.interp(np.linspace(0, rings[-1], int(rings[-1])), rings, step)
    gap = np.gradient(s)
    p = np.stack([np.interp(s, step, arm.path[:, k]) for k in range(3)], 1)
    kernel = np.hanning(15)
    kernel /= kernel.sum()
    padded = np.vstack((np.repeat(p[:1], 7, 0), p, np.repeat(p[-1:], 7, 0)))
    p = np.stack([np.convolve(padded[:, k], kernel, "valid") for k in range(3)], 1)
    thick = np.interp(s, step, arm.thick) * (1 + 0.10 * noise(np.c_[s, s * 0, s * 0 + arm.seed % 997], 150, 3))
    along = np.gradient(p, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    up = np.array((0, 0, 1.0)) if abs(along[0][2]) < 0.9 else np.array((0, 1.0, 0))
    ups = np.empty_like(p)
    for i, w in enumerate(along):
        up = up - w * (up @ w)
        up /= np.linalg.norm(up)
        ups[i] = up
    sides = np.cross(along, ups)
    a = np.arange(around) * 2 * np.pi / around
    aa, ss = np.meshgrid(a, s)
    r = np.repeat(thick[:, None], around, 1)
    # THE SUCKERS' SIDE turns slowly round the arm, so that one sees them here and there and not everywhere.
    under = -np.pi / 2 + 1.9 * noise(np.c_[s, s * 0 + 9, s * 0 + arm.seed % 991], 360, 5)
    from_under = (aa - under[:, None] + np.pi) % (2 * np.pi) - np.pi
    below = np.clip(1.25 - np.abs(from_under) / 0.85, 0, 1)
    twist = np.cumsum(gap / np.maximum(thick, 6)) * 0.42 + rng.uniform(0, 6)
    strands = np.abs(np.sin(1.5 * (aa + twist[:, None]))) ** 0.7
    # Lengths along the arm are counted in its own thickness, step by step: so folds stay as long as they are wide where it swells.
    run = np.cumsum(gap / np.maximum(thick, 8))
    ring = 40 * np.stack((np.cos(aa), np.sin(aa), np.repeat(run[:, None], around, 1)), -1)
    wrinkles = ridges(ring * (1, 1, 1.6) + arm.seed % 5000, 17, 7, 3)
    lumps = noise(ring + 77, 34, 9)
    lift = r * (0.13 * (strands - 0.75) + 0.10 * (wrinkles - 0.62) * (1 - below) + 0.07 * lumps - 0.10 * below)
    open_ = np.clip(0.30 + 0.85 * strands ** 1.4, 0, 1) * np.clip(0.45 + 0.9 * wrinkles, 0, 1)
    pale = 0.35 * below
    at, k = 6.0, 0
    while at < s[-1] - 5:
        i = int(np.searchsorted(s, at))
        size = 0.30 * thick[min(i, len(s) - 1)]
        if size < 1.6:
            at += 4
            k += 1
            continue
        reach = int(1.6 * size / gap[min(i, len(s) - 1)]) + 2
        rows = slice(max(0, i - reach), min(len(s), i + reach + 1))
        off = 0.46 if k % 2 else -0.46
        q = np.hypot(ss[rows] - at, ((from_under[rows] - off + np.pi) % (2 * np.pi) - np.pi) * r[rows]) / size
        lift[rows] += size * (0.42 * np.exp(-(((q - 0.78) / 0.20) ** 2)) - 0.34 * np.exp(-((q / 0.52) ** 2)))
        pale[rows] = np.maximum(pale[rows], np.exp(-(((q - 0.80) / 0.24) ** 2)))
        open_[rows] = np.minimum(open_[rows], 1 - 0.85 * np.exp(-((q / 0.45) ** 2)))
        at += size * 1.02
        k += 1
    r = r + lift
    corners = p[:, None] + r[..., None] * (np.cos(aa)[..., None] * sides[:, None] + np.sin(aa)[..., None] * ups[:, None])
    faces = pieces.grid_faces(len(s), around)
    away = np.cos(aa)[..., None] * sides[:, None] + np.sin(aa)[..., None] * ups[:, None]
    spots = []
    if not deep:
        for i in range(10, len(s) - 10, max(4, int(17 / fine))):
            j = int(rng.integers(around))
            if below[i, j] < 0.1 and thick[i] > 13:
                spots.append((corners[i, j], away[i, j], thick[i]))
    return corners.reshape(-1, 3), faces, open_.ravel(), pale.ravel(), spots


# who is there ---------------------------------------------------------------------------------------------------------------------


def wanderer(place, turn, materials, clay):
    """The figure for scale, 1.8 metres: somebody in a hood and a long cloak, a sword on the back."""
    f = Field((-52, -52, -2), (52, 52, 186), 1.0)
    f.add(Ball((0, 1, 161), (11.5, 13.5, 14)), 3)
    f.add(Cone((0, 7, 158), (0, 16, 146), 9.0, 4.5), 14)
    f.add(Cone((0, 3, 150), (0, 4, 138), 12, 19), 14)
    for s in (-1, 1):
        f.add(Ball((s * 17, 1, 142), (13, 12, 9), (0, s * 24, 0)), 7)
        f.add(Cone((s * 22, 0, 136), (s * 33, -10, 110), 8.5, 7.5), 5)
        f.add(Cone((s * 33, -10, 110), (s * 28, -29, 98), 6.5, 4.4), 3)
        f.add(Ball((s * 28, -32, 97), (4.2, 5.6, 3.8)), 1.5)
        f.add(Cone((s * 9, -4 - 6 * s, 70), (s * 10, -9 - 13 * s, 8), 8, 5.4), 3)
        f.add(Ball((s * 10, -16 - 13 * s, 4.5), (5, 12, 4.5)), 2)
    f.add(Ball((0, 1, 118), (19, 14, 26)), 6)
    f.cut(Ball((0, -14, 161), (7.6, 9, 9.5)), 1.5)
    before = f.d.copy()
    # THE CLOAK falls from the shoulders in deep folds and stands open in front.
    axes = [f.low[i] + f.step * np.arange(f.size[i]) for i in range(3)]
    p = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
    down = np.clip((146 - p[..., 2]) / 136, 0, 1)
    a = np.arctan2(p[..., 1] - 3 - 9 * down, p[..., 0])
    folds = np.sin(9 * a + 2.2 * np.sin(2 * a + 1) + 0.9 * down) * (0.4 + 4.2 * down) + 1.6 * np.sin(17 * a + 3 * down) * down
    wide = 17 + 17.5 * down**0.85 + folds
    far = np.hypot(p[..., 0], (p[..., 1] - 3 - 9 * down) * 1.18) - wide
    hem = 12 + 4 * np.sin(5 * a)
    cloak = np.maximum(np.maximum(np.maximum(far, -(far + 3.0)), p[..., 2] - 145), hem - p[..., 2])
    front = np.abs(a + np.pi / 2) - (0.25 + 0.42 * down)
    cloak = np.maximum(cloak, -front * np.maximum(np.hypot(p[..., 0], p[..., 1]), 6)) * 0.75
    f.d = np.minimum(f.d, np.clip(cloak, -9, 9)).astype(np.float32)
    is_cloak = f.d < before - 0.3
    corners, faces = kit.quads_of(f)
    i = np.clip(((corners - f.low) / f.step).round().astype(int), 0, f.size - 1)
    tone = is_cloak[tuple(i.T)].astype(float)
    tone = np.maximum(tone, (corners[:, 2] > 146) * 1.0)
    corners = corners + f.slope(corners) * (0.5 * noise(corners, 6, 3) + 0.2 * noise(corners, 2.2, 4))[:, None]
    if clay:
        cloth = kit.plain("clay_person", (0.75, 0.75, 0.75))
        steel = cloth
    else:
        n_ = kit.Nodes("wanderer")
        weave, wide = n_.noise(1.0, 4), n_.noise(24, 5, 0.65)
        cloak_colour = n_.mix((0.200, 0.150, 0.105), (0.330, 0.262, 0.190), n_.fit(wide, 0.35, 0.65))
        leather = n_.mix((0.060, 0.038, 0.024), (0.150, 0.098, 0.062), n_.fit(wide, 0.3, 0.7))
        colour = n_.mix(leather, cloak_colour, n_.layer("tone"))
        # The hem is dark with the dirt of the road, the folds with their own shadow.
        colour = n_.mix(colour, (0.060, 0.046, 0.035), n_.fit(looks.height_of(n_), 42, 10, 0, 0.8))
        colour = n_.mix(colour, (0.020, 0.015, 0.012), n_.fit(looks.ao(n_, 9), 0.8, 0.25))
        n_.set(Base_Color=colour, Roughness=0.85, Normal=n_.bump(weave, 0.22), Specular_IOR_Level=0.25)
        cloth, steel = n_.material, kit.plain("steel", (0.36, 0.36, 0.38), 0.42, 1.0)
    m = Matrix.Translation((*place, 0)) @ Matrix.Rotation(turn, 4, "Z")
    fast_mesh("wanderer", corners, faces, cloth, 0, tone=tone).matrix_world = m
    rng, blade, grip = np.random.default_rng(3), Heap(), Heap()
    # The sword hangs across the back, its grip over the right shoulder.
    lean = turns(np.array([-0.10]), np.array([0.55]), np.zeros(1))
    middle = np.array((-3.0, 28.0, 104.0))
    parts.blocks(grip, "scabbard", rng, middle - lean[0] @ (0, 0, 6), (3.6, 1.5, 46), lean, 1.3, 0.2)
    parts.blocks(blade, "sword", rng, middle + lean[0] @ (0, 0, 42), (9.5, 1.3, 1.3), lean, 0.9, 0.1)
    parts.blocks(blade, "sword", rng, middle + lean[0] @ (0, 0, 64), (2.2, 2.2, 2.2), lean, 1.6, 0.1)
    parts.blocks(grip, "sword", rng, middle + lean[0] @ (0, 0, 53), (1.5, 1.5, 10), lean, 1.2, 0.1)
    for heap, material in ((blade, steel), (grip, cloth)):
        corners, faces, tone = heap.all()
        fast_mesh("sword", corners, faces, material, 40, tone=tone * 0).matrix_world = m


def voidlings(folder, spots, clay_material=None):
    """Three of our own Voidlings; their bodies lie outside the repository, because their joints come from a bought pack."""
    import voidling_game as game

    folder = pathlib.Path(folder)
    wear = clay_material or game.game_material(folder)
    for k, (x, y, turn) in enumerate(spots):
        before = set(bpy.context.scene.objects)
        bpy.ops.import_scene.fbx(filepath=str(folder / f"voidling_{k + 1}.fbx"))
        new = [o for o in bpy.context.scene.objects if o not in before]
        root = bpy.data.objects.new("voidling", None)
        bpy.context.scene.collection.objects.link(root)
        low, high = np.full(3, 1e9), np.full(3, -1e9)
        bpy.context.view_layer.update()
        for o in new:
            if o.type == "MESH":
                o.data.materials.clear()
                o.data.materials.append(wear)
                box = np.array([o.matrix_world @ Vector(c) for c in o.bound_box])
                low, high = np.minimum(low, box.min(0)), np.maximum(high, box.max(0))
        say("voidling", k + 1, "is", (high - low).round(2), "units large")
        for o in new:
            if o.parent is None:
                o.parent = root
        # A Voidling stands 1.15 metres high in the game: 0.7 of the height it is made with.
        scale = 0.7 * 165.0 / max(high[2] - low[2], 1e-6)
        root.scale, root.location, root.rotation_euler = (scale,) * 3, (x, y, -low[2] * scale), (0, 0, turn)


# light ------------------------------------------------------------------------------------------------------------------------------


def light(view, clay):
    sun = bpy.data.lights.new("moon", "SUN")
    sun.angle = np.radians(0.9)
    sun.energy, sun.color = (3.2, (1, 1, 1)) if clay else (2.9, (0.72, 0.83, 1.0))
    thing = bpy.data.objects.new("moon", sun)
    thing.rotation_euler = Vector(SUN).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(thing)
    kit.background((0.5, 0.5, 0.5) if clay else (0.20, 0.25, 0.42), 0.35 if clay else 0.48)
    if not clay:
        # THE VOID'S LIGHT comes only from below, out of the depth: it reaches the torn sides, the arms and what hangs there.
        for x, y in ((-900, -300), (900, -300), (-900, 900), (900, 900)):
            under = kit.lamp((view.focus[0] + x, view.focus[1] + y, -950), (view.focus[0] + x, view.focus[1] + y, 0), 1500, 420, (0.36, 0.14, 1.0))
            under.visible_camera = under.visible_glossy = False


def depth(view, plan, clay):
    """Violet light from below, and layers of mist between which the pieces hang."""
    x, y = view.focus
    hole, size = plan.hole
    open_hole = view.near(hole, 300)

    def plate(z, reach, material, name):
        """A flat plate; where the hole is seen it has a gap, so that nothing lies between the camera and the city."""
        n = 90
        u, v = np.meshgrid(np.linspace(-reach, reach, n) + x, np.linspace(-reach, reach, n) + y + 0.45 * -z, indexing="ij")
        p = np.stack((u.ravel(), v.ravel(), np.full(u.size, z)), 1)
        i = np.arange((n - 1) * n).reshape(n - 1, n)[:, :-1].ravel()
        faces = np.stack((i, i + n, i + n + 1, i + 1), 1)
        if open_hole:
            eye = np.array((x, y - 400, 783.0))
            back = eye[:2] + (p[:, :2] - eye[:2]) * eye[2] / (eye[2] - z)
            seen = np.hypot(*((back - hole) / (size * 1.30)).T) < 1
            faces = faces[~seen[faces].any(1)]
        fast_mesh(name, p, faces, material, 0)

    if clay:
        plate(-1600, 6000, kit.plain("clay_depth", (0.10, 0.10, 0.10)), "depth")
        return
    plate(-1900, 7000, looks.far_below(), "depth")
    for k, (z, share) in enumerate(((-190, 0.10), (-330, 0.20), (-520, 0.32), (-760, 0.45), (-1080, 0.55))):
        plate(z, 4200, looks.veil(420 + 90 * k, share, (0.009 + 0.0025 * k, 0.005 + 0.001 * k, 0.026 + 0.008 * k), 1.0, k * 7.3), "veil")


def place_of(plan, where):
    if where == "end":
        at, size = plan.hole
        return at - (0.20 * size[0], size[1] * 0.98 + 62)
    _, share, *aside = where.split(":")
    at = plan.way[int(float(share) * (len(plan.way) - 1))].copy()
    if aside:
        at += [float(v) for v in aside]
    return at


def main():
    folder, number, where, mode, *more = sys.argv[sys.argv.index("--") + 1 :]
    options = dict(x.split("=", 1) for x in more)
    wide, samples = int(options.get("wide", 1280)), int(options.get("samples", 32))
    folder, clay = pathlib.Path(folder), mode == "clay"
    folder.mkdir(parents=True, exist_ok=True)
    plan = planning.make_plan(int(number))
    focus = place_of(plan, where)
    view = View(focus)
    say("plan", number, "at", focus.round())
    kit.fresh_scene()
    kit.use_graphics_card(samples)
    bpy.context.scene.render.threads_mode, bpy.context.scene.render.threads = "FIXED", 4
    materials = looks.clay() if clay else looks.all_looks()
    if not clay:
        materials["earth_loose"], materials["egg"] = materials["earth"], brood.material()
        materials["flesh_end"] = looks.mist(looks.flesh("flesh_end"), 9000, 200, 0.42, 0.6, 0.25)
        materials["*"] = materials["wall"]
    town = Town(plan, view, materials)
    town.end(clay)
    town.grow()
    town.ground()
    town.paving()
    town.houses()
    town.things()
    town.litter()
    town.drifting()
    town.sunken()
    town.arms()
    town.eyes_in_the_ground()
    town.eyes(clay)
    town.finish()
    wanderer(focus, float(options.get("turn", 2.6)), materials, clay)
    spots = [tuple(float(v) for v in s.split(",")) for s in options.get("foes", "330,-40,-1.4;215,-215,-2.4;470,-190,-1.9" if where == "end" else "-190,330,0.5;60,420,-0.1;300,300,-0.6").split(";")]
    voidlings(options.get("voidlings", "C:/om1_shots/v9"), [(focus[0] + x, focus[1] + y, t) for x, y, t in spots], materials["flesh"] if clay else None)
    light(view, clay)
    depth(view, plan, clay)
    kit.game_camera(800, (*focus, 90))
    bpy.context.scene.camera.data.clip_end = 90000
    name = options.get("name", f"{mode}_{number}_{where.replace(':', '_')}")
    say("picture starts")
    part = tuple(float(v) for v in options["part"].split(",")) if "part" in options else None
    kit.picture(folder / f"{name}.png", (wide, wide * 9 // 16), part)
    say("picture", folder / f"{name}.png")
    count = {name: {key: [int(h.pieces[key]), int(h.triangles[key])] for key in h.pieces} for name, h in town.heaps.items()}
    (folder / f"{name}.json").write_text(json.dumps(count, indent=1))


if __name__ == "__main__":
    main()
