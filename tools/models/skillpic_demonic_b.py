"""The pictures of the skill bar for Demonic's Greatsword, Spear, Staff and Sword. `skillpic_scenes.py` renders them; `skillpic_demonic.py` has what
they are put together from. The Staff is darker and redder than the rest: black smoke, and hardly any orange.
"""

from __future__ import annotations

import numpy as np
import skillpic_iron as w
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Ball, Field, _rotation, noise, ridges, tube_mesh
from skillpic_demonic import BLOOD_RED, arc, drops, frame, imp, kit, light, only_near, person, snap, stone_floor


def blade(fields, turn, place, big=1.0, *, glow=None, fuel=None, bright=2.0, edge=(0.78, 0.74, 0.70), heat=9.0, steel=None):
    """A sword or a spear: steel first, then the grip or the shaft."""
    iron, grip = fields
    turn = np.asarray(turn, float) * big

    def layers(c):
        out = {}
        if glow:
            out["glow"] = glow(c)
        if fuel:
            out["fuel_back"], out["fuel_front"] = fuel(c)
        return out
    s.solid("steel", iron, steel or s.black_steel(bright, edge, heat if glow else 0.0), (0.04, 1.8), turn, place, layers)
    s.solid("grip", grip, s.leather((0.050, 0.030, 0.020), (0.20, 0.13, 0.09)), (0.04, 2.0), turn, place, layers if fuel else None)


def put_staff(turn, place, big=1.0, *, coal=9.0, fuel=None, bright=1.8):
    iron, wood, ember = shapes.staff()
    turn = np.asarray(turn, float) * big
    paint = (lambda c: dict(zip(("fuel_back", "fuel_front"), fuel(c), strict=True))) if fuel else None
    s.solid("iron", iron, s.black_steel(bright, (0.62, 0.55, 0.50)), (0.05, 1.8), turn, place, paint)
    s.solid("wood", wood, s.charred(5, 0, 0.1, (0.030, 0.022, 0.018), (0.16, 0.115, 0.085)), (0.12, 2.4), turn, place)
    s.solid("coal", ember, s.charred(3.6, coal, 0.13, (0.035, 0.012, 0.008), (0.20, 0.05, 0.03), None, 0.66), (0.25, 2.6), turn, place, paint)


def blade_edge(c, at, wide, broad):
    return np.clip(1 - np.abs(np.abs(c[:, 0]) - np.interp(c[:, 2], at, wide)) / broad, 0, 1)


def chain(points, thick, material, fuel=0.0):
    """Links along a line, every second one turned a quarter round it."""
    points = np.asarray(points, float)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))]
    many = max(3, int(gone[-1] / (thick * 4.6)))
    a = np.linspace(0, 2 * np.pi, 19)
    for k in range(many):
        here, there = (np.array([np.interp(gone[-1] * (k + j) / many, gone, points[:, i]) for i in range(3)]) for j in (0.0, 1.0))
        way = (there - here) / max(np.linalg.norm(there - here), 1e-6)
        one = np.cross(way, (0.2, 0.9, 0.35))
        one /= np.linalg.norm(one)
        one = one if k % 2 else np.cross(way, one)
        ring = (here + there) / 2 + thick * (3.5 * np.cos(a)[:, None] * way + 2.0 * np.sin(a)[:, None] * one)
        corners, faces, _ = tube_mesh(ring, np.full(19, thick), 10)
        thing = kit.new_mesh("link", corners, faces)
        thing.data.materials.append(material)
        if fuel:
            s.known_there(thing, fuel_back=np.full(len(corners), fuel), fuel_front=np.zeros(len(corners)))


# the greatsword -------------------------------------------------------------------------------------------------------------------------------


def unbroken():
    """Someone stands with the feet wide; broken dark stone with glowing cracks has grown up from the ground over legs and hips."""
    things, grips = person("wide", _rotation((0, 0, 14)))
    blade(shapes.greatsword(), *grips["r"], 0.95, bright=2.6)
    stone = s.charred(9.5, 7, 0.07, (0.040, 0.035, 0.033), (0.21, 0.185, 0.17), "hot", 0.46)
    rng = np.random.default_rng(11)
    at = np.concatenate([c[c[:, 2] < 92] for c in map(s.as_it_is, things)])
    # LARGE BLOCKS at the feet, small ones at the belt: together a heap that holds the legs.
    for spot in at[rng.choice(len(at), 330)]:
        high = spot[2] / 92
        out = np.array((spot[0], spot[1], 0)) * 0.30 * (1 - high) ** 2
        corners, faces = s.rock(rng, np.interp(high, (0, 0.5, 1), (13.0, 8.0, 3.2)) * rng.uniform(0.6, 1.2), (1.0, 0.8, 1.35), 0.75)
        thing = kit.new_mesh("crust", corners @ _rotation(rng.uniform(-35, 35, 3)).T + spot + out, faces, smooth=False)
        thing.data.materials.append(stone)
        s.known_there(thing, hot=np.full(len(corners), np.clip(1.15 - 0.85 * high, 0.15, 1)))
    stone_floor((0, 0), (150, 110), -1.0, 6, 1.1, lambda x, y, b: np.clip(1 - b / 0.7, 0, 1) * np.exp(-np.hypot(x, y) / 42) * 0.9, 0.9, 24.0)
    for x in (-34, 34):
        light((x, -34, 14), 1.1e5, 10)
    s.lights((0, 0, 90), 150, 0.6, key=1.7)
    s.straight_view(212, (0, 0, 92), 7)


