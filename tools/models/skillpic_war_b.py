"""The pictures of the skill bar for War's Spear, Dagger, Whip, both crossbows, Fist and its aura. `skillpic_scenes.py` renders them;
`skillpic_iron.py` has what they are put together from.
"""

from __future__ import annotations

import numpy as np
import skillpic_grave as g
import skillpic_iron as w
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Ball, Cone, Field, Tube, _rotation, spline, tube_mesh
from skillpic_demonic import drops, frame, kit, person
from skillpic_demonic_b import blade, chain
from skillpic_shapes import Box, Drum
from skillpic_void import body_points
from skillpic_war import EDGE, streak


def unit(way):
    way = np.asarray(way, float)
    return way / np.linalg.norm(way)


def spear_at(tip, way, big=1.0, bright=2.7):
    """The spear with its point at `tip`."""
    way = unit(way)
    fields = shapes.spear()
    top = kit.quads_of(fields[0])[0][:, 2].max()
    place = np.asarray(tip, float) - way * top * big
    blade(fields, frame(way, (0.2, 0.85, 0.35)), place, big, bright=bright, edge=EDGE)
    return place


def loose_rocks(rng, places, sizes, material=None):
    for spot, size in zip(places, sizes, strict=True):
        corners, faces = s.rock(rng, size)
        kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + spot, faces, smooth=False).data.materials.append(material or w.stone(1.35))


# the spear ------------------------------------------------------------------------------------------------------------------------------------


def plank_shield(turn, place, big=1.0, seed=1):
    """Five oak planks under two iron bands, 60 by 78 cm, the front to -y, its foot at z = 0."""
    rng = np.random.default_rng(seed)
    turn = np.asarray(turn, float) * big
    f = Field((-33, -4, -1), (33, 4, 86), 0.6)
    for k in range(5):
        f.add(Box(((k - 2) * 12.2, 0, 39 + rng.uniform(-2, 2)), (5.8, 1.9, 38 + rng.uniform(-3, 4)), 0.6), 0.05)
    s.solid("planks", f, w.oak(1.35), (0.2, 2), turn, place)
    f = Field((-34, -4, -1), (34, 4, 86), 0.5)
    for z in (16, 62):
        f.add(Box((0, 0, z), (31.5, 2.7, 3.2), 0.5), 0.05)
        for k in range(5):
            f.add(Ball(((k - 2) * 12.2, -2.8, z), (1.6, 1.2, 1.6)), 0.2)
    s.solid("bands", f, w.steel(1.25), (0.08, 2), turn, place)


def phalanx_stance():
    """A lowered spear with torn blue-grey cloth on it, behind it three iron-bound plank shields have clapped up."""
    for k, (x, y, turn) in enumerate(((-54, 30, -10), (6, 38, 0), (66, 30, 10))):
        plank_shield(_rotation((-6, 0, turn)), (x, y, 0), 1.0, k + 2)
    tip = np.array((84.0, -40, 38))
    way = unit((0.93, -0.22, -0.27))
    spear_at(tip, way, 1.0, 3.0)
    for k, back in enumerate((66, 80, 94)):
        root = tip - way * back
        w.streamer((root, root + (-12, -4, -9 - 2 * k), root + (-26, -7, -7), root + (-46, -4, -20 - 3 * k)), (11, 13, 11), k, 0.5, up=(0.2, 0, 1))
    w.ground((0, 0), (125, 80))
    w.lights((0, 0, 40), 115, 1.4)
    s.straight_view(158, (4, 0, 44), 8)


def impaler():
    """Out of a broken iron plate in torn earth iron-tipped stakes have rammed up slanting to all sides."""
    rng = np.random.default_rng(5)
    for k in range(13):
        a = 2 * np.pi * k / 13 + rng.uniform(-0.1, 0.1)
        lean = 0.30 if k % 3 == 0 else rng.uniform(0.55, 0.85)
        way = unit((lean * np.cos(a), lean * np.sin(a) - 0.05, 1))
        long = rng.uniform(66, 92)
        root = np.array((13 * np.cos(a), 13 * np.sin(a), -8.0))
        c, f, _ = tube_mesh(root + np.outer(np.linspace(0, long, 14), way), 4.0 - 0.6 * np.linspace(0, 1, 14) + rng.uniform(-0.2, 0.2, 14), 11)
        kit.new_mesh("stake", c, f).data.materials.append(w.oak(1.35))
        iron = Field((-6, -6, -14), (6, 6, 22), 0.4)
        iron.add(Drum((0, 0, -12), (0, 0, 2), 4.6, 4.3), 0.1)
        for q in range(4):
            b = np.pi / 2 * q
            iron.add(Cone((2.2 * np.cos(b), 2.2 * np.sin(b), -1), (0, 0, 20), 2.6, 0.12), 0.4)
        s.solid("tip", iron, w.steel(1.7), (0.06, 2), frame(way, (0.3, 0.8, 0.1)), root + way * long)
    plate = Field((-40, -40, -4), (40, 40, 5), 0.8)
    plate.add(Drum((0, 0, -1), (0, 0, 1.6), 34, 33), 0.4)
    plate.cut(Drum((0, 0, -9), (0, 0, 9), 19, 21), 0.5)
    s.solid("plate", plate, w.steel(1.1, 1.0), (0.3, 5), None, (0, 0, 3))
    a, r = rng.uniform(0, 2 * np.pi, 130), rng.uniform(33, 62, 130)
    w.clods(rng, np.stack((r * np.cos(a), r * np.sin(a), rng.uniform(1, 9, 130)), 1), rng.uniform(1.5, 6, 130), 1.7)
    w.ground((0, 0), (125, 95), extra=lambda x, y: 7 * np.exp(-(((np.hypot(x, y) - 42) / 9) ** 2)))
    w.lights((0, 0, 40), 110, 1.4)
    s.straight_view(150, (0, 0, 44), 14)


def iron_fortress():
    """A ballista behind riveted iron plates, its bolt toward us; before it an iron post with a spike shot out."""
    w.put_ballista(_rotation((0, 0, -24)), (10, 26, 0), 1.0, plated=True)
    for x, y in ((-62, -20), (70, -26)):
        post = Field((-10, -10, -2), (10, 10, 78), 0.5)
        post.add(Box((0, 0, 36), (6.4, 6.4, 36), 1.0), 0.1)
        for z in (3, 70):
            post.add(Box((0, 0, z), (8.0, 8.0, 3.0), 0.8), 0.2)
        for side in (-1, 1):
            post.cut(Box((0, side * 6, 40), (1.5, 4, 21), 0.4), 0.2)
            post.cut(Box((side * 6, 0, 40), (4, 1.5, 21), 0.4), 0.2)
        s.solid("post", post, w.steel(1.25, 0.9), (0.12, 3), _rotation((0, 0, 18)), (x, y, 0))
        out = 1 if x < 0 else -1
        spike = Field((-6, -4, -4), (44, 4, 4), 0.35)
        spike.add(Cone((0, 0, 0), (22, 0, 0), 2.2, 2.2), 0.1)
        spike.add(Cone((22, 0, 0), (42, 0, 0), 3.0, 0.12), 0.6)
        s.solid("spike", spike, w.steel(1.8), (0.05, 2), _rotation((0, 0, 18 if out > 0 else 198 - 36)), (x, y, 47))
    rng = np.random.default_rng(3)
    w.clods(rng, np.stack((rng.uniform(-90, 95, 60), rng.uniform(-45, 10, 60), rng.uniform(0, 5, 60)), 1), rng.uniform(1.5, 6, 60), 1.7)
    w.ground((0, 0), (150, 90))
    w.lights((0, 0, 45), 125, 1.4)
    s.straight_view(172, (4, 0, 46), 9)


def cavalry_charge():
    """An enemy hangs on a raised spear, its feet dangling; the one who carries it runs bent below."""
    things, _ = person("low", _rotation((0, 0, 64)), (-52, 10, 0))
    way = unit((0.62, -0.10, 0.78))
    tip = np.array((62.0, -10, 156))
    spear_at(tip, way, 1.06, 3.0)
    w.enemy("pierced", _rotation((0, 0, -34)) @ _rotation((-22, 0, 0)), tip - way * 34 + (6, 4, -84), 1.0, 1.7)
    drops(np.random.default_rng(2), tip - way * 30 + (0, -14, -10), w.fan(np.random.default_rng(2), 8, -110, -70, 0), np.linspace(1.0, 2.0, 8), np.linspace(8, 60, 8), w.blood())
    for z, wide in ((14, 9), (44, 6)):
        t = np.linspace(0, 1, 40)
        w.dust(np.stack((-50 - 62 * t, 26 + 0 * t, z + 6 * t), 1), wide, 0.7)
    w.ground((0, 0), (145, 80), step=0.9)
    w.lights((0, 0, 85), 135, 1.4)
    s.straight_view(198, (4, 0, 84), 5)


def ballista():
    """A squat oak ballista, its rope drawn, a bolt as long as a man laid in it."""
    w.put_ballista(_rotation((0, 0, -34)), (6, 10, 0), 1.0)
    rng = np.random.default_rng(3)
    w.clods(rng, np.stack((rng.normal(6, 22, 50), rng.normal(10, 18, 50), rng.uniform(0, 5, 50)), 1), rng.uniform(1.5, 6, 50), 1.7)
    w.ground((0, 0), (140, 100))
    w.lights((0, 0, 45), 115, 1.45)
    s.straight_view(150, (-4, 0, 44), 15)


