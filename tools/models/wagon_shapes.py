"""The supply wagon of War's dungeon modifier Supply Lines, as numbers only: no Blender in here.

It is built from the pieces in `wagon_parts.py` in the pictures of `wagon_surfaces.py`; its canvas and its sacks are simulated cloth (`wagon_cloth.py`) with
pictures of their own. Lengths are centimetres, z is up, the wagon drives toward +x and its zero lies on the floor in the middle of the bed.

THREE STATES. `whole`: covered, loaded, four sound wheels. `damaged`: it still drives, but it leans on a wheel that has lost a third of its rim,
the canvas is torn off its hoops and the load hangs over the side. `broken`: in two halves, seven large pieces that stay where they fell.
THE WHEELS ARE PARTS OF THEIR OWN: each turns about its own zero, round the axis y. A state says where each of its parts stands.
"""

from __future__ import annotations

import functools

import numpy as np
from wagon_cloth import BACK, FLOOR, FOOT, FOOT_UP, FRONT, HALF, HOOPS, ROUND, cord_holes, fallen, hoop_line, light, outward, rag, rope_ways, smooth_looks, spot
from wagon_parts import AHEAD, LEFT, UP, Stack, wheel
from war_parts import turn, unit

NOWHERE = (0.0, 0.0, 0.0)
#: The axles: how far ahead, and how large their wheels are. A wheel's middle runs `TRACK` beside the wagon's.
AXLES = {"back": (-84.0, 52.0), "front": (80.0, 45.0)}
TRACK = 78.0
#: How many triangles a state may have, all its parts together: one wagon in a dungeon, and the player walks beside it the whole way.
MOST = 25000


# the bed ---------------------------------------------------------------------------------------------------------------------


def post_y(z):
    """The middle of the posts at the side boards, which lean outward."""
    return FOOT + 0.16 * (z - FOOT_UP)


def board_y(z):
    return HALF + 1 + 0.16 * (z - 78)


def hoop(p, x, start=0.0, end=1.0, count=22):
    """A hoop of split ash, or what is left of it between two shares of its way."""
    line = hoop_line(x, 120)[int(start * 119) : int(end * 119) + 1]
    p.sides(FOOT, 0)
    line = line[np.linspace(0, len(line) - 1, max(4, round(count * (end - start)))).astype(int)]
    ahead = unit(np.gradient(line, axis=0))
    side = outward(line)
    section = np.array(((0.8, 1), (1, 0.4), (1, -1), (-1, -1), (-1, 0.4), (-0.8, 1)))
    rings = line[:, None] + (section[:, :1] * 2.5) * AHEAD + (section[:, 1] * 1.15)[None, :, None] * side[:, None] + p.rng.uniform(-0.07, 0.07, (len(line), 6, 3))
    for k, sign, whole_ in ((0, -1, start == 0), (-1, 1, end == 1)):
        if not whole_:
            rings[k] += sign * ahead[k] * p.rng.permutation((-6, -2, 2, 5, 9, 4))[:, None]
    p.loft(rings, "oak", "oak", own_sides=True, wear=(0.6, 0, 0, 0, 0.6, 0))


