"""Draw the eight pictures the dungeon floors and walls are patterned with, one for each Cataclysm.

    python tools/dungeon_look_patterns.py

It writes `T_Look_<Cataclysm>.png` into `game/Saved/DungeonLookPatterns/`, which git ignores. Then
`tools/generate_dungeon_look_assets.py`, inside the editor, imports them as textures. The textures are in git and the
PNG files are not: the same script always draws the same pixels, and `tools/tests/test_dungeon_looks.py` checks that.

WHY PICTURES OF OUR OWN. The owner, 2026-12-21: "Each dungeon type will have its own look based on it's cataclysm
eventually". The bought packs are in no git, so a floor drawn from them is the grey test grid again on every other
checkout. These need no pack. They hold no colour: the colours are the table in
`game/Source/Cataclysm/Dungeon/CataclysmDungeonLook.cpp`, so a colour can change without drawing anything again.

WHAT A PIXEL HOLDS, in its four channels:

  red    how much of a gap this is: 0 on a slab, a plate or a shard, 1 in the joint, crack, seam or inlaid line
  green  the tone: how much of the surface's own colour shows, 1 all of it
  blue   which way the surface leans along the picture's x, 0.5 level
  alpha  which way it leans along the picture's y, 0.5 level

EVERY PICTURE REPEATS WITHOUT A SEAM: each function here is periodic over the picture, because the floor is patterned by
the place in the world and one picture is laid again and again.

THE SHAPES CARRY THE DIFFERENCE BETWEEN THE LOOKS, as issue #573 asks, not the colours: Death's are built slabs and
Void's are broken pieces; Famine's are flat plates with straight edges and Pestilence's are round.

NOTHING HERE MAY BE TAKEN FOR A GROUND HAZARD, the coordinating session's rule of 2026-12-21: no closed round line, no
pool, and every gap that glows or looks wet is narrow. `tools/tests/test_dungeon_looks.py` measures the gaps.

STANDARD LIBRARY ONLY, so the test can draw one on the check server, which installs no numeric library.
"""

from __future__ import annotations

import math
import multiprocessing
import pathlib
import random
import struct
import sys
import zlib

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
OUTPUT = REPO_ROOT / "game" / "Saved" / "DungeonLookPatterns"

#: Pixels along each side. At a tile of 6 m one pixel is 1.2 cm of floor.
SIZE = 512

#: What each look's file is called, by the Cataclysm's name in the game (`UCataclysmRoster::NameFor`).
FILE_NAME = "T_Look_{}"

Field = list[list[float]]


def smooth(low: float, high: float, value: float) -> float:
    """0 at `low`, 1 at `high`, and an even curve between."""
    t = min(1.0, max(0.0, (value - low) / (high - low)))
    return t * t * (3.0 - 2.0 * t)


