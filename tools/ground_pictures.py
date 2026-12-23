"""The height pictures of the ground the Warhammer breaks: Crater's pit, Break the World's bowl the crack of Groundbreaker
the slag of the Greataxe's Molten Cleave
and its burnt floor.

    python tools/ground_pictures.py <folder outside the repository> [<folder with the pictures made from models>]

Made by our own arithmetic, the same picture every time. Pit, bowl and cracks MADE FROM MODELS take the place of these where
`CATACLYSM_GROUND_PICTURES` names their folder: `packed` puts them into the same form. `generate_ground_looks.py` runs this and imports them; run it by hand to see
`preview.png`, how each looks from the game's camera, without Unreal.

Two pictures of each, and the broken ground's edge lies at 0.8 of half their width.
_A: R how deep (0 the floor, 1 the bottom), G what glows, B when it gives way (0 first, 1 last), A how much of the floor is replaced.
_B: R and G the slope of R along x and y (0.5 is level, the full range is +-8 a radius), B how open to the light, A where the old floor's
top is still whole.
T_Ground_Rock is the surface of the rocks (`ground_rocks.py` is their shape): see `rock`.
"""
import pathlib
import sys

import numpy as np
from PIL import Image

REACH = 1.25


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(rng, cells, size):
    grid = Image.fromarray(rng.random((cells + 1, cells + 1)).astype(np.float32), mode="F")
    return np.asarray(grid.resize((size, size), Image.BICUBIC))


def blur(a, r):
    k = np.ones(2 * r + 1) / (2 * r + 1)
    for axis in (0, 1):
        pad = [(r, r) if i == axis else (0, 0) for i in (0, 1)]
        a = np.apply_along_axis(lambda v: np.convolve(v, k, "valid"), axis, np.pad(a, pad, mode="edge"))
    return a


def grid(size):
    line = (np.arange(size) + 0.5) / size * 2 * REACH - REACH
    return np.meshgrid(line, line)


def falls(size):
    """THE HEAT LIES WHERE THE BLOW CAME DOWN: all of it there, a half at half the radius, none at the rim."""
    x, y = grid(size)
    return np.interp(np.hypot(x, y), (0, 0.5, 0.75, 0.95), (1.0, 0.6, 0.15, 0.0))


def finished(depth, glow, shade, cover, size):
    """The two pictures of one height, with its slopes and how much light falls into it."""
    k = size // 1024
    depth = blur(blur(depth, 2), 1)
    gy, gx = np.gradient(depth, 2 * REACH / size)
    open_ = np.clip(1 - 2.4 * np.clip(depth - blur(depth, 22 * k), 0, 1) - 1.6 * np.clip(depth - blur(depth, 7 * k), 0, 1), 0, 1)
    x, y = grid(size)
    a = np.stack([depth, glow, np.clip(np.hypot(x, y), 0, 1), blur(cover, 1)], -1)
    b = np.stack([gx / 16 + 0.5, gy / 16 + 0.5, open_, np.zeros_like(depth)], -1)
    return np.clip(a, 0, 1), np.clip(b, 0, 1)


#: Rings of slabs: how far out, how many, how far each is thrown from its ring.
PIT = {"seed": 7, "size": 1024, "gap": 0.026, "fall": 0.42, "holes": (0.1, 0.42, 0.2), "lean": 1.0, "ledge": (0.26, 0.18), "sink": 0.42,
       "rings": ((0.10, 4, 0.5), (0.27, 9, 0.4), (0.46, 10, 0.34), (0.70, 9, 0.30), (1.0, 11, 0.22), (1.35, 13, 0.2), (1.7, 16, 0.1))}
#: Slabs of 1.5 to 2.5 m. Deepest in the middle, and every ring leans in, so that it reads as a bowl.
BOWL = {"seed": 21, "size": 2048, "gap": 0.013, "fall": 0.26, "holes": (0.05, 0.62, 0.05), "lean": 0.55, "ledge": (0.13, 0.09), "sink": 0.62,
        "rings": ((0.05, 4, 0.5), (0.14, 8, 0.4), (0.24, 11, 0.36), (0.35, 14, 0.32), (0.47, 16, 0.3), (0.60, 18, 0.28), (0.74, 19, 0.26),
                  (0.90, 20, 0.2), (1.08, 22, 0.18), (1.3, 24, 0.15), (1.55, 24, 0.1))}


