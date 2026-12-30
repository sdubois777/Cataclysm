"""Five things that Death's Greatsword and Wand bring out of the ground: a cracked iron bell, three gravestones, a piece of a ridge of black earth full of bones,
and the stone slab of a grave, whole and in ten pieces.

Lengths are centimetres, z is up, the front is +x. The bell hangs from its zero, all others stand on the floor at theirs. What a corner knows besides its picture
place: red is how far it lies from the thing's fixed end, 0 to 1, and a second picture place holds the same number and the number of the piece it belongs to.
"""

from __future__ import annotations

import grave_slab
import numpy as np
from death_arms_surfaces import STRIPS
from demon_parts import UP, Block, Crack, Rock
from field import noise
from grave_parts import NOWHERE, Grave, curved
from war_parts import LONG_CM, turn, unit

#: At most so many triangles each: bell, gravestone, and both pieces of the ridge together.
MOST_BELL, MOST_STONE, MOST_RIDGE = 8000, 1500, 4500


class Arms(Grave):
    strips = STRIPS

    def __init__(self, seed):
        super().__init__(seed)
        #: For each shape that was added: the number of the piece it belongs to.
        self.pieces, self.number = [], 0

    def add(self, corners, *more, **known):
        super().add(corners, *more, **known)
        self.pieces.append(self.number)

    def bones(self, *what, **known):
        """No edge of a bone is sharp: with so few sides it would look cut with a knife."""
        first = len(self.faces)
        made = super().bones(*what, **known)
        self.round.update(range(first, len(self.faces)))
        return made

    def fixed(self, how):
        """`how` says for every corner how far it lies from the fixed end. Done last, when all is in its place."""
        far = np.clip(how(np.vstack(self.corners)), 0, 1)
        for face, colour in zip(self.faces, self.colours, strict=True):
            colour[:, 0] = far[list(face)]
        luck = np.random.default_rng(7).uniform(0, 0.95, max(self.pieces) + 1)
        phase = np.concatenate([np.full(len(c), n + luck[n]) for c, n in zip(self.corners, self.pieces, strict=True)])
        self.second = np.column_stack((far, phase))
        return self


# the bell --------------------------------------------------------------------------------------------------------------------

#: The bell's outer skin and its inner one: (how far under the ring, how far from the middle), from the crown to the rim.
OUTER = ((21, 5), (21.6, 16), (23.5, 25.5), (28, 33.5), (34, 37.6), (37.5, 38.8), (38.5, 41.4), (41, 42.0), (43.5, 41.4), (44.5, 39.6), (48.5, 40.0), (49.5, 42.4), (52, 43.0), (54.5, 42.5),
         (55.5, 40.8), (66, 42), (75, 43), (84, 44), (92, 44.8), (100, 45.9), (108, 47.1), (116, 48.4), (124, 50.3), (131, 52.2), (137, 53.9), (141, 55.2), (142, 57.0), (145, 58.2), (146.5, 56.9),
         (153, 60.0), (160, 63.6), (166, 67.4), (171, 71.4), (175, 73.8), (178.4, 74.2), (180.4, 72.2))
INNER = ((180.0, 65.0), (177, 62.6), (166, 57.2), (150, 51.6), (128, 46.2), (98, 41.6), (64, 38.4), (40, 34.6), (31, 27), (27.4, 14), (27, 4))
#: The crack: on which side it is, how far up it reaches, how wide it stands open at the rim.
SPLIT, SPLIT_TOP, SPLIT_WIDE = np.radians(-50), 80.0, 9.0
#: Large patches of rust on iron that is otherwise nearly black (at which angle, how deep, how wide each way), and runs from the crown down (angle, half as wide, down to where).
RUST = ((-1.75, 128, 0.62, 44), (0.35, 46, 0.50, 27), (2.9, 118, 0.60, 42))
RUNS = ((-2.35, 0.12, 118), (-1.35, 0.10, 72), (-0.35, 0.16, 146), (0.25, 0.10, 84), (1.7, 0.13, 132), (2.6, 0.10, 96), (4.1, 0.14, 110))


def turned_from(angle, at):
    return np.abs((angle - at + np.pi) % (2 * np.pi) - np.pi)


def rusty(points):
    """How much rust stands on the outer skin at these places, 0 to 1."""
    angle, down = np.arctan2(points[:, 1], points[:, 0]), -points[:, 2]
    ragged = 0.75 * noise(points * (1, 1, 0.6), 19, 21) + 0.35 * noise(points * (1, 1, 0.5), 8, 22)
    out = np.zeros(len(points))
    for at, deep, wide, tall in RUST:
        out = np.maximum(out, np.clip(1.75 - 1.75 * np.hypot(turned_from(angle, at) / wide, (down - deep) / tall) + 0.95 * ragged, 0, 1))
    for at, wide, foot in RUNS:
        along = np.clip((foot - down) / 30, 0, 1) * np.clip((down - 24) / 8, 0, 1)
        out = np.maximum(out, 0.85 * np.exp(-((turned_from(angle, at) / wide) ** 2)) * along * np.clip(0.9 + ragged, 0.4, 1))
    return out


