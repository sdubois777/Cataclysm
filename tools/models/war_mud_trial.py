"""One trial: 16 by 16 m of War's battlefield, its ground made by `war_mud.py` as the game is to draw it, seen by the game's camera.

    python war_mud_trial.py numbers <folder> [cm a point]                                               the ground's look and its mesh, no Blender
    blender --background --factory-startup --python war_mud_trial.py -- <folder> <name> [wide=2560] [samples=96] [sun=..] [sky=..]

What is the game's here: the ground's look point for point, its mesh (wide squares on the flat, close rows only where it dips), the trench inside its own
row of cells. What is not: the boards, baskets and trunks are the approved pictures' own fine shapes (`war_field_parts.py`); in the game they are light
models with these surfaces baked on. The sun stands still and the sky is one light, as in the game.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import war_mud as mud  # noqa: E402
from war_mud import GRID, fit, noise, soft  # noqa: E402

#: What of the ground is made: a little more than the camera sees.
LOW, HIGH = np.array((-1400.0, -430.0)), np.array((1400.0, 1000.0))
#: The trench's row of cells begins at NEAR and is 4 m deep: 2.7 m of trench, then the bank of what was dug out.
NEAR, CELL = 205.0, 400.0
FOOT = 235.0
#: The way over it, two cells wide.
WAY = (260.0, 1060.0)
WATER_BELOW = -FOOT + 26
EYE = np.array((0.0, -400.0, 90 + 800 * np.sin(np.radians(60))))
SEED = 11
CRATER = np.array((-640.0, -210.0, 150.0, 62.0))
#: The cross cut of trench and bank: how far behind NEAR, and how high.
CUT = np.array([(-70, 0), (-30, 0), (-10, -1.5), (2, -7), (9, -20), (13, -60), (17, -150), (20, -FOOT), (60, -FOOT - 4), (140, -FOOT - 6), (228, -FOOT - 3), (252, -FOOT), (256, -150), (260, -60),
                (265, -16), (272, 2), (284, 20), (300, 36), (322, 43), (346, 40), (366, 27), (384, 11), (400, 2), (440, 0), (470, 0)], float)


def noise1(x, size, seed):
    x = np.asarray(x, float)
    return noise(np.stack((x, 0 * x, 0 * x), -1), size, seed)


def crossed(x):
    """1 where the way lies over the trench."""
    return soft(np.minimum(x - WAY[0] + 45, WAY[1] + 45 - x), 0, 55)


class Ground:
    """Places of the ground by two numbers: x, and a run that goes up the picture and down and up again through the trench."""

    def __init__(self):
        fine = np.linspace(0, 1, 4000)
        run = np.r_[0, np.cumsum(np.hypot(*np.diff(CUT, axis=0).T))]
        y, z = (np.interp(fine * run[-1], run, CUT[:, k]) for k in (0, 1))
        step = run[-1] / 4000
        n = int(4 / step)
        w = np.exp(-(np.arange(-3 * n, 3 * n + 1) / n) ** 2 / 2)
        y, z = (np.convolve(np.pad(a, 3 * n, "reflect", reflect_type="odd"), w / w.sum(), "valid") for a in (y, z))
        run = np.r_[0, np.cumsum(np.hypot(np.diff(y), np.diff(z)))]
        self.run, self.y, self.z = run, y + NEAR, z
        self.begin, self.long = NEAR + CUT[0, 0], run[-1]
        self.more = self.long - (CUT[-1, 0] - CUT[0, 0])
        self.end = HIGH[1] + self.more
        self.half = np.interp(NEAR + 140, self.y, run)

    def cut(self, t):
        """y, z and the unrolled y for a run `t`, which is y itself before the trench."""
        s = np.asarray(t, float) - self.begin
        y = np.where(s < 0, t, np.where(s > self.long, t - self.more, np.interp(s, self.run, self.y)))
        z = np.where((s < 0) | (s > self.long), 0, np.interp(s, self.run, self.z))
        return y, z, np.where(s < self.half, t, t - self.more)

    def rolling(self, x, y):
        flat = np.stack((x, y, 0 * x), -1)
        return 4.4 * noise(flat, 420, 11 + SEED) + 3.2 * noise(flat, 150, 12 + SEED)

    def at(self, x, t):
        y, z, lie = self.cut(t)
        s = np.asarray(t, float) - self.begin
        inside = soft(s, 20, 70) * soft(self.long - s, 20, 70)
        first = s < self.half
        # THE BRIM WANDERS, and here and there a piece of it has slid down: never more than 40 cm.
        side = np.where(first, 15 * noise1(x, 190, 17) + 8 * noise1(x, 58, 18) + 4 * noise1(x, 19, 28), 15 * noise1(x, 170, 19) + 8 * noise1(x, 52, 20) + 4 * noise1(x, 17, 29))
        near_way = crossed(x)
        y = y + side * inside * np.where(np.abs(s - self.half) < 130, 0.3, 1)
        up = np.clip(z, 0, None)
        beaten = np.clip(0.95 + 0.42 * noise1(x, 260, 16) + 0.16 * noise1(x, 70, 21), 0.5, 1.35)
        flat = np.stack((x, lie, 0 * x), -1)
        lumps = 4.5 * noise(flat, 48, 22) + 2.5 * noise(flat, 21, 23)
        z = np.where(z > 0, up * beaten * (1 - near_way) + lumps * np.clip(up / 25, 0, 1) * (1 - near_way), z)
        z = z + self.rolling(x, y) * (1 - 0.6 * inside)
        # THE CRATER, its rim broken, what it threw out in lumps.
        cx, cy, r, deep = CRATER
        d, a = np.hypot(x - cx, y - cy), np.arctan2(y - cy, x - cx)
        q = d / (r * (1 + 0.10 * np.sin(3 * a + 1) + 0.06 * np.sin(7 * a + 2))) * (1 + 0.10 * noise(flat, 40, 24) + 0.05 * noise(flat, 15, 25))
        z = z - deep * np.clip(1 - q**2.2, 0, 1) + 0.30 * deep * np.exp(-(((q - 1.16) / 0.21) ** 2)) * (1 + 0.45 * np.sin(5 * a + 2)) * (1 + 0.5 * noise(flat, 30, 26))
        return np.stack(np.broadcast_arrays(x, y, z), -1), lie, q

    def fields(self, xs, ts):
        """What the floor says about itself, with a point every 16.7 cm across and half as much along the run."""
        x, t = np.meshgrid(xs, ts)
        p, lie, q = self.at(x, t)
        gx, gt = np.gradient(p, xs, axis=1), np.gradient(p, ts, axis=0)
        n = np.cross(gx, gt)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        y, z = p[..., 1], p[..., 2]
        s = t - self.begin
        in_trench = (s > 60) & (s < self.long - 60) & (z < -25)
        bank = soft(z, 9, 26) * (s > self.half) * (s < self.long)
        flat = np.stack((x, lie, 0 * x), -1)
        level = np.full(x.shape, -6.6) + 1.8 * mud.patches(x, lie, 420, 31)
        # Water gathers where carts have pressed the ground down.
        road = np.minimum(self.from_line(x, y, ROAD), self.from_line(x, y, ALONG))
        level = level + 2.9 * soft(road, 170, 40)
        level = np.where(in_trench, WATER_BELOW, level)
        level = np.where(q < 1.02, -25.0, level)
        level = np.where((s > 20) & (s < self.long - 10) & ~in_trench, -1e3, level)
        wet = 0.36 + 0.46 * mud.patches(x, lie, 520, 32) + 0.30 * soft(road, 230, 60) - 0.55 * bank
        wet = np.where(in_trench, np.maximum(wet, fit(z, -60, -150)), wet)
        thrown = np.exp(-(((q - 1.2) / 0.34) ** 2))
        fresh = np.clip(np.maximum(bank, 0.95 * thrown), 0, 1)
        fresh = np.maximum(fresh, np.where((s > 62) & (s < self.long - 20), fit(z, -8, -45) * 0.75, 0))
        burn = np.clip(1.15 - np.hypot(x - 880, y + 250) / 190 + 0.45 * noise(flat, 110, 34) + 0.2 * noise(flat, 36, 35), 0, 1)
        firm = np.clip(1 - fresh * 1.1, 0, 1) * np.where((s > 62) & (s < self.long - 25) & ~((crossed(x) > 0.5) & (y > NEAR + 285)), 0, 1) * (q > 1.0)
        return p, n, np.stack((z, level, wet, fresh, burn, firm), -1), lie

    @staticmethod
    def from_line(x, y, line):
        at = mud.spline(line, 160)
        return np.sqrt(np.min([(x - a) ** 2 + (y - b) ** 2 for a, b in at], 0))


#: The carts' road to the way, and the troops' road along the trench.
ROAD = [(-470, -900), (-330, -420), (40, -130), (420, 0), (610, 140), (640, 420), (560, 760), (420, 1150)]
ROAD2 = [(-120, -900), (20, -420), (290, -170), (560, 20), (690, 170), (690, 430), (760, 760), (960, 1150)]
ALONG = [(-1700, 20), (-1000, 40), (-400, -60), (160, -250), (700, -330), (1500, -300)]
ALONG2 = [(-1700, 800), (-700, 830), (100, 770), (700, 690), (1500, 760)]


def where_people_walked(rng):
    steps = mud.Steps(LOW - 80, HIGH + 80)
    far = [(-1500, 130), (-900, 95), (-300, 110), (120, 60), (420, 60), (640, 180), (640, 620), (500, 1100)]

    def moved(line, by):
        return mud.spline(np.asarray(line, float) + rng.normal(0, by, (1, 2)) + rng.normal(0, by * 0.35, (len(line), 2)))

    # TO THE WAY, along the brim, over it, and back.
    for _ in range(9):
        steps.row(rng, moved(far, 42), back=rng.random() < 0.3)
    for _ in range(4):
        steps.row(rng, moved([(-250, -700), (-120, -260), (160, -20), (480, 90), (660, 200), (700, 620), (760, 1100)], 55), back=rng.random() < 0.3)
    for _ in range(5):
        steps.row(rng, moved([(-1500, -180), (-800, -40), (-300, 40), (200, -120), (900, -60), (1500, -20)], 75), back=rng.random() < 0.5)
    for _ in range(3):
        steps.row(rng, moved([(-900, -500), (-330, -130), (-200, 60), (-500, 130)], 40))
    for _ in range(6):
        steps.row(rng, moved([(-1500, 700), (-700, 720), (200, 660), (560, 700), (1500, 690)], 60), back=rng.random() < 0.5)
    # WHERE A SQUAD STOOD: close, all turned one way, shuffled on the spot.
    for middle, wide, deep, many in (((-780, 20), 300, 110, 160), ((930, 60), 230, 120, 120), ((-350, 800), 330, 120, 160)):
        for _ in range(many):
            x, y = np.asarray(middle) + rng.uniform(-1, 1, 2) * (wide, deep)
            steps.put(x, y, np.pi / 2 + rng.normal(0, 0.45), rng.uniform(0.35, 0.8), rng.choice((-1, 1)), rng.random() < 0.4, (1, 2))
    # OLD STEPS of thousands, thickest where many pass.
    low, high = steps.low, HIGH + 60
    for _ in range(int(np.prod(high - low) / 900)):
        x, y = rng.uniform(low, high)
        busy = 0.44 + 0.55 * noise(np.array((x, y, 0.0)), 300, 71) + 0.3 * noise(np.array((x, y, 0.0)), 90, 72)
        if rng.random() < busy:
            steps.put(x, y, rng.choice((0, 0, np.pi, np.pi / 2, np.pi / 2)) + rng.normal(0, 0.6), rng.uniform(0.28, 0.75), rng.choice((-1, 1)), True, (0, 1))
    return steps


def wheel_lays(xs, ys):
    """Three lays of tracks; in each, tracks may lie beside each other but not cross."""
    lays = [[(ROAD, 1.0)], [(ALONG, 0.95), (ALONG2, 0.8)], [(ROAD2, 0.6)]]
    return [mud.tracks([(mud.spline(line), strong) for line, strong in lay], xs, ys) for lay in lays]


def clouds(x, y):
    """The sky over the field, as the water shows it: heavy clouds, torn open here and there."""
    p = np.stack((np.asarray(x, float), np.asarray(y, float), 0 * np.asarray(x, float)), -1)
    n = 0.5 + 0.5 * (0.6 * noise(p, 900, 91) + 0.3 * noise(p, 380, 92) + 0.16 * noise(p, 150, 93))
    return mud.mix(np.array((0.30, 0.335, 0.40)), np.array((1.15, 1.22, 1.32)), soft(n, 0.42, 0.72))


def _strip(args):
    k, folder, xs, ts = args
    made = dict(np.load(folder / "tiles.npz"))
    own = np.load(folder / "floor.npz")
    steps = mud.Steps((0, 0), (40, 40))
    steps.low, steps.squares = own["steps_low"], own["squares"]
    g = Ground()
    x, t = np.meshgrid(xs, ts)
    fx, ft = (x - own["xs"][0]) / (own["xs"][1] - own["xs"][0]) + 0.5, (t - own["ts"][0]) / (own["ts"][1] - own["ts"][0]) + 0.5
    p = mud.read(own["p"], fx, ft, False)
    way = p - EYE
    way /= np.linalg.norm(way, axis=-1, keepdims=True)
    down = np.radians(60)
    ahead = way @ np.array((0, np.cos(down), -np.sin(down)))
    seen = (np.abs(way[..., 0]) < 1.08 * ahead) & (np.abs(way @ np.array((0, np.sin(down), np.cos(down)))) < 0.64 * ahead)
    out = np.zeros((*x.shape, 10), np.float32)
    out[..., :3], out[..., 5] = 0.05, 1
    if seen.any():
        n = mud.read(own["n"], fx, ft, False)[seen]
        fields, lie = mud.read(own["fields"], fx, ft, False)[seen], g.cut(t)[2][seen]
        ruts = [mud.read(own[a], (x - own["xs"][0]) / GRID + 0.5, (p[..., 1] - own["ys"][0]) / GRID + 0.5, False)[seen] for a in ("ruts0", "ruts1", "ruts2")]
        colour, gx, gy, rough, mirrored, depth = mud.shade(made, {"steps": steps}, p[seen][:, 0], p[seen][:, 1], lie, fields, ruts, way[seen], clouds)
        ax = np.stack((n[:, 2], 0 * gx, -n[:, 0]), -1)
        ax /= np.linalg.norm(ax, axis=-1, keepdims=True)
        ay = np.cross(n, ax)
        water = soft(depth, 0, 0.25)[:, None]
        n = n - gx[:, None] * ax - gy[:, None] * ay
        n = n / np.linalg.norm(n, axis=-1, keepdims=True) * (1 - water) + np.array((0, 0, 1)) * water
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        out[seen] = np.concatenate((colour, n, rough[:, None], mirrored), -1)
    return k, out.astype(np.float16)


def png(path, a):
    from PIL import Image

    Image.fromarray((np.clip(a[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(path, compress_level=2)


def screen(c):
    return np.where(c <= 0.0031308, 12.92 * c, 1.055 * np.clip(c, 1e-9, 1) ** (1 / 2.4) - 0.055)


def mesh_of(g):
    """Wide squares where the ground is flat, close rows where it dips: (corners, x and run of each, faces)."""
    xs50, start = np.arange(LOW[0], HIGH[0] + 1, 50.0), 0
    # ROWS OF THE TRENCH where its cut bends, never further apart than 40 cm.
    s, (y, z, _) = np.linspace(0, g.long, 1200), g.cut(np.linspace(0, g.long, 1200) + g.begin)
    line, rows = np.stack((y, z), 1), [0, len(s) - 1]
    while True:
        rows.sort()
        worst, at = 0, None
        for a, b in zip(rows[:-1], rows[1:], strict=True):
            if b - a < 2:
                continue
            q = line[a : b + 1]
            way = (q[-1] - q[0]) / max(np.linalg.norm(q[-1] - q[0]), 1e-9)
            off = np.abs((q - q[0]) @ np.array((-way[1], way[0]))) + 1.6 * (s[b] - s[a] > 40)
            if off.max() > worst:
                worst, at = off.max(), a + (int(off.argmax()) if off.max() > 1.7 else (b - a) // 2)
        if worst < 1.4:
            break
        rows.append(at)
    strip = s[rows] + g.begin
    cx, cy, r, _ = CRATER
    flat_low, flat_high = np.linspace(LOW[1], strip[0], 13), np.linspace(strip[-1], g.end, 11)
    hole_x, hole_y = (xs50[np.searchsorted(xs50, cx - 1.7 * r)], xs50[np.searchsorted(xs50, cx + 1.7 * r)]), (flat_low[0], flat_low[np.searchsorted(flat_low, cy + 1.75 * r)])
    close = np.arange(LOW[0], HIGH[0] + 1, 50 / 3)
    patches = [(close, strip), (xs50, flat_high), (np.arange(hole_x[0], hole_x[1] + 1, 50 / 3), np.linspace(*hole_y, 1 + 3 * int(np.searchsorted(flat_low, hole_y[1])))),
               (xs50[xs50 <= hole_x[0]], flat_low), (xs50[xs50 >= hole_x[1]], flat_low), (xs50[(xs50 >= hole_x[0]) & (xs50 <= hole_x[1])], flat_low[flat_low >= hole_y[1]])]
    corners, runs, faces, count = [], [], [], {}
    for name, (a, b) in zip(("trench", "flat", "crater", "flat", "flat", "flat"), patches, strict=True):
        if len(a) < 2 or len(b) < 2:
            continue
        x, t = np.meshgrid(a, b)
        p, _, q = g.at(x, t)
        level = np.where(q < 1.02, -25.0, np.where((t > g.begin + 60) & (t < g.begin + g.long - 60), WATER_BELOW, -1e3))
        p[..., 2] = np.maximum(p[..., 2], level)
        i = np.arange((len(b) - 1) * len(a)).reshape(len(b) - 1, len(a))[:, :-1].ravel() + start
        faces.append(np.stack((i, i + 1, i + 1 + len(a), i + len(a)), 1))
        corners.append(p.reshape(-1, 3))
        runs.append(np.stack((x, t), -1).reshape(-1, 2))
        start += x.size
        count[name] = count.get(name, 0) + 2 * len(i)
    return np.vstack(corners), np.vstack(runs), np.vstack(faces), count | {"rows of the trench": len(strip)}


def numbers(folder, step=0.5):
    from multiprocessing import Pool

    folder.mkdir(parents=True, exist_ok=True)
    np.savez(folder / "tiles.npz", **mud.pictures())
    g = Ground()
    xs, ts = np.arange(LOW[0] - 50, HIGH[0] + 51, GRID), np.arange(LOW[1] - 50, g.end + 51, GRID / 3)
    p, n, fields, _ = g.fields(xs, ts)
    ys = np.arange(LOW[1] - 50, HIGH[1] + 51, GRID)
    lays = wheel_lays(xs, ys)
    steps = where_people_walked(np.random.default_rng(SEED))
    np.savez(folder / "floor.npz", xs=xs, ts=ts, ys=ys, p=p, n=n, fields=fields, ruts0=lays[0], ruts1=lays[1], ruts2=lays[2], steps_low=steps.low, squares=steps.squares)
    a, b = np.arange(LOW[0] + step / 2, HIGH[0], step), np.arange(LOW[1] + step / 2, g.end, step)
    with Pool(4) as pool:
        parts = [o for _, o in sorted(pool.imap_unordered(_strip, [(k, folder, a, t) for k, t in enumerate(np.array_split(b, 40))]), key=lambda v: v[0])]
    whole = np.vstack(parts).astype(np.float32)
    png(folder / "look_colour.png", screen(whole[..., :3]))
    png(folder / "look_normal.png", whole[..., 3:6] / 2 + 0.5)
    png(folder / "look_rough.png", whole[..., 6])
    png(folder / "look_sky.png", screen(whole[..., 7:] * 4))
    corners, runs, faces, count = mesh_of(g)
    np.savez(folder / "mesh.npz", corners=corners, uv=(runs - LOW) / (np.array((HIGH[0], g.end)) - LOW), faces=faces)
    told = {"triangles": count, "prints": int((steps.squares[..., 3] > 0).sum()), "picture": whole.shape[:2]}
    (folder / "numbers.json").write_text(json.dumps(told))
    print(told)


# the scene ----------------------------------------------------------------------------------------------------------------------------


def scene(folder, name, wide=2560, samples=96, sun=6.4, sky=0.5, **more):
    import blender_kit as kit
    import void_town as town
    import void_town_parts as parts
    import war_field_looks as looks
    import war_field_parts as own
    from mathutils import Vector
    from void_town_parts import Heap, turns

    bpy = kit.bpy
    kit.fresh_scene()
    kit.use_graphics_card(int(samples))
    bpy.context.scene.render.threads_mode, bpy.context.scene.render.threads = "FIXED", 4
    g, made, fl = Ground(), np.load(folder / "mesh.npz"), np.load(folder / "floor.npz")
    rng = np.random.default_rng(23)

    def image(n, file, colour):
        node = n.tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(folder / file))
        if not colour:
            node.image.colorspace_settings.name = "Non-Color"
        return node.outputs[0]

    n = kit.Nodes("ground")
    bend = n.tree.nodes.new("ShaderNodeNormalMap")
    bend.space = "OBJECT"
    n.put(bend.inputs["Color"], image(n, "look_normal.png", False))
    n.set(Base_Color=image(n, "look_colour.png", True), Roughness=image(n, "look_rough.png", False), Normal=bend.outputs[0], Specular_IOR_Level=0.35)
    n.set(Emission_Color=image(n, "look_sky.png", True), Emission_Strength=0.25)
    m = bpy.data.meshes.new("ground")
    m.from_pydata(made["corners"].tolist(), [], made["faces"].tolist())
    layer, which = m.uv_layers.new(name="place"), np.empty(len(m.loops), int)
    m.loops.foreach_get("vertex_index", which)
    layer.data.foreach_set("uv", made["uv"][which].astype(np.float32).ravel())
    m.polygons.foreach_set("use_smooth", np.ones(len(m.polygons), bool))
    m.materials.append(n.material)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("ground", m))

    materials, heaps = looks.all_looks(), {}

    def heap(key):
        return heaps.setdefault(key, Heap(grain=key in ("wood", "sackcloth", "bark", "cut", "wicker", "rope")))

    def z_at(x, y):
        """The ground's height outside the trench."""
        x, y = np.asarray(x, float), np.asarray(y, float)
        return g.at(x, np.where(y > NEAR + 235, y + g.more, y))[0][..., 2]

    # THE TRENCH: boards or wickerwork on both sides, posts, struts, boards to walk on over the water ---------------------------------
    near, far = NEAR + 17.0, NEAR + 255.0
    for u in np.arange(-1508, 1400, 232.0):
        for s, y in ((1, near), (-1, far)):
            kind = "boards" if WAY[0] - 232 < u < WAY[1] or rng.random() < 0.55 else "hurdle"
            if s < 0 and u in (-580.0, -348.0):
                kind = ("hurdle", "boards")[int(u == -348)]
            if kind == "hurdle":
                own.hurdle(heap("wicker"), rng, (u + 3, y + 3 * s), (u + 229, y + 3 * s), FOOT - 16, -FOOT + 8)
            else:
                for z in np.arange(-FOOT + 14, -9, 25.0):
                    if rng.random() < 0.05:
                        continue
                    turn = turns(rng.normal(0, 0.05, 1), rng.normal(0, 0.012, 1), rng.normal(0, 0.012, 1))
                    parts.blocks(heap("wood"), "trench board", rng, (u + 116, y + rng.uniform(-2, 2), z + rng.normal(0, 1.2)), (rng.uniform(112, 121), 2.6, 11.6), turn, 0.9, 0.8, 6)
            for t in (0.03, 0.5, 0.97):
                x, yy, high = u + 232 * t, y + 9 * s, -1 + rng.uniform(-6, 12)
                own.logs(heap("bark"), heap("cut"), "trench post", rng, (x, yy, -FOOT - 12), (x + rng.normal(0, 3), yy + rng.normal(0, 3), high), rng.uniform(6.2, 8.4), 0)
                if s < 0 and t == 0.5 and not (WAY[0] - 60 < x < WAY[1] + 60) and rng.random() < 0.72:
                    own.logs(heap("bark"), heap("cut"), "strut", rng, (x, yy, high - 30), (x + rng.normal(0, 10), near + 7, high - 34 + rng.normal(0, 7)), 6.6, 0)
        for x in np.arange(4, 232, 15.5):
            if rng.random() < 0.07:
                continue
            at = (u + x, NEAR + 176 + rng.normal(0, 2), WATER_BELOW + 7 + rng.normal(0, 0.8))
            parts.blocks(heap("wood"), "duckboard", rng, at, (rng.uniform(5.6, 6.9), rng.uniform(43, 48), 1.7), turns(rng.normal(0, 0.03, 1), rng.normal(0, 0.03, 1), rng.normal(0, 0.035, 1)), 0.7, 0.5, 4)

    # THE WAY: three bridges side by side, each laid by other hands ------------------------------------------------------------------
    third = (WAY[1] - WAY[0]) / 3
    for k in range(3):
        middle, half, v = WAY[0] + third * (k + 0.5) + rng.normal(0, 3), third / 2 - 5, NEAR + 136 + rng.normal(0, 9)
        for s in (-0.76, -0.26, 0.24, 0.76):
            own.logs(heap("bark"), heap("cut"), "bridge log", rng, (middle + s * half, v - 205, -3.0), (middle + s * half + rng.normal(0, 5), v + 205, -3.0), rng.uniform(10, 12), 0)
        y = v - 186.0
        while y < v + 186:
            w = rng.uniform(17, 27)
            if rng.random() > 0.045:
                turn = turns(rng.normal(0, 0.02, 1), rng.normal(0, 0.014, 1), rng.normal(0, 0.03, 1))
                short = rng.uniform(0.2, 0.35) if rng.random() < 0.08 else 0
                parts.blocks(heap("wood"), "bridge plank", rng, (middle + rng.normal(0, 6) + short * half, y + w / 2, 10.6 + rng.normal(0, 0.8)), ((1 - short) * half + rng.uniform(-7, 6), w / 2 - 0.8, 2.6), turn, 0.9, 1.1, 6)
            y += w
        for s in (-1, 1):
            own.logs(heap("bark"), heap("cut"), "bridge log", rng, (middle + s * (half - 8), v - 176, 16.5), (middle + s * (half - 8), v + 172, 17), 5.0, 0)

    # ON THE BANK: baskets of earth in threes, stakes between --------------------------------------------------------------------------
    def basket(x, y, high=74.0):
        z = float(z_at(x, y)) - 12
        own.gabion(heap("wicker"), rng, np.array((x, y, z)), rng.uniform(31, 34), high, rng.normal(0, 0.04, 2))
        k = 46
        r, a = 27 * np.sqrt(rng.random(k)), rng.uniform(0, 6.28, k)
        size = np.clip(3.4 * (rng.random(k) + 0.03) ** (-1 / 2.2), 3.4, 12)
        parts.rocks(heap("clod"), "clod", rng, np.c_[x + r * np.cos(a), y + r * np.sin(a), z + high - 6 + 9 * (1 - (r / 27) ** 2) + size * 0.1], size, 4, 0.8)
        parts.lathe(heap("clod"), "clod", rng, [(29, high - 34), (29.5, high - 8), (20, high + 1), (8, high + 4), (0.5, high + 5)], (x, y, z), None, 20)

    for first in (-890, -60, 1230):
        for k in range(3):
            basket(first + 71 * k + rng.normal(0, 3), NEAR + 330 + rng.normal(0, 5))
    x = np.concatenate((np.arange(-610, -130, 74.0), np.arange(-1390, -930, 88.0)))
    x = x + rng.normal(0, 7, len(x))
    foot = np.c_[x, np.full(len(x), NEAR + 352.0) + rng.normal(0, 7, len(x)), np.full(len(x), -10.0)]
    top = np.c_[x + rng.normal(0, 8, len(x)), foot[:, 1] + 48 + rng.normal(0, 7, len(x)), rng.uniform(88, 112, len(x))]
    own.logs(heap("bark"), heap("cut"), "stake", rng, foot, top, rng.uniform(5.6, 7.8, len(x)), 30)

    # SMALL THINGS ------------------------------------------------------------------------------------------------------------------------
    area = np.prod(HIGH - LOW) / 1e6
    p = rng.uniform(LOW + 20, HIGH - 20, (int(8200 * area), 2))
    row = (p[:, 1] > NEAR - 8) & (p[:, 1] < NEAR + 278)
    over = crossed(p[:, 0]) > 0
    p = p[~(row | (over & (p[:, 1] > NEAR - 70) & (p[:, 1] < NEAR + 345)))]
    z = z_at(*p.T)
    i = np.clip(((p - (fl["xs"][0], fl["ts"][0])) / (GRID, GRID / 3)), 0, None)
    i[:, 1] += np.where(p[:, 1] > NEAR + 235, g.more / (GRID / 3), 0)
    f = mud.read(fl["fields"], i[:, 0] + 0.5, i[:, 1] + 0.5, False)
    roads = np.max([mud.read(fl[k][..., 5:], (p[:, 0] - fl["xs"][0]) / GRID + 0.5, (p[:, 1] - fl["ys"][0]) / GRID + 0.5, False)[:, 0] for k in ("ruts0", "ruts1", "ruts2")], 0)
    dry, dug, luck, flat = z - f[:, 1], f[:, 3], rng.random(len(p)), np.c_[p, 0 * z]
    clump = 0.5 + 0.7 * noise(flat, 190, 61) + 0.35 * noise(flat, 60, 62)
    want = luck < 0.05 + 0.08 * clump + 0.40 * dug
    size = np.clip(1.4 * (rng.random(want.sum()) + 2e-3) ** (-1 / 2.3), 1.4, 9.0)
    kind = rng.random(want.sum()) < 0.70
    parts.rocks(heap("clod"), "clod", rng, np.c_[p[want], z[want] + 0.12 * size][kind], size[kind] * 1.15, 2, 0.75, 7)
    parts.rocks(heap("rubble"), "stone", rng, np.c_[p[want], z[want] + 0.05 * size][~kind], size[~kind] * 0.9, 2, 0.7, 7)
    want = (luck < 2.2 * np.clip(clump - 0.56, 0, 1) ** 1.3) & (f[:, 4] < 0.12) & (roads < 0.15) & (dry > 1) & (dug < 0.4)
    parts.grass(heap("grass"), rng, np.c_[p[want], z[want] - 1.5], rng.uniform(7, 17, want.sum()), 15, 9)
    want = (rng.random(len(p)) < 0.08 * clump) & (dry > -1)
    k = int(want.sum())
    a, long = rng.uniform(0, np.pi, k), rng.uniform(5, 14, k)
    way, at = np.c_[np.cos(a), np.sin(a), 0.05 * rng.normal(size=k)] * long[:, None], np.c_[p[want], z[want] + 0.6]
    own.rods(heap("grass"), "straw", rng, np.stack((at - way, at + way), 1), rng.uniform(0.25, 0.5, k), 4, tone=rng.uniform(0.3, 1, k), ends=False)
    want = rng.random(len(p)) < 0.010 + 0.05 * (f[:, 4] > 0.3)
    k = int(want.sum())
    parts.blocks(heap("wood"), "splinter", rng, np.c_[p[want], z[want] + 0.6], np.c_[rng.uniform(4, 17, k), rng.uniform(0.7, 2.2, k), rng.uniform(0.4, 1.0, k)], turns(rng.normal(0, 0.1, k), rng.normal(0, 0.1, k), rng.uniform(0, 6.28, k)), 0.3, 0.6, 2)
    # Loose boards, a broken spear and a shield, pressed into the mud.
    for x, y, a in ((-330, -200, 0.4), (-300, -182, 0.55), (-345, -168, 0.2), (760, -60, -0.3), (775, -38, -0.12), (-980, 650, 0.1)):
        parts.blocks(heap("wood"), "plank", rng, (x, y, float(z_at(x, y)) + 1.0), (rng.uniform(55, 95), rng.uniform(8, 12), 1.8), turns(rng.normal(0, 0.03, 1), rng.normal(0, 0.03, 1), np.array([a])), 0.8, 1.0, 6)
    for x, y, a, r in ((330, -230, 0.3, 36.0), (-620, 118, 1.2, 38.0)):
        tilt, at = turns(np.array([0.09]), np.array([-0.07]), np.array([a]))[0], (x, y, float(z_at(x, y)) + 2.0)
        parts.lathe(heap("wood"), "lost shield", rng, [(1, 2.2), (r * 0.6, 1.4), (r, -1.5), (r, -3.4), (1, -2)], at, tilt, 34)
        parts.lathe(heap("iron"), "lost shield", rng, [(r - 2.6, 0.2), (r + 0.6, -0.4), (r + 0.9, -3.4), (r - 1, -4)], at, tilt, 40)
        parts.lathe(heap("steel"), "lost shield", rng, [(11, 2.3), (10.4, 3.6), (7.6, 4.6), (6, 8.4), (2.6, 10.6), (0.2, 11)], at, tilt, 20)
    c, w = np.array((-90.0, -290.0, float(z_at(-90, -290)) + 2.2)), np.array((80.0, 34.0, 1.0))
    own.rods(heap("wood"), "broken spear", rng, np.array([[c - w, c, c + w]]), 1.7, 7)

    for key, h in heaps.items():
        corners, faces, tone = h.all()
        k = len(tone)
        layers = {"tone": tone, "burn": np.zeros(k)}
        if key == "clod":
            layers |= {"wet": np.full(k, 0.22), "hollow": np.full(k, 0.12), "fresh": np.full(k, 0.65), "water": np.zeros(k)}
        thing = town.fast_mesh(key, corners, faces, materials[{"clod": "mud"}.get(key, key)], 0 if key == "grass" else 48, **layers)
        if h.grain is not None:
            thing.data.attributes.new("grain", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.vstack(h.grain).astype(np.float32).ravel())
    (folder / f"{name}.json").write_text(json.dumps({key: {a: [int(h.pieces[a]), int(h.triangles[a])] for a in h.pieces} for key, h in heaps.items()}, indent=1))

    before = set(bpy.context.scene.objects)
    town.wanderer(np.array((0.0, 0.0)), 2.6, materials, False)
    for o in set(bpy.context.scene.objects) - before:
        o.location.z += float(z_at(0, 0))
    # ONE SUN AND ONE SKY, as the game has them.
    lamp = bpy.data.lights.new("sun", "SUN")
    lamp.angle, lamp.energy, lamp.color = np.radians(1.3), sun, (1.0, 0.92, 0.80)
    thing = bpy.data.objects.new("sun", lamp)
    thing.rotation_euler = Vector(mud.SUN).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(thing)
    kit.background((0.76, 0.83, 1.0), sky)
    bpy.context.scene.world.cycles_visibility.glossy = False
    kit.game_camera(800, (0, 0, 90))
    bpy.context.scene.camera.data.clip_end = 200000
    kit.picture(folder / f"{name}.png", (int(wide), int(wide) * 9 // 16))


if __name__ == "__main__":
    if "--" in sys.argv:
        where, label, *rest = sys.argv[sys.argv.index("--") + 1 :]
        scene(pathlib.Path(where), label, **{k: float(v) for k, v in (r.split("=") for r in rest)})
    else:
        numbers(pathlib.Path(sys.argv[2]), *(float(a) for a in sys.argv[3:]))
