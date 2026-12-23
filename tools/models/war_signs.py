"""The models of War's signs: what an enemy carries so that the player sees that it bleeds, is slowed, is pinned, has lost armor or hits weaker.

    python blender_slot.py --background --factory-startup --python war_signs.py -- <folder of the pictures and models> --kit <own-models' folder>

What each means is in `docs/Skill_Looks.md`, "Twelve signs, each with one meaning". Five of the twelve are models: broken plates, earth on the
legs, iron into the floor, leather ends, torn banner cloth; the open cut belongs to the dark drops. Machines are in `war_machines.py`; the
rest is dust, sparks, a pose and a stripe on the body, which need no model.

EVERY SIGN IS MADE OF PIECES, AND EACH PIECE KNOWS WHERE IT HANGS. The material moves them, so that the game tells a sign once when it comes
and once when it goes. Each corner therefore carries, beside its place in the pictures:

- second pair: the number of its piece, and how far it is from where the piece hangs, from 0 to 1;
- third pair: where the piece hangs, x and y, in meters;
- fourth pair: where it hangs, z, in meters, and the direction in which the piece faces, in turns from +x.

The pieces are counted in the order in which they come: three plates mean pieces 0, 1 and 2, and earth up to the knee means the pieces below it.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_machines_more import around, bolt_model  # noqa: E402
from war_parts import LONG_CM, Pile, turn, unit  # noqa: E402

UP, AHEAD, LEFT, ZERO = (0, 0, 1), (1, 0, 0), (0, 1, 0), (0, 0, 0)


class Pieces(Pile):
    """A pile whose parts each belong to a piece."""

    def __init__(self, seed):
        super().__init__(seed)
        self.pieces, self.now = [], (0, np.zeros(3), 1.0, 0.0)

    def piece(self, number, hangs, reach, faces=0.0):
        """What is added from now on belongs to this piece. `reach`: how far in cm its farthest corner is from where it hangs."""
        self.now = (number, np.asarray(hangs, float), float(reach), faces / 360)

    def add(self, corners, faces, places, held=None, wear=None, shade=None):
        super().add(corners, faces, places, held, wear, shade)
        number, hangs, reach, facing = self.now
        corners = np.asarray(corners, float)
        far = np.clip(np.linalg.norm(corners - hangs, axis=1) / reach, 0, 1)
        for face in faces:
            told = [(number, far[j], hangs[0] / 100, hangs[1] / 100, hangs[2] / 100, facing) for j in face]
            self.pieces.append(np.array(told))

    def rivet(self, at, out, radius=1.1, sides=5):
        super().rivet(at, out, radius, sides)
        # ITS HEAD is one more face, laid on corners that were already there.
        self.pieces.append(np.repeat(self.pieces[-1][:1], sides, 0))


def slab(pile, middle, out, tall, wide, thick, surface, bulge=2.0):
    """A broken plate: many-cornered, bent round the body, its edges torn. `tall` is its axis, `out` where it faces."""
    out, tall = unit(out), np.asarray(tall, float)
    high = np.linalg.norm(tall)
    up = tall / high
    side = np.cross(up, out)
    n = 10
    a = np.arange(n) / n * 2 * np.pi + pile.rng.uniform(-0.17, 0.17, n)
    far = np.maximum(np.abs(np.cos(a)), np.abs(np.sin(a))) ** -0.8 * pile.rng.uniform(0.78, 1.08, n)
    # ONE BITE out of the edge: where it tore loose.
    far[pile.rng.integers(n)] *= 0.55
    x, y = np.cos(a) * far * wide / 2, np.sin(a) * far * high / 2
    rings = []
    for lift, share in ((-thick / 2, 0.97), (thick * 0.2, 1.0), (thick / 2, 0.88 if surface == "iron" else 0.90)):
        bent = -bulge * (x * share / (wide / 2)) ** 2
        rings.append(np.asarray(middle) + side * (x * share)[:, None] + up * (y * share)[:, None] + out * (lift + bent)[:, None])
    rings = np.array(rings)
    # A RIDGE in the middle, so that light breaks on it.
    heart = np.asarray(middle) + out * (thick * 0.5 + bulge * 0.35)
    corners = np.vstack((rings.reshape(-1, 3), heart[None], (np.asarray(middle) - out * thick * 0.4)[None]))
    faces = [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(2) for j in range(n)]
    faces += [(2 * n + j, 2 * n + (j + 1) % n, 3 * n) for j in range(n)] + [((j + 1) % n, j, 3 * n + 1) for j in range(n)]
    low, high_cm = pile.strip(surface)
    flat = np.column_stack(((corners - middle) @ up, (corners - middle) @ side))
    flat = flat * min(1.0, high_cm / np.ptp(flat[:, 1]))
    flat = np.column_stack(((flat[:, 0] + pile.rng.uniform(0, 200)) / LONG_CM, low + (flat[:, 1] - flat[:, 1].min()) / LONG_CM))
    places = [flat[list(f)] for f in faces]
    if surface == "iron":
        # THE BREAK IS BARE BRIGHT METAL IN PLACES, or a plate of dark iron is lost on a body of dark iron. All round it looked drawn on.
        bare = pile.strip("steel")[0] - low  # noqa: B005 -- a strip of the picture
        places[:2 * n] = [a * (1, min(1.0, 11 / high_cm)) + (0, low * (1 - min(1.0, 11 / high_cm)) + bare) 
                          if pile.rng.uniform() < 0.62 else a for a in places[:2 * n]]
    pile.add(corners, faces, places, wear=[1] * n + [1] * n + [0.25] * n + [0] * n)


def plates(kind, seed):
    """Eight plates of one kind round chest and shoulders, 14 to 22 cm because smaller ones are lost at 8 m, each hanging by its upper edge. For a chest 34 cm wide."""
    p = Pieces(seed)
    surface = {"Iron": "iron", "Hide": "leather", "Shell": "shell"}[kind]
    # IN FRONT AND ON TOP FIRST: from above, a plate at the waist is hidden by the chest.
    places = ((24, 41, 17, 21), (-30, 37, 16, 20), (98, 47, 20, 19), (-102, 46, 19, 20), (172, 42, 18, 22), (58, 26, 14, 18), (-66, 24, 15, 17), (-148, 24, 14, 19))
    for k, (degrees, high, wide, tall) in enumerate(places):
        shoulder = high > 42
        out = unit(around(degrees, 1, 0.55 if shoulder else 0.15))
        hang = around(degrees, 15 + 3 * abs(np.sin(np.radians(degrees))), high)
        # IT HAS TORN LOOSE and stands off at its lower end.
        down = unit(np.cross(out, np.cross((0, 0, -1), out)) + out * p.rng.uniform(0.3, 0.6))
        down = turn(down, out, p.rng.uniform(-24, 24))
        size = p.rng.uniform(0.85, 1.12)
        p.piece(k, hang, tall * size * 1.1, degrees)
        slab(p, hang + down * tall * size * 0.5 + out * 1.6, out, -down * tall * size, wide * size, {"Iron": 1.1, "Hide": 1.6, "Shell": 2.0}[kind],
             surface, {"Iron": 1.6, "Hide": 2.6, "Shell": 3.4}[kind])
        if kind == "Iron":
            p.rivet(hang + out * 1.9 + down * 2.4, out, 1.3)
        elif k % 2 == 0:
            # TORN SKIN still holds it.
            p.beam([hang - down * 3, hang + down * 4 + out * 1.4], (3.4, 1.6), 0.7, out, "leather", "leather", cut=0.15, every=5, rough=0.2)
    return {"Plates" + kind: (p, ZERO)}


def ball():
    """A round body of 80 triangles, one cm in radius."""
    g = (1 + 5**0.5) / 2
    c = [tuple(unit(np.array(p, float))) for p in ((-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g), (0, -1, -g), (0, 1, -g), (g, 0, -1),
                                                    (g, 0, 1), (-g, 0, -1), (-g, 0, 1))]
    faces, middles = [], {}

    def middle(a, b):
        key = (min(a, b), max(a, b))
        if key not in middles:
            middles[key] = len(c)
            c.append(tuple(unit(np.add(c[a], c[b]))))
        return middles[key]

    for a, b, d in ((0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4),
                    (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)):
        x, y, z = middle(a, b), middle(b, d), middle(d, a)
        faces += [(a, x, z), (b, y, x), (d, z, y), (x, y, z)]
    return np.array(c), faces


BALL = ball()


def lump(p, at, degrees, wide, high, deep):
    """Clay pressed onto a leg: round, wider than it stands out, dark where it meets its neighbors. The side that lies on the leg is left out."""
    d, faces = BALL
    d = turn(d, UP, p.rng.uniform(0, 360))
    out, side = around(degrees, 1, 0), around(degrees + 90, 1, 0)
    # A FEW BROAD DENTS, from hands and boots, no corners.
    swell = 1 + sum(p.rng.uniform(0.05, 0.13) * np.sin(2.6 * d @ unit(p.rng.normal(size=3)) + p.rng.uniform(0, 6)) for _ in range(3))
    x, y, z = d[:, 0] * swell * deep, d[:, 1] * swell * wide, d[:, 2] * swell * high
    corners = np.asarray(at) + out * x[:, None] + side * y[:, None] + np.array(UP) * z[:, None]
    faces = [f for f in faces if d[list(f), 0].mean() > -0.12]
    low, tall = p.strip("earth")
    # THE PICTURE RUNS OVER THE LUMP without a break, laid on from in front and stretched a little at its sides.
    u = (np.arcsin(np.clip(d[:, 1], -1, 1)) * wide + p.rng.uniform(0, 200)) / LONG_CM
    v = np.arcsin(np.clip(d[:, 2], -1, 1)) * high
    v = low + (v - v.min() + p.rng.uniform(0, max(tall - np.ptp(v), 0))) * min(1, tall / np.ptp(v)) / LONG_CM
    uv = np.column_stack((u, v))
    shade = np.clip(0.02 + 0.88 * np.clip(d[:, 0], 0, 1) ** 0.7 + 0.14 * d[:, 2] + p.rng.uniform(-0.1, 0.1), 0, 1)
    p.add(corners, faces, [uv[list(f)] for f in faces], shade=shade)


def earth_on_a_leg(seed=421):
    """Clay packed on a leg that stands upright, 11 cm thick. The shin's model has the ankle (pieces 0 to 4) and the knee (5 to 11); the thigh has its own."""
    made = {}
    for name, bands in (("EarthShin", ((6, 5, 8.2), (20, 4, 7.6), (35, 3, 7.6))), ("EarthThigh", ((8, 4, 8.4), (23, 4, 8.8)))):
        p = Pieces(seed)
        seed += 1
        k = 0
        for up, many, high in bands:
            first = p.rng.uniform(0, 360)
            for i in range(many):
                degrees = first + 360 * i / many + p.rng.uniform(-9, 9)
                at = around(degrees, 5.2, up + p.rng.uniform(-2.5, 2.5))
                # THEY MEET ALL ROUND: as wide as the band leaves for each, and a little more.
                wide = 11 * np.tan(np.pi / max(many, 3.6)) * p.rng.uniform(0.86, 1.06)
                p.piece(k, around(degrees, 5, at[2]), 15, degrees)
                lump(p, at, degrees, wide, high * p.rng.uniform(0.9, 1.15), p.rng.uniform(7.2, 9.2))
                if k % 2 == 0:
                    # A STONE pressed into the clay.
                    b = degrees + p.rng.uniform(-28, 28)
                    super(Pieces, p).clod(around(b, 12.4, at[2] + p.rng.uniform(-3, 4)), p.rng.uniform(1.3, 2.0), "rust", 0.8)
                else:
                    # A TORN ROOT hangs out of it.
                    b = degrees + p.rng.uniform(-22, 22)
                    root = [around(b, 11, at[2] + 1), around(b + 7, 15.5, at[2] + 1.5), around(b + 13, 17.5, at[2] - 4), around(b + 11, 18.5, at[2] - 9)]
                    p.rope(root, 0.55, 3, count=5, surface="oak")
                k += 1
        if name == "EarthShin":
            p.piece(0, ZERO, 26)
            p.heap(ZERO, 19, 4.5, 14, 3, 4)
        made[name] = (p, ZERO)
    return made


