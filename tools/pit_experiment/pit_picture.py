"""EXPERIMENT, 2026-12-23: the height picture of a pit of broken slabs, and what it looks like from the game's camera, without Unreal.

    python tools/pit_experiment/pit_picture.py <folder outside the repository>

Made by our own arithmetic. Two pictures of 1024 across; the pit's edge lies at 0.8 of half their width.
T_Pit_A: R how deep (0 the floor, 1 the bottom), G what glows, B the slab's own shade, A how much of the floor is replaced.
T_Pit_B: R and G the slope of R along x and y (0.5 is level, the full range is +-8 a radius), B how open to the light.
"""
import pathlib
import sys

import numpy as np
from PIL import Image

SIZE, REACH = 1024, 1.25


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(rng, cells, size=SIZE):
    grid = Image.fromarray(rng.random((cells + 1, cells + 1)).astype(np.float32), mode="F")
    return np.asarray(grid.resize((size, size), Image.BICUBIC))


def blur(a, r):
    k = np.ones(2 * r + 1) / (2 * r + 1)
    for axis in (0, 1):
        pad = [(r, r) if i == axis else (0, 0) for i in (0, 1)]
        a = np.apply_along_axis(lambda v: np.convolve(v, k, "valid"), axis, np.pad(a, pad, mode="edge"))
    return a


def pictures(seed=7):
    rng = np.random.default_rng(seed)
    line = (np.arange(SIZE) + 0.5) / SIZE * 2 * REACH - REACH
    x, y = np.meshgrid(line, line)
    # THE EDGES OF THE SLABS ARE NOT RULED: the places are pushed a little before the nearest slab is asked for.
    bend = 0.05
    xb = x + bend * (noise(rng, 14) - 0.5) + 0.02 * (noise(rng, 60) - 0.5)
    yb = y + bend * (noise(rng, 14) - 0.5) + 0.02 * (noise(rng, 60) - 0.5)
    # LARGE SLABS AT THE RIM, RUBBLE IN THE MIDDLE, and no even rings: every place is thrown far from its ring.
    seeds = []
    for radius, count, throw in ((0.10, 4, 0.5), (0.27, 9, 0.4), (0.46, 10, 0.34), (0.70, 9, 0.30), (1.0, 11, 0.22), (1.35, 13, 0.2),
                                 (1.7, 16, 0.1)):
        turn = rng.random() * 6.28
        for i in range(count):
            a = turn + (i + 0.8 * (rng.random() - 0.5)) * 2 * np.pi / count
            r = radius * (1 + 2 * throw * (rng.random() - 0.5))
            seeds.append((r * np.cos(a), r * np.sin(a)))
    seeds = np.array(seeds)
    far = np.stack([(xb - sx) ** 2 + (yb - sy) ** 2 for sx, sy in seeds])
    order = np.argpartition(far, 1, axis=0)[:2]
    near = np.take_along_axis(far, order, 0)
    swap = near[0] > near[1]
    first, second = np.where(swap, order[1], order[0]), np.where(swap, order[0], order[1])
    d1, d2 = np.minimum(*near), np.maximum(*near)
    apart = np.hypot(*(seeds[first] - seeds[second]).transpose(2, 0, 1))
    to_edge = (d2 - d1) / (2 * apart + 1e-6)

    rc = np.hypot(seeds[:, 0], seeds[:, 1])
    lot = rng.random((len(seeds), 4))
    # THE RIM IS A LEDGE: the outermost slabs that fell lie a good way down at once.
    deep = smooth(0.95, 0.25, rc) * 0.42 + np.where(rc < 0.86, 0.26 + 0.18 * lot[:, 0], 0)
    out = seeds / np.maximum(rc, 1e-3)[:, None]
    lean = np.where(rc < 0.86, 0.5 + 0.8 * lot[:, 1], 0) * smooth(0.05, 0.4, rc)
    side = np.where(rc < 0.86, (lot[:, 2] - 0.5) * 1.1, 0)
    ox, oy = x - seeds[first][..., 0], y - seeds[first][..., 1]
    o = out[first]
    depth = deep[first] - (ox * o[..., 0] + oy * o[..., 1]) * lean[first] + (ox * -o[..., 1] + oy * o[..., 0]) * side[first]
    r = np.hypot(x, y)
    # What is missing: slabs fell out in the middle, and the ground below glows.
    gone = (rc > 0.1) & (rc < 0.42) & (lot[:, 3] < 0.2)
    hole = gone[first]
    grain = 0.5 * noise(rng, 90) + 0.3 * noise(rng, 200) + 0.2 * noise(rng, 30)
    depth = np.where(hole, 0.93 + 0.07 * grain, depth + 0.035 * (grain - 0.5) * (rc[first] < 0.86))
    width = 0.026 * smooth(1.22, 0.75, r) * (0.55 + 0.9 * noise(rng, 24))
    gap = 1 - smooth(width * 0.55, width + 1e-4, to_edge)
    gap = np.where(width < 0.002, 0, gap)
    fall = np.where(r < 0.9, 0.42, 0.42 * smooth(1.2, 0.9, r))
    depth = np.clip(np.maximum(depth, 0) + gap * fall, 0, 1)
    embers = smooth(0.35, 0.7, noise(rng, 26))
    glow = np.clip(gap * smooth(0.72, 0.30, r) * smooth(0.3, 0.6, noise(rng, 9)) * 0.75 + hole * (0.08 + 0.55 * embers), 0, 1)
    shade = np.clip(0.35 + 0.4 * lot[:, 0][first] + 0.5 * (grain - 0.5), 0, 1)
    # NOTHING REACHES THE PICTURE'S BORDER.
    inside = smooth(1.21, 1.12, r)
    depth, glow = depth * inside, glow * inside
    cover = inside * np.clip(np.maximum(gap * smooth(1.22, 1.02, r), (rc[first] < 0.86) * 1.0), 0, 1)
    depth = blur(blur(depth, 2), 1)
    step = 2 * REACH / SIZE
    gy, gx = np.gradient(depth, step)
    open_ = np.clip(1 - 2.4 * np.clip(depth - blur(depth, 22), 0, 1) - 1.6 * np.clip(depth - blur(depth, 7), 0, 1), 0, 1)
    a = np.stack([depth, glow, shade, blur(cover, 1)], -1)
    b = np.stack([gx / 16 + 0.5, gy / 16 + 0.5, open_, np.ones_like(depth)], -1)
    return np.clip(a, 0, 1), np.clip(b, 0, 1)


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
        i = np.clip(((q / radius / REACH) * 0.5 + 0.5) * SIZE, 0, SIZE - 1).astype(int)
        return pic[i[..., 1], i[..., 0]]
    hit, done = np.zeros(at.shape[:2]), np.zeros(at.shape[:2], bool)
    for k in range(1, 97):
        s = k / 96
        below = look(a, at[..., :2] + slope * (deep * s)[..., None] if False else at[..., :2] + slope * deep * s)[..., 0] <= s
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
    folder = pathlib.Path(sys.argv[1])
    a, b = pictures()
    for name, pic in (("T_Pit_A", a), ("T_Pit_B", b)):
        Image.fromarray((pic * 255 + 0.5).astype(np.uint8), "RGBA").save(folder / f"{name}.png")
    rows = []
    for level in (0.45, 0.07):
        rows.append(np.hstack([seen(a, b, blocks(level), radius=500.0, deep=d, wide=620, high=400) for d in (40.0, 80.0, 110.0)]))
    Image.fromarray((np.vstack(rows) * 255).astype(np.uint8)).save(folder / "preview.png")
    print("made")
