"""The pictures of the skill bar for Demonic's Wand and Whip. `skillpic_scenes.py` renders them; `skillpic_demonic.py`
has what they are put together from. The Wand is dark red and black smoke, the Whip thin lines.
"""

from __future__ import annotations

import numpy as np
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Field, Tube, _rotation, noise, spline, tube_mesh
from skillpic_demonic import BLOOD_RED, frame, imp, kit, light, only_near, person, stone_floor, top_of
from skillpic_demonic_b import chain


def put_wand(turn, place, big=1.0, *, coal=9.0, fuel=0.0):
    iron, wood, ember = shapes.wand()
    turn = np.asarray(turn, float) * big
    s.solid("iron", iron, s.black_steel(1.9, (0.62, 0.55, 0.50)), (0.04, 1.6), turn, place)
    s.solid("wood", wood, s.charred(3, 0, 0.1, (0.026, 0.019, 0.016), (0.15, 0.105, 0.078)), (0.05, 2.0), turn, place)
    s.solid("coal", ember, s.charred(1.8, coal, 0.13, (0.035, 0.012, 0.008), (0.20, 0.05, 0.03), None, 0.66), (0.12, 2.2), turn, place, lambda c: {"fuel_back": np.full(len(c), fuel), "fuel_front": np.zeros(len(c))})


def put_whip_grip(turn, place, big=1.0):
    iron, grip = shapes.whip_grip()
    turn = np.asarray(turn, float) * big
    s.solid("iron", iron, s.black_steel(1.9), (0.04, 1.6), turn, place)
    s.solid("grip", grip, s.leather((0.050, 0.030, 0.020), (0.20, 0.13, 0.09)), (0.04, 2.0), turn, place)


def burning_lash(points, thick=1.5, tip=0.35, heat=9.0, fire=0.55, count=None):
    """A lash of three charred leather strands twisted round each other; fire shows between them and licks up off them."""
    points = np.asarray(points, float)
    long = np.linalg.norm(np.diff(points, axis=0), axis=1).sum()
    line = spline(points, count or int(min(900, 8 + long / thick * 5)))
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    one = np.cross(way, (0.21, 0.9, 0.37))
    one /= np.linalg.norm(one, axis=1, keepdims=True)
    two = np.cross(way, one)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    r = thick * np.interp(gone / gone[-1], (0, 1), (1, tip))
    turn = np.cumsum(np.gradient(gone) / (r * 1.55))
    skin = s.leather((0.034, 0.020, 0.014), (0.21, 0.125, 0.080))
    for k in range(3):
        a = 2 * np.pi * k / 3 + turn
        c, f, _ = tube_mesh(line + (0.60 * r)[:, None] * (np.cos(a)[:, None] * one + np.sin(a)[:, None] * two), 0.47 * r, 9)
        kit.new_mesh("strand", c, f).data.materials.append(skin)
    c, f, _ = tube_mesh(line, 0.56 * r, 10)
    kit.new_mesh("core", c, f).data.materials.append(s.light_itself((1.0, 0.20, 0.016), heat))
    s.fuel_tube(line + (0, thick, 0), 0.8 * r, back=fire)
    s.fuel_tube(line - (0, thick * 1.2, 0), 0.30 * r, front=0.55 * fire)
    return line


def snap(at, size, rng, many=17):
    """The bright end of a crack: many fine rays of unequal length."""
    for a in np.linspace(0, 2 * np.pi, many + 1)[:-1] + rng.uniform(-0.15, 0.15, many):
        q = np.linspace(0, 1, 8)
        s.fuel_tube(at + np.outer(0.4 + rng.uniform(0.3, 1.0) * size * q, (np.cos(a), -0.1, np.sin(a))), size * rng.uniform(0.02, 0.05) * (1 - 0.93 * q), line=1.1, back=0.3)
    light(at + (0, -6, 0), 160 * size**2, 2)