def bed(p, back=BACK, front=FRONT, torn=(0.0, 0.0), sides=("whole", "whole"), hoops=(1, 1, 1, 1), tail=True):
    """The two long beams, the floor, the side boards with their posts, and the hoops, between two places along the wagon.

    `torn`: how far the splinters of a broken end reach. `sides`, right and left: "whole", or "open" where the upper board has been struck off."""
    rng, here = p.rng, lambda x: back - 1 <= x <= front + 1
    for y in (-33, 33):
        p.beam([(back - 2, y, 66), (front + 3, y, 66)], 10, 13, cut=1.2, every=140, rough=0.2, chips=0.3)
    for k in range(5):
        y, wide = (k - 2) * 2 * HALF / 5, 2 * HALF / 5
        ends = [t * rng.uniform(0.5, 1.4) for t in torn]
        # SOME ARE ONLY CRACKED, from the break far back along the grain.
        make = p.split_board if any(torn) and k in (1, 4) else p.board
        if any(torn) and k == 4:
            ends = [0.0, 0.0]
        turned = make == p.split_board and torn[0] > 0
        ways = [(back + rng.uniform(-5, 3) + (torn[0] > 0) * rng.uniform(-13, 16), y, FLOOR - 2), (front + rng.uniform(-3, 5) + (torn[1] > 0) * rng.uniform(-16, 13), y, FLOOR - 2)]
        # A SPLIT runs from its second end.
        make(*(ways[::-1] if turned else ways), wide - rng.uniform(0.5, 1.5), 3.6, torn=ends[::-1] if turned else ends)
        if tail or torn[0]:
            for x in (-124, -46):
                if here(x) and not (tail and x == -46):
                    p.nails((x, y, FLOOR - 0.1), UP, LEFT, wide * 0.6, 1.0)
    for x in (-124, -46, 32, 110):
        if here(x):
            p.board((x, -HALF - 3, 70.5), (x, HALF + 3, 70.5), 8, 5.5, uneven=1.2)
    for sign, state in zip((-1, 1), sides, strict=True):
        out = unit(LEFT * sign + UP * -0.16)
        for row, (low, high) in enumerate(((78.5, 97), (98.4, 116))):
            a, b, ends = back + rng.uniform(-4, 2), front + rng.uniform(-2, 4), list(torn)
            if row == 1 and state == "open":
                a, ends[0] = back + 0.62 * (front - back), 15.0
            z = (low + high) / 2
            ways = (a, sign * board_y(z), z), (b, sign * board_y(z), z + rng.uniform(-0.9, 0.9))
            if row == 1 and sign == -1 and state == "whole" and not any(torn):
                # THIS ONE HAS SPLIT from its rear end, as dry oak does along its nails.
                p.split_board(ways[1], ways[0], high - low, 2.6, out, 0.52, 3.2)
            else:
                p.board(*ways, high - low - rng.uniform(0, 0.8), 2.6, out, ends, 0.8, 3, "oak" if row else "mud", uneven=1.1)
        for k, x in enumerate(HOOPS):
            if not here(x):
                continue
            top = FOOT_UP + rng.uniform(0, 2) if state == "whole" or k > 1 else rng.uniform(96, 104)
            p.board((x, sign * post_y(66), 66), (x + rng.uniform(-0.8, 0.8), sign * post_y(top), top), 7.5, 4.4, out, uneven=0.8)
            for z in (87, 107)[: 2 if top > 108 else 1]:
                p.nails((x, sign * (post_y(z) + 2.25), z), out, AHEAD, 3.8, 1.0)
    for x, whole_ in zip(HOOPS, hoops, strict=True):
        if here(x) and whole_:
            start, end = (0.0, 1.0) if whole_ == 1 else whole_
            # UNDER THE CANVAS a hoop needs fewer bends.
            hoop(p, x, start, end, 12 if tail and x in HOOPS[1:3] else 22)
    # THE FRONT BOARDS stand; the tail board hangs down on two ropes and serves as a table.
    if front == FRONT:
        for z, high in ((88, 18.5), (107.6, 18)):
            p.board((FRONT - 1, -HALF - 1, z), (FRONT - 1, HALF + 1, z + rng.uniform(-1, 1)), high, 2.8, AHEAD, rows=3, uneven=1.0)
        for y in (-38, 38):
            p.board((FRONT + 1.6, y, 80), (FRONT + 1.6, y + rng.uniform(-1, 1), 115), 6.5, 2.4, AHEAD)
            for z in (87, 108):
                p.nails((FRONT + 2.9, y, z), AHEAD, LEFT, 3.4, 0.9)
    if tail and back == BACK:
        away = unit((-0.9, 0, 0.42))
        for k, out in enumerate((10, 26)):
            z = FLOOR - 4 - out * 0.9
            p.board((BACK - 4 - out * 0.42, -HALF + 1, z), (BACK - 4 - out * 0.42, HALF - 3, z + rng.uniform(-1.5, 1.5)), 15.5, 2.6, away, (0, 7.0 * k), rows=3, uneven=1.2)
        for y in (-34, 30):
            at = np.array((BACK - 4 - 18 * 0.42, y, FLOOR - 4 - 18 * 0.9))
            down = np.cross(LEFT, away)
            p.board(at - down * 16 - away * 1.9, at + down * 16 - away * 1.9, 6, 2.2, away)
            for s in (-8.5, 8.5):
                p.nails(at + down * s + away * 1.3, away, LEFT, 3.2, 0.9)
        for sign in (-1, 1):
            p.rope([(BACK + 4, sign * (HALF + 6), 108), (BACK - 6, sign * (HALF + 2), 82), (BACK - 15, sign * (HALF - 5), 54)], 1.1, 6, count=7)
            p.turned((BACK - 15.4, sign * (HALF - 5), 53), (-0.9, 0, 0.42), [(0, 1.6), (1.6, 2.3), (3.2, 1.4)], "rope", 7, 0.08)


