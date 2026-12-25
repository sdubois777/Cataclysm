"""The one set of pictures that every Demonic thing of ours wears: black stone, forged iron, iron worn by hands, coals, blood, skin and horn.

    python demon_surfaces.py <folder> [<surface> ...]

It writes `demon_colour.png`, `demon_normal.png` (Unreal's way round) and `demon_orm.png`, 2048 by 2048: strips that run 200 cm from left to right
and meet themselves again there, as War's do (`war_surfaces.py`), whose noise and lines this file uses. The third picture holds how open a place
is, how rough, and in blue TWO THINGS: metal where a model's corner colour has alpha 1, heat where it has alpha 0. So one and the same
material shows a coal that burns and a chain that does not, and a model decides by its corners how hot a place is. With names of surfaces only those are drawn anew
into the pictures that lie in the folder.
"""

from __future__ import annotations

import concurrent.futures
import pathlib
import sys

import numpy as np
from war_surfaces import EDGE, LONG_CM, Strip, mix, step, stored

SIZE = 2048
CM = LONG_CM / SIZE

#: Where each surface lies, from the picture's lower edge.
STRIPS = {"stone": (0.00, 0.30), "iron": (0.38, 0.51), "worn": (0.51, 0.57), "coal": (0.57, 0.74), "blood": (0.74, 0.84), "skin": (0.84, 0.94), "horn": (0.94, 1.00), "lit": (0.30, 0.38)}
#: How hot the strip `lit` can be: it is the same stone, for the places that coals beside it shine on.
SHONE = 0.40


class Dark(Strip):
    """War's strip at another place and with luck of its own."""

    strips, luck = STRIPS, 5000

    def __init__(self, name):
        low, high = self.strips[name]
        self.first, self.last = round(low * SIZE), round(high * SIZE)
        self.u, self.v = np.meshgrid(np.arange(SIZE) * CM, np.arange(self.last - self.first) * CM)
        self.seed = self.luck + 100 * list(self.strips).index(name)

    def lines(self, how_many, long, wide, seed, tilt=0.0):
        """War's lines, worked out for this picture's own size: thin splits that start and end in a point."""
        rng = np.random.default_rng(self.seed + seed)
        out, high = np.zeros_like(self.u), (self.last - self.first) * CM
        for _ in range(how_many):
            length, middle, up = long * rng.uniform(0.35, 1.0), rng.uniform(0, LONG_CM), rng.uniform(0, high)
            lean, bow = rng.uniform(-1, 1) * tilt, rng.uniform(-1, 1)
            columns = (np.arange(int(length / CM) + 3) + int((middle - length / 2) / CM)) % SIZE
            along = (self.u[:, columns] - middle + LONG_CM / 2) % LONG_CM - LONG_CM / 2
            part = np.clip(1 - np.abs(2 * along / length), 0, 1)
            path = up + lean * along + 0.03 * length * np.sin(along / length * 5 + bow * 3) + 0.12 * np.sin(along * 1.3 + bow * 9)
            here = wide * rng.uniform(0.5, 1.0) * np.sqrt(part) + 1e-6
            out[:, columns] = np.maximum(out[:, columns], (part > 0) * np.clip(1.5 - np.abs(self.v[:, columns] - path) / here, 0, 1))
        return out

    def lumps(self, size, seed):
        """Pieces about `size` cm wide that lie against each other: how far a place is from the gap beside its piece, and the piece's own number."""
        rng = np.random.default_rng(self.seed + seed)
        many, rows = round(LONG_CM / size), int(np.ceil((self.last - self.first) * CM / size)) + 2
        wide = LONG_CM / many
        off, luck = rng.uniform(0.08, 0.92, (rows, many, 2)), rng.uniform(0, 1, (rows, many))
        bent_u, bent_v = self.u + 0.16 * size * self.n(size, seed + 1), self.v + 0.16 * size * self.n(size, seed + 2)
        i, j = np.floor(bent_v / size).astype(int) + 1, np.floor(bent_u / wide).astype(int)
        near, second, mine = np.full(self.u.shape, 1e9), np.full(self.u.shape, 1e9), np.zeros(self.u.shape)
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                row, column = np.clip(i + a, 0, rows - 1), (j + b) % many
                far = np.hypot(bent_u - (j + b + off[row, column, 0]) * wide, bent_v - (row - 1 + off[row, column, 1]) * size)
                first = far < near
                second = np.where(first, near, np.minimum(second, far))
                mine = np.where(first, luck[row, column], mine)
                near = np.where(first, far, near)
        return (second - near) / 2, mine


