"""Draw eight more pictures of our own, and build the materials the general effects and the enemies' effects wear beside `MI_FX_*`'s first ten.

    python tools/generate_matter_materials.py            # draw the pictures into game/SourceArt/Effects/
    python tools/generate_matter_materials.py --check    # compare the files with what this draws
    python tools/run_editor_python.py --allow-rendering tools/generate_matter_materials.py

IN THE EDITOR it imports the pictures and builds the instances of `M_FX_Sprite`. It builds from nothing: remove what it says exists.
`generate_effect_materials.py` has to have run: the parent material and the noise are its own.

    MI_FX_Billow    SMOKE AND DUST THAT IS SOFT. `MI_FX_Smoke` is eaten away as it grows old, which gives it a hard, grainy edge; at a
                    distance of eight metres it looked like splashed paint (the coordinating session, 2026-12-24). This one only thins
                    out, and one billow alone hides less than half of what is behind it.
    MI_FX_Slag      a lump of molten stone: large plates of dark crust, and what still glows only in the cracks between them.

FOUR ARE NO INSTANCES, because each says two things about one place, or has several shapes, for which `M_FX_Sprite` has only one picture and one number:

    M_FX_Crack      cracks that run out from the middle of a struck circle, where a few slabs lie loose: dark, with a chipped edge that catches the
                    light toward the sun, shadow on the other side, and a glow deep in the inner half. AS WIDE IN CENTIMETRES IN EVERY CIRCLE: it
                    takes one of three pictures by the circle's radius. The particle's alpha is THE TIME IT HAS LEFT.
    M_FX_Puff       a cloud that cannot be seen through, lit from one side. It may not be turned: the light is in its picture.
    M_FX_Drop       molten stone in the air: a round lump, a thread or a torn blob, by chance. Its sprite is a square, long along the flight.
    M_FX_Spot       a drop that came down on the floor, one of nine shapes: it cools from its edge inward, and the black crust goes last.
"""
from __future__ import annotations

import argparse
import functools
import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
try:
    import unreal
except ImportError:
    unreal = None
# THE EDITOR'S PYTHON HAS NO PILLOW and draws nothing. It lies beside this file, where the editor does not look by itself.
if unreal is None:
    import generate_effect_textures as drawing  # noqa: E402

#: DUST THAT IS NEVER LIGHTER THAN THE FLOOR IT CAME FROM: at its lightest 90 of 255 (2026-12-24, where twice as much was 130).
DUST = "(float3(0.040, 0.037, 0.033) * (0.7 + rand(0.4)))"
#: What a picture needs more of than the others: the cracks' glow is two centimetres wide in a circle of metres, and four or nine shapes share one
#: picture.
FINER = {"T_FX_Crack": 1024, "T_FX_CrackWide": 1024, "T_FX_CrackWidest": 2048, "T_FX_Puff": 512, "T_FX_Drop": 512, "T_FX_Spot": 512}


def smoothly(low: float, high: float, value: float) -> float:
    t = min(1.0, max(0.0, (value - low) / (high - low)))
    return t * t * (3.0 - 2.0 * t)


def at_spot(noise: list[float], x: float, y: float) -> float:
    size = drawing.SIZE
    return noise[int((y + 1.0) / 2.0 * (size - 1)) * size + int((x + 1.0) / 2.0 * (size - 1))]


def billow() -> list[float]:
    """Balls of three sizes that grow into one another, each lit from above, soft all round."""
    rng = random.Random(83)
    balls = [(0.0, -0.05, 0.62)]
    for count, out, size in ((6, 0.36, 0.40), (10, 0.52, 0.25)):
        for n in range(count):
            turn = (n + 0.6 * rng.random()) / count * math.tau
            balls.append((out * math.cos(turn), out * math.sin(turn), size * (0.8 + 0.4 * rng.random())))
    noise = drawing.clouds(97, 5, 5, 3)

    def at(x: float, y: float) -> float:
        thin, light, weight = 1.0, 0.0, 1e-6
        for bx, by, size in balls:
            dx, dy = (x - bx) / size, (y - by) / size
            inside = max(0.0, 1.0 - dx * dx - dy * dy)
            thin *= 1.0 - 0.75 * inside ** 1.3
            light += inside * inside * (0.62 + 0.38 * dy)
            weight += inside * inside
        there = (1.0 - thin) * drawing.fall(math.hypot(x, y), 0.6)
        return there * (0.35 + 0.65 * light / weight) * (0.55 + 0.8 * at_spot(noise, x, y))
    return drawing.drawn(at)


