"""Make the grey pictures this project's own effects are drawn with.

    python tools/generate_effect_textures.py            # write them
    python tools/generate_effect_textures.py --check    # compare the files with what this makes

NINETEEN PICTURES, into `game/SourceArt/Effects/`, and each is used by our own effects. `docs/Niagara_Conventions.md`, "Movement inside a particle", says why these: two copies of a noise that
slide over each other and are multiplied never seem to repeat, and a soft shape decides where they show.

    T_FX_Noise      clouds, repeats at its edges. Mostly middle greys: black in a noise makes holes that visibly slide.
    T_FX_Streaks    the same stretched upward, repeats at its edges: what tears along a stroke.
    T_FX_Flame      a tongue of flame, wide below and pointed above.
    T_FX_Soft       a round spot, bright in the middle, that reaches nought before the edge.
    T_FX_Ember      a thin bright splinter with a faint glow.
    T_FX_Ring       a thin broken ring, sharp outside and trailing inward: what runs along the ground.
    T_FX_Comet      a sharp head above and a tail that thins out below: a stroke with a direction.
    T_FX_Chunk      an angular splinter of ash, dark, with a glowing side.
    T_FX_Scorch     cracks that run out from the middle: what is left on the ground.
    T_FX_Claws      three torn strokes side by side, as claws leave them: Quarry's mark.
    T_FX_Chain      a link seen from the front between two seen from the side: laid end to end they are a chain.
    T_FX_Sign       one burning letter, which brands an enemy. OF NO ALPHABET: our own strokes, and no known symbol.
    T_FX_SignRing   twelve such letters round a circle, which closes on a hexed enemy.
    T_FX_BurntRing  a strip of burnt ground in a ring, in pieces that thin out, unrolled: across is once round it, the upper side is the outer one. Its red says
                    how much of the floor is hidden, all of it only along a crack, and its green how hot the cracks are where it may glow.
    T_FX_FlameLow   the tongue of flame again, bright only in its lower half: its brightness is its temperature, so its point is dark.
    T_FX_Arc        a cut's arc as one surface, three tenths of its radius wide: a clean outer edge, cooler inward and along its tail.
    T_FX_ArcEdge    the same a tenth wide: its hot outer edge.
    T_FX_ArcThin    the same an eighth wide: a thin cut.
    T_FX_ArcLine    the same a twentieth wide: the thin cut's hot edge.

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

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import burnt_places  # noqa: E402 -- it lies beside this script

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


def drawn(shape, size: int = SIZE) -> list[float]:
    """`shape(x, y)` over the picture, both from -1 to 1, y upward."""
    return [min(1.0, max(0.0, shape((x + 0.5) / size * 2.0 - 1.0, 1.0 - (y + 0.5) / size * 2.0)))
            for y in range(size) for x in range(size)]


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


def flame_low(x: float, y: float) -> float:
    """Hot up to half its height, dark red-brown above, and in the last quarter as good as black: there only smoke is left of it."""
    up = (y + 0.96) / 1.92
    return flame(x, y) * (1.0 - 0.6 * smooth(min(1.0, max(0.0, (up - 0.4) / 0.2)))) * (1.0 - 0.8 * smooth(min(1.0, max(0.0, (up - 0.68) / 0.16))))


def ember(x: float, y: float) -> float:
    return fall(math.hypot(x / 0.16, y / 0.85), 0.8) + 0.25 * fall(math.hypot(x / 0.6, y), 2.5)


def angular(x: float, y: float, seed: int, corners: int) -> float:
    """How far out a point lies in an irregular shape with straight sides: 0 in the middle, 1 at its edge."""
    rng = random.Random(seed)
    turns = sorted((n + 0.7 * rng.random()) / corners * math.tau for n in range(corners))
    reach = [0.55 + 0.35 * rng.random() for _ in turns]
    points = [(r * math.cos(t), r * math.sin(t)) for r, t in zip(reach, turns, strict=True)]
    far = 0.0
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1], strict=True):
        # The side's outward direction, and how far the point is along it against how far the side is.
        nx, ny = by - ay, ax - bx
        far = max(far, (x * nx + y * ny) / (ax * nx + ay * ny))
    return far


def chunk(x: float, y: float) -> float:
    far = angular(x, y, 5, 6)
    if far >= 1.0:
        return 0.0
    # A dark body and one side that still glows.
    side = max(0.0, x * 0.8 + y * 0.6)
    return min(1.0, (1.0 - far) / 0.08) * (0.16 + 0.84 * min(1.0, side * 1.8) * far ** 3)


def comet(x: float, y: float) -> float:
    up = (y + 0.96) / 1.92
    if not 0.0 < up < 1.0:
        return 0.0
    # The head's point stands at the top, it is widest a tenth of the way down, and the tail thins out to nought.
    width = 0.80 * min(1.0, (1.0 - up) / 0.10) ** 0.6 * up ** 1.6
    return max(0.0, 1.0 - (abs(x) / max(width, 1e-6)) ** 1.5) * up ** 1.2


#: A CUT'S ARC. Its outer edge lies at 0.96 of the half picture; its tail reaches this many degrees behind its head. `tools/generate_skill_effects.py`
#: (`arc`) turns the sprite so that the head goes where the blade goes, and shows as much of the tail as the blade has passed.
ARC_TAIL = 123.0


def arc_at(band: float, x: float, y: float) -> float:
    """ONE CUT AS ONE SURFACE: the head at the top, the tail behind it to the right, `band` of the radius wide at the head.

    The outer edge is a clean part of a circle. Inward it cools evenly, so the edge that eats the shape (`M_FX_Sprite`) tears the inner side and
    leaves the outer one whole; along the tail it cools as evenly, so the same edge eats the tail from its end. Rows of strokes side by side were
    rows of drops (the Greatsword's film of 2026-12-30): each stroke of `MI_FX_Slash` is one comet with a head of its own.
    """
    out = math.hypot(x, y) / 0.96
    if out > 1.0 or out < 1.0 - band:
        return 0.0
    behind = math.degrees(math.atan2(x, y))
    # A BLUNT HEAD, five degrees long, and a tail that is cold at its end.
    along = max(0.0, 1.0 + behind / 5.0) if behind < 0.0 else max(0.0, 1.0 - behind / ARC_TAIL)
    # SHARP WITHIN A HUNDREDTH OF THE RADIUS, which is two or three dots of the picture.
    return min(1.0, (1.0 - out) / 0.01) * (1.0 - (1.0 - out) / band) * along


def arc(band: float):
    return drawn(lambda x, y: arc_at(band, x, y), 512)


def ring() -> list[float]:
    """A ring at four fifths of the way out. The noise is read around it, so it is broken along its length."""
    noise = clouds(41, 6, 6, 4)

    def at(x: float, y: float) -> float:
        out = math.hypot(x, y)
        there = noise[int((y + 1.0) / 2.0 * (SIZE - 1)) * SIZE + int((x + 1.0) / 2.0 * (SIZE - 1))]
        edge = (out / 0.80) ** 9 if out < 0.80 else max(0.0, 1.0 - (out - 0.80) / 0.05)
        return edge * min(1.0, 0.25 + 1.1 * there)
    return drawn(at)


def scorch() -> list[float]:
    """Cracks: where a noise crosses its middle, strongest near the middle of the picture."""
    noise, torn = clouds(53, 5, 5, 4), clouds(67, 7, 7, 3)

    def at(x: float, y: float) -> float:
        spot = int((y + 1.0) / 2.0 * (SIZE - 1)) * SIZE + int((x + 1.0) / 2.0 * (SIZE - 1))
        crack = max(0.0, 1.0 - abs(noise[spot] - 0.55) / 0.07)
        out = math.hypot(x, y) + 0.35 * (torn[spot] - 0.5)
        return max(0.0, 1.0 - out / 0.85) ** 0.7 * (0.13 + 0.87 * crack)
    return drawn(at)


def claws() -> list[float]:
    """Three strokes that lean and bend the same way, thickest a third of the way down, with torn edges."""
    torn = clouds(83, 5, 9, 4)

    def at(x: float, y: float) -> float:
        rough = torn[int((y + 1.0) / 2.0 * (SIZE - 1)) * SIZE + int((x + 1.0) / 2.0 * (SIZE - 1))] - 0.55
        most = 0.0
        for middle, high, low in ((-0.52, 0.66, -0.72), (0.0, 0.90, -0.90), (0.52, 0.74, -0.60)):
            down = (high - y) / (high - low)
            if not 0.0 < down < 1.0:
                continue
            width = 0.150 * (down / 0.3) ** 0.7 if down < 0.3 else 0.150 * ((1.0 - down) / 0.7) ** 0.9
            line = middle + 0.30 * y - 0.10 * math.cos(y * 1.6)
            most = max(most, 1.0 - (abs(x - line) + 0.10 * rough * min(1.0, width / 0.12)) / max(width, 1e-6))
        return min(1.0, max(0.0, most) * 1.5)
    return drawn(at)


def chain(x: float, y: float) -> float:
    # THE FRONT ONE IS A LONG RING, and half of a side one stands above it and below it, so that a chain can go on at both ends.
    way = max(0.0, abs(y) - 0.24)
    ring_at = abs(math.hypot(x, way) - 0.30)
    front = max(0.0, 1.0 - ring_at / 0.13)
    side = max(0.0, 1.0 - abs(x) / 0.12) if abs(y) > 0.36 else 0.0
    # AND THE SIDE ONE LIES OVER THE RING at the top and behind it at the bottom, as links hold each other.
    return min(1.0, 1.7 * (max(front, side) if y > 0.0 else max(front, side * (1.0 if ring_at > 0.15 else 0.35))))



#: THE LETTERS OF A CURSE, each of strokes with a thick beginning and a thin end: from, to, in a box from -1 to 1. Made up here; they stand for nothing.
SIGNS = (
    ((-0.50, 0.90, -0.30, -0.80), (-0.42, 0.30, 0.55, 0.62), (0.55, 0.62, 0.30, -0.35)),
    ((0.45, 0.90, -0.45, 0.15), (-0.45, 0.15, 0.40, -0.90), (0.05, -0.32, -0.60, -0.62)),
    ((-0.60, 0.55, 0.62, 0.80), (0.20, 0.74, 0.02, -0.92), (0.10, -0.10, 0.62, -0.52)),
    ((-0.10, 0.92, -0.55, -0.10), (-0.55, -0.10, 0.48, -0.30), (0.48, -0.30, 0.22, -0.92), (0.30, 0.70, 0.45, 0.20)),
    ((-0.55, 0.82, 0.10, 0.30), (0.10, 0.30, 0.02, -0.92), (0.58, 0.62, 0.52, -0.30), (0.52, -0.30, 0.06, -0.52)),
    ((0.42, 0.92, 0.28, -0.88), (0.34, 0.20, -0.58, 0.66), (0.30, -0.45, -0.52, -0.12)),
    ((-0.40, 0.90, -0.52, -0.40), (-0.52, -0.40, 0.50, -0.86), (-0.12, 0.42, 0.56, 0.10)),
    ((0.05, 0.92, 0.55, 0.12), (0.55, 0.12, 0.10, -0.86), (-0.52, 0.52, -0.40, -0.44), (-0.40, -0.44, 0.24, -0.48)),
    ((-0.58, 0.20, 0.58, 0.52), (-0.20, 0.90, -0.10, 0.36), (0.22, 0.42, -0.06, -0.90), (-0.06, -0.90, -0.50, -0.55)),
    ((0.58, 0.86, 0.36, -0.30), (0.36, -0.30, -0.42, -0.92), (0.46, 0.24, -0.58, 0.34), (-0.58, 0.34, -0.50, -0.24)),
    ((-0.30, 0.92, 0.10, -0.90), (-0.14, 0.20, 0.60, 0.50), (0.02, -0.52, -0.58, -0.28)),
    ((0.50, 0.90, 0.02, 0.24), (0.02, 0.24, 0.52, -0.42), (0.52, -0.42, -0.42, -0.90), (-0.56, 0.60, -0.36, 0.00)),
)

#: AND THE ONE THAT BRANDS, larger than the others. NOT THE SAME WHEN IT IS TURNED HALF ROUND, and no upright with a hook at each end: that is a known mark of hate.
BRAND = ((-0.62, 0.50, 0.46, 0.92), (0.34, 0.86, 0.52, 0.06), (0.52, 0.06, -0.48, -0.16), (-0.48, -0.16, -0.10, -0.94), (-0.36, 0.42, -0.12, 0.12),
         (0.22, -0.30, 0.62, -0.66))


def strokes(sign, x: float, y: float) -> float:
    """How far a point lies inside a letter's strokes, 0 to 1, with a faint glow round them."""
    most = 0.0
    for ax, ay, bx, by in sign:
        across, up = bx - ax, by - ay
        on = min(1.0, max(0.0, ((x - ax) * across + (y - ay) * up) / (across * across + up * up)))
        away = math.hypot(x - ax - on * across, y - ay - on * up)
        width = 0.19 - 0.11 * on
        most = max(most, min(1.0, 1.6 * (1.0 - away / width)), 0.16 * (1.0 - away / 0.42))
    return max(0.0, most)


def sign(x: float, y: float) -> float:
    return strokes(BRAND, x / 0.82, y / 0.82)


def sign_ring(x: float, y: float) -> float:
    # EACH STANDS UPRIGHT TOWARD THE OUTSIDE, a little more than its own width from the next.
    turn = math.atan2(y, x) % math.tau
    which = int(turn / math.tau * 12) % 12
    middle = (which + 0.5) / 12 * math.tau
    out, side = x * math.cos(middle) + y * math.sin(middle), y * math.cos(middle) - x * math.sin(middle)
    return strokes(SIGNS[which], -side / 0.165, (out - 0.76) / 0.165)


#: THE STRIP OF BURNT GROUND at the edge of Conflagration, unrolled for the flat ring `tools/generate_burnt_ring.py` makes: 1.7 points to a cm along it and
#: 2.4 across. Nothing of it but a little soot lies further out than the aura reaches.
BURNT_SIZE = (4096, 256)
BURNT_REACH_CM = 399.0
#: How much of the floor is hidden: in the middle of the strip, at its rim, and 1 along a crack. The stones and their joints show through the rest, and a screen
#: shows a tenth of the light as about a third of the brightness.
BURNT_MIDDLE, BURNT_RIM = 0.92, 0.62
#: How far soot lies beside the strip, inward and outward.
SOOT_IN_CM, SOOT_OUT_CM = 30.0, 22.0
#: WHERE IT IS BROKEN: after which of the sixteen places of `burnt_places`, how far from the middle between the two, and how wide, in cm. So a piece holds
#: one place or two, and is about 60 cm to 3 m long.
BURNT_GAPS = ((1, 6.0, 8.0), (2, -14.0, 26.0), (4, 10.0, 4.0), (5, -8.0, 34.0), (7, 0.0, 10.0), (8, 12.0, 20.0), (10, -10.0, 6.0), (11, 5.0, 30.0),
              (13, -6.0, 12.0), (14, 8.0, 4.0), (15, 0.0, 22.0))


class Burnt:
    """The noises, the cracks and the pieces, of the strip and of the light in it."""
    PIECE_CM = 13.0

    def __init__(self) -> None:
        self.wide, self.torn, self.fine = clouds(97, 6, 6, 2), clouds(101, 8, 8, 5), clouds(103, 16, 16, 4)
        self.points: dict[tuple[int, int], tuple[float, float]] = {}
        self.gaps = []
        for after, aside, wide in BURNT_GAPS:
            here, there = burnt_places.direction(after), burnt_places.direction(after + 1) + (math.tau if after == burnt_places.PLACES - 1 else 0.0)
            self.gaps.append((((here + there) / 2 + aside / 380.0) % math.tau, wide / 2.0))
        self.places = [burnt_places.direction(place) % math.tau for place in range(burnt_places.PLACES)]

    @staticmethod
    def read(noise: list[float], x_cm: float, y_cm: float, repeats_cm: float) -> float:
        """The noise as it repeats every so many cm, read between its points."""
        across, down = (x_cm / repeats_cm) % 1.0 * SIZE, (y_cm / repeats_cm) % 1.0 * SIZE
        left, top = int(across) % SIZE, int(down) % SIZE
        right, lower, s, t = (left + 1) % SIZE, (top + 1) % SIZE, across - int(across), down - int(down)
        upper = noise[top * SIZE + left] * (1.0 - s) + noise[top * SIZE + right] * s
        under = noise[lower * SIZE + left] * (1.0 - s) + noise[lower * SIZE + right] * s
        return upper * (1.0 - t) + under * t

    def point(self, column: int, row: int) -> tuple[float, float]:
        if (column, row) not in self.points:
            own = random.Random(column * 7919 + row * 104729)
            self.points[column, row] = (column + 0.1 + 0.8 * own.random()) * self.PIECE_CM, (row + 0.1 + 0.8 * own.random()) * self.PIECE_CM
        return self.points[column, row]

    def beside_a_crack(self, along: float, outward: float) -> float:
        """How many cm the nearest crack is away, about, from a point so many cm along the strip and outward from a place's middle."""
        x = along + 7.0 * (self.read(self.fine, along, outward, 150.0) - 0.55)
        y = outward + 7.0 * (self.read(self.fine, outward, along, 150.0) - 0.55)
        column, row = math.floor(x / self.PIECE_CM), math.floor(y / self.PIECE_CM)
        nearest = sorted(math.hypot(px - x, py - y) for px, py in (self.point(column + i, row + j) for i in (-1, 0, 1) for j in (-1, 0, 1)))
        return (nearest[1] - nearest[0]) * 0.5

    def from_a_place(self, turned: float) -> float:
        """How many cm along the strip a direction lies from the nearest place."""
        return min(((turned - place + math.pi) % math.tau - math.pi for place in self.places), key=abs) * burnt_places.OUT_CM

    def to_an_end(self, turned: float) -> float:
        """How many cm of the piece are left to its nearer end; below nought in a gap."""
        return min(abs((turned - middle + math.pi) % math.tau - math.pi) * 380.0 - half for middle, half in self.gaps)


def burnt_ring() -> Image.Image:
    """HOW MUCH OF THE FLOOR IS HIDDEN, in red. Pieces of unequal length, 10 to 45 cm wide, that thin out toward both ends and break up into single spots. AND THE
    LIGHT IN THE CRACKS, in green: brightest at the middle of each place, so that a dying glow shrinks toward it."""
    burnt = Burnt()
    wide, tall = BURNT_SIZE

    def at(turned: float, out: float, along: float, left: float) -> tuple[float, float]:
        ahead, right = out * math.cos(turned), out * math.sin(turned)
        half = 14.5 + 4.5 * math.sin(9.0 * turned + 0.7) + 3.0 * math.sin(23.0 * turned) + 6.0 * math.exp(-(along / 34.0) ** 2)
        half = min(22.5, max(7.0, half))
        middle = min(burnt_places.middle_line(turned, along), BURNT_REACH_CM - half)
        whole = smooth(min(1.0, max(0.0, left / 42.0)))
        rough, small = burnt.read(burnt.torn, ahead, right, 190.0) - 0.55, burnt.read(burnt.fine, right, ahead, 140.0) - 0.55
        # TOWARD AN END IT GETS THIN, and the noise gets stronger than what is left of it: single spots.
        inside = half * whole - 2.0 * (1.0 - whole) - abs(out - middle) + (9.0 + 8.0 * (1.0 - whole)) * rough + (8.0 + 22.0 * (1.0 - whole)) * small
        if left < -14.0:
            inside = min(inside, -1.0)
        inside = min(inside, (BURNT_REACH_CM - out) * 1.5)
        uneven = 0.85 + 0.5 * (burnt.read(burnt.fine, ahead, right, 120.0) - 0.4)
        soot = 0.0
        far = SOOT_OUT_CM if out > middle else SOOT_IN_CM
        if inside < 3.0:
            # SOOT LIES IN THE GAPS TOO, so that the circle is read as one while the burnt pieces are far from each other.
            beside = max(0.0, abs(out - middle) - half * (0.35 + 0.65 * whole)) / far
            soot = 0.58 * max(0.0, 1.0 - beside) ** 2 * uneven * (0.6 + 0.4 * whole)
        if inside <= 0.0:
            return soot, 0.0
        hidden = min(1.0, (BURNT_RIM + (BURNT_MIDDLE - BURNT_RIM) * smooth(min(1.0, inside / 13.0))) * uneven)
        outward = out - burnt_places.OUT_CM
        beside = burnt.beside_a_crack(along, outward)
        crack = min(1.0, max(0.0, (inside - 2.0) / 4.0)) * min(1.0, max(0.0, 1.9 - beside / 0.75))
        near = max(0.0, 1.0 - math.hypot(along / 50.0, outward / 21.0) ** 2)
        # NOT EVERY CRACK IS HOT: the noise leaves some of them dark, and a hot one lights the stone beside it a little.
        hot = min(1.0, max(0.0, (burnt.read(burnt.torn, outward, along, 110.0) - 0.36) / 0.34))
        light = near ** 0.7 * hot * max(max(0.0, 1.0 - beside / 1.6), 0.13 * max(0.0, 1.0 - beside / 6.0)) * min(1.0, inside / 3.0)
        return max(soot, min(1.0, inside / 2.0) * (hidden + (1.0 - hidden) * crack)), light

    columns = []
    for column in range(wide):
        turned = (column + 0.5) / wide * math.tau
        columns.append((turned, burnt.from_a_place(turned), burnt.to_an_end(turned)))
    dots = []
    for row in range(tall):
        out = burnt_places.OUTER_CM - (row + 0.5) / tall * (burnt_places.OUTER_CM - burnt_places.INNER_CM)
        for turned, along, left in columns:
            hidden, light = at(turned, out, along, left)
            dots.append((round(min(1.0, hidden) * 255.0), round(min(1.0, light) * 255.0), 0))
    made = Image.new("RGB", BURNT_SIZE)
    made.putdata(dots)
    return made


PICTURES = {
    "T_FX_Noise": lambda: clouds(11, 4, 4, 5),
    "T_FX_Streaks": lambda: clouds(29, 8, 2, 4),
    "T_FX_Flame": lambda: drawn(flame),
    "T_FX_Soft": lambda: drawn(soft),
    "T_FX_Ember": lambda: drawn(ember),
    "T_FX_Ring": ring,
    "T_FX_Comet": lambda: drawn(comet),
    "T_FX_Chunk": lambda: drawn(chunk),
    "T_FX_Scorch": scorch,
    "T_FX_Claws": claws,
    "T_FX_Chain": lambda: drawn(chain),
    "T_FX_Sign": lambda: drawn(sign),
    "T_FX_SignRing": lambda: drawn(sign_ring, 512),
    "T_FX_BurntRing": burnt_ring,
    "T_FX_FlameLow": lambda: drawn(flame_low),
    # THE GREATSWORD'S ARCS, 2026-12-30: a wide one of fire, its hot edge, a thin one, and the thin one's edge.
    "T_FX_Arc": lambda: arc(0.30),
    "T_FX_ArcEdge": lambda: arc(0.10),
    "T_FX_ArcThin": lambda: arc(0.13),
    "T_FX_ArcLine": lambda: arc(0.05),
}


def picture(name: str) -> Image.Image:
    values = PICTURES[name]()
    if isinstance(values, Image.Image):
        return values
    size = math.isqrt(len(values))
    made = Image.new("L", (size, size))
    made.putdata([round(value * 255.0) for value in values])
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
