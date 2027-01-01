"""The picture set `wood` of War's battlefield: boards, trunks, sawn ends, wickerwork and dug earth, for everything of wood that stands on it.

Made like the Void town's sets (`void_piece_take.py`): fine forms of the approved pictures' own makers and materials, seen straight from above.
Pictures: `wood_colour.png`, `wood_normal.png` (green up), `wood_orm.png` (red: how open to light, green: roughness, blue: HOW FAR MUD SPLASHES HERE,
ragged, 0 to 1; nothing of this set is metal). The mud itself is not in the pictures: a piece says at each corner how deep it stands in it.

    blender --background --factory-startup --python war_piece_set.py -- <folder> [panels]
    python war_piece_set.py <folder>                      then the mud's splashes, outside Blender
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_atlas as atlas  # noqa: E402
import void_piece_take as taking  # noqa: E402
import war_field_parts as own  # noqa: E402
from field import noise  # noqa: E402
from void_piece_atlas import WIDE, _blocks, _sheet, _stack, round_the  # noqa: E402
from void_town_parts import Heap, rocks  # noqa: E402

#: Boards: so many strips, each so high. A body keeps `EDGE` away from a strip's rim.
BOARDS, BOARD, EDGE = 8, 24.0, 0.7
#: Trunks unrolled: each strip is one trunk's way round and `OVER` more on both sides.
ROUND, OVER = (44.0, 44.0, 44.0, 72.0, 72.0), 1.5
DISC, DISCS = 26.0, 8
#: Wickerwork: stakes on the panel, height of a rod, how far it swings. The basket's panel holds two baskets.
HURDLE, BASKET = (12, 216.0, 6.75, 3.5), (28, 92.0, 5.75, 2.5)
EARTH = 130.0
PANELS = _stack(4.8, (("boards", BOARDS * BOARD), ("bark", sum(ROUND) + 2 * OVER * len(ROUND)), ("cut", DISC), ("basket", BASKET[1]), ("earth", EARTH)))
#: Squared timber, ropes that lie side by side, hides sewn together, hewn stone.
BEAMS, BEAM, ROPES, ROPE = 5, 30.0, 8, 3.75
PANELS |= _stack(414.4, (("hurdle", HURDLE[1]), ("beams", BEAMS * BEAM), ("rope", ROPES * ROPE), ("hide", 150.0), ("ball", 90.0)))


def strip_of(k):
    """Where trunk `k` begins on the panel `bark`."""
    return sum(ROUND[:k]) + OVER * (2 * k + 1)


def weave_grid(kind):
    """The light body that wears wickerwork, on its panel: u, v and height of its corners. Every rod swings on its own above, below the rods are one skin."""
    stakes, high, rod, swing = kind
    rows = round(high / rod)
    first = rows - 9
    u = np.arange(2 * stakes + 1) * WIDE / (2 * stakes)
    v = np.r_[np.linspace(0, first * high / rows, 3), (np.arange(first, rows) + 0.5) * high / rows, high]
    row = np.r_[np.full(3, -1), np.arange(first, rows), rows - 1]
    # THE SWING grows toward the top, so that one sees no line where the rods begin to stand out.
    share = np.clip((row - first + 2) / 7, 0, 1)
    z = 0.45 * swing * (1 - share) + share * swing * np.cos(np.pi * u / (WIDE / stakes))[:, None] * np.where(row % 2, 1, -1)[None] + 1.2
    z[:, -1] -= 1.5
    return np.broadcast_to(u[:, None], z.shape), np.broadcast_to(v[None], z.shape), z


def faces_of(n, m):
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    return np.stack((i, i + m, i + m + 1, i + 1), 1)


# the makers -----------------------------------------------------------------------------------------------------------------------


def boards(number):
    rng, out = np.random.default_rng(171), []
    _sheet(out, "planks", PANELS["boards"], -6)
    _blocks(out, "planks", 172, np.c_[np.full(BOARDS, WIDE / 2), (np.arange(BOARDS) + 0.5) * BOARD, np.full(BOARDS, -5.0)], np.tile((WIDE / 2 + 7, BOARD / 2 - 0.05, 5.0), (BOARDS, 1)),
            None, 0.9, 1.0, np.linspace(0.15, 0.9, BOARDS)[rng.permutation(BOARDS)], 12)
    return taking.of_blocks([h for h in out if len(h[1])], number)


def bark(number):
    """Each trunk unrolled; its grooves and knots are read on the trunk itself, so they close round it. Along it nothing comes again: 400 cm at most."""
    out, high = [], PANELS["bark"].high
    for k, c in enumerate(ROUND):
        low = 0.0 if k == 0 else strip_of(k) - OVER
        top = high if k == len(ROUND) - 1 else strip_of(k) + c + OVER
        v = np.arange(low - 6 * (k == 0), top + 0.01 + 6 * (k == len(ROUND) - 1), 0.75)
        v[-1] = max(v[-1], top)
        u, v = np.meshgrid(np.arange(-6, WIDE + 7, 1.0), v, indexing="ij")
        r, a = c / (2 * np.pi), 2 * np.pi * (v - strip_of(k)) / c
        p = np.stack((u, r * np.cos(a), r * np.sin(a)), -1).reshape(-1, 3)
        shift = np.array((700.0 * k, 311.0 * k, 90.0))
        z = r * (0.07 * noise(p * (0.4, 1, 1) + shift, 9, 4) + 0.15 * np.clip(noise(p + shift, 22, 6) - 0.40, 0, 1)) + 0.5 * noise(p * (0.08, 1, 1) + shift, 2.6, 5)
        out.append(taking.Fine("bark", np.stack((u.ravel(), v.ravel(), z), 1), faces_of(*u.shape), p + shift + 1000.0 * number,
                               {"tone": np.full(len(p), (0.20, 0.36, 0.05, 0.30, 0.12)[k]), "grain": p * (0.05, 1, 1) + shift}))
    return out


def cut(number):
    """Left sawn ends with their rings and cracks, right the long grain of an axe's cut."""
    out, rng = [], np.random.default_rng(173)
    for k in range(DISCS + 1):
        left, right = (k * DISC, (k + 1) * DISC) if k < DISCS else (DISCS * DISC, WIDE)
        u, v = np.meshgrid(np.arange(left - 6 * (k == 0), right + 0.01 + 6 * (k == DISCS), 0.5), np.arange(-6, DISC + 6.1, 0.5), indexing="ij")
        x, y = u - (left + DISC / 2), v - DISC / 2
        if k < DISCS:
            far = np.hypot(x - rng.uniform(-1.5, 1.5), y - rng.uniform(-1.5, 1.5)) + 0.7 * noise(np.stack((x, y, 0 * x + 50 * k), -1), 7, 3)
            a, z = np.arctan2(y, x), 0 * x
            for _ in range(rng.integers(2, 5)):
                off = np.abs(np.angle(np.exp(1j * (a - rng.uniform(-np.pi, np.pi) - 0.12 * np.sin(far * 0.3 + 1))))) * np.hypot(x, y)
                z = np.minimum(z, -1.4 * np.clip(1 - off / (0.25 + 0.05 * far), 0, 1))
            grain = np.stack((far * 1.3, a * 0.5, 0 * a + 37.0 * k), -1)
        else:
            z = 0.6 * noise(np.stack((u * 0.1, v, 0 * u), -1), 5, 5)
            grain = np.stack((u * 0.05, v, 0 * u), -1)
        z = z + 0.15 * noise(np.stack((u, v, 0 * u), -1), 2.0, 6)
        p = np.stack((u, v, z), -1).reshape(-1, 3)
        out.append(taking.Fine("cut", p, faces_of(*u.shape), p + 1000.0 * number, {"tone": np.full(len(p), rng.uniform(0.1, 0.8)), "grain": grain.reshape(-1, 3)}))
    return out


