"""The set of pictures of the small things of the Void's town (`things_*.png`, 2048): timber, staves with their hoops, cloth, setts, earth, rock, stones.

    blender --background --factory-startup --python void_piece_thing_set.py -- <folder> [panel ...]

Each panel is made by the approved scene's own makers and looks and is taken from straight above, as in `void_piece_chapel.py`.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_atlas as houses  # noqa: E402
import void_piece_take as taking  # noqa: E402
import void_town_parts as parts  # noqa: E402
from field import noise, ridges, shards  # noqa: E402
from void_piece_atlas import WIDE, _blocks, _sheet, _stack, round_the  # noqa: E402
from void_town_parts import Heap, rocks  # noqa: E402

#: How far a body may reach over a panel's rim (cm): the pictures go on that far.
RIM_IN = 3.9
BOARDS, BOARD = 6, 17.0
#: Two barrels side by side, each of so many staves.
STAVES, STAVE_HIGH = 17, 92.0
ROUND_ONE = WIDE / 2
HOOPS = (-0.80, -0.34, 0.34, 0.80)
CLOTH, CLOTH_HIGH = 280.0, 196.0
CELL, CELLS = (50.0, 24.0), (8, 6)
SLATE, SLATES = (50.0, 46.0), (8, 2)
SETTS_HIGH, EARTH_HIGH, ROCK_HIGH, BOWL_HIGH = 200.0, 150.0, 190.0, 110.0
PANELS = _stack(4.8, (("boards", BOARDS * BOARD), ("staves", STAVE_HIGH), ("cloth", CLOTH_HIGH), ("setts", SETTS_HIGH), ("earth", EARTH_HIGH), ("iron", 20.0)))
PANELS |= _stack(414.4, (("rock", ROCK_HIGH), ("stones", CELLS[1] * CELL[1]), ("gravel", 100.0), ("slates", SLATES[1] * SLATE[1]), ("bowl", BOWL_HIGH), ("grass", 46.0), ("ash", 60.0)))


def _setts():
    """The cells of the paving: left, right, low, high. A row's last stone is its first one again, 400 cm on."""
    rng, high = np.random.default_rng(6107), []
    while sum(high) < SETTS_HIGH - 7:
        high.append(rng.uniform(9.5, 14.5))
    lines = np.r_[0, np.cumsum(high)] * SETTS_HIGH / sum(high)
    out = []
    for low, top in zip(lines[:-1], lines[1:], strict=True):
        cuts = houses._cuts(rng, 9, 24) + rng.uniform(0, 9)
        out += [(a, b, low, top) for a, b in zip(cuts[:-1], cuts[1:], strict=True)]
    return np.array(out)


SETTS = _setts()


# the makers -----------------------------------------------------------------------------------------------------------------------


def _again(heaps, heap, look):
    """A heap once more on each side of the panel, the very same dice."""
    corners, faces, tone = heap.all()
    for shift in (-WIDE, 0.0, WIDE):
        heaps.append((look, corners + (shift, 0, 0), faces, tone, corners, None))


def _level(number, name, look, height, tone=0.6, step=1.0, left=0.0, wide=WIDE, flat=False):
    """A stretch of a panel as one surface: `height(places, u, v)`. `flat`: its formulas read it level and not on a cylinder."""
    rim = houses.RIM + 2
    u, v = np.meshgrid(np.arange(left - rim, left + wide + rim, step), np.arange(-rim, PANELS[name].high + rim, step), indexing="ij")
    p = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    at = (lambda q: q) if flat else round_the
    p[:, 2] = height(at(p), p[:, 0], p[:, 1])
    n, m = u.shape
    i = np.arange((n - 1) * m).reshape(n - 1, m)[:, :-1].ravel()
    shade = np.full(len(p), tone) if np.isscalar(tone) else tone(at(p), p[:, 0], p[:, 1])
    where = at(p)
    return taking.Fine(look, p, np.stack((i, i + m, i + m + 1, i + 1), 1), where + 1000.0 * number * (not flat), {"tone": shade, "void": np.zeros(len(p))})


