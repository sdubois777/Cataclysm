"""The one set of pictures all of War's machines wear: oak, forged iron, steel, rope, leather, blue-grey cloth and brown earth.

    python tools/models/war_surfaces.py <folder>

Plain numpy, no Blender. It writes `war_colour.png`, `war_normal.png` (Unreal's way round, green down) and `war_orm.png` (red how open, green
how rough, blue how much metal). Each surface is a strip that repeats along its length, 200 cm long, so a beam of any length finds its
grain and two beams that begin at another place never look alike.

NOTHING IS CLEAN: the Demonic Warhammer was "a little too cartoony" for the project owner, and one of the reasons was even colour and
even edges. NOTHING IS TAKEN FROM A PACK, so all of it may go into git.
"""

from __future__ import annotations

import concurrent.futures
import pathlib
import sys

import numpy as np

LONG_CM = 200.0
SIZE = 2048
CM = LONG_CM / SIZE
#: Each strip's lower and upper end in the picture, from 0 at the bottom to 1 at the top.
STRIPS = {"oak": (0.00, 0.20), "oak_end": (0.20, 0.26), "iron": (0.26, 0.46), "rust": (0.46, 0.54), "steel": (0.54, 0.61), "rope": (0.61, 0.65),
          "leather": (0.65, 0.72), "cloth": (0.72, 0.82), "earth": (0.82, 0.95), "shell": (0.95, 1.00)}
#: How much of a strip stays unused at each edge, so that a small picture far away does not mix two surfaces.
EDGE = 0.004
#: Strands across the rope's strip, which goes once round a rope, and strands along its 200 cm. Whole numbers, or the seam shows.
STRANDS, TURNS = 3, 50


#: The noise is laid out askew, so that its lumps never line up with a strip's edges.
ASKEW = np.array([[0.36, 0.48, -0.80], [-0.80, 0.60, 0.00], [0.48, 0.64, 0.60]])