def _woven(number, name, kind, thick, seed):
    stakes, high, rod, swing = kind
    rng, made, rows, apart = np.random.default_rng(seed), Heap(), round(high / rod), WIDE / stakes
    x = np.arange(-1, stakes + 2) * apart
    # THE STAKES' DICE come again a panel's width on, as everything here does.
    lean = np.resize(rng.normal(0, 0.8, stakes), len(x) + 1)[[*range(stakes - 1, stakes), *range(stakes), 0, 1]]
    own.rods(made, "stake", rng, np.stack([np.c_[x + lean * s, np.full(len(x), y), np.zeros(len(x))] for s, y in ((-1, -9.0), (0, high / 2), (1, high + 9))], 1), np.full(len(x), thick * 1.05), 8,
             tone=np.resize(rng.random(stakes), stakes)[np.arange(-1, stakes + 2) % stakes])
    u = np.arange(-4, 4 * stakes + 5) * apart / 4
    k = np.arange(-1, rows + 1)
    z = swing * np.cos(np.pi * u / apart)[None] * np.where(k % 2, 1, -1)[:, None]
    flat = np.stack(np.broadcast_arrays(u[None], k[:, None] * 50.0, 0.0), -1)
    v = (k[:, None] + 0.5) * high / rows + 0.9 * noise(round_the(flat.reshape(-1, 3)) * 1.0, 45, 3).reshape(z.shape)
    own.rods(made, "rod", rng, np.stack((np.broadcast_to(u[None], z.shape), v, z), -1), rng.uniform(0.80, 1.14, len(k)) * thick, 8, ends=False)
    corners, faces, tone = made.all()
    lu, lv, lz = weave_grid(kind)
    low = (np.stack((lu, lv, lz), -1).reshape(-1, 3), faces_of(*lu.shape), None)
    return [_level(number, name, -swing - thick * 0.9, 1.0), taking.Fine("wicker", corners, faces, round_the(corners) + 1000.0 * number, {"tone": tone}, low)]