def plates(seed: int, count: int):
    """How far a place lies from the seam between the two nearest of so many plates, and which plate it is on."""
    rng = random.Random(seed)
    middles = [(rng.uniform(-0.9, 0.9), rng.uniform(-0.9, 0.9)) for _ in range(count)]

    def at(x: float, y: float) -> tuple[float, int]:
        near = sorted((math.hypot(x - mx, y - my), n) for n, (mx, my) in enumerate(middles))
        return near[1][0] - near[0][0], near[0][1]
    return at


def slag() -> list[float]:
    """A FEW LARGE PLATES OF CRUST: two thirds of it are dark. The seams between them differ in width, and some are closed."""
    on, noise = plates(14, 11), drawing.clouds(31, 6, 6, 3)

    def at(x: float, y: float) -> float:
        far = drawing.angular(x, y, 17, 9)
        torn = at_spot(noise, x, y)
        body = smoothly(1.0, 0.95, far + 0.12 * (torn - 0.5))
        seam, plate = on(x + 0.20 * (torn - 0.5), y - 0.20 * (torn - 0.5))
        wide = 0.065 + 0.04 * (plate % 3)
        # DEEP: hottest in its middle, and the crust beside it still warm.
        glows = (1.0 - smoothly(0.25 * wide, wide, seam)) * (0.62 + 0.38 * torn)
        crust = 0.03 + 0.10 * torn * torn + 0.035 * (plate % 2) + 0.04 * max(0.0, y)
        return body * max(crust, glows)
    return drawing.drawn(at)


def spot() -> list[float]:
    """NINE DROPS THAT CAME DOWN, each of another shape: round, long, of two or three lobes, bent, with small ones that came off it. None has a tip.
    Hottest in its middle, so the crust grows from its edge inward as it cools."""
    size = drawing.SIZE
    edge, noise = drawing.clouds(47, 18, 18, 3), drawing.clouds(43, 18, 18, 3)
    shapes = (
        ((0.0, 0.0, 0.72),),
        ((-0.34, -0.10, 0.44), (0.20, 0.10, 0.36), (0.62, 0.22, 0.20)),
        ((-0.26, 0.26, 0.50), (0.36, -0.30, 0.40)),
        ((0.0, 0.10, 0.52), (-0.62, -0.56, 0.17), (0.64, -0.46, 0.13), (0.50, 0.66, 0.11)),
        ((-0.42, -0.20, 0.38), (0.04, 0.24, 0.40), (0.48, -0.16, 0.36)),
        ((-0.10, 0.0, 0.60), (0.56, 0.40, 0.26)),
        ((-0.50, 0.08, 0.28), (-0.10, 0.0, 0.31), (0.30, 0.06, 0.27), (0.64, -0.02, 0.16)),
        ((0.10, -0.18, 0.55), (-0.50, 0.44, 0.24), (0.42, 0.62, 0.12)),
        ((-0.28, -0.34, 0.42), (0.30, -0.26, 0.45), (0.06, 0.32, 0.46)))
    made = []
    for row in range(size):
        for column in range(size):
            across, down = (column + 0.5) / size * 3.0, (row + 0.5) / size * 3.0
            x, y = across % 1.0 * 2.0 - 1.0, 1.0 - down % 1.0 * 2.0
            x, y = x + 0.5 * (edge[row * size + column] - 0.55), y + 0.5 * (edge[column * size + row] - 0.55)
            # THE LOBES MELT TOGETHER where they meet.
            inside = 1.0
            for dx, dy, large in shapes[int(down) * 3 + int(across)]:
                inside *= 1.0 - max(0.0, 1.0 - math.hypot(x - dx, y - dy) / large)
            inside = (1.0 - inside) * smoothly(0.0, 0.06, 0.97 - max(abs(across % 1.0 * 2.0 - 1.0), abs(down % 1.0 * 2.0 - 1.0)))
            made.append(min(1.0, smoothly(0.02, 0.09, inside) * (0.24 + 0.72 * smoothly(0.03, 0.62, inside)) * (0.8 + 0.4 * (noise[row * size + column] - 0.5))))
    return made


#: THE CRACKS OF A STRUCK CIRCLE, for circles of three sizes: the radius in centimetres a picture is drawn for, how many cracks run out, and how far from
#: the middle they begin. A picture is taken up to `STRETCHES` times its radius, and the next one from there on: the game's areas reach 15 metres.
#: The radius is `REACHES` of the picture's half width.
STARS = {"T_FX_Crack": (190.0, 6, 27.0), "T_FX_CrackWide": (480.0, 10, 34.0), "T_FX_CrackWidest": (1000.0, 16, 46.0)}
REACHES, STRETCHES = 0.96, 1.6
#: Half the width of a crack where it begins and shortly before its end, in centimetres.
BEGINS, ENDS = 5.0, 1.25