def stone(name="stone"):
    """Hewn black stone: the strokes of a pointed iron, soot, ash that stays in the hollows, and thin old splits.

    `lit` is the same stone where the light of coals falls on it: what stands out catches more of it than the hollows."""
    s = Dark(name)
    broad, grain = s.rough(17, 1, 5), s.rough(2.2, 2, 5)
    # THE STROKES lie side by side in patches, and each patch was hewn from another side.
    patch = s.n(13, 3)
    strokes = np.where(patch > 0, np.sin((s.u * 0.62 + s.v) * 1.9 + 2.5 * s.n(7, 4)), np.sin((s.v - s.u * 0.9) * 1.7 + 2.5 * s.n(7, 5)))
    strokes = strokes * step(np.abs(patch), 0.05, 0.3) * step(s.rough(11, 6, 3), -0.3, 0.35)
    pits = step(s.n(1.5, 7), 0.42, 0.75)
    # CHIPS: where a flake came off there is a flat hollow, each leaning its own way, with a sharp step to the next. A model of few triangles
    # has none of its own, so the picture must carry them.
    flakes = 0.0
    for size, deep, seed in ((15.0, 0.75, 21), (6.5, 0.26, 25)):
        gap, luck = s.lumps(size, seed)
        way = luck * 2 * np.pi * 7
        lean = np.sin((s.u * np.round(np.cos(way) * 9) / LONG_CM + 0.05 * s.v * np.sin(way)) * 2 * np.pi)
        flakes = flakes + deep * ((luck * 3.7 % 1) - 0.5 + 0.55 * lean) * step(gap, -0.2, 0.9)
    split = np.maximum(s.lines(16, 24, 0.15, 8, tilt=0.8), 0.9 * step(s.crests(38, 11), 0.984, 0.996) * step(s.rough(15, 12, 3), 0.0, 0.3))
    high = 0.50 * flakes + 0.24 * broad + 0.10 * grain + 0.055 * strokes - 0.12 * pits - 0.34 * split
    colour = mix((0.012, 0.0115, 0.0125), (0.050, 0.047, 0.047), step(0.8 * broad + 0.6 * grain + 0.25 * strokes + 0.75 * flakes, -0.85, 1.05))
    # WHERE HEAT HAS BEEN the stone is browner; the ash in it is what the lamp finds.
    colour = mix(colour, (0.036, 0.020, 0.014), 0.55 * step(s.rough(26, 9, 3), 0.08, 0.6))
    colour = mix(colour, (0.115, 0.108, 0.102), 0.62 * step(s.rough(8, 10, 5) - 0.5 * broad, 0.22, 0.85))
    colour = mix(colour, (0.003, 0.003, 0.003), np.maximum(split, 0.5 * pits))
    return colour, high, 0.80 + 0.10 * grain - 0.16 * step(broad, 0.3, 0.9), np.zeros_like(broad) if name == "stone" else SHONE * (0.35 + 0.65 * step(high, -0.35, 0.45)) * (1 - split)