def hurdle(number):
    return _woven(number, "hurdle", HURDLE, 2.95, 174)


def basket(number):
    return _woven(number, "basket", BASKET, 2.55, 175)


def _level(number, name, depth, rough, step=1.0):
    u, v = np.meshgrid(np.arange(-6, WIDE + 7, step), np.arange(-6, PANELS[name].high + 7, step), indexing="ij")
    flat = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    at = round_the(flat)
    flat[:, 2] = depth + rough * (2.6 * noise(at, 30, 4) + 1.5 * noise(at, 11, 5) + 0.5 * noise(at, 3.6, 6))
    n = len(flat)
    return taking.Fine("mud", flat, faces_of(*u.shape), at + 1000.0 * number, {"wet": np.full(n, 0.30), "hollow": np.full(n, 0.08), "fresh": np.full(n, 0.95)})


def earth(number):
    """What was dug out of the trench: lumps in lumps, small stones."""
    rng, out, high = np.random.default_rng(176), [_level(number, "earth", -1.0, 1.5)], PANELS["earth"].high
    for look, many, size, most in (("mud", 420, 1.8, 7.5), ("rubble", 90, 0.9, 2.8)):
        made = Heap()
        s = np.clip(size * (rng.random(many) + 0.02) ** (-1 / 2.4), size, most)
        rocks(made, "clod", rng, np.c_[rng.uniform(0, WIDE, many), rng.uniform(-4, high + 4, many), 0.10 * s - 0.5], s, 4, 0.75, 9)
        corners, faces, tone = made.all()
        n = len(corners)
        for shift in (-WIDE, 0.0, WIDE):
            out.append(taking.Fine(look, corners + (shift, 0, 0), faces, round_the(corners) + 1000.0 * number, {"tone": tone, "wet": np.full(n, 0.25), "hollow": np.full(n, 0.2), "fresh": np.full(n, 0.95)}))
    return out