#: Letters of no real script: strokes in a box from -1 to 1, each a row of places.
LETTERS = (
    (((-0.6, 1), (-0.6, -1)), ((-0.6, 0.6), (0.6, 0.1), (-0.3, -0.35))),
    (((0, 1), (0, -1)), ((-0.7, 0.5), (0, 0.05), (0.7, 0.5)), ((-0.45, -0.6), (0.45, -0.6))),
    (((-0.6, -1), (0, 1), (0.6, -1)), ((-0.75, -0.1), (0.75, 0.15))),
    (((0.5, 1), (-0.5, 0.35), (0.5, -0.3), (-0.4, -1)), ((0.0, 0.05), (-0.75, -0.25))),
    (((-0.5, 1), (-0.5, -0.4), (0.6, -1)), ((0.55, 0.9), (0.55, 0.0)), ((-0.5, 0.2), (0.55, 0.45))),
    (((0, 1), (-0.65, 0.2), (0, -0.5), (0.65, 0.2), (0, 1)), ((0, -0.5), (0, -1))),
    (((-0.7, 0.8), (0.7, 0.8)), ((0.1, 0.8), (-0.2, -0.2), (0.4, -1)), ((-0.6, -0.4), (0.5, -0.2))),
)


def letter(which, middle, right, up, size, thick, **keys):
    """One burning letter in the plane of `right` and `up`."""
    right, up = np.asarray(right, float), np.asarray(up, float)
    for stroke in LETTERS[which % len(LETTERS)]:
        p = spline(np.array([middle + size * (x * 0.72 * right + z * up) for x, z in stroke]), 26) if len(stroke) > 2 else np.linspace(*[middle + size * (x * 0.72 * right + z * up) for x, z in stroke], 26)
        s.fuel_tube(p, thick * np.interp(np.linspace(0, 1, 26), (0, 0.15, 0.7, 1), (0.6, 1.15, 0.9, 0.35)), **keys)


def crooked(a, b, rng, many=11, off=5.0):
    """A line from a to b with sharp corners."""
    p = np.array([a + (b - a) * q + rng.normal(0, off, 3) * (0 < q < 1) for q in np.linspace(0, 1, many)])
    return np.concatenate([np.linspace(p[k], p[k + 1], 7)[:-1] for k in range(many - 1)] + [p[-1:]])


# the wand -------------------------------------------------------------------------------------------------------------------------------------


def hex_of_cinders():
    """A ring of burning letters closes round a demon whose skin breaks into glowing flakes."""
    imp("stands", _rotation((0, 0, -8)), (0, 0, 0), 0.92)
    for high, reach, many, size, first in ((70, 41, 11, 9.5, 0),):
        for k in range(many):
            a = 2 * np.pi * k / many + 0.2
            middle = np.array((reach * np.cos(a), reach * np.sin(a), high + 5 * np.cos(a)))
            front = np.sin(a) < 0.15
            letter(k + first, middle, (-np.sin(a), np.cos(a), 0) if front else (np.sin(a), -np.cos(a), 0), (0, 0, 1), size, 0.95, line=1.0 if front else 0.35, back=0.35)
    rng = np.random.default_rng(3)
    at = np.stack((rng.normal(0, 17, 200), rng.normal(-6, 9, 200), rng.uniform(40, 120, 200)), 1)
    s.flakes(at, rng.uniform(0.4, 1.7, 200), s.light_itself((1.0, 0.09, 0.012), 6), 6)
    light((0, -34, 72), 1.0e5, 14, BLOOD_RED)
    s.lights((0, 0, 75), 95, 0.5, key=1.1)
    s.straight_view(116, (0, 0, 76), 11)


def malefice():
    """A crooked bolt of dark fire goes from the wand to a demon, and from it black threads to two others."""
    rng = np.random.default_rng(8)
    tip = np.array((-29.0, -26, -20))
    way = np.array((0.56, 0.20, 0.52))
    turn = frame(way, (0.6, -0.6, 0))
    put_wand(turn, tip - turn @ np.array((0, 0, 31)) * 1.0, 1.0, coal=14, fuel=0.7)
    goal = np.array((8.0, 14, 16))
    imp("stands", _rotation((0, 0, -30)), goal - np.array((0, 0, 78)) * 0.50, 0.50)
    p = crooked(tip, goal, rng, 9, 3.4)
    s.fuel_tube(p, np.full(len(p), 1.0), back=0.75, line=1.0)
    black = s.charred(3, 0, 0.05, (0.004, 0.003, 0.003), (0.03, 0.022, 0.02))
    for x, y, z, turn in ((39, 40, 34, -40), (41, 32, -17, -30)):
        other = np.array((x, y, z), float)
        imp("stands", _rotation((0, 0, turn)), other - np.array((0, 0, 78)) * 0.34, 0.34)
        for _ in range(3):
            line = crooked(goal, other, rng, 8, 2.6)
            c, f, _ = s.tube_mesh(spline(line[::4], 60), np.full(60, 0.55), 8)
            kit.new_mesh("thread", c, f).data.materials.append(black)
        light(other + (0, 16, 4), 2.6e4, 5, BLOOD_RED)
    light(goal + (0, 18, 4), 9e4, 9, BLOOD_RED)
    light(goal + (-6, -10, 2), 3e4, 4, BLOOD_RED)
    s.lights((0, 0, 0), 80, 0.7, key=1.3)
    s.straight_view(100, (2, 0, 3))


