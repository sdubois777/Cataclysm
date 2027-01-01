"""What lies below the hill: the player's city and War's army before it, in squares, with towers, tents and trenches that creep towards the wall.

As the city itself (`void_town_city.py`) it is A PICTURE WITH DEPTH: every surface shines by itself. In the game it would be one flat picture beyond the
edge. Lengths are METRES OF THE CITY; its gate and the army are on the side towards us (-y).
"""

from __future__ import annotations

import functools

import numpy as np
import void_town_city as city
from field import noise
from void_town_parts import Heap, blocks, lathe, turns

HAZE = (0.066, 0.072, 0.083)


def tents(cloth, shade, rng, middle, angle, rows, count):
    """A camp in straight rows: small tents, all with their ridges one way."""
    i, j = (a.ravel() for a in np.meshgrid(np.arange(count), np.arange(rows), indexing="ij"))
    n = len(i)
    c, s = np.cos(angle), np.sin(angle)
    x, y = (i - (count - 1) / 2) * 10.5 + rng.normal(0, 1.0, n), (j - (rows - 1) / 2) * 14.5 + rng.normal(0, 1.1, n)
    at = np.c_[middle[0] + c * x - s * y, middle[1] + s * x + c * y, np.zeros(n)]
    keep = rng.random(n) > 0.16
    city.gables(cloth, "far tent", rng, at[keep], np.array((3.6, 2.5)) * rng.uniform(0.8, 1.25, (int(keep.sum()), 1)), rng.uniform(2.4, 3.6, int(keep.sum())), angle + np.pi / 2 + rng.normal(0, 0.10, int(keep.sum())), rng.uniform(0.3, 1, int(keep.sum())))
    blocks(shade, "far shadow", rng, at[keep] + (1.6, -0.3, 0.05), (2.9, 3.8, 0.02), None, 0.02, 0, 1, tone=0.0)


def block_of_men(steel, cloth, rng, middle, files, ranks, angle):
    """One company: men in files and ranks, a standard before them."""
    i, j = (a.ravel() for a in np.meshgrid(np.arange(files), np.arange(ranks), indexing="ij"))
    n = len(i)
    c, s = np.cos(angle), np.sin(angle)
    x, y = (i - (files - 1) / 2) * 2.5 + rng.normal(0, 0.10, n), (j - (ranks - 1) / 2) * 2.9 + rng.normal(0, 0.12, n)
    p = np.c_[middle[0] + c * x - s * y, middle[1] + s * x + c * y]
    turn = turns(0 * x, 0 * x, np.full(n, angle))
    blocks(steel, "far soldier", rng, np.c_[p, np.full(n, 1.5)], (0.52, 0.36, 1.5), turn, 0.05, 0, 1, tone=rng.uniform(0.15, 1, n))
    front = j == ranks - 1
    blocks(cloth, "far shield", rng, np.c_[p[front] + np.array((-s, c)) * 0.7, np.full(int(front.sum()), 1.2)], (0.85, 0.14, 1.1), turn[front], 0.05, 0, 1, tone=rng.uniform(0.1, 0.5, int(front.sum())))
    at = np.array(middle) + np.array((-s, c)) * (ranks * 1.45 + 5)
    blocks(steel, "far standard", rng, (*at, 5.0), (0.16, 0.16, 5.0), None, 0.05, 0, 1, tone=0.4)
    blocks(cloth, "far standard", rng, (*at, 8.0), (1.5, 0.12, 2.1), turns(np.zeros(1), np.zeros(1), np.array([angle])), 0.05, 0, 1, tone=0.6)


def far_tower(wood, rng, at, angle):
    """A siege tower on its way to the wall."""
    turn = turns(np.zeros(1), np.zeros(1), np.array([angle]))
    for z, w in zip((3.5, 9.5, 15.5, 21.0), (5.6, 5.0, 4.4, 3.9), strict=True):
        blocks(wood, "far tower", rng, (*at, z), (w, w * 1.1, 2.9), turn, 0.1, 0, 1, tone=rng.uniform(0.35, 1))
        blocks(wood, "far tower", rng, (*at, z - 3.0), (w + 0.5, w * 1.1 + 0.5, 0.35), turn, 0.1, 0, 1, tone=0.1)
    blocks(wood, "far tower", rng, (*(np.array(at) + 4.6 * np.array((-np.sin(angle), np.cos(angle)))), 25.0), (3.2, 0.35, 3.4), turn, 0.1, 0, 1, tone=0.9)