def star(name: str = "T_FX_Crack") -> tuple[list, list, list]:
    """THE CRACKS from the broken middle to 85 to 100% of the radius, their side cracks, at most two each, and the seams between the slabs in the
    middle, as corners in centimetres. A crack runs straight and bends hard, by 20 to 50 degrees every 30 to 60 cm: many thin lines forked at
    small angles looked like lightning (2026-12-24)."""
    radius, count, begin = STARS[name]
    rng = random.Random(10)
    cracks, sides = [], []
    for n in range(count):
        outward = (n + rng.uniform(-0.2, 0.2)) / count * math.tau
        far, side = radius * rng.uniform(0.88, 0.99), rng.choice((-1, 1))
        from_middle, turn = begin * rng.uniform(0.75, 1.3), outward + side * math.radians(rng.uniform(6, 26))
        corners = [(from_middle * math.cos(outward), from_middle * math.sin(outward))]
        while (left := far - math.hypot(*corners[-1])) > 8.0:
            step, (x, y) = rng.uniform(32, 56), corners[-1]
            if left < 1.6 * step:
                # THE LAST PIECE ENDS THERE, however it is turned.
                along, square = x * math.cos(turn) + y * math.sin(turn), x * x + y * y - far * far
                step = -along + math.sqrt(along * along - square)
            corners.append((x + step * math.cos(turn), y + step * math.sin(turn)))
            # THE NEXT PIECE BENDS TO THE OTHER SIDE OF THE WAY OUT, and none leaves its own part of the circle.
            aside = turn - math.atan2(corners[-1][1], corners[-1][0])
            turn -= math.copysign(math.radians(rng.uniform(22, 48)), (aside + math.pi) % math.tau - math.pi)
        cracks.append(corners)
        # NONE AT THE LAST BEND, or the crack ends in a fork.
        for place in rng.sample(range(1, len(corners) - 2), min(rng.choice((1, 1, 2)), len(corners) - 3)):
            (ax, ay), (bx, by), (cx, cy) = corners[place - 1:place + 2]
            came, goes = math.atan2(by - ay, bx - ax), math.atan2(cy - by, cx - bx)
            # OUT OF THE OUTER SIDE OF A BEND, at a wide angle to both pieces.
            away = came - math.copysign(math.radians(rng.uniform(25, 40)), math.sin(goes - came))
            long = min(rng.uniform(22, 44), 0.93 * radius - math.hypot(bx, by))
            if long > 10.0:
                bent, half = away + rng.choice((-1, 1)) * math.radians(rng.uniform(20, 40)), long * rng.uniform(0.4, 0.6)
                middle = (bx + half * math.cos(away), by + half * math.sin(away))
                sides.append([(bx, by), middle, (middle[0] + (long - half) * math.cos(bent), middle[1] + (long - half) * math.sin(bent))])
    # FOUR SLABS LIE LOOSE IN THE MIDDLE, so that floor is seen there: a seam round them from crack to crack, and three between them.
    ring, tenth = [one[0] for one in cracks], begin / 10.0
    seams = [[a, ((a[0] + b[0]) * 0.5 * rng.uniform(0.8, 1.1), (a[1] + b[1]) * 0.5 * rng.uniform(0.8, 1.1)), b] for a, b in zip(ring, ring[1:] + ring[:1], strict=True)]
    left, right = (-1.0 * tenth, 0.5 * tenth), (1.3 * tenth, -0.4 * tenth)
    seams.append([left, right])
    for node, towards in ((left, (0.30, 0.56)), (right, (0.94, 0.79))):
        for share in towards:
            corner = ring[round(share * count) % count]
            seams.append([node, ((node[0] + corner[0]) / 2 + rng.uniform(-tenth, tenth), (node[1] + corner[1]) / 2 + rng.uniform(-tenth, tenth)), corner])
    return cracks, sides, seams