def backswing():
    """The great blade held far back, slanting through the picture: red near the guard, white at its point."""
    way = np.array((0.80, 0.20, 0.57))
    at, wide = (6, 26, 28, 60, 108, 126, 138), (3.6, 3.5, 5.4, 5.2, 4.6, 3.4, 0.05)
    place = np.array((-41.0, -12, -33))

    def glow(c):
        return np.clip((c[:, 2] - 30) / 104, 0, 1) ** 1.7 * 1.7 + 0.10 + 0.45 * blade_edge(c, at, wide, 2.2) * np.clip((c[:, 2] - 20) / 70, 0, 1)
    things, grips = person("turns", _rotation((0, 0, 178)))
    hand = grips["r"][1]
    move = np.array(place) - hand
    for thing in things:
        thing.matrix_world = kit.Matrix.Translation(tuple(move)) @ thing.matrix_world
    only_near(things, place + (-14, 0, -2), 30)
    blade(shapes.greatsword(), frame(way, (0.45, -0.62, -0.42)), place, 0.80, glow=glow, heat=13, fuel=lambda c: (0.9 * np.clip((c[:, 2] - 70) / 50, 0, 1), 0 * c[:, 0]), steel=s.hot_iron(1.5))
    rng = np.random.default_rng(5)
    arc((-24, 14, -14), 73, -62, 41, (0.25, 1.5), back=0.85, line=0.40)
    for _ in range(34):
        # ONE WIDE ARC OF FIRE that the blade has drawn from low on the right up to its point: many threads that begin and end unequally.
        inner = 17 * rng.uniform(0, 1) ** 1.4
        first = rng.uniform(-70, 5)
        arc((-24, 14, -14), 72.5 - inner, first, min(41, first + rng.uniform(35, 100)), (0.08, rng.uniform(0.35, 1.25) * (1 - 0.035 * inner)), back=0.75 - 0.025 * inner, line=0.05)
    light(place + way * 92 + (0, -14, 0), 6e4, 6)
    s.lights((0, 0, 0), 75, 0.7, key=1.4)
    s.straight_view(116, (-6, 0, -4))


def the_whole_weight():
    """Someone holds the great sword over the head, and fire climbs from it."""
    things, grips = person("overhead", _rotation((0, 0, 22)))
    a, b = grips["r"][1], grips["l"][1]
    way = np.array((0.16, 0.12, 0.98))
    blade(shapes.greatsword(), frame(way, (0.90, -0.42, 0)), (a + b) / 2 - way * 2, 0.92, bright=2.4, fuel=lambda c: (1.0 * (c[:, 2] > 20), 0.35 * (c[:, 2] > 60)))
    s.lights((0, 0, 160), 160, 1.6, key=0.9)
    s.straight_view(236, (8, 0, 226), -4)


def inexorable():
    """Seen from behind: someone runs heavily behind a bent wall of fire."""
    person("low", _rotation((0, 0, 184)), (0, -30, 0))
    for k, (reach, strong) in enumerate(((150, 1.0), (138, 0.8))):
        a = np.radians(np.linspace(12, 168, 70))
        p = np.stack((reach * np.cos(a), reach * 0.72 * np.sin(a) + 25, 4 + 0 * a), 1)
        s.fuel_tube(p, np.interp(np.sin(a), (0.2, 1), (3, 11)) - 2 * k, back=strong)
    x, y = s.grid((-220, -200), (220, 200), 1.5)
    at = np.stack((x, y, 0 * x), -1)
    r = np.hypot(x / 150, (y - 25) / 108)
    ring = np.clip(1 - np.abs(r - 1) / 0.07, 0, 1) * (y > 25)
    s.ground(x, y, 3 * ridges(at, 22, 7), s.broken_stone(7, (0.045, 0.040, 0.037), (0.13, 0.115, 0.105)), hot=ring, deep=0.3 + 0 * x, fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((np.hypot(x, y - 20) - 150) / 45, 0, 1))
    for a in np.radians((35, 65, 90, 115, 145)):
        light((130 * np.cos(a), 92 * np.sin(a) + 20, 45), 9e5, 20)
    s.lights((0, 0, 60), 220, 0.4, key=1.0)
    kit.camera((0, -430, 190), (0, 10, 74), 33)


def buried_fire():
    """The great sword stands in dark ground among cracks that glow; nothing else."""
    def hot(x, y, border):
        r = np.hypot(x, y * 1.15)
        return np.clip(1.1 - border / (0.45 + 0.7 * np.exp(-r / 14)), 0, 1) * np.exp(-r / 24) * 1.25
    stone_floor((0, 0), (110, 80), 0, 9, 0.9, hot, 0.6, 15.0)
    way = np.array((0.10, 0.08, -1.0))
    blade(shapes.greatsword(), frame(way, (0.94, -0.34, 0)), np.array((-9.0, -7, 92.0)), 0.92, bright=2.4, glow=lambda c: np.clip((c[:, 2] - 70) / 40, 0, 1) * 0.8)
    light((0, -9, 7), 5e4, 6)
    s.lights((0, 0, 55), 95, 0.45, key=1.5)
    s.straight_view(142, (-2, 0, 55), 17)