def beams(number):
    rng, out = np.random.default_rng(181), []
    _sheet(out, "planks", PANELS["beams"], -6)
    _blocks(out, "planks", 182, np.c_[np.full(BEAMS, WIDE / 2), (np.arange(BEAMS) + 0.5) * BEAM, np.full(BEAMS, -12.0)], np.tile((WIDE / 2 + 7, BEAM / 2 - 0.05, 12.0), (BEAMS, 1)),
            None, 1.2, 1.3, np.linspace(0.30, 0.9, BEAMS)[rng.permutation(BEAMS)], 12)
    return taking.of_blocks([h for h in out if len(h[1])], number)


def _flat(number, name, look, height, tone=0.5, step=0.5):
    u, v = np.meshgrid(np.arange(-6, WIDE + 7, step), np.arange(-6, PANELS[name].high + 6.1, step), indexing="ij")
    flat = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    at = round_the(flat)
    flat[:, 2] = height(at, flat[:, 0], flat[:, 1])
    return taking.Fine(look, flat, faces_of(*u.shape), at + 1000.0 * number, {"tone": np.full(len(flat), tone)})


def rope(number):
    """Ropes side by side, each of three strands laid round each other."""
    def height(p, u, v):
        k = np.floor(v / ROPE)
        y = (v / ROPE - k) * 2 - 1
        strand = np.abs(np.sin(np.pi * (u * WIDE / 400 * 0.32 + 0.9 * y + 0.37 * k)))
        return 1.9 * np.sqrt(np.clip(1 - y**2, 0, 1)) + 0.55 * strand * np.sqrt(np.clip(1 - y**2, 0, 1)) + 0.15 * noise(p, 1.4, 3)
    return [_flat(number, "rope", "rope", height, 0.5, 0.35)]


def hide(number):
    """Raw hides sewn to each other, hair side down: folds, stitches, a hem that stands up."""
    def height(p, u, v):
        line = 9 * noise(p * (1, 1, 0.3), 60, 51)
        x = (u + line) % 100.0
        seam = np.minimum(x, 100 - x)
        low = np.abs(v - 78 - 7 * noise(p * (1, 1, 0) + 400, 70, 52))
        seam = np.minimum(seam, low)
        stitch = np.where(seam < 3.2, np.clip(np.cos(2 * np.pi * (u + v) / 5.5), 0, 1) * 0.7, 0)
        return 3.2 * noise(p, 46, 53) + 1.5 * noise(p, 15, 54) + 0.4 * noise(p, 5, 55) - 1.5 * np.exp(-((seam / 1.5) ** 2)) + 0.9 * np.exp(-(((seam - 3.4) / 1.3) ** 2)) + stitch
    return [_flat(number, "hide", "leather", height)]


def ball(number):
    """The skin of hewn shot: chisel marks, flat places, a crack."""
    def height(p, u, v):
        return 1.3 * noise(p, 15, 61) + 0.8 * noise(p, 5, 62) + 0.3 * noise(p, 2, 63) - 1.6 * np.clip(0.05 - np.abs(noise(p, 60, 64)), 0, 1) / 0.05
    return [_flat(number, "ball", "ball", height)]


MAKERS = {"boards": boards, "bark": bark, "cut": cut, "basket": basket, "earth": earth, "hurdle": hurdle, "beams": beams, "rope": rope, "hide": hide, "ball": ball}


def raw_hide():
    """Undressed skins that have hung in the rain for weeks: grey and brown, each another beast's, a dull shine where they are wet."""
    from void_town_looks import Nodes, ao

    n = Nodes("leather")
    colour = n.mix((0.026, 0.021, 0.017), (0.088, 0.074, 0.060), n.fit(n.noise(5, 6, 0.7), 0.32, 0.70))
    colour = n.mix(colour, (0.100, 0.088, 0.074), n.fit(n.noise(62, 3), 0.50, 0.62, 0, 0.6))
    colour = n.mix(colour, (0.030, 0.021, 0.016), n.fit(n.noise(85, 2), 0.44, 0.38, 0, 0.7))
    n.set(Base_Color=n.mix(colour, (0.008, 0.006, 0.005), n.fit(ao(n, 6), 0.8, 0.3, 0, 0.8)), Roughness=n.fit(n.noise(4, 4), 0.35, 0.65, 0.55, 0.82), Normal=n.bump(n.noise(1.3, 5), 0.2))
    return n.material