# the dagger -----------------------------------------------------------------------------------------------------------------------------------


def smoke_bomb():
    """A clay pot bursts on the floor; its shards fly and thick brown smoke rolls away low to both sides."""
    rng = np.random.default_rng(4)
    clay = s.cloth((0.095, 0.052, 0.032), (0.33, 0.20, 0.13), 0.10)
    f = Field((-20, -20, -2), (20, 20, 40), 0.5)
    f.add(Ball((0, 0, 15), (16, 16, 15)), 0.1)
    f.add(Drum((0, 0, 25), (0, 0, 37), 7.0, 8.6), 1.5)
    f.cut(Ball((0, 0, 15), (13.6, 13.6, 12.6)), 0.2)
    f.cut(Drum((0, 0, 20), (0, 0, 44), 5.0, 7.2), 0.4)
    for way in ((0.8, -0.8, 0.5), (-0.4, -0.9, 0.9)):
        f.cut(Box(np.array(way) * 14 + (0, 0, 17), (9, 7, 6.5), 0.3, (20, 35 * way[0], 10)), 0.2)
    s.solid("pot", f, clay, (0.25, 4), _rotation((0, 16, 0)), (0, 0, 2))
    for _ in range(26):
        way = unit(rng.normal(0, 1, 3) * (1, 0.6, 0.8) + (0, -0.1, 0.5))
        size = rng.uniform(2.2, 6.5)
        corners, faces = s.rock(rng, size, (1.0, 0.24, 0.9), 0.5)
        kit.new_mesh("shard", corners @ _rotation(rng.uniform(0, 360, 3)).T + (0, 0, 19) + way * rng.uniform(22, 44), faces, smooth=False).data.materials.append(clay)
    for side in (-1, 1):
        for k in range(4):
            t = np.linspace(0, 1, 40)
            w.dust(np.stack((side * (8 + 52 * t), 14 - 5 * k + 0 * t, 7 + 6 * k * t + 5 * np.sin(5 * t + k)), 1), 7.5 * np.interp(t, (0, 0.6, 1), (0.6, 1.2, 0.8)), 0.95, 0.40 if k < 2 else 0.0)
    w.dust(np.stack((0 * np.linspace(0, 1, 20), 10 + 0 * np.linspace(0, 1, 20), np.linspace(20, 62, 20)), 1), np.linspace(6, 13, 20), 0.9)
    w.ground((0, 0), (95, 60))
    w.lights((0, 0, 20), 80, 1.4)
    s.straight_view(108, (0, 0, 26), 12)


def peg(turn, place, big=1.0):
    """A crooked iron peg, 42 cm, with an eye at its top."""
    f = Field((-6, -5, -22), (8, 5, 26), 0.3)
    f.add(Tube(spline(np.array(((0.0, 0, -20), (-1.2, 0, -6), (1.0, 0, 8), (0, 0, 19))), 24), np.interp(np.linspace(0, 1, 24), (0, 0.5, 1), (0.4, 1.9, 1.7))), 0.3)
    a = np.linspace(0, 2 * np.pi, 24)
    f.add(Tube(np.stack((2.7 * np.cos(a), 0 * a, 20.5 + 2.7 * np.sin(a)), 1), 1.05), 0.4)
    s.solid("peg", f, w.steel(1.5, 0.9), (0.10, 2), np.asarray(turn, float) * big, place)


def gut_wire():
    """A thin steel wire drawn between two iron pegs cuts into a dark belly; both pegs give way."""
    things = w.enemy("stands", _rotation((0, 0, 10)), (2, 16, -80), 1.12, 1.7)
    left, right = np.array((-50.0, -8, -3)), np.array((52.0, -8, 1))
    peg(_rotation((0, 24, 0)), left - (6, 0, 22), 1.35)
    peg(_rotation((0, -24, 0)), right + (6, 0, -22), 1.35)
    c = body_points(things)
    line = [left]
    for x in np.linspace(-13, 15, 16):
        near = c[(np.abs(c[:, 0] - x) < 2) & (np.abs(c[:, 2] + 1) < 3)]
        if len(near):
            line.append(np.array((x, near[:, 1].min() - 0.3, -1.0)))
    line = np.array([*line, right])
    c, f, _ = tube_mesh(line, np.full(len(line), 0.85), 10)
    kit.new_mesh("wire", c, f).data.materials.append(w.steel(3.0, 0.0))
    s.fuel_tube(line, np.full(len(line), 0.30), line=0.55)
    # THE BELLY gives only as many places as it is wide; the cut wants 24 of them, evenly.
    on = line[1:-1]
    cut = np.stack([np.interp(np.linspace(0.05, 0.95, 24), np.linspace(0, 1, len(on)), on[:, k]) for k in range(3)], 1) - (0, 0.4, 0.6)
    c, f, _ = tube_mesh(cut, 1.7 * np.sin(np.pi * np.linspace(0.05, 0.95, len(cut))), 10)
    kit.new_mesh("cut", c, f).data.materials.append(w.blood())
    rng = np.random.default_rng(4)
    for k in range(5):
        q = np.linspace(0, 1, 12)
        c, f, _ = tube_mesh(cut[3 + 4 * k] - np.outer(q, (0, 0.8, rng.uniform(8, 24))), np.interp(q, (0, 0.7, 0.92, 1), (1.0, 0.5, 1.0, 0.1)), 9)
        kit.new_mesh("run", c, f).data.materials.append(w.blood())
    for foot in (left, right):
        w.clods(rng, foot + np.stack((rng.normal(0, 9, 26), rng.normal(0, 5, 26), -42 + rng.uniform(-4, 14, 26)), 1), rng.uniform(1.0, 3.6, 26), 1.8)
    w.ground((0, 0), (105, 60), level=-46)
    w.lights((0, 0, 0), 90, 1.35)
    s.straight_view(130, (0, 0, -3), 5)


def death_by_a_thousand_cuts():
    """A ribbed iron pot has gone off: knives fly flat to all sides; four more pots stand behind it."""
    for x, y, big in ((-62, 46, 0.95), (-24, 66, 0.9), (30, 66, 0.9), (66, 44, 0.95)):
        s.solid("pot", w.iron_pot(), w.steel(1.2), (0.12, 2.5), _rotation((0, 0, 20 + x)) * big, (x, y, 13))
    s.solid("pot", w.iron_pot(), w.steel(1.35), (0.12, 2.5), _rotation((6, 0, 15)) * 1.6, (0, 0, 22))
    rng = np.random.default_rng(7)
    for k in range(15):
        a = 2 * np.pi * (k + rng.uniform(-0.25, 0.25)) / 15
        way = unit((np.cos(a), np.sin(a) * 0.8, rng.uniform(-0.02, 0.24)))
        w.put_knife(np.array((0, 0, 24)) + way * rng.uniform(54, 74), way, 1.15, (0.1, 0.2, 1.0))
    w.flash((0, -18, 30), 4e3, 5)
    w.ring_of_dust((0, 0, 14), 34, 5, 0.6, 0.3)
    w.floor((0, 0), (130, 100), step=0.8)
    w.lights((0, 0, 20), 105, 1.45)
    s.straight_view(150, (0, 0, 18), 24)


def boot_print(x, y, at, turn, deep=3.2, big=1.0):
    """How deep a boot has pressed the ground at places x, y."""
    c, q = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    u, v = ((x - at[0]) * c + (y - at[1]) * q) / big, (-(x - at[0]) * q + (y - at[1]) * c) / big
    sole = ((u - 4) / 9.5) ** 2 + (v / (4.9 - 0.02 * u)) ** 2
    heel = ((u + 9.5) / 4.2) ** 2 + (v / 3.9) ** 2
    low = np.minimum(sole, heel)
    bars = 0.7 + 0.3 * np.cos(u * 2.0)
    return -deep * np.clip((1.12 - low) / 0.3, 0, 1) * bars + 1.1 * np.exp(-(((np.sqrt(low) - 1.35) / 0.18) ** 2))