def basic_greatsword():
    """The great sword at the end of its cut, point down; one long clean thin arc, a good half circle, goes round the whole picture."""
    a = np.radians(-62)
    way = np.array((np.cos(a), -0.12, np.sin(a)))
    middle = np.array((-21.0, 0, 13.0))
    blade(shapes.greatsword(), frame(way, (np.sin(a), 0.30, -np.cos(a))), middle, 0.61, bright=3.2)
    arc(middle + (0, 3, 0), 72, 128, -60, (0.03, 0.62), line=0.75, back=0.10)
    s.lights((0, 0, 0), 80, 0.35, key=1.9)
    s.straight_view(112, (6, 0, 3))


# the spear ------------------------------------------------------------------------------------------------------------------------------------


def impale():
    """The spear has gone through a demon and stays; fire creeps along its shaft."""
    big, turn = 0.86, _rotation((0, 0, -34))
    imp("stands", turn, (0, 0, 0), big)
    hit = np.array((0.0, 0, 62.0)) * big
    way = np.array((0.80, -0.34, -0.40))
    way /= np.linalg.norm(way)
    blade(shapes.spear(), frame(way, (0.3, 0.75, 0.2)), hit - way * 74, 1.0, bright=2.6, glow=lambda c: np.clip((c[:, 2] - 88) / 10, 0, 1) * 0.55)
    t = np.linspace(0, 1, 40)
    s.fuel_tube(hit - way * (12 + 34 * t)[:, None], np.interp(t, (0, 0.7, 1), (2.3, 1.9, 0.5)), front=0.95, line=0.10)
    light(hit - way * 20 + (0, -14, 4), 6e4, 5)
    s.lights((0, 0, 60), 95, 0.5, key=1.35)
    s.straight_view(136, (-6, 0, 60), 5)


def nail_down():
    """From above: a demon lies on cracked, burning ground, and the spear stands in it."""
    def hot(x, y, border):
        r = np.hypot(x, y)
        way_ = np.abs(y - 26 + 0.5 * x) + 5 * noise(np.stack((x, y, 0 * x), -1), 16, 4)
        run = np.clip(1.2 - way_ / 5, 0, 1) * (x < -26)
        return np.maximum(run, np.clip(1.1 - border / (0.5 + 1.0 * np.exp(-r / 20)), 0, 1) * np.exp(-r / 30) * 1.2)
    stone_floor((0, 0), (130, 120), 0, 13, 0.9, hot, 0.8, 17.0)
    lie = _rotation((-86, 0, 38))
    imp("pierced", lie, np.array((0, 0, 12.0)) - lie @ np.array((0, 0, 60)) * 0.86, 0.86)
    way = np.array((-0.16, -0.14, -0.98))
    blade(shapes.spear(), frame(way, (0.8, 0.5, 0)), np.array((0.0, 0, 14)) - way * 118, 1.0, bright=2.6)
    s.fuel_tube(np.stack((np.linspace(-110, -26, 40), 26 - 0.5 * np.linspace(-110, -26, 40), np.full(40, 1.0)), 1), np.full(40, 2.0), front=0.55)
    light((-4, -26, 34), 1.0e5, 12)
    s.lights((0, 0, 30), 130, 0.45, key=2.1)
    kit.camera((0, -190, 235), (4, 8, 36), 34)


def skewer():
    """One burning bar goes through three demons in a row, dark against it."""
    dark = s.charred(4, 0, 0.05, (0.020, 0.017, 0.016), (0.10, 0.082, 0.074))
    way = np.array((0.93, -0.30, 0.20))
    way /= np.linalg.norm(way)
    for far, turn in ((-52, 20), (-2, -16), (47, 34)):
        for thing in imp("stands", _rotation((0, 0, turn)), way * far - np.array((0, 0, 62.0)) * 0.62 + (0, 0, 1), 0.62):
            thing.data.materials.clear()
            thing.data.materials.append(dark)
        light(way * far + (0, -10, 0), 2.6e4, 3)
    blade(shapes.spear(), frame(way, (0.1, 0.8, 0.4)), way * -62, 1.0, bright=2.2, glow=lambda c: 0.9 + 0 * c[:, 0], heat=9)
    s.fuel_tube(way * np.linspace(-96, 74, 60)[:, None] + (0, -1.8, 0), np.full(60, 0.95), back=0.6, front=0.35, line=0.95)
    s.lights((0, 0, 0), 95, 0.9, key=1.0)
    s.straight_view(152, (0, 0, 3), 4)