def running_gear(p, front=True, back=True):
    """The axles under the bed, the blocks between, and iron straps round them."""
    for name, wanted in (("front", front), ("back", back)):
        if not wanted:
            continue
        x, radius = AXLES[name]
        p.beam([(x, -TRACK + 11.5, radius), (x, TRACK - 11.5, radius)], 11, 11, surface="mud", cut=1.4, every=160, rough=0.2, chips=0.3)
        p.board((x, -46, 58.5), (x, 46, 58.5), 13, max(5.0, 60 - radius), uneven=1.2)
        for y in (-33, 33):
            p.band((x, y, 60), LEFT, 14, 19, 5, 0.7, nailed=(2, 3) if y < 0 else ())
        for sign in (-1, 1):
            p.board((x, sign * 38, radius + 3), (x + (38 if name == "back" else -38), sign * 33, 62), 5, 4.5, LEFT, bow=0)


def drawbar(p):
    """A short pole between two braces, with an iron ring at its tip: two soldiers pull at it on ropes (`drawn_ropes`)."""
    x, z = AXLES["front"]
    p.beam([(x - 8, 0, z + 6), (178, 2, 62)], (10, 7.5), (10, 7.5), cut=1.3, every=75, rough=0.2, chips=0.3)
    for sign in (-1, 1):
        p.board((x - 4, sign * 34, z + 6), (142, sign * 6, 57), 7, 6, uneven=0.5)
    for at, wide in ((139, 9.2), (172, 8)):
        p.band((at, 2 * (at - 72) / 106, z + 6 + (at - 72) * 0.105), (1, 0, 0.12), wide, wide, 4.5, 0.6, nailed=(0, 1, 2))
    many = p.sides(7.4)
    a = np.arange(many) / many * 2 * np.pi
    p.rope(np.column_stack((184 + 6.4 * np.cos(a), 2 + 1.8 * np.sin(a), 62 + 6.0 * np.sin(a))), 1.4, 6, surface="iron", closed=True)


#: Where the two ropes are tied to the drawbar.
RING = np.array((189.0, 2.0, 60.0))
#: While it drives, the game draws a rope of its own from there to a shoulder of each who pulls, right and left: so long and so thick as it is made, and
#: about where that shoulder is. 3.2 cm were not seen from the game's camera behind the men.
ROPE_LONG, ROPE_HALF_THICK = 120.0, 2.3
SHOULDERS = {"right": (290.0, -45.0, 138.0), "left": (301.0, 48.0, 138.0)}
#: Where the loops of the ropes lie that were dropped on the floor.
HANDS = ((221.0, -36.0, 92.0), (232.0, 39.0, 90.0))


def drawn_ropes(at=lambda p: p):
    """The two ropes they pull on, each a part of its own, straight along x from its knot at the ring: the game turns it to a shoulder and stretches it."""
    made = {}
    for k, (side, shoulder) in enumerate(SHOULDERS.items()):
        p = Stack(713 + k)
        p.rope([(0, 0, 0), (ROPE_LONG, 0, 0)], ROPE_HALF_THICK, 9, every=6, soft=0.02)
        # THE KNOT: three turns round the rope, and beyond it the ring.
        p.coil((-2.0, 0, 0), (1.0, 0, 0), 7.0, ROPE_HALF_THICK + 0.6, 3, 1.5, 7, 9)
        tied = at((RING + (0, (k - 0.5) * 5, 0))[None])[0]
        way = unit(np.array(shoulder) - tied)
        made[f"rope_{side}"] = (p, tuple(tied), (0.0, -np.degrees(np.arcsin(way[2])), np.degrees(np.arctan2(way[1], way[0]))))
    return made


def ropes(p):
    """The two ropes of the destroyed wagon, dropped on the floor: each at its end laid back to a loop that goes over the shoulder, bound with cord."""
    for k, hand in enumerate(HANDS):
        hand = np.array(hand) * (0.98, 1.1, 0) + (0, 0, 1.9)
        start = np.array((189.0, 2, 4))
        out = unit((0.8, 0.6 - k, 0))
        across = unit(np.cross(UP, out))
        mid = (start + hand) / 2 + (0, 9 - 14 * k, 0)
        # THE LOOP: a drop, narrow where it is bound and wide where the shoulder goes through.
        a = np.linspace(0.0, 1.0, 13)[1:-1]
        loop = [hand + out * (31 * np.sin(np.pi * s) ** 0.8 + 3) + across * (-10.5 * np.sin(2 * np.pi * s) * (0.55 + 0.45 * np.sin(np.pi * s)) - 1.5 + 3 * s) for s in a]
        back = hand - out * 5 + across * 1.9
        bound = hand - out * 6 - across * 1.4
        p.rope([start + out * 1.5, mid, bound - out * 14 + across * 0.5, bound], 1.6, 7, every=8, soft=0.02)
        p.rope([bound, hand - across * 1.5, *loop, hand + across * 1.6, back, hand - out * 11 + across * 2.0], 1.6, 8, every=2.4, soft=0.02)
        # ITS END is tied off with thin cord, and beyond the cord the strands stand apart.
        end, away = hand - out * 11 + across * 2.0, unit(across * 0.35 - out)
        p.turned(end - away * 0.5, away, [(0, 1.7), (0.3, 2.0), (1.5, 2.0), (1.8, 1.7), (4.0, 2.3), (6.0, 2.9), (6.2, 1.0)], "strand", 8, 0.08)
        p.seized(hand - out * 7, hand - out * 1.5, across, 0.42, 6, (3.3, 1.95))