def vanishing_trap():
    """A flat iron wheel with three open sickles lies on the ground; boot prints lead away from it."""
    f = Field((-30, -30, -3), (30, 30, 7), 0.45)
    a = np.linspace(0, 2 * np.pi, 80)
    f.add(Tube(np.stack((25 * np.cos(a), 25 * np.sin(a), 1.6 + 0 * a), 1), 2.0), 0.2)
    f.add(Tube(np.stack((13 * np.cos(a), 13 * np.sin(a), 1.6 + 0 * a), 1), 1.4), 0.2)
    f.add(Drum((0, 0, -0.5), (0, 0, 4.4), 6.4, 5.0), 0.5)
    for k in range(6):
        b = np.pi / 3 * k
        f.add(Cone((0, 0, 1.8), (25 * np.cos(b), 25 * np.sin(b), 1.6), 1.6, 1.4), 0.4)
    middle = np.array((-14.0, -4, 4))
    s.solid("wheel", f, w.steel(1.2), (0.10, 2), None, middle)
    for k in range(3):
        b = 2 * np.pi * k / 3 + 0.55
        sickle = Field((-4, -30, -2), (50, 22, 3), 0.40)
        t = np.linspace(0, 1, 40)
        line = np.stack((44 * np.sin(np.pi * 0.62 * t), -25 + 25 * np.cos(np.pi * 0.95 * t), 0 * t), 1)
        for off in (-1.7, -0.6, 0.6, 1.7):
            way = np.gradient(line, axis=0)
            side = np.stack((-way[:, 1], way[:, 0], 0 * t), 1)
            side /= np.linalg.norm(side, axis=1, keepdims=True)
            sickle.add(Tube(line + side * (off * np.interp(t, (0, 0.5, 1), (0.8, 1.3, 0.1)))[:, None], np.interp(t, (0, 0.5, 1), (1.15, 1.1, 0.14))), 0.4)
        sickle.add(Drum((0, 0, -1.6), (0, 0, 2.6), 3.2, 2.8), 0.4)
        s.solid("sickle", sickle, w.steel(1.9, 0.3), (0.04, 2), _rotation((0, 0, np.degrees(b))), middle + (25 * np.cos(b), 25 * np.sin(b), 4.6))
    marks = [((30, 26), 30), ((50, 24), 34), ((66, 50), 30), ((88, 48), 34), ((102, 74), 30)]
    w.ground((14, 14), (125, 100), extra=lambda x, y: sum(boot_print(x, y, at, turn, 5.0, 1.15) for at, turn in marks), step=0.5, rough=0.9)
    for at, _ in marks:
        w.dust(np.stack((at[0] + np.linspace(-5, 5, 10), at[1] + 0 * np.linspace(0, 1, 10), 5 + np.linspace(0, 6, 10)), 1), 3.5, 0.0, 0.40)
    w.lights((0, 0, 0), 120, 1.45, 0.6)
    s.straight_view(138, (10, 10, 2), 46)


def proximity_mine():
    """An iron pot has jumped out of the earth, its lid lifted; a pale flash breaks out of its slits and iron scraps fly."""
    pot = Field((-17, -17, -17), (17, 17, 14), 0.4)
    pot.add(Ball((0, 0, 0), (14, 14, 13)), 0.1)
    a = np.linspace(0, 2 * np.pi, 50)
    for z, r in ((0, 14.4), (10.4, 9.6), (-9, 10.2)):
        pot.add(Tube(np.stack((r * np.cos(a), r * np.sin(a), z + 0 * a), 1), 1.35), 0.4)
    for k in range(7):
        b = 2 * np.pi * k / 7 + 0.2
        pot.cut(Box((13 * np.cos(b), 13 * np.sin(b), 4.6), (4, 1.3, 2.6), 0.3, (0, 0, np.degrees(b))), 0.2)
        pot.cut(Box((13 * np.cos(b), 13 * np.sin(b), -4.6), (4, 1.3, 2.6), 0.3, (0, 0, np.degrees(b))), 0.2)
    pot.cut(Ball((0, 0, 1), (10.6, 10.6, 10.4)), 0.3)
    middle = np.array((0.0, 0, 13))
    turn = _rotation((10, 12, 0)) * 1.25
    s.solid("pot", pot, w.steel(1.25), (0.12, 2.5), turn, middle)
    corners, faces = s.rock(np.random.default_rng(1), 8)
    kit.new_mesh("fire", corners + middle, faces).data.materials.append(s.light_itself((1.0, 0.80, 0.52), 22))
    lid = Field((-15, -15, -3), (15, 15, 5), 0.35)
    lid.add(Drum((0, 0, -1), (0, 0, 1.4), 12.6, 11.8), 0.4)
    lid.add(Tube(np.stack((3.4 * np.cos(a), 0 * a, 1.6 + 2.6 * np.abs(np.sin(a))), 1), 0.7), 0.3)
    s.solid("lid", lid, w.steel(1.4), (0.10, 2), _rotation((-24, 20, 0)) * 1.2, middle + (8, 2, 30))
    rng = np.random.default_rng(6)
    out = np.stack((np.cos(rng.uniform(0, 6.28, 34)), rng.uniform(-0.7, 0.3, 34), rng.uniform(-0.5, 0.9, 34)), 1)
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    w.chips(rng, middle + out * rng.uniform(26, 48, 34)[:, None], rng.uniform(1.0, 3.0, 34))
    w.spark_fan(rng, middle, out[:22], rng.uniform(24, 40, 22), 0.34, 0.8)
    s.fuel_only(corners * 2.4 + middle + (0, 14, 0), faces, back=0.9)
    many = 150
    t, x = rng.uniform(0, 1, many), rng.normal(0, 1, many)
    w.clods(rng, np.stack((x * (13 + 14 * t), rng.normal(0, 8, many), -33 + 42 * t), 1), rng.uniform(0.8, 3.4, many) * (1.2 - 0.6 * t), 1.8)
    w.ground((0, 0), (90, 60), level=-36, extra=lambda x, y: -14 * np.clip((20 - np.hypot(x, y)) / 5, 0, 1) + 5 * np.exp(-(((np.hypot(x, y) - 25) / 5) ** 2)))
    w.lights((0, 0, 0), 78, 1.3)
    s.straight_view(102, (0, 0, 1), 12)


# the whip -------------------------------------------------------------------------------------------------------------------------------------


def entangle():
    """A leather lash lies tight round hips and legs of an enemy, turn over turn; clods hang to it."""
    f = Field((-34, -24, -52), (34, 26, 54), 0.8)
    f.add(Ball((0, 2, 30), (25, 17, 19)), 0.2)
    f.add(Cone((0, 2, 34), (0, 2, 62), 19, 24), 5)
    for side in (-1, 1):
        f.add(Cone((side * 11, 0, 24), (side * 8.5, -3, -14), 12.5, 9.5), 4)
        f.add(Cone((side * 8.5, -3, -14), (side * 8, 4, -54), 9.0, 6.2), 3)
    s.solid("legs", f, w.hide(1.6), (0.7, 6))
    c, _ = kit.quads_of(f)
    points = []
    for a in np.linspace(0, 2 * np.pi * 7.3, 330):
        z = 40 - 74 * a / (2 * np.pi * 7.3) + 2.6 * np.sin(a + 0.7)
        near = c[np.abs(c[:, 2] - z) < 1.6]
        way = np.array((np.cos(a), np.sin(a)))
        points.append((*(way * (np.max((near[:, :2] - (0, 1)) @ way) + 1.4) + (0, 1)), z))
    line, _ = w.put_lash(points, 2.5, 0.9, 700)
    start = line[0]
    w.put_lash((start, start + (18, -16, 6), start + (44, -22, 12), start + (80, -26, 25)), 2.7, 1.0)
    rng = np.random.default_rng(3)
    pick = rng.integers(20, 700, 95)
    front = pick[line[pick, 1] < 6]
    w.clods(rng, line[front] + rng.normal(0, 1.2, (len(front), 3)) - (0, 1.6, 1.5), rng.uniform(1.2, 4.0, len(front)), 1.9)
    w.lights((0, 0, 0), 85, 1.35)
    s.straight_view(108, (4, 0, 2))


def flaying_lash():
    """The lash tears a strip of hide off a dark back and away through the air; the long cut is wet."""
    f = Field((-50, -14, -50), (34, 34, 50), 0.8)
    f.add(Ball((-20, 18, 0), (28, 24, 46)), 0.2)
    f.add(Ball((-8, 12, 26), (22, 18, 20)), 8)
    s.solid("back", f, w.hide(1.7), (0.9, 6))
    t = np.linspace(0, 1, 60)
    c, _ = kit.quads_of(f)
    cut = []
    for x, z in zip(-34 + 38 * t, -24 + 52 * t, strict=True):
        near = c[(np.abs(c[:, 0] - x) < 2) & (np.abs(c[:, 2] - z) < 2)]
        cut.append((x, near[:, 1].min() + 0.6 if len(near) else 5, z))
    cut = np.array(cut)
    cc, ff, _ = tube_mesh(cut, 3.4 * np.sin(np.pi * np.clip(t, 0.03, 0.97)) ** 0.7, 14)
    kit.new_mesh("cut", cc, ff).data.materials.append(w.blood())
    rng = np.random.default_rng(3)
    for k in (12, 22, 33, 44):
        q = np.linspace(0, 1, 12)
        cc, ff, _ = tube_mesh(cut[k] - (0, 1.6, 0) - np.outer(q, (0, 0.4, rng.uniform(9, 22))), np.interp(q, (0, 0.7, 0.92, 1), (1.3, 0.6, 1.2, 0.1)), 9)
        kit.new_mesh("run", cc, ff).data.materials.append(w.blood())
    top = cut[-1]
    # THE STRIP hangs on the lash's end and flies off to the right.
    w.streamer((top + (0, -2, 0), top + (13, -12, 9), top + (24, -16, 2), top + (38, -18, 9)), (7, 9, 5), 2, 0.4, s.leather((0.075, 0.022, 0.020), (0.24, 0.10, 0.085)), up=(-0.2, 0.3, 1))
    end = top + (30, -18, 5)
    w.put_lash((end, end + (6, -4, -8), end + (2, -6, -26), end + (14, -8, -48), end + (40, -10, -66)), 1.9, 0.6)
    drops(rng, top + (8, -8, 4), w.fan(rng, 16, 10, 100), rng.uniform(0.6, 1.7, 16), rng.uniform(5, 26, 16), w.blood())
    w.lights((0, 0, 0), 80, 1.35)
    s.straight_view(102, (4, 0, 2))