def dented(angle, down, r):
    """HUNDREDS OF YEARS: it is a little out of round and has two dents."""
    r = r * (1 + 0.016 * np.cos(2 * angle + 0.6) * down / 180)
    for at, dent, wide in ((2.4, 3.6, 0.38), (4.3, 2.4, 0.30)):
        r = r - dent * np.exp(-((turned_from(angle, at) / wide) ** 2) - ((down - (128 if dent > 3 else 74)) / 17) ** 2)
    return r


def split_at(down):
    """Where the crack runs at this depth (an angle), and half its width there."""
    way = SPLIT + 0.16 * np.interp(down, (80, 96, 107, 121, 133, 148, 163, 181), (0.0, 0.7, -0.3, 0.6, 1.3, 0.2, 0.9, -0.3))
    return way, 0.5 * SPLIT_WIDE * np.clip((down - SPLIT_TOP) / (181 - SPLIT_TOP), 0, 1) ** 0.8


#: What has broken out of the rim: where, half as wide, how high, seed. First the two pieces, then the chips, which touch only the lip.
PIECES = ((SPLIT + 0.42, 0.40, 22.0, 3), (SPLIT + 3.5, 0.22, 9.0, 4))
CHIPS = ((SPLIT - 0.62, 0.15, 5.0, 5), (SPLIT - 1.35, 0.13, 3.5, 6), (SPLIT + 1.45, 0.16, 6.0, 7), (SPLIT + 2.3, 0.13, 3.0, 8), (SPLIT - 0.98, 0.10, 2.5, 9))


def rim_at(angle, broken=PIECES):
    """How far down the rim reaches: beside the crack a piece has broken out of it, and a small one on the far side."""
    out = np.full(np.shape(angle), 181.0)
    for middle, wide, high, seed in broken:
        off = turned_from(angle, middle) / wide
        ragged = 1 + 0.35 * noise(np.stack((np.cos(angle) * 40, np.sin(angle) * 40, 0 * angle), -1).reshape(-1, 3), 9, seed).reshape(np.shape(angle))
        out -= high * np.clip(1.25 - off, 0, 1) ** 0.7 * ragged * (off < 1.25)
    return out


def bell_skin(p, rows, inside):
    around = p.sides(max(r for _, r in OUTER))
    rows = np.array(rows, float)
    a = SPLIT + np.arange(around + 1) / around * 2 * np.pi
    corners, index, count = [], [], 0
    deep, thick = np.array(sorted(map(tuple, rows))).T
    for down, _ in rows:
        # THE COLUMNS beside the crack follow it, those on the far side do not know of it.
        way, half = split_at(down)
        near = np.clip(1 - np.minimum(a - SPLIT, SPLIT + 2 * np.pi - a) / 1.1, 0, 1)
        angle = a + (way - SPLIT) * near
        low = np.where(down < 122, down, 122 + (down - 122) * (rim_at(angle) - 122) / (181 - 122))
        low = low - (181 - rim_at(angle, CHIPS)) * np.clip((down - 168) / 12, 0, 1)
        r = dented(angle, down, np.interp(low, deep, thick))
        open_ = half > 0.05
        if open_:
            angle[0] += half / r[0]
            angle[-1] -= half / r[-1]
        many = around + 1 if open_ else around
        corners.append(np.column_stack((np.cos(angle) * r, np.sin(angle) * r, -low))[:many])
        index.append([count + (j if j < many else 0) for j in range(around + 1)])
        count += many
    points = np.vstack(corners)
    low, tall = p.strip("iron")
    along = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(rows, axis=0), axis=1)))) + (13 if inside else 0)
    faces, places = [], []
    for i in range(len(rows) - 1):
        # THE PICTURE goes to and fro over the iron's strip; a row that lies across its edge keeps to one side.
        first = along[i] % (2 * tall)
        ends = np.array((first, first + along[i + 1] - along[i]))
        if ends.mean() > tall:
            ends = 2 * tall - ends
        v = low + np.clip(np.abs(ends), 0, tall) / LONG_CM
        for j in range(around):
            u = np.array((j, j + 1)) / around * 2.0
            face = (index[i][j], index[i + 1][j], index[i + 1][j + 1], index[i][j + 1])
            faces.append(face)
            places.append(((u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])))
    up = -points[:, 2]
    shade = np.interp(up, (25, 180), (0.0, 0.14)) if inside else 0.01 + 0.04 * noise(points, 30, 5) + 0.99 * rusty(points)
    ring = index[-1][:-1] if inside else index[0][:-1]
    faces.append(tuple(ring[::-1]) if inside else tuple(ring))
    places.append([(0.5 + points[k, 0] / LONG_CM, low + 0.1 + points[k, 1] / LONG_CM) for k in faces[-1]])
    p.add(points, faces, places, shade=np.clip(shade, 0, 1))
    return points, index