def noise(points, size, seed=0):
    """Smooth noise between about -1 and 1 with lumps about `size` cm wide."""
    q = np.asarray(points, float) @ ASKEW.T / size
    i = np.floor(q).astype(np.int64)
    f = q - i
    w = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros(q.shape[:-1])
    for corner in range(8):
        o = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
        k = i + o
        h = (k[..., 0] * 374761393 + k[..., 1] * 668265263 + k[..., 2] * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
        h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
        h ^= h >> 16
        slope = np.stack((h & 1023, h >> 10 & 1023, h >> 20 & 1023), -1) / 511.5 - 1
        out += np.prod(np.where(o, w, 1 - w), -1) * (slope * (f - o)).sum(-1)
    return np.clip(out * 1.7, -1, 1)


class Strip:
    """One surface: where its points lie, and noise on them that meets itself again after 200 cm."""

    def __init__(self, name):
        low, high = STRIPS[name]
        self.first, self.last = round(low * SIZE), round(high * SIZE)
        self.u, self.v = np.meshgrid(np.arange(SIZE) * CM, np.arange(self.last - self.first) * CM)
        self.seed = 100 * list(STRIPS).index(name)

    def n(self, size, seed, long=1.0, bend=0.0):
        """`long` is how much longer than wide the lumps are, `bend` moves them across in cm."""
        turn = self.u / LONG_CM * 2 * np.pi
        far = LONG_CM / (2 * np.pi) / long
        return noise(np.stack((far * np.cos(turn), far * np.sin(turn), self.v + bend + 40), -1), size, self.seed + seed)

    def rough(self, size, seed, layers=4, **ways):
        """Noise with smaller noise on it."""
        return sum(self.n(size / 2**k, seed + 7 * k, **ways) * 0.5**k for k in range(layers)) / 1.6

    def lines(self, how_many, long, wide, seed, tilt=0.0):
        """Long thin splits or scratches that start and end in a point, from 0 to 1. They never close to a ring."""
        rng = np.random.default_rng(self.seed + seed)
        out, high = np.zeros_like(self.u), (self.last - self.first) * CM
        for _ in range(how_many):
            length, middle, up = long * rng.uniform(0.35, 1.0), rng.uniform(0, LONG_CM), rng.uniform(0, high)
            lean, bow = rng.uniform(-1, 1) * tilt, rng.uniform(-1, 1)
            # ONLY THE PART OF THE STRIP THE LINE CROSSES is worked on.
            tall = abs(lean) * length / 2 + 0.012 * length + 1
            box = slice(max(0, int((up - tall) / CM)), max(1, int((up + tall) / CM))), (np.arange(int(length / CM) + 3) + int((middle - length / 2) / CM)) % SIZE
            along = (self.u[box] - middle + LONG_CM / 2) % LONG_CM - LONG_CM / 2
            part = np.clip(1 - np.abs(2 * along / length), 0, 1)
            path = up + lean * along + 0.012 * length * np.sin(along / length * 5 + bow * 3) + 0.05 * np.sin(along * 1.3 + bow * 9)
            here = wide * rng.uniform(0.5, 1.0) * np.sqrt(part) + 1e-6
            out[box] = np.maximum(out[box], (part > 0) * np.clip(1.5 - np.abs(self.v[box] - path) / here, 0, 1))
        return out

    def crests(self, size, seed, **ways):
        return 1 - np.abs(self.n(size, seed, **ways))


def step(a, low, high):
    t = np.clip((a - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, share):
    return np.asarray(a, float) * (1 - share[..., None]) + np.asarray(b, float) * share[..., None]


# Every surface gives: colour (linear), height in cm, how rough, how much metal --------------------------------------------


def oak():
    s = Strip("oak")
    sway = 1.6 * s.n(16, 1, long=4)
    fibres = s.rough(0.9, 2, 3, long=22, bend=sway)
    bands = s.n(2.6, 3, long=12, bend=sway)
    split = s.lines(60, 70, 0.17, 4, tilt=0.012)
    colour = mix((0.046, 0.032, 0.021), (0.104, 0.076, 0.051), step(fibres + 0.6 * bands, -0.55, 0.65))
    # WEATHERED GREY where the wood is dry, dark where hands and oil have been.
    colour = mix(colour, (0.122, 0.112, 0.097), 0.85 * step(s.rough(24, 6, 3, long=2), -0.45, 0.45))
    colour = mix(colour, (0.022, 0.014, 0.009), 0.75 * step(s.rough(15, 7, 3), 0.12, 0.6))
    colour = mix(colour, (0.007, 0.005, 0.004), split)
    dents = step(s.n(5.5, 8), 0.45, 0.8)
    return colour, 0.055 * fibres + 0.06 * bands - 0.30 * split - 0.14 * dents, 0.80 + 0.10 * fibres, np.zeros_like(fibres)


def oak_end():
    s = Strip("oak_end")
    far = np.hypot((s.u % 20) - 10 + 1.3 * s.n(7, 1), s.v - 7 + 1.0 * s.n(6, 2))
    rings = np.sin(far * 7.5 + 1.2 * s.n(3, 3))
    turn = np.arctan2(s.v - 7, (s.u % 20) - 10)
    crack = step(np.cos(turn * 5 + 1.4 * s.n(5, 4)), 0.985, 0.999) * step(far, 0.6, 2.5)
    colour = mix((0.045, 0.028, 0.016), (0.105, 0.072, 0.044), step(rings + 0.7 * s.n(1.2, 5), -1.2, 1.3))
    colour = mix(mix(colour, (0.026, 0.018, 0.012), 0.7 * step(s.rough(6, 6), 0.0, 0.6)), (0.006, 0.004, 0.003), crack)
    return colour, 0.03 * rings - 0.35 * crack, 0.88 + 0.05 * rings, np.zeros_like(rings)


def forged(name, rusty):
    s = Strip(name)
    # THE HAMMER'S MARKS: shallow flat hollows beside each other, no two alike.
    marks = np.maximum(s.n(4.6, 1), s.n(3.7, 2)) - 0.25
    grain, stains = s.rough(1.1, 3, 4), s.rough(13, 4, 4)
    eaten = step(stains + 0.35 * grain, 0.40 - rusty, 0.78 - rusty)
    colour = mix((0.034, 0.033, 0.034), (0.078, 0.075, 0.074), step(grain + 0.5 * marks, -0.6, 0.8))
    rust = mix((0.028, 0.017, 0.011), (0.088, 0.043, 0.024), step(s.rough(2.4, 5, 4), -0.45, 0.6))
    colour = mix(colour, rust, 0.92 * eaten)
    line = s.lines(110 if name == "iron" else 40, 11, 0.05, 6, tilt=0.9)
    colour = mix(colour, (0.20, 0.195, 0.19), 0.7 * line * (1 - eaten))
    return (colour, -0.10 * step(marks, -0.1, 0.55) + (0.02 + 0.05 * eaten) * grain - 0.03 * line, 0.50 + 0.12 * grain + 0.34 * eaten,
            0.92 - 0.82 * eaten)


def steel():
    s = Strip("steel")
    grain, stains = s.rough(0.7, 1, 3, long=9), s.rough(9, 2, 4)
    colour = mix((0.240, 0.240, 0.242), (0.400, 0.398, 0.392), step(grain + 0.8 * s.n(6, 3, long=3), -0.8, 0.9))
    dull = step(stains, 0.02, 0.62)
    colour = mix(colour, (0.085, 0.066, 0.050), 0.62 * dull)
    nick = s.lines(70, 7, 0.05, 4, tilt=1.4)
    return colour, 0.012 * grain - 0.05 * nick - 0.02 * dull, 0.54 + 0.06 * grain + 0.22 * dull, 0.82 - 0.40 * dull


def rope():
    s = Strip("rope")
    high = (s.last - s.first) * CM
    turn = STRANDS * s.v / high + TURNS * s.u / LONG_CM
    round_ = np.sqrt(np.clip(1 - (2 * (turn % 1) - 1) ** 2, 0, 1))
    fibres = noise(np.stack(((turn % STRANDS) * 9, (s.u - 1.6 * (turn % 1)) * 0.55, 0 * turn), -1), 0.9, 5)
    fibres = np.where(s.u > LONG_CM - 1.0, 0.0, fibres)
    colour = mix((0.028, 0.021, 0.013), (0.140, 0.108, 0.070), step(round_ + 0.25 * fibres, 0.25, 1.15))
    colour = mix(colour, (0.045, 0.033, 0.023), 0.75 * step(s.rough(10, 1, 3), 0.0, 0.6))
    return colour, 0.55 * round_ + 0.05 * fibres, 0.93 + 0.04 * fibres, np.zeros_like(turn)


def leather():
    s = Strip("leather")
    creases = step(s.crests(2.2, 1, long=0.7), 0.90, 0.99)
    pores, worn = s.rough(0.6, 2, 2), step(s.rough(8, 3, 3), 0.05, 0.6)
    colour = mix(mix((0.034, 0.020, 0.013), (0.105, 0.064, 0.038), worn), (0.010, 0.006, 0.004), 0.8 * creases)
    return colour, 0.02 * pores - 0.08 * creases, 0.56 + 0.10 * pores + 0.12 * worn, np.zeros_like(pores)


def cloth():
    s = Strip("cloth")
    # THE WEAVE IS COARSE, but what is seen from eight meters is the dirt, the faded folds and the run-down stains.
    weave = np.sin(s.u * 2 * np.pi * 360 / LONG_CM) * np.sin(s.v * 2 * np.pi * 1.8)
    folds, dirt = s.rough(5, 1, 4, long=6), s.rough(13, 2, 5, long=1.6)
    colour = mix((0.066, 0.091, 0.128), (0.176, 0.218, 0.270), step(folds + 0.5 * s.n(30, 3), -0.6, 0.8))
    colour = mix(colour, (0.062, 0.048, 0.034), 0.72 * step(dirt, 0.05, 0.55))
    colour = mix(colour, (0.017, 0.017, 0.019), 0.62 * step(s.rough(9, 4, 4, long=2.4), 0.26, 0.60))
    return colour * (1 + 0.10 * weave[..., None]), 0.03 * weave + 0.10 * folds, 0.92 + 0.03 * weave, np.zeros_like(weave)


def earth():
    s = Strip("earth")
    lumps, crumbs = s.rough(5, 1, 4), s.rough(1.3, 2, 3)
    stones = step(s.n(2.6, 3), 0.50, 0.62)
    # PACKED CLAY, DULL, one step lighter than a dungeon's floor: darker and deeper it looked like coal.
    colour = mix((0.034, 0.022, 0.013), (0.122, 0.080, 0.049), step(lumps + 0.6 * crumbs, -0.8, 0.9))
    colour = mix(colour, (0.150, 0.138, 0.124), 0.8 * stones)
    return colour, 0.24 * lumps + 0.10 * crumbs + 0.16 * stones, 0.97 - 0.10 * stones, np.zeros_like(lumps)


def shell():
    """What grows on creatures instead of iron: dark, in ridges across, a little shiny, with pale scratches."""
    s = Strip("shell")
    # RIDGES OF UNEVEN WIDTH: even ones looked like corrugated sheet.
    ridges = np.sin(s.u * 2 * np.pi * 70 / LONG_CM + 4.5 * s.rough(6, 1, 3))
    old, scratches = s.rough(7, 2, 4), step(s.crests(3.0, 3, long=2.5), 0.93, 0.99)
    colour = mix((0.021, 0.017, 0.014), (0.098, 0.074, 0.050), step(old + 0.18 * ridges, -0.6, 0.9))
    colour = mix(colour, (0.190, 0.165, 0.130), 0.55 * scratches)
    return colour, 0.07 * ridges - 0.05 * scratches, 0.46 + 0.10 * old + 0.2 * scratches, np.zeros_like(old)


SURFACES = {"oak": oak, "oak_end": oak_end, "iron": lambda: forged("iron", 0.0), "rust": lambda: forged("rust", 0.42), "steel": steel, "rope": rope,
            "leather": leather, "cloth": cloth, "earth": earth, "shell": shell}


def stored(linear):
    """As a colour picture holds it."""
    a = np.clip(linear, 0, 1)
    return np.where(a <= 0.0031308, 12.92 * a, 1.055 * a ** (1 / 2.4) - 0.055)


def pictures():
    """Colour, normal and open/rough/metal, each SIZE by SIZE by 3 between 0 and 1, the first row at the bottom."""
    colour, normal, orm = (np.zeros((SIZE, SIZE, 3)) for _ in range(3))
    # THREE AT A TIME: numpy works outside Python's lock, and the owner's machine is shared.
    with concurrent.futures.ThreadPoolExecutor(3) as workers:
        made = dict(zip(SURFACES, workers.map(lambda make: make(), SURFACES.values()), strict=True))
    for name, (paint, high, rough, metal) in made.items():
        rows = slice(round(STRIPS[name][0] * SIZE), round(STRIPS[name][1] * SIZE))
        across = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * CM)
        up = np.gradient(high, CM, axis=0)
        n = np.stack((-across, -up, np.ones_like(high)), -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        # HOW OPEN: what lies below its surroundings gets less light.
        around = sum(np.roll(high, by, 1) for by in (-24, -12, 12, 24)) / 4
        deep = np.clip((around - high) / 0.5, 0, 0.75)
        colour[rows] = stored(paint)
        normal[rows] = n * (0.5, -0.5, 0.5) + 0.5
        orm[rows] = np.stack((1 - deep, np.clip(rough, 0.05, 1), np.clip(metal, 0, 1)), -1)
    return {"colour": colour, "normal": normal, "orm": orm}


def main():
    from PIL import Image  # Blender reads this file for the strips and has no Pillow.

    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for name, made in pictures().items():
        Image.fromarray((np.clip(made[::-1], 0, 1) * 255 + 0.5).astype(np.uint8)).save(folder / f"war_{name}.png")
        print("wrote", folder / f"war_{name}.png")


if __name__ == "__main__":
    main()