def whirlwind_of_steel():
    """A lash set with steel blades runs round and round someone in a wide flat spiral; it cuts ruts and throws sparks."""
    things, grips = person("turns", _rotation((0, 0, 0)))
    a = np.linspace(-0.4, 2 * np.pi * 2.05, 230)
    r = np.interp(a, (a[0], a[-1]), (26, 100))
    line = np.stack((r * np.cos(a), r * np.sin(a) * 0.95, np.interp(a, (a[0], a[-1]), (98, 40)) + 5 * np.sin(a)), 1)
    line = np.vstack((grips["r"][1], line[8:]))
    line, _ = w.put_lash(line, 1.8, 0.5, 520)
    way = np.gradient(line, axis=0)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    sharp = Field((-1, -5, -4), (1, 13, 4), 0.35)
    sharp.add(Box((0, 0, 0), (0.7, 1.8, 2.6), 0.3), 0.1)
    sharp.add(Cone((0, 0, -1.6), (0, 12, 1.5), 0.85, 0.08), 0.3)
    sharp.add(Cone((0, 0, 1.6), (0, 12, 1.5), 0.85, 0.08), 1.2)
    for at in np.arange(60, gone[-1], 11.0):
        k = int(np.searchsorted(gone, at))
        out = unit(line[k] * (1, 1, 0))
        z = unit(np.cross(way[k], out))
        s.solid("blade", sharp, w.steel(2.2, 0.2), (0.02, 1), np.stack((z, out, unit(way[k])), 1) * 1.25, line[k])
    rng = np.random.default_rng(4)

    def ruts(x, y):
        q, b = np.hypot(x, y), np.arctan2(y, x)
        return sum(-6 * np.exp(-(((q - m - 6 * np.sin(b + k)) / 2.6) ** 2)) + 2.6 * np.exp(-(((q - m - 5.5 - 6 * np.sin(b + k)) / 2.4) ** 2)) for k, m in enumerate((56, 76, 94)))
    w.floor((0, 0), (150, 130), extra=ruts, step=0.7)
    foot = np.array((60.0, -76, 6))
    w.spark_fan(rng, foot, w.fan(rng, 20, 10, 80), rng.uniform(12, 34, 20), 0.6)
    w.spark_fan(rng, foot * (-1, 1, 1), w.fan(rng, 12, 10, 90), rng.uniform(8, 22, 12), 0.5)
    w.lights((0, 0, 70), 140, 1.4)
    s.straight_view(212, (0, 0, 70), 22)


def iron_hook(turn, place, big=1.0):
    f = Field((-7, -4, -26), (22, 4, 12), 0.35)
    a = np.linspace(0, 2 * np.pi, 24)
    f.add(Tube(np.stack((3.6 * np.cos(a), 0 * a, 6 + 3.6 * np.sin(a)), 1), 1.3), 0.4)
    q = np.linspace(0, 1, 40)
    b = np.pi * (1.0 + 1.22 * q)
    f.add(Tube(np.vstack(((0, 0, 3), (0, 0, -6), np.stack((9 + 9 * np.cos(b), 0 * b, -11 + 11 * np.sin(b)), 1))), np.interp(np.linspace(0, 1, 42), (0, 0.2, 0.75, 1), (1.7, 2.3, 1.9, 0.12))), 0.5)
    f.add(Cone((15.2, 0, -5), (11.5, 0, -10.5), 1.3, 0.12), 0.4)
    s.solid("hook", f, w.steel(1.6), (0.08, 2), np.asarray(turn, float) * big, place)


def whip_swing():
    """Someone swings low through the air on a taut lash, boots first; its iron hook has bitten in up on the right."""
    things, grips = person("raises", _rotation((0, 0, 20)) @ _rotation((0, -58, 0)), (74, 0, 8))
    hand = grips["r"][1]
    top = np.array((62.0, -4, 152))
    w.put_lash((hand, hand * 0.5 + top * 0.5 + (-1, 0, -1), top), 2.4, 0.8)
    iron_hook(_rotation((0, 200, 0)), top + (0, 0, 2), 1.5)
    beam = Field((-60, -14, -14), (60, 14, 14), 0.9)
    beam.add(Box((0, 0, 0), (58, 9, 10), 1.5), 0.1)
    s.solid("beam", beam, w.oak(1.2), (0.5, 4), _rotation((0, -6, 14)), (92, 6, 176))
    t = np.linspace(0, 1, 60)
    for k in range(3):
        a = np.radians(-150 + 62 * t)
        r = 118 + 9 * k
        w.dust(np.stack((top[0] + r * np.cos(a), 16 + 0 * a, top[2] + r * np.sin(a)), 1), 3.2 * np.sin(np.pi * np.clip(t, 0.02, 0.98)), 0.6 - 0.12 * k)
    w.ground((0, 0), (160, 80), step=1.0, level=-6)
    w.lights((0, 0, 85), 140, 1.4)
    s.straight_view(212, (4, 0, 86), 4)


def snare_line():
    """A squat wooden winch with a crank; its leather lash is wound up tight and holds an enemy's leg on iron barbs."""
    wood = Field((-46, -34, -2), (46, 34, 62), 0.8)
    for side in (-1, 1):
        wood.add(Box((side * 30, 0, 27), (4.6, 12, 27), 1.0), 0.1)
        wood.add(Box((side * 30, 0, 3), (5.6, 30, 4), 1.0), 0.5)
    wood.add(Box((0, 24, 4), (30, 4.5, 4), 1.0), 0.5)
    turn = _rotation((0, 0, -26))
    s.solid("frame", wood, w.oak(1.35), (0.3, 4), turn, (8, 10, 0))
    drum = Field((-48, -16, 18), (60, 16, 54), 0.7)
    drum.add(Drum((-27, 0, 36), (27, 0, 36), 10, 10), 0.2)
    s.solid("drum", drum, w.oak(1.1), (0.3, 4), turn, (8, 10, 0))
    iron = Field((-40, -30, 8), (62, 14, 60), 0.6)
    iron.add(Cone((30, 0, 36), (46, 0, 36), 2.4, 2.4), 0.2)
    iron.add(Cone((46, 0, 36), (46, -14, 52), 2.4, 2.4), 0.6)
    iron.add(Cone((46, -14, 52), (58, -14, 52), 2.6, 3.0), 0.6)
    for side in (-1, 1):
        a = np.linspace(0, 2 * np.pi, 40)
        iron.add(Tube(np.stack((side * 23.5 + 0 * a, 12.4 * np.cos(a), 36 + 12.4 * np.sin(a)), 1), 1.5), 0.3)
        iron.add(Box((side * 30, 0, 50), (5.3, 12.7, 2), 0.4), 0.1)
        iron.add(Box((side * 30, 0, 14), (5.3, 12.7, 2), 0.4), 0.1)
    s.solid("iron", iron, w.steel(1.4), (0.08, 2), turn, (8, 10, 0))
    a = np.linspace(0, 2 * np.pi * 9, 400)
    coil = np.stack((np.interp(a, (0, a[-1]), (-20, 20)), 12.4 * np.cos(a), 36 + 12.4 * np.sin(a)), 1) @ turn.T + (8, 10, 0)
    w.put_lash(coil, 2.4, 1.0, 900)
    rng = np.random.default_rng(4)
    for k in range(11):
        x = -40 + 8 * k
        corners, faces = s.hull(shapes.spike(rng, rng.uniform(17, 25), 2.0), 0.08, 1)
        kit.new_mesh("barb", corners @ frame(unit((rng.uniform(-0.3, 0.3), -0.8, 0.75)), (1, 0, 0)).T + (np.array((x, -21 + rng.uniform(-3, 3), 1)) @ turn.T + (8, 10, 0)), faces, smooth=False).data.materials.append(w.steel(1.7))
    end = coil[200]
    out = end + np.array((-20, -34, -12.0))
    w.put_lash((end, end * 0.5 + out * 0.5 + (0, 0, 2), out, out + (-34, -14, -16), out + (-58, -20, -4)), 2.6, 0.8)
    w.ground((0, 0), (120, 80))
    w.lights((0, 0, 28), 95, 1.4)
    s.straight_view(130, (0, 0, 28), 16)


# the crossbow ---------------------------------------------------------------------------------------------------------------------------------


def suppressing_fire():
    """Bolts slant down in close rows and plough the ground; earth jumps where each one strikes."""
    rng = np.random.default_rng(5)
    way = unit((0.50, 0.10, -0.86))
    feet = []
    for row, y in enumerate((-34, -8, 20, 48)):
        for k in range(6):
            feet.append(np.array((-68 + 27 * k + 11 * (row % 2) + rng.uniform(-4, 4), y + rng.uniform(-4, 4), 0)))
    for k, foot in enumerate(feet):
        high = -6 if k % 3 else rng.uniform(20, 58)
        w.put_bolt(foot - way * high, way, 46, 1.25, 1.0, 1.7)
        if high < 0:
            w.clods(rng, foot + np.stack((rng.normal(3, 5, 11), rng.normal(0, 4, 11), rng.uniform(1, 17, 11)), 1), rng.uniform(0.9, 3.0, 11), 1.9)
        else:
            streak(np.linspace(foot - way * (high + 82), foot - way * (high + 46), 14), 0.6, 0.35, 0.2)

    def furrows(x, y):
        return sum(-6.5 * np.exp(-(((y - f[1]) / 3.6) ** 2)) * np.exp(-((np.clip(np.abs(x - f[0] + 9) - 8, 0, 99) / 4) ** 2)) for f in feet)
    w.ground((0, 0), (130, 95), extra=furrows)
    w.lights((0, 0, 25), 115, 1.45)
    s.straight_view(152, (0, 0, 30), 20)


