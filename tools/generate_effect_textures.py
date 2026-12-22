"""Make the grey pictures this project's own effects are drawn with.

    python tools/generate_effect_textures.py            # write them
    python tools/generate_effect_textures.py --check    # compare the files with what this makes

FIVE PICTURES, into `game/SourceArt/Effects/`, and each is used by our first two effects (the Demonic layer and the glow
on the body). `docs/Niagara_Conventions.md`, "What a finished effect is made of", says why these: two copies of a noise that
slide over each other and are multiplied never seem to repeat, and a soft shape decides where they show.

    T_FX_Noise      clouds, repeats at its edges. Mostly middle greys: black in a noise makes holes that visibly slide.
    T_FX_Streaks    the same stretched upward, repeats at its edges: the licking of a flame.
    T_FX_Flame      a tongue of flame, wide below and pointed above.
    T_FX_Soft       a round spot, bright in the middle, that reaches nought before the edge.
    T_FX_Ember      a thin bright splinter with a faint glow.

EVERYTHING IS CALCULATED HERE from a fixed seed; nothing is copied or taken from an art pack. Only Pillow and the
standard library are used, because those are what `tools/requirements.txt` has.
"""
from __future__ import annotations

import argparse
import math
import pathlib
import random
import sys

from PIL import Image

FOLDER = pathlib.Path(__file__).resolve().parents[1] / "game" / "SourceArt" / "Effects"
SIZE = 256


def lattice(seed: int, across: int, down: int) -> list[list[float]]:
    rng = random.Random(seed)
    return [[rng.random() for _ in range(across)] for _ in range(down)]


def smooth(t: float) -> float:
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def layer(seed: int, across: int, down: int) -> list[float]:
    """Random values at `across` by `down` points, joined smoothly, repeating at the edges."""
    grid = lattice(seed, across, down)
    columns = []
    for x in range(SIZE):
        at = x * across / SIZE
        left = int(at)
        columns.append((left % across, (left + 1) % across, smooth(at - left)))
    values = []
    for y in range(SIZE):
        at = y * down / SIZE
        top = int(at)
        upper, lower, t = grid[top % down], grid[(top + 1) % down], smooth(at - top)
        for left, right, s in columns:
            a = upper[left] + (upper[right] - upper[left]) * s
            b = lower[left] + (lower[right] - lower[left]) * s
            values.append(a + (b - a) * t)
    return values


def clouds(seed: int, across: int, down: int, octaves: int) -> list[float]:
    """Layers of noise, each twice as fine and half as strong, stretched to 0.15 to 1."""
    total = [0.0] * (SIZE * SIZE)
    for octave in range(octaves):
        weight = 0.5 ** octave
        fine = layer(seed + octave, across << octave, down << octave)
        total = [t + weight * f for t, f in zip(total, fine, strict=True)]
    low, high = min(total), max(total)
    return [0.15 + 0.85 * (t - low) / (high - low) for t in total]


def drawn(shape) -> list[float]:
    """`shape(x, y)` over the picture, both from -1 to 1, y upward."""
    return [min(1.0, max(0.0, shape((x + 0.5) / SIZE * 2.0 - 1.0, 1.0 - (y + 0.5) / SIZE * 2.0)))
            for y in range(SIZE) for x in range(SIZE)]


def fall(distance: float, power: float) -> float:
    """1 in the middle, 0 at a distance of 0.96 and beyond, so that nothing is cut off at the picture's edge."""
    return max(0.0, 1.0 - distance / 0.96) ** power


def soft(x: float, y: float) -> float:
    return fall(math.hypot(x, y), 2.0)


def flame(x: float, y: float) -> float:
    up = (y + 0.96) / 1.92
    if not 0.0 < up < 1.0:
        return 0.0
    # Widest a third of the way up, and narrowing to a point; 0.40 is the greatest the curve comes to.
    width = 0.75 * up ** 0.5 * (1.0 - up) ** 0.9 / 0.40
    across = max(0.0, 1.0 - (abs(x) / max(width, 1e-6)) ** 2) ** 2.0
    return across * min(1.0, up / 0.2) * min(1.0, (1.0 - up) / 0.5)


def ember(x: float, y: float) -> float:
    return fall(math.hypot(x / 0.16, y / 0.85), 0.8) + 0.25 * fall(math.hypot(x / 0.6, y), 2.5)


PICTURES = {
    "T_FX_Noise": lambda: clouds(11, 4, 4, 5),
    "T_FX_Streaks": lambda: clouds(29, 8, 2, 4),
    "T_FX_Flame": lambda: drawn(flame),
    "T_FX_Soft": lambda: drawn(soft),
    "T_FX_Ember": lambda: drawn(ember),
}


def picture(name: str) -> Image.Image:
    made = Image.new("L", (SIZE, SIZE))
    made.putdata([round(value * 255.0) for value in PICTURES[name]()])
    return made


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; fail if a file is not what this makes")
    check = parser.parse_args().check
    wrong = []
    for name in PICTURES:
        path = FOLDER / f"{name}.png"
        made = picture(name)
        if check:
            if not path.is_file() or Image.open(path).tobytes() != made.tobytes():
                wrong.append(path.name)
        else:
            FOLDER.mkdir(parents=True, exist_ok=True)
            made.save(path)
            print(f"wrote {path.name}")
    if wrong:
        print("Not what tools/generate_effect_textures.py makes: " + ", ".join(wrong))
        return 1
    if check:
        print(f"{len(PICTURES)} pictures are what this makes.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
