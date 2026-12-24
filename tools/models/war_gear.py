"""The models of War's skills that are neither a sign nor a machine: what the player straps on, throws, stands behind and pushes along.

    python blender_slot.py --background --factory-startup --python war_gear.py -- <folder of the pictures and models> --kit <own-models' folder>

What each is for stands in `docs/Skill_Looks.md`, "War". They are made as the signs are (`war_signs.py`): of pieces, each of which knows where it hangs,
and `tools/war_sign_moves.py` holds the words that move them. No model of an art pack is in them.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from war_machines_more import around, bolt_model  # noqa: E402
from war_parts import LONG_CM, unit  # noqa: E402
from war_signs import AHEAD, LEFT, UP, ZERO, Pieces, hanging, told_apart  # noqa: E402

#: How many pieces the heap has, from the first scrape to its full height. `tools/war_sign_moves.py` counts on the same number.
HEAP_PIECES = 44


def strip_of_cloth(p, number, at, long, wide, trails):
    """A torn strip that hangs from a point, a little toward `trails`."""
    at, rows = np.asarray(at, float), 11
    p.piece(number, at, long * 1.08, 90 if trails[1] >= 0 else -90)
    s = np.linspace(0, 1, rows)
    phase = p.rng.uniform(0, 6, 2)
    way = at + np.outer(s**1.6 * long * 0.3, trails) + np.column_stack((2.5 * s * np.sin(3 * s + phase[0]), 2 * s * np.sin(2.4 * s + phase[1]), -long * s))
    turned = np.cumsum(np.concatenate(([0], p.rng.uniform(-0.14, 0.14, rows - 1)))) + 0.5 * np.sin(phase[0])
    side = np.column_stack((np.cos(turned), np.sin(turned), 0 * s))
    half = wide * 0.5 * (1.05 - 0.3 * s) * (1 + p.rng.uniform(-0.12, 0.12, rows))
    left, right, middle = way - side * half[:, None], way + side * half[:, None], way.copy()
    left[-1] -= (0, 0, 4)
    right[-1] += (0, 0, 3)
    middle[-1] += (0, 0, 6)
    low, tall = p.strip("cloth")
    hanging(p, (left, middle, right), s, (p.rng.uniform(0, 200), low, p.rng.uniform(0, max(tall - wide, 0)), min(wide, tall)), long, np.clip(0.85 + 0.3 * s, 0, 1), (0, 0))


def round_shield(seed=501):
    """COMBAT STANCE: a round iron shield 44 cm wide, held in a fist at the end of a forearm that lies along +x, its face forward. Piece 0 is iron, 1 to 3 cloth."""
    p = Pieces(seed)
    middle = np.array((33.0, 0, 0))
    p.piece(0, middle, 26)
    # A SHALLOW BOWL, open to the hand, with a boss for the fist and a rim that has been struck often.
    p.turned(middle, AHEAD, [(-4.6, 21.4), (-3.0, 20.6), (0.2, 14.5), (2.2, 8.4)], around=18, dents=0.035, ends=False)
    p.turned(middle, AHEAD, [(1.6, 8.6), (5.2, 7.4), (8.2, 4.4), (9.4, 0.8)], around=12, dents=0.03, surface="steel", ends=False, wear=0.8)
    p.turned(middle, AHEAD, [(2.0, 8.2), (0.0, 14.2), (-3.4, 20.4), (-5.0, 21.2)], around=18, dents=0.03, surface="rust", ends=False)
    p.hoop(middle - np.array((4.8, 0, 0)), AHEAD, 21.6, 2.6, 2.4, 18, "steel", 0.35)
    for k in range(8):
        a = np.radians(45 * k + 12)
        p.rivet(middle + (-2.2, np.cos(a) * 18.4, np.sin(a) * 18.4), unit((1, np.cos(a) * 0.4, np.sin(a) * 0.4)), 1.5)
    p.iron([middle + (-4, -9, 0), middle + (-6.5, 0, 0), middle + (-4, 9, 0)], 3.2, 1.6, AHEAD, 0.4, 6)
    for k, (degrees, long, wide) in enumerate(((198, 62, 15), (342, 50, 13), (262, 40, 11))):
        a = np.radians(degrees)
        strip_of_cloth(p, k + 1, middle + (-5.4, np.cos(a) * 20.5, np.sin(a) * 20.5), long, wide, unit((-1, 0.35 * np.cos(a), 0)))
    return {"RoundShield": (p, ZERO)}


def thrown_sword(seed=521):
    """SKIRMISH: a short, broad throwing sword, its point toward +x, 74 cm long; it turns about its middle in the air. It is one piece."""
    p = Pieces(seed)
    p.piece(0, ZERO, 40)
    p.rope([(-33, 0, 0), (-17, 0, 0)], 1.6, 6, count=4, surface="leather")
    p.turned((-37, 0, 0), AHEAD, [(0, 1.2), (1.4, 3.0), (3.6, 3.0), (4.8, 1.5)], around=8)
    p.iron([(-15.5, -8.5, 0), (-14.8, 0, 0), (-15.5, 8.5, 0)], 2.6, 2.6, AHEAD, 0.6, 6)
    p.blade([(-14, 0, 0), (6, 0, 0), (24, 0, 0), (37, 0, 0)], (7.4, 6.4, 9.0, 0.6), 1.9, LEFT, 9, both=True, nicks=0.06)
    # A SCRAP OF RED-BROWN LEATHER at the pommel would be a sign of another weapon; a cord is wound there instead.
    p.coil((-32, 0, 0), AHEAD, 3.5, 2.0, 2, 0.7, 4, 6)
    return {"ThrownSword": (p, ZERO)}


def dented_shield(p, foot, out, wide, high):
    """A tall iron shield that has been struck many times. It stands on the floor at `foot`, its face toward `out`, and its lower end is driven in."""
    out, foot = unit(out), np.asarray(foot, float)
    side = np.cross(UP, out)
    columns, rows = 6, 8
    u, v = np.meshgrid(np.linspace(-1, 1, columns), np.linspace(0, 1, rows))
    # BROAD ABOVE, NARROWER BELOW, its upper edge a little higher in the middle.
    half = wide / 2 * np.clip(0.62 + 0.75 * v, 0, 1.0) * (1 + p.rng.uniform(-0.015, 0.015, (rows, 1)))
    lift = -7 + (high + 7) * v + 4.0 * (1 - u**2) * v**6
    deep = -7.0 * u**2
    for _ in range(5):
        a, b, r, d = p.rng.uniform(-0.75, 0.75), p.rng.uniform(0.3, 0.95), p.rng.uniform(0.16, 0.34), p.rng.uniform(4.0, 8.0)
        deep = deep - d * np.exp(-((u - a) ** 2 + (1.3 * (v - b)) ** 2) / r**2)
    front = foot + side * (u * half)[..., None] + np.array(UP) * lift[..., None] + out * deep[..., None]
    low, tall = p.strip("iron")
    back_low, back_tall = p.strip("rust")
    start = p.rng.uniform(0, 200, 2)
    for face_up, points, lowest, room, first in ((True, front, low, tall, start[0]), (False, front - out * 1.3, back_low, back_tall, start[1])):
        along = lift - lift.min()
        across = (u * half - (u * half).min())
        across = across * min(1.0, room / np.ptp(across))
        uv = np.stack(((along + first) / LONG_CM, lowest + across / LONG_CM), -1).reshape(-1, 2)
        faces = [(i * columns + j, i * columns + j + 1, (i + 1) * columns + j + 1, (i + 1) * columns + j) for i in range(rows - 1) for j in range(columns - 1)]
        if not face_up:
            faces = [f[::-1] for f in faces]
        p.add(points.reshape(-1, 3), faces, [uv[list(f)] for f in faces], shade=np.clip(0.35 + 0.55 * v, 0, 1).ravel())
    edge = np.vstack((front[1:, 0][::-1], front[1:, -1])) - out * 0.6
    top = front[-1] - out * 0.6
    p.rope(np.vstack((edge[:rows - 1][::-1], top[1:-1], edge[rows - 1:][::-1])), 1.7, 4, count=17, surface="iron", soft=0.34)
    middle = foot + np.array(UP) * high * 0.6 - out * 1.0
    p.turned(middle, out, [(0, 9.5), (3.4, 7.8), (6.0, 2.0)], around=9, dents=0.06)
    for a, b in ((-0.62, 0.82), (0.62, 0.82), (-0.55, 0.36), (0.55, 0.36)):
        p.rivet(foot + side * a * wide / 2 + np.array(UP) * high * b - out * 1.6, out, 1.8, 4)


def stuck_bolt(seed=531):
    """SHIELD WALL: what is seen of a shot that stopped in the boards. Zero is where it goes into the wood; it points toward +x and is one piece."""
    p = Pieces(seed)
    p.piece(0, ZERO, 40)
    bolt_model(p, (-40, 0, 0), (5, 0, 0), thick=3.0, head=9)
    # THE WOOD IT SPLIT, standing out round it.
    for k in range(3):
        out = around(120 * k + 40 + p.rng.uniform(-15, 15), 1)[[2, 0, 1]]
        root = out * 2.2
        p.beam([root, root + out * p.rng.uniform(2, 4) - np.array(AHEAD) * p.rng.uniform(3, 7)], (1.6, 0.5), 0.7, np.cross(AHEAD, out), cut=0.15, every=30, rough=0.1)
    return {"StuckBolt": (p, ZERO)}


def ring_of_shields(seed=541):
    """FORTRESS: eight dented shields round the player, rim over rim, hip-high, on a circle 1.6 m wide. Each is a piece and hangs at its foot."""
    p = Pieces(seed)
    for k in range(8):
        degrees = 45 * k + 22.5 + p.rng.uniform(-3, 3)
        # EVERY SECOND ONE STANDS A LITTLE FARTHER OUT, so that the rims lie over each other.
        foot = around(degrees, 80 if k % 2 else 86)
        p.piece(k, foot, 100, degrees)
        dented_shield(p, foot, around(degrees + p.rng.uniform(-4, 4)), 70 * p.rng.uniform(0.94, 1.05), 84 * p.rng.uniform(0.92, 1.07))
        p.piece(k, foot, 100, degrees)
        for _ in range(3):
            super(Pieces, p).clod(foot + p.rng.uniform(-22, 22, 3) * (1, 1, 0), p.rng.uniform(3, 6.5), "earth", 0.6)
    return {"RingOfShields": (p, ZERO)}


def broken_earth(p, at, size, stony):
    """What a plough throws up: one torn lump with corners, smaller ones that hang on it, and crumbs. Nothing of it is round."""
    rough = super(Pieces, p).clod
    rough(at, size * 0.78, "earth", 0.8)
    for _ in range(3):
        d = unit(p.rng.normal(size=3) * (1, 1, 0.7))
        rough(at + d * size * p.rng.uniform(0.5, 0.8), size * p.rng.uniform(0.36, 0.58), "earth", 0.85)
    if stony:
        # A BROKEN PIECE OF THE FLOOR'S STONE sticks out of it.
        d = unit(p.rng.normal(size=3) + (0.4, 0, 0.8))
        middle = at + d * size * 0.7
        p.beam([middle - d * size * 0.7, middle + d * size * 0.55], size * p.rng.uniform(0.6, 1.0), size * p.rng.uniform(0.28, 0.42), p.rng.normal(size=3), "iron", "iron", cut=1.8, every=40,
               rough=1.1, chips=0.7)
    for _ in range(2):
        rough(at + p.rng.uniform(-1, 1, 3) * size * 1.15, size * p.rng.uniform(0.12, 0.24), "earth", 0.9)


def heap(seed=561):
    """SHIELD CHARGE: earth and broken stone that pile up before the shield, along +x: 140 cm wide, 50 cm high when all of it is there. Its pieces come in the order
    in which it grows, so the game has one model for every size."""
    p = Pieces(seed)
    for k in range(HEAP_PIECES):
        share = k / (HEAP_PIECES - 1)
        # FROM THE MIDDLE OUTWARD AND UPWARD, a crescent that bends back round the shield. Each new piece goes to the opposite side of the last.
        y = (1 if k % 2 else -1) * p.rng.uniform(0.0, 1.0) ** 0.8 * (24 + 48 * share)
        room = max(1 - (y / 86) ** 2, 0.12)
        # HIGH ONLY WHERE THERE IS SOMETHING UNDER IT: over the middle line of the crescent, and lower toward its two edges.
        side = p.rng.uniform(-1, 1)
        z = 3 + p.rng.uniform(0.35, 1.0) * 52 * share * room * (1 - 0.6 * side**2)
        x = 4 + 28 * room + 15 * side * (1 - 0.5 * share)
        size = p.rng.uniform(8.5, 15) * (1.1 - 0.25 * share)
        at = np.array((x, y, z))
        p.piece(k, at, size * 1.9, p.rng.uniform(0, 360))
        broken_earth(p, at, size, k % 4 == 1)
    return {"Heap": (p, ZERO)}


def gear():
    return round_shield() | thrown_sword() | stuck_bolt() | ring_of_shields() | heap()


#: The most triangles each may have. One player carries one of each; of the thrown sword and of the stuck bolt there may be twelve.
MOST = {"RoundShield": 1100, "ThrownSword": 500, "StuckBolt": 400, "RingOfShields": 3600, "Heap": 7200}
CLOTHED = ("RoundShield",)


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
    # WHERE EACH STANDS IN THE PICTURE: it, and the figure that carries it.
    places = {"RoundShield": (-300, -26, 118), "ThrownSword": (-120, -14, 62), "StuckBolt": (-200, -30, 90), "RingOfShields": (80, 0, 0), "Heap": (290, -42, 0)}
    for name, (pile, middle) in gear().items():
        look = cloth if name in CLOTHED else war
        thing = machines.build(name, pile, np.asarray(middle, float), look, 38)
        told_apart(thing, pile)
        machines.save_fbx(thing, folder)
        x, y, z = places[name]
        thing.location = (x, y, z)
        # TOWARD THE CAMERA, as a figure that comes at it holds them.
        thing.rotation_euler = (0, np.radians(28) if name == "ThrownSword" else 0, np.radians(-90))
        person(place=(x, 0, 0))
    machines.dark_floor()
    use_graphics_card(96)
    machines.two_lamps()
    game_camera(800, (0, 0, 60))
    machines.taken(folder, "gear_game", (2560, 1440))
    for number, (name, eye, at) in enumerate((("RoundShield", (-330, -170, 190), (-300, -20, 105)), ("ThrownSword", (-150, -150, 150), (-120, -14, 60)),
                                              ("RingOfShields", (80, -290, 250), (80, 0, 35)), ("Heap", (260, -260, 200), (290, -40, 25)))):
        camera(eye, at, 55)
        machines.taken(folder, f"gear_near_{number + 1}_{name}", (1200, 900))


if __name__ == "__main__":
    if "--" in sys.argv:
        main()
    else:
        count()