def forged(name):
    """Black iron out of a bad smithy; `worn` is the same where hands and chains have rubbed it for years."""
    s, rubbed = Dark(name), name == "worn"
    marks, grain = np.maximum(s.n(4.4, 1), s.n(3.3, 2)) - 0.25, s.rough(1.1, 3, 4)
    eaten = step(s.rough(9, 4, 4) + 0.35 * grain, 0.18 if not rubbed else 0.62, 0.60 if not rubbed else 1.0)
    low, light = ((0.020, 0.019, 0.020), (0.056, 0.053, 0.052)) if not rubbed else ((0.045, 0.041, 0.038), (0.135, 0.124, 0.114))
    colour = mix(low, light, step(0.75 * grain + 0.22 * marks + 0.55 * s.rough(24, 9, 3), -0.95, 1.15))
    colour = mix(colour, mix((0.022, 0.010, 0.006), (0.098, 0.039, 0.018), step(s.rough(2.4, 5, 4), -0.45, 0.6)), 0.9 * eaten)
    line = s.lines(70 if rubbed else 36, 9, 0.05, 6, tilt=0.8)
    colour = mix(colour, (0.30, 0.285, 0.27), 0.6 * line * (1 - eaten))
    return colour, -0.10 * step(marks, -0.1, 0.55) + (0.02 + 0.05 * eaten) * grain - 0.03 * line, (0.44 if rubbed else 0.54) + 0.12 * grain + 0.34 * eaten, 0.92 - 0.8 * eaten


def coal():
    """Pieces of charcoal. THEY BURN ONLY IN THE GAPS AND AT SOME EDGES: most of a piece is black with a skin of ash."""
    s = Dark("coal")
    gap, luck = s.lumps(5.2, 1)
    small, _ = s.lumps(1.7, 11)
    grain = s.rough(1.4, 3, 4)
    top = step(gap, 0.05, 1.3)
    colour = mix((0.006, 0.005, 0.005), (0.030, 0.027, 0.026), step(grain + luck - 0.5, -0.6, 0.7))
    colour = mix(colour, (0.16, 0.145, 0.135), 0.62 * step(s.rough(4, 4, 4) + 0.6 * luck, 0.35, 0.95) * top)
    # A THIRD OF THE PIECES still burns along its own fine splits too; the others are dead.
    burns = step(luck, 0.58, 0.75)
    heat = np.maximum(1 - step(gap + 0.35 * grain, 0.10, 0.85), burns * 0.75 * (1 - step(small + 0.15 * grain, 0.02, 0.22)))
    # IN PATCHES: beside a place that burns lies one that is dead.
    heat = heat * (0.05 + 0.95 * step(s.rough(13, 5, 3), -0.10, 0.40)) * (0.35 + 0.65 * step(s.n(5, 6), -0.4, 0.3))
    return colour, 0.75 * np.minimum(gap, 1.6) + 0.10 * np.minimum(small, 0.4) + 0.06 * grain, 0.92 - 0.1 * grain, np.clip(heat, 0, 1)


def blood():
    """Thick, dark and wet, with a skin that has begun to dry. DARK, so that it is never taken for one of the red warnings, and yet red:
    painted nearly black it showed only the sky, and looked like milk."""
    s = Dark("blood")
    skin, fine = s.rough(15, 1, 4, long=1.8), s.rough(2.2, 2, 3)
    dry = step(skin, 0.10, 0.42)
    # NO FOLDS in the skin: thin light lines on it were read as scratches. One broad soft light lies on it instead.
    colour = mix((0.0450, 0.0023, 0.0018), (0.0230, 0.0029, 0.0022), dry)
    colour = mix(colour, (0.056, 0.0058, 0.0042), 0.35 * step(fine, 0.1, 0.8) * dry)
    return colour, 0.03 * skin + 0.03 * dry + 0.006 * fine * dry, 0.40 + 0.12 * dry, np.zeros_like(dry)