def crack(name: str) -> list[tuple[float, float, float]]:
    """Red: how near the middle line a place is, 1 on it, a half at the crack's edge and nothing at twice that, so that the shader can keep it as wide
    in every circle. Green: how a slab in the middle lies, darker or lighter than a half. Blue: what glows."""
    radius, _, begin = STARS[name]
    size, rng = drawing.SIZE, random.Random(71)
    usual, drawing.SIZE = drawing.SIZE, 256
    noise = drawing.clouds(61, 28, 28, 2)
    drawing.SIZE = usual
    half_picture = radius / REACHES
    cm = 2.0 * half_picture / size
    red, blue = [0.0] * (size * size), [0.0] * (size * size)

    def grain_at(x: float, y: float) -> float:
        return noise[int(y / 0.8) % 256 * 256 + int(x / 0.8) % 256]

    def one_line(corners, wide_at, hot: float) -> None:
        """`wide_at(share of the way)`: half the width there."""
        pieces = [math.dist(a, b) for a, b in zip(corners, corners[1:], strict=False)]
        whole, before = sum(pieces), 0.0
        # EACH EDGE IS BROKEN every 3 to 8 cm, in and out in turn, by 1 to 2 cm.
        edges = []
        for side in (1, -1):
            marks, at, sign = [], -8.0, side
            while at < whole + 16.0:
                marks.append((at, sign * rng.uniform(0.2, 1.15)))
                at, sign = at + rng.uniform(3.0, 8.0) * 0.85, -sign if rng.random() < 0.7 else sign
            edges.append(marks)

        def broken(side: int, at: float) -> float:
            marks = edges[side]
            n = min(len(marks) - 2, max(0, int((at + 8.0) / 4.7)))
            while n > 0 and marks[n][0] > at:
                n -= 1
            while n < len(marks) - 2 and marks[n + 1][0] <= at:
                n += 1
            (a, one), (b, other) = marks[n], marks[n + 1]
            return one + (other - one) * min(1.0, max(0.0, (at - a) / (b - a)))

        for (ax, ay), (bx, by), long in zip(corners, corners[1:], pieces, strict=False):
            room = 2.0 * wide_at(before / whole) + 3.0
            low_x, high_x, low_y, high_y = min(ax, bx) - room, max(ax, bx) + room, min(ay, by) - room, max(ay, by) + room
            for row in range(max(0, int((half_picture - high_y) / cm)), min(size, int((half_picture - low_y) / cm) + 2)):
                y = half_picture - (row + 0.5) * cm
                for column in range(max(0, int((half_picture + low_x) / cm)), min(size, int((half_picture + high_x) / cm) + 2)):
                    x = (column + 0.5) * cm - half_picture
                    # NO PIECE IS STRAIGHT: it strays by a centimetre or two.
                    x, stray = x + 5.0 * (grain_at(x, y) - 0.55), y + 5.0 * (grain_at(y + 61.0, x) - 0.55)
                    along = ((x - ax) * (bx - ax) + (stray - ay) * (by - ay)) / (long * long)
                    t = min(1.0, max(0.0, along))
                    away = math.hypot(x - ax - t * (bx - ax), stray - ay - t * (by - ay))
                    if away > room:
                        continue
                    at = before + t * long
                    wide = wide_at(at / whole)
                    aside = 0 if (x - ax) * (by - ay) - (stray - ay) * (bx - ax) > 0.0 else 1
                    wide += broken(aside, at) * min(1.0, 0.4 * wide)
                    if wide < 0.05:
                        continue
                    spot = row * size + column
                    red[spot] = max(red[spot], 1.0 - away / (2.0 * wide))
                    if hot and away < 4.0:
                        out = math.hypot(x, y) / radius
                        glows = hot * math.exp(-1.2 * (away / 0.95) ** 2) * smoothly(0.56, 0.40, out) * (0.12 + 0.95 * smoothly(0.35, 0.75, grain_at(x + 31.0, y)))
                        blue[spot] = max(blue[spot], glows)
            before += long

    def main(share: float) -> float:
        # EVENLY FROM 10 CM TO 2.5, and then to a point.
        return (BEGINS + (ENDS - BEGINS) * share) * min(1.0, (1.0 - share) / 0.07)

    cracks, sides, seams = star(name)
    for corners in cracks:
        one_line(corners, main, 1.0)
    for corners in sides:
        # HALF AS WIDE AS THE CRACK IT LEAVES, there, and to a point.
        parent = next(one for one in cracks if corners[0] in one)
        place = parent.index(corners[0])
        way = [math.dist(a, b) for a, b in zip(parent, parent[1:], strict=False)]
        half = main(sum(way[:place]) / sum(way)) / 2.0
        one_line(corners, lambda share, half=half: half * (1.0 - share) ** 0.8, 0.0)
    for corners in seams:
        one_line(corners, lambda share: 1.6, 0.3)
    # EACH SLAB IS TILTED ITS OWN WAY: one side of it a little lighter than the floor, the other darker.
    green = [0.5] * (size * size)
    lies = [rng.uniform(0.0, math.tau) for _ in range(4)]
    (ax, ay), (bx, by) = seams[len(cracks)]
    reach = 1.05 * begin
    corner_turns = sorted(math.atan2(one[-1][1], one[-1][0]) % math.tau for one in seams[len(cracks) + 1:])
    for row in range(int((half_picture - reach) / cm), int((half_picture + reach) / cm) + 1):
        for column in range(int((half_picture - reach) / cm), int((half_picture + reach) / cm) + 1):
            x, y = (column + 0.5) * cm - half_picture, half_picture - (row + 0.5) * cm
            out, turn = math.hypot(x, y), math.atan2(y, x) % math.tau
            which = sum(turn > one for one in corner_turns) % 4
            tilt = (x * math.cos(lies[which]) + y * math.sin(lies[which])) / begin
            green[row * size + column] = 0.5 + 0.5 * min(1.0, max(-1.0, 1.1 * tilt)) * (1.0 - smoothly(0.6 * begin, 0.8 * begin, out))
    return list(zip((min(1.0, max(0.0, one)) for one in red), green, (min(1.0, one) for one in blue), strict=True))