def slabs(seed, size, gap, fall, holes, lean, ledge, sink, rings):
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    fine = size // 1024
    # THE EDGES OF THE SLABS ARE NOT RULED: the places are pushed a little before the nearest slab is asked for.
    bend, small = 0.05 / fine, 0.02 / fine
    xb = x + bend * (noise(rng, 14 * fine, size) - 0.5) + small * (noise(rng, 60 * fine, size) - 0.5)
    yb = y + bend * (noise(rng, 14 * fine, size) - 0.5) + small * (noise(rng, 60 * fine, size) - 0.5)
    # NO EVEN RINGS: every slab is thrown far from its ring.
    seeds, before = [], 0.0
    for radius, count, throw in rings:
        turn = rng.random() * 6.28
        for i in range(count):
            a = turn + (i + 0.8 * (rng.random() - 0.5)) * 2 * np.pi / count
            r = radius + 2 * throw * (rng.random() - 0.5) * (radius if fine == 1 else radius - before + 0.05)
            seeds.append((r * np.cos(a), r * np.sin(a)))
        before = radius
    seeds = np.array(seeds)
    # THE NEAREST TWO SLABS, one after the other: all of them at once is a gigabyte for the large picture.
    d1 = np.full(x.shape, 1e9)
    d2, first, second = d1.copy(), np.zeros(x.shape, int), np.zeros(x.shape, int)
    for i, (sx, sy) in enumerate(seeds):
        d = (xb - sx) ** 2 + (yb - sy) ** 2
        nearest, next_ = d < d1, (d >= d1) & (d < d2)
        d2 = np.where(nearest, d1, np.where(next_, d, d2))
        second = np.where(nearest, first, np.where(next_, i, second))
        d1, first = np.where(nearest, d, d1), np.where(nearest, i, first)
    apart = np.hypot(*(seeds[first] - seeds[second]).transpose(2, 0, 1))
    to_edge = (d2 - d1) / (2 * apart + 1e-6)

    rc = np.hypot(seeds[:, 0], seeds[:, 1])
    lot = rng.random((len(seeds), 4))
    # THE RIM IS A LEDGE: the outermost slabs that fell lie a good way down at once.
    fell = rc < 0.86
    deep = smooth(0.95, 0.25 if fine == 1 else 0.0, rc) * sink + np.where(fell, ledge[0] + ledge[1] * lot[:, 0], 0)
    out = seeds / np.maximum(rc, 1e-3)[:, None]
    leans = np.where(fell, 0.5 + 0.8 * lot[:, 1], 0) * smooth(0.05, 0.4, rc) * lean
    side = np.where(fell, (lot[:, 2] - 0.5) * 1.1, 0) * lean
    ox, oy = x - seeds[first][..., 0], y - seeds[first][..., 1]
    o = out[first]
    depth = deep[first] - (ox * o[..., 0] + oy * o[..., 1]) * leans[first] + (ox * -o[..., 1] + oy * o[..., 0]) * side[first]
    r = np.hypot(x, y)
    # What is missing: slabs fell out, and the ground below glows.
    hole = ((rc > holes[0]) & (rc < holes[1]) & (lot[:, 3] < holes[2]))[first]
    grain = 0.5 * noise(rng, 90 * fine, size) + 0.3 * noise(rng, 200 * fine, size) + 0.2 * noise(rng, 30 * fine, size)
    depth = np.where(hole, 0.93 + 0.07 * grain, depth + 0.035 * (grain - 0.5) * fell[first])
    width = gap * smooth(1.22, 0.75, r) * (0.55 + 0.9 * noise(rng, 24 * fine, size))
    open_gap = 1 - smooth(width * 0.55, width + 1e-4, to_edge)
    open_gap = np.where(width < 0.002 / fine, 0, open_gap)
    depth = np.clip(np.maximum(depth, 0) + open_gap * np.where(r < 0.9, fall, fall * smooth(1.2, 0.9, r)), 0, 1)
    embers = smooth(0.35, 0.7, noise(rng, 26 * fine, size))
    far = smooth(0.72, 0.30, r) if fine == 1 else smooth(0.86, 0.2, r)
    glow = np.clip(open_gap * far * smooth(0.3, 0.6, noise(rng, 9 * fine, size)) * (0.75 if fine == 1 else 0.95)
                   + hole * (0.08 + 0.55 * embers), 0, 1)
    shade = np.clip(0.35 + 0.4 * lot[:, 0][first] + 0.5 * (grain - 0.5), 0, 1)
    # NOTHING REACHES THE PICTURE'S BORDER.
    inside = smooth(1.21, 1.12, r)
    cover = inside * np.clip(np.maximum(open_gap * smooth(1.22, 1.02, r), fell[first] * 1.0), 0, 1)
    return finished(depth * inside, glow * inside * falls(size), shade, cover, size)


