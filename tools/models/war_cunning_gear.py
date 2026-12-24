"""The models of War's Dagger and Whip: a clay pot, a lash wound round hips and legs, blades along a lash, and a hook.

    python blender_slot.py --background --factory-startup --python war_cunning_gear.py -- <folder of the pictures and models> --kit <own-models' folder>

What each is for stands in `docs/Skill_Looks.md`, "War", at Smoke Bomb, Entangle, Whirlwind of Steel and Whip Swing. They are made of pieces as the signs are
(`war_signs.py`), and `tools/war_cunning_moves.py` holds the words that move them. The blades are those of the whip's post (`war_machines_more.whip_post`), so
that the storm on the player and the one left behind are one thing. No model of an art pack is in them.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_parts import unit  # noqa: E402
from war_signs import UP, ZERO, Pieces, told_apart  # noqa: E402

#: How far the lash of blades reaches, in cm: what Whirlwind of Steel strikes.
STORM_CM = 700.0


def clay_pot(seed=701):
    """SMOKE BOMB: a clay pot as large as two fists, its neck stopped with a rag, held by its middle. One piece."""
    p = Pieces(seed)
    p.piece(0, ZERO, 16)
    p.turned((0, 0, -9), UP, [(0, 4.2), (1.2, 6.0), (5.5, 8.4), (10.5, 8.2), (14.5, 5.4), (16.5, 3.4), (18.5, 3.6), (19.6, 4.4)], around=14, dents=0.035, surface="earth", wear=0.25)
    # A CORD ROUND ITS SHOULDER, and the rag in its neck.
    p.coil((0, 0, 4.6), UP, 1.6, 6.6, 2, 0.5, 4, 9)
    p.turned((0, 0, 10.2), UP, [(0, 3.3), (1.2, 4.1), (3.2, 2.6), (5.4, 0.7)], around=7, dents=0.2, surface="cloth")
    return {"ClayPot": (p, ZERO)}


def wound_lash(seed=711):
    """ENTANGLE: dark leather wound round hips and legs from 16 to 96 cm. Zero is on the floor between the feet. Four windings (pieces 0 to 3, from below), and
    the lash's end that hangs from the uppermost (4)."""
    p = Pieces(seed)
    for k, (low, high, turns, first) in enumerate(((16, 34, 1.6, 20), (38, 56, 1.5, 170), (60, 76, 1.5, 300), (80, 97, 1.7, 80))):
        a = np.radians(first) + np.linspace(0, turns * 2 * np.pi, 26)
        at = np.linspace(low, high, 26)
        p.piece(k, (0, 0, (low + high) / 2), 26)
        # OVER TWO LEGS BELOW AND THE HIPS ABOVE: an oval, wider across, that runs straight over the gap between the legs.
        deep, wide = 9.5 + 5.5 * (at / 97), 17.5 + 1.5 * (at / 97)
        r = np.maximum(np.abs(np.cos(a)) / deep, np.abs(np.sin(a)) / wide) ** -1
        r = 0.45 * r + 0.55 * (np.cos(a) ** 2 / deep**2 + np.sin(a) ** 2 / wide**2) ** -0.5
        p.rope(np.column_stack((np.cos(a) * r, np.sin(a) * r, at + 1.4 * np.sin(2.3 * a))), 1.75, 6, count=26, surface="leather")
        if k == 3:
            end = np.array((np.cos(a[-1]) * r[-1], np.sin(a[-1]) * r[-1], at[-1]))
    out = unit(end * (1, 1, 0))
    p.piece(4, end, 46, np.degrees(np.arctan2(out[1], out[0])))
    p.rope([end, end + out * 4 + np.array((0, 0, -9.0)), end + out * 5.5 + np.array((0, 0, -26.0)), end + out * 4 + np.array((0, 0, -44.0))], 1.3, 5, count=9, surface="leather")
    return {"WoundLash": (p, ZERO)}


def bladed_lash(seed=721):
    """WHIRLWIND OF STEEL: 7 m of lash along +x in one bow that trails, blades along it. Zero is the hand. Piece 0 is the leather, 1 to 14 a blade each, from
    the hand outward; each hangs where it is tied."""
    p = Pieces(seed)
    a = np.linspace(0, 1, 17)
    way = np.column_stack((STORM_CM * a * np.cos(0.62 * a), STORM_CM * a * np.sin(0.62 * a), -12 * np.sin(np.pi * a) - 8 * a))
    p.piece(0, ZERO, STORM_CM)
    p.rope(way, 1.8, 5, count=46, surface="leather", sway=True)
    fine = np.column_stack([np.interp(np.linspace(0.13, 1, 14), a, way[:, k]) for k in range(3)])
    ahead = unit(np.gradient(fine, axis=0))
    for k in range(14):
        root, side = fine[k], unit(np.cross(UP, ahead[k]))
        p.piece(k + 1, root, 24, np.degrees(np.arctan2(ahead[k][1], ahead[k][0])))
        p.blade([root - ahead[k] * 13, root - ahead[k] * 5, root + ahead[k] * 21], (3.6, 7.8, 0.3), 2.0, side, 5, both=True, nicks=0.05, surface="iron" if k % 3 == 0 else "steel")
        p.band(root - ahead[k] * 9, ahead[k], 4.4, 3.6, 5, 0.6, nailed=())
    return {"BladedLash": (p, ZERO)}