#: Letters of straight strokes only, as a chisel makes them: each stroke from one place to another, 2 wide and 4 high.
LETTERS = {"I": ((1, 0, 1, 4),), "L": ((0, 0, 0, 4), (0, 0, 2, 0)), "T": ((1, 0, 1, 4), (0, 4, 2, 4)), "V": ((0, 4, 1, 0), (1, 0, 2, 4)), "A": ((0, 0, 1, 4), (1, 4, 2, 0), (0.5, 1.6, 1.5, 1.6)),
           "N": ((0, 0, 0, 4), (0, 4, 2, 0), (2, 0, 2, 4)), "M": ((0, 0, 0, 4), (0, 4, 1, 1.5), (1, 1.5, 2, 4), (2, 4, 2, 0)), "E": ((0, 0, 0, 4), (0, 0, 2, 0), (0, 2, 1.5, 2), (0, 4, 2, 4)),
           "R": ((0, 0, 0, 4), (0, 4, 1.8, 3), (1.8, 3, 0, 2), (0.6, 2, 2, 0)), "O": ((0, 0.8, 0, 3.2), (0, 3.2, 1, 4), (1, 4, 2, 3.2), (2, 3.2, 2, 0.8), (2, 0.8, 1, 0), (1, 0, 0, 0.8)), "S": ((2, 4, 0, 3), (0, 3, 2, 1), (2, 1, 0, 0))}
WRITTEN = "MORTEM.VOLAT.VIVOS.TANT.O.RESTAT."


def letters(p):
    """A worn band of letters round its shoulder: here and there a stroke is gone, and no letter stands as high as the next."""
    rng = np.random.default_rng(12)
    deep, thick = np.array(OUTER).T
    low, tall = p.strip("iron")
    for k, one in enumerate(WRITTEN):
        middle, lift = SPLIT + 0.25 + (k + 0.5) / len(WRITTEN) * 2 * np.pi, rng.uniform(0.45, 0.95)
        for x0, y0, x1, y1 in LETTERS.get(one, ()):
            if rng.uniform() < 0.13:
                continue
            a, b = np.array((x0 - 1, y0)) * (2.1, 1.95), np.array((x1 - 1, y1)) * (2.1, 1.95)
            way = unit(b - a)
            side = np.array((-way[1], way[0])) * 0.52
            flat = np.array((a - side - way * 0.4, b - side + way * 0.4, b + side + way * 0.4, a + side - way * 0.4))
            down = 65.0 - flat[:, 1]
            base = np.interp(down, deep, thick)
            angle = middle + flat[:, 0] / base
            corners = []
            for up, small in ((-0.4, 1.0), (lift, 0.75)):
                bend = angle.mean() + (angle - angle.mean()) * (small if up > 0 else 1)
                z = down.mean() + (down - down.mean()) * (small if up > 0 else 1)
                r = dented(bend, z, base) + up
                corners.append(np.column_stack((np.cos(bend) * r, np.sin(bend) * r, -z)))
            corners = np.vstack(corners)
            faces = [(4, 5, 6, 7)] + [(i, (i + 1) % 4, 4 + (i + 1) % 4, 4 + i) for i in range(4)]
            out = np.array((np.cos(middle), np.sin(middle), 0))
            if np.cross(corners[5] - corners[4], corners[6] - corners[5]) @ out < 0:
                faces = [f[::-1] for f in faces]
            spot = rng.uniform((0, low + 0.03), (1, low + tall / LONG_CM * 0.6 if tall > 1 else low + tall * 0.6))
            places = [spot + np.column_stack((corners[list(f), 0] + corners[list(f), 1], corners[list(f), 2] + 61)) / LONG_CM for f in faces]
            p.add(corners, faces, places, wear=[0.75] + [0.1] * 4, shade=np.repeat((0.05, 0.42), 4))