def anathema():
    """Burning letters fall from above; one is branded on the brow of the demon before us, whose eyes glow red."""
    big = 1.0
    things = imp("bound", _rotation((0, 0, 0)), (0, 0, 0), big)
    head = top_of(things, (0.0, 0), 5.0)
    letter(2, head + (0, -9, -4), (1, 0, 0), (0, 0.35, 0.94), 7.0, 1.0, line=1.4, front=0.5)
    rng = np.random.default_rng(5)
    for k, (x, z, size) in enumerate(((-28, 34, 9), (2, 44, 10), (29, 29, 9), (-39, 9, 6.5), (38, 2, 6))):
        middle = head + np.array((x, 4 + 5 * (k % 2), z - 6.0))
        letter(k + 3, middle, (np.cos(0.2 * (k - 2)), 0, np.sin(0.2 * (k - 2))), (-np.sin(0.2 * (k - 2)), 0, np.cos(0.2 * (k - 2))), size, 1.05, line=0.75, back=0.5)
        t = np.linspace(0, 1, 16)
        for off in (-0.45, 0.3):
            s.fuel_tube(np.stack((middle[0] + off * size + 0 * t, middle[1] + 3 + 0 * t, middle[2] + size * 1.1 + 20 * rng.uniform(0.7, 1.2) * t), 1), 0.35 * (1 - t) + 0.03, back=0.35, line=0.10)
    light(head + (0, -22, 14), 5e4, 8, BLOOD_RED)
    s.lights(head, 80, 0.8, key=1.3)
    s.straight_view(100, head + (0, 0, 7), 3)


def foul_wake():
    """The smoky shape of someone, black and without a face, sinks into low dirty red flames."""
    things, _ = person("stands", _rotation((0, 0, 24)))
    for thing in things:
        c = s.as_it_is(thing)
        thing.data.materials.clear()
        thing.data.materials.append(s.charred(9, 5, 0.10, (0.012, 0.009, 0.009), (0.075, 0.055, 0.050), "hot", 0.55))
        s.known_there(thing, hot=np.clip((70 - c[:, 2]) / 60, 0, 1), fuel_back=0.8 * (c[:, 2] > 60), fuel_front=0.8 * (c[:, 2] < 26))
    for y, strong in ((18, 0.95), (-12, 0.0)):
        t = np.linspace(-1, 1, 60)
        s.fuel_tube(np.stack((92 * t, y + 0 * t, 3 + 3 * noise(np.stack((t * 90, 0 * t, 0 * t), 1), 14, 3)), 1), 8 * (1 - 0.6 * np.abs(t)), back=strong, front=0.0 if strong else 0.85)
    light((0, -40, 16), 2.4e5, 14, BLOOD_RED)
    s.lights((0, 0, 90), 130, 1.0, key=0.9)
    s.straight_view(204, (0, 0, 92), 5)


def whisper_of_madness():
    """A demon's head from the side; a thread of red smoke winds into its ear, and smoke comes from its eyes."""
    things = imp("stands", _rotation((0, 0, 66)), (0, 0, 0), 1.0)
    head = top_of(things, (18.0, 0), 5.0) + (-4, 0, -9)
    t = np.linspace(0, 1, 120)
    p = np.stack((head[0] - 60 + 58 * t, head[1] - 16 + 0 * t, head[2] + 30 * (1 - t) ** 1.2 * np.cos(9 * t) - 8 * (1 - t)), 1)
    rng = np.random.default_rng(6)
    for k in range(9):
        # SMOKE is many thin threads that wind round each other and meet in the ear.
        off = np.stack((0 * t, 0 * t, np.sin(11 * t + k) + 0.6 * np.sin(23 * t + 2 * k)), 1) * (3.6 * (1 - t) ** 0.8)[:, None]
        s.fuel_tube(p + off, rng.uniform(0.35, 1.1) * np.interp(t, (0, 0.6, 1), (1.3, 1.0, 0.5)), front=rng.uniform(0.4, 0.8), back=0.4, line=0.05)
    s.fuel_tube(head + np.array((7, -8, 3)) + np.linspace(-1, 1, 6)[:, None] * (2, 0, 0), np.full(6, 1.6), front=0.8, back=0.9)
    light(head + (-18, -24, 4), 4e4, 8, BLOOD_RED)
    s.lights(head, 75, 0.9, key=1.3)
    s.straight_view(88, head + (-12, 0, 2))