#: WHERE THE LIGHT IN THE PUFFS COMES FROM: right, up and toward the camera. It is the dungeons' sun as the game's camera sees it: every shadow
#: falls down the screen and a little to the right.
SUN = (-0.32, 0.88, 0.35)
SUNLIT_AND_SHADED = (1.0, 0.15)


def puff() -> list[tuple[float, float, float]]:
    """FOUR CLOUDS of smoke, each of round billows that stand before one another. Red: how much is there. Green: how much light falls on it."""
    size = drawing.SIZE
    cell = size // 2
    noise = drawing.clouds(97, 9, 9, 4)
    clouds = []
    for which in range(4):
        rng = random.Random(400 + which)
        balls = [(rng.uniform(-0.06, 0.06), rng.uniform(-0.06, 0.06), 0.0, 0.50)]
        for count, out, large in ((7, 0.36, 0.30), (11, 0.50, 0.20), (13, 0.30, 0.17)):
            for n in range(count):
                turn, far = (n + 0.8 * rng.random()) / count * math.tau, out * rng.uniform(0.8, 1.12)
                balls.append((far * math.cos(turn), far * math.sin(turn), rng.uniform(0.0, 0.26) + (0.22 if out == 0.30 else 0.0), large * rng.uniform(0.8, 1.2)))
        clouds.append(balls)

    def one(which: int, x: float, y: float, torn: float) -> tuple[float, float, float]:
        # THE SURFACE NEAREST THE CAMERA, the billows melted together a little where they meet.
        x, y = x + 0.16 * (torn - 0.5), y - 0.16 * (torn - 0.5)
        there, weight, towards = 0.0, 1e-9, [0.0, 0.0, 0.0]
        for bx, by, bz, large in clouds[which]:
            dx, dy = (x - bx) / large, (y - by) / large
            up = 1.0 - dx * dx - dy * dy
            if up <= 0.0:
                continue
            up = math.sqrt(up)
            there = 1.0 - (1.0 - there) * (1.0 - min(1.0, up * 1.15))
            share = math.exp(8.0 * (bz + large * up))
            weight += share
            for n, value in enumerate((dx, dy, up)):
                towards[n] += share * value
        # THE WHOLE CLOUD IS A BALL TOO, so that its far side is dark and not each billow's own only.
        whole = (x / 0.9, y / 0.9, math.sqrt(max(0.0, 1.0 - (x * x + y * y) / 0.81)))
        light = sum(s * (0.55 * t / weight + 0.45 * w) for s, t, w in zip(SUN, towards, whole, strict=True))
        there *= drawing.fall(math.hypot(x, y) * 0.98, 0.25)
        return min(1.0, there * (0.72 + 0.4 * torn)), smoothly(-0.25, 0.92, light) * (0.78 + 0.44 * torn), 0.0

    made = []
    for row in range(size):
        for column in range(size):
            x, y = (column % cell + 0.5) / cell * 2.0 - 1.0, 1.0 - (row % cell + 0.5) / cell * 2.0
            there, light, _ = one(row // cell * 2 + column // cell, x, y, noise[row * size + column])
            made.append((min(1.0, max(0.0, there)), min(1.0, max(0.0, light)), 0.0))
    return made


#: Three kinds of drops and three of each. A third of all is of each kind.
LUMP, THREAD, BLOB = range(3)


def drop() -> list[float]:
    """NINE DROPS OF MOLTEN STONE, a column for each kind: round lumps, threads 4 to 8 times as long as wide that are thick in front and thin
    behind, and flat torn blobs. In front is above. Before 2026-12-24 all were one lens with two tips, and they looked like petals."""
    size = drawing.SIZE
    edge, noise = drawing.clouds(23, 9, 9, 3), drawing.clouds(43, 12, 12, 3)

    def round_one(x: float, y: float, dx: float, dy: float, large: float, uneven: float, which: int) -> float:
        turn = math.atan2(y - dy, x - dx)
        bulge = at_spot(edge, 0.3 * (which - 1) + 0.3 * math.cos(turn), 0.5 * dy + 0.3 * math.sin(turn))
        return 1.0 - math.hypot(x - dx, y - dy) / (large * (1.0 - uneven / 2.0 + uneven * bulge))

    def at(kind: int, which: int, x: float, y: float, torn: float) -> float:
        if kind == LUMP:
            return round_one(x, y, 0.0, 0.0, (0.72, 0.62, 0.78)[which], 0.45, which)
        if kind == THREAD:
            # From its thin end at 0 to its round front at 1, bent a little.
            back = (y + 0.92) / 1.84
            if not 0.0 < back < 1.0:
                return 0.0
            half = (0.23, 0.16, 0.19)[which] * (0.16 + 0.84 * smoothly(0.0, 0.86, back)) * math.sqrt(1.0 - max(0.0, (back - 0.88) / 0.12) ** 2)
            half *= smoothly(0.0, 0.10, back) * (0.75 + 0.5 * torn)
            aside = (0.11, -0.08, 0.05)[which] * math.sin(2.4 * back + which)
            return 1.0 - abs(x - aside) / max(half, 1e-6)
        body = max(round_one(x, y * 1.25, dx, dy, large, 0.9, which) for dx, dy, large in (
            ((-0.10, 0.14, 0.60), (0.36, -0.30, 0.44)), ((0.10, 0.26, 0.58), (-0.30, -0.36, 0.48), (0.6, 0.0, 0.28)), ((-0.06, -0.12, 0.66), (0.44, 0.46, 0.32)))[which])
        return body - 0.55 * max(0.0, torn - 0.62)

    made = []
    for row in range(size):
        for column in range(size):
            across, down = (column + 0.5) / size * 3.0, (row + 0.5) / size * 3.0
            x, y = across % 1.0 * 2.0 - 1.0, 1.0 - down % 1.0 * 2.0
            inside = at(int(across), int(down), x, y, noise[row * size + column]) if max(abs(x), abs(y)) < 0.95 else 0.0
            made.append(min(1.0, smoothly(0.0, 0.10, inside) * (0.30 + 0.70 * smoothly(0.0, 0.8, inside))))
    return made


#: What each picture shows, and the material that wears it with what differs from `M_FX_Sprite`'s own numbers.
PICTURES = {"T_FX_Billow": billow, "T_FX_Slag": slag, "T_FX_Spot": spot, "T_FX_Puff": puff, "T_FX_Drop": drop,
            **{name: functools.partial(crack, name) for name in STARS}}
INSTANCES = {
    "MI_FX_Billow": ("T_FX_Billow", "T_FX_Noise", {"NoiseSpeed": 0.15, "NoiseAmount": 0.25, "Wobble": 0.12, "Softness": 1.0, "Heat": 1.6, "Cover": 0.6}),
    "MI_FX_Slag": ("T_FX_Slag", "T_FX_Noise", {"NoiseScale": 0.8, "NoiseSpeed": 0.35, "NoiseAmount": 0.2, "Wobble": 0.0, "Softness": 0.1, "Heat": 24.0,
                                               "Cover": 1.0, "Falloff": 0.05, "FadeNear": 2.0}),
}

#: How fast a drop on the floor grows dark: all of it after `1.12 / COOLS` of its time.
COOLS = 1.95
#: HOW LONG THE CRACKS OF A STRUCK CIRCLE ARE THERE, in seconds: `M_FX_Crack` reads its time out of the particle's alpha.
CRACK_LASTS = 0.8
#: The light a broken edge of the floor adds where the sun meets it.
LIP = "float3(0.050, 0.046, 0.041)"


def _up_to(name: str) -> float:
    """The largest radius in centimetres this picture of cracks is taken for."""
    return round(STARS[name][0] * STRETCHES, 1)


#: The four materials that are no instances: their pictures, by the words' name for each, and what the shader does. `Colour` and `Left` are the
#: particle's colour and alpha, `Own` a number of its own, `Wide` its size in centimetres. Each answers the light it gives, and in `Seen` how much of what is behind it is hidden.
WORDS = {
    "M_FX_Crack": ({"Shape": "T_FX_Crack", "Middle": "T_FX_CrackWide", "Large": "T_FX_CrackWidest"}, f"""
float T = (1 - Left) * {CRACK_LASTS};
float Half = Wide.x * 0.5;
float Radius = Half * {REACHES};
float DrawnFor = Radius < {_up_to("T_FX_Crack")} ? {STARS["T_FX_Crack"][0]} : Radius < {_up_to("T_FX_CrackWide")} ? {STARS["T_FX_CrackWide"][0]} : {STARS["T_FX_CrackWidest"][0]};
// TURNED HERE AND NOT BY THE SPRITE, so that the sun stays where it is. Up in the picture is away from the game's camera.
float2 P = UV * 2 - 1;
float2 Turn = float2(cos(Own * 6.2832), sin(Own * 6.2832));
float2 Sun = float2(-0.34, -0.94) / Half;
float2 Moved[3] = {{P, P - Sun * 1.7, P + Sun * 2.6}};
float2 Dx = ddx(P) * 0.5;
float2 Dy = ddy(P) * 0.5;
Dx = float2(Turn.x * Dx.x - Turn.y * Dx.y, Turn.y * Dx.x + Turn.x * Dx.y);
Dy = float2(Turn.x * Dy.x - Turn.y * Dy.y, Turn.y * Dy.x + Turn.x * Dy.y);
float3 A[3];
for (int N = 0; N < 3; N++)
{{
    float2 Q = float2(Turn.x * Moved[N].x - Turn.y * Moved[N].y, Turn.y * Moved[N].x + Turn.x * Moved[N].y) * 0.5 + 0.5;
    if (Radius < {_up_to("T_FX_Crack")}) {{ A[N] = Shape.SampleGrad(ShapeSampler, Q, Dx, Dy).rgb; }}
    else if (Radius < {_up_to("T_FX_CrackWide")}) {{ A[N] = Middle.SampleGrad(MiddleSampler, Q, Dx, Dy).rgb; }}
    else {{ A[N] = Large.SampleGrad(LargeSampler, Q, Dx, Dy).rgb; }}
}}
// THE CRACKS RUN OUT, each with a point ahead of it, and are at the edge after a quarter of a second.
float Out = length(P) / {REACHES};
float Come = 0.06 + 1.22 * pow(saturate(T / 0.24), 0.65);
// AS WIDE IN CENTIMETRES, however far the picture is stretched.
float Edge = lerp(1 - 0.5 * clamp(DrawnFor / Radius, 0.625, 1.4), 1.05, smoothstep(Come - 0.22, Come, Out));
float3 In = float3(smoothstep(Edge - 0.06, Edge + 0.06, A[0].r), smoothstep(Edge - 0.06, Edge + 0.06, A[1].r), smoothstep(Edge - 0.06, Edge + 0.06, A[2].r));
float Stays = 1 - smoothstep(0.62, 0.79, T);
// TOWARD THE SUN a thin chipped edge a little lighter than the floor, and shadow on the other side.
float Lip = In.y * (1 - In.x) * smoothstep(0.42, 0.52, Noise.SampleLevel(NoiseSampler, P * Half / 90 + Own, 0).r);
float Shade = In.z * (1 - In.x) * (1 - In.y);
// THE SLABS IN THE MIDDLE lie at a slant.
float Slant = (A[0].g - 0.5) * 2 * (1 - In.x) * smoothstep(0.0, 0.06, T);
Seen = max(In.x * 0.96, max(Shade * 0.6, saturate(-Slant) * 0.45)) * Stays;
return ({LIP} * (Lip + 0.7 * saturate(Slant))) * Stays + Colour * A[0].b * In.x * (1 - smoothstep(0.13, 0.19, T));"""),
    "M_FX_Puff": ({"Shape": "T_FX_Puff"}, f"""
float Which = floor(Own * 3.999);
float2 Cell = float2(fmod(Which, 2), floor(Which / 2));
// ITS EDGE CURLS as it grows old.
float2 Bent = UV + (Noise.SampleLevel(NoiseSampler, UV * 0.9 + Own * 7.31 + float2(0, Now * 0.10), 0).r - 0.5) * (0.05 + 0.10 * (1 - Left)) * float2(1, -0.7);
float4 A = Shape.Sample(ShapeSampler, (Cell + clamp(Bent, 0.004, 0.996)) * 0.5);
// IT THINS FROM OUTSIDE INWARD: what there is least of goes first.
Seen = saturate((A.r - 1.02 * (1 - Left)) / 0.42) * saturate(Left * 3);
return Colour * lerp({SUNLIT_AND_SHADED[1]}, {SUNLIT_AND_SHADED[0]}, A.g) * Seen;"""),
    "M_FX_Drop": ({"Shape": "T_FX_Drop"}, """
float Which = floor(Own * 8.999);
float2 Cell = float2(fmod(Which, 3), floor(Which / 3));
float Heat = Shape.Sample(ShapeSampler, (Cell + UV) / 3).r;
Seen = smoothstep(0.03, 0.22, Heat);
// IT COOLS FROM ITS EDGE INWARD, and what has cooled is nearly black.
float Hot = saturate((Heat - (1 - Left)) / 0.85);
return Colour * (0.02 + 1.5 * pow(Hot, 1.4)) * Seen;"""),
    "M_FX_Spot": ({"Shape": "T_FX_Spot"}, f"""
float Which = floor(Own * 8.999);
float2 Cell = float2(fmod(Which, 3), floor(Which / 3));
float Heat = Shape.Sample(ShapeSampler, (Cell + UV) / 3).r;
float Gone = 1 - Left;
// IT COOLS FROM ITS EDGE INWARD to a dark crust, and that goes last.
float Hot = saturate((Heat + 0.12 - {COOLS} * Gone) / 0.75);
Seen = smoothstep(0.04, 0.24, Heat) * (1 - smoothstep(0.72, 1.0, Gone));
return (Colour * pow(Hot, 1.5) * 1.3 + 0.006) * Seen;"""),
}


def picture(name: str):
    """Of one grey for each place, or of three numbers."""
    usual, drawing.SIZE = drawing.SIZE, FINER.get(name, drawing.SIZE)
    try:
        values = PICTURES[name]()
        made = drawing.Image.new("RGB" if isinstance(values[0], tuple) else "L", (drawing.SIZE, drawing.SIZE))
        made.putdata([tuple(round(one * 255.0) for one in value) if isinstance(value, tuple) else round(value * 255.0) for value in values])
        return made
    finally:
        drawing.SIZE = usual


#: A CLOUD ENDS SOFTLY AT A BODY, A WALL OR THE FLOOR, within so many cm; what lies on the floor would be gone, so the others end there within half a cm.
#: Another script that makes a cloud of its own with `in_words` names it here (`tools/generate_war_spear.py`).
ENDS_SOFTLY_WITHIN = {"M_FX_Puff": 25.0}


def in_words(fx, name: str, pictures) -> None:
    """A material of its own: unlit, seen from both sides, on sprites, and laid over what is behind it as `M_FX_Sprite` is."""
    from generate_ground_looks import ONE, THREE, code

    wears, words = WORDS[name]
    material = fx.create(name, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "blend_mode": unreal.BlendMode.BLEND_ALPHA_COMPOSITE,
                       "two_sided": True, "used_with_niagara_sprites": True}.items():
        fx.set_and_check(material, key, value)
    g = fx.Graph(material)

    def whole(which: str):
        return g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=which, texture=pictures[wears.get(which, "T_FX_Noise")],
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)

    colour = g.node(unreal.MaterialExpressionParticleColor)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), **{which: whole(which) for which in wears}, "Colour": (colour, ""), "Left": (colour, "A")}
    for word, kind in (("Own", unreal.MaterialExpressionParticleRandom), ("Now", unreal.MaterialExpressionTime), ("Wide", unreal.MaterialExpressionParticleSize)):
        if word in words:
            asked[word] = g.node(kind)
    if "Noise" in words:
        asked["Noise"] = whole("Noise")
    look = code(g, words, asked, THREE, (("Seen", ONE),))
    near = g.node(unreal.MaterialExpressionDepthFade)
    g.wire(g.number(ENDS_SOFTLY_WITHIN.get(name, 0.5)), near, "FadeDistance")
    g.out(g.times((look, "return"), near), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.times((look, "Seen"), near), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(material)
    fx.save(material)


def build() -> None:
    import generate_effect_materials as fx

    parent, noise = (unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")
                     for path in (f"{fx.MATERIALS}/M_FX_Sprite", f"{fx.TEXTURES}/T_FX_Noise"))
    fx.PICTURES, fx.INSTANCES = dict.fromkeys(PICTURES, False), INSTANCES
    pictures = fx.import_pictures() | {"T_FX_Noise": noise}
    fx.instances(parent, pictures)
    for name in WORDS:
        if fx.there(fx.MATERIALS, name) is None:
            in_words(fx, name, pictures)
    unreal.log(f"Built what was missing of {len(PICTURES)} textures, {len(INSTANCES)} instances and {len(WORDS)} materials.")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; fail if a file is not what this draws")
    check = parser.parse_args().check
    drawing.PICTURES = PICTURES
    wrong = []
    for name in PICTURES:
        path, made = drawing.FOLDER / f"{name}.png", picture(name)
        if not check:
            made.save(path)
            print(f"wrote {path.name}")
        elif not path.is_file() or drawing.Image.open(path).tobytes() != made.tobytes():
            wrong.append(path.name)
    print("Not what tools/generate_matter_materials.py draws: " + ", ".join(wrong) if wrong else f"{len(PICTURES)} pictures.")
    return 1 if wrong else 0


if __name__ == "__main__":
    if unreal is None:
        sys.exit(main())
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the materials raised {type(error).__name__}: {error}")
        sys.exit(1)