def bell():
    p = Arms(990)
    outer, over = bell_skin(p, OUTER, False)
    inner, under = bell_skin(p, INNER, True)
    # WHERE IT IS BROKEN one sees how thick it is: the rim, and both walls of the crack.
    points = np.vstack((outer, inner))
    under = [[k + len(outer) for k in row] for row in under]
    faces = [(over[-1][j], under[0][j], under[0][j + 1], over[-1][j + 1]) for j in range(len(over[-1]) - 1)]
    walls = []
    rows_out = [k for k, (down, _) in enumerate(OUTER) if split_at(down)[1] > 0.05]
    rows_in = [k for k, (down, _) in enumerate(INNER) if split_at(down)[1] > 0.05][::-1]
    for side, col in ((0, 0), (1, -1)):
        a, b = [over[k][col] for k in rows_out], [under[k][col] for k in rows_in]
        a.insert(0, over[rows_out[0] - 1][0])
        i = j = 0
        # TWO EDGES WITH UNEQUAL STEPS are joined by triangles, always the shorter way.
        while i < len(a) - 1 or j < len(b) - 1:
            if j == len(b) - 1 or (i < len(a) - 1 and points[a[i + 1], 2] > points[b[j + 1], 2]):
                walls.append((a[i], b[j], a[i + 1]) if side else (a[i], a[i + 1], b[j]))
                i += 1
            else:
                walls.append((a[i], b[j], b[j + 1]) if side else (a[i], b[j + 1], b[j]))
                j += 1
    low, _ = p.strip("iron")
    faces += [f[::-1] for f in walls]
    spots = np.column_stack(((points[:, 1] + points[:, 2]) / LONG_CM, low + 0.06 + np.hypot(points[:, 0], points[:, 1]) % 24 / LONG_CM))
    p.add(points, faces, [spots[list(f)] for f in faces], shade=np.full(len(points), 0.62))
    letters(p)
    made = len(p.colours)
    # ITS CROWN: a post with the ring, and four thick loops whose feet go into the iron.
    p.turned((0, 0, -24), UP, ((0, 9), (3, 6.4), (10, 5.2), (14, 5.6), (17, 4.0)), "iron", dents=0.05)
    p.ring((0, 0, -0.5), (1, 0.12, 0), 8.6, 2.1, surface="iron")
    for degrees, high in ((38, 8.6), (128, 7.4), (218, 9.2), (308, 8.0)):
        out = turn((1.0, 0, 0), UP, degrees)
        way = [out * 22 - (0, 0, 27.5), out * 24.6 - (0, 0, 15), out * 17 - (0, 0, high), out * 4 - (0, 0, 10.5)]
        p.rope(way, 2.7, 8, every=4.5, surface="iron")
    # THE CLAPPER hangs crooked: it touches the wall on the crack's side.
    p.number = 1
    foot = np.array((np.cos(SPLIT) * 25.5, np.sin(SPLIT) * 25.5, -160.0))
    p.ring((0, 0, -31), (0, 1, 0), 4.6, 1.3, surface="iron")
    way = unit(foot - (0, 0, -34.0))
    p.rope([(0, 0, -34), foot * (0.5, 0.5, 0) + (0, 0, -97), foot], 2.3, 9, every=20, surface="iron")
    p.turned(foot - way * 9, way, ((0, 2.6), (3, 6.2), (8, 9.4), (13, 10.2), (18, 8.8), (22, 5.0), (25, 3.2), (32, 3.6), (34.5, 1.8)), "iron", dents=0.04)
    for colour in p.colours[made:]:
        colour[:, 2] *= 0.30
    p.rubbed(((0, 0, 8), 5), ((0, 0, -61), 60), (tuple(foot * (1.5, 1.5, 1)), 12), least=0.04)
    p.number = 0
    return p.fixed(lambda c: -c[:, 2] / 186)


# the gravestones -------------------------------------------------------------------------------------------------------------