def held_fast():
    """A small burning spearhead turns in the air, its point down, over the bent head of a demon."""
    big, turn = 0.92, _rotation((0, 0, 24))
    imp("stands", turn, (0, 0, 0), big)
    way = np.array((0.05, -0.12, -1.0))
    spot = np.array((-1.0, -14, 146.0))
    iron, _ = shapes.spear()
    s.solid("steel", iron, s.black_steel(2.4, (0.8, 0.75, 0.7), 10), (0.04, 1.8), frame(way, (0.85, -0.5, 0)) * 0.98, spot - way * 118, lambda c: {"glow": np.clip((c[:, 2] - 98) / 34, 0, 1) * 0.95, "fuel_back": 0.8 * (c[:, 2] < 112), "fuel_front": 0 * c[:, 0]})
    pin = np.array((0.42, -0.35, -0.84))
    pin /= np.linalg.norm(pin)
    blade(shapes.spear(), frame(pin, (0.8, 0.5, 0.2)), np.array((14.0, -30, 34)) - pin * 118, 1.0, bright=2.2)
    rng = np.random.default_rng(5)
    for _ in range(26):
        # IT TURNS and strikes down: short pieces of thin bows round it, longer lines under it.
        a, reach = np.radians(rng.uniform(0, 360) + np.linspace(0, rng.uniform(40, 120), 20)), rng.uniform(6, 12)
        high = rng.uniform(132, 166)
        s.fuel_tube(np.stack((spot[0] + reach * np.cos(a), spot[1] + reach * np.sin(a), high + 0.3 * reach * np.sin(a)), 1), np.interp(np.linspace(0, 1, 20), (0, 0.8, 1), (0.02, rng.uniform(0.10, 0.28), 0.05)), line=0.7, back=0.3)
    light(spot + (0, -8, -22), 5e4, 4)
    s.lights((0, 0, 105), 100, 0.6, key=1.35)
    s.straight_view(138, (-2, 0, 110))


def thicket():
    """Burning spears stand close together, shot out of dark ground."""
    rng = np.random.default_rng(21)
    fields = shapes.spear()
    spots = [(-4, -22, 1.0), (-33, -8, 0.94), (28, -12, 0.92), (12, 14, 0.96), (-20, 22, 0.90), (46, 12, 0.84), (-52, 16, 0.85), (-38, 48, 0.8), (30, 44, 0.82), (3, 52, 0.78), (62, 42, 0.74), (-68, 50, 0.72)]
    for x, y, big in spots:
        way = np.array((x / 330 + rng.uniform(-0.09, 0.09), rng.uniform(-0.10, 0.06), 1.0))
        a = rng.uniform(-0.7, 0.7)
        blade(fields, frame(way, (np.cos(a), -np.sin(a) - 0.2, 0)), np.array((x, y, -34.0 + rng.uniform(-6, 6))), big, bright=2.3, glow=lambda c: np.clip((c[:, 2] - 100) / 30, 0, 1) * 0.55)
        s.fuel_tube(np.array((x, y, 1.0)) + np.linspace(-1, 1, 6)[:, None] * (3.2, 0, 0), np.full(6, 2.2), back=0.55)
        light((x, y - 6, 8), 1.6e4, 4)
    stone_floor((0, 10), (130, 100), 0, 15, 0.9, lambda x, y, b: sum(np.clip(1 - np.hypot(x - i, y - j) / 9, 0, 1) for i, j, _ in spots), 0.8, 18.0)
    s.lights((0, 10, 50), 130, 0.6, key=1.4)
    s.straight_view(150, (-2, 0, 56), 13)


def basic_spear():
    """The spear's head thrust level, one straight thin streak along it and a spark at its end."""
    way = np.array((0.97, -0.20, 0.10))
    way /= np.linalg.norm(way)
    place = np.array((-86.0, 0, -10))
    blade(shapes.spear(), frame(way, (0.15, 0.75, 0.85)), place, 0.84, bright=2.6)
    rng = np.random.default_rng(4)
    tip = place + way * 119.5
    for _ in range(16):
        q = np.linspace(0, 1, 30)
        off = rng.choice((-1, 1)) * rng.uniform(4.5, 7.5)
        first = rng.uniform(16, 74)
        s.fuel_tube(place + np.outer(first + (117 - first) * q, way) + np.outer(0.75 * off * np.clip((1 - q) / 0.30, 0, 1) ** 0.7, (0, 0.3, 1)) + (0, 5, 0), rng.uniform(0.10, 0.34) * np.interp(q, (0, 0.8, 1), (0.05, 1, 0.4)), line=0.75, back=0.2)
    snap(tip, 7, rng, 17, way=(1, 0.1))
    s.lights((0, 0, 0), 60, 0.35, key=1.5)
    s.straight_view(82, (4, 0, -3))


# the staff ------------------------------------------------------------------------------------------------------------------------------------


def quarry():
    """Three claw marks burn dark red in the air over a demon that is nearly lost in the dark."""
    imp("stands", _rotation((0, 0, -12)), (0, 0, -4), 0.95)
    for k, (x, long) in enumerate(((-17, 40), (0, 50), (17, 39))):
        t = np.linspace(0, 1, 50)
        p = np.stack((x + 9 - 17 * t + 4.5 * np.sin(np.pi * t), -20 + 0 * t, 134 + long / 2 - long * t + 3 * k), 1)
        p[:, 0] += 1.3 * noise(p, 5, 4 + k)
        s.fuel_tube(p, (1 + 0.35 * noise(p, 3, 9 + k)) * 3.3 * np.sin(np.pi * np.clip(t * 0.96 + 0.02, 0, 1)) ** 0.7 * (1 - 0.35 * t) + 0.05, back=0.0, front=1.0, line=0.16)
    light((0, -26, 124), 1.1e5, 12, BLOOD_RED)
    s.lights((0, 0, 85), 110, 0.4, key=0.9)
    s.straight_view(136, (0, 0, 98))