def iron_in_the_floor(seed=441):
    """A bolt, a stake and a spike, each driven through foot or body into the floor and leaning. Piece 0 is the iron, piece 1 the broken floor."""
    made = {}
    for k, name in enumerate(("Bolt", "Stake", "Spike")):
        p = Pieces(seed + k)
        lean = unit((0.5, 0.10 * (k - 1), 1))
        p.piece(0, ZERO, (84, 100, 74)[k])
        if name == "Bolt":
            bolt_model(p, lean * 78, -lean * 14, 4.2, 13, 2)
            p.coil(lean * 60, lean, 4, 3.0, 2, 0.9, 4, 7)
        elif name == "Stake":
            p.beam([lean * -12, lean * 34, lean * 90], (4.4, 8.4, 9.4), (4.4, 8.4, 9.0), LEFT, cut=2.0, every=16, rough=0.7, chips=0.5)
            p.band(lean * 80, lean, 9.4, 9.2, 5, 0.8, LEFT)
            p.blade([lean * 16, lean * 4, -lean * 16], (8.6, 7.2, 0.4), 6.4, LEFT, 3, both=True, surface="iron")
        else:
            p.iron([-lean * 14, lean * 20, lean * 64], (1.2, 6.0, 7.0), (1.2, 6.0, 7.0), AHEAD, 0.8, 12, 0.25)
            p.turned(lean * 63, lean, [(0, 7.2), (3, 8.4), (6, 5)], around=8)
            p.hoop(lean * 50, lean, 4.8, 1.4, 3.4, 10, "rust")
        p.piece(1, ZERO, 22)
        p.heap(ZERO, 15, 5, 13, 7, 3)
        made["Iron" + name] = (p, ZERO)
    return made