class Head:
    """A standing stone: its outline seen from the front, as thick everywhere, with a sunk field inside a border. It goes 32 cm into the ground."""

    def __init__(self, kind, wide, high, thick, border=5.5):
        self.kind, self.wide, self.high, self.thick, self.border = kind, wide, high, thick, border

    def box(self):
        return np.array((-self.thick, -self.wide / 2 - 2, -34.0)), np.array((self.thick, self.wide / 2 + 2, self.high + 2.0))

    def outline(self, y, z):
        half = self.wide / 2
        if self.kind == "round":
            return np.where(z < self.high - half, np.abs(y) - half, np.hypot(y, z - self.high + half) - half)
        if self.kind == "gable":
            return np.maximum(np.abs(y) - half, 0.52 * np.abs(y) + 0.855 * z - 0.855 * self.high)
        low = np.maximum(np.abs(y) - half, z - 0.70 * self.high)
        top = 0.62 * half
        return np.minimum(low, np.where(z < self.high - top, np.abs(y) - top, np.hypot(y, z - self.high + top) - top))

    def __call__(self, p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        flat = self.outline(y, z)
        out = np.maximum(np.maximum(flat, np.abs(x) - self.thick / 2 * (1 - 0.0016 * z)), -32 - z)
        field = np.maximum(np.maximum(flat + self.border, 13 - z), self.thick / 2 - 1.7 - x)
        return np.maximum(out, -field)


#: Kind, wide, high, thick; how it leans (about y, about x); where it broke (a place, the way square to the break, more bend) and which side stayed.
STONES = (
    ("round", 54, 88, 13.0, (-9, 6), (((0, 14, 74), (0.1, 0.62, 0.78), 7.0),), ((0, -20, 42), (0.0, 0.35, 1.0), 2.0)),
    ("gable", 44, 84, 12.0, (7, -11), (((0, -4, 58), (0.15, -0.40, 0.90), 9.0),), None),
    ("shoulder", 58, 58, 15.0, (-14, -5), (((0, -27, 50), (0.2, -0.72, 0.66), 6.0),), ((0, 6, 30), (0.1, 1.0, 0.25), 2.6)),
)


def gravestone(k):
    kind, wide, high, thick, lean, breaks, crack = STONES[k]

    def made():
        p = Arms(1000 + k)
        p.sunk = False
        rock = Rock((-thick - 3, -wide / 2 - 5, -36), (thick + 3, wide / 2 + 5, high + 5), 1.25, 60 + k)
        rock.add(Head(kind, wide, high, thick), soft=0.1)
        if crack:
            rock.crack(Crack(crack[0], crack[1], crack[2], far=wide * 0.75, deep=30, seed=70 + k, bend=5))
        rock = rock.piece(*[(Crack(at, way, seed=80 + k + n, bend=bend), -1) for n, (at, way, bend) in enumerate(breaks)], gap=0.0)
        rock.broken = ()
        p.stone(rock, 1000, rough=0.55, chips=6.0, ash=0.5, surface="stone")
        p.lay(0, (0, 1, 0), lean[0])
        p.lay(0, (1, 0, 0), lean[1])
        # THE FOOT IS DARK with earth, as high as a hand.
        corners = np.vstack(p.corners)
        wet = np.clip(1 - (corners[:, 2] + 2 * noise(corners, 9, 3)) / 13, 0, 1)
        for face, colour in zip(p.faces, p.colours, strict=True):
            colour[:, 2] *= 1 - 0.8 * wet[list(face)]
        return {"gravestone_" + str(k + 1): (p.fixed(lambda c: c[:, 2] / c[:, 2].max()), NOWHERE, NOWHERE)}

    return made


# the ridge -------------------------------------------------------------------------------------------------------------------

#: One piece reaches so far to each side along y before the next one begins, and so far beyond that into the next one.
HALF, OVER = 120.0, 9.0


class Bank:
    """Earth pushed up. Both its ends have the same outline, and that outline is the same from both sides: so it fits to itself, also turned round."""

    def __init__(self, luck=0.0):
        self.luck = luck

    def box(self):
        return np.array((-58.0, -HALF - OVER, -6.0)), np.array((58.0, HALF + OVER, 62.0))

    def __call__(self, p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        free = np.clip(1.15 * (1 - np.abs(y) / HALF), 0, 1) ** 0.6
        high = 40 + free * (12 * np.sin(y / 31.0 + 0.7 + self.luck) + 5 * np.cos(y / 11.5))
        middle = free * (10 * np.sin(y / 43.0 - 0.6 - 2 * self.luck))
        # ITS LONG EDGES are nowhere straight, and between the joints they wander on both sides for themselves.
        side = np.where(x > middle, 1.0, -1.0)
        half = 40 + free * (5 * np.sin(y / 21.0 + 2 + side) + 6.5 * np.sin(y / 9.3 + 2.4 * side + self.luck) + 4.0 * np.sin(y / 4.9 - 1.1 * side))
        off = np.abs(x - middle) / half
        top = high * (1 - off ** 1.35)
        return np.maximum(np.maximum((z - top) * 0.62, -5 - z), np.abs(y) - HALF - OVER)


def joined(c):
    """Both ends run into the same outline with the same bumps: what one piece shows at its joint, the next one goes on with."""
    x, y, z = c.T
    share = np.clip((np.abs(y) - HALF + 26) / 18, 0, 1)
    share = share * share * (3 - 2 * share)
    # THE BUMPS ask how far a place lies from the nearest joint, not which one it is.
    past = y - np.sign(y) * HALF
    off = np.minimum(np.abs(x) / 40, 1.15)
    bumps = 1.5 * noise(np.column_stack((np.abs(x), past, 0 * x)), 11, 91) * np.clip(1.2 - off, 0, 1)
    ideal = np.maximum(40 * (1 - off**1.35) + bumps, -5)
    return np.column_stack((x, y, np.where(z > -4, z + share * (ideal - z), z)))


#: What sticks out of each piece of the ridge. LONG BONES: name, then for each of its ends (x, y, how far it stands above the earth there; below nought it is buried).
#: THIN ONES: name, (x, y, above the earth), its three angles. SLABS: (x, y, height), size, axis, degrees.
RIDGES = {
    "ridge": dict(luck=0.0, seed=31, skull=None,
                  long=(("leg_femur.l", (6, -30, -9), (30, -6, 15)), ("arm_humerus.r", (-8, 8, -7), (-27, -12, 9)), ("leg_tibula.r", (4, 74, -6), (30, 88, 13)), ("arm_ulna.l", (-2, -86, -10), (-10, -94, 20))),
                  thin=(("ripcage_06", (10, 40, 3), (92, 14, 30)), ("ripcage_07", (8, 50, 2), (96, 4, 24)), ("ripcage_08", (-18, -50, 2), (70, -30, 160)), ("hip", (-20, 62, -1), (30, -48, 200))),
                  slabs=(((40, -58, 8), (34, 44, 6.5), (0.15, 1, 0), -38), ((-42, 30, 6), (30, 36, 6.0), (0.1, 1, 0.1), 44), ((49, 40, 1.0), (20, 25, 5.0), (0.6, 1, 0), -9))),
    "ridge_skull": dict(luck=1.9, seed=37, skull=((16, 18, -3.5), (0.80, 0.42, 0.10), (0.10, 0.45, 1.0)),
                        long=(("leg_femur.r", (-4, -52, -9), (-31, -34, 13)), ("arm_radius.l", (8, 66, -6), (22, 82, 14)), ("arm_humerus.l", (12, -26, -8), (30, -40, 8))),
                        thin=(("ripcage_09", (-14, 34, 2), (110, 40, 70)), ("ripcage_05", (-10, 46, 3), (84, 24, 190)), ("shoulder_scapula.r", (-6, -88, 2), (60, 20, 130))),
                        slabs=(((-41, -64, 8), (36, 40, 6.5), (0.1, 1, 0), 41), ((42, 56, 7), (31, 38, 6.0), (-0.1, 1, 0.1), -47), ((-50, 12, 1.0), (22, 19, 5.0), (0.3, 1, 0), 8))),
}


def clods(rng, many):
    """How large each clod is, from a fist to a head and more: many small, few large, as earth breaks."""
    return 5 + 20 * rng.uniform(0, 1, many) ** 2.6


def crumb(p, at, size):
    """A small clod with eight faces."""
    c = np.array(((1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (0, 0, 0.8), (0, 0, -0.8)), float) * p.rng.uniform(0.6, 1.25, (6, 1)) * size
    c = turn(c, p.rng.normal(size=3), p.rng.uniform(0, 360)) + at
    faces = ((0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4), (1, 0, 5), (2, 1, 5), (3, 2, 5), (0, 3, 5))
    p.add(c, faces, [p.flat(c[list(f)], "earth") for f in faces])


def ridge_piece(name):
    how = RIDGES[name]
    p, rng = Arms(1010 + how["seed"]), np.random.default_rng(how["seed"])
    rock = Rock((-64, -HALF - OVER - 2, -7), (64, HALF + OVER + 2, 70), 2.0, 60 + how["seed"])
    rock.add(Bank(how["luck"]), soft=0.1)
    for k, size in enumerate(sorted(clods(rng, 46), reverse=True)):
        # NONE near the ends, where the next piece goes on.
        y, x = rng.uniform(-HALF + 6 + 0.75 * size, HALF - 6 - 0.75 * size), rng.uniform(-46, 46)
        up = max(size * 0.18, 44 * (1 - (abs(x) / 42) ** 1.35) - size * 0.12)
        rock.add(Block((x, y, up), (size, size * rng.uniform(0.7, 1.35), size * rng.uniform(0.6, 0.95)), unit(rng.normal(size=3) + (0, 0, 0.7)), rng.uniform(0, 90), (0.75, 0.7), 5 + int(size) // 5, 300 + k, 0.28), soft=0.5 if size < 14 else 1.2)
    ground = rock.field

    def top(x, y):
        """How high the earth stands there."""
        z = np.linspace(68, -4, 145)
        inside = ground.at(np.column_stack((np.full(145, x), np.full(145, y), z))) < 0
        return max(0.0, z[np.argmax(inside)]) if inside.any() else 0.0

    p.stone(rock, 870, rough=0.55, chips=9.0, ash=0.0, surface="earth", pale=-0.10)
    p.corners = [joined(c) for c in p.corners]
    # ALONG BOTH EDGES it runs out in single clods and crumbs, the further out the smaller and the fewer.
    for size in np.concatenate((rng.uniform(1.0, 2.2, 18), rng.uniform(2.2, 4.5, 11), rng.uniform(5.0, 8.0, 4))):
        side, y = rng.choice((-1, 1)), rng.uniform(-HALF, HALF)
        edge = next((x for x in np.arange(62, 20, -2.0) if top(side * x, y) > 1.0), 36.0)
        x = side * min(edge + rng.exponential(5.5) - 1 + 0.4 * size, 66)
        before = len(p.colours)
        if size < 4.5:
            crumb(p, (x, y, top(x, y) + size * 0.25), size)
        else:
            p.clod((x, y, top(x, y) + size * 0.25), size, "earth", 0.8)
        dark = rng.uniform(0.18, 0.55)
        for colour in p.colours[before:]:
            colour[:, 2] = dark
    # PIECES OF THE FLOOR that it lifted, and one that lies flat where the earth ends.
    for k, (at, size, axis, degrees) in enumerate(how["slabs"]):
        p.number = 1 + k
        slab = Rock(np.array((-26, -26, -8.0)), np.array((26, 26, 8.0)), 1.4, 95 + k + how["seed"]).add(Block((0, 0, 0), size, UP, 14 + 40 * k, (0.95, 0.95), 5, 320 + k + how["seed"], 0.2), soft=0.3)
        first = p.piece()
        p.sunk = False
        p.stone(slab, 72, rough=0.5, chips=6.0, ash=0.5, surface="stone")
        p.lay(first, axis, degrees)
        p.lay(first, to=at)
    # THE BONES STICK OUT of it: every one has one part in the earth.
    p.number = len(how["slabs"])
    if how["skull"]:
        (x, y, up), looks, over = how["skull"]
        p.number += 1
        p.skull((x, y, top(x, y) + up), looks, over, 1.45, 300, pale=-0.12)
    for bone, (xa, ya, da), (xb, yb, db) in how["long"]:
        p.number += 1
        p.long_bone((xa, ya, top(xa, ya) + da), (xb, yb, top(xb, yb) + db), bone, 1.45, 90, rng.uniform(0, 360))
    for bone, (x, y, up), turned in how["thin"]:
        p.number += 1
        curved(p, bone, (x, y, top(x, y) + up), turned, 150 if bone in ("hip", "shoulder_scapula.r") else 56, 1.4)
    # ROOTS that were torn out with it.
    for _ in range(3):
        x, y = rng.uniform(-26, 26), rng.uniform(-HALF + 25, HALF - 25)
        way = [np.array((x, y, top(x, y) - 4))]
        lean = unit((np.sign(x) * rng.uniform(0.3, 1), rng.uniform(-1, 1), 1.1))
        for _ in range(3):
            way.append(way[-1] + lean * rng.uniform(5, 8))
            lean = unit(lean + rng.uniform(-0.7, 0.7, 3) - (0, 0, 0.55))
        before = len(p.colours)
        p.rope(way, 0.7, 5, count=5, surface="earth")
        for colour in p.colours[before:]:
            colour[:, 2] = 0.75
    p.number = 0
    return p.fixed(lambda c: c[:, 2] / 62)


def both_ridges():
    return {name: (ridge_piece(name), (150 * k - 75, 0, 0), NOWHERE) for k, name in enumerate(RIDGES)}


#: Twenty-four pieces side by side close into a ring of this radius.
RING = 24 * 2 * HALF / (2 * np.pi)


def in_a_ring():
    """Five of the twenty-four the game closes into a ring: the look has to hold, and no gap may open between two. One of them has the skull."""
    parts, both = {}, {name: ridge_piece(name) for name in RIDGES}
    for k in range(5):
        a = np.radians((k - 2) * 15)
        parts[f"ridge_{k}"] = (both["ridge_skull" if k == 1 else "ridge"], (RING * np.cos(a) - RING, RING * np.sin(a), 0), (0, 0, np.degrees(a) + (180 if k % 2 else 0)))
    return parts


# the slab --------------------------------------------------------------------------------------------------------------------

#: The slab along x and across it: the material of the game asks for both.
LONG, WIDE = grave_slab.LONG, grave_slab.WIDE
FIRST, UNDER_AT = grave_slab.FIRST, grave_slab.UNDER_AT


def slab_body(p, body, moved=None):
    """A body of the slab with the guard's own way of bending the light. Broken sides are shapes of their own, so that their edges stay sharp."""
    corners, looks, kind = np.array(body.corners), np.array(body.normals), np.array(body.kind)
    faces = np.array(body.faces)
    square = np.cross(corners[faces[:, 1]] - corners[faces[:, 0]], corners[faces[:, 2]] - corners[faces[:, 0]])
    way = unit(square)
    low, tall = p.strip("slab")
    stone, stone_tall = p.strip("stone")
    for number in sorted(set(kind.tolist())):
        here = faces[kind == number]
        used, index = np.unique(here, return_inverse=True)
        index = index.reshape(-1, 3)
        own, light = corners[used], looks[used]
        if number:
            light = np.zeros_like(own)
            for k in range(3):
                np.add.at(light, index[:, k], square[kind == number])
            light = unit(light)
        places, shade = [], np.zeros(len(own))
        for face, n in zip(index, way[kind == number], strict=True):
            q = own[face]
            if number == 0 and abs(n[2]) > 0.6:
                # HIS OWN PICTURE, seen straight onto the face and straight onto the underside.
                up = n[2] > 0
                u = (FIRST if up else UNDER_AT) + LONG / 2 + q[:, 0]
                v = tall / 2 + (q[:, 1] if up else -q[:, 1])
                places.append(np.column_stack((u / LONG_CM, low + v / LONG_CM)))
                shade[face] = 0.85 if up else 0.12
            else:
                along = np.array((-n[1], n[0])) / max(np.hypot(n[0], n[1]), 1e-6)
                along = along if abs(along).max() > 0.9 else np.sign(along) * (abs(along) == abs(along).max())
                u = (q[:, :2] @ along + 60 + 37 * number) % LONG_CM if number == 0 else q[:, :2] @ along + 60 + 9 * number
                if np.ptp(u) > LONG_CM / 2:
                    u = np.where(u < LONG_CM / 2, u + LONG_CM, u)
                places.append(np.column_stack((u / LONG_CM, stone + (6 + (number * 11) % 25 + q[:, 2]) / LONG_CM)))
                shade[face] = 0.35 if number else 0.5
        assert stone_tall > 40
        if moved is not None:
            own, light = moved(own), moved(light) - moved(np.zeros((1, 3)))
        p.add(own, [tuple(f) for f in index.tolist()], places, shade=np.clip(shade + 0.08 * noise(own, 9, 5), 0, 1))
        p.looks.append(light)


def along_it(c):
    return (c[:, 0] + LONG / 2) / LONG


def slab():
    p = Arms(1020)
    p.looks = []
    slab_body(p, grave_slab.whole())
    return {"slab": (p.fixed(along_it), NOWHERE, NOWHERE)}


def middle_of(body):
    """Where a piece's middle lies along the slab (0 at -x, 1 at +x) and across it (0 at -y, 1 at +y)."""
    c = np.array(body.corners)
    a, b, d = (c[[f[k] for f in body.faces]] for k in range(3))
    full = np.einsum("ij,ij->i", a, np.cross(b, d))
    x, y, _ = ((a + b + d) * full[:, None]).sum(0) / (4 * full.sum())
    return np.clip((x / LONG + 0.5, y / WIDE + 0.5), 0, 1)


def slab_broken(apart=0.0):
    """The ten pieces where they lay. `apart`, for a picture only: how far they have moved and tipped away from the middle."""

    def made():
        p = Arms(1021)
        p.looks = []
        rng = np.random.default_rng(12)
        at = []
        for k, body in enumerate(grave_slab.pieces()):
            p.number = k
            at.append(middle_of(body))
            middle = np.array(((at[-1][0] - 0.5) * LONG, (at[-1][1] - 0.5) * WIDE, 0))
            degrees, to = apart * rng.uniform(0.4, 1.0) * 34, middle * 0.45 * apart + (0, 0, apart * rng.uniform(6, 16))
            axis = np.cross(UP, middle + (3, 2, 0))
            slab_body(p, body, (lambda c, a=axis, d=degrees, t=to, m=middle: turn(c, a, d, m) + t) if apart else None)
        p.fixed(along_it)
        # ITS SECOND ROW says for every corner of a piece the same: where the piece's middle lies along the slab, and its number with where that lies across.
        p.second = np.concatenate([np.tile((at[k][0], k + 0.95 * at[k][1]), (len(c), 1)) for c, k in zip(p.corners, p.pieces, strict=True)])
        return {"slab_broken": (p, NOWHERE, NOWHERE)}

    return made


STATES = {
    "slab": (slab, 0.0),
    "slab_broken": (slab_broken(), 0.0),
    "burst": (slab_broken(1.0), 0.0),
    "bell": (lambda: {"bell": (bell(), (0, 0, 184), NOWHERE)}, 0.0),
    **{f"stone{k + 1}": (gravestone(k), 0.0) for k in range(3)},
    **{name: (lambda name=name: {name: (ridge_piece(name), NOWHERE, NOWHERE)}, 0.0) for name in RIDGES},
    "ridges": (both_ridges, 0.0),
    "ring": (in_a_ring, 0.0),
}