def hook(seed=731):
    """WHIP SWING: a forged hook on the lash's end, 24 cm, that bites an enemy's shoulder. Zero is its point, +x leads back to the hand; the lash is one more
    piece (1) of 100 cm along +x, which the game makes as long as it has to be."""
    p = Pieces(seed)
    p.piece(0, ZERO, 34)
    a = np.linspace(-0.35, np.pi * 0.92, 12)
    bend = np.column_stack((9.5 - 9.5 * np.cos(a), 0 * a, 10.5 * np.sin(a) - 1))
    way = np.vstack((bend, [(20.5, 0, -7), (25, 0, -1), (30, 0, 0)]))
    thick = np.concatenate((np.linspace(0.35, 2.4, 6), np.full(len(way) - 6, 2.4)))
    p.iron(way, thick, thick, (0, 1, 0), 0.3, 5)
    # A BARB inside its point, and the ring the lash is tied to.
    p.blade([(1.2, 0, 2.0), (5.2, 0, 3.4), (8.0, 0, 1.2)], (0.6, 2.6, 0.2), 0.9, (0, 0, 1), 5, nicks=0.02, surface="steel")
    p.hoop((32.4, 0, 0), (0, 1, 0), 3.4, 1.1, 1.5, 12)
    p.coil((35, 0, 0), (1, 0, 0), 7, 1.9, 4, 0.7, 4, 8)
    p.piece(1, (36, 0, 0), 100)
    p.rope([(36, 0, 0), (70, 0, 0), (136, 0, 0)], 1.6, 6, count=13, surface="leather")
    return {"Hook": (p, ZERO)}


def smoke():
    """SMOKE BOMB'S CLOUD: three level sheets, one over another, 100 cm in radius, that the game makes as wide as the cloud. Nothing of it is thick: what is seen
    of the smoke is worked out at its corners and between them. Pieces 0 to 2, from below."""
    p = Pieces(741)
    round_ = np.linspace(0, 2 * np.pi, 49)[:-1]
    for k, high in enumerate((9, 24, 41)):
        p.piece(k, (0, 0, high), 101)
        # THE RINGS RUN FROM THE MIDDLE OUTWARD, seen from above, and lie close enough that a hole a step wide is round (it is worked out at the corners).
        p.loft([np.column_stack((np.cos(round_) * r, np.sin(round_) * r, 0 * round_ + high)) for r in (1.5, *np.linspace(6, 100, 17))], "cloth", seen_from=(0, 0, 1))
    return {"LyingSmoke": (p, ZERO)}


def gear():
    return clay_pot() | smoke() | wound_lash() | bladed_lash() | hook()


#: The most triangles each may have. One player has one of each; of the wound lash there may be twelve.
MOST = {"ClayPot": 900, "LyingSmoke": 5000, "WoundLash": 1800, "BladedLash": 3000, "Hook": 900}
CLOTHED = ("ClayPot",)


def count():
    for name, (pile, _) in gear().items():
        low, high = pile.size()
        print(f"{name}: {pile.triangles()} triangles of {MOST[name]}, {int(max(t[:, 0].max() for t in pile.pieces)) + 1} pieces, {np.round(low)} to {np.round(high)} cm")


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder = pathlib.Path(arguments[0]).resolve()
    sys.path.append(arguments[arguments.index("--kit") + 1])
    import war_machines as machines
    from blender_kit import camera, fresh_scene, game_camera, person, use_graphics_card

    fresh_scene()
    war, cloth = machines.surface(folder), machines.surface(folder, True)
    # WHERE EACH STANDS IN THE PICTURE, and which way round (degrees about z).
    places = {"ClayPot": (-300, -34, 104, 0), "WoundLash": (-160, 0, 0, -90), "BladedLash": (0, 0, 118, -65), "Hook": (150, 0, 130, 180)}
    for name, (pile, middle) in gear().items():
        thing = machines.build(name, pile, np.asarray(middle, float), cloth if name in CLOTHED else war, 38)
        told_apart(thing, pile)
        machines.save_fbx(thing, folder)
        x, y, z, faces = places[name]
        thing.location = (x, y, z)
        thing.rotation_euler = (0, 0, np.radians(faces))
    for x in (-300, -160, 0, 162):
        person(place=(x, 0, 0))
    machines.dark_floor()
    use_graphics_card(96)
    machines.two_lamps()
    game_camera(800, (-20, -80, 60))
    machines.taken(folder, "cunning_gear_game", (2560, 1440))
    for number, (name, eye, at) in enumerate((("ClayPot", (-330, -190, 170), (-300, -34, 104)), ("WoundLash", (-160, -230, 170), (-160, 0, 55)),
                                              ("BladedLash", (190, -560, 260), (110, -260, 100)), ("Hook", (95, -150, 170), (150, 0, 125)))):
        camera(eye, at, 55)
        machines.taken(folder, f"cunning_gear_near_{number + 1}_{name}", (1200, 900))


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