def compel():
    """The staff's iron claw below on the left; from its coal one thin straight lance of fire goes to a demon's chest."""
    way = np.array((0.60, 0.16, 0.44))
    way /= np.linalg.norm(way)
    turn = frame(way, (0.4, -0.7, 0.1))
    put_staff(turn, np.array((-26.0, -20, -16)) - turn @ np.array((0, 0, 96)) * 0.92, 0.92, coal=16)
    goal = np.array((36.0, 24, 30))
    imp("stands", _rotation((0, 0, -52)), goal - np.array((0, 0, 62)) * 0.62, 0.62)
    a = np.array((-26.0, -20, -16))
    t = np.linspace(0, 1, 50)[:, None]
    s.fuel_tube(a + (goal - a) * t, np.full(50, 0.75), back=0.55, line=1.35)
    light(goal + (-8, -12, 0), 6e4, 4, BLOOD_RED)
    light(a + (4, -8, 6), 3e4, 4, BLOOD_RED)
    s.lights((0, 0, 0), 85, 0.5, key=1.3)
    s.straight_view(112, (3, 0, 4))


def round_body(at, high, lean, off=1.6, many=72):
    """A line laid tight round a body at a height, tilted; it goes straight over hollows, as a chain does."""
    a = np.linspace(0, 2 * np.pi, many)
    slope = np.tan(np.radians(lean))
    near = at[np.abs(at[:, 2] - high - slope * at[:, 0]) < 5][:, :2]
    middle = near.mean(0)
    ways = np.stack((np.cos(a), np.sin(a)), 1)
    far = ((near - middle) @ ways.T).max(0)
    turn = np.cos(a[:, None] - a)
    r = np.where(turn > 0.17, far / np.maximum(turn, 0.17), 1e9).min(1) + off
    p = middle + ways * r[:, None]
    return np.stack((p[:, 0], p[:, 1], high + slope * p[:, 0]), 1)


def subjugate():
    """A demon wrapped round and round in burning chains, its head forced down; two of their ends are drawn tight to the upper left."""
    turn = _rotation((0, 0, 14))
    at = np.concatenate([s.as_it_is(k) for k in imp("bound", turn, (0, 0, 0), 1.0)])
    # THE LINKS are large and of dark iron; the fire runs as one thin line through their middle, and the face stays free.
    iron = w.steel(0.85, 0.7)
    def drawn(p, thick):
        chain(p, thick, iron)
        s.fuel_tube(p, np.full(len(p), 0.8), back=0.75, line=0.30)
    for high, lean in ((60, 10), (40, -9)):
        drawn(round_body(at, high, lean, 3.0), 2.5)
    for high, goal in ((60, (-74, -34, 112)), (40, (-78, -30, 62))):
        p = round_body(at, high, 10 if high == 60 else -9, 3.0)
        start = p[p[:, 0].argmin()]
        t = np.linspace(0, 1, 30)[:, None]
        drawn(start + (np.array(goal) - start) * t - np.array((0, 0, 3)) * np.sin(np.pi * t), 2.8)
    light((0, -44, 62), 0.9e5, 10, BLOOD_RED)
    s.lights((0, 0, 70), 95, 0.75, key=1.8)
    s.straight_view(114, (-3, 0, 72), 4)


def vesselstep():
    """Two columns of dark fire on burning ground: in the left one someone, in the right one a demon, both nearly gone."""
    burnt = s.charred(9, 7, 0.10, (0.014, 0.009, 0.007), (0.070, 0.030, 0.020), "hot", 0.6)
    rng = np.random.default_rng(3)
    spots = (-40.0, 40.0)
    for things, high in ((person("stands", _rotation((0, 0, 14)) * 0.62, (spots[0], 0, 0))[0], 112), (imp("stands", _rotation((0, 0, -18)), (spots[1], 0, 0), 0.84), 104)):
        for thing in things:
            c = s.as_it_is(thing)
            thing.data.materials.clear()
            thing.data.materials.append(burnt)
            s.known_there(thing, hot=np.clip((0.62 * high - c[:, 2]) / (0.55 * high), 0, 1), fuel_back=np.zeros(len(c)), fuel_front=0.7 * (c[:, 2] < 24))
    a = np.linspace(0, 2 * np.pi, 80)
    for middle in spots:
        for k, x in enumerate(np.linspace(-25, 25, 11)):
            # WHERE IT BURNS is thin threads of unequal height that wind; the flames between them do the rest.
            t = np.linspace(0, 1, 50)
            tall = rng.uniform(62, 128) * (1 - 0.35 * (x / 25) ** 2)
            s.fuel_tube(np.stack((middle + x * (1 - 0.35 * t) + 3.5 * np.sin(5 * t + 1.7 * k), 18 + 0 * t, 2 + tall * t), 1), np.interp(t, (0, 0.5, 1), (3.2, 2.1, 0.25)), back=0.95)
        s.fuel_tube(np.stack((middle + 29 * np.cos(a), 21 * np.sin(a), 2 + 0 * a), 1), 1.4 + 0 * a, front=0.8, line=0.4)
        light((middle, -26, 14), 1.5e5, 10, BLOOD_RED)
    stone_floor((0, 0), (130, 90), 0, 17, 0.8, lambda x, y, b: sum(np.clip(1 - np.abs(np.hypot(x - i, y * 1.38) - 29) / 5, 0, 1) for i in spots), 0.9, 19.0)
    s.lights((0, 0, 60), 120, 0.8, key=1.1)
    s.straight_view(166, (0, 0, 66), 13)