def hanging(p, columns, s, laid, length, shade, wear):
    """One face of a strip: its columns from left to right, each a row of points from above to below."""
    many, rows = len(columns), len(s)
    corners = np.stack(columns, 1).reshape(-1, 3)
    faces = [(i * many + j, i * many + j + 1, (i + 1) * many + j + 1, (i + 1) * many + j) for i in range(rows - 1) for j in range(many - 1)]
    u, low, v0, wide = laid
    across = [float(np.linalg.norm(c[0] - columns[0][0]) / np.linalg.norm(columns[-1][0] - columns[0][0])) for c in columns]
    uv = np.array([((u + length * s[i]) / LONG_CM, low + (v0 + wide * across[j]) / LONG_CM) for i in range(rows) for j in range(many)])
    p.add(corners, faces, [uv[list(f)] for f in faces], np.repeat(s, many), wear=list(wear) * (rows - 1), shade=np.repeat(shade, many))


def ends(name, surface, long, wide, seed, many=3, round_cm=5.2):
    """A band wound round an arm that lies along +x, 0 to 22 cm, and torn ends hanging from it to the floor. Piece 0 is the winding, 1 to 3 the ends."""
    p = Pieces(seed)
    p.piece(0, ZERO, 24)
    n = 34
    # THE BANNER'S CLOTH goes round twice, broad; the leather more often, narrow.
    a = np.linspace(0, (2.2 if surface == "cloth" else 3.4) * 2 * np.pi, n)
    for along, lift in ((0.0, 0.0), (0.45, 0.35)):
        x = np.linspace(1, 21, n) + along * 6
        r = round_cm + 0.5 + lift + 0.25 * np.sin(a * 2.3)
        way = np.column_stack((x, np.cos(a) * r, np.sin(a) * r))
        out = unit(np.column_stack((0 * x, np.cos(a), np.sin(a))))
        ahead = unit(np.gradient(way, axis=0))
        side = np.cross(ahead, out)
        half = (11 if surface == "cloth" else 6.4) * 0.5 * (1 + 0.12 * np.sin(a * 1.7 + along))
        rings = way[:, None] + side[:, None] * (half[:, None] * np.array((-1, 1, 1, -1)))[..., None] + out[:, None] * np.array((-0.25, -0.25, 0.3, 0.3))[None, :, None]
        p.loft(rings, surface, surface, own_sides=True, wear=[0, 1, 0, 1])
        if surface == "cloth":
            # AS LIGHT AS THE LOWER THIRD OF THE BANNER: it is the sign the player looks for on their own arm.
            for colour in p.colours:
                colour[:, 2] = 1.0
            break
    for k in range(many):
        x, y = 4 + 14 * k / max(many - 1, 1), (-1) ** k * round_cm * (0.7 if surface == "cloth" else 1.15)
        # LEATHER IS STIFF AND STANDS OFF: hanging straight down it lies in the shadow of the arm and is seen from above only as an edge.
        length = long * (1.0, 0.72, 0.86, 0.6)[k] * p.rng.uniform(0.92, 1.08)
        at = np.array((x, y, -round_cm * 0.7))
        p.piece(k + 1, at, length * 1.05, 90 if y > 0 else -90)
        rows = 12
        s = np.linspace(0, 1, rows)
        phase = p.rng.uniform(0, 6, 2)
        way = at + np.column_stack((3.0 * s * np.sin(3.2 * s + phase[0]), np.sign(y) * (2.5 * np.sin(np.pi * s * 1.4) + (30 * s**2 if surface == "cloth" else 24 * s)), -length * s))
        turned = np.cumsum(np.concatenate(([0], p.rng.uniform(*((-0.13, 0.13) if surface == "cloth" else (-0.16, 0.30)), rows - 1)))) + phase[1] * 0.2
        side = np.column_stack((np.cos(turned), np.sin(turned), 0 * s))
        half = wide * 0.5 * (1.05 - 0.35 * s) * (1 + p.rng.uniform(-0.12, 0.12, rows))
        # THE END IS TORN to two points of unequal length.
        left, right = way - side * half[:, None], way + side * half[:, None]
        middle = way.copy()
        left[-1] -= (0, 0, 4.5)
        right[-1] += (0, 0, 2.0)
        middle[-1] += (0, 0, 6.5)
        low, tall = p.strip(surface)
        u, v0 = p.rng.uniform(0, 200), p.rng.uniform(0, max(tall - wide, 0))
        if surface == "cloth":
            hanging(p, (left, middle, right), s, (u, low, v0, min(wide, tall)), length, np.clip(0.92 + 0.3 * s, 0, 1), (0, 0))
            continue
        # LEATHER HAS LIGHT CUT EDGES AND A PALE, UNDYED INNER SIDE (its material gives it that), or it is lost on a dark body. Two of the ends hang
        # with that side outward. The leather itself is dark, so it is rubbed light over its whole width, as the winding is.
        cut = 0.17
        columns = (left, left + (middle - left) * 2 * cut, middle, right + (middle - right) * 2 * cut, right)
        hanging(p, columns[::-1] if k != 1 else columns, s, (u, low, v0, min(wide, tall)), length, 0.5 + 0.5 * s, (1, 0.7, 0.7, 1))
    return {name: (p, ZERO)}


