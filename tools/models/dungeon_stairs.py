"""The stairs to the next floor of the dungeons with walls: two worn steps up to a low rim, and inside it a flight down into the dark.

    python tools/models/dungeon_stairs.py                 # only the numbers, no Blender
    blender --background --factory-startup --python tools/models/dungeon_stairs.py -- <folder>

THEY STAND WHERE THE GAME'S THREE BLOCKS STAND (`ACataclysmDungeonStairs`), whose collision stays: 400, 300 and 200 cm wide, 20 cm high each. What
lies on them, the Blood Gates' wings and the Infernal Seal's halves, leans on the edges of those blocks, so the edges are the same to 3 cm.

THE GROUND HAS NOTHING UNDER IT, so nothing here is lower than the floor. The flight begins on the second block and has 40 cm to go down. It looks deeper
because the game's camera always looks from the same side, 60 degrees down: each tread is shorter, narrower and darker than the one before, as those of a
real flight are seen from there. +y is away from the camera. In centimetres, up is up.

EVERY CORNER HOLDS A COLOUR as the wall tops' corners do (`dungeon_wall_tops.py`), and it wears their material: red is how bright its stone is (a half is
as bright as the picture), green how much light reaches it, blue how much earth lies on it.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import numpy as np  # noqa: E402
from dungeon_wall_tops import PICTURE_CM, Piece, pebble  # noqa: E402

MOST = 8000
#: The game's blocks: half as wide, and how high.
BLOCKS = ((200.0, 20.0), (150.0, 40.0), (100.0, 60.0))
#: The opening: half as wide at the rim and at its dark end, where it begins and where it ends.
WIDE, NARROW, FRONT, BACK = 74.0, 50.0, -102.0, 78.0
#: The treads: how long each is and how far it lies below the one before. The first lies below the second block's top.
TREADS = ((31, 7), (28, 6.5), (25, 6), (22, 5.5), (20, 5), (18, 4), (16, 3))
#: How much light reaches each tread.
LIGHT = (0.88, 0.62, 0.38, 0.20, 0.09, 0.03, 0.0)
#: How far the middle of the steps up and of the treads down is worn by feet, and how wide that way is.
WORN, WORN_DOWN, WAY = 5.0, 8.0, 36.0
#: The lowest step's corner that is broken off, before the camera on the right: from here to there, through two stones.
BROKEN = np.array(((126.0, -200.0), (200.0, -137.0)))


def inside(y):
    """How far down the flight a place is, nought to one, and how wide the opening is there on each side."""
    t = np.clip((np.asarray(y, float) - FRONT) / (BACK - FRONT), 0, 1)
    return t, WIDE + (NARROW - WIDE) * t


def block(piece, rng, x0, x1, y0, y1, top, bottom, light=1.0, soft=1.0, chips=0.35, lean=0.008, worn=WORN, cracked=0.0):
    """A dressed stone lying between four sides, or two halves of one that has cracked across."""
    joint = rng.uniform(0.5, 1.1)
    x0, x1, y0, y1 = x0 + joint, x1 - joint, y0 + joint, y1 - joint
    corners = np.array([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    if rng.random() >= cracked or max(x1 - x0, y1 - y0) < 40:
        return cut_stone(piece, rng, corners, top, bottom, light, soft, chips, lean, worn)
    # THE CRACK runs from one long side to the other at a slant, and one half has sunk a little.
    if y1 - y0 > x1 - x0:
        corners = np.roll(corners, -1, 0)
    (a, b, c, d), s = corners, rng.uniform(0.32, 0.68)
    slant = rng.uniform(0.10, 0.24) * rng.choice((-1, 1))
    one, two = a + (b - a) * (s + slant), d + (c - d) * (s - slant)
    gap = (b - a) / np.linalg.norm(b - a) * 0.45
    cut_stone(piece, rng, np.array((a, one - gap, two - gap, d)), top, bottom, light, soft, chips, lean, worn)
    cut_stone(piece, rng, np.array((one + gap, b, c, two + gap)), top - rng.uniform(0.6, 1.8), bottom, light, soft, chips, lean * 2, worn)


def covered(edge):
    """Triangles over a face seen from above, also where a bite goes in: ear by ear, always the one whose sharpest corner is widest."""
    left, out = list(range(len(edge))), []

    def cross(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])

    while len(left) > 3:
        best, which = 0.0, None
        for k, b in enumerate(left):
            a, c = left[k - 1], left[(k + 1) % len(left)]
            pa, pb, pc = edge[a], edge[b], edge[c]
            twice = cross(pa, pb, pc)
            if twice <= 1e-6:
                continue
            others = edge[[one for one in left if one not in (a, b, c)]]
            within = (cross(pa, pb, others.T) >= 0) & (cross(pb, pc, others.T) >= 0) & (cross(pc, pa, others.T) >= 0)
            good = twice / max(np.sum((pa - pb) ** 2), np.sum((pb - pc) ** 2), np.sum((pc - pa) ** 2))
            if not within.any() and good > best:
                best, which = good, k
        if which is None:
            raise RuntimeError("a stone's edge crosses itself")
        out.append((left[which - 1], left[which], left[(which + 1) % len(left)]))
        del left[which]
    return [*out, tuple(left)]


def cut_stone(piece, rng, corners, top, bottom, light=1.0, soft=1.0, chips=0.35, lean=0.008, worn=0.0, tilt=None, rough=()):
    """Corners seen from above, against the clock: a flat face with a narrow broken edge, corners knocked off, bites out of its upper edge.

    `tilt`: how much it rises along x and along y. `rough`: those of its sides where a piece has broken off; there the edge is nowhere straight."""
    count = len(corners)
    sides = np.linalg.norm(np.roll(corners, -1, 0) - corners, axis=1)
    small = sides.min()
    foot, edge, ways, sunk = [], [], [], []

    def add(low, out, bite=0.0, down=0.0):
        foot.append(low)
        edge.append(low - out * bite)
        ways.append(out)
        sunk.append(down)

    cut = np.minimum(rng.uniform(0.5, 1.6, count) + (rng.random(count) < 0.22) * rng.uniform(4, 9, count), small * 0.3)
    for k in range(count):
        p, q, long = corners[k], corners[(k + 1) % count], sides[k]
        ahead = (q - p) / long
        out = np.array((ahead[1], -ahead[0]))
        start, stop = cut[k], long - cut[(k + 1) % count]
        add(p + ahead * start, out)
        if k in rough:
            for share in (0.14, 0.3, 0.42, 0.6, 0.74, 0.88):
                add(p + ahead * (start + (stop - start) * share) - out * rng.uniform(-3.0, 3.5), out, rng.uniform(0.3, 1.6), rng.uniform(0.5, 4.0))
            add(p + ahead * stop, out)
            continue
        at = start + rng.uniform(8, 26)
        while at < stop - 9:
            if rng.random() < chips:
                # A BITE: one or two deep corners between two at the edge, so that it is broken there and straight beside it.
                wide = rng.uniform(5, 17)
                if at + wide > stop - 2:
                    break
                deep = 0.8 + 0.22 * wide * rng.uniform(0.5, 1.2)
                add(p + ahead * at, out, 0.1)
                for share in (rng.uniform(0.2, 0.8),) if wide < 9 else (rng.uniform(0.12, 0.4), rng.uniform(0.55, 0.9)):
                    one = deep * rng.uniform(0.6, 1.1)
                    add(p + ahead * (at + wide * share), out, one, one * rng.uniform(0.4, 1.1))
                add(p + ahead * (at + wide), out, 0.3)
                at += wide
            else:
                add(p + ahead * at, out, rng.uniform(0, 0.35))
            at += rng.uniform(14, 34)
        add(p + ahead * stop, out)
    foot, edge, ways, sunk = (np.array(one) for one in (foot, edge, ways, sunk))
    n, middle = len(edge), corners.mean(0)
    tilt = rng.normal(0, lean, 2).clip(-2 * lean, 2 * lean) if tilt is None else np.asarray(tilt, float)

    def high(p):
        z = top + (p - middle) @ tilt
        if worn:
            z = z - worn * np.exp(-((p[:, 0] / WAY) ** 2)) * (p[:, 1] < BACK)
        # NEVER AS LOW AS THE FLOOR, which would be seen through it as a pale patch in the dark.
        return np.maximum(z, 1.5)

    edge_soft = soft * rng.uniform(0.6, 1.6, n) + 0.4 * sunk
    # TOWARDS THE STONE'S MIDDLE LINE, so that the rings of a long stone never cross.
    half = np.ptp(corners, axis=0) / 2
    reach = np.maximum(half - half.min(), 0)
    to = middle + np.clip(edge - middle, -reach, reach) - edge
    far = np.maximum(np.linalg.norm(to, axis=1), 1e-6)
    inner = edge + to * np.minimum(edge_soft / far, 0.4)[:, None]
    side = np.maximum(high(edge) - edge_soft * rng.uniform(0.6, 1.1, n) - sunk, bottom + 1)
    # EACH STONE HAS ITS OWN GREY, some are brown with earth, and those that feet go over are paler.
    shift, tone, soil = rng.uniform(0, PICTURE_CM, 2), 0.5 * rng.uniform(0.70, 1.16), rng.uniform(0, 0.42) ** 2 * 2.0
    if abs(middle[0]) < 48 and middle[1] < FRONT:
        tone, soil = 0.5 * rng.uniform(1.12, 1.24), 0.0
    flat_way = np.r_[-tilt, 1.0]
    rings = []
    for flat, z, way, down, colour in (
        (foot, np.full(n, bottom), np.c_[ways, np.full(n, 0.05)], side - bottom, (0.80, 0.42, 0.55)),
        (edge, side, np.c_[ways, np.full(n, 0.30)], np.zeros(n), (1.10, 0.92, 0.08)),
        (inner, high(inner), flat_way + np.c_[ways * 0.10, np.zeros(n)], np.zeros(n), (1.04, 1.0, 0.0)),
    ):
        lit = light(flat) if callable(light) else np.full(n, float(light))
        # FURTHER DOWN THE FLIGHT it is brown earth no more: only dark.
        rings.append(piece.ring(np.c_[flat, z], way, shift + flat + ways * down[:, None], np.c_[np.full(n, tone * colour[0]), colour[1] * lit, np.maximum(colour[2], soil) * lit]))
    turn = np.arange(n)
    after = np.roll(turn, -1)
    for low, up in zip(rings[:-1], rings[1:], strict=True):
        for a, b in zip(turn, after, strict=True):
            piece.faces += [(low + a, low + b, up + b), (low + a, up + b, up + a)]
    piece.faces += [tuple(rings[2] + k for k in one) for one in covered(inner)]


def lengths(rng, long, least, most):
    """A row of stones that fills `long`, none of them much shorter than the others."""
    many = max(1, int(round(long / rng.uniform(least, most))))
    each = rng.uniform(0.78, 1.22, many)
    return np.concatenate(([0], np.cumsum(each / each.sum() * long)))


def quad(piece, points, way, colours):
    """A flat face behind the stones' joints."""
    points = np.array(points, float)
    first = piece.ring(points, [way] * 4, points[:, :2] + points[:, 2:], colours)
    piece.faces += [(first, first + 1, first + 2), (first, first + 2, first + 3)]