def summon_imp():
    """A burning tear in the ground; claws hold its edge, and a demon's head and shoulders come out."""
    def tear(x, y):
        return np.abs(y - 5 * np.sin(x / 17)) / np.maximum(20 * np.sqrt(np.clip(1 - (x / 62) ** 2, 0, 1)), 0.01) + 0.42 * noise(np.stack((x, y, 0 * x), -1), 13, 4) + 0.18 * noise(np.stack((x, y, 0 * x), -1), 5, 6)
    x, y = s.grid((-130, -130), (130, 110), 0.8)
    slits = np.min([np.abs((x - a) * np.sin(b) - (y - e) * np.cos(b) + 3 * np.sin((x + y) / 9)) + 200 * (((x - a) * np.cos(b) + (y - e) * np.sin(b)) < 0) + 0.10 * np.hypot(x - a, y - e) for a, e, b in ((-40, -12, 3.9), (-12, -17, 4.5), (20, -17, 5.1), (48, -9, 5.8), (58, 6, 0.4), (-58, 4, 2.9))], 0)
    d = tear(x, y)
    at = np.stack((x, y, 0 * x), -1)
    z = 2.6 * ridges(at, 14, 5) - 38 * np.clip((1.02 - d) / 0.25, 0, 1) + 5.5 * np.exp(-((d - 1.18) / 0.2) ** 2) - 9 * np.clip(1 - slits / 4.5, 0, 1)
    s.ground(x, y, z, s.broken_stone(15), hot=np.maximum(np.clip(1 - np.abs(d - 0.98) / 0.14, 0, 1) * 0.85, 0.75 * np.clip(1 - slits / 2.6, 0, 1) * (d > 1)), deep=np.clip((1.0 - d) / 0.3, 0, 1), fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((np.hypot(x, y) - 104) / 24, 0, 1))
    imp("climbs", _rotation((0, 0, 0)), (0, 6, -40), 0.98)
    s.fuel_tube(np.stack((np.linspace(-46, 46, 40), np.full(40, 18.0), np.full(40, -4.0)), 1), np.full(40, 6.0), back=1.0)
    light((0, 6, 2), 1.9e5, 16, BLOOD_RED)
    s.lights((0, 0, 30), 100, 0.6, key=1.25)
    s.straight_view(128, (0, 0, 28), 26)


def basic_staff():
    """A slow round ball of dark red fire that leaves the head of the staff, smoke behind it."""
    middle = np.array((13.0, 0, 8.0))
    f = Field((-15, -15, -15), (15, 15, 15), 0.45)
    f.add(Ball((0, 0, 0), 12.0), 0.1)
    corners, faces = kit.quads_of(f)
    corners = shapes.roughened(corners, corners / np.linalg.norm(corners, axis=1, keepdims=True), 7, 1.1, 2) + middle
    ball = kit.new_mesh("ball", corners, faces)
    ball.data.materials.append(s.charred(6.5, 7, 0.16, (0.030, 0.010, 0.007), (0.10, 0.03, 0.02), None, 0.7))
    s.known_there(ball, fuel_back=np.ones(len(corners)), fuel_front=np.full(len(corners), 0.75))
    t = np.linspace(0, 1, 30)
    for k in range(5):
        s.fuel_tube(np.stack((middle[0] - 8 - (18 + 5 * k) * t, 8 + 0 * t, middle[2] + (k - 2) * 4.2 * (1 - 0.6 * t) - 5 * t + 1.5 * np.sin(6 * t + k)), 1), np.interp(t, (0, 1), (2.0, 0.2)), back=0.7)
    s.lights((0, 0, 0), 60, 0.6, key=1.0)
    s.straight_view(74)


# the sword ------------------------------------------------------------------------------------------------------------------------------------


def grey_ash():
    n = kit.Nodes("grey_ash")
    fine, wide = n.noise(0.7, 7, 0.75), n.noise(5, 5, 0.6)
    c = n.mix((0.10, 0.095, 0.092), (0.34, 0.325, 0.315), n.fit(n.math("ADD", n.math("MULTIPLY", fine, 0.6), n.math("MULTIPLY", wide, 0.4)), 0.38, 0.60))
    n.set(Base_Color=c, Roughness=0.96, Specular_IOR_Level=0.15, Normal=n.bump(n.math("ADD", fine, n.cells(1.6)), 0.22), Emission_Color=s.EMBER, Emission_Strength=n.math("MULTIPLY", n.layer("glow"), 11))
    return n.material


SWORD_AT, SWORD_WIDE = (6, 9, 30, 62, 80, 88, 94), (3.3, 3.2, 2.9, 2.5, 2.0, 1.2, 0.05)


def ashen_edge():
    """A blade that has turned to grey ash, its edge glowing; flakes come off it."""
    way = np.array((0.62, -0.10, 0.78))
    way /= np.linalg.norm(way)
    turn, place = frame(way, (0.75, -0.30, -0.58)), np.array((-27.0, 0, -36))
    blade(shapes.sword(), turn, place, 1.02, steel=grey_ash(), glow=lambda c: blade_edge(c, SWORD_AT, SWORD_WIDE, 0.75) * (c[:, 2] > 9))
    rng = np.random.default_rng(3)
    many = 1500
    t = 12 + 80 * rng.uniform(0, 1, many) ** 0.7
    drift = rng.exponential(10, many) * (0.4 + t / 80)
    at = place + way * t[:, None] + np.stack((-0.75 * drift + rng.normal(0, 2.0, many), rng.normal(0, 3, many), 0.65 * drift + rng.normal(0, 2.0, many)), 1)
    lit = rng.random(many) < 0.10
    s.flakes(at[~lit], 0.2 + 1.3 * rng.uniform(0, 1, (~lit).sum()) ** 3, grey_ash(), 4)
    s.flakes(at[lit], rng.uniform(0.2, 0.6, lit.sum()), s.light_itself((1.0, 0.17, 0.014), 6), 5)
    s.lights((0, 0, 0), 65, 0.4, key=1.35)
    s.straight_view(86, (-1, 0, -1))


