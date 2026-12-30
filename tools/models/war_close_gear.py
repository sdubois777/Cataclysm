"""The models of War's Axe and Fist: a strip that comes undone, iron bands, a chain that bursts, its loose ends, and bolas.

    python blender_slot.py --background --factory-startup --python war_close_gear.py -- <folder of the pictures and models> --kit <own-models' folder>

What each is for stands in `docs/Skill_Looks.md`, "War", at Battle Rage, Iron Skin, Unchained Fury and Bolas. They are made of pieces as the signs are
(`war_signs.py`), and `tools/war_close_moves.py` holds the words that move them. THE CHAIN IS WAR'S ONE CHAIN: Sundering Throw may use it. No model of an art
pack is in them.

WHAT GOES ROUND AN ARM lies along +x from 0 to 22 cm, for an arm 5.2 cm thick. WHAT GOES ROUND THE CHEST has its zero 46 cm under the shoulders and faces +x, for
shoulders 38 cm apart. Both as in `war_signs.py`, so that the game places them as it places those.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_gear import strip_of_cloth  # noqa: E402
from war_machines_more import around  # noqa: E402
from war_parts import unit  # noqa: E402
from war_signs import UP, ZERO, Pieces, told_apart  # noqa: E402
from war_windings import Windings  # noqa: E402

ARM = 5.2
#: The chest from its middle to its front and to its side, in cm, over clothes.
DEEP, HALF_WIDE = 13.5, 18.0
#: How long one link is, in cm.
LINK = 6.6


def wound(p, turns, wide, surface, thick=0.55, many=40, radius=ARM + 0.5, sway=0.25):
    """A flat band wound round an arm from 0 to 21 cm."""
    a = np.linspace(0, turns * 2 * np.pi, many)
    x = np.linspace(1.5, 20.5, many)
    r = radius + sway * np.sin(a * 2.3)
    way = np.column_stack((x, np.cos(a) * r, np.sin(a) * r))
    out = unit(np.column_stack((0 * x, np.cos(a), np.sin(a))))
    side = np.cross(unit(np.gradient(way, axis=0)), out)
    half = wide * 0.5 * (1 + 0.12 * np.sin(a * 1.7))
    rings = way[:, None] + side[:, None] * (half[:, None] * np.array((-1, 1, 1, -1)))[..., None] + out[:, None] * (thick * np.array((-0.5, -0.5, 0.5, 0.5)))[None, :, None]
    p.loft(rings, surface, surface, own_sides=True, wear=[0, 1, 0, 1])


def link(p, middle, ahead, other, long=LINK, thick=0.85):
    """Two straight sides and two round ends, as a link is forged."""
    half, a = long * 0.29, np.radians((-90, -45, 0, 45, 90))
    end = np.column_stack((long / 2 - half + np.cos(a) * half, np.sin(a) * half))
    flat = np.vstack((end, -end))
    p.rope(np.asarray(middle) + flat[:, :1] * ahead + flat[:, 1:] * other, thick, 5, surface="iron", closed=True, soft=0.05)


def chain_along(p, way, first, middle_of=None):
    """A chain on a way, each link a piece of its own that faces away from `middle_of`. Answers the number of the next piece."""
    way = np.asarray(way, float)
    far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))))
    many = int(far[-1] / (LINK * 0.72))
    at = np.column_stack([np.interp(np.linspace(0, far[-1], many + 1), far, way[:, k]) for k in range(3)])
    for k in range(many):
        middle, ahead = (at[k] + at[k + 1]) / 2, unit(at[k + 1] - at[k])
        out = middle - (np.asarray(middle_of(middle)) if middle_of else middle)
        out = unit(out - ahead * (out @ ahead)) if np.linalg.norm(out) > 0.01 else unit(np.cross(ahead, (0.2, 0.9, 0.3)))
        flat = np.cross(ahead, out)
        # EVERY SECOND ONE LIES FLAT on the body, the ones between stand up from it, as links do.
        p.piece(first + k, middle, LINK * 0.6, np.degrees(np.arctan2(out[1], out[0])))
        link(p, middle, ahead, unit((flat if k % 2 else out + flat * 0.5) + p.rng.uniform(-0.15, 0.15, 3)))
    return first + many


def arm_strip(seed=601):
    """BATTLE RAGE: torn blue-grey cloth wound tight round the axe arm. Piece 0 is the winding, piece 1 the end that has come undone; the material lets one grow
    by what the other loses."""
    p = Pieces(seed)
    p.piece(0, ZERO, 24)
    wound(p, 3.6, 6.4, "cloth", many=52)
    for colour in p.colours:
        # LIGHT, as the sign of a buff on the player's own arm is.
        colour[:, 2] = 1.0
    strip_of_cloth(p, 1, (0, ARM * 0.3, -ARM * 0.9), 88, 12, (0, 0.5, 0))
    return {"ArmStrip": (p, ZERO)}


def on_the_chest(degrees, high, more=0.0):
    a = np.radians(degrees)
    # BROADER ABOVE than at the waist.
    share = 0.84 + 0.16 * np.clip((high - 8) / 26, 0, 1)
    return np.array((np.cos(a) * (DEEP * share + more), np.sin(a) * (HALF_WIDE * share + more), high))


def iron_bands(seed=611):
    """IRON SKIN: four riveted iron bands round the chest, each of a front half and a back half (pieces 0 to 7, from below), over a wrap of cloth (piece 8), and
    three cloth ends under them (9 to 11)."""
    p = Pieces(seed)
    for k in range(4):
        high = 9 + 9.4 * k
        for back in (0, 1):
            number, faces = 2 * k + back, 180 * back
            p.piece(number, on_the_chest(faces, high), 24, faces)
            degrees = np.linspace(-79, 79, 9) + faces
            tilt = p.rng.uniform(-0.9, 0.9)
            middles = np.array([on_the_chest(d, high + tilt * np.sin(np.radians(d - faces)), 1.5) for d in degrees])
            out = unit(np.array([on_the_chest(d, 0, 1.5) * (1 / DEEP**2, 1 / HALF_WIDE**2, 0) for d in degrees]))
            # A BAND WITH A ROLLED EDGE above and below, so that light lies along it.
            profile = np.array(((-0.5, -0.5), (-0.44, 0.75), (-0.30, 0.35), (0.30, 0.35), (0.44, 0.75), (0.5, -0.5))) * (6.4, 1.5)
            rings = middles[:, None] + np.array(UP) * profile[None, :, 0, None] + out[:, None] * (profile[None, :, 1, None] + p.rng.uniform(-0.12, 0.12, (9, 6, 1)))
            p.loft(rings, "iron", "iron", own_sides=True, wear=[0.6, 1, 0.2, 0.2, 1, 0.6])
            for j in (1, 3, 5, 7):
                p.rivet(middles[j] + out[j] * 0.7, out[j], 1.25)
    p.piece(8, (0, 0, 20), 40)
    for high, wide in ((4.5, 10), (13.7, 7), (23.1, 7), (32.5, 7), (42, 9)):
        # THE CLOTH SHOWS BETWEEN THE BANDS and stands out under the lowest and over the highest one.
        a = np.arange(18) / 18 * 360
        rings = [np.array([on_the_chest(d, high + up * wide / 2, 0.4 + 0.5 * np.sin(np.radians(4 * d + 40 * high))) for d in a]) for up in (-1, 0, 1)]
        p.loft(np.array(rings), "cloth", None)
    for k, (degrees, long, wide) in enumerate(((52, 46, 15), (-38, 60, 17), (168, 66, 18))):
        at = on_the_chest(degrees, 3, 1.0)
        strip_of_cloth(p, 9 + k, at, long, wide, unit((at[0], at[1], 0)))
    return {"IronBands": (p, ZERO)}


def chains(seed=621):
    """UNCHAINED FURY: a heavy chain round the chest, crossed in front and behind, and one along each arm. Each link is a piece and flies on its own."""
    p = Pieces(seed)
    t = np.linspace(0, 1, 60)
    # OVER THE LEFT SHOULDER, across, twice round, and over the right one.
    way = np.vstack([on_the_chest(-35 + 720 * s, 41 - 33 * np.sin(np.pi * s) ** 0.8, 2.7) for s in t])
    chain_along(p, way, 0, lambda at: (0, 0, at[2]))
    made = {"ChainChest": (p, ZERO)}
    p = Pieces(seed + 1)
    a = np.linspace(0, 2.4 * 2 * np.pi, 40)
    chain_along(p, np.column_stack((np.linspace(1, 21, 40), np.cos(a) * (ARM + 1.3), np.sin(a) * (ARM + 1.3))), 0, lambda at: (at[0], 0, 0))
    made["ChainArm"] = (p, ZERO)
    return made


def loose_chain(seed=631):
    """AND WHAT IS LEFT OF IT ON EACH WRIST: two turns (piece 0), 46 cm of chain that hangs from them (piece 1), and torn cloth (2 and 3)."""
    p = Pieces(seed)
    a = np.linspace(0.6, 0.6 + 2.1 * 2 * np.pi, 34)
    way = np.column_stack((np.linspace(14, 22, 34), np.cos(a) * (ARM + 1.1), np.sin(a) * (ARM + 1.1)))
    as_one(p, way, 0, (18.0, 0, 0), 9, lambda at: (at[0], 0, 0))
    root = np.array((20.0, 0, -ARM - 1))
    as_one(p, root + np.outer(np.linspace(0, 1, 20), (0, 0, -46.0)), 1, root, 50, None)
    strip_of_cloth(p, 2, (17, 4.5, -3), 40, 11, (0, 0.6, 0))
    strip_of_cloth(p, 3, (21, -4.5, -3), 31, 9, (0, -0.6, 0))
    return {"LooseChain": (p, ZERO)}


def as_one(p, way, number, hangs, reach, middle_of):
    """The same chain, all its links one piece."""
    first = len(p.pieces)
    chain_along(p, way, 0, middle_of)
    hangs = np.asarray(hangs, float)
    corners = np.vstack(p.corners)
    faces = p.done()[1]
    for k in range(first, len(p.pieces)):
        p.pieces[k] = np.array([(number, np.clip(np.linalg.norm(corners[j] - hangs) / reach, 0, 1), *(hangs / 100), 0.0) for j in faces[k]])


def spiked_ball(p, at, size=5.4, spikes=9):
    at = np.asarray(at, float)
    a = np.radians((12, 40, 68, 90, 112, 140, 168))
    p.turned(at - np.array(UP) * size, UP, list(zip(size * (1 - np.cos(a)), size * np.sin(a), strict=True)), around=14, dents=0.025)
    for k in range(spikes):
        # EVENLY ROUND THE BALL, by the golden angle.
        z = 1 - 2 * (k + 0.5) / spikes
        a = 2.399963 * k + 0.4
        out = np.array((np.cos(a) * np.sqrt(1 - z * z), np.sin(a) * np.sqrt(1 - z * z), z))
        # DARK IRON LIKE THE BALL, and ground bright on the last 5 mm alone.
        foot, bright = at + out * size * 0.8, size * 0.85 - 0.5
        # IT COMES OUT OF THE BALL 1 cm thick: its foot is inside.
        there = float(np.interp(bright, (size * 0.18, size * 0.85), (1.0, 0.12)))
        p.turned(foot, out, [(size * 0.12, 1.08), (bright, there)], around=6, dents=0.0, ends=False)
        p.turned(foot, out, [(bright, there), (size * 0.85, 0.12)], around=6, dents=0.0, surface="steel", ends=False, wear=0.4)


def bolas_in_the_air(seed=641):
    """BOLAS, as they fly: three spiked balls on leather ropes that meet in one knot, all in one level. Piece 0 is the knot, 1 to 3 a rope with its ball."""
    p = Pieces(seed)
    p.piece(0, ZERO, 5)
    p.turned((0, 0, -1.8), UP, [(0, 1.4), (1.8, 2.8), (3.6, 1.4)], around=7, dents=0.08, surface="leather")
    for k in range(3):
        out, beside = around(120 * k), around(120 * k + 90)
        p.piece(k + 1, ZERO, 44, 120 * k)
        # THE ROPE TRAILS A LITTLE behind the ball as it goes round.
        p.rope([out * 1.5, out * 15 + beside * 2.2, out * 27 + beside * 1.4, out * 35], 1.0, 6, count=12, surface="leather")
        spiked_ball(p, out * 38)
    return {"BolasFly": (p, ZERO)}


def bolas_round_the_legs(seed=651):
    """AND ROUND TWO LEGS: the ropes wound round both shins (piece 0), and three balls whose spikes sit in the floor, each with its end of the rope (1 to 3). Zero is
    on the floor between the feet; the legs are 26 cm apart from outside to outside and stand beside each other along y."""
    p = Pieces(seed)
    p.piece(0, (0, 0, 20), 26)
    cords, ends = Windings(p, 2.0, 1.7, 0.03), []
    for first, plan in ((2, [(0, 14), (2.2, 17.3)]), (9, [(0, 18.5), (2.3, 22)]), (17, [(0, 23.5), (1.1, 24.5), (1.2, 15.5)])):
        # THE THIRD CORD goes down again across the other two.
        way, *_ = cords.way(first, plan)
        p.rope(way, 0.95, 6, count=len(way), surface="leather", soft=0.03)
        ends.append(way[-1])
    for k in range(3):
        degrees = 120 * k + 25
        out = around(degrees)
        at = out * (25, 30, 25) + np.array(UP) * 4.0
        p.piece(k + 1, at, 26, degrees)
        spiked_ball(p, at, 5.6)
        # FROM WHERE ITS CORD ENDS on the legs.
        last = min(ends, key=lambda one: np.linalg.norm((one - at)[:2]))
        p.rope([last, (last + at) / 2 + np.array(UP) * 4.0, at + np.array(UP) * 5], 0.95, 6, count=9, surface="leather")
        for _ in range(2):
            # THE FLOOR IT BROKE.
            super(Pieces, p).clod(at * (1, 1, 0) + p.rng.uniform(-8, 8, 3) * (1, 1, 0), p.rng.uniform(1.6, 3.0), "earth", 0.6)
    return {"BolasWound": (p, ZERO)}


def gear():
    return arm_strip() | iron_bands() | chains() | loose_chain() | bolas_in_the_air() | bolas_round_the_legs()


#: The most triangles each may have. One player carries one of each; of the bolas round two legs there may be twelve.
MOST = {"ArmStrip": 500, "IronBands": 2200, "ChainChest": 7000, "ChainArm": 2800, "LooseChain": 3000, "BolasFly": 2000, "BolasWound": 3600}
#: From how many degrees an edge is drawn sharp, where that is not 38: a link of five sides is round.
SHARP = {"ChainChest": 80, "ChainArm": 80, "LooseChain": 80, "BolasFly": 62, "BolasWound": 62}
CLOTHED = ("ArmStrip", "IronBands", "LooseChain")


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
    # WHERE EACH STANDS IN THE PICTURE, which way round (degrees about z), and how it leans.
    places = {"ArmStrip": (-368, -20, 112, -90, 0), "IronBands": (-200, 0, 98, -90, 0), "ChainChest": (-70, 0, 98, -90, 0), "ChainArm": (-40, -20, 105, -90, 0),
              "LooseChain": (-110, -20, 105, -90, 0), "BolasFly": (190, -10, 60, 0, 0), "BolasWound": (60, 0, 0, -90, 0)}
    for name, (pile, middle) in gear().items():
        thing = machines.build(name, pile, np.asarray(middle, float), cloth if name in CLOTHED else war, SHARP.get(name, 38))
        told_apart(thing, pile)
        machines.save_fbx(thing, folder)
        x, y, z, faces, leans = places[name]
        thing.location = (x, y, z)
        thing.rotation_euler = (0, np.radians(leans), np.radians(faces))
    for x in (-330, -200, -70, 60, 190):
        for part in person(place=(x, 0, 0)):
            # A CHEST IS NOT AS DEEP AS IT IS WIDE, and these are made for one of 27 cm.
            part.scale = (1, 0.8, 1)
    machines.dark_floor()
    use_graphics_card(96)
    machines.two_lamps()
    game_camera(800, (-70, 0, 60))
    machines.taken(folder, "close_gear_game", (2560, 1440))
    for number, (name, eye, at) in enumerate((("ArmStrip", (-390, -190, 170), (-355, -10, 90)), ("IronBands", (-230, -190, 190), (-200, 0, 115)),
                                              ("Chain", (-70, -210, 190), (-70, 0, 105)), ("BolasWound", (90, -190, 150), (60, 0, 20)),
                                              ("BolasFly", (200, -170, 190), (190, -10, 60)))):
        camera(eye, at, 55)
        machines.taken(folder, f"close_gear_near_{number + 1}_{name}", (1200, 900))


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