EARTH, NIGHT = (0.30, 0.35, 1.0), (0.0, 0.0, 0.0)


def ring_of_blocks(piece, rng, half, within, top, bottom):
    """One of the two outer steps: stones round all four sides, the corners laid by turns the one way and the other."""
    deep = half - within
    # THE EARTH IN THE JOINTS, and under it nothing.
    broken = half == BLOCKS[0][0]
    for sx, sy, across in ((0, -1, 0), (1, 0, 1), (0, 1, 0), (-1, 0, 1)):
        a, b, low = half - 3, within - 4, top - 9
        # NOT WHERE THE CORNER IS BROKEN OFF.
        end = 128 if broken else a
        if across:
            flat = [(sx * b, -end if sx > 0 else -a), (sx * a, -end if sx > 0 else -a), (sx * a, a), (sx * b, a)]
        else:
            flat = [(-a, sy * a), (end if sy < 0 else a, sy * a), (end if sy < 0 else a, sy * b), (-a, sy * b)]
        if (sx or sy) < 0 and across or sy > 0:
            flat = flat[::-1]
        quad(piece, [(*p, low) for p in flat], (0, 0, 1), [EARTH] * 4)
    for side in range(4):
        # FROM ONE CORNER to the inner edge of the next, so that every corner has one stone.
        cuts = lengths(rng, half + within, 58, 80) - half
        for s, t in zip(cuts[:-1], cuts[1:], strict=True):
            inward = within - rng.uniform(1, 5)
            box = {0: (s, t, -half, -inward), 1: (inward, half, s, t), 2: (-t, -s, inward, half), 3: (-half, -inward, -t, -s)}[side]
            sunk = rng.uniform(0, 1.0) + (rng.random() < 0.12) * rng.uniform(1.5, 3)
            if broken and side < 2 and box[1] > BROKEN[0][0] and box[2] < BROKEN[1][1]:
                corners, rough = left_of_the_break(np.array((box[0] + 0.8, box[1] - 0.8, box[2] + 0.8, box[3] - 0.8)))
                cut_stone(piece, rng, corners, top - sunk, bottom, chips=0.2, rough=rough)
                continue
            block(piece, rng, *box, top - sunk, bottom, worn=WORN if side == 0 else 0.0, cracked=0.16)
    return deep


