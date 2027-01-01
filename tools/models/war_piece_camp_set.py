"""The picture set `camp` of War's battlefield: barrel staves, painted boards of shields, wool, sailcloth, sacking, a standard with War's own mark, a map, embers.

As `war_piece_set.py`. The blue of `camp_orm.png` is where mud splashes, and on the panel `ember` how hot a place is (a corner's value `glow` lets it shine).

    blender --background --factory-startup --python war_piece_camp_set.py -- <folder> [panels]
    python war_piece_camp_set.py <folder>          afterwards: the splashes
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_take as taking  # noqa: E402
import war_piece_set as wood_set  # noqa: E402
from field import noise  # noqa: E402
from void_piece_atlas import Panel, round_the  # noqa: E402

STAVES, STAVE = 14, 14.0
SIGN = (116.0, 212.0)
MAP = (262.0, 176.0)
PANELS = {"staves": Panel(4.8, 4.8, 400.0, STAVES * STAVE), "sacking": Panel(4.8, 208.8, 400.0, 92.0), "ember": Panel(4.8, 308.8, 400.0, 60.0), "paint": Panel(4.8, 376.8, 400.0, 126.0),
          "wool": Panel(4.8, 510.8, 400.0, 150.0), "sail": Panel(414.4, 4.8, 400.0, 330.0), "sign": Panel(414.4, 342.8, *SIGN), "map": Panel(538.4, 342.8, *MAP)}


def flat(number, name, look, height, step=0.75, wraps=True, **layers):
    """A level sheet over one panel with room round it, its height a function of its places."""
    panel = PANELS[name]
    u, v = np.meshgrid(np.arange(-6, panel.wide + 6.9, step), np.arange(-6, panel.high + 6.1, step), indexing="ij")
    p = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    at = round_the(p) if wraps else p.copy()
    p[:, 2] = height(at, p[:, 0], p[:, 1])
    return [taking.Fine(look, p, wood_set.faces_of(*u.shape), at + 1000.0 * number, {k: f(p[:, 0] / panel.wide, p[:, 1] / panel.high) for k, f in layers.items()})]


def staves(number):
    rng, out = np.random.default_rng(301), []
    wood_set._sheet(out, "staves", PANELS["staves"], -6)
    wood_set._blocks(out, "staves", 302, np.c_[np.full(STAVES, 200.0), (np.arange(STAVES) + 0.5) * STAVE, np.full(STAVES, -8.0)], np.tile((207.0, STAVE / 2 - 0.05, 8.0), (STAVES, 1)),
                     None, 0.8, 0.9, np.linspace(0.30, 0.9, STAVES)[rng.permutation(STAVES)], 12)
    return taking.of_blocks([h for h in out if len(h[1])], number)


def folds(size, deep, seed):
    return lambda p, u, v: deep * noise(p, size, seed) + 0.4 * deep * noise(p, size / 3, seed + 1) + 0.1 * deep * noise(p, size / 9, seed + 2)


def sail(p, u, v):
    """Lengths of sailcloth a metre wide, sewn to each other, a patch here and there."""
    z = 1.9 * noise(p, 38, 311) + 0.7 * noise(p, 12, 312)
    seam = np.abs((u + 2.0 * noise(p, 80, 313) + 50) % 100 - 50)
    z += 0.5 * (seam < 2.4) + 0.3 * (np.abs(seam - 1.6) < 0.35) * (np.sin(2 * np.pi * v / 2.2) > 0)
    for x, y, a, b in ((70, 90, 17, 13), (232, 210, 14, 20), (330, 60, 20, 12), (150, 270, 12, 12)):
        near = np.maximum(np.abs(u - x) - a, np.abs(v - y) - b)
        z += 0.45 * (near < 0) + 0.35 * (np.abs(near + 1.3) < 0.4) * (np.sin(2 * np.pi * (u + v) / 2.4) > 0)
    return z


def sacking(p, u, v):
    return 0.9 * noise(p, 16, 321) + 0.3 * noise(p, 5, 322) + 0.04 * (np.sin(2 * np.pi * u / 1.33) + np.sin(2 * np.pi * v / 1.42))


def paint(p, u, v):
    """Shield boards, 12 cm each."""
    k = np.abs((v + 6) % 12 - 6)
    return -0.9 * np.exp(-((k / 0.45) ** 2)) + 0.25 * noise(p * (0.15, 1, 1), 2.2, 331) + 0.35 * noise(p, 9, 332) - 0.9 * np.clip(0.035 - np.abs(noise(p * (0.5, 1, 1), 26, 333)), 0, 1) / 0.035 * (noise(p, 40, 334) > 0.1)


def embers(p, u, v):
    return 3.6 * np.abs(noise(p, 7.5, 341)) + 1.3 * noise(p, 3, 342)


MAKERS = {"staves": staves, "sacking": lambda k: flat(k, "sacking", "sacking", sacking, 0.35), "ember": lambda k: flat(k, "ember", "ember", embers, 0.5),
          "paint": lambda k: flat(k, "paint", "paint", paint, 0.5, across=lambda u, v: v), "wool": lambda k: flat(k, "wool", "wool", folds(24, 1.6, 351)), "sail": lambda k: flat(k, "sail", "sail", sail, 0.6),
          "sign": lambda k: flat(k, "sign", "sign", folds(30, 1.4, 361), 0.5, False, across=lambda u, v: u, down=lambda u, v: 1 - v), "map": lambda k: flat(k, "map", "map", folds(22, 0.8, 371), 0.5, False, across=lambda u, v: u, down=lambda u, v: v)}


def cloth_look(name, low, high, thread, stain=(0.030, 0.025, 0.020), dark=0.75):
    """Coarse undyed cloth after weeks in the rain: streaks of grey and brown, mildew, a dull weave."""
    from void_town_looks import Nodes, ao

    n = Nodes(name)
    wide, middle, weave = n.noise(44, 6, 0.65), n.noise(8, 5, 0.65), n.noise(thread, 2, 0.5)
    colour = n.mix(low, high, n.math("ADD", n.fit(wide, 0.34, 0.66, 0, 0.8), n.fit(middle, 0.35, 0.65, -0.1, 0.3)))
    colour = n.mix(colour, stain, n.fit(n.noise(23, 7, 0.75), 0.54, 0.74, 0, 0.75))
    colour = n.mix(colour, (0.007, 0.006, 0.006), n.fit(ao(n, 7), 0.8, 0.3, 0, dark))
    n.set(Base_Color=colour, Roughness=0.93, Normal=n.bump(weave, 0.10, n.bump(middle, 0.35)), Specular_IOR_Level=0.14)
    return n.material


def paint_look():
    """War's blue-grey on old boards, two pale bars along them; most of it rubbed off and split away."""
    from void_town_looks import Nodes, ao

    n = Nodes("paint")
    grain = n.noise(3.2, 6, 0.7, (0.16, 1, 1))
    wood = n.mix((0.036, 0.031, 0.026), (0.108, 0.095, 0.080), n.fit(grain, 0.32, 0.68))
    a = n.math("ABSOLUTE", n.math("SUBTRACT", n.layer("across"), 0.5))
    bar = n.math("MULTIPLY", n.fit(a, 0.112, 0.122), n.fit(a, 0.166, 0.156))
    dye = n.mix((0.016, 0.021, 0.030), (0.046, 0.056, 0.073), n.fit(n.noise(17, 5, 0.65), 0.3, 0.7))
    dye = n.mix(dye, (0.190, 0.186, 0.172), n.math("MULTIPLY", bar, 0.80))
    left = n.fit(n.math("ADD", n.noise(15, 7, 0.72), n.math("MULTIPLY", n.math("SUBTRACT", grain, 0.5), 0.5)), 0.66, 0.57)
    colour = n.mix(n.mix(wood, dye, n.math("MULTIPLY", left, 0.92)), (0.008, 0.007, 0.006), n.fit(ao(n, 5), 0.8, 0.3, 0, 0.8))
    n.set(Base_Color=colour, Roughness=n.fit(left, 0, 1, 0.84, 0.62), Normal=n.bump(grain, 0.16), Specular_IOR_Level=0.25)
    return n.material