def armor_piercing_bolt():
    """A long steel spike goes straight through an iron breastplate; scraps spray out behind, its wooden shell falls off."""
    plate, rim = w.shield(3)
    turn = _rotation((0, 0, 66))
    s.solid("plate", plate, w.steel(1.35, 0.9), (0.10, 2.4), turn * 0.92, (4, 4, 0))
    s.solid("rim", rim, w.steel(1.5), (0.06, 1.8), turn * 0.92, (4, 4, 0))
    way = unit((0.96, -0.22, 0.10))
    rod = Field((-4, -4, -92), (4, 4, 1), 0.4)
    rod.add(Cone((0, 0, -90), (0, 0, -26), 2.5, 2.7), 0.1)
    for q in range(4):
        b = np.pi / 2 * q
        rod.add(Cone((1.4 * np.cos(b), 1.4 * np.sin(b), -27), (0, 0, 0), 1.8, 0.1), 0.3)
    tip = np.array((50.0, -14, 6))
    s.solid("spike", rod, w.steel(2.1, 0.2), (0.05, 2), frame(way, (0.1, 0.4, 0.9)) * 1.1, tip)
    for side, lift in ((1, 15), (-1, -14)):
        half = Field((-6, -6, -22), (6, 6, 22), 0.4)
        half.add(Drum((0, 0, -21), (0, 0, 21), 4.9, 4.5), 0.2)
        half.cut(Cone((0, 0, -30), (0, 0, 30), 2.9, 2.9), 0.1)
        half.cut(Box((0, -side * 6, 0), (8, 6, 30), 0.1), 0.1)
        s.solid("shell", half, w.oak(1.5), (0.12, 2), _rotation((0, side * 24, 0)) @ frame(way, (0.1, 0.4, 0.9)), (-36, -10, lift + 1))
    rng = np.random.default_rng(3)
    out = np.stack((rng.uniform(0.5, 1, 26), rng.uniform(-0.5, 0.3, 26), rng.uniform(-0.7, 0.8, 26)), 1)
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    hole = np.array((8.0, -6, 2))
    w.chips(rng, hole + out * rng.uniform(12, 44, 26)[:, None], rng.uniform(1.0, 3.6, 26))
    w.spark_fan(rng, hole + (0, -6, 0), out[:18], rng.uniform(8, 22, 18), 0.32)
    w.flash(hole + (4, -14, 6), 3e3, 3)
    w.lights((0, 0, 0), 85, 1.35)
    s.straight_view(112, (0, 0, 0), 4)


def tail_mine(place, turn=0.0, big=1.0):
    """The thick tail of a bolt that has opened on three short legs, the iron shaft standing up in its middle."""
    turn = _rotation((0, 0, turn)) * big
    f = Field((-34, -34, -2), (34, 34, 60), 0.6)
    f.add(Drum((0, 0, 14), (0, 0, 33), 9.4, 8.4), 0.3)
    f.add(Cone((0, 0, 30), (0, 0, 54), 2.6, 2.4), 0.6)
    f.add(Ball((0, 0, 55), (3.8, 3.8, 2.6)), 0.4)
    a = np.linspace(0, 2 * np.pi, 40)
    for z, r in ((18, 9.8), (29, 9.0)):
        f.add(Tube(np.stack((r * np.cos(a), r * np.sin(a), z + 0 * a), 1), 1.4), 0.3)
    for k in range(3):
        b = 2 * np.pi * k / 3 - 0.5
        way = np.array((np.cos(b), np.sin(b), 0))
        f.add(Cone(way * 7 + (0, 0, 26), way * 23 + (0, 0, 21), 2.7, 2.4), 0.8)
        f.add(Cone(way * 23 + (0, 0, 21), way * 29 + (0, 0, 0), 2.4, 1.0), 0.8)
    s.solid("mine", f, w.steel(1.3), (0.12, 3), turn, place)


def artillery_barrage():
    """Thick iron bolts fall steeply; one has already burst, and its tail stands open on three legs."""
    rng = np.random.default_rng(6)
    tail_mine((-6, -22, 0), 10, 1.15)
    way = unit((0.20, 0.05, -1))
    for foot, high in (((-52, 14, 0), 36), ((38, 4, 0), 24), ((66, 34, 0), 70), ((6, 44, 0), 66), ((-26, 50, 0), 90), ((-76, 44, 0), 86)):
        tip = np.array(foot, float) - way * high
        w.put_bolt(tip, way, 60, 2.2, 1.0, 1.4)
        streak(np.linspace(tip - way * 110, tip - way * 62, 14), 1.0, 0.30, 0.35)
    for x, y, big in ((78, 6, 1.0), (-74, -6, 0.8)):
        many = 80
        t, q = rng.uniform(0, 1, many), rng.normal(0, 1, many)
        w.clods(rng, np.stack((x + q * (5 + 11 * t), y + rng.normal(0, 5, many), 42 * big * t), 1), rng.uniform(1, 4.5, many) * (1.2 - 0.6 * t), 1.8)
        w.flash((x, y - 6, 8), 5e3, 4)
        w.dust(np.stack((x + 0 * np.linspace(0, 1, 20), y + 12 + 0 * np.linspace(0, 1, 20), np.linspace(2, 44 * big, 20)), 1), np.linspace(5, 11, 20), 0.8)
    w.ground((0, 0), (140, 90))
    w.lights((0, 0, 45), 120, 1.45)
    s.straight_view(166, (0, 0, 54), 12)


def grapple():
    """An iron claw has bitten into the stone floor; its rope runs back tight."""
    turn = _rotation((0, -34, 18))
    s.solid("claw", w.claw(), w.steel(1.5), (0.10, 2.4), turn * 1.55, (12, 0, 25))
    top = np.array((12.0, 0, 25)) + turn @ np.array((0, 0, 20.0)) * 1.55
    a = np.linspace(0, 1, 30)[:, None]
    end = np.array((-92.0, -26, 96))
    g.rope(top + (end - top) * a, 2.6, w.rope_stuff())
    for k in range(4):
        b = np.linspace(0, 2 * np.pi, 20)
        way = unit(end - top)
        one, two = unit(np.cross(way, (0, 1, 0))), unit(np.cross(way, np.cross(way, (0, 1, 0))))
        g.rope(top + way * (4 + 3.4 * k) + 3.2 * (np.cos(b)[:, None] * one + np.sin(b)[:, None] * two), 1.5, w.rope_stuff())
    rng = np.random.default_rng(3)
    loose_rocks(rng, np.stack((rng.normal(18, 20, 44), rng.normal(-6, 14, 44), rng.uniform(0, 12, 44)), 1), rng.uniform(1.2, 5.0, 44))
    w.floor((0, 0), (110, 80), extra=lambda x, y: -13 * np.exp(-((np.hypot(x - 16, y + 2) / 17) ** 4)) + 3.5 * np.exp(-(((np.hypot(x - 16, y + 2) - 24) / 5) ** 2)), step=0.6, cell=13, crack=0.9)
    w.ring_of_dust((16, 0, 4), 30, 5, 0.6, 0.35)
    w.lights((0, 0, 25), 90, 1.4)
    s.straight_view(116, (-2, 0, 34), 13)


def bolt_turret():
    """A small steel crossbow on three iron-shod legs, knee-high, a box of bolts at its side."""
    legs = Field((-34, -34, -2), (34, 34, 46), 0.6)
    shoes = Field((-36, -36, -3), (36, 36, 12), 0.5)
    for k in range(3):
        b = 2 * np.pi * k / 3 + 0.5
        way = np.array((np.cos(b), np.sin(b), 0))
        legs.add(Cone((0, 0, 40), way * 28 + (0, 0, 2), 3.6, 2.8), 0.6)
        shoes.add(Cone(way * 24.5 + (0, 0, 7), way * 30 + (0, 0, -2), 3.8, 1.0), 0.3)
    legs.add(Cone((0, 0, 36), (0, 0, 45), 6.6, 7.4), 0.8)
    s.solid("legs", legs, w.oak(1.35), (0.16, 3), None, (0, 0, 0))
    s.solid("shoes", shoes, w.steel(1.4), (0.08, 2))
    way = unit((-0.62, -0.74, 0.03))
    up = np.array((0, 0, 1.0))
    side = unit(np.cross(up, way))
    turn = np.stack((side, np.cross(way, side), way), 1)
    w.put_crossbow(turn, np.array((0, 0, 50.0)) - way * 8, 1.15, bright=1.6)
    box = Field((-12, -9, -9), (12, 9, 12), 0.5)
    box.add(Box((0, 0, 0), (9.5, 6.4, 7.5), 0.8), 0.1)
    box.cut(Box((0, 0, 6), (8, 5, 8), 0.4), 0.1)
    s.solid("box", box, w.oak(1.2), (0.16, 3), _rotation((0, 0, 25)), (22, -4, 42))
    rng = np.random.default_rng(3)
    for _ in range(7):
        w.put_bolt(np.array((22, -4, 58)) + rng.normal(0, 1, 3) * (4, 2.4, 2), (rng.uniform(-0.1, 0.1), rng.uniform(-0.1, 0.1), 1), 20, 0.7)
    w.clods(rng, np.stack((rng.normal(0, 26, 50), rng.normal(0, 20, 50), rng.uniform(0, 4, 50)), 1), rng.uniform(1.0, 4, 50), 1.8)
    w.ground((0, 0), (100, 75))
    w.lights((0, 0, 35), 90, 1.45)
    s.straight_view(112, (2, 0, 34), 13)