def open_cut(seed=481):
    """An open cut on a flat of hide, 30 cm long, facing +x: torn lips round a wet, dark gap. The red of the corner colour says how deep; 0 is the hide."""
    p = Pieces(seed)
    p.piece(0, ZERO, 16)
    n = 15
    s = np.linspace(-1, 1, n)
    line = np.column_stack((0 * s, 1.1 * np.sin(s * 2.4) + p.rng.uniform(-0.25, 0.25, n), 15 * s))
    open_ = 3.4 * (1 - np.abs(s) ** 2.4) * p.rng.uniform(0.75, 1.15, n)
    rows = []
    for across, lift, depth in ((-1.0, 0.0, 0.25), (-1.0, 0.75, 0.0), (0.0, -1.5, 1.0), (1.0, 0.75, 0.0), (1.0, 0.0, 0.25)):
        out = np.sign(across) * (2.2 if lift == 0.0 else 0.0) * (1 - np.abs(s) ** 3)
        rows.append((line + np.column_stack((lift * (1 - np.abs(s) ** 2), across * open_ + out, 0 * s)), np.full(n, depth)))
    corners = np.stack([r[0] for r in rows], 1).reshape(-1, 3)
    deep = np.stack([r[1] for r in rows], 1).reshape(-1)
    faces = [(i * 5 + j, i * 5 + j + 1, (i + 1) * 5 + j + 1, (i + 1) * 5 + j) for i in range(n - 1) for j in range(4)]
    low, _ = Pile.strip("leather")  # noqa: B005 -- a strip of the picture, not of a text
    uv = np.column_stack((corners[:, 2] / LONG_CM + 0.4, low + 0.02 + corners[:, 1] / LONG_CM))
    p.add(corners, faces, [uv[list(f)] for f in faces], deep)
    return {"OpenCut": (p, ZERO)}


