"""The pictures of the skill bar for Demonic's Wand and Whip. `skillpic_scenes.py` renders them; `skillpic_demonic.py`
has what they are put together from. The Wand is dark red and black smoke, the Whip thin lines.
"""

from __future__ import annotations

import numpy as np
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Field, Tube, _rotation, noise, spline
from skillpic_demonic import BLOOD_RED, burning_lash, frame, imp, kit, light, only_near, person, snap, stone_floor, top_of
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


#: Letters of no real script: strokes in a box from -1 to 1, each a row of places.
LETTERS = (
    (((-0.7, 0.9), (0.1, 0.35), (-0.5, -0.3), (0.7, -1)), ((0.65, 0.95), (0.35, 0.1)), ((-0.75, -0.75), (-0.2, -0.9))),
    (((0, 1), (0, -1)), ((-0.75, 0.55), (0, 0.05), (0.75, 0.55)), ((-0.45, -0.6), (0.45, -0.6)), ((-0.3, 1), (0.3, 1))),
    (((-0.8, 0.2), (0, 1), (0.8, 0.2)), ((0, 1), (0, -0.4)), ((-0.6, -0.2), (0, -1), (0.6, -0.2))),
    (((0.5, 1), (-0.5, 0.35), (0.5, -0.3), (-0.4, -1)), ((-0.75, 0.9), (-0.2, 0.7)), ((0.3, -0.8), (0.75, -0.95))),
    (((-0.7, 1), (-0.25, -0.1), (-0.7, -1)), ((0.7, 1), (0.25, -0.1), (0.7, -1)), ((-0.25, -0.1), (0.25, -0.1))),
    (((0, 1), (-0.65, 0.2), (0, -0.5), (0.65, 0.2), (0, 1)), ((0, -0.5), (0, -1)), ((-0.45, -0.85), (0.45, -0.85)), ((0, 0.45), (0, 0.0))),
    (((-0.7, 0.8), (0.7, 0.8)), ((0.1, 0.8), (-0.2, -0.2), (0.4, -1)), ((-0.6, -0.4), (0.5, -0.2)), ((-0.6, 0.8), (-0.8, 0.3))),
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
    for high, reach, many, size, first in ((66, 46, 15, 6.6, 0),):
        for k in range(many):
            a = 2 * np.pi * k / many + 0.2
            middle = np.array((reach * np.cos(a), reach * np.sin(a), high + 11 * np.cos(a)))
            front = np.sin(a) < 0.15
            letter(k + first, middle, (-np.sin(a), np.cos(a), 0) if front else (np.sin(a), -np.cos(a), 0), (0, 0, 1), size, 0.80, line=1.0 if front else 0.45, back=0.6)
    rng = np.random.default_rng(3)
    at = np.stack((rng.normal(0, 17, 200), rng.normal(-6, 9, 200), rng.uniform(40, 120, 200)), 1)
    s.flakes(at, rng.uniform(0.4, 1.7, 200), s.light_itself((1.0, 0.09, 0.012), 6), 6)
    light((0, -34, 72), 1.0e5, 14, BLOOD_RED)
    s.lights((0, 0, 75), 95, 0.5, key=1.1)
    s.straight_view(122, (0, 0, 73), 23)


def malefice():
    """A crooked bolt of dark fire goes from the wand to a demon, and from it black threads to two others."""
    rng = np.random.default_rng(8)
    tip = np.array((-29.0, -26, -20))
    way = np.array((0.56, 0.20, 0.52))
    turn = frame(way, (0.6, -0.6, 0))
    put_wand(turn, tip - turn @ np.array((0, 0, 31)) * 1.0, 1.0, coal=14, fuel=0.7)
    goal = np.array((8.0, 14, 16))
    imp("stands", _rotation((0, 0, -30)), goal - np.array((0, 0, 78)) * 0.50, 0.50)
    p = crooked(tip, goal, rng, 13, 2.6)
    s.fuel_tube(p, np.interp(np.linspace(0, 1, len(p)), (0, 0.5, 1), (1.15, 0.75, 0.35)) * (1 + 0.5 * noise(p, 3, 2)), back=0.8, line=0.9)
    for _ in range(13):
        # THIN BRANCHES leave it at its corners, as from lightning, and a second thread runs along it.
        first = int(rng.uniform(0.05, 0.9) * len(p))
        end = p[first] + (goal - tip) * rng.uniform(0.10, 0.26) + rng.normal(0, 7, 3)
        side = crooked(p[first], end, rng, 6, 1.2)
        s.fuel_tube(side, np.linspace(0.42, 0.03, len(side)), back=0.6, line=0.35)
    q = crooked(tip, goal, rng, 17, 3.6)
    s.fuel_tube(q, np.linspace(0.35, 0.15, len(q)), back=0.6, line=0.4)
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
    """Everyone is damned at once: burning letters fall on three demons, each its own, and each has one burnt into its brow already."""
    rng = np.random.default_rng(5)
    for k, (x, y, big, turn) in enumerate(((0, -14, 0.74, -4), (-45, 30, 0.58, 14), (45, 34, 0.58, -20))):
        things = imp("stands", _rotation((0, 0, turn)), (x, y, 0), big)
        head = top_of(things, (float(x), y), 6.0)
        # THE BROW is the foremost place of the skull a little under its crest.
        c = np.concatenate([s.as_it_is(one) for one in things])
        c = c[(np.abs(c[:, 0] - head[0]) < 3) & (np.abs(c[:, 2] - head[2] + 13 * big) < 2)]
        if len(c):
            letter((2, 3, 5)[k], np.array((head[0], c[:, 1].min() - 1.2, head[2] - 12 * big)), (1, 0, 0), (0, 0.45, 0.89), 5.2 * big, 0.75 * big, line=1.5, front=0.7)
        size = 13.5 if k == 0 else 9.5
        middle = head + np.array((0, 2, 30 if k == 0 else 24))
        lean = 0.10 * (k - 1)
        letter((2, 3, 5)[k], middle, (np.cos(lean), 0, np.sin(lean)), (-np.sin(lean), 0, np.cos(lean)), size, 0.115 * size, line=0.85, back=0.8)
        for _ in range(26):
            # THE FALL: fine unequal streaks of heat above it.
            q = np.linspace(0, 1, 16)
            off = rng.uniform(-0.6, 0.6) * size
            s.fuel_tube(np.stack((middle[0] + off + 0 * q, middle[1] + 3 + 0 * q, middle[2] + size * rng.uniform(0.2, 1.0) + size * rng.uniform(0.5, 1.9) * q), 1), rng.uniform(0.10, 0.34) * (1 - q) + 0.02, back=0.45, line=0.06)
        light(middle + (0, -18, -8), 3.2e4, 6, BLOOD_RED)
    s.lights((0, 0, 60), 105, 0.7, key=1.4)
    s.straight_view(154, (0, 0, 66), 6)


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
    """A demon's face half from the side; red smoke winds in one thick thread into its ear and rises again out of its eyes."""
    turn = _rotation((0, 0, 34))
    imp("stands", turn, (0, 0, 0), 1.0)
    ear, middle = turn @ np.array((-14.0, -21, 101)), turn @ np.array((0, -33.0, 99))
    rng = np.random.default_rng(6)
    t = np.linspace(0, 1, 150)
    far = middle + (-50, -14, 34)
    for _ in range(60):
        # SMOKE is many thin threads that wind round each other: loose at the edge of the picture, close together at the ear.
        a, wide = rng.uniform(0, 2 * np.pi), abs(rng.normal(0, 1)) + 0.25
        loose = 7.5 * wide * (1 - t) ** 0.8 + 0.5
        p = far + (ear - far) * t[:, None] + np.stack((0 * t, 0 * t, 11 * np.sin(2 * np.pi * t) * (1 - t) ** 0.5), 1)
        p = p + loose[:, None] * np.stack((0.5 * np.cos(a + 9 * t), 0.3 * np.sin(a + 9 * t), np.sin(a + 9 * t)), 1)
        first = int(rng.uniform(0, 45))
        s.fuel_tube(p[first:], rng.uniform(0.35, 1.1) * np.interp(np.linspace(0, 1, 150 - first), (0, 0.2, 0.8, 1), (0.05, 1, 0.8, 0.4)), front=rng.uniform(0.3, 0.7), back=0.35, line=rng.uniform(0, 0.10))
    for side in (-1, 1):
        eye = turn @ np.array((side * 7.4, -45.0, 102.0))
        for _ in range(16):
            q = np.linspace(0, 1, 60)
            tall, lean, a = rng.uniform(12, 34), rng.normal(3, 3), rng.uniform(0, 6)
            p = eye + np.stack((lean * q + 2.2 * np.sin(6 * q + a) * q, -1.0 + 2 * q, tall * q), 1)
            s.fuel_tube(p, rng.uniform(0.3, 0.9) * np.interp(q, (0, 0.25, 1), (0.8, 1, 0.05)), front=rng.uniform(0.2, 0.5), back=0.4, line=0.05)
    light(ear + (-9, -12, 4), 2.6e4, 5, BLOOD_RED)
    s.lights(middle, 70, 0.9, key=1.5)
    s.straight_view(88, middle + (-6, 0, 6), 3)


def basic_wand():
    """A small thin spark of dark fire flies off, a short thread of smoke behind it; the wand below."""
    tip = np.array((-13.0, 0, -13))
    way = np.array((0.70, -0.10, 0.62))
    turn = frame(way, (0.6, -0.6, 0))
    put_wand(turn, tip - turn @ np.array((0, 0, 31)), 1.0, coal=9)
    t = np.linspace(0, 1, 24)
    spark = np.array((21.0, 0, 18))
    s.fuel_tube(spark - way * (9 * (1 - t))[:, None], np.interp(t, (0, 0.6, 0.85, 1), (0.05, 0.75, 0.55, 0.03)), back=0.9, line=0.9)
    rng = np.random.default_rng(4)
    for _ in range(30):
        long, off = rng.uniform(6, 21), rng.normal(0, 0.9, 3)
        s.fuel_tube(spark - way * (long * (1 - t))[:, None] + off * (1 - t)[:, None] * (1 + np.sin(5 * t))[:, None], rng.uniform(0.08, 0.30) * np.interp(t, (0, 0.8, 1), (0.05, 1, 0.05)), back=0.6, line=rng.uniform(0.1, 0.5))
    s.fuel_tube(spark - way * (30 * (1 - t))[:, None] + (0, 3, 0), np.interp(t, (0, 0.8, 1), (0.2, 0.8, 0.05)), back=0.45)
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
    burning_lash(p, 3.1, 0.35, 10.0, 1.0)
    snap(p[-1], 13, np.random.default_rng(4), way=(0.9, 0.2))
    s.lights((0, 0, 0), 75, 0.4, key=1.4)
    s.straight_view(92, (-1, 0, 1))


def the_gathering():
    """Many burning cords go out to all sides from one fist, each with a hook at its end."""
    things, grips = person("raises", _rotation((0, 0, 0)))
    at = grips["r"][1]
    only_near(things, at + (0, 0, -20), 70)
    rng = np.random.default_rng(4)
    for k in range(8):
        # EACH CORD goes its own way, some toward us and some away, and carries an iron hook.
        a = np.radians(-22 + 224 / 7 * k + rng.uniform(-5, 5))
        far = rng.uniform(41, 53)
        out, side = np.array((np.cos(a), rng.uniform(-0.75, 0.35), np.sin(a))), np.array((-np.sin(a), 0, np.cos(a)))
        q = np.linspace(0, 1, 40)
        p = at + (0, -2, 0) + out * (far * q)[:, None] + side * (rng.choice((-1, 1)) * rng.uniform(5, 11) * np.sin(np.pi * q) + rng.uniform(-5, 5) * np.sin(2 * np.pi * q))[:, None]
        burning_lash(p, 1.75, 0.8)
        f = Field((-8, -3, -4), (8, 3, 17), 0.3)
        b = np.linspace(np.pi, -0.35 * np.pi, 30)
        f.add(Tube(np.vstack(((-4.6, 0, -2), np.stack((4.6 * np.cos(b), 0 * b, 6 + 5.4 * np.sin(b)), 1))), np.interp(np.linspace(0, 1, 31), (0, 0.6, 1), (1.0, 1.05, 0.08))), 0.3)
        s.solid("hook", f, s.black_steel(1.2), (0.08, 1.5), frame(p[-1] - p[-3], side * (-1) ** k) * 0.95, p[-1] + out * 1.5 + side * (-1) ** k * 4.6 * 0.95)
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
    chain(line, 2.7, s.charred(3.4, 5, 0.12, (0.030, 0.018, 0.014), (0.26, 0.13, 0.09), None, 0.66), 0.4)
    s.fuel_tube(line[14:46] + (0, 1.5, 0), np.interp(np.linspace(-1, 1, 32), (-1, 0, 1), (0.05, 0.30, 0.05)), line=0.45, back=0.5)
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
    burning_lash(p, 1.35, 0.4, 3.0, 0.15)
    snap(p[-1], 5.0, np.random.default_rng(3), 13, way=(1, 0.2))
    s.lights((0, 0, 0), 60, 0.35, key=1.5)
    s.straight_view(74, (0, 0, 1))


PICTURES = {k.__name__: k for k in (hex_of_cinders, malefice, anathema, foul_wake, whisper_of_madness, coil_of_embers, searing_lash, the_gathering, reel, tether, basic_wand, basic_whip)}
