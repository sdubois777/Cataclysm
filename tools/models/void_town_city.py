"""The player's city as one sees it through the hole in the chapel's floor: far below, in haze, with warm light in its windows.

It is A PICTURE WITH DEPTH and not a built city: every surface shines by itself in the colour it would have under a cold sky, no lamp of the
scene reaches it, and it is only right from above. In the game it would be one flat picture under the floor. Lengths in this file are METRES OF
THE CITY until `build` places it.
"""

from __future__ import annotations

import functools

import numpy as np
from field import noise, spline
from void_town_looks import geometry
from void_town_parts import Heap, blocks, lathe, rocks, turns

#: How far the wall is from the middle, on average.
WALL = 330.0
#: The colour of the haze that lies over it.
HAZE = (0.026, 0.020, 0.075)


@functools.lru_cache
def wall_corners(seed):
    """Where the wall turns: the angle and the distance of each corner. It follows the lie of the land and was moved out twice."""
    rng, n = np.random.default_rng(seed + 11), 17
    turn = 2 * np.pi * (np.arange(n) + rng.uniform(-0.34, 0.34, n)) / n
    lie = 0.17 * np.cos(2 * turn + rng.uniform(0, 6)) + 0.10 * np.cos(3 * turn + rng.uniform(0, 6))
    return turn, WALL * (0.98 + lie + rng.uniform(-0.09, 0.09, n))


def wall_at(angle, seed):
    """How far the wall is from the middle in each direction: straight between its corners."""
    turn, far = wall_corners(seed)
    p = np.stack((np.cos(turn) * far, np.sin(turn) * far), 1)
    q = np.roll(p, -1, 0)
    a = (np.asarray(angle, float) - turn[0]) % (2 * np.pi)
    k = np.clip(np.searchsorted((turn - turn[0]) % (2 * np.pi), a, "right") - 1, 0, len(turn) - 1)
    way = np.stack((np.cos(angle), np.sin(angle)), -1)
    edge = q[k] - p[k]
    return (p[k][..., 0] * edge[..., 1] - p[k][..., 1] * edge[..., 0]) / (way[..., 0] * edge[..., 1] - way[..., 1] * edge[..., 0])


def streets(rng, seed):
    """Streets from the market to the gates, bent as old streets are, and three lanes that run round between them."""
    out = []
    first = -np.pi / 2 + 0.32
    for k in range(7):
        a = first + k * 2 * np.pi / 7 + (rng.normal(0, 0.10) if k else 0)
        far = float(wall_at(np.array(a), seed))
        bend = rng.normal(0, 0.16, 3)
        line = [(38 * np.cos(a), 38 * np.sin(a))] + [(far * s * np.cos(a + b), far * s * np.sin(a + b)) for s, b in zip((0.33, 0.6, 0.82), bend, strict=True)]
        out.append((spline([*line, (far * np.cos(a), far * np.sin(a))], 90), 5.5 if k == 0 else 3.6))
    t = np.linspace(0, 2 * np.pi, 150)
    for share in (0.30, 0.55, 0.80):
        r = wall_at(t, seed) * share * (1 + 0.09 * noise(np.stack((np.cos(t), np.sin(t), 0 * t + share * 9), -1), 0.6, 5))
        out.append((np.stack((np.cos(t) * r, np.sin(t) * r), 1), 2.8))
    return out, first


def river(rng):
    """A river comes in on one side of the city and leaves on the other, past the market."""
    s = rng.choice((-1, 1))
    return spline([(-1500, s * 420), (-700, s * 260), (-330, s * 150), (-120, s * 95), (60, s * 100), (210, s * 20), (390, -s * 40), (760, s * 90), (1500, -s * 160)], 400)