def signs():
    made = {}
    for k, kind in enumerate(("Iron", "Hide", "Shell")):
        made |= plates(kind, 401 + k)
    return (made | earth_on_a_leg() | iron_in_the_floor() | ends("LeatherEnds", "leather", 77, 8, 461) | ends("BannerStrips", "cloth", 100, 18, 471, 2)
            | open_cut())


#: The most triangles each may have. Twelve enemies may carry one each, and the shin is there twice for each enemy.
MOST = {"PlatesIron": 800, "PlatesHide": 800, "PlatesShell": 800, "EarthShin": 1200, "EarthThigh": 700, "IronBolt": 600, "IronStake": 600, "IronSpike": 600,
        "LeatherEnds": 1100, "BannerStrips": 500, "OpenCut": 150}

FRONT = -90
#: The plain figures of the picture: where each stands and what it carries: a sign, where on the body, which way that turns (degrees about z), along
#: which way it lies (only what is wound round an arm), and how many of its pieces.
FIGURES = [
    ((-330, 130), [("PlatesIron", (0, 0, 98), FRONT, None, 3)]),
    ((-200, 130), [("PlatesHide", (0, 0, 98), FRONT, None, 5)]),
    ((-70, 130), [("PlatesShell", (0, 0, 98), FRONT, None, 8)]),
    ((60, 130), [("EarthShin", (s * 11, 0, 0), 40 * s, None, 5) for s in (-1, 1)]),
    ((190, 130), [("EarthShin", (s * 11, 0, 0), 40 * s, None, 12) for s in (-1, 1)]),
    ((320, 130), [("EarthShin", (s * 11, 0, 0), 40 * s, None, 12) for s in (-1, 1)] + [("EarthThigh", (s * 10, 0, 50), 40 * s, None, 8) for s in (-1, 1)]),
    ((-330, -100), [("IronBolt", (-11, -6, 0), FRONT - 30, None, 2)]),
    ((-200, -100), [("IronStake", (-11, -6, 0), FRONT - 45, None, 2)]),
    ((-70, -100), [("IronSpike", (11, -6, 0), FRONT + 30, None, 2)]),
    ((60, -100), [("LeatherEnds", (s * 25, 0, 111), 0, (s * 3.0, 0, -22), 4) for s in (-1, 1)]),
    ((190, -100), [("BannerStrips", (25, 0, 111), 0, (3.0, 0, -22), 3)]),
    ((320, -100), [("OpenCut", (3, -17.5, 124), FRONT, None, 1)]),
]