def _told(heaps, number):
    """As `Fine`, without the sides on which nothing comes again."""
    return taking.of_blocks([h for h in heaps if len(h[1])], number)


def boards(number):
    rng, out = np.random.default_rng(71), []
    _sheet(out, "planks", PANELS["boards"], -6)
    _blocks(out, "planks", 72, np.c_[np.full(BOARDS, WIDE / 2), (np.arange(BOARDS) + 0.5) * BOARD, np.full(BOARDS, -5.0)], np.tile((WIDE / 2 + 7, BOARD / 2 - 0.1, 5.0), (BOARDS, 1)),
            None, 0.8, 1.2, np.linspace(0.15, 0.95, BOARDS)[rng.permutation(BOARDS)], 12)
    return _told(out, number)


def staves(number):
    """Two barrels unrolled, standing, with their hoops."""
    rng, out = np.random.default_rng(73), []
    n, wide = 2 * STAVES, WIDE / (2 * STAVES)
    _sheet(out, "planks", PANELS["staves"], -5)
    _blocks(out, "planks", 74, np.c_[(np.arange(n) + 0.5) * wide, np.full(n, STAVE_HIGH / 2), rng.normal(-4, 0.25, n)], np.tile((wide / 2 - 0.12, STAVE_HIGH / 2 + 7, 4.0), (n, 1)), None, 1.3, 0.7,
            rng.uniform(0.2, 0.9, n), 12)
    for k, z in enumerate(HOOPS):
        for b in (0, 1):
            _blocks(out, "iron", 75 + 10 * k + b, [(ROUND_ONE * (b + 0.5), STAVE_HIGH / 2 * (1 + z) + rng.normal(0, 0.4), 0.1)], [(ROUND_ONE / 2 - 0.1, 2.4, 0.8)], None, 0.4, 0.25, [0.5], 12)
    return _told(out, number)


def cloth(number):
    """Left the stall's striped cloth, right sackcloth."""
    weave = _level(number, "cloth", "cloth", lambda p, u, v: 1.4 * noise(p * (1, 0.35, 1), 24, 4) + 0.8 * noise(p + 500, 9, 5), lambda p, u, v: np.clip(u / CLOTH, 0, 1), 1.0, 0.0, CLOTH, True)
    sack = _level(number, "cloth", "sackcloth", lambda p, u, v: 2.2 * noise(p, 15, 3) + 1.5 * ridges(p + 40, 11, 5, 2) + 0.25 * np.sin(u * 2.9) * np.sin(v * 2.9), 0.55, 0.5, CLOTH + 12, WIDE - CLOTH - 12, True)
    return [weave, sack]


def setts(number):
    made = Heap()
    wide = SETTS[:, 1] < WIDE + 30
    parts.paving(made, "sett", np.random.default_rng(76), SETTS[wide], lambda q: q, lambda q: np.ones(len(q), bool), around=16, lean=0.015)
    corners, faces, tone = made.all()
    corners[:, 2] -= 1.5
    out = [_level(number, "setts", "dust", lambda p, u, v: 1.6 * noise(p, 12, 4) + 0.5 * noise(p, 4, 5) - 4.5)]
    for shift in (-WIDE, 0.0, WIDE):
        out.append(taking.Fine("sett", corners + (shift, 0, 0), faces, round_the(corners) + 1000.0 * number, {"tone": tone, "void": np.zeros(len(corners))}))
    return out


def _with_stones(number, name, seed, many, size, most, look, rough):
    """Ground with small stones in it."""
    rng, out, made = np.random.default_rng(seed), [], Heap()
    high = PANELS[name].high
    s = np.clip(size * (rng.random(many) + 0.02) ** (-1 / 2.6), size, most)
    rocks(made, "rubble", rng, np.c_[rng.uniform(0, WIDE, many), rng.uniform(-4, high + 4, many), 0.15 * s - 1], s, 4, 0.75, 9)
    _again(out, made, "rubble")
    return [_level(number, name, look, lambda p, u, v: rough * noise(p, 34, 4) + 0.5 * rough * noise(p, 11, 5) + 0.3 * noise(p, 3.5, 6)), *_told(out, number)]