def looks_of():
    import war_field_looks as looks
    from void_town_looks import stone, wood

    return {"planks": wood("planks", (0.052, 0.042, 0.033), (0.168, 0.144, 0.118)), "cut": wood("cut", (0.135, 0.104, 0.070), (0.330, 0.268, 0.188)), "bark": looks.bark(), "rope": looks.rope(), "leather": raw_hide(), "ball": stone("ball", (0.105, 0.102, 0.098), (0.255, 0.248, 0.236), dirty=0.7), "wicker": looks.wicker(),
            "mud": looks.ground(), "rubble": stone("rubble", (0.085, 0.078, 0.070), (0.235, 0.220, 0.200), dirty=0.8)}


def splashed(path, spare=()):
    """How far mud splashes, ragged, written into the blue of a set's third picture; `spare`: panels whose blue says something else."""
    from PIL import Image

    picture = np.array(Image.open(path).convert("RGB"))
    n, blue = atlas.POINTS, picture[..., 2].copy()
    u, v = (np.arange(n) + 0.5) / atlas.FINE, (np.arange(n)[::-1] + 0.5) / atlas.FINE
    part = [round_the(np.stack((*np.meshgrid(u[s] - left, v), np.zeros((n, n // 2))), -1).reshape(-1, 3)) for s, left in ((slice(0, n // 2), 4.8), (slice(n // 2, n), 414.4))]
    both = [(0.5 + 0.55 * (0.55 * noise(p, 22, 31) + 0.35 * noise(p, 8, 32) + 0.45 * noise(p, 3.2, 33))).reshape(n, n // 2) for p in part]
    picture[..., 2] = np.clip(np.hstack(both) * 255, 0, 255).astype(np.uint8)
    for p in spare:
        part = slice(round(n - (p.low + p.high) * atlas.FINE), round(n - p.low * atlas.FINE)), slice(round(p.left * atlas.FINE), round((p.left + p.wide) * atlas.FINE))
        picture[(*part, 2)] = blue[part]
    Image.fromarray(picture).save(path)


def splashes(folder):
    """What is done to the set `wood` after it was taken."""
    from PIL import Image

    splashed(folder / "wood_orm.png")
    n = atlas.POINTS
    # BARK: its dark furrows half as strong; on the pictures a trunk is grey and even from this far.
    from PIL import ImageFilter

    def soft(a, wide):
        return np.array(Image.fromarray(a.round().astype(np.uint8)).filter(ImageFilter.GaussianBlur(wide)), float)

    path, p = folder / "wood_colour.png", PANELS["bark"]
    picture = np.array(Image.open(path).convert("RGB"), float)
    part = slice(round(n - (p.low + p.high) * atlas.FINE), round(n - p.low * atlas.FINE)), slice(round(p.left * atlas.FINE), round((p.left + p.wide) * atlas.FINE))
    picture[part] = 0.5 * picture[part] + 0.5 * soft(picture[part], 14)
    # DUG EARTH: single pale grains shine like salt from above, so none is much lighter than what lies round it.
    p = PANELS["earth"]
    part = slice(round(n - (p.low + p.high) * atlas.FINE), round(n - p.low * atlas.FINE)), slice(round(p.left * atlas.FINE), round((p.left + p.wide) * atlas.FINE))
    picture[part] = np.minimum(picture[part], 1.16 * soft(picture[part], 9))
    Image.fromarray(picture.round().astype(np.uint8)).save(path)


if __name__ == "__main__":
    if "--" in sys.argv:
        folder, *only = sys.argv[sys.argv.index("--") + 1 :]
        where = pathlib.Path(folder)
        where.mkdir(parents=True, exist_ok=True)
        taking.take(where, "wood", PANELS, MAKERS, looks_of, only=only)
    else:
        splashes(pathlib.Path(sys.argv[1]))