def jagged(rng, a, b, times, throw):
    """The line from a to b, broken in the middle again and again."""
    points = [np.array(a, float), np.array(b, float)]
    for _ in range(times):
        broken = [points[0]]
        for p, q in zip(points[:-1], points[1:], strict=True):
            d = q - p
            broken += [(p + q) / 2 + np.array([-d[1], d[0]]) * throw * (rng.random() - 0.5) * 2, q]
        points = broken
    return points


def crack(seed=5, size=1024):
    """A crack that splits the ground from side to side, with arms that reach the edge of the circle."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    lines = []

    def arm(at, turn, long, wide, branches):
        end = at + long * np.array([np.cos(turn), np.sin(turn)])
        points = jagged(rng, at, end, 4, 0.2)
        n = len(points) - 1
        lines.extend((points[i], points[i + 1], wide * (1 - i / n) ** 0.55, wide * (1 - (i + 1) / n) ** 0.55) for i in range(n))
        for b in range(branches):
            i = int(n * (0.25 + 0.5 * (b + rng.random()) / branches))
            arm(points[i], turn + (0.5 + 0.5 * rng.random()) * (1 if b % 2 else -1), long * (0.32 + 0.22 * rng.random()),
                wide * (1 - i / n) ** 0.55 * 0.62, 0)
    middle = np.zeros(2)
    for turn, long, wide, branches in ((0.25, 1.05, 0.13, 3), (3.65, 1.03, 0.13, 3), (1.45, 0.92, 0.085, 2), (5.1, 0.72, 0.07, 2),
                                       (2.6, 0.66, 0.06, 1)):
        arm(middle, turn, long, wide, branches)
    xb = x + 0.05 * (noise(rng, 40, size) - 0.5) + 0.025 * (noise(rng, 110, size) - 0.5)
    yb = y + 0.05 * (noise(rng, 40, size) - 0.5) + 0.025 * (noise(rng, 110, size) - 0.5)
    into = np.full(x.shape, -9.0)
    for p, q, wp, wq in lines:
        d = q - p
        t = np.clip(((xb - p[0]) * d[0] + (yb - p[1]) * d[1]) / (d @ d + 1e-9), 0, 1)
        # HOW FAR INSIDE THE NEAREST ARM'S EDGE, in radii: below nought is outside.
        into = np.maximum(into, wp + (wq - wp) * t - np.hypot(xb - p[0] - d[0] * t, yb - p[1] - d[1] * t))
    grain = 0.5 * noise(rng, 90, size) + 0.5 * noise(rng, 200, size)
    inside = smooth(1.2, 1.05, np.hypot(x, y))
    depth = np.clip(smooth(-0.004, 0.05, into) * (0.55 + 0.45 * smooth(0.0, 0.1, into)) + 0.05 * (grain - 0.5) * (into > 0), 0, 1)
    # THE STONE BESIDE IT BROKE TOO: a lip that sinks a little toward the crack.
    lip = smooth(-0.10 - 0.05 * noise(rng, 30, size), -0.01, into)
    depth = np.maximum(depth, 0.10 * lip * lip)
    # ITS EDGES GLOW, the walls below them are dark, and embers lie on the bottom.
    edge = smooth(-0.004, 0.006, into) * (1 - smooth(0.012, 0.036, into))
    embers = smooth(0.05, 0.10, into) * smooth(0.35, 0.65, noise(rng, 30, size))
    glow = 0.95 * edge * (0.75 + 0.9 * (grain - 0.4)) + 0.7 * embers
    cover = np.maximum(smooth(-0.008, 0.006, into), 0.62 * lip)
    shade = np.clip(0.45 + 0.7 * (grain - 0.5), 0, 1)
    return finished(depth * inside, np.clip(glow, 0, 1) * inside * falls(size), shade, cover * inside, size)


def slag(seed=13, size=1024):
    """A curved line of slag across the picture, bent toward +x, that the axe dragged from +y to -y: a shallow, ragged groove."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    xb = x + 0.13 * (noise(rng, 9, size) - 0.5) + 0.05 * (noise(rng, 34, size) - 0.5)
    yb = y + 0.10 * (noise(rng, 9, size) - 0.5) + 0.05 * (noise(rng, 34, size) - 0.5)
    # HOW FAR ALONG, from the end where it began.
    along = np.clip((0.86 - yb) / 1.72, 0, 1)
    middle = -0.18 + 0.42 * (1 - (yb / 0.86) ** 2)
    wide = 0.115 * smooth(0.0, 0.12, along) * (1 - 0.55 * smooth(0.55, 1.0, along)) + 0.02
    past = np.maximum(np.abs(yb) - 0.84, 0)
    into = wide - np.hypot(xb - middle, past)
    # DROPS THAT FELL BESIDE IT, most on the outer side.
    for _ in range(46):
        at = rng.uniform(-0.85, 0.85)
        side = rng.exponential(0.09) + 0.17
        cx, cy = -0.18 + 0.42 * (1 - (at / 0.86) ** 2) + side * (1 if rng.random() < 0.72 else -1), at - rng.uniform(0, 0.12)
        into = np.maximum(into, rng.uniform(0.008, 0.032) - np.hypot((xb - cx) * 1.0, (yb - cy) * 0.75))
    grain = 0.5 * noise(rng, 90, size) + 0.5 * noise(rng, 200, size)
    inside = smooth(1.2, 1.08, np.hypot(x, y))
    depth = np.clip(smooth(-0.006, 0.05, into) + 0.05 * (grain - 0.5) * (into > 0), 0, 1)
    burnt = smooth(-0.11 - 0.06 * noise(rng, 30, size), -0.005, into)
    glow = 0.8 * smooth(-0.012, 0.0, into) * (1 - smooth(0.0, 0.02, into))
    cover = np.maximum(smooth(-0.01, 0.004, into), 0.75 * burnt * burnt)
    shade = np.clip(0.3 + 0.7 * (grain - 0.5), 0, 1) * (1 - 0.6 * burnt)
    return finished(depth * inside, np.clip(glow, 0, 1) * inside, shade, cover * inside, size)