def skin():
    """Flayed and dried skin, pale against the stone, with lines of writing burnt into it."""
    s = Dark("skin")
    creases, stain = step(s.crests(3.6, 1, long=0.8), 0.88, 0.99), s.rough(10, 2, 5)
    colour = mix((0.135, 0.088, 0.058), (0.31, 0.235, 0.165), step(stain + 0.5 * s.rough(2.5, 3, 3), -0.7, 0.7))
    colour = mix(colour, (0.085, 0.022, 0.014), 0.7 * step(s.rough(13, 4, 4), 0.20, 0.62))
    # THE WRITING: rows 1.7 cm apart, words of uneven length, letters that are only strokes.
    row = s.v / 1.7
    letters = np.abs((row % 1) - 0.5 + 0.34 * s.n(0.9, 9) + 0.22 * np.sin(s.u * 2 * np.pi * 170 / LONG_CM + 7 * np.floor(row) + 5 * s.n(2.2, 6)))
    word = step(s.n(5, 7, long=1.3) + 0.6 * np.sin(np.floor(row) * 2.4), -0.35, -0.2)
    ink = (1 - step(letters, 0.05, 0.13)) * word * step(s.rough(7, 8, 3), -0.55, -0.2)
    colour = mix(colour, (0.012, 0.007, 0.005), np.maximum(0.88 * ink, 0.55 * creases))
    return colour, 0.03 * stain - 0.10 * creases - 0.03 * ink, 0.66 + 0.12 * stain, np.zeros_like(ink)


def horn():
    """Horn and old bone: long fibres, darker toward one side, dirt in the splits."""
    s = Dark("horn")
    fibres, old = s.rough(0.8, 1, 3, long=16), s.rough(8, 2, 4, long=2)
    split = s.lines(46, 26, 0.09, 3, tilt=0.03)
    colour = mix((0.060, 0.045, 0.032), (0.215, 0.180, 0.135), step(old + 0.5 * fibres, -0.6, 0.8))
    return mix(colour, (0.012, 0.008, 0.006), split), 0.05 * fibres + 0.04 * old - 0.16 * split, 0.52 + 0.12 * fibres + 0.1 * old, np.zeros_like(old)


SURFACES = {"stone": stone, "lit": lambda: stone("lit"), "iron": lambda: forged("iron"), "worn": lambda: forged("worn"), "coal": coal, "blood": blood, "skin": skin, "horn": horn}


def pictures(only=(), surfaces=SURFACES, strips=STRIPS):
    """Colour, normal and open/rough/metal-or-heat between 0 and 1, the first row at the bottom."""
    colour, normal, orm = (np.zeros((SIZE, SIZE, 3)) for _ in range(3))
    with concurrent.futures.ThreadPoolExecutor(3) as workers:
        made = dict(workers.map(lambda name: (name, surfaces[name]()), only or surfaces))
    for name, (paint, high, rough, metal, *known) in made.items():
        rows = slice(round(strips[name][0] * SIZE), round(strips[name][1] * SIZE))
        n = np.stack((-(np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * CM), -np.gradient(high, CM, axis=0), np.ones_like(high)), -1)
        around = sum(np.roll(high, by, 1) for by in (-12, -6, 6, 12)) / 4
        # A SURFACE TAKEN OVER from another model brings a slope and an openness of its own, both between 0 and 1.
        slope, open_ = known or (0, 1)
        n = n + slope
        colour[rows], normal[rows] = paint, n / np.linalg.norm(n, axis=-1, keepdims=True)
        orm[rows] = np.stack((open_ * (1 - np.clip((around - high) / 0.5, 0, 0.75)), np.clip(rough, 0.05, 1), np.clip(metal, 0, 1)), -1)
    return {"colour": stored(colour), "normal": normal * (0.5, -0.5, 0.5) + 0.5, "orm": orm}


def main(first="demon", surfaces=SURFACES, strips=STRIPS):
    from PIL import Image  # Blender reads this file for the strips and has no Pillow.

    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    only = sys.argv[2:]
    for name, made in pictures(only, surfaces, strips).items():
        made = (np.clip(made, 0, 1) * 255 + 0.5).astype(np.uint8)
        if only:
            old = np.array(Image.open(folder / f"{first}_{name}.png"))[::-1].copy()
            for low, high in (strips[one] for one in only):
                rows = slice(round(low * SIZE), round(high * SIZE))
                old[rows] = made[rows]
            made = old
        Image.fromarray(made[::-1]).save(folder / f"{first}_{name}.png")
        print("wrote", folder / f"{first}_{name}.png")


__all__ = ["EDGE", "LONG_CM", "STRIPS", "pictures"]

if __name__ == "__main__":
    main()