def basic_wand():
    """A small thin spark of dark fire flies off, a short thread of smoke behind it; the wand below."""
    tip = np.array((-13.0, 0, -13))
    way = np.array((0.70, -0.10, 0.62))
    turn = frame(way, (0.6, -0.6, 0))
    put_wand(turn, tip - turn @ np.array((0, 0, 31)), 1.0, coal=9)
    t = np.linspace(0, 1, 24)
    spark = np.array((21.0, 0, 18))
    s.fuel_tube(spark - way * (13 * (1 - t))[:, None], np.interp(t, (0, 0.85, 1), (0.1, 1.3, 0.3)), back=0.9, line=0.8)
    s.fuel_tube(spark - way * (30 * (1 - t))[:, None] + (0, 3, 0), np.interp(t, (0, 1), (0.3, 1.1)), back=0.45)
    light(spark, 1.0e4, 2, BLOOD_RED)
    s.lights((0, 0, 0), 55, 0.4, key=1.5)
    s.straight_view(66)


# the whip -------------------------------------------------------------------------------------------------------------------------------------


def coil_of_embers():
    """The burning whip lies round someone in wide slow coils."""
    things, _ = person("runs", _rotation((0, 0, 20)))
    del things
    t = np.linspace(0, 1, 260)
    a = 2 * np.pi * (3.1 * t + 0.1)
    r = 58 + 14 * np.sin(np.pi * t)
    p = np.stack((r * np.cos(a), r * np.sin(a) * 0.9, 34 + 118 * t + 9 * np.cos(a + 0.6)), 1)
    burning_lash(p, 3.0, 0.6)
    for k in (40, 128, 215):
        light(p[k] * (0.72, 0.72, 1), 9e4, 6)
    s.lights((0, 0, 95), 130, 0.6, key=1.35)
    s.straight_view(200, (0, 0, 96), 12)


def searing_lash():
    """One long bent line of fire from the whip's grip to a bright snap."""
    hold = np.array((-35.0, 0, -29))
    way = np.array((0.42, -0.1, 0.90))
    turn = frame(way, (0.9, -0.3, 0))
    put_whip_grip(turn, hold, 1.0)
    p = spline(np.array((hold + turn @ np.array((0, 0, 15)), (-24, 0, 6), (-12, 0, 29), (9, 0, 33), (18, 0, 14), (10, 0, -5), (20, 0, -22), (38, 0, -14.0))), 160)
    burning_lash(p, 2.5, 0.35)
    snap(p[-1], 12, np.random.default_rng(4))
    s.lights((0, 0, 0), 75, 0.4, key=1.4)
    s.straight_view(92, (-1, 0, 1))


def the_gathering():
    """Many burning cords go out to all sides from one fist, each with a hook at its end."""
    things, grips = person("raises", _rotation((0, 0, 0)))
    at = grips["r"][1]
    only_near(things, at + (0, 0, -20), 24)
    rng = np.random.default_rng(4)
    for k in range(8):
        # EACH CORD goes its own way, some toward us and some away, and carries an iron hook.
        a = np.radians(-22 + 224 / 7 * k + rng.uniform(-5, 5))
        far = rng.uniform(41, 53)
        out, side = np.array((np.cos(a), rng.uniform(-0.75, 0.35), np.sin(a))), np.array((-np.sin(a), 0, np.cos(a)))
        q = np.linspace(0, 1, 40)
        p = at + (0, -2, 0) + out * (far * q)[:, None] + side * (rng.uniform(-6, 6) * np.sin(np.pi * q) + rng.uniform(-2.5, 2.5) * np.sin(2 * np.pi * q))[:, None]
        burning_lash(p, 1.75, 0.8)
        f = Field((-8, -3, -4), (8, 3, 17), 0.3)
        b = np.linspace(np.pi, -0.35 * np.pi, 30)
        f.add(Tube(np.vstack(((-4.6, 0, -2), np.stack((4.6 * np.cos(b), 0 * b, 6 + 5.4 * np.sin(b)), 1))), np.interp(np.linspace(0, 1, 31), (0, 0.6, 1), (1.0, 1.05, 0.08))), 0.3)
        s.solid("hook", f, s.black_steel(2.2), (0.04, 1.5), frame(p[-1] - p[-3], side) * 1.15, p[-1] + out * 1.5 + side * 4.6 * 1.15)
    light(at + (0, -8, 6), 3e4, 4)
    s.lights(at, 80, 0.8, key=1.2)
    s.straight_view(124, at + (0, 0, 6))