# the canvas and the sacks ------------------------------------------------------------------------------------------------------


def spread(p, name, lies, corners, cells, closed=False, thick=0.45, frayed=(), sway=None, wrap=0.0):
    """A light cloth becomes faces: its places in the picture, its thickness along every edge, and loose threads where it was torn."""
    rows, columns = corners.shape[:2]
    spots = np.clip(spot(name, lies), 0, 1)
    if closed:
        spots = np.concatenate((spots, spot(name, lies[:, :1] + (wrap, 0))), 1)
    look = smooth_looks(corners, closed, cells)
    index = -np.ones((rows, columns), int)
    faces, places, used, edges = [], [], [], {}
    for i in range(rows - 1):
        for j in range(columns if closed else columns - 1):
            if cells[i, j]:
                continue
            k = (j + 1) % columns
            four, wear = [(i, j), (i, k), (i + 1, k), (i + 1, j)], [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
            for c in four:
                if index[c] < 0:
                    index[c] = len(used)
                    used.append(c)
            faces.append(tuple(index[c] for c in four))
            places.append(np.array([spots[c] for c in wear]))
            for n in range(4):
                a, b = four[n], four[(n + 1) % 4]
                if (b, a) in edges:
                    del edges[(b, a)]
                else:
                    edges[(a, b)] = (spots[wear[n]], spots[wear[(n + 1) % 4]])
    at = tuple(np.array(used).T)
    out = look[at]
    held = np.zeros(len(used)) if sway is None else sway[at]
    shade = np.full(len(used), 0.55)
    p.add(corners[at], faces, places, held, shade=shade)
    p.looks.append(out)
    if closed:
        return
    # ITS EDGE is as thick as a hem: a narrow band that turns inward.
    lines = list(edges.items())
    band, wears = [], []
    for k, (_, (u, v)) in enumerate(lines):
        band.append((4 * k, 4 * k + 1, 4 * k + 2, 4 * k + 3))
        wears.append(np.array((u, v, v, u)))
    p.add(np.array([(corners[b], corners[a], corners[a] - look[a] * thick, corners[b] - look[b] * thick) for (a, b), _ in lines]).reshape(-1, 3), band, [w[[1, 0, 3, 2]] for w in wears],
          None if sway is None else np.array([(sway[b], sway[a], sway[a], sway[b]) for (a, b), _ in lines]).ravel(), shade=np.full(4 * len(lines), 0.35))
    along = np.array([unit(np.cross(corners[b] - corners[a], look[a])) for (a, b), _ in lines])
    p.looks.append(np.repeat(along, 4, 0))
    # LOOSE THREADS hang out of what was torn or burnt, and not out of a hem.
    rng, loose, spun = p.rng, [], []
    for (a, b), (u, _) in lines:
        if not any(test(lies[a]) for test in frayed):
            continue
        for _ in range(rng.integers(0, 4)):
            foot = corners[a] + (corners[b] - corners[a]) * rng.uniform(0, 1)
            away = unit(np.cross(corners[b] - corners[a], look[a]) + rng.normal(0, 0.45, 3)) + (0, 0, -0.35)
            long, wide = rng.uniform(1.2, 5.5), unit(corners[b] - corners[a]) * 0.13
            loose += [foot - wide, foot + wide, foot + away * long]
            spun.append(np.array((u, u + 0.002, u + (0, 0.004))))
    if loose:
        p.add(loose, [(3 * k, 3 * k + 1, 3 * k + 2) for k in range(len(spun))], spun, shade=np.full(len(loose), 0.7))
        p.looks.append(np.tile(UP, (len(loose), 1)))


@functools.cache
def canvas_on():
    return light("canvas")


def cover(p):
    lies, corners, cells = canvas_on()
    from wagon_cloth import HOLE, LONG, WIDE

    near_hole = lambda c: np.hypot(c[0] - HOLE[0], c[1] - HOLE[1]) < 2 * HOLE[2]  # noqa: E731
    behind = lambda c: c[1] > 0.55 * LONG and 6 < c[0] < WIDE - 6  # noqa: E731
    sway = np.clip((-50 - corners[..., 0]) / 40, 0, 1)
    spread(p, "canvas", lies, corners, cells, frayed=(near_hole, behind), sway=sway)


def sack_on(p, number, how=lambda corners: corners):
    """A sack as it was filled and laid down (`wagon_cloth.sack`), moved by `how`."""
    lies, corners, cells = light(f"sack{number}")
    corners = np.asarray(how(corners.reshape(-1, 3)), float).reshape(corners.shape)
    spread(p, f"sack{number}", lies, corners, cells, closed=True, wrap=ROUND)


def tied(p, number, how=lambda corners: corners, ends=True):
    """The cord round a sack's neck, three turns and two loose ends."""
    from wagon_cloth import SACK_EVERY, TIED

    _, corners, _ = light(f"sack{number}")
    corners = np.asarray(how(corners.reshape(-1, 3)), float).reshape(corners.shape)
    neck, before = corners[TIED // SACK_EVERY].mean(0), corners[TIED // SACK_EVERY - 1].mean(0)
    along = unit(neck - before)
    wide = max(1.6, np.linalg.norm(corners[TIED // SACK_EVERY] - neck, axis=1).max() * 0.86)
    p.coil(neck - along * 1.0, along, 1.6, wide, 1.6, 0.6, 4, 7)
    side = unit(np.cross(along, UP))
    for sign in (-1, 1) if ends else ():
        foot = neck + side * wide * 0.6 * sign + UP * wide * 0.8
        p.rope([foot, foot + side * 3 * sign + UP * 1.0, foot + side * 5.5 * sign - UP * 2.5 + along * 2], 0.5, 5, count=4)


def lashings(p):
    """The cord that laces the canvas to the side boards, through the holes in its hem and round a peg below each; and the two ropes over the top."""
    from wagon_cloth import COLUMNS, ROWS, canvas

    lies, fine, _ = canvas()
    for sign, holes in zip((-1, 1), cord_holes(), strict=True):
        way = []
        for s, t in holes:
            i, j = divmod(int(np.argmin(((lies - (s, t)) ** 2).sum(-1))), COLUMNS)
            assert 0 <= i < ROWS
            at = fine[i, j]
            peg = np.array((at[0] - 9.0, sign * (board_y(88) + 2.6), 88 + p.rng.uniform(-1.5, 1.5)))
            way += [at + (0.7, sign * 0.7, 0.4), at + (-0.8, sign * 0.9, -0.4), peg + (1.2, 0, -0.8), peg + (-1.2, 0, -0.8)]
            p.turned(peg - (0, sign * 2.6, 0), (0, sign, 0.25), [(0, 0.95), (3.4, 0.8)], "oak", 5, 0.04)
        p.rope(np.array(way[:-2]), 0.62, 4, count=3 * len(holes))
    for way, outs in rope_ways():
        p.rope(way[2:-2] + outs[2:-2] * 1.0, 1.15, 6, count=21)
        for end, sign in ((2, -1), (-3, 1)):
            foot = np.array((way[end][0], sign * (board_y(90) + 3.0), 90.0))
            p.rope([way[end] + outs[end] * 1.0, (way[end] + foot) / 2 + (0, sign * 1.2, 0), foot], 1.15, 6, count=4)
            p.turned(foot - (0, 0, 2.2), (0.1, 0, 1), [(0, 1.4), (1.5, 2.3), (3.4, 2.2), (4.8, 1.3)], "rope", 7, 0.1)


# the load, and what soldiers hang on it ---------------------------------------------------------------------------------------


def load(p, cloth):
    """What the soldiers wait for: barrels at the back where the canvas is torn, a crate, and sacks right to the front."""
    p.barrel((-109, 27, FLOOR), (0.02, 0.03, 1), 58, 22, hoops=(0.31, 0.90))
    p.barrel((-105, -24, FLOOR), (-0.04, -0.02, 1), 52, 20, hoops=(0.31, 0.90))
    p.crate((-57, 22, FLOOR + 20), (46, 50, 40), 0)
    for k in range(3):
        sack_on(cloth, k)
        if k < 2:  # the neck of the third lies in the dark, under the canvas
            tied(p, k, ends=k == 0)


def war_things(p, lost=False):
    """What a road through a war leaves on a wagon: a shield tied to each side, a board nailed over a hole, mud, soot.

    `lost`: one shield hangs by a corner."""
    p.shield((-9, -HALF - 21, 84), (0.05, -1, 0.10) if not lost else (0.25, -1, -0.12), 31, 20, dented=0.05)
    p.shield((2, HALF + 21, 86), (0, 1, 0.10), 31, 70, "leather")
    for x, sign in ((-9, -1), (2, 1)):
        p.rope([(x - 11, sign * (HALF + 9), 97), (x, sign * (HALF + 17), 113), (x + 9, sign * (HALF + 9), 98)], 0.7, 5, count=7)
    # A BOARD over a hole, put on in a hurry: aslant, two nails at each end.
    a, b, out = np.array((-111, -board_y(82) - 2.4, 82)), np.array((-57, -board_y(107) - 2.6, 107)), unit((0, -1, 0.16))
    p.board(a, b, 12, 2.0, out, (5, 0), 0.3, 2)
    for at in (a + (b - a) * 0.14, a + (b - a) * 0.93):
        p.nails(at + out * 1.0, out, np.cross(out, b - a), 7, 1.05)
    for x, y, z, size in ((-84, -58, 45, 7),):
        p.clod((x, y, z), size, "mud")


SOOT = (((112, -50, 118), 58), ((-40, 58, 112), 40), ((-136, 20, 90), 36))
#: Where iron on the wagon is rubbed bright: the ring at the drawbar's tip, the shields' bosses.
RUBBED = (((186, 2, 62), 12), ((-9, -80, 85), 14), ((2, 80, 87), 14))


def wheels_of(state_seed, places, broken=()):
    parts = {}
    for k, name in enumerate(("back_right", "back_left", "front_right", "front_left")):
        x, radius = AXLES[name.split("_")[0]]
        middle = np.array((x, TRACK * (1 if name.endswith("left") else -1), radius))
        at, tilt = places(middle)
        made = wheel(state_seed + k, radius, name in broken, patched=PATCHED.get(name))
        if name.endswith("right"):
            # THE AXLE'S END looks outward.
            made.lay(0, UP, 180)
        parts[f"wheel_{name}" + ("_broken" if name in broken else "")] = (made, at, tilt)
    return parts


#: Which spoke of which wheel is a branch.
PATCHED = {"front_right": 2, "back_left": 6}


def whole():
    body, cloth = Stack(711), Stack(712)
    bed(body)
    running_gear(body)
    drawbar(body)
    load(body, cloth)
    war_things(body)
    sacks = len(cloth.faces)
    cover(cloth)
    cloth.drop_unseen(body, until=sacks)
    lashings(body)
    body.dirty(soot=SOOT, least=0.1)
    body.rubbed(*RUBBED)
    body.drop_unseen(cloth)
    return {"body": (body, NOWHERE, NOWHERE), **drawn_ropes(), "cloth": (cloth, NOWHERE, NOWHERE), **wheels_of(720, lambda at: (at, NOWHERE))}


#: The damaged wagon has tipped over the line between its front right and its back left wheel, onto what is left of the wheel at its right behind:
#: so many degrees. The wheel at its left before hangs in the air.
LEAN = 6.4


def leaning(points):
    """Where a point of the sound wagon lies once it has tipped."""
    before, behind = np.array((AXLES["front"][0], -TRACK, 0.0)), np.array((AXLES["back"][0], TRACK, 0.0))
    return turn(points, unit(behind - before), -LEAN, before)


def leaning_turn():
    """The same turn as the three angles a part is placed with: about x, then y, then z."""
    ahead, left, up = (leaning(np.eye(3)) - leaning(np.zeros((1, 3))))
    return tuple(float(np.degrees(k)) for k in (np.arctan2(left[2], up[2]), np.arcsin(-ahead[2]), np.arctan2(ahead[1], ahead[0])))


def moved(number, axis, degrees, to, spun=0.0):
    """A sack taken from where it lay on the sound wagon: turned about its middle, and put so that its middle is at `to`."""
    middle = light(f"sack{number}")[1].reshape(-1, 3).mean(0)
    return lambda corners: turn(turn(corners, UP, spun, middle), axis, degrees, middle) + np.asarray(to, float) - middle


def damaged():
    body, cloth = Stack(741), Stack(742)
    bed(body, sides=("open", "whole"), hoops=((0.0, 0.34), (0.42, 1.0), 1, 1), tail=False)
    running_gear(body)
    drawbar(body)
    # THE LOAD has slipped to the low side: a barrel hangs over it, a crate is open, a sack has fallen half out.
    body.barrel((-116, -30, FLOOR + 24), (0.30, -0.93, 0.10), 58, 22, floor=True)
    body.barrel((-106, 28, FLOOR), (0.10, -0.14, 1), 52, 20, open_=True)
    body.crate((-52, 14, FLOOR + 21), (44, 50, 40), 24, lid=False)
    body.crate((20, 22, FLOOR + 19), (46, 48, 38), -11)
    for number, how in ((0, moved(0, AHEAD, 32, (-58, -58, FLOOR + 26), 160)), (1, moved(1, UP, 0, (-12, -30, FLOOR + 7), -40)), (2, moved(2, UP, 0, (84, 0, FLOOR + 7)))):
        sack_on(cloth, number, how)
        tied(body, number, how)
    for at, way in (((-20, HALF + 8, 92), (-0.3, 1, 0.45)), ((58, HALF + 8, 104), (0.25, 1, 0.55)), ((96, -HALF - 8, 96), (0.2, -1, 0.5)), ((21, 26, FLOOR + 39), (-0.5, 0.35, 1)), ((FRONT + 1, 14, 100), (1, 0.3, 0.6))):
        body.stuck_bolt(at, way)
    war_things(body, True)
    body.dirty(soot=(*SOOT, ((-40, 0, 100), 45)), least=0.05)
    body.rubbed(*RUBBED)
    body.move(0, leaning)
    body.drop_unseen()
    # OF THE CANVAS there are rags on the hoops, longest at the front.
    for k, (x, y0, y1, long) in enumerate(((108, -40, 2, 78), (108, 14, 50, 56), (32, -8, 38, 72), (32, -46, -20, 44), (-46, 12, 46, 58))):
        lies, corners, cells = rag(x, y0, y1, long, 60 + k)
        sway = np.broadcast_to(np.linspace(0, 1, len(corners))[:, None], corners.shape[:2])
        spread(cloth, "canvas", lies, corners, cells, frayed=(lambda _: True,), sway=sway)
    cloth.move(0, leaning)
    cloth.looks = [leaning(one) - leaning(np.zeros((1, 3))) for one in cloth.looks]
    return {"body_damaged": (body, NOWHERE, NOWHERE), **drawn_ropes(leaning), "cloth_damaged": (cloth, NOWHERE, NOWHERE), **wheels_of(720, lambda at: (leaning(at[None])[0], leaning_turn()), ("back_right",))}


def on_floor(p, first, deep=1.0):
    """What was built since `first` is let down until it touches the floor, and sinks in by `deep` so that nothing hovers."""
    low = min(c[:, 2].min() for c in p.corners[first:])
    p.lay(first, to=(0, 0, -low - deep))


def laid_down(number, at, degrees=0.0):
    """A sack on the floor: as it lay on the bed, and turned."""
    middle = light(f"sack{number}")[1].reshape(-1, 3).mean(0)
    return lambda corners: turn(corners, UP, degrees, middle) + (at[0] - middle[0], at[1] - middle[1], -FLOOR - 0.4 + (at[2] if len(at) > 2 else 0))


def wreck():
    p, cloth = Stack(761), Stack(762)
    # 1, THE BACK HALF lies on its right side boards, its broken end up.
    bed(p, BACK, -14, (0, 17), ("whole", "open"), (1, (0.55, 1.0), 0, 0), tail=False)
    running_gear(p, front=False)
    p.lay(0, AHEAD, 38, about=(0, -HALF, FLOOR))
    p.lay(0, LEFT, -9)
    p.lay(0, UP, 14)
    p.lay(0, to=(-8, 6, 0))
    on_floor(p, 0, 2.5)
    # 2, THE FRONT HALF has dropped flat onto its axle, its drawbar run up on the floor and snapped.
    first = p.piece()
    bed(p, 2, FRONT, (16, 0), ("open", "whole"), (0, 0, (0.0, 0.45), 1), tail=False)
    running_gear(p, back=False)
    p.crate((84, 14, FLOOR + 21), (46, 50, 40), 12)
    p.lay(first, AHEAD, -8)
    p.lay(first, LEFT, 9)
    p.lay(first, UP, -11)
    p.lay(first, to=(16, -8, 0))
    on_floor(p, first, 2.5)
    first = p.piece()
    p.beam([(120, 30, 5), (196, 6, 6)], (9, 6.5), (9, 6.5), cut=1.2, every=75, rough=0.2, chips=0.3)
    p.beam([(178, -38, 13), (184, 48, 5)], (5.5, 5), (5.5, 5), cut=1.0, every=50, rough=0.2)
    p.board((112, -34, 4), (158, -62, 3), 8, 7, torn=(9, 11))
    on_floor(p, first)
    # 3 to 6: a barrel burst open, another that rolled away, two sacks and boards of the sides.
    first = p.piece()
    p.barrel((-120, -92, 20), (0.8, 0.6, 0.05), 58, 22, open_=True, lost=(3, 4, 9))
    on_floor(p, first)
    first = p.piece()
    p.barrel((44, 104, 0), (0.1, 0.05, 1), 52, 20)
    on_floor(p, first)
    for number, how in ((1, laid_down(1, (-46, -104), 50)), (2, laid_down(2, (24, -78), -64))):
        sack_on(cloth, number, how)
        tied(p, number, how)
    for a, b, wide in (((-18, 74, 2.0), (70, 60, 2.6), 18), ((-150, 40, 2.2), (-178, -44, 3.6), 17), ((60, -92, 2.0), (118, -84, 2.0), 17)):
        p.board(a, b, wide, 2.8, torn=(12, 9), rows=3)
    # THE AXLE broke, and that is why it lies here: its two ends, splintered.
    first = p.piece()
    p.board((-16, -52, 6), (-24, 8, 7), 11, 11, torn=(0, 17), cut=1.2)
    p.board((-34, 62, 6), (-6, 20, 9), 11, 11, torn=(0, 15), cut=1.2)
    on_floor(p, first)
    for middle, size, degrees, seed, over in (((10, 88, 0), (210, 150), 14, 71, (((26, 67, 2), (90, 18, 5)), ((-14, 40, 5), (24, 30, 12)))), ((46, -124, 0), (150, 110), -24, 72, ())):
        spread(cloth, "canvas", *fallen(middle, size, degrees, seed, over), frayed=(lambda _: True,))
    flat = {"back_right": ((-150, -58, 5), (88, 0, 30)), "back_left": ((-104, 92, 5.0), (86, 0, 100)), "front_right": ((132, -92, 4.6), (91, 0, 10))}
    # A WRECK DOES NOT MOVE: its wheels lie in the same file as everything else.
    for k, (name, (at, tilt)) in enumerate(flat.items()):
        first = p.piece()
        p.join(wheel(720 + k, AXLES[name.split("_")[0]][1], name != "back_left", patched=PATCHED.get(name)), lambda c, tilt=tilt, at=at: turn(turn(c, AHEAD, tilt[0]), UP, tilt[2]) + np.asarray(at, float) * (1, 1, 0))
        on_floor(p, first)
    first = p.piece()
    p.shield((98, 138, 0), (0.1, 0.12, 1), 31, 40)
    p.shield((-112, -132, 0), (-0.14, 0.1, 1), 31, 10, "leather")
    on_floor(p, first)
    p.dirty(soot=(((-60, 0, 40), 75), ((90, 20, 60), 55)), least=0.05)
    p.rubbed(((98, 138, 6), 14))
    p.drop_unseen()
    return {"broken": (p, NOWHERE, NOWHERE), "cloth_broken": (cloth, NOWHERE, NOWHERE)}


#: Each state: what makes its parts, and how much life the material shows (War has none).
STATES = {"whole": (whole, 0.0), "damaged": (damaged, 0.0), "broken": (wreck, 0.0)}

def piece(build, cloth=False):
    """One kind of thing by itself, on the floor at nought."""

    def make():
        p = Stack(799)
        build(p)
        p.rubbed()
        return {"cloth" if cloth else "body": (p, NOWHERE, NOWHERE)}

    return make


def some_boards(p):
    bed(p, BACK, FRONT, hoops=(1, 0, 0, 0))
    p.lay(0, to=(110, 55, -60))


def a_sack(p):
    middle = light("sack1")[1].reshape(-1, 3).mean(0)
    sack_on(p, 1, lambda c: c - (middle[0], middle[1], FLOOR))


def a_wheel(p):
    p.join(wheel(722, AXLES["front"][1], patched=PATCHED["front_right"]))
    p.lay(0, UP, 180, (0, 0, AXLES["front"][1]))


def a_rope(p):
    ropes(p)
    p.lay(0, to=(-215, 30, -60))


#: What is looked at by itself from 1.5 m: what makes it, the place looked at, and from which side.
PIECES = {
    "cover_side": (piece(cover, True), (40, -50, 160), (-0.35, -1, 0.75)),
    "cover_hole": (piece(cover, True), (62, 40, 185), (0.1, 0.8, 1.0)),
    "cover_rear": (piece(cover, True), (-45, -20, 165), (-1, -0.5, 0.7)),
    "sack": (piece(a_sack, True), (0, 0, 10), (0.6, -0.9, 0.9)),
    "barrel": (piece(lambda p: p.barrel((0, 0, 0), (0.02, 0.03, 1), 58, 22)), (0, 0, 34), (0.3, -1, 0.9)),
    "wheel": (piece(a_wheel), (0, 0, 45), (0.45, -1, 0.35)),
    "shield": (piece(lambda p: p.shield((0, 0, 34), (0.1, -1, 0.25), 31, 20)), (0, 0, 34), (0.35, -1, 0.35)),
    "rope": (piece(a_rope), (14, -8, 30), (0.2, -1, 0.7)),
    "boards": (piece(some_boards), (10, -8, 42), (-0.35, -1, 0.35)),
}

if __name__ == "__main__":
    for name, (make, _) in STATES.items():
        parts = make()
        each = {part: one[0].triangles() for part, one in parts.items()}
        low = np.min([p.size()[0] + at for p, at, _ in parts.values()], 0)
        high = np.max([p.size()[1] + at for p, at, _ in parts.values()], 0)
        print(name, sum(each.values()), each, "from", low.round(), "to", high.round())


__all__ = ["AXLES", "LEAN", "MOST", "RING", "STATES", "TRACK", "leaning", "outward", "turn"]