class Placed:
    """One sign as it sits on a figure: moved, turned, and only its first pieces."""

    def __init__(self, pile, at, degrees, along, many):
        corners, faces, places, colours = pile.done()
        corners, at = turn(corners, UP, degrees) + 0.0, np.asarray(at, float)
        if along is not None:
            # THE WINDING LIES ALONG THE ARM, its ends hang to the floor all the same.
            axis = np.cross(AHEAD, unit(along))
            lean = np.degrees(np.arccos(np.clip(unit(along) @ np.array(AHEAD), -1, 1)))
            for face, told in zip(faces, pile.pieces, strict=True):
                hang = told[0, 2:5] * 100
                for j in face:
                    corners[j] = turn(pile_corner(pile, j)[None], unit(axis), lean)[0] if told[0, 0] == 0 else (
                        turn(hang[None], unit(axis), lean)[0] + pile_corner(pile, j) - hang)
        kept = [k for k, told in enumerate(pile.pieces) if told[0, 0] < many]
        self.told = corners + at, [faces[k] for k in kept], [places[k] for k in kept], [colours[k] for k in kept]

    def done(self):
        return self.told


def pile_corner(pile, j):
    if not hasattr(pile, "whole"):
        pile.whole = np.vstack(pile.corners)
    return pile.whole[j]