def quench():
    """The flames of whoever burned are pulled down into a level blade from the right; pale steam stands over it."""
    imp("stands", _rotation((0, 0, -34)), np.array((33.0, 34, -66)), 0.88)
    way = np.array((0.97, -0.20, 0.14))
    way /= np.linalg.norm(way)
    place = np.array((-56.0, -22, -34))
    blade(shapes.sword(), frame(way, (0.05, 0.60, 0.80)), place, 1.12, bright=2.8, glow=lambda c: np.clip((c[:, 2] - 40) / 45, 0, 1) * blade_edge(c, SWORD_AT, SWORD_WIDE, 1.4))
    rng = np.random.default_rng(6)
    for _ in range(70):
        # MANY FINE THREADS leave the demon's body everywhere, are bent over by the pull and end close together at the steel.
        start = np.array((33 + rng.normal(0, 15), 22 + rng.uniform(-6, 8), rng.uniform(-20, 46)))
        goal = place + way * rng.uniform(34, 92) + (0, 6, 1)
        t = np.linspace(0, 1, 46)[:, None]
        p = start + (goal - start) * t**1.25 + np.array((-9, 0, 15)) * np.sin(np.pi * t) * rng.uniform(0.3, 1.2) + 1.1 * np.sin(11 * t + rng.uniform(0, 6)) * (1 - t) * np.array((0.4, 0, 1))
        s.fuel_tube(p, rng.uniform(0.18, 0.75) * np.interp(t[:, 0], (0, 0.25, 0.8, 1), (0.05, 1.0, 0.7, 0.25)), back=rng.uniform(0.4, 1.0), front=0.25, line=rng.uniform(0, 0.10))
    light((28, 8, 6), 9e4, 10)
    s.lights((0, 0, 0), 80, 0.5, key=1.5)
    s.straight_view(118, (2, 0, 0))


def burst(middle, size, rng, many, thick, **fuel):
    """Fire that bursts out of a body: bunches of bent threads of unequal length, longer upward. Even rays would look like a printed star."""
    bunches = np.sort(rng.uniform(-0.6, np.pi + 0.6, 7))
    for k in range(many):
        a = rng.choice(bunches) + rng.normal(0, 0.16) if k % 3 else rng.uniform(0, 2 * np.pi)
        t = np.linspace(0, 1, 16)
        reach = size * (0.25 + 1.0 * rng.uniform(0, 1) ** 2) * (1.0 if np.sin(a) > -0.3 else 0.5)
        turned = a + rng.normal(0, 0.45) * t**1.5
        way = np.stack((np.cos(turned), np.full(16, rng.uniform(-0.3, 0.3)), np.sin(turned)), 1)
        s.fuel_tube(middle + way * (0.08 * size + reach * t)[:, None], thick * rng.uniform(0.35, 1.25) * np.interp(t, (0, 0.35, 1), (0.8, 0.6, 0.03)), **fuel)


def extinction():
    """All is dark; a sword points straight down, and to both sides demons burst white."""
    dark = s.charred(4, 0, 0.05, (0.010, 0.009, 0.009), (0.05, 0.044, 0.042))
    way = np.array((0.03, -0.10, -1.0))
    blade(shapes.sword(), frame(way, (0.93, -0.36, 0)), np.array((-1.0, -24, 47.0)), 1.02, bright=2.8)
    rng = np.random.default_rng(8)
    for x, y, big, turn in ((-36, 26, 0.56, 30), (37, 30, 0.50, -30), (-15, 92, 0.36, 10), (17, 80, 0.38, -10)):
        for thing in imp("stands", _rotation((0, 0, turn)), np.array((x, y, -44.0)), big):
            thing.data.materials.clear()
            thing.data.materials.append(dark)
        middle = np.array((x, y + 6, -44 + 62 * big))
        burst(middle, 27 * big / 0.5, rng, 70, 1.0, back=0.9, front=0.10)
        light(middle + (0, 6, 0), 1.6e5 * big, 6, (1.0, 0.93, 0.85))
    s.lights((0, 0, 0), 85, 0.0, key=0.9)
    s.straight_view(112, (0, 0, -2))