def burnt(seed=31, size=1024):
    """Floor that has burnt: black with a ragged edge, cracked fine by the heat, and embers in the cracks where it was hottest."""
    rng = np.random.default_rng(seed)
    x, y = grid(size)
    rough = 0.6 * noise(rng, 7, size) + 0.3 * noise(rng, 20, size) + 0.1 * noise(rng, 70, size)
    into = 0.86 + 0.62 * (rough - 0.5) - np.hypot(x, y)
    # BENT, so that nobody sees that it repeats, and from a seed whose cracks have no cut end.
    own = rock(40, 512)
    across = ((x + 0.35 * noise(rng, 4, size)) * 512 * 1.1).astype(int) % 512
    down = ((y + 0.35 * noise(rng, 4, size)) * 512 * 1.1).astype(int) % 512
    skin = own[down, across]
    inside = smooth(1.2, 1.08, np.hypot(x, y))
    heat = smooth(0.34, 0.6, noise(rng, 11, size)) * smooth(0.02, 0.3, into)
    burnt_ = smooth(-0.16 - 0.1 * noise(rng, 40, size), 0.1, into)
    glow = np.maximum(smooth(0.2, 0.8, skin[..., 1]), 0.7 * smooth(0.42, 0.18, skin[..., 2])) * heat
    depth = (0.62 + 0.3 * (skin[..., 0] - 0.5)) * smooth(-0.1, 0.1, into)
    return finished(np.clip(depth, 0, 1) * inside, glow * inside, 0.2 * skin[..., 2], 0.93 * burnt_ * inside, size)