# the two-handed crossbow ----------------------------------------------------------------------------------------------------------------------


def aimed(way, up=(0, 0, 1.0)):
    """A turn for a crossbow that aims along `way`, its upper side up."""
    way = unit(way)
    side = unit(np.cross(up, way))
    return np.stack((side, np.cross(way, side), way), 1)


def fortify():
    """A heavy crossbow stands braced on two iron spades dug into the earth; blue-grey cloth hangs from it."""
    way = unit((-0.72, -0.66, 0.10))
    turn = aimed(way)
    w.put_crossbow(turn, (16, 4, 50), 0.92, heavy=True, bright=1.55)
    root = np.array((16, 4, 50)) + way * 20
    for side in (-1, 1):
        foot = root + turn[:, 0] * side * 25 + way * 14 - (0, 0, 52)
        f = Field((-14, -4, -16), (14, 4, 60), 0.5)
        f.add(Cone((0, 0, 8), (0, 0, 52), 2.6, 2.4), 0.2)
        f.add(w.Shell((12, 3, 17), lambda x, z: np.maximum(np.abs(x) - 9.5 * np.interp(z, (-16, -4, 14), (0.25, 1.0, 1.0)), np.abs(z) - 15), lambda x, z: 0.02 * x**2 - 1, 1.6), 0.8)
        s.solid("spade", f, w.steel(1.45), (0.10, 2.5), frame(root - foot, turn[:, 0]), foot + (0, 0, 5))
        rng = np.random.default_rng(side + 4)
        w.clods(rng, foot + np.stack((rng.normal(0, 9, 34), rng.normal(0, 7, 34), rng.uniform(0, 10, 34)), 1), rng.uniform(1.2, 5, 34), 1.8)
    for k in range(4):
        top = np.array((16, 4, 50)) + way * (2 + 9 * k) - (0, 2, 5)
        w.streamer((top, top + (1, -4, -12), top + (4, -3, -23), top + (9, -5, -34 + 4 * (k % 2))), (8, 9.5, 8), k + 3, 0.55, up=(1, 0.2, 0))
    w.ground((0, 0), (115, 80))
    w.lights((0, 0, 40), 100, 1.45)
    s.straight_view(132, (0, 0, 40), 12)


def siege_bolt():
    """A wooden bolt as thick as an arm has gone through an enemy and snapped; long splinters fly."""
    w.enemy("pierced", _rotation((0, 0, 34)), (-8, 4, -84), 1.12, 1.7)
    way = unit((0.95, -0.24, 0.10))
    rng = np.random.default_rng(6)
    middle = np.array((-8.0, -8, 4))
    for start, end in ((-94, 25), (39, 64)):
        t = np.linspace(start, end, 40)
        c, f, _ = tube_mesh(middle + t[:, None] * way + (0, 0, 0 if start < 0 else 3), np.full(40, 4.6), 16)
        kit.new_mesh("bolt", c, f).data.materials.append(w.oak(1.7))
    for _ in range(26):
        side = rng.choice((25, 39), p=(0.6, 0.4))
        out = unit(way * (1 if side == 25 else -1) + rng.normal(0, 0.16, 3))
        corners, faces = s.hull(shapes.spike(rng, rng.uniform(8, 20), rng.uniform(0.8, 1.6)), 0.05, 1)
        kit.new_mesh("splinter", corners @ frame(out, (0.3, 0.8, 0.2)).T + middle + way * (side - 2 if side == 25 else side + 2) + rng.normal(0, 2.0, 3), faces, smooth=False).data.materials.append(w.oak(2.0))
    out = w.fan(rng, 22, -70, 110)
    for k in range(22):
        corners, faces = s.hull(shapes.spike(rng, rng.uniform(5, 15), rng.uniform(0.5, 1.3)), 0.05, 1)
        kit.new_mesh("splinter", corners @ frame(rng.normal(0, 1, 3), (0.3, 0.8, 0.2)).T + middle + way * 32 + out[k] * rng.uniform(8, 34), faces, smooth=False).data.materials.append(w.oak(2.0))
    head = Field((-9, -9, -12), (9, 9, 24), 0.5)
    head.add(Cone((0, 0, -10), (0, 0, 0), 5.6, 6.0), 0.2)
    for q in range(4):
        b = np.pi / 2 * q
        head.add(Cone((3 * np.cos(b), 3 * np.sin(b), -1), (0, 0, 22), 3.6, 0.15), 0.5)
    s.solid("head", head, w.steel(1.6), (0.10, 2), frame(way, (0.1, 0.3, 0.9)), middle + way * 66 + (0, 0, 3))
    drops(rng, middle + way * 14 + (0, -8, -4), w.fan(rng, 9, -110, -60, 0), rng.uniform(0.9, 1.9, 9), rng.uniform(4, 34, 9), w.blood())
    w.lights((0, 0, 0), 90, 1.4)
    s.straight_view(120, (4, 0, 2))


def artillery_strike():
    """A powder keg bound to a heavy bolt comes down on us out of the dark, its fuse sparking; below, earth stands up in a pale flash."""
    way = unit((0.42, -0.30, -0.80))
    turn = frame(way, (0.7, -0.5, 0.5))
    middle = np.array((-6.0, -6, 24))
    staves, hoops = w.keg()
    s.solid("keg", staves, w.oak(1.55), (0.14, 3), turn * 1.45, middle)
    s.solid("hoops", hoops, w.steel(1.4), (0.06, 2), turn * 1.45, middle)
    side = turn[:, 0] * 19 - np.array((0, 6, 0))
    w.put_bolt(middle + side + way * 50, way, 104, 2.4, 1.0, 1.5, wood=True)
    for off in (-14, 13):
        a = np.linspace(0, 2 * np.pi, 50)
        ring = middle + way * off + side * 0.32 + 23.5 * np.cos(a)[:, None] * turn[:, 0] + 18 * np.sin(a)[:, None] * turn[:, 1]
        g.rope(ring, 1.7, w.rope_stuff())
    top = middle - way * 24
    fuse = spline(np.array((top, top + (-3, -4, 7), top + (4, -7, 12), top + (1, -8, 19.0))), 24)
    g.rope(fuse, 0.7, w.rope_stuff())
    rng = np.random.default_rng(4)
    w.spark_fan(rng, fuse[-1], w.fan(rng, 16, 0, 360), rng.uniform(3, 10, 16), 0.3)
    w.flash(fuse[-1] + (0, -4, 2), 1.4e3, 1)
    many = 240
    t, x = rng.uniform(0, 1, many) ** 1.3, rng.uniform(-1, 1, many)
    w.clods(rng, np.stack((62 * x, 26 + rng.normal(0, 6, many), -60 + 42 * t * (1 - 0.5 * x**2)), 1), rng.uniform(1.5, 6.5, many) * (1.2 - 0.7 * t), 1.9)
    q = np.linspace(-1, 1, 40)
    w.dust(np.stack((56 * q, 40 + 0 * q, -52 + 8 * np.cos(3 * q)), 1), 9, 0.9)
    w.flash((10, 34, -46), 1.6e4, 8)
    w.lights((0, 0, 0), 85, 1.35)
    s.straight_view(116, (0, 0, 0))


def recoil_dash():
    """A pale flash and a burst of earth on the ground; someone flies backward out of it, boots first."""
    things, _ = person("low", _rotation((0, 0, 66)) @ _rotation((-34, 0, 0)), (-54, 4, 46))
    foot = np.array((44.0, 6, 4))
    rng = np.random.default_rng(5)
    many = 260
    a, t = np.radians(rng.normal(96, 36, many)), rng.uniform(0, 1, many) ** 0.8
    w.clods(rng, foot + np.stack((78 * t * np.cos(a), rng.normal(0, 9, many), 84 * t * np.abs(np.sin(a))), 1), rng.uniform(1.2, 7, many) * (1.2 - 0.6 * t), 1.9)
    out = w.fan(rng, 24, 10, 170)
    w.chips(rng, foot + out * rng.uniform(34, 84, 24)[:, None], rng.uniform(1.6, 4.4, 24))
    w.spark_fan(rng, foot, out[:20], rng.uniform(24, 52, 20), 0.6)
    corners, faces = s.rock(rng, 12)
    s.fuel_only(corners * (1.5, 1, 1) + foot + (0, 8, 8), faces, back=1.0)
    w.flash(foot + (0, -24, 18), 3.0e4, 8)
    for k in range(3):
        q = np.linspace(0, 1, 40)
        w.dust(np.stack((44 - 62 * q, 24 + 0 * q, 14 + 8 * k + 42 * q), 1), 7 + 4 * q, 0.7)
    w.ground((0, 0), (150, 80), step=0.9, extra=lambda x, y: -12 * np.exp(-((np.hypot(x - 44, y - 6) / 22) ** 2)))
    w.lights((0, 0, 70), 130, 1.4)
    s.straight_view(200, (-4, 0, 78), 6)