def earth(number):
    return _with_stones(number, "earth", 77, 130, 0.8, 3.2, "dust", 2.4)


def gravel(number):
    return _with_stones(number, "gravel", 78, 900, 2.2, 8.5, "dust", 2.0)


def ash(number):
    """A hearth's cold ash with burnt ends of wood in it."""
    rng, out = np.random.default_rng(79), []
    n = 90
    _blocks(out, "coal", 80, np.c_[rng.uniform(0, WIDE, n), rng.uniform(0, 60, n), rng.uniform(-1, 1, n)], np.c_[rng.uniform(2, 9, n), rng.uniform(1, 2.6, n), rng.uniform(1, 2.4, n)],
            parts.turns(rng.normal(0, 0.2, n), rng.normal(0, 0.2, n), rng.uniform(0, 6.28, n)), 0.8, 0.8, rng.random(n))
    return [_level(number, "ash", "ash", lambda p, u, v: 1.5 * noise(p, 16, 4) + 0.7 * noise(p, 5, 5)), *_told(out, number)]


def iron(number):
    return [_level(number, "iron", "iron", lambda p, u, v: 0.5 * noise(p, 7, 4) + 0.2 * noise(p, 2.5, 5), 0.5, 0.6)]


def rock(number):
    """A torn side of a piece of ground: earth above, rock in ledges below."""
    def height(p, u, v):
        q = p.copy()
        q[:, 2] = q[:, 2] * 2.2            # what lies in layers is wider than high
        return 7.5 * shards(q, 52, 6)[0] + 3.4 * shards(q + 300, 21, 7)[0] + 3.0 * noise(q, 30, 9) + 1.0 * noise(p, 7, 8) - 6
    return [_level(number, "rock", "rock", height)]


def stones(number):
    rng, out = np.random.default_rng(81), []
    i, j = (a.ravel() for a in np.meshgrid(np.arange(CELLS[0]), np.arange(CELLS[1]), indexing="ij"))
    n = len(i)
    _sheet(out, "wall", PANELS["stones"], -5)
    _blocks(out, "wall", 82, np.c_[(i + 0.5) * CELL[0], (j + 0.5) * CELL[1], np.full(n, -12.0)], np.tile((CELL[0] / 2 - 0.1, CELL[1] / 2 - 0.1, 12), (n, 1)), None, 2.4, 2.1, rng.uniform(0.5, 1, n), 6)
    return _told(out, number)


def slates(number):
    rng, out = np.random.default_rng(83), []
    i, j = (a.ravel() for a in np.meshgrid(np.arange(SLATES[0]), np.arange(SLATES[1]), indexing="ij"))
    n = len(i)
    _sheet(out, "slate", PANELS["slates"], -3)
    _blocks(out, "slate", 84, np.c_[(i + 0.5) * SLATE[0], (j + 0.5) * SLATE[1], np.full(n, -2.0)], np.tile((SLATE[0] / 2 - 0.1, SLATE[1] / 2 - 0.1, 2), (n, 1)), None, 0.7, 1.2, rng.uniform(0.2, 1, n), 12)
    return _told(out, number)


def bowl(number):
    """Stone that was turned smooth once: shallow hollows, chips, a split."""
    def height(p, u, v):
        return 1.1 * noise(p, 30, 3) + 0.5 * noise(p, 8, 4) - 4.5 * np.clip(noise(p, 19, 6) - 0.22, 0, 1) - 2.6 * np.clip(ridges(p + 77, 46, 5, 2) - 0.86, 0, 1) * 6
    return [_level(number, "bowl", "wall", height, 0.78)]


def grass(number):
    return [_level(number, "grass", "grass", lambda p, u, v: 0.4 * np.sin(v * 2.2), lambda p, u, v: np.clip(0.5 + 0.9 * noise(np.c_[0 * u, v * 9, 0 * u], 11, 4) + 0.2 * noise(p, 30, 5), 0, 1))]