def burning(p, hit):
    """How much of a fire's light falls on each place: strongest in the quarter that burns, torn at its rim."""
    near = np.exp(-((np.linalg.norm(p[:, None, :2] - hit[None], axis=-1) / 40) ** 2)).max(1)
    return np.clip(near * (1.0 + 1.1 * noise(np.c_[p[:, :2], 0 * p[:, 0]], 16, 8)), 0, 1)


def sparks(rng, heap, at, count, wide, high):
    """Sparks that rise with the smoke and lean with the wind."""
    t = rng.random(count) ** 1.6
    x = at[0] + rng.normal(0, 1, count) * wide * (0.5 + 0.6 * t) + 0.55 * high * t**1.3
    y = at[1] + rng.normal(0, 1, count) * wide * (0.5 + 0.6 * t)
    blocks(heap, "spark", rng, np.c_[x, y, 6 + high * t], np.outer(rng.uniform(0.07, 0.17, count), (1.6, 1, 1.2)), None, 0.1, 0, 1, tone=0.5)


def ribbon(heap, name, rng, line, wide, z=0.25, tone=0.5):
    """A flat band along a line: a trench, or the earth beside it."""
    way = np.gradient(line, axis=0)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    side = np.stack((-way[:, 1], way[:, 0]), 1) * np.broadcast_to(np.asarray(wide, float), (len(line),))[:, None] / 2
    p = np.stack((np.c_[line - side, np.full(len(line), z)], np.c_[line + side, np.full(len(line), z)]), 1).reshape(-1, 3)
    heap.add(name, p, np.array([(2 * k, 2 * k + 2, 2 * k + 3, 2 * k + 1) for k in range(len(line) - 1)]), tone)


def crowded(there, p, angle, half):
    """Whether a roof at `p` would cut into one of those that are `there`: the two measured along and across the new one."""
    off = there[:, :2] - p
    along, across = np.abs(off @ (np.cos(angle), np.sin(angle))), np.abs(off @ (-np.sin(angle), np.cos(angle)))
    a = np.abs(np.cos(there[:, 2] - angle)), np.abs(np.sin(there[:, 2] - angle))
    return ((along < half + 0.94 * (a[0] * there[:, 3] + a[1] * there[:, 4]) - 0.8) & (across < 5.4 + 0.94 * (a[1] * there[:, 3] + a[0] * there[:, 4]) - 0.8)).any()


def rows_of_houses(rng, lines, seed, water, park):
    """Terraces along every street and behind it: houses wall to wall under one long roof. As `city.houses` gives them, one row for each roof."""
    every = np.vstack([line for line, _ in lines])
    owner = np.concatenate([np.full(len(line), k) for k, (line, _) in enumerate(lines)])
    wide_of = np.array([wide for _, wide in lines])
    out = np.zeros((6000, 6))
    n = 0
    for behind in range(4):
        for at_street, (line, street) in enumerate(lines):
            for side in (-1, 1):
                way = np.gradient(line, axis=0)
                way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
                row = line + side * np.c_[-way[:, 1], way[:, 0]] * (street + 6.3 + 16.5 * behind)
                step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(row, axis=0), axis=1))]
                s, left, tall = 3.0, 0, 0.0
                while s < step[-1] - 5 and n < len(out):
                    if left == 0:
                        # An alley after every few roofs; the roofs between two alleys are about equally high.
                        s, left, tall = s + 3.6, int(rng.integers(2, 5)), rng.uniform(5.0, 8.0)
                    left -= 1
                    wide = rng.uniform(11.0, 21.0)
                    a, b = (np.array([np.interp(x, step, row[:, i]) for i in (0, 1)]) for x in (s, s + wide))
                    s += wide
                    p, along = (a + b) / 2, b - a
                    if np.linalg.norm(along) < 0.6 * wide:
                        continue
                    far, turn = np.hypot(*p), np.arctan2(p[1], p[0])
                    if far > city.wall_at(np.array(turn), seed) - 12 or far < 56:
                        continue
                    gap = np.linalg.norm(every - p, axis=1) - wide_of[owner]
                    if gap.min() < 5.6 or gap[owner != at_street].min() < 0.42 * wide or np.linalg.norm(water - p, axis=1).min() < 17 or np.hypot(*((p - park) / (62, 46))) < 1:
                        continue
                    # Two in one row touch at their ends; any other two stay apart by their depth and half of the longer one's length.
                    if n and crowded(out[:n], p, np.arctan2(along[1], along[0]), wide / 2):
                        continue
                    out[n] = (*p, np.arctan2(along[1], along[0]), wide / 2 + 0.05, 5.4, tall + rng.uniform(-0.35, 0.35))
                    n += 1
    return out[:n]