def shown():
    """Everything in the picture: its name, itself, and the place of the figure that carries it."""
    made = signs()
    return [(name, Placed(made[name][0], at, degrees, along, many), where) for where, carried in FIGURES for name, at, degrees, along, many in carried]


def count():
    for name, (pile, _) in signs().items():
        low, high = pile.size()
        print(f"{name}: {pile.triangles()} triangles of {MOST[name]}, {int(max(p[:, 0].max() for p in pile.pieces)) + 1} pieces, {np.round(high - low)} cm")


def sharp_at(name):
    """Clay is round: its faces run into each other. All else has edges."""
    return 80 if name.startswith("Earth") else 38


def told_apart(thing, pile):
    """Gives a model the three pairs of numbers by which its material moves each piece."""
    told = np.vstack(pile.pieces)
    for k, name in enumerate(("Piece", "HangsXY", "HangsZFaces")):
        thing.data.uv_layers.new(name=name).data.foreach_set("uv", told[:, 2 * k:2 * k + 2].astype(np.float32).ravel())


def wet():
    """The open cut: dark, wet, red only in its depth."""
    from blender_kit import Nodes

    n = Nodes("cut")
    corner = n.tree.nodes.new("ShaderNodeVertexColor")
    corner.layer_name = "Color"
    split = n.tree.nodes.new("ShaderNodeSeparateColor")
    n.put(split.inputs[0], corner.outputs[0])
    n.set(Base_Color=n.mix((0.060, 0.018, 0.013), (0.034, 0.0022, 0.0016), split.outputs[0]), Roughness=0.24, Metallic=0.0)
    return n.material


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder = pathlib.Path(arguments[0]).resolve()
    sys.path.append(arguments[arguments.index("--kit") + 1])
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
    import war_machines as machines
    import war_sign_moves as moves
    from blender_kit import Nodes, camera, fresh_scene, game_camera, person, use_graphics_card

    fresh_scene()
    war, cloth = machines.surface(folder), machines.surface(folder, True)
    made_of = {"LeatherEnds": machines.surface(folder, True, moves.PALE), "BannerStrips": cloth, "OpenCut": wet()}
    for name, (pile, middle) in signs().items():
        thing = machines.build(name, pile, np.asarray(middle, float), made_of.get(name, war), sharp_at(name))
        told_apart(thing, pile)
        machines.save_fbx(thing, folder)
        thing.hide_render = True
    for k, (name, pile, (x, y)) in enumerate(shown()):
        machines.build(f"shown{k}", pile, np.zeros(3), made_of.get(name, war), sharp_at(name)).location = (x, y, 0)
    people = [thing for (x, y), _ in FIGURES for thing in person(place=(x, y, 0))]
    machines.dark_floor()
    use_graphics_card(96)
    machines.two_lamps()
    game_camera(800, (0, 0, 90))
    machines.taken(folder, "signs_game", (2560, 1440))
    for name, eye, at in (("signs_near_1", (-200, -190, 260), (-200, 130, 90)), ("signs_near_2", (190, -190, 260), (190, 130, 50)),
                          ("signs_near_3", (-200, -420, 260), (-200, -100, 40)), ("signs_near_4", (190, -420, 260), (190, -100, 90))):
        camera(eye, at, 62)
        machines.taken(folder, name, (1600, 1000))
    # AND ON DARK BODIES, because most of what stands in War's dungeons is dark iron or black hide.
    dark = Nodes("dark body")
    dark.set(Base_Color=(0.022, 0.021, 0.022), Roughness=0.6, Metallic=0.0)
    for thing in people:
        thing.data.materials[0] = dark.material
    game_camera(800, (0, 0, 90))
    machines.taken(folder, "signs_dark_game", (2560, 1440))
    camera((-200, -190, 260), (-200, 130, 90), 62)
    machines.taken(folder, "signs_dark_near", (1600, 1000))


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