MAKERS = {"boards": boards, "staves": staves, "cloth": cloth, "setts": setts, "earth": earth, "iron": iron, "rock": rock, "stones": stones, "gravel": gravel, "slates": slates, "bowl": bowl,
          "grass": grass, "ash": ash}


def _rock_look():
    """`void_town_looks.earth`, its side alone: a panel lies level, so how high a place is comes from `where`."""
    import void_town_looks as looks

    n = looks.Nodes("rock")
    middle, fine = n.noise(17, 6, 0.68), n.noise(2.6, 7, 0.72)
    layers = n.noise(40, 5, 0.6, (0.35, 0.35, 1.0))
    colour = n.mix((0.075, 0.068, 0.064), (0.235, 0.218, 0.200), n.math("ADD", n.fit(layers, 0.36, 0.64, 0, 0.75), n.fit(middle, 0.35, 0.7, -0.1, 0.3)))
    colour = n.mix(colour, (0.040, 0.034, 0.030), n.fit(fine, 0.52, 0.74, 0, 0.6))
    colour = n.mix(colour, (0.30, 0.28, 0.26), n.fit(looks.geometry(n, "Pointiness"), 0.53, 0.62, 0, 0.7))
    colour = n.mix(colour, (0.018, 0.014, 0.012), n.fit(looks.ao(n, 30), 0.75, 0.2, 0, 0.8))
    n.set(Base_Color=colour, Roughness=0.92, Normal=n.bump(fine, 0.5, n.bump(middle, 0.4)), Specular_IOR_Level=0.3)
    return n.material


def _dust_look(name="dust", low=(0.062, 0.050, 0.040), high=(0.170, 0.146, 0.118), dark=(0.034, 0.028, 0.023)):
    """`void_town_looks.earth`, its level alone."""
    import void_town_looks as looks

    n = looks.Nodes(name)
    wide, middle, fine = n.noise(130, 4, 0.6), n.noise(17, 6, 0.68), n.noise(2.6, 7, 0.72)
    colour = n.mix(low, high, n.math("ADD", n.fit(wide, 0.34, 0.66, 0, 0.6), n.fit(middle, 0.32, 0.7, -0.1, 0.5)))
    colour = n.mix(colour, dark, n.fit(fine, 0.52, 0.72, 0, 0.75))
    n.set(Base_Color=colour, Roughness=0.95, Normal=n.bump(fine, 0.45, n.bump(middle, 0.3)), Specular_IOR_Level=0.2)
    return n.material


def looks_of():
    import void_town_looks as looks

    return {
        "planks": looks.wood(), "iron": looks.iron(), "cloth": looks.cloth(), "grass": looks.dry_grass(), "rock": _rock_look(), "dust": _dust_look(),
        "ash": _dust_look("ash", (0.050, 0.048, 0.047), (0.190, 0.184, 0.178), (0.012, 0.011, 0.011)),
        "coal": looks.stone("coal", (0.010, 0.009, 0.009), (0.040, 0.036, 0.034)),
        # NOT THE WOOD: that one has wet places.
        "sackcloth": _dust_look("sackcloth", (0.120, 0.095, 0.065), (0.235, 0.192, 0.136), (0.062, 0.048, 0.034)),
        "sett": looks.stone("sett", (0.205, 0.192, 0.176), (0.430, 0.405, 0.365)),
        "wall": looks.stone("wall", (0.220, 0.203, 0.180), (0.470, 0.438, 0.385), dirty=0.85, spots=0.7),
        "rubble": looks.stone("rubble", (0.170, 0.158, 0.142), (0.400, 0.375, 0.335), dirty=0.8),
        "slate": looks.stone("slate", (0.046, 0.050, 0.058), (0.130, 0.136, 0.150), dirt=(0.018, 0.016, 0.015), grain=0.7, spots=0.9, reach=7),
    }


if __name__ == "__main__":
    folder, *only = sys.argv[sys.argv.index("--") + 1 :]
    pathlib.Path(folder).mkdir(parents=True, exist_ok=True)
    taking.take(pathlib.Path(folder), "things", PANELS, MAKERS, looks_of, only=only)
