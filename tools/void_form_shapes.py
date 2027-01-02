"""The shapes of the Void's forms that no Blender model is needed for, in plain Python: the editor builds them, a check can look at them.

AN ARM LIES STRAIGHT ALONG X, one metre long and EVERYWHERE AS THICK, its foot at 0, its two rows of toothed suckers on the side of -Z. The
material bends it and sets its length and how thick it is where (`generate_void_forms.py`). With it come the hole it breaks out of and the
pieces of the floor it pushes up; an arm out of a hand is drawn without them. The first number of a corner says what it belongs to:
0 to 1 the arm, 2 to 3 a sucker, 4 to 5 one of its teeth, 6 to 7 the hole's wet edge, 8 to 9 the dark in it, from 10 on one piece of the floor.

A TEAR carries only where each corner belongs: the wet edge as (round the slit, round the edge), the light behind it as (round the slit,
2 + how far in). The material works out the place from the slit's length, its width and how far it is open.

THREADS are four strands along X, one metre long, then the patch that holds them on the body, then drops. SHARDS are nine splinters that point
along X, then the three craters they stand in. Which one a corner belongs to is the whole part of its first number, so that the material gives
each a place, a beat and a size of its own. DRIPS are strands that hang down from a hand, an elbow or a chin.
"""
from __future__ import annotations

import math

ARM_LONG, ARM_THICK = 100.0, 10.0
RINGS, SIDES = 60, 12
SUCKERS, CUP_SIDES, TEETH = 13, 8, 6
BREAK_ROUND, STONES = 22, 7
ROUND, EDGE, INWARD = 72, 8, 7
#: A tear has more round it: both its edges are in that, and one that runs the whole way round has at least 48 pieces in each (`SLIT` lays them evenly).
TEAR_ROUND = 112
STRINGS, PIECES, STRING_SIDES = 4, 60, 7
#: The patch on the body and how many drops fall from the ropes.
PATCH_ROUND, DROPS = 42, 6
SPLINTERS, CRATERS, CRATER_ROUND = 9, 3, 12
HANGING, HANGING_LONG = 4, 9
#: How far round goes within one string's or splinter's whole number, so that the last corner does not count as the next one's.
WITHIN = 0.96

Corner = tuple[tuple[float, float, float], tuple[float, float], int]


def _grid(points, rows: int, columns: int, first: int):
    """The triangles between rows of corners, front side toward the right-hand rule's normal."""
    made = []
    for row in range(rows):
        for step in range(columns):
            a, b = first + row * (columns + 1) + step, first + row * (columns + 1) + step + 1
            c, d = b + columns + 1, a + columns + 1
            made += [(a, b, c), (a, c, d)]
    return [tuple((points[i][0], points[i][1], i) for i in face) for face in made]


def _other_side(faces):
    """The same triangles, their front on the other side."""
    return [face[::-1] for face in faces]


def _ball(points: list, middle, sizes, number: float, sides: int = 6, rows: int = 4):
    """A small closed body round `middle`; `sizes` are its half sizes."""
    first = len(points)
    for row in range(rows + 1):
        down = row / rows * math.pi
        for side in range(sides + 1):
            turn = side / sides * math.tau
            points.append(((middle[0] + sizes[0] * math.sin(down) * math.cos(turn), middle[1] + sizes[1] * math.sin(down) * math.sin(turn),
                            middle[2] - sizes[2] * math.cos(down)), (number + WITHIN * side / sides, row / rows)))
    return _grid(points, rows, sides, first)