def steep(gables, heap, name, rng, at, half, high, angle, tone):
    """Roofs a third steeper and nearly of one colour: light and shadow show their two slopes, not the patchwork of their tiles."""
    gables(heap, name, rng, at, half, 1.30 * np.asarray(high), angle, 0.34 + 0.34 * np.asarray(tone) if np.ndim(tone) else tone)


def keep(walls, roofs, lights, rng, angle):
    """THE KEEP on its mound in the middle: a square tower with a turret at each corner, a hall beside it, and a wall with five towers round both."""
    def turn(a):
        return turns(np.zeros(1), np.zeros(1), np.array([a]))[0]

    own = turn(angle)

    def put(x, y, z=0.0):
        return np.r_[(own @ (x, y, 0))[:2], z]

    lathe(walls, "keep mound", rng, [(47, 0), (41, 5.5), (0.2, 6.5)], (0, 0, 0), None, 30, tone=0.25)
    ring = 2 * np.pi * (np.arange(5) + 0.2) / 5
    q = np.stack((np.cos(ring), np.sin(ring)), 1) * 38
    for a, b in zip(q, np.roll(q, -1, 0), strict=True):
        way = b - a
        blocks(walls, "keep wall", rng, put(*(a + b) / 2, 11.5), (np.linalg.norm(way) / 2, 1.6, 6.5), turn(angle + np.arctan2(way[1], way[0]))[None], 0.1, 0, 1, tone=0.75)
        lathe(walls, "keep tower", rng, [(5.0, 4), (5.0, 24), (5.8, 24.6), (5.8, 27), (0.2, 27)], put(*a), None, 12, tone=0.9)
        lathe(roofs, "keep roof", rng, [(6.1, 26.6), (0.2, 39)], put(*a), None, 12, tone=0.30)
    # THE TOWER stands far above everything else in the city.
    blocks(walls, "keep", rng, put(-6, 0, 36), (13.5, 13.5, 32), own[None], 0.2, 0, 1, tone=0.85)
    blocks(walls, "keep", rng, put(-6, 0, 69), (14.8, 14.8, 1.6), own[None], 0.1, 0, 1, tone=1.0)
    for x, y in ((-1, -1), (-1, 1), (1, -1), (1, 1)):
        high = 86 if (x, y) == (-1, 1) else 77
        lathe(walls, "keep turret", rng, [(4.6, 6), (4.6, high - 5), (5.4, high - 4.4), (5.4, high), (0.2, high)], put(-6 + 13.5 * x, 13.5 * y), None, 12, tone=0.95)
        lathe(roofs, "keep roof", rng, [(5.7, high - 0.4), (0.2, high + 13)], put(-6 + 13.5 * x, 13.5 * y), None, 12, tone=0.30)
    for k in range(4):
        # Its battlements.
        for x in np.arange(-10.5, 11, 4.2):
            a = own @ turn(k * np.pi / 2)
            blocks(walls, "keep", rng, put(-6, 0, 71.6) + a @ (x, 14.0, 0), (1.2, 0.8, 1.4), a[None], 0.05, 0, 1, tone=1.0)
    lathe(roofs, "keep roof", rng, [(15.5, 70.5), (0.2, 86)], put(-6, 0), turn(angle + np.pi / 4), 4, tone=0.30)
    # THE HALL with its long roof.
    blocks(walls, "keep hall", rng, put(20, 4, 13), (6.5, 17, 8), own[None], 0.1, 0, 1, tone=0.7)
    city.gables(roofs, "keep roof", rng, put(20, 4, 21)[None], np.array([(18, 7.4)]), np.array([7.5]), np.array([angle + np.pi / 2]), 0.42)