def bolt_trap():
    """A cocked steel bow lies on a round wooden turntable flat in the earth, its bolt pointing outward."""
    disc = Field((-46, -46, -4), (46, 46, 5), 0.7)
    disc.add(Drum((0, 0, -2), (0, 0, 2.6), 41, 41), 0.3)
    for x in np.arange(-36, 40, 12):
        disc.cut(Box((x, 0, 3), (0.5, 44, 1.6), 0.1), 0.1)
    s.solid("disc", disc, w.oak(1.35), (0.25, 4), _rotation((0, 0, -30)), (0, 0, 4))
    iron = Field((-48, -48, -4), (48, 48, 9), 0.6)
    a = np.linspace(0, 2 * np.pi, 110)
    iron.add(Tube(np.stack((41.5 * np.cos(a), 41.5 * np.sin(a), 1.6 + 0 * a), 1), 2.2), 0.2)
    iron.add(Drum((0, 0, 1), (0, 0, 6), 9, 7.6), 0.5)
    for k in range(8):
        b = np.pi / 4 * k
        iron.add(Ball((35 * np.cos(b), 35 * np.sin(b), 2.6), (2, 2, 1.6)), 0.2)
    s.solid("rim", iron, w.steel(1.3), (0.10, 2.5), None, (0, 0, 4))
    way = unit((0.62, -0.78, 0.0))
    w.put_crossbow(aimed(way), np.array((0, 0, 13.0)) - way * 13, 1.25, bright=1.75)
    rng = np.random.default_rng(3)
    a, r = rng.uniform(0, 2 * np.pi, 120), rng.uniform(42, 56, 120)
    w.clods(rng, np.stack((r * np.cos(a), r * np.sin(a), rng.uniform(1, 7, 120)), 1), rng.uniform(1.2, 5, 120), 1.8)
    w.ground((0, 0), (110, 100), extra=lambda x, y: 5 * np.exp(-(((np.hypot(x, y) - 49) / 6) ** 2)))
    w.lights((0, 0, 0), 105, 1.5, 0.6)
    s.straight_view(126, (0, 0, 3), 42)


# the fist -------------------------------------------------------------------------------------------------------------------------------------


def iron_skin():
    """Riveted iron bands lie tight round a chest over blue-grey cloth; a blow only strikes sparks from them."""
    f = Field((-44, -28, -46), (44, 28, 50), 0.8)
    f.add(Ball((0, 0, 12), (28, 16, 24)), 0.2)
    f.add(Cone((0, 1, 6), (0, 1, -42), 23, 19), 6)
    for side in (-1, 1):
        f.add(Ball((side * 12, -8, 17), (14, 10, 11)), 5)
        f.add(Ball((side * 31, 1, 26), (12, 11.5, 12)), 5)
        f.add(Cone((side * 34, 1, 22), (side * 39, 1, -14), 9.4, 7.8), 3)
    f.add(Cone((0, 1, 30), (0, -1, 50), 9.5, 8.6), 5)
    turn = _rotation((0, 0, 16))
    s.solid("chest", f, w.banner(1.15), (0.6, 5), turn)
    c, _ = kit.quads_of(f)
    core = c[np.abs(c[:, 0]) < 29.5]
    for z, tall, lean in ((25, 4.6, 5), (12.5, 4.8, -3), (0, 4.8, 4), (-12.5, 4.8, -4), (-25, 4.8, 3)):
        a = np.linspace(0, 2 * np.pi, 91)
        ring = []
        for b in a:
            way = np.array((np.cos(b), np.sin(b)))
            near = core[np.abs(core[:, 2] - z) < 2.5][:, :2]
            far = min(np.max(near @ way), 29.5)
            ring.append((*(way * (far + 0.9)), z + np.tan(np.radians(lean)) * way[0] * far))
        ring = np.array(ring)
        ring[:, :2] = np.array([(ring[(k - 3) % 90, :2] + ring[(k - 1) % 90, :2] + ring[k % 90, :2] + ring[(k + 1) % 90, :2] + ring[(k + 3) % 90, :2]) / 5 for k in range(91)]) * 1.02
        net = np.stack([ring + (0, 0, q * tall) for q in np.linspace(-1, 1, 5)], 1)
        thing = g.sheet(net, w.steel(1.55, 0.7), 1.1, 0, 1)
        thing.matrix_world = kit.Matrix([[*turn[k], 0] for k in range(3)] + [[0, 0, 0, 1]])
        for k in range(48, 90, 5):
            for q in (-0.55, 0.55):
                at = ring[k] + (0, 0, q * tall)
                cc, ff = s.rock(np.random.default_rng(k), 1.15, (1, 1, 1), 1)
                kit.new_mesh("rivet", (cc * 0.9 + at * (1.025, 1.045, 1)) @ turn.T, ff).data.materials.append(w.steel(1.9))
    rng = np.random.default_rng(3)
    hit = np.array((13.0, -23, 9))
    w.spark_fan(rng, hit, w.fan(rng, 28, -60, 160), rng.uniform(6, 20, 28), 0.34)
    w.flash(hit + (2, -9, 2), 2.8e3, 3)
    for side, z in ((-1, -34), (1, -34)):
        w.streamer(((side * 16, -15, z), (side * 20, -18, z - 8), (side * 26, -16, z - 12), (side * 40, -14, z - 9)), (7, 8, 7), side + 3, 0.5)
    w.lights((0, 0, 0), 80, 1.35)
    s.straight_view(98, (0, 0, 1))


def haymaker():
    """Two deep ruts run away from us; at their end an enemy slides upright on its heels, thrown back."""
    w.enemy("stands", _rotation((0, 0, 0)) @ _rotation((-14, 0, 0)), (0, 46, 0), 1.0, 2.0)

    def ruts(x, y):
        out = 0 * x
        for side in (-1, 1):
            off = np.abs(x - side * 13)
            on = np.clip((44 - y) / 6, 0, 1)
            out = out + on * (-8 * np.exp(-((off / 4.6) ** 4)) + 4.4 * np.exp(-(((off - 8.6) / 3.0) ** 2)))
        return out
    w.ground((0, 0), (110, 110), extra=ruts, step=0.55)
    rng = np.random.default_rng(3)
    for side in (-1, 1):
        many = 70
        t = rng.uniform(0, 1, many)
        w.clods(rng, np.stack((side * 13 + rng.normal(0, 4 + 9 * t, many), 40 - 10 * t, 2 + 26 * t * rng.uniform(0.4, 1, many)), 1), rng.uniform(1.2, 4.6, many), 1.9)
    t = np.linspace(-1, 1, 40)
    w.dust(np.stack((44 * t, 58 + 0 * t, 12 + 6 * np.cos(2 * t)), 1), 11, 0.85)
    w.dust(np.stack((26 * t, 30 + 0 * t, 8 + 0 * t), 1), 5, 0.0, 0.45)
    w.lights((0, 20, 45), 120, 1.45)
    s.straight_view(150, (0, 6, 46), 24)


def glove_at(turn, place, big=1.0, left=False):
    """The gloved fist: its grip along the turn's z, its arm going away toward -x."""
    turn = np.asarray(turn, float) * big
    if left:
        turn = turn @ np.diag((1.0, -1.0, 1.0))
    glove, plates = shapes.gloved_hand()
    s.solid("glove", glove, s.leather((0.050, 0.034, 0.024), (0.22, 0.155, 0.11)), (0.05, 2), turn, place)
    s.solid("plates", plates, w.steel(1.45), (0.05, 2), turn, place)


def unchained_fury():
    """A gloved fist thrust up; the chain round its wrist has burst, its loose ends and blue-grey cloth whip through the air."""
    turn = _rotation((0, -66, 0)) @ _rotation((0, 0, 14))
    at = np.array((0.0, 0, 11))
    big = 1.9
    glove_at(turn, at, big)
    down = turn @ np.array((-1.0, 0, 0))
    one = unit(np.cross(down, (0, 1.0, 0)))
    two = np.cross(down, one)
    wrist = at + down * 11.5 * big
    a = np.linspace(0, 2 * np.pi * 2.2, 60)
    ring = wrist + down * (np.linspace(-3, 9, 60))[:, None] + 11.5 * np.cos(a)[:, None] * one + 11.0 * np.sin(a)[:, None] * two
    chain(ring, 1.7, w.steel(1.6))
    for start, ways in ((ring[0], ((-14, -8, 6), (-30, -10, 1), (-40, -8, 16), (-50, -4, 13))), (ring[-1], ((14, -8, -3), (27, -10, 10), (40, -9, 6), (50, -4, 21)))):
        chain(spline(np.vstack((start, start + np.array(ways, float))), 60), 1.7, w.steel(1.6))
    for k, way in enumerate(((1, 0.1), (-1, -0.2), (1, -0.45))):
        root = wrist + down * (5 + 4 * k) + (way[0] * 9, -9, 0)
        w.streamer((root, root + (way[0] * 13, -4, 14 * way[1] + 5), root + (way[0] * 26, -3, 24 * way[1] - 4), root + (way[0] * 42, -2, 38 * way[1] + 3)), (7, 9, 7), k + 2, 0.55)
    rng = np.random.default_rng(5)
    for spot in ((-24, -14, 24), (26, -14, 28), (34, -16, -6), (-34, -10, -10)):
        cc, ff, _ = tube_mesh(np.stack((3.2 * np.cos(np.linspace(0.5, 5.6, 24)), 0 * np.linspace(0, 1, 24), 4.6 * np.sin(np.linspace(0.5, 5.6, 24))), 1) @ _rotation(rng.uniform(0, 360, 3)).T + spot, np.full(24, 1.15), 10)
        kit.new_mesh("link", cc, ff).data.materials.append(w.steel(1.7))
    w.spark_fan(rng, wrist + (0, -14, 0), w.fan(rng, 18, 0, 360), rng.uniform(5, 14, 18), 0.3)
    w.lights((0, 0, 0), 72, 1.4)
    s.straight_view(94, (0, 0, -2))