def houses(rng, lines, seed, water, park):
    """Rows of houses on both sides of every street, three deep; none stands in a street or in another house. Middle, angle, half sizes."""
    every = np.vstack([line for line, _ in lines])
    owner = np.concatenate([np.full(len(line), k) for k, (line, _) in enumerate(lines)])
    wide_of = np.array([wide for _, wide in lines])
    out = np.zeros((6000, 6))
    n = 0
    for depth_row in range(4):
        for k, (line, street) in enumerate(lines):
            step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
            for side in (-1, 1):
                s = rng.uniform(4, 12)
                while s < step[-1] - 4:
                    wide, deep = rng.uniform(7, 13.5), rng.uniform(8, 11.5)
                    at = np.array([np.interp(s + wide / 2, step, line[:, i]) for i in (0, 1)])
                    ahead = np.array([np.interp(min(s + wide / 2 + 3, step[-1]), step, line[:, i]) for i in (0, 1)]) - at
                    s += wide + (rng.uniform(1, 9) if rng.random() < 0.22 else 0.2)
                    long = np.linalg.norm(ahead)
                    if long < 1e-6:
                        continue
                    way = ahead / long
                    p = at + side * np.array((-way[1], way[0])) * (street + deep / 2 + 0.6 + depth_row * 13.5)
                    far, turn = np.hypot(*p), np.arctan2(p[1], p[0])
                    if far > wall_at(np.array(turn), seed) - 13 or far < 47:
                        continue
                    gap = np.linalg.norm(every - p, axis=1) - wide_of[owner]
                    if gap.min() < deep * 0.46 or gap[owner != k].min() < wide * 0.55:
                        continue
                    if np.linalg.norm(water - p, axis=1).min() < 19 or np.hypot(*((p - park) / (62, 46))) < 1:
                        continue
                    if n and (np.linalg.norm(out[:n, :2] - p, axis=1) < 0.46 * (wide + 2 * out[:n, 3])).any():
                        continue
                    out[n] = (*p, np.arctan2(way[1], way[0]) + rng.normal(0, 0.03), wide / 2, deep / 2, rng.uniform(3.2, 6.4))
                    n += 1
                    if n == len(out):
                        return out
    return out[:n]


def suburb(rng, road):
    """Houses that found no room inside the wall line the road before the gate, fewer the farther out."""
    out = []
    for k in range(16, len(road) - 1):
        way = road[k + 1] - road[k]
        way = way / np.linalg.norm(way)
        for side in (-1, 1):
            for row in range(3):
                if rng.random() < 0.85 * np.exp(-k / 26) * 0.75**row:
                    p = road[k] + side * np.array((-way[1], way[0])) * (12 + 14 * row + rng.uniform(-1.5, 2.5))
                    if all(np.hypot(*(p - q[:2])) > 11.5 for q in out):
                        out.append((*p, np.arctan2(way[1], way[0]) + rng.normal(0, 0.14), rng.uniform(4, 6.2), rng.uniform(4, 5.4), rng.uniform(3, 5)))
    return np.array(out).reshape(-1, 6)


def gables(heap, name, rng, at, half, high, angle, tone):
    """Roofs with a ridge along x: two slopes and two gables each."""
    shape = np.array([(-1, -1, 0), (1, -1, 0), (1, 1, 0), (-1, 1, 0), (-1, 0, 1), (1, 0, 1)], float)
    p = shape[None] * np.stack((half[:, 0], half[:, 1], high), 1)[:, None]
    p = p @ np.swapaxes(turns(0 * angle, 0 * angle, angle), 1, 2) + at[:, None]
    # Faces have four corners everywhere, so a gable's top is a very short edge.
    p = np.concatenate((p, p[:, 4:5] + (0, 0, 0.01), p[:, 5:6] + (0, 0, 0.01)), 1)
    heap.add(name, p, np.array([(0, 1, 5, 4), (2, 3, 4, 5), (1, 2, 7, 5), (3, 0, 4, 6)]), tone)


def cathedral(walls, roofs, lights, rng, angle):
    """The one large building: a nave, a crossing, two towers at its front and one over the crossing."""
    turn = turns(np.zeros(1), np.zeros(1), np.array([angle]))[0]

    def put(x, y):
        return (turn @ (x, y, 0))[:2]

    for x, y, a, b, h in ((0, 0, 36, 8.5, 19), (0, 0, 36, 14, 9), (12, 0, 8.0, 24, 18)):
        blocks(walls, "city church", rng, (*put(x, y), h / 2), (a, b, h / 2), turn[None], 0.2, 0, 1, tone=0.95)
    for x, a, b, base, more in ((0, 36.5, 9.5, 19, 0.0), (12, 25, 9.0, 18, np.pi / 2)):
        gables(roofs, "city church roof", rng, np.array([(*put(x, 0), base)]), np.array([(a, b)]), np.array([11.0]), np.array([angle + more]), 0.15)
    for x, y, r, h, spire in ((-36, -9, 6.2, 40, 20), (-36, 9, 6.2, 40, 20), (12, 0, 5.4, 38, 30)):
        blocks(walls, "city church", rng, (*put(x, y), h / 2), (r, r, h / 2), turn[None], 0.2, 0, 1, tone=1.0)
        lathe(roofs, "city church roof", rng, [(r * 1.35, h), (0.2, h + spire)], (*put(x, y), 0), turns(np.zeros(1), np.zeros(1), np.array([angle + np.pi / 4])), 4, tone=0.15)
    for x in np.arange(-26, 34, 7.5):
        for side in (-1, 1):
            blocks(lights, "city window", rng, (*put(x, side * 8.7), 14), (1.3, 0.3, 3.4), turn[None], 0.1, 0, 1, tone=1.0)
            blocks(lights, "city window", rng, (*put(x, side * 14.2), 5), (1.1, 0.3, 2.4), turn[None], 0.1, 0, 1, tone=0.8)