def build(rng, middle, deep, size, turn, fast_mesh, clay=None):
    """The city with its middle at `middle`, its ground at the height `deep`, `size` cm for each metre, turned by `turn`; and the army before it."""
    import blender_kit as kit
    from void_town_looks import glow

    bpy = kit.bpy
    before = set(bpy.context.scene.objects)
    violet, city.HAZE = city.HAZE, HAZE
    # Here it is day: every surface is lighter than in the Void's night.
    dark_surface = city.surface
    day = {"city_roofs": ((0.016, 0.018, 0.021), (0.088, 0.080, 0.068)), "city_land": ((0.012, 0.0135, 0.0125), (0.108, 0.103, 0.088)), "city_walls": ((0.020, 0.020, 0.019), (0.092, 0.088, 0.080))}
    city.surface = lambda name, low, high: dark_surface(name, *day.get(name, (tuple(1.7 * c for c in low), tuple(1.7 * c for c in high))))
    # Three places where the city already burns.
    hit = np.array(((-118.0, -148.0), (128.0, -140.0), (-205.0, 62.0)))
    shared = city.houses, city.gables, city.cathedral
    city.houses, city.gables, city.cathedral = rows_of_houses, functools.partial(steep, shared[1]), keep
    # The houses still stand while they burn: no quarter is taken away, and the glow lies between their roofs.
    stood = city.build(rng, (0, 0), 0.0, 1.0, fast_mesh, np.array(((9e4, 9e4),)), clay)
    city.houses, city.gables, city.cathedral = shared
    steel, cloth, wood, dark, pale, fires, shade, canvas = (Heap() for _ in range(8))
    wall = -345.0
    # TRENCHES: three lines along the wall, and crooked ones between them that no gun can shoot along.
    lines = [-75.0, -135.0, -205.0]
    for k, y in enumerate(lines):
        x = np.linspace(-820, 820, 250)
        jog = 4.0 * np.sign(np.sin(x / 13.0))
        line = np.c_[x, wall + y + jog + 0.00022 * x**2]
        ribbon(pale, "far earth", rng, line + (0, 3.2), 6.0 + 3.5 * noise(np.c_[x, 0 * x, 0 * x + k], 19, 4), 0.35, 0.55)
        ribbon(dark, "far trench", rng, line, 3.6, 0.5, 0.0)
        if k:
            for x0 in (-560, -300, -90, 130, 330, 590):
                n = 9
                zig = np.array([(x0 + (15 if j % 2 else -15) + 6 * j, wall + y + (lines[k - 1] - y) * j / (n - 1)) for j in range(n)])
                fine = np.stack([np.interp(np.linspace(0, n - 1, 100), np.arange(n), zig[:, i]) for i in (0, 1)], 1)
                ribbon(pale, "far earth", rng, fine + (2.2, 0), 4.6, 0.35, 0.45)
                ribbon(dark, "far trench", rng, fine, 2.8, 0.5, 0.0)
    # COMPANIES in squares, in two lines, and columns that come up between them.
    companies = 0
    for y in (-172, -246, -290, -334):
        for x in np.arange(-812, 813, 58.0):
            if rng.random() < 0.86:
                at = np.array((x + 4.0, wall + y - 2.0 + 0.0002 * x * x))
                blocks(shade, "far shadow", rng, (at[0] - 1.0, at[1] + 0.8, 0.05), (18.6, 11.4, 0.02), None, 0.02, 0, 1, tone=0.0)
                block_of_men(steel, cloth, rng, (x + rng.normal(0, 1.5), wall + y + rng.normal(0, 1.5) + 0.0002 * x * x), 14, int(rng.choice((6, 8, 8))), 0.0)
                companies += 1
    for x, y in ((-330, -108), (-205, -98), (-40, -112), (75, -100), (215, -106), (345, -112)):
        far_tower(wood, rng, (x, wall + y), rng.normal(0, 0.04))
        ribbon(pale, "far earth", rng, np.array([(x + dx, wall + y - k * 26) for k, dx in enumerate((0, 1, -2, 0, 3))], float), 9.0, 0.30, 0.55)
    # ROADS trodden between the companies, from the camp to the lines.
    for x0 in np.arange(-783, 784, 116.0):
        y = np.linspace(-450, -140, 40)
        ribbon(pale, "far road", rng, np.c_[x0 + 7 * noise(np.c_[y, 0 * y, 0 * y + x0], 90, 3), wall + y + 0.0002 * x0 * x0], 6.5, 0.12, 0.30)
    # GUNS AND THROWERS in one row behind the second trench.
    for x in np.arange(-650, 651, 50.0):
        blocks(wood, "far engine", rng, (x, wall - 158, 2.2), (1.7, 5.0, 1.6), None, 0.1, 0, 1, tone=0.3)
        blocks(steel, "far engine", rng, (x, wall - 156, 4.2), (0.8, 4.6, 0.8), None, 0.1, 0, 1, tone=0.2)
        a = np.linspace(0.15, np.pi - 0.15, 12)
        ribbon(pale, "far earth", rng, np.c_[x + 8.5 * np.cos(a), wall - 158 + 8.5 * np.sin(a)], 3.0, 0.9, 0.9)
    for x, y, rows, count in tuple((x, -436 + rng.normal(0, 3), 6, 13) for x in np.arange(-680, 681, 170.0)):
        tents(canvas, shade, rng, (x, wall + y), 0.0, rows, count)
    # SHELL HOLES, thickest between the lines and the wall.
    n = 620
    q = np.c_[rng.uniform(-820, 820, n), wall - 20 - 330 * rng.random(n) ** 1.7]
    q = q[np.hypot(*q.T) > 352]
    for at in q:
        wide = float(np.clip(rng.lognormal(0.75, 0.5), 1, 7))
        a = np.linspace(0, 2 * np.pi, 11)[:-1]
        ring = np.c_[np.cos(a), np.sin(a)] * wide * rng.uniform(0.8, 1.2, (10, 1))
        for heap, grow, z, tone in ((pale, 1.45, 0.20, 0.5), (shade, 1.0, 0.24, 0.0)):
            heap.add("shell hole", np.c_[np.vstack((ring * grow, (0, 0))) + at, np.full(11, z)], np.array([(10, k, (k + 1) % 10, (k + 2) % 10) for k in range(0, 10, 2)]), tone)
    for x, y in ((-205, -98), (215, -106)):
        # Their own fire is out: only smoke with a glow at its foot, and sparks.
        sparks(rng, fires, (x, wall + y), 26, 3.5, 40)
    n = 46
    spots = np.c_[rng.uniform(-500, 500, n), wall + rng.uniform(-455, -395, n), np.full(n, 0.8)]
    blocks(fires, "camp fire", rng, spots, (0.45, 0.45, 0.3), None, 0.1, 0, 1, tone=0.4)
    for at in hit:
        sparks(rng, fires, at, 60, 16, 55)
    if clay:
        surfaces = dict.fromkeys(("steel", "cloth", "wood", "dark", "pale", "fires", "shade", "canvas"), clay)
    else:
        surfaces = {"steel": city.surface("far_steel", (0.016, 0.0165, 0.018), (0.092, 0.095, 0.102)), "cloth": city.surface("far_cloth", (0.010, 0.010, 0.010), (0.034, 0.033, 0.032)),
                    "wood": city.surface("far_wood", (0.024, 0.019, 0.015), (0.130, 0.106, 0.082)), "dark": city.surface("far_dark", (0.006, 0.0055, 0.005), (0.02, 0.02, 0.02)),
                    "pale": city.surface("far_pale", (0.032, 0.028, 0.024), (0.110, 0.096, 0.080)), "shade": city.surface("far_shade", (0.022, 0.021, 0.020), (0.03, 0.03, 0.03)), "canvas": city.surface("far_canvas", (0.012, 0.0115, 0.011), (0.062, 0.058, 0.053)), "fires": glow("far_fire", (1.0, 0.20, 0.015), 1.3)}
    city.HAZE, city.surface = violet, dark_surface
    # THE ARMY BELOW LIES IN HAZE, its tents deepest: one sees its order, not its single boxes.
    hidden = {"steel": 0.30, "cloth": 0.30, "wood": 0.30, "dark": 0.36, "pale": 0.42, "fires": 0.0, "shade": 0.34, "canvas": 0.44}
    for name, heap in (("steel", steel), ("cloth", cloth), ("wood", wood), ("dark", dark), ("pale", pale), ("fires", fires), ("shade", shade), ("canvas", canvas)):
        corners, faces, tone = heap.all()
        fast_mesh(f"far_{name}", corners, faces, surfaces[name], 30, tone=tone, far=np.clip(hidden[name] + 0.12 * noise(np.c_[corners[:, :2], 0 * tone], 140, 12) + np.clip((np.abs(corners[:, 0]) - 330) / 1600, 0, 0.25), 0, 0.93), warm=0 * tone)
    c, s = np.cos(turn), np.sin(turn)
    new = [o for o in bpy.context.scene.objects if o not in before]
    for thing in new:
        mesh = thing.data
        p = np.empty(3 * len(mesh.vertices), np.float32)
        mesh.vertices.foreach_get("co", p)
        p = p.reshape(-1, 3)
        if thing.name.startswith("city_lights"):
            # By day and under siege no window is lit; what glows is the fire.
            bpy.data.objects.remove(thing)
            continue
        if thing.name.startswith("city_"):
            # THE CITY LIES IN SMOKE: one sees that it is there and that it burns, not its single houses.
            share = {"city_walls": 0.85, "city_roofs": 0.16}.get(thing.name.split(".")[0], 0.55)
            low = np.clip(1.25 - p[:, 2] / 11, 0.25, 1)
            mesh.attributes["warm"].data.foreach_set("value", (share * low * burning(p, hit)).astype(np.float32))
            far = np.empty(len(p), np.float32)
            mesh.attributes["far"].data.foreach_get("value", far)
            inside = np.hypot(*p.T[:2]) < 1.3 * city.WALL
            veil = np.clip(0.46 + 0.30 * noise(np.c_[p[:, :2], 0 * p[:, 0]], 120, 9) + 0.16 * p[:, 1] / city.WALL, 0.22, 0.82)
            # The keep stands above the smoke.
            veil = veil * (1 - 0.62 * np.exp(-((np.hypot(p[:, 0], p[:, 1]) / 58) ** 4)))
            mesh.attributes["far"].data.foreach_set("value", np.clip(np.where(inside, np.maximum(far, veil), far), 0, 1).astype(np.float32))
        if thing.name.startswith("city_land"):
            # The land before the gate is trodden bare and lies open; only behind the city does haze close it.
            far = np.clip((np.hypot(p[:, 0] * 0.8, np.where(p[:, 1] > 0, p[:, 1] * 1.2, p[:, 1] * 0.55)) - 1.5 * city.WALL) / 900, 0, 1)
            mesh.attributes["far"].data.foreach_set("value", far.astype(np.float32))
            tone = np.empty(len(p), np.float32)
            mesh.attributes["tone"].data.foreach_get("value", tone)
            bare = np.clip((-p[:, 1] - 330) / 60, 0, 1) * np.clip((700 - np.abs(p[:, 0])) / 200, 0, 1)
            mud = 1.25 + 0.60 * noise(p, 70, 5) + 0.50 * noise(p, 22, 6)
            mesh.attributes["tone"].data.foreach_set("value", (tone * (1 - bare) + mud * bare).astype(np.float32))
        q = np.c_[c * p[:, 0] - s * p[:, 1], s * p[:, 0] + c * p[:, 1], p[:, 2]] * size + (*middle, deep)
        mesh.vertices.foreach_set("co", q.astype(np.float32).ravel())
        mesh.update()
        thing.visible_diffuse = thing.visible_glossy = thing.visible_shadow = False

    def place(x, y, z=0.0):
        return np.array((c * x - s * y, s * x + c * y, z)) * size + (*middle, deep)

    say = (stood[0], companies)
    return place, hit, say


__all__ = ["HAZE", "build", "lathe"]