def flashpoint():
    """A low thrust: the blade and a streak of sparks through the whole picture."""
    way = np.array((0.96, -0.22, 0.17))
    way /= np.linalg.norm(way)
    place = np.array((-16.0, -8, -11))
    blade(shapes.sword(), frame(way, (0.1, 0.45, 0.88)), place, 0.86, bright=2.6, glow=lambda c: np.clip((c[:, 2] - 40) / 50, 0, 1) * 0.7)
    rng = np.random.default_rng(14)
    many = 1500
    t = rng.beta(1.0, 1.6, many)
    x = 26 - 118 * t
    at = np.stack((x, rng.normal(4, 5, many), place[2] + 0.17 * (x - place[0]) + rng.normal(0, 1, many) * (2.0 + 12 * t)), 1)
    s.flakes(at, rng.uniform(0.25, 1.15, many) * (1.1 - 0.5 * t), s.light_itself((1.0, 0.17, 0.014), 7), 4)
    for k in range(20):
        # UNEQUAL THREADS behind the thrust: each begins and ends elsewhere, thin at both ends.
        q = np.linspace(0, 1, 40)
        side, first, long = rng.normal(0, 1.25), rng.uniform(-22, 24), rng.uniform(22, 92)
        x = first - long * q
        u = (24 - x) / 90
        s.fuel_tube(np.stack((x, 8 + 0 * q, place[2] + 6 + side * (1.0 + 8.5 * u) - 10 * u + 0.5 * np.sin(5 * q + k)), 1), rng.uniform(0.22, 0.95) * np.interp(q, (0, 0.25, 1), (0.05, 1, 0.03)), back=0.55, line=0.35)
    light(place + way * 60 + (0, -8, 0), 2.4e4, 4)
    s.lights((0, 0, 0), 65, 0.5, key=1.35)
    s.straight_view(96, (0, 0, -4))


def touch_off():
    """The blade's point on the ground; from it sparks run out over dark stone in thin forked lines, and each ends in a burst."""
    foot = np.array((-6.0, -10, 0.5))
    way = np.array((0.30, 0.14, -0.92))
    way /= np.linalg.norm(way)
    blade(shapes.sword(), frame(way, (0.80, -0.45, 0.2)), foot - way * 94 * 0.9, 0.90, bright=2.6)
    stone_floor((0, 0), (100, 80), 0, 19, 0.45, None, 0.6, 24.0)
    rng = np.random.default_rng(16)
    for k, (x, y) in enumerate(((-47, -2), (46, -6), (-26, 48), (33, 46))):
        goal = np.array((x, y, 1.2))
        base = np.stack([foot + (goal - foot) * q + np.array((*rng.normal(0, 2.4, 2), 0)) * (0 < q < 1) for q in np.linspace(0, 1, 13)])
        for one in range(5):
            # SPARKS RUN in thin threads beside each other that turn sharply; the first is the brightest.
            p = base + np.stack([np.array((*rng.normal(0, 0.35 + 0.35 * one, 2), 0)) * (0 < q < 1) for q in range(13)]) * (np.arange(13) < 12)[:, None]
            q = np.linspace(0, 12, 60)
            p = np.stack([np.interp(q, np.arange(13), p[:, i]) for i in range(3)], 1)
            s.fuel_tube(p, np.full(60, 0.30 if one == 0 else rng.uniform(0.08, 0.17)), back=0.35, line=1.1 if one == 0 else 0.6)
        at = base[rng.integers(1, 13, 34)] + rng.normal(0, 1, (34, 3)) * (2.4, 2.4, 1.6) + (0, 0, 2.2)
        s.flakes(at, rng.uniform(0.15, 0.50, 34), s.light_itself((1.0, 0.25, 0.03), 9), k)
        imp("stands", _rotation((0, 0, 40 if x < 0 else -40)), goal - (0, 0, 1), 0.27)
        burst(goal + (0, 5, 13), 20, rng, 60, 0.8, back=0.95, front=0.05, line=0.08)
        light(goal + (0, 7, 16), 3.5e4, 5)
    drops(rng, foot, [np.array((np.cos(a), -0.3, abs(np.sin(a)) + 0.15)) for a in rng.uniform(0, np.pi, 18)], rng.uniform(0.18, 0.5, 18), rng.uniform(5, 20, 18), s.light_itself((1.0, 0.42, 0.09), 13), 0.01)
    light(foot + (0, -6, 6), 2.4e4, 3)
    s.lights((0, 0, 20), 90, 0.4, key=1.5)
    kit.camera((0, -170, 104), (-1, 6, 20), 36)


def basic_sword():
    """The sword comes level across the front toward us, a narrow bright arc round it as a flat ring, a few sparks."""
    a = np.radians(-38)
    middle = np.array((-14.0, 14, 0))
    way = np.array((np.cos(a), np.sin(a), 0.0))
    blade(shapes.sword(), frame(way, (0.25, -0.30, 0.95)), middle - way * 12, 1.0, bright=3.2)
    for reach, thick, much in ((79, 0.55, 0.85), (77.6, 0.22, 0.6), (75.8, 0.28, 0.45), (74, 0.16, 0.5)):
        b = np.radians(np.linspace(-150 + 2 * (79 - reach), -40, 90))
        s.fuel_tube(middle + np.stack((reach * np.cos(b), reach * np.sin(b), 0 * b + 1), 1), thick * np.linspace(0.1, 1, 90), line=much, back=0.25)
    s.lights((0, 0, 0), 70, 0.35, key=1.5)
    s.straight_view(112, (6, -20, 0), 40)


PICTURES = {k.__name__: k for k in (unbroken, backswing, the_whole_weight, inexorable, buried_fire, impale, nail_down, skewer, held_fast, thicket, quarry, compel, subjugate, vesselstep, summon_imp,
                                    ashen_edge, quench, extinction, flashpoint, touch_off, basic_greatsword, basic_spear, basic_staff, basic_sword)}