def arm() -> list[tuple[Corner, Corner, Corner]]:
    points: list = []
    for ring in range(RINGS + 1):
        along = ring / RINGS
        for side in range(SIDES + 1):
            turn = side / SIDES * math.tau
            # FLATTER BELOW, where the suckers sit.
            flat = 1 - 0.16 * max(0.0, -math.sin(turn)) ** 2
            points.append(((along * ARM_LONG, ARM_THICK * math.cos(turn), ARM_THICK * flat * math.sin(turn)), (side / SIDES, along)))
    faces = _grid(points, RINGS, SIDES, 0)
    # TWO ROWS OF CUPS with teeth round their mouths. Where along the arm each sits is one number for all its corners, so that it is not bent.
    profile = ((1.0, -0.3), (1.10, 0.16), (0.88, 0.28), (0.55, 0.06), (0.05, -0.08))
    for cup in range(SUCKERS * 2):
        along = 0.10 + 0.84 * (cup // 2 + 0.5 * (cup % 2)) / SUCKERS
        wide = 0.40 * ARM_THICK
        middle = ((-1) ** cup * 0.44 * ARM_THICK, -0.76 * ARM_THICK)

        def at(out, down, turn, cup=cup, along=along, wide=wide, middle=middle):
            return (along * ARM_LONG + wide * out * math.cos(turn), middle[0] + wide * out * math.sin(turn) + 0.18 * wide * down * (-1) ** cup,
                    middle[1] - wide * down)
        first = len(points)
        for row, (out, down) in enumerate(profile):
            for side in range(CUP_SIDES + 1):
                points.append((at(out, down, side / CUP_SIDES * math.tau), (2 + row / (len(profile) - 1), along)))
        faces += _other_side(_grid(points, len(profile) - 1, CUP_SIDES, first))
        for tooth in range(TEETH):
            turn = (tooth + 0.5) / TEETH * math.tau
            first = len(points)
            for out, down, aside, share in ((0.92, 0.24, -0.22, 0.0), (0.92, 0.24, 0.22, 0.0), (0.70, 0.13, 0.0, 0.2), (0.58, 0.40, 0.0, 0.96)):
                points.append((at(out, down, turn + aside), (4 + share, along)))
            faces += [tuple((points[first + i][0], points[first + i][1], first + i) for i in face) for face in ((3, 1, 0), (3, 2, 1), (3, 0, 2))]
    # THE HOLE IT COMES OUT OF, one hundred wide: its wet edge, and the dark in it.
    first = len(points)
    for row in range(5):
        about = row / 4 * math.pi
        for step in range(BREAK_ROUND + 1):
            turn = step / BREAK_ROUND * math.tau
            out = 50 * (1 + 0.10 * math.sin(3 * turn + 1) + 0.07 * math.sin(7 * turn)) - 10 * math.cos(about) - 4
            points.append(((out * math.cos(turn), out * math.sin(turn), 9 * math.sin(about)), (6 + WITHIN * row / 4, step / BREAK_ROUND * 6)))
    faces += _other_side(_grid(points, 4, BREAK_ROUND, first))
    first = len(points)
    for row in range(2):
        for step in range(BREAK_ROUND + 1):
            turn = step / BREAK_ROUND * math.tau
            points.append(((44 * (1 - row) * math.cos(turn), 44 * (1 - row) * math.sin(turn), 1.0), (8 + WITHIN * (1 - row), step / BREAK_ROUND)))
    faces += _grid(points, 1, BREAK_ROUND, first)
    # PIECES OF THE FLOOR, broken along lines that run outward and tilted up by what comes through.
    for stone in range(STONES):
        middle = (stone + 0.22 * math.sin(stone * 2.7)) / STONES * math.tau
        half = math.pi / STONES * (0.62 + 0.24 * math.sin(stone * 4.1 + 1))
        near, far = 40 + 5 * math.sin(stone * 3.3), 72 + 15 * math.sin(stone * 1.9 + 2)
        high = 14 + 9 * math.sin(stone * 2.3 + 0.5)
        outline = [(near, -half * 0.8), (near + 3, half * 0.7), (0.62 * far + 12, half * 1.1), (far, half * 0.25), (0.9 * far, -half * 0.75)]
        sides = len(outline)
        first = len(points)
        for row in range(2):
            for side in range(sides + 1):
                out, aside = outline[side % sides]
                lift = high * (far - out) / (far - near) + (4.5 if row else -6)
                points.append(((out * math.cos(middle + aside), out * math.sin(middle + aside), lift), (10 + stone + WITHIN * side / sides, row)))
        faces += _other_side(_grid(points, 1, sides, first))
        faces += [tuple((points[first + sides + 1 + i][0], (10 + stone + 0.5, 2.0), first + sides + 1 + i) for i in (side + 1, side, 0))
                  for side in range(1, sides - 1)]
    return faces


def tear() -> list[tuple[Corner, Corner, Corner]]:
    """Drawn here half open, 100 cm long and 30 cm wide, so that the editor shows something; only the numbers on it are used."""
    points: list = []

    def edge(turn):
        return 50 * math.cos(turn), 15 * math.copysign(abs(math.sin(turn)) ** 1.4, math.sin(turn))
    for row in range(EDGE + 1):
        for step in range(TEAR_ROUND + 1):
            turn, about = step / TEAR_ROUND * math.tau, row / EDGE * math.tau
            x, z = edge(turn)
            wide = 2.5 * math.cos(about)
            points.append(((x + wide * math.cos(turn), 2.5 * math.sin(about), z + wide * math.sin(turn)), (step / TEAR_ROUND, row / EDGE)))
    faces = _grid(points, EDGE, TEAR_ROUND, 0)
    first = len(points)
    for row in range(INWARD + 1):
        for step in range(TEAR_ROUND + 1):
            turn, left = step / TEAR_ROUND * math.tau, 1 - row / INWARD
            x, z = edge(turn)
            points.append(((x * left, -14 * (1 - left ** 2), z * left), (step / TEAR_ROUND, 2 + row / INWARD)))
    return _other_side(faces + _grid(points, INWARD, TEAR_ROUND, first))


def hole() -> list[tuple[Corner, Corner, Corner]]:
    """The tear laid on its back and made round: a wet edge, and a flat disc in which the material draws the depth."""
    points: list = []
    for row in range(EDGE + 1):
        for step in range(ROUND + 1):
            turn, about = step / ROUND * math.tau, row / EDGE * math.tau
            out = 50 + 3 * math.cos(about)
            points.append(((out * math.cos(turn), -out * math.sin(turn), 1.2 * math.sin(about)), (step / ROUND, row / EDGE)))
    faces = _grid(points, EDGE, ROUND, 0)
    first = len(points)
    for row in range(2):
        for step in range(ROUND + 1):
            turn = step / ROUND * math.tau
            points.append(((50 * (1 - row) * math.cos(turn), -50 * (1 - row) * math.sin(turn), 0), (step / ROUND, 2 + row)))
    return _other_side(faces + _grid(points, 1, ROUND, first))


def threads() -> list[tuple[Corner, Corner, Corner]]:
    points: list = []
    faces: list = []
    for string in range(STRINGS):
        first = len(points)
        for piece in range(PIECES + 1):
            along = piece / PIECES
            for side in range(STRING_SIDES + 1):
                turn = side / STRING_SIDES * math.tau
                points.append(((along * 100, 6.0 * (string - STRINGS // 2) + math.cos(turn), math.sin(turn)),
                               (string + WITHIN * side / STRING_SIDES, along)))
        faces += _grid(points, PIECES, STRING_SIDES, first)
    # THE PATCH ON THE BODY: flat, with fingers that reach out over it. X is how thick it is.
    first = len(points)
    for row in range(6):
        for step in range(PATCH_ROUND + 1):
            turn = step / PATCH_ROUND * math.tau
            finger = max(0.0, math.sin(3.5 * turn + 0.6 * math.sin(turn * 2))) ** 2
            most = 8 + (9 + 5 * math.sin(turn * 2 + 1)) * finger
            out = 1 - row / 5
            points.append(((2.6 * math.sqrt(1 - out ** 2) - 0.6, most * out * math.cos(turn), most * out * math.sin(turn)),
                           (STRINGS + WITHIN * out, step / PATCH_ROUND)))
    faces += _grid(points, 5, PATCH_ROUND, first)
    for drop in range(DROPS):
        faces += _ball(points, (0, 0, 0), (1, 1, 1.9), STRINGS + 1 + drop)
    return faces


def _splinter(points: list, number: int):
    """Broken glass: three to five uneven sides, thick on one side and thin on the other, narrower toward its end, which is broken off aslant. No two are alike."""
    def lot(k):
        return math.sin(number * 12.7 + k * 5.3) * 0.5 + math.sin(number * 3.1 + k * 9.7) * 0.5
    sides = 3 + number % 3
    first = len(points)
    outline = [((1 + 0.35 * lot(side)) * math.cos((side + 0.3 * lot(side + 9)) / sides * math.tau),
                (0.72 + 0.2 * lot(side + 20)) * math.sin((side + 0.3 * lot(side + 9)) / sides * math.tau)) for side in range(sides)]
    rings = ((-9.0, 0.7), (2.0, 1.0), (13.0 + 3 * lot(31), 0.88), (25.0, 0.5))
    for ring, (x, wide) in enumerate(rings):
        for side in range(sides + 1):
            y, z = outline[side % sides]
            # EACH EDGE RUNS A LITTLE ITS OWN WAY, and the last ring is the broken end.
            on = side % sides
            x_here = x + (8.0 * lot(on + 40) if ring == 3 else 2.0 * lot(on + ring * 7) if ring else 0.0)
            points.append(((x_here, 4.2 * wide * (y + 0.18 * lot(on + ring * 5)), 4.2 * wide * (z + 0.12 * lot(on + ring * 3))),
                           (number + WITHIN * side / sides, (x_here + 9) / 43)))
    faces = _grid(points, len(rings) - 1, sides, first)
    for ring, x, up in ((3, 1.0, True), (0, -9.0, False)):
        tip = len(points)
        at = first + ring * (sides + 1)
        if up:
            # A LITTLE OVER THE MIDDLE OF THE SLANT, or the break folds back into the piece.
            middle = [sum(points[at + side][0][axis] for side in range(sides)) / sides for axis in range(3)]
            x += middle[0]
        points.append(((x, middle[1] if up else 0.0, middle[2] if up else 0.0), (number + WITHIN / 2, 1.0 if up else 0.0)))
        order = [(at + side, at + side + 1, tip) if up else (at + side + 1, at + side, tip) for side in range(sides)]
        # A SHARE OF ITS OWN SIDE FOR EACH, so that its edges are found there too.
        faces += [tuple((points[i][0], (number + WITHIN * (side + (0.5 if i == tip else i - at - side)) / sides, points[i][1][1]), i) for i in face)
                  for side, face in enumerate(order)]
    return faces


def shards() -> list[tuple[Corner, Corner, Corner]]:
    """Each splinter 40 cm long, its root at 0; then the craters they stand in, ten wide, open toward X, with the light in them."""
    points: list = []
    faces: list = []
    for splinter in range(SPLINTERS):
        faces += _splinter(points, splinter)
    for crater in range(CRATERS):
        first = len(points)
        for row, (out, x) in enumerate(((9.5, -7.0), (8.6, 0.0), (6.8, 2.6), (5.2, 0.4), (0.0, -0.6))):
            for step in range(CRATER_ROUND + 1):
                turn = step / CRATER_ROUND * math.tau
                torn = math.sin(step % CRATER_ROUND * 2.4 + crater) if 0 < row < 4 else 0.0
                points.append(((x + (2.4 * torn if row == 2 else 0.0), out * (1 + 0.24 * torn) * math.cos(turn), out * (1 + 0.24 * torn) * math.sin(turn)),
                               (SPLINTERS + crater + WITHIN * step / CRATER_ROUND, row / 4)))
        faces += _grid(points, 4, CRATER_ROUND, first)
    return faces


def drips() -> list[tuple[Corner, Corner, Corner]]:
    """Strands that hang down along -Z, one metre long and one thick, each with a heavy end; which one is the whole part of the first number."""
    points: list = []
    faces: list = []
    for strand in range(HANGING):
        first = len(points)
        for piece in range(HANGING_LONG + 1):
            along = piece / HANGING_LONG
            for side in range(STRING_SIDES + 1):
                turn = side / STRING_SIDES * math.tau
                wide = 1.0 if piece < HANGING_LONG else 0.0
                points.append(((wide * math.cos(turn), wide * math.sin(turn), -along * 100), (strand + WITHIN * side / STRING_SIDES, along)))
        faces += _other_side(_grid(points, HANGING_LONG, STRING_SIDES, first))
    return faces


def normal(face) -> tuple[float, float, float]:
    p, q, r = (corner[0] for corner in face)
    u, v = [q[i] - p[i] for i in range(3)], [r[i] - p[i] for i in range(3)]
    return (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])


def corner_key(name: str, number: int, face, place):
    """What the editor keeps one corner for. ONE FOR ONE PLACE, or a seam shows where the picture's edges meet; one for each face where the edge
    between two is sharp: broken glass, teeth and pieces of the floor. The drops all lie at one place and stay apart."""
    first = face[0][1][0]
    if name in ("SM_Void_Shards", "SM_Void_Break", "SM_Void_Glass", "SM_Void_Stones") or name == "SM_Void_Arm" and (4 <= first < 6 or first >= 10):
        return place, number
    return place, int(first) if name == "SM_Void_Threads" else -1


SHAPES = {"SM_Void_Arm": arm, "SM_Void_Tear": tear, "SM_Void_Hole": hole, "SM_Void_Threads": threads, "SM_Void_Shards": shards,
          "SM_Void_Drips": drips}