def reel():
    """The whip has bitten into the ground before us; its burning line goes back to someone who is pulled along it."""
    bite = np.array((30.0, -40, 0))
    things, grips = person("hooks", _rotation((0, 0, 38)) @ _rotation((38, 0, 0)), (-44, 84, 34))
    del things
    a = grips["r"][1]
    q = np.linspace(0, 1, 30)[:, None]
    burning_lash(a + (bite - (0, 0, 4) - a) * q, 3.4, 0.9)

    def hot(x, y, border):
        r = np.hypot(x - bite[0], y - bite[1])
        return np.clip(1.15 - border / (0.6 + 3.4 * np.exp(-r / 14)), 0, 1) * np.exp(-r / 26) * 1.3
    stone_floor((0, 10), (160, 130), 0, 27, 0.8, hot, 0.8, 20.0)
    rng = np.random.default_rng(6)
    for _ in range(12):
        an, r = rng.uniform(0, 2 * np.pi), rng.uniform(6, 20)
        corners, faces = s.rock(rng, rng.uniform(1.5, 4.5))
        thing = kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + bite + (r * np.cos(an), r * np.sin(an), rng.uniform(2, 14)), faces, smooth=False)
        thing.data.materials.append(s.charred(9, 0, 0.1, (0.05, 0.044, 0.04), (0.2, 0.175, 0.16)))
    light(bite + (0, -10, 12), 9e4, 7)
    s.lights((-10, 20, 60), 170, 0.9, key=1.5)
    kit.camera((36, -300, 92), (-8, 10, 66), 35)


def tether():
    """A burning chain hangs between two demons, tight and white in its middle."""
    ends = []
    for side in (-1, 1):
        place = np.array((side * 45.0, 0, 0))
        imp("stands", _rotation((0, side * 9, -side * 50)), place, 0.72)
        ends.append(np.array((side * 36.0, -13, 62)))
    a, b = ends
    t = np.linspace(0, 1, 60)[:, None]
    line = a + (b - a) * t - np.array((0, 0, 7.0)) * (4 * t * (1 - t))
    chain(line, 1.75, s.charred(2.2, 9, 0.2, (0.05, 0.022, 0.016), (0.42, 0.16, 0.09), None, 0.66), 0.4)
    s.fuel_tube(line[14:46] + (0, 1.5, 0), np.interp(np.linspace(-1, 1, 32), (-1, 0, 1), (0.05, 0.45, 0.05)), line=0.7, back=0.3)
    light((0, -14, 58), 8e4, 6)
    s.lights((0, 0, 55), 100, 0.6, key=1.35)
    s.straight_view(128, (0, 0, 57), 3)


def basic_whip():
    """The grip, a thin line of fire along the lash, and one small bright snap."""
    hold = np.array((-30.0, 0, -8))
    way = np.array((0.93, -0.12, 0.30))
    turn = frame(way, (0.3, -0.5, -0.8))
    put_whip_grip(turn, hold, 1.0)
    p = spline(np.array((hold + turn @ np.array((0, 0, 15)), (-4, 0, 8), (10, 0, 12), (21, 0, 4), (30, 0, 7.0))), 100)
    burning_lash(p, 1.35, 0.4, 5.0, 0.30)
    snap(p[-1], 5.5, np.random.default_rng(3), 13)
    s.lights((0, 0, 0), 60, 0.35, key=1.5)
    s.straight_view(74, (0, 0, 1))


PICTURES = {k.__name__: k for k in (hex_of_cinders, malefice, anathema, foul_wake, whisper_of_madness, coil_of_embers, searing_lash, the_gathering, reel, tether, basic_wand, basic_whip)}