def rock(seed=21, size=512):
    """The surface of a broken rock, which repeats without a seam: R how high, G how near a deep crack, B how open to the light."""
    rng = np.random.default_rng(seed)
    y, x = np.meshgrid(*[np.arange(size) / size] * 2, indexing="ij")

    def around(cells):
        """Smooth noise that repeats."""
        g = rng.random((cells, cells))
        i, j = x * cells, y * cells
        a, b = i.astype(int), j.astype(int)
        u, v = smooth(0, 1, i - a), smooth(0, 1, j - b)
        low = g[b, a] * (1 - u) + g[b, (a + 1) % cells] * u
        return low * (1 - v) + (g[(b + 1) % cells, a] * (1 - u) + g[(b + 1) % cells, (a + 1) % cells] * u) * v

    def plates(count, lean):
        """Broken faces that each lean their own way, and how near the edge between two of them is."""
        px, py = x + 0.035 * (around(9) - 0.5), y + 0.035 * (around(11) - 0.5)
        first, second = np.full(x.shape, 9.0), np.full(x.shape, 9.0)
        face = np.zeros(x.shape)
        for cx, cy, high, ax, ay in np.c_[rng.random((count, 3)), rng.uniform(-lean, lean, (count, 2))]:
            dx, dy = (px - cx + 0.5) % 1 - 0.5, (py - cy + 0.5) % 1 - 0.5
            # LONGER THAN WIDE, as rock splits.
            far = np.hypot(dx * 1.5, dy)
            nearer = far < first
            second = np.where(nearer, first, np.minimum(second, far))
            face = np.where(nearer, high + ax * dx + ay * dy, face)
            first = np.minimum(first, far)
        return face, second - first

    big, edge = plates(13, 5.0)
    small, chip = plates(70, 9.0)
    broken = smooth(0.42, 0.62, around(5))
    grain = sum(around(cells) * weight for cells, weight in ((12, 0.4), (29, 0.3), (63, 0.2), (127, 0.16)))
    high = 0.5 * big + 0.3 * small + 0.6 * grain - 0.22 * (1 - smooth(0.0, 0.02, edge)) * broken - 0.05 * (1 - smooth(0.0, 0.012, chip))
    low, up = np.percentile(high, (0.5, 99.5))
    high = np.clip((high - low) / (up - low), 0, 1)
    wide = np.pad(high, 24, mode="wrap")
    level = blur(wide, 11)[24:-24, 24:-24]
    light = np.clip(0.62 + 2.2 * (high - level), 0, 1)
    crack_near = (1 - smooth(0.0, 0.028, edge)) * broken
    # THIN EVERYWHERE: where two plates part slowly this made a wide wedge, which glowed as a flat patch.
    crack_near = np.clip(2.0 * (crack_near - blur(np.pad(crack_near, 24, mode="wrap"), 8)[24:-24, 24:-24]), 0, 1)
    return np.stack([high, crack_near, light, np.ones_like(high)], -1).astype(np.float32)


#: The pictures made from models, and the look each is for. The broken ground's edge lies at 0.8 of half their width as well.
FROM_MODELS = {"crater": "Pit", "bowl": "Bowl", "crack_1": "Crack", "crack_2": "Crack_2", "crack_3": "Crack_3"}


def packed(source, folder):
    """The pictures made from models, put into the form above. Theirs: _H the depth in 16 bit; _A when each slab gives way, heat, shade, cover;
    _B the slopes, the light, the old floor's top."""
    source, folder = pathlib.Path(source), pathlib.Path(folder)
    for theirs, ours in FROM_MODELS.items():
        depth = np.asarray(Image.open(source / f"{theirs}_H.png")).astype(np.float32) / 65535
        a = np.asarray(Image.open(source / f"{theirs}_A.png").convert("RGBA"))
        eight = (depth * 255 + 0.5).astype(np.uint8)
        Image.fromarray(np.dstack([eight, a[..., 1], a[..., 0], a[..., 3]]), "RGBA").save(folder / f"T_Ground_{ours}_A.png")
        Image.open(source / f"{theirs}_B.png").convert("RGBA").save(folder / f"T_Ground_{ours}_B.png")