def mix(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


class Noise:
    """Soft random values from 0 to 1 that repeat over the picture, summed over several sizes."""

    def __init__(self, seed: int, cells: int, octaves: int) -> None:
        self.layers = []
        draw = random.Random(seed)
        weight, total = 1.0, 0.0
        for _ in range(octaves):
            grid = [[draw.random() for _ in range(cells)] for _ in range(cells)]
            self.layers.append((cells, weight, grid))
            total += weight
            weight *= 0.5
            cells *= 2
        self.total = total

    def at(self, u: float, v: float) -> float:
        value = 0.0
        for cells, weight, grid in self.layers:
            x, y = u * cells, v * cells
            left, top = math.floor(x), math.floor(y)
            fx, fy = x - left, y - top
            fx, fy = fx * fx * (3.0 - 2.0 * fx), fy * fy * (3.0 - 2.0 * fy)
            upper, lower = grid[top % cells], grid[(top + 1) % cells]
            left %= cells
            right = (left + 1) % cells
            a = upper[left] + (upper[right] - upper[left]) * fx
            b = lower[left] + (lower[right] - lower[left]) * fx
            value += weight * (a + (b - a) * fy)
        return value / self.total


class Cells:
    """Random points, one in each square of a grid that repeats. Answers which is nearest and how far its border is."""

    def __init__(self, seed: int, cells: int, scatter: float) -> None:
        draw = random.Random(seed)
        self.cells = cells
        self.points = [[(0.5 + (draw.random() - 0.5) * scatter, 0.5 + (draw.random() - 0.5) * scatter, draw.random())
                        for _ in range(cells)] for _ in range(cells)]

    def at(self, u: float, v: float) -> tuple[float, float, float, float, float]:
        """(distance to the border, distance to the point, the point's own random value, x and y from the point), all
        lengths as shares of the picture's side."""
        cells = self.cells
        x, y = u * cells, v * cells
        column, row = math.floor(x), math.floor(y)
        first = second = 1e9
        near = other = (0.0, 0.0, 0.0)
        for dy in (-1, 0, 1):
            line = self.points[(row + dy) % cells]
            for dx in (-1, 0, 1):
                px, py, value = line[(column + dx) % cells]
                px += column + dx - x
                py += row + dy - y
                distance = px * px + py * py
                if distance < first:
                    second, other = first, near
                    first, near = distance, (px, py, value)
                elif distance < second:
                    second, other = distance, (px, py, value)
        apart = math.hypot(near[0] - other[0], near[1] - other[1])
        border = (second - first) / (2.0 * apart) if apart > 1e-9 else 0.0
        return border / cells, math.sqrt(first) / cells, near[2], -near[0] / cells, -near[1] / cells


def demonic(size: int) -> tuple[Field, Field, Field]:
    """Cooled rock split by thin cracks that wander and branch, wider in some places and closed in others."""
    bend_x, bend_y = Noise(11, 5, 3), Noise(12, 5, 3)
    plates, chips = Cells(13, 4, 0.95), Cells(14, 9, 0.95)
    grain, where = Noise(15, 24, 3), Noise(16, 3, 2)

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        bu, bv = u + (bend_x.at(u, v) - 0.5) * 0.14, v + (bend_y.at(u, v) - 0.5) * 0.14
        border, _, tone, _, _ = plates.at(bu, bv)
        small, _, chip, _, _ = chips.at(bu, bv)
        opened = where.at(u, v)
        width = mix(0.0022, 0.0085, opened)
        gap = 1.0 - smooth(width * 0.45, width, border)
        # THE BRANCHES: the cracks between the small pieces, only where the ground is opened far enough.
        gap = max(gap, (1.0 - smooth(0.0012, 0.0036, small)) * smooth(0.52, 0.66, opened) * 0.85)
        rough = grain.at(u, v)
        shade = 0.55 + 0.2 * tone + 0.1 * chip + 0.3 * (rough - 0.5)
        return gap, shade, 0.02 * smooth(0.0, 0.03, border) + 0.006 * smooth(0.0, 0.012, small) + 0.012 * rough

    return fill(size, pixel)


def death(size: int) -> tuple[Field, Field, Field]:
    """Long worn slabs in rows, each row cut at other places than the one beside it, like grave stones laid as a floor."""
    rows = 7
    draw = random.Random(21)
    cuts, tones = [], []
    for _ in range(rows):
        lengths = [draw.uniform(0.8, 1.6) for _ in range(4)]
        start, places = draw.random(), []
        for length in lengths:
            places.append(start % 1.0)
            start += length / sum(lengths)
        cuts.append(sorted(places))
        tones.append([draw.random() for _ in lengths])
    wobble, worn, grain = Noise(22, 9, 3), Noise(23, 5, 3), Noise(24, 32, 2)

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        shift = (wobble.at(u, v) - 0.5) * 0.012
        across = ((v + shift) % 1.0) * rows
        row = int(across) % rows
        side = min(across - int(across), 1.0 - (across - int(across))) / rows
        along = (u + shift) % 1.0
        places = cuts[row]
        slab = sum(1 for place in places if place <= along) - 1
        end = min(min(abs(along - place), 1.0 - abs(along - place)) for place in places)
        border = min(side, end)
        wear = worn.at(u, v)
        # THE FROST LIES IN THE JOINT and a little over the slab's edge where the slab is worn.
        gap = 1.0 - smooth(0.0022, mix(0.006, 0.013, wear), border)
        shade = 0.6 + 0.28 * tones[row][slab] + 0.24 * (grain.at(u, v) - 0.5) - 0.12 * wear
        return gap, shade, 0.016 * smooth(0.0, 0.012, border) + 0.004 * grain.at(u, v)

    return fill(size, pixel)


def war(size: int) -> tuple[Field, Field, Field]:
    """Square blocks of one size in straight rows, cut exactly, with a narrow straight joint."""
    blocks = 4
    draw = random.Random(31)
    tones = [[draw.random() for _ in range(blocks)] for _ in range(blocks)]
    grain, stain = Noise(32, 48, 2), Noise(33, 4, 3)

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        x, y = u * blocks, v * blocks
        fx, fy = x - int(x), y - int(y)
        border = min(fx, 1.0 - fx, fy, 1.0 - fy) / blocks
        gap = 1.0 - smooth(0.0022, 0.0045, border)
        shade = 0.72 + 0.16 * tones[int(y) % blocks][int(x) % blocks] + 0.14 * (grain.at(u, v) - 0.5)
        shade -= 0.14 * smooth(0.55, 0.8, stain.at(u, v))
        return gap, shade, 0.012 * smooth(0.002, 0.014, border)

    return fill(size, pixel)


def pestilence(size: int) -> tuple[Field, Field, Field]:
    """Round swellings of many sizes pressed against each other, with narrow wet seams where they meet. Some have grown
    together and have no seam. There is no pool: the coordinating session, 2026-12-21, ruled that nothing in a floor's
    look may be taken for a ground hazard, and the poison pools a Pestilence dungeon makes are green ground."""
    draw = random.Random(41)
    swellings = [(draw.random(), draw.random(), mix(0.028, 0.092, draw.random() ** 1.6)) for _ in range(190)]
    # EACH SWELLING IS LOOKED FOR ONLY NEAR ITSELF: a grid of the ones that reach each square.
    grid = 16
    near: list[list[list[tuple[float, float, float]]]] = [[[] for _ in range(grid)] for _ in range(grid)]
    for x, y, radius in swellings:
        reach = int(radius * grid) + 2
        for dy in range(-reach, reach + 1):
            for dx in range(-reach, reach + 1):
                near[(int(y * grid) + dy) % grid][(int(x * grid) + dx) % grid].append((x, y, radius))
    skin, wet, bend = Noise(42, 9, 4), Noise(44, 5, 2), Noise(43, 12, 2)

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        shift = (bend.at(u, v) - 0.5) * 0.014
        first = second = (-1e9, 0.0, 0.0)
        for x, y, radius in near[int(v * grid) % grid][int(u * grid) % grid]:
            dx, dy = (u + shift - x + 0.5) % 1.0 - 0.5, (v - shift - y + 0.5) % 1.0 - 0.5
            swell = (radius * radius - dx * dx - dy * dy, dx, dy)
            if swell[0] > first[0]:
                first, second = swell, first
            elif swell[0] > second[0]:
                second = swell
        # HOW FAR THE SEAM IS: where two swellings are level, along the line between their middles.
        apart = math.hypot(first[1] - second[1], first[2] - second[2])
        border = (first[0] - second[0]) / (2.0 * apart) if apart > 1e-9 else 0.0
        width = 0.0075 * smooth(0.32, 0.62, wet.at(u, v))
        gap = 1.0 - smooth(width * 0.55, width + 0.0012, border) if width > 0.0008 else 0.0
        height = math.sqrt(max(first[0], 0.0))
        shade = 0.5 + 0.42 * smooth(0.0, 0.05, height) + 0.3 * (skin.at(u, v) - 0.5)
        return gap, shade, 0.5 * height * (1.0 - 0.6 * gap)

    return fill(size, pixel)


def famine(size: int) -> tuple[Field, Field, Field]:
    """Dried clay: wide plates with many straight sides, deep open cracks, and hair cracks across each plate."""
    plates, hairs = Cells(51, 5, 0.8), Cells(52, 13, 0.9)
    grain, dust = Noise(53, 40, 2), Noise(54, 4, 3)

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        border, _, tone, _, _ = plates.at(u, v)
        small, _, _, _, _ = hairs.at(u, v)
        gap = 1.0 - smooth(0.0035, 0.0072, border)
        hair = (1.0 - smooth(0.0008, 0.0026, small)) * 0.4
        shade = 0.7 + 0.2 * tone + 0.16 * (grain.at(u, v) - 0.5) + 0.2 * (dust.at(u, v) - 0.5)
        # THE PLATES CURL UP at their edges as they dry.
        curl = 0.012 * smooth(0.0, 0.007, border) + 0.008 * (1.0 - smooth(0.007, 0.03, border))
        return max(gap, hair), shade, curl - 0.002 * hair

    return fill(size, pixel)


def celestial(size: int) -> tuple[Field, Field, Field]:
    """Pale stone with thin straight lines laid into it, corner to corner, and a star of tapering rays at every
    crossing. No circle: a closed round line on the floor is how the game marks ground about to be struck."""
    rays = [(math.cos(math.tau * i / 16), math.sin(math.tau * i / 16), 0.25 if i % 4 == 0 else 0.12)
            for i in range(16) if i % 4 != 2]
    bend_x, bend_y, vein, cloud = Noise(61, 4, 4), Noise(62, 4, 4), Noise(63, 3, 4), Noise(64, 3, 2)
    half, widest = 0.0021, 0.0065

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        # THE LINES, from corner to corner both ways, and the crossings at the picture's corners and at its middle.
        near = min(abs((u + v + 0.5) % 1.0 - 0.5), abs((u - v + 0.5) % 1.0 - 0.5)) / math.sqrt(2.0)
        gap = 1.0 - smooth(half * 0.7, half * 1.5, near)
        for middle in (0.0, 0.5):
            x, y = (u - middle + 0.5) % 1.0 - 0.5, (v - middle + 0.5) % 1.0 - 0.5
            for ray_x, ray_y, long in rays:
                along = x * ray_x + y * ray_y
                if 0.0 <= along < long:
                    # A RAY IS WIDEST A FIFTH OF THE WAY OUT and thin at both ends, so the middle is a star and not a disc.
                    wide = widest * min(along / (0.2 * long), (long - along) / (0.8 * long))
                    gap = max(gap, 1.0 - smooth(wide * 0.7, wide + 0.0012, abs(x * ray_y - y * ray_x)))
        bu, bv = u + (bend_x.at(u, v) - 0.5) * 0.5, v + (bend_y.at(u, v) - 0.5) * 0.5
        streak = 1.0 - smooth(0.0, 0.035, abs(vein.at(bu, bv) - 0.5))
        shade = 0.92 - 0.24 * streak + 0.14 * (cloud.at(u, v) - 0.5)
        return gap, shade, 0.002 * (1.0 - gap)

    return fill(size, pixel)


def chaos(size: int) -> tuple[Field, Field, Field]:
    """Two stones run together: uneven streaks that bend, split and end. Never rows of even bands, which the design
    document's rules for players with epilepsy forbid."""
    bend_x, bend_y = Noise(71, 3, 3), Noise(72, 3, 3)
    turn_x, turn_y = Noise(73, 5, 2), Noise(74, 5, 2)
    body, grain = Noise(75, 4, 4), Noise(76, 30, 2)

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        au, av = u + (bend_x.at(u, v) - 0.5) * 0.9, v + (bend_y.at(u, v) - 0.5) * 0.9
        bu, bv = au + (turn_x.at(au, av) - 0.5) * 0.35, av + (turn_y.at(au, av) - 0.5) * 0.35
        value = body.at(bu, bv)
        gap = smooth(0.515, 0.565, value)
        shade = 0.72 + 0.35 * (grain.at(u, v) - 0.5) + 0.6 * (value - 0.5)
        return gap, shade, 0.01 * value

    return fill(size, pixel)


def void(size: int) -> tuple[Field, Field, Field]:
    """Glass broken into sharp flat pieces, each leaning its own way. Every large piece is broken once more across."""
    pieces = Cells(81, 5, 1.0)
    split = random.Random(82)
    angles = [split.uniform(0.0, math.tau) for _ in range(4096)]
    where = Noise(83, 3, 2)

    def pixel(u: float, v: float) -> tuple[float, float, float]:
        border, _, value, dx, dy = pieces.at(u, v)
        first = angles[int(value * 4095)]
        second = first + math.pi * mix(0.3, 0.7, angles[int(value * 997)] / math.tau)
        a = dx * math.cos(first) + dy * math.sin(first)
        b = dx * math.cos(second) + dy * math.sin(second)
        # THE BREAK ACROSS A PIECE narrows from its border to its middle, so it ends in a point.
        half = 1 if a > 0.0 else 0
        side = min(border, abs(a) + 0.0012, (abs(b) + 0.0012) if half else 1.0)
        number = int(value * 50000) + half * 7 + (13 if half and b > 0.0 else 0)
        lean = angles[number % 4096]
        width = mix(0.0016, 0.0058, where.at(u, v))
        gap = 1.0 - smooth(width * 0.5, width, side)
        shade = 0.55 + 0.45 * (angles[(number * 31) % 4096] / math.tau)
        height = 0.09 * (dx * math.cos(lean) + dy * math.sin(lean)) + 0.008 * smooth(0.0, 0.004, side)
        return gap, shade, height

    return fill(size, pixel)


def fill(size: int, pixel) -> tuple[Field, Field, Field]:
    """Asks `pixel` for the gap, the tone and the height at the middle of every pixel."""
    gap, shade, height = [], [], []
    for row in range(size):
        v = (row + 0.5) / size
        line = [pixel((column + 0.5) / size, v) for column in range(size)]
        gap.append([one[0] for one in line])
        shade.append([one[1] for one in line])
        height.append([one[2] for one in line])
    return gap, shade, height


#: Which function draws which Cataclysm's, by its name in the game.
DRAWN_BY = {
    "Demonic": demonic,
    "Death": death,
    "War": war,
    "Pestilence": pestilence,
    "Famine": famine,
    "Celestial": celestial,
    "Chaos": chaos,
    "Void": void,
}


def pixels(name: str, size: int = SIZE) -> bytes:
    """One look's picture as rows of red, green, blue and alpha bytes. See the module's words for what each holds."""
    gap, shade, height = DRAWN_BY[name](size)

    def byte(value: float) -> int:
        return min(255, max(0, round(value * 255.0)))

    out = bytearray()
    for row in range(size):
        above, here, below = height[row - 1], height[row], height[(row + 1) % size]
        for column in range(size):
            # THE LEAN, from the height either side. `height` is a share of the picture's side, so times `size` over
            # two pixels it is a true slope.
            lean_x = (here[column - 1] - here[(column + 1) % size]) * size * 0.5
            lean_y = (above[column] - below[column]) * size * 0.5
            long = math.sqrt(1.0 + lean_x * lean_x + lean_y * lean_y)
            out += bytes((byte(gap[row][column]), byte(shade[row][column]), byte(0.5 + 0.5 * lean_x / long),
                          # NEVER 0: the editor's importer may repaint the other channels where alpha is 0.
                          max(1, byte(0.5 + 0.5 * lean_y / long))))
    return bytes(out)


def png(size: int, data: bytes) -> bytes:
    """`data`, four bytes a pixel, as a PNG file."""
    def chunk(kind: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    stride = size * 4
    rows = b"".join(b"\x00" + data[start:start + stride] for start in range(0, len(data), stride))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def draw(name: str) -> str:
    path = OUTPUT / f"{FILE_NAME.format(name)}.png"
    path.write_bytes(png(SIZE, pixels(name)))
    return f"{path.relative_to(REPO_ROOT).as_posix()}  {path.stat().st_size} bytes"


def main() -> int:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    # FOUR AT A TIME, so the owner's computer keeps processors free.
    with multiprocessing.Pool(4) as pool:
        for line in pool.imap(draw, DRAWN_BY):
            print(line, flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