def bull_rush():
    """Someone comes at us bent low, one shoulder first; stones jump off the floor and enemies spin off left and right."""
    person("low", _rotation((0, 0, 14)), (0, 0, 0))
    w.enemy("pierced", _rotation((0, 0, 60)) @ _rotation((0, 38, 0)), (72, 16, 12), 0.80, 1.8)
    w.enemy("pierced", _rotation((0, 0, -70)) @ _rotation((0, -40, 0)), (-76, 18, 10), 0.80, 1.8)
    rng = np.random.default_rng(4)
    many = 110
    at = np.stack((rng.normal(0, 38, many), rng.uniform(-64, 14, many), rng.uniform(2, 34, many)), 1)
    loose_rocks(rng, at, rng.uniform(1.0, 5.5, many) ** 1.05)
    for k in range(3):
        w.ring_of_dust((0, 4, 5), 34 + 22 * k, 5.5, 0.6, 0.35)
    w.floor((0, 0), (150, 110), step=0.8, cell=14, crack=0.8)
    w.lights((0, 0, 60), 130, 1.45)
    s.straight_view(184, (0, 0, 60), 10)


def bolas():
    """Three spiked iron balls on leather ropes whirl through the air, tied together in one knot."""
    knot = np.array((0.0, 0, 2))
    rng = np.random.default_rng(3)
    for k, a in enumerate(np.radians((98, 215, 335))):
        out = np.array((np.cos(a), -0.12 + 0.1 * k, np.sin(a)))
        turn_ = np.array((-np.sin(a), 0, np.cos(a)))
        at = knot + out * 37
        g.rope(spline(np.array((knot, knot + out * 14 + turn_ * 4.5, knot + out * 25 + turn_ * 3.0, at)), 40), 1.5, w.leather())
        f = Field((-17, -17, -17), (17, 17, 17), 0.4)
        f.add(Ball((0, 0, 0), 9.6), 0.1)
        b = np.linspace(0, 2 * np.pi, 40)
        f.add(Tube(np.stack((9.7 * np.cos(b), 9.7 * np.sin(b), 0 * b), 1), 1.0), 0.3)
        for i in range(16):
            z = 1 - 2 * (i + 0.5) / 16
            q = np.sqrt(1 - z * z)
            way = np.array((q * np.cos(2.4 * i), q * np.sin(2.4 * i), z))
            f.add(Cone(way * 8, way * 15.8, 2.3, 0.12), 0.4)
        s.solid("ball", f, w.steel(1.5), (0.10, 2), _rotation(rng.uniform(0, 360, 3)), at)
        b = np.linspace(a - 0.16, a - 1.15, 40)
        for r, much in ((37, 0.55), (42, 0.35), (32, 0.35)):
            streak((knot + np.stack((r * np.cos(b), 6 + 0 * b, r * np.sin(b)), 1))[::-1], 0.9, much, 0.3)
    f = Field((-7, -7, -7), (7, 7, 7), 0.4)
    f.add(Ball((0, 0, 0), (4.4, 4.0, 4.2)), 0.1)
    s.solid("knot", f, w.leather(), (0.4, 1.6), None, knot)
    w.lights((0, 0, 0), 72, 1.4)
    s.straight_view(112, (0, 0, 1))


# the aura and the two basic attacks -----------------------------------------------------------------------------------------------------------


def blood_and_iron():
    """An iron-shod boot stamps, blue-grey cloth tied round the shin; gravel hops off the ground in a wide ring."""
    f = Field((-16, -34, -2), (16, 20, 84), 0.55)
    f.add(Cone((0, 3, 84), (0, 2, 40), 13, 11), 0.2)
    f.add(Cone((0, 2, 40), (0, 4, 12), 11, 7.8), 2)
    f.add(Ball((0, 8, 36), (9.6, 8, 14)), 4)
    f.add(Cone((0, 4, 8), (0, -20, 6), 8.4, 7.0), 3)
    f.add(Ball((0, -22, 6), (8.0, 8.6, 6.4)), 3)
    f.cut(Box((0, 0, -5), (30, 50, 5.2), 0.1), 0.3)
    turn = _rotation((0, 0, 40))
    place = np.array((0.0, 0, 3))
    s.solid("boot", f, w.leather(), (0.4, 4), turn, place)
    iron = Field((-17, -36, -3), (17, 20, 80), 0.5)
    iron.add(Box((0, -8, 0.5), (8.8, 22, 1.9), 1.4), 0.3)
    iron.add(Ball((0, -22.5, 6.2), (8.9, 9.4, 7.2)), 1.0)
    iron.cut(Box((0, -8, 8), (30, 7.0, 12), 0.1), 0.2)
    for z in (30, 74):
        iron.add(w.Shell((16, 18, 20), lambda x, q, z=z: np.maximum(np.abs(x) - 9.2, np.abs(q - z) - (9.5 if z > 40 else 10)), lambda x, q: -np.sqrt(np.clip(170 - x**2, 30, None)) + 1.6 + 0.02 * (62 - q), 1.4), 0.2)
    s.solid("iron", iron, w.steel(1.45, 0.9), (0.12, 3), turn, place)
    c, _ = kit.quads_of(f)
    a = np.linspace(0, 2 * np.pi * 3.1, 190)
    ring = []
    for b in a:
        z = 57 - 11 * b / a[-1] + 1.5 * np.sin(b)
        near = c[np.abs(c[:, 2] - z) < 1.5][:, :2]
        way = np.array((np.cos(b), np.sin(b)))
        ring.append((*(way * (np.max(near @ way) + 2.4)), z))
    ring = np.array(ring) @ turn.T + place
    g.sheet(np.stack([ring + (0, 0, q) for q in np.linspace(-3, 3, 6)], 1), w.banner(1.45), 0.6, 0, 3)
    for k, end in enumerate((ring[-1], ring[-6])):
        w.streamer((end, end + (12, -6, -4), end + (24, -7, 3 - 6 * k), end + (39, -5, -7 - 6 * k)), (7, 9, 7), k + 5, 0.5)
    rng = np.random.default_rng(6)
    many = 210
    a, r = rng.uniform(0, 2 * np.pi, many), rng.uniform(26, 78, many)
    loose_rocks(rng, np.stack((r * np.cos(a), 0.8 * r * np.sin(a), 3 + rng.uniform(0.3, 1, many) * 17 * np.exp(-(((r - 50) / 24) ** 2))), 1), rng.uniform(0.9, 3.6, many), w.stone(1.5))
    w.ring_of_dust((0, 0, 3), 42, 5.5, 0.65, 0.35, 0.8)
    w.ground((0, 0), (105, 85), extra=lambda x, y: -3 * np.exp(-((np.hypot(x, y) / 24) ** 4)))
    w.lights((0, 0, 32), 95, 1.4)
    s.straight_view(122, (0, 0, 33), 12)


def basic_crossbow():
    """The crossbow has just loosed; a short steel bolt is on its way."""
    way = unit((0.80, -0.56, 0.20))
    w.put_crossbow(aimed(way), (-24, 6, -13), 1.0, bolt=False, loosed=True, bright=1.6)
    w.put_bolt(np.array((-24, 6, -9)) + way * 76, way, 26, 0.95, 1.0, 1.8)
    streak(np.linspace(np.array((-24, 6, -9)) + way * 38, np.array((-24, 6, -9)) + way * 50, 12), 0.6, 0.5, 0.2)
    w.lights((0, 0, 0), 70, 1.4)
    s.straight_view(92, (0, 0, -1), 12)


def basic_2h_crossbow():
    """The heavy crossbow from the front and below, a long bolt laid in it."""
    way = unit((0.40, -0.90, 0.06))
    w.put_crossbow(aimed(way), (-10, 20, -8), 0.86, heavy=True, bright=1.6)
    w.lights((0, 0, 0), 85, 1.45)
    s.straight_view(104, (2, 0, -3), 20)


PICTURES = {k.__name__: k for k in (phalanx_stance, impaler, iron_fortress, cavalry_charge, ballista, smoke_bomb, gut_wire, death_by_a_thousand_cuts, vanishing_trap, proximity_mine, entangle, flaying_lash, whirlwind_of_steel, whip_swing, snare_line,
                                    suppressing_fire, armor_piercing_bolt, artillery_barrage, grapple, bolt_turret, fortify, siege_bolt, artillery_strike, recoil_dash, bolt_trap, iron_skin, haymaker, unchained_fury, bull_rush, bolas, blood_and_iron,
                                    basic_crossbow, basic_2h_crossbow)}