def everything():
    """Each look's name, its two pictures, its radius and depth in play."""
    return {"Pit": (*slabs(**PIT), 500.0, 80.0), "Bowl": (*slabs(**BOWL), 1200.0, 110.0), "Crack": (*crack(), 200.0, 60.0),
            "Crack_2": (*crack(6), 200.0, 60.0), "Crack_3": (*crack(7), 200.0, 60.0),
            "Slag": (*slag(), 500.0, 25.0), "Burnt": (*burnt(), 500.0, 6.0)}


def write(folder):
    folder = pathlib.Path(folder)
    looks = everything()
    for name, (a, b, _, _) in looks.items():
        for letter, pic in (("A", a), ("B", b)):
            Image.fromarray((pic * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / f"T_Ground_{name}_{letter}.png")
    Image.fromarray((rock() * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / "T_Ground_Rock.png")
    return looks


def seen(a, b, floor, radius=250.0, deep=50.0, arm=800.0, pitch=60.0, wide=1100, high=720, fov=90.0, glow=1.0):
    """The pit from a camera, by the same arithmetic as the material: follow the line of sight down until the picture is met."""
    p = np.radians(pitch)
    ahead, up = np.array([np.cos(p), 0, -np.sin(p)]), np.array([np.sin(p), 0, np.cos(p)])
    eye = -ahead * arm
    f = np.tan(np.radians(fov) / 2)
    u, v = np.meshgrid(np.linspace(-f, f, wide), np.linspace(f * high / wide, -f * high / wide, high))
    ray = ahead + u[..., None] * np.array([0, 1, 0]) + v[..., None] * up
    t = -eye[2] / ray[..., 2]
    at = eye + ray * t[..., None]
    slope = ray[..., :2] / -ray[..., 2:]

    def look(pic, q):
        size = pic.shape[0]
        i = np.clip(((q / radius / REACH) * 0.5 + 0.5) * size, 0, size - 1).astype(int)
        return pic[i[..., 1], i[..., 0]]
    hit, done = np.zeros(at.shape[:2]), np.zeros(at.shape[:2], bool)
    for k in range(1, 97):
        s = k / 96
        below = look(a, at[..., :2] + slope * deep * s)[..., 0] <= s
        hit = np.where(~done & below, s, hit)
        done |= below
    q = at[..., :2] + slope * deep * hit[..., None]
    pa, pb = look(a, q), look(b, q)
    n = np.dstack([(pb[..., 0] - 0.5) * 16 * deep / radius, (pb[..., 1] - 0.5) * 16 * deep / radius, np.ones(hit.shape)])
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    light = np.array([-0.45, -0.35, 0.82])
    lit = np.clip((n * light).sum(-1), 0, 1) * 0.85 + 0.25
    stone = np.array([0.105, 0.085, 0.075]) * (0.45 + 1.3 * pa[..., 2:3])
    ground = floor(at[..., :2])
    cov = pa[..., 3:4] * smooth(0.05, 0.6, pa[..., 0:1]) * (np.abs(at[..., :2] / radius / REACH).max(-1) < 1)[..., None]
    base = ground * (1 - cov) + stone * cov
    dim = (0.12 + 0.88 * pb[..., 2:3]) * (1 - 0.85 * smooth(0.1, 0.95, pa[..., 0:1]))
    dim = 1 - pa[..., 3:4] * (1 - dim)
    out = base * dim * np.where(pa[..., 3:4] > 0, lit[..., None], light[2] * 0.85 + 0.25)
    out += cov * pa[..., 1:2] ** 1.6 * np.array([2.6, 0.36, 0.03]) * glow
    return np.clip(out / (1 + 0.25 * out), 0, 1) ** (1 / 2.2)


def blocks(level):
    def floor(q):
        line = np.minimum(np.abs((q / 200 + 100) % 1 - 0.5).max(-1), 0.5)
        return (level * np.where(line > 0.492, 0.55, 1.0))[..., None] * np.array([1.0, 0.99, 0.96])
    return floor


if __name__ == "__main__":
    looks = write(sys.argv[1])
    if len(sys.argv) > 2:
        packed(sys.argv[2], sys.argv[1])
    rows = [np.hstack([seen(a, b, blocks(level), radius=radius, deep=deep, wide=620, high=400) for a, b, radius, deep in looks.values()])
            for level in (0.45, 0.07)]
    Image.fromarray((np.vstack(rows) * 255).astype(np.uint8)).save(pathlib.Path(sys.argv[1]) / "preview.png")
    print("made")