def surface(name, low, high, light=1.0):
    """A surface that shines in the colour it would have under a cold sky; `warm` is how much of a street's lamps reaches it."""
    import blender_kit as kit

    n = kit.Nodes(name)
    dot = n.tree.nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    n.put(dot.inputs[0], geometry(n, "Normal"))
    dot.inputs[1].default_value = (-0.62, -0.30, 0.72)
    lit = n.fit(dot.outputs["Value"], 0.05, 1.0, 0.10, 1.15)
    colour = n.mix(low, high, n.layer("tone"))
    out = n.mix((0, 0, 0), colour, n.math("MULTIPLY", lit, light))
    out = n.mix(out, (0.60, 0.235, 0.060), n.math("MULTIPLY", n.layer("warm"), 0.50))
    # HAZE lies over all of it, thicker in drifts, and swallows the land outside the wall.
    where = n.tree.nodes.new("ShaderNodeTexNoise")
    n.put(where.inputs["Vector"], geometry(n, "Position"))
    for key, value in (("Scale", 1 / 1500), ("Detail", 6), ("Roughness", 0.55), ("Distortion", 0.6)):
        n.put(where.inputs[key], value)
    haze = n.math("ADD", n.fit(where.outputs[0], 0.40, 0.74, 0.10, 0.66), n.layer("far"), clamp=True)
    n.set(Base_Color=(0, 0, 0), Specular_IOR_Level=0.0, Roughness=1.0, Emission_Color=n.mix(out, HAZE, haze), Emission_Strength=1.0)
    return n.material


def lit_windows():
    """Windows are not all alike: `tone` makes most of them dim and red-gold, a few bright."""
    import blender_kit as kit

    n = kit.Nodes("city_lights")
    tone = n.layer("tone")
    n.set(Base_Color=(0, 0, 0), Emission_Color=n.mix((0.90, 0.30, 0.07), (1.0, 0.60, 0.25), tone), Emission_Strength=n.fit(tone, 0.0, 1.0, 1.8, 13.0))
    return n.material