def map_look():
    """The approved skin, and what is drawn on it: a river, roads that lead to one place, hills as short strokes."""
    from void_town_looks import Nodes

    n = Nodes("map")
    colour = n.mix((0.120, 0.094, 0.058), (0.290, 0.242, 0.164), n.fit(n.noise(18, 6, 0.65), 0.3, 0.68))
    s, t = n.layer("across"), n.layer("down")
    bend = n.math("MULTIPLY", n.math("SUBTRACT", n.noise(52, 2), 0.5), 0.42)
    river = n.math("ABSOLUTE", n.math("SUBTRACT", n.math("ADD", t, bend), n.math("ADD", 0.72, n.math("MULTIPLY", s, -0.35))))
    colour = n.mix(colour, (0.066, 0.078, 0.078), n.math("MULTIPLY", n.fit(river, 0.016, 0.011), 0.75))
    road = n.math("ABSOLUTE", n.math("SUBTRACT", n.math("ADD", s, bend), n.math("ADD", 0.25, n.math("MULTIPLY", t, 0.6))))
    lines = n.math("MAXIMUM", n.fit(road, 0.0045, 0.0025), n.math("MULTIPLY", n.fit(n.math("ABSOLUTE", n.math("SUBTRACT", n.noise(21, 3), 0.5)), 0.011, 0.004), n.fit(n.noise(40, 2), 0.46, 0.52)))
    rim = n.fit(n.math("MINIMUM", n.math("MINIMUM", s, n.math("SUBTRACT", 1.0, s)), n.math("MINIMUM", t, n.math("SUBTRACT", 1.0, t))), 0.05, 0.0)
    colour = n.mix(n.mix(colour, (0.032, 0.026, 0.022), n.math("MULTIPLY", lines, 0.8)), (0.060, 0.044, 0.028), n.math("MULTIPLY", rim, 0.75))
    n.set(Base_Color=colour, Roughness=0.88, Normal=n.bump(n.noise(3, 4), 0.2), Specular_IOR_Level=0.2)
    return n.material


def looks_of():
    import war_field_looks as looks
    from void_town_looks import wood

    return {"staves": wood("staves", (0.058, 0.046, 0.035), (0.182, 0.152, 0.120)), "sacking": cloth_look("sacking", (0.070, 0.054, 0.036), (0.168, 0.134, 0.092), 0.9), "ember": looks.coals(), "paint": paint_look(),
            "wool": looks.war_cloth("wool"), "sail": cloth_look("sail", (0.072, 0.064, 0.052), (0.172, 0.155, 0.128), 0.6), "sign": looks.war_cloth("sign", True), "map": map_look()}


if __name__ == "__main__":
    if "--" in sys.argv:
        folder, *only = sys.argv[sys.argv.index("--") + 1 :]
        where = pathlib.Path(folder)
        where.mkdir(parents=True, exist_ok=True)
        taking.take(where, "camp", PANELS, MAKERS, looks_of, only=only)
    else:
        wood_set.splashed(pathlib.Path(sys.argv[1]) / "camp_orm.png", [PANELS["ember"]])