def left_of_the_break(box):
    """What is left of a stone after the corner broke off, and which of its sides is the break."""
    x0, x1, y0, y1 = box
    out, rough, (p, q) = [], (), BROKEN
    corners = np.array([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    far = (corners - p) @ np.array((p[1] - q[1], q[0] - p[0]))
    for k in range(4):
        n = (k + 1) % 4
        if far[k] > 0:
            out.append(corners[k])
        if (far[k] > 0) != (far[n] > 0):
            out.append(corners[k] + (corners[n] - corners[k]) * far[k] / (far[k] - far[n]))
            if far[k] > 0:
                rough = (len(out) - 1,)
    return np.array(out), rough


def rim(piece, rng):
    """The low wall round the opening on three sides: narrow stones on the third block's edge."""
    half, top, bottom = BLOCKS[2][0], BLOCKS[2][1], BLOCKS[1][1] - 4
    # UNDER ITS STONES, where one has sunk.
    quad(piece, [(-half, -half, bottom + 1), (-WIDE - 2, -half, bottom + 1), (-WIDE - 2, half, bottom + 1), (-half, half, bottom + 1)], (0, 0, 1), [EARTH] * 4)
    for sign in (-1, 1):
        cuts = lengths(rng, half + BACK, 46, 66) - half
        for s, t in zip(cuts[:-1], cuts[1:], strict=True):
            box = (WIDE - 1, half) if sign > 0 else (-half, -WIDE + 1)
            if sign < 0 and s == cuts[1]:
                # THE ONE THAT HAS SUNK, tilted and slid over the opening: against the dark it is seen from far off.
                middle, turned = np.array(((box[0] + box[1]) / 2, (s + t) / 2)), np.radians(-19)
                corners = np.array([(box[0] + 9, s + 4), (box[1] + 15, s + 4), (box[1] + 15, t - 6), (box[0] + 9, t - 6)]) - middle
                corners = corners @ np.array(((np.cos(turned), np.sin(turned)), (-np.sin(turned), np.cos(turned)))) + middle
                cut_stone(piece, rng, corners, top - 9, bottom, chips=0.6, tilt=(-0.34, 0.14))
                continue
            block(piece, rng, *box, s, t, top - rng.uniform(0, 1.4), bottom, worn=0.0, chips=0.5)
    cuts = lengths(rng, 2 * half, 52, 70) - half
    for s, t in zip(cuts[:-1], cuts[1:], strict=True):
        block(piece, rng, s, t, BACK, half, top - rng.uniform(0, 1.2), bottom, worn=0.0, chips=0.5)


def flight(piece, rng):
    y, z = FRONT, BLOCKS[1][1]
    for k, (long, down) in enumerate(TREADS):
        z -= down
        _, wide = inside(y + long / 2)
        reach = LIGHT[k]
        # A TREAD LIES UNDER THE ONE BEFORE IT, so no gap opens between them; it is lighter at its own edge, which the light reaches first.
        cuts = (-wide - 4, *sorted(rng.uniform(-0.45, 0.45, 1 if k % 2 else 2) * wide), wide + 4) if reach > 0.05 else (-wide - 4, wide + 4)
        if len(cuts) == 4 and cuts[2] - cuts[1] < 24:
            cuts = (cuts[0], cuts[1], cuts[3])
        after = LIGHT[k + 1] if k + 1 < len(LIGHT) else 0.0

        def light(p, start=y, long=long, reach=reach, after=after):
            along = np.clip((p[:, 1] - start) / long, 0, 1)
            _, half = inside(p[:, 1])
            return (reach + (after - reach) * 0.55 * along) * np.clip(1.15 - 0.45 * np.abs(p[:, 0]) / half, 0, 1)

        for s, t in zip(cuts[:-1], cuts[1:], strict=True):
            block(piece, rng, s, t, y - (4 if k else 0), y + long + 0.6, z - rng.uniform(0, 0.8), max(z - 9, 0.2), light, soft=0.9, chips=0.45, lean=0.006, worn=WORN_DOWN)
        # BLACK BEHIND THE JOINTS: under them lies the dungeon's floor, which would be seen as pale dots.
        quad(piece, [(-wide - 6, y - 5, max(z - 9.6, 0.3)), (wide + 6, y - 5, max(z - 9.6, 0.3)), (wide + 6, y + long + 1, max(z - 9.6, 0.3)), (-wide - 6, y + long + 1, max(z - 9.6, 0.3))], (0, 0, 1), [NIGHT] * 4)
        y += long
    # THE END IS BLACK: no stone is seen there.
    wide = WIDE + 4
    quad(piece, [(-wide, y - 6, 1), (wide, y - 6, 1), (wide, BACK + 3, 1), (-wide, BACK + 3, 1)], (0, 0, 1), [NIGHT] * 4)


def walls(piece, rng):
    """The opening's own sides under the rim: two courses, narrower and darker with every tread. Each stone stands out from its joints by 1.5 cm."""
    tops = BLOCKS[2][1] - 5
    ends = np.cumsum([0] + [long for long, _ in TREADS]) + FRONT
    downs = BLOCKS[1][1] - np.cumsum([down for _, down in TREADS])

    def floor(y):
        return np.interp(y, (ends[:-1] + ends[1:]) / 2, downs) - 6

    def dark(y, z):
        lit = np.interp(y, (ends[:-1] + ends[1:]) / 2, LIGHT)
        return np.clip(lit + 0.40 * np.clip((np.asarray(z) - 34) / 26, 0, 1) * (1 - inside(y)[0] * 0.8), 0, 1)

    def stone(corners, way, tone, shift):
        """`corners` round the face, seen from the open side."""
        corners, way = np.array(corners, float), np.asarray(way, float)
        middle = corners.mean(0)
        raised = corners + (middle - corners) / np.linalg.norm(middle - corners, axis=1, keepdims=True) * 1.7 * np.sqrt(2) + way * 1.5
        raised += rng.uniform(-0.4, 0.4, (4, 1)) * way
        across = np.abs(way[:2]).argmin()
        colour = lambda p, much: np.c_[np.full(len(p), tone * (0.6 + 0.4 * much)), much * dark(p[:, 1], p[:, 2]), 0.2 * dark(p[:, 1], p[:, 2])]  # noqa: E731
        first = piece.ring(corners, way + (corners - middle) / np.linalg.norm(corners - middle, axis=1, keepdims=True), shift + corners[:, (across, 2)], colour(corners, 0.45))
        second = piece.ring(raised, [way] * 4, shift + raised[:, (across, 2)], colour(raised, 1.0))
        for a in range(4):
            b = (a + 1) % 4
            piece.faces += [(first + a, first + b, second + b), (first + a, second + b, second + a)]
        piece.faces += [(second, second + 1, second + 2), (second, second + 2, second + 3)]

    def at(sign, y, share):
        """On a side wall: `share` of the way from the tread up to the rim. It leans in: down there the opening is narrower."""
        low = max(float(floor(y)), 0.5)
        z = low + (tops - low) * share
        _, narrow = inside(y)
        return (sign * (narrow + (WIDE + 1 - narrow) * share ** 0.8), y, z)

    for sign in (-1, 1):
        for low, up in ((0.0, 0.52), (0.52, 1.0)):
            cuts = lengths(rng, BACK - FRONT + 4, 30, 44) + FRONT - 2
            for s, t in zip(cuts[:-1], cuts[1:], strict=True):
                face = [at(sign, s, low), at(sign, t, low), at(sign, t, up), at(sign, s, up)]
                stone(face if sign < 0 else face[::-1], (-sign, 0, 0.15), 0.5 * rng.uniform(0.8, 1.15), rng.uniform(0, PICTURE_CM, 2))
    # THE FAR SIDE, seen from the front: only its highest course still has light on it.
    for low, up in ((0.5, 30.0), (30.0, tops)):
        cuts = lengths(rng, 2 * WIDE + 2, 44, 62) - WIDE - 1
        for s, t in zip(cuts[:-1], cuts[1:], strict=True):
            stone([(s, BACK, low), (t, BACK, low), (t, BACK, up), (s, BACK, up)], (0, -1, 0.1), 0.5 * rng.uniform(0.8, 1.15), rng.uniform(0, PICTURE_CM, 2))


def rubble(piece, rng):
    """Some broken bits on the steps, none where people walk."""
    for _ in range(13):
        a, far = rng.uniform(0, 2 * np.pi), rng.uniform(112, 142) if rng.random() < 0.5 else rng.uniform(160, 192)
        way = np.array((np.cos(a), np.sin(a)))
        spot = way / np.abs(way).max() * far
        if abs(spot[0]) < 60 and spot[1] < 0:
            continue
        before = len(piece.at)
        pebble(piece, rng, spot, rng.uniform(4, 10))
        up = BLOCKS[1][1] if far < 150 else BLOCKS[0][1]
        piece.at[before:] = [(x, y, z + up - 1.2) for x, y, z in piece.at[before:]]


def broken_off(piece, rng):
    """What broke off the corner lies before it."""
    for x, y, long, wide, high, turned in ((177, -182, 34, 24, 12.5, 24), (199, -160, 19, 14, 8, 70), (153, -199, 16, 12, 7, -15)):
        turned = np.radians(turned)
        corners = np.array([(-long, -wide * 0.8), (long * 0.9, -wide), (long, wide * 0.6), (-long * 0.6, wide)]) / 2
        corners = corners @ np.array(((np.cos(turned), np.sin(turned)), (-np.sin(turned), np.cos(turned)))) + (x, y)
        cut_stone(piece, rng, corners, high, -3.0, soft=1.4, chips=0.3, tilt=rng.uniform(-0.16, 0.16, 2))
    for x, y, size in ((192, -186, 9), (165, -200, 8), (203, -174, 7), (150, -186, 6)):
        pebble(piece, rng, np.array((x, y)), size)


def stairs(seed=17):
    rng = np.random.default_rng(seed)
    piece = Piece()
    ring_of_blocks(piece, rng, BLOCKS[0][0], BLOCKS[1][0], BLOCKS[0][1], -3.0)
    ring_of_blocks(piece, rng, BLOCKS[1][0], BLOCKS[2][0], BLOCKS[1][1], BLOCKS[0][1] - 5)
    rim(piece, rng)
    flight(piece, rng)
    walls(piece, rng)
    rubble(piece, rng)
    broken_off(piece, rng)
    return piece


def model(piece, name="SM_Dungeon_stairs"):
    """Its Blender mesh, as `dungeon_wall_tops.export` makes those of the wall tops."""
    import bpy

    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(piece.at, [], piece.faces)
    if len(mesh.polygons) != len(piece.faces) or mesh.validate():
        raise RuntimeError(f"{name}: Blender dropped or changed a face")
    which = np.empty(len(mesh.loops), int)
    mesh.loops.foreach_get("vertex_index", which)
    mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", np.array(piece.place, np.float32)[which].ravel())
    colour = mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
    colour.data.foreach_set("color", np.c_[np.array(piece.colour), np.ones(len(piece.colour))][which].astype(np.float32).ravel())
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    mesh.normals_split_custom_set_from_vertices(piece.way)
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def export(folder):
    """`stairs.fbx`, and the grate of `stairs_grate.py` as `stairs_grate.fbx`."""
    import bpy
    import object_models
    import stairs_grate

    folder.mkdir(parents=True, exist_ok=True)
    for name, make in (("stairs", lambda: model(stairs())), ("stairs_grate", lambda: object_models.built("SM_Dungeon_stairs_grate", stairs_grate.grate(), None))):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        thing = make()
        thing.data.materials.clear()
        thing.data.materials.append(bpy.data.materials.new(name))
        bpy.ops.object.select_all(action="DESELECT")
        thing.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="FACE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        print("STAIRS file", name, "triangles", sum(len(face.vertices) - 2 for face in thing.data.polygons), "size", tuple(round(one, 1) for one in thing.dimensions))


if __name__ == "__main__" and "--" in sys.argv:
    export(pathlib.Path(sys.argv[sys.argv.index("--") + 1]))
elif __name__ == "__main__":
    made = stairs()
    at = np.array(made.at)
    print("STAIRS triangles", len(made.faces), "from", at.min(0).round(1), "to", at.max(0).round(1))