def build(rng, middle, deep, size, fast_mesh, touched, clay=None):
    """The city with its middle at `middle`, its ground at the height `deep`, `size` cm for each of its metres; the arms have come down at `touched`."""

    seed = int(rng.integers(1000))
    lines, first = streets(rng, seed)
    walls, roofs, lights, trees = Heap(), Heap(), Heap(), Heap()
    water = river(rng)
    turn = rng.uniform(0.2, 2.9)
    park = 0.56 * WALL * np.array((np.cos(turn), np.sin(turn)))
    h = houses(rng, lines, seed, water, park)
    gate = np.array((np.cos(first + 0.0225), np.sin(first + 0.0225)))
    out = gate.copy()
    gate = gate * float(wall_at(np.array(first + 0.0225), seed))
    road = spline([gate, gate + out * 90 + (22, 0), gate + out * 260 + (-40, 0), gate + out * 700 + (90, 0)], 160)
    h = np.vstack((h, suburb(rng, road)))

    def dead(p):
        """1 where an arm has come down: that quarter is dark and broken."""
        return np.exp(-((np.linalg.norm(p[:, None, :2] - touched[None], axis=-1) / 78) ** 2)).max(1)

    h = h[rng.random(len(h)) > 0.75 * dead(h) ** 3]
    m = len(h)
    # Some quarters are built higher than others, and here and there a guild has a tall house.
    h[:, 5] *= (1 + 0.9 * np.clip(noise(np.c_[h[:, :2], 0 * h[:, 0]], 95, 7), -0.3, 1)) * np.where(rng.random(m) < 0.03, 2.1, 1) * np.where(rng.random(m) < 0.6 * dead(h), 0.45, 1)
    at, angle, half, high = h[:, :2], h[:, 2], h[:, 3:5], h[:, 5]
    turn = turns(0 * angle, 0 * angle, angle)
    blocks(walls, "city house", rng, np.c_[at, high / 2], np.c_[half, high / 2], turn, 0.1, 0, 1, tone=rng.random(m) * (1 - 0.8 * dead(h)))
    gables(roofs, "city roof", rng, np.c_[at, high], half * (1.05, 1.12), half[:, 1] * rng.uniform(0.85, 1.15, m), angle, rng.random(m) * (1 - 0.8 * dead(h)))
    # A FEW HUNDRED WARM WINDOWS, more of them near the market and the main street.
    # They lie in some quarters more than in others.
    likely = np.clip(0.17 + 0.36 * np.exp(-np.hypot(*at.T) / 110) + 0.26 * noise(np.c_[at, 0 * high], 75, 6), 0, 0.6) * np.clip(1 - 1.5 * dead(h), 0, 1)
    for side in (-1, 1):
        for _ in range(2):
            lit = rng.random(m) < likely
            off = np.stack((rng.uniform(-0.6, 0.6, m) * half[:, 0], side * (half[:, 1] + 0.15), high * rng.uniform(0.35, 0.8, m)), 1)
            blocks(lights, "city window", rng, (np.c_[at, 0 * high] + (turn @ off[..., None])[..., 0])[lit], (0.95, 0.3, 1.15), turn[lit], 0.05, 0, 1, tone=rng.random(int(lit.sum())) ** 2.2)
    lamps = np.vstack([line[4::9] + rng.normal(0, 1.5, line[4::9].shape) for line, wide in lines[:1]] + [np.stack((np.cos(a), np.sin(a)), 1) * 43 for a in [np.arange(12) * 0.524]])
    blocks(lights, "city lamp", rng, np.c_[lamps, np.full(len(lamps), 3.5)], (0.7, 0.7, 0.7), None, 0.1, 0, 1, tone=1.0)
    cathedral(walls, roofs, lights, rng, first + 0.5)
    # THE WALL with its towers, and the gate on the side towards us with the road that leaves it.
    turn = (wall_corners(seed)[0] - first) % (2 * np.pi)
    even = np.r_[0, 0.045, np.arange(0.09, 6.2, 0.09)]
    a = np.sort(np.r_[even[np.abs(even[:, None] - turn).min(1) > 0.02], turn])
    a[:2] = 0, 0.045
    corner = np.nonzero(np.isin(a, turn))[0]
    n, a = len(a), a + first
    r = wall_at(a, seed)
    ring = np.stack((np.cos(a) * r, np.sin(a) * r), 1)
    after = np.roll(ring, -1, 0)
    long, slant = np.linalg.norm(after - ring, axis=1), np.arctan2(*(after - ring).T[::-1])
    keep = np.arange(n) > 0
    blocks(walls, "city wall", rng, np.c_[(ring + after) / 2, np.full(n, 6.0)][keep], np.c_[long / 2 + 0.6, np.full(n, 2.2), np.full(n, 6.0)][keep], turns(0 * a, 0 * a, slant)[keep], 0.1, 0, 1, tone=0.85)
    for k in sorted({*corner.tolist(), *range(8, n - 3, 11)}):
        lathe(walls, "city tower", rng, [(5.2, 0), (5.2, 17), (6.0, 17.5), (6.0, 20), (0.2, 20)], (*ring[k], 0), None, 12, tone=0.9)
        lathe(roofs, "city roof", rng, [(6.4, 19.5), (0.2, 30)], (*ring[k], 0), None, 12, tone=0.3)
    for spot in (ring[0] * 1.005, ring[1] * 1.005):
        lathe(walls, "city tower", rng, [(7.0, 0), (7.0, 25), (8.0, 25.5), (8.0, 29), (0.2, 29)], (*spot, 0), None, 14, tone=1.0)
    gate = (ring[0] + ring[1]) / 2
    blocks(walls, "city wall", rng, (*gate, 17), (long[0] / 2, 4.5, 4), turns(np.zeros(1), np.zeros(1), slant[:1]), 0.1, 0, 1, tone=1.0)
    blocks(lights, "city lamp", rng, np.array([(*(gate * 1.02), 5.0), (*(gate * 0.98), 5.0)]), (1.3, 1.3, 1.3), None, 0.1, 0, 1, tone=1.0)

    # THE LAND: a net of points that knows how near a street and a lamp are, and how far out it lies.
    side = 260
    x = np.linspace(-1500, 1500, side)
    x = np.sign(x) * (np.abs(x) / 1500) ** 1.7 * 1500
    p = np.stack(np.meshgrid(x, x, indexing="ij"), -1).reshape(-1, 2)
    i = np.arange((side - 1) * side).reshape(side - 1, side)[:, :-1].ravel()
    faces = np.stack((i, i + side, i + side + 1, i + 1), 1)
    to_road = np.sqrt(((p[:, None] - road[None]) ** 2).sum(-1)).min(1)
    fields = 0.5 + 0.5 * np.clip(1.4 * noise(np.c_[p, 0 * p[:, :1]], 150, 8) + 0.6 * noise(np.c_[p, 0 * p[:, :1]], 52, 9), -1, 1)
    inside = np.hypot(*p.T) < wall_at(np.arctan2(p[:, 1], p[:, 0]), seed)
    tone = np.where(inside, 0.16, 0.10 + 0.5 * fields)
    tone = np.maximum(tone, 0.95 * np.clip(1.6 - to_road / 5, 0, 1))
    to_water = np.concatenate([np.sqrt(((q[:, None] - water[None]) ** 2).sum(-1)).min(1) for q in np.array_split(p, 12)])
    wet = np.clip(1.5 - to_water / 9, 0, 1)

    def warm(q):
        gap = np.sqrt(((q[:, None, :2] - lamps[None]) ** 2).sum(-1))
        return np.clip((np.exp(-((gap / 12) ** 2))).sum(1) * 0.8 + 0.5 * np.exp(-((np.linalg.norm(q[:, :2] - gate, axis=1) / 20) ** 2)), 0, 1)

    def away(q):
        return np.clip((np.hypot(q[:, 0], q[:, 1]) - 1.03 * WALL) / 620, 0, 1) ** 0.8

    if clay:
        looks_of = dict.fromkeys(("walls", "roofs", "land", "lights", "trees"), clay)
    else:
        looks_of = {"walls": surface("city_walls", (0.050, 0.044, 0.046), (0.175, 0.160, 0.150)), "roofs": surface("city_roofs", (0.030, 0.036, 0.056), (0.190, 0.140, 0.115)),
                    "land": surface("city_land", (0.007, 0.008, 0.012), (0.066, 0.060, 0.058)), "lights": lit_windows(), "trees": surface("city_trees", (0.010, 0.014, 0.013), (0.040, 0.050, 0.042))}
    move = np.array((*middle, deep))
    made = [fast_mesh("city_land", np.c_[p, 0 * p[:, :1]] * size + move, faces, looks_of["land"], 0, tone=np.maximum(tone * (1 - wet), wet * 1.25) * (1 - 0.7 * dead(p)), far=away(p), warm=warm(p) * (1 - 0.6 * wet))]
    # THE PARK: old trees round a pond, not a light in it.
    tree = park + rng.normal(0, 0.42, (260, 2)) * (62, 46)
    tree = tree[(np.hypot(*((tree - park) / (60, 44)).T) < 1) & (np.linalg.norm(tree - park, axis=1) > 11)]
    rocks(trees, "city tree", rng, np.c_[tree, np.full(len(tree), 3.4)], rng.uniform(2.6, 5.2, len(tree)), 2, 1.0, 9)
    # BRIDGES where streets cross the river.
    for line, wide in lines:
        gap = np.sqrt(((line[:, None] - water[None]) ** 2).sum(-1))
        for k in np.nonzero((gap.min(1) < 9) & (np.arange(len(line)) % 3 == 0))[0]:
            way = line[min(k + 1, len(line) - 1)] - line[max(k - 1, 0)]
            blocks(walls, "city bridge", rng, (*line[k], 1.0), (6, wide + 0.5, 1.0), turns(np.zeros(1), np.zeros(1), np.arctan2(way[1:], way[:1])), 0.1, 0, 1, tone=1.0)
    for name, heap in (("walls", walls), ("roofs", roofs), ("lights", lights), ("trees", trees)):
        corners, own, shade = heap.all()
        made.append(fast_mesh(f"city_{name}", corners * size + move, own, looks_of[name], 30, tone=shade, far=away(corners), warm=warm(corners) * np.clip(1.2 - corners[:, 2] / 11, 0, 1)))
    # ITS LIGHT STAYS ITS OWN: on the arms it would be a red-brown, and red is kept for warnings.
    for thing in made:
        thing.visible_diffuse = thing.visible_glossy = False
    return m, sum(sum(q.triangles.values()) for q in (walls, roofs, lights, trees))
