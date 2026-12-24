"""The pictures of the skill bar for War's Sword, Greatsword, Shield, Axe, Greataxe and Warhammer. `skillpic_scenes.py` renders them;
`skillpic_iron.py` has what they are put together from.
"""

from __future__ import annotations

import numpy as np
import skillpic_grave as g
import skillpic_iron as w
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Ball, Cone, Field, Tube, _rotation, noise, tube_mesh
from skillpic_demonic import drops, frame, kit, only_near, person, weapon
from skillpic_demonic_b import blade, chain
from skillpic_shapes import Box
from skillpic_void import body_points

EDGE = (0.80, 0.79, 0.77)


def sword_at(fields, turn, place, big=1.0, bright=2.4):
    blade(fields, turn, place, big, bright=bright, edge=EDGE)


def iron_weapon(fields, turn, place, big=1.0, bright=2.4):
    weapon(fields, turn, place, big, bright=bright, edge=EDGE)


def streak(points, wide, much=0.9, back=0.35):
    """The path of a blade: steel grey, thin at its beginning, torn into unequal pieces."""
    points = np.asarray(points, float)
    q = np.linspace(0, 1, 260)
    points = np.stack([np.interp(q, np.linspace(0, 1, len(points)), points[:, k]) for k in range(3)], 1)
    seed = int(abs(points[0]).sum() * 97) % 1000
    along = np.stack((q * 100, 0 * q, 0 * q), 1)
    torn = np.clip(0.42 + 1.25 * noise(along, 9, seed) + 0.5 * noise(along, 2.5, seed + 1), 0.03, 1.25)
    points = points + (0.5 * noise(along, 14, seed + 2))[:, None] * (0.4, 0.4, 1)
    s.fuel_tube(points, 0.72 * float(wide) * torn * np.interp(q, (0, 0.8, 1), (0.05, 1, 0.5)), line=much, back=back)


def moved(things, matrix):
    for thing in things:
        thing.matrix_world = matrix @ thing.matrix_world
    kit.bpy.context.view_layer.update()


# the sword ------------------------------------------------------------------------------------------------------------------------------------


def combat_stance():
    """A small round iron shield on the fist, blue-grey cloth trailing from it, a sword laid over its rim; sparks jump from it."""
    turn = _rotation((4, 0, 22))
    s.solid("shield", w.small_shield(), w.steel(1.25, 0.9), (0.07, 2), turn * 1.55, (-5, 0, -3))
    way = np.array((0.80, 0.10, 0.60))
    place = np.array((-41.0, -15, -36))
    sword_at(shapes.sword(), frame(way, (0.55, -0.35, -0.70)), place, 1.0)
    rng = np.random.default_rng(3)
    for k in range(4):
        w.streamer(((-14 + 4 * k, 9, -20 - k), (-2 + 7 * k, 12, -33 - 2 * k), (18 + 6 * k, 14, -34 + 2 * k), (36 + 5 * k, 15, -43 + 5 * k)), (6, 8, 7), k, 0.5)
    foot = np.array((15.0, -16, 11))
    w.spark_fan(rng, foot, w.fan(rng, 24, -20, 130), rng.uniform(5, 17, 24), 0.28)
    w.flash(foot + (0, -5, 0), 1.5e3, 2)
    w.lights((0, 0, 0), 65, 1.2)
    s.straight_view(84, (2, 0, -2))


def rending_strike():
    """A sword goes right through a body, its point out behind; plates break loose and hang in the air."""
    w.enemy("pierced", _rotation((0, 0, 30)), (0, 0, -84), 1.12, 1.6)
    way = np.array((0.88, -0.26, 0.24))
    way /= np.linalg.norm(way)
    sword_at(shapes.sword(), frame(way, (0.2, -0.3, -0.9)), np.array((-4.0, -8, 4)) - way * 47, 1.0, 2.8)
    rng = np.random.default_rng(6)
    spots = [(-14, -26, 27), (9, -28, 30), (24, -24, 12), (-22, -27, 3), (14, -27, -16), (-9, -28, -22)]
    w.put_plates(rng, spots, [_rotation((rng.uniform(-30, 30), rng.uniform(-60, 60), rng.uniform(-35, 35))) for _ in spots], rng.uniform(0.55, 0.85, 6), 1.5)
    hit = np.array((14.0, -22, 9))
    way_ = w.fan(rng, 9, -110, -40, 0)
    drops(rng, hit + (10, 0, 0), way_, rng.uniform(0.8, 1.7, 9), rng.uniform(6, 26, 9), w.blood())
    w.lights((0, 0, 0), 80, 1.25)
    s.straight_view(98, (3, 0, 2))


def bladestorm():
    """Torn streaks of steel run round a person, one at the knees and one at the shoulders."""
    things, grips = person("strikes", _rotation((0, 0, -20)))
    sword_at(shapes.sword(), grips["r"][0], grips["r"][1], 1.0, 3.0)
    rng = np.random.default_rng(5)
    for high, reach, lean, start in ((46, 92, 7, 200), (78, 84, -5, 40), (116, 96, -9, 190), (134, 80, 6, 30)):
        for k in range(4):
            a = np.radians(start + 285 * np.linspace(0, 1, 100))
            r = reach - 5.5 * k
            p = np.stack((r * np.cos(a), r * 0.95 * np.sin(a), high + np.tan(np.radians(lean)) * r * np.cos(a) + 1.8 * k + 0 * a), 1)
            streak(p, (1.5 - 0.28 * k), 0.75 - 0.14 * k, 0.30)
    w.ring_of_dust((0, 0, 6), 78, 8, 0.55, 0.30)
    w.floor((0, 0), (140, 100), step=0.8)
    spots = [(-68, -50, 60), (70, -44, 96), (52, -66, 40), (-58, -62, 118), (-78, -20, 90)]
    w.put_plates(rng, spots, [_rotation(rng.uniform(-60, 60, 3)) for _ in spots], rng.uniform(0.6, 0.9, 5), 1.5)
    w.lights((0, 0, 90), 130, 1.35)
    s.straight_view(212, (0, 0, 88), 13)


def lunge():
    """One huge low stride, the sword arm locked; the point stops dead in an enemy, a narrow trail of dust hangs behind."""
    things, grips = person("low", _rotation((0, 0, 78)), (-16, 0, 0))
    way = np.array((0.99, -0.10, 0.05))
    at = grips["r"][1]
    sword_at(shapes.sword(), frame(way, (0.1, -0.35, -0.93)), at, 1.0, 3.0)
    tip = at + way * 90
    w.enemy("bound", _rotation((0, 0, -50)), (tip[0] + 6, 6, 0), 0.95, 1.6)
    for z, wide in ((28, 5.5), (62, 4.5), (92, 3.5)):
        t = np.linspace(0, 1, 50)
        w.dust(np.stack((-34 - 90 * t, 10 + 0 * t, z + 2 * np.sin(6 * t)), 1), wide * np.interp(t, (0, 0.3, 1), (0.5, 1, 0.4)), 0.75)
    w.flash(tip + (-8, -14, 4), 3e3, 3)
    w.floor((0, 0), (170, 110), step=0.9)
    w.lights((0, 0, 70), 130, 1.5)
    s.straight_view(204, (6, 0, 74), 5)


def leg(turn=None, place=(0, 0, 0), big=1.0):
    """A thick leg from the hip to the foot, 90 cm tall, of anybody."""
    turn = (np.eye(3) if turn is None else turn) * big
    f = Field((-20, -28, 38), (20, 18, 98), 0.6)
    f.add(Cone((0, 0, 92), (0, -4, 50), 12.5, 8.6), 0.2)
    f.add(Cone((0, -4, 50), (0, 3, 12), 8.4, 5.2), 2)
    f.add(Ball((0, 4, 34), (7.6, 7.4, 13)), 3)
    f.add(Ball((0, -8, 50), (6.6, 5.4, 7.4)), 2)
    f.add(Cone((0, 2, 7), (0, -20, 4), 6.0, 4.4), 3)
    s.solid("trousers", f, s.cloth((0.040, 0.034, 0.028), (0.15, 0.13, 0.105), 0.5), (0.9, 5), turn, place)
    boot = Field((-18, -30, -3), (18, 18, 52), 0.5)
    boot.add(Cone((0, -2, 48), (0, 3, 12), 9.6, 6.6), 0.2)
    boot.add(Ball((0, 5, 32), (8.0, 8.0, 13)), 3)
    boot.add(Cone((0, 2, 6.5), (0, -20, 4.5), 7.0, 5.2), 3)
    boot.add(Box((0, -8, -0.4), (6.6, 17, 1.6), 1.0), 0.4)
    s.solid("boot", boot, w.leather(), (0.35, 5), turn, place)
    a = np.linspace(0, 2 * np.pi, 40)
    for z, y, r in ((46, -2, 10.0), (30, 1.5, 10.4), (14, 2.5, 7.4)):
        strap = Field((-14, -16, z - 4), (14, 18, z + 4), 0.35)
        for off in (-1.2, 0, 1.2):
            strap.add(Tube(np.stack((r * np.cos(a), y + r * 1.04 * np.sin(a), z + off + 0 * a), 1), 0.75), 0.6)
        s.solid("strap", strap, w.steel(1.1), (0.10, 2), turn, place)


def skirmish():
    """A short sword sticks slanting through a thigh; the foot has dragged a groove, earth clings to it up to the knee."""
    leg(_rotation((0, 6, 38)), (4, 0, 0))
    way = np.array((0.74, 0.36, -0.57))
    way /= np.linalg.norm(way)
    hit = np.array((9.0, -2, 72))
    sword_at(shapes.sword(), frame(way, (0.6, -0.2, 0.7)), hit - way * 34, 0.80, 2.8)
    rng = np.random.default_rng(3)
    a, z = rng.uniform(0, 2 * np.pi, 70), rng.uniform(3, 47, 70)
    r = 8.5 + 3.5 * (1 - z / 50)
    w.clods(rng, np.stack((3 + r * np.cos(a), -3 + r * np.sin(a), z), 1), rng.uniform(2.2, 5.5, 70), 1.7)

    def groove(x, y):
        off = np.abs(y - 10 - 0.42 * x)
        return np.where(x > -2, -7 * np.exp(-((off / 7) ** 2)) + 4.4 * np.exp(-(((off - 12) / 5) ** 2)), 0) * np.clip((x + 2) / 8, 0, 1)
    w.ground((0, 0), (80, 60), extra=groove)
    drops(rng, hit + (0, -10, -5), w.fan(rng, 9, -100, -70, -0.1), rng.uniform(1.0, 1.8, 9), rng.uniform(4, 42, 9), w.blood())
    w.lights((0, 0, 45), 85, 1.3)
    s.straight_view(106, (0, 0, 45), 9)


# the greatsword -------------------------------------------------------------------------------------------------------------------------------


def war_shout():
    """A greatsword is held up turned over, its hilt on top; a torn blue-grey banner has dropped open from it."""
    way = np.array((-0.10, 0.0, -1.0))
    turn = frame(way, (0.98, -0.2, 0))
    place = np.array((-6.0, 0, 34))
    sword_at(shapes.greatsword(), turn, place, 0.92, 2.6)
    # THE BANNER hangs from the guard, wide and torn, and flies to the right.
    c, _ = kit.quads_of(shapes.greatsword()[0])
    rows, cols = 50, 46
    t, u = np.meshgrid(np.linspace(0, 1, rows), np.linspace(0, 1, cols), indexing="ij")
    x = -24 + 52 * u + 13 * t * u + 4 * np.sin(5 * t + 1)
    z = 11 - 62 * t - 5 * np.sin(np.pi * u) * (1 - t) + 3 * np.sin(6 * u + 4 * t)
    y = -4.5 - 5.5 * np.sin(9 * u + 2.5 * t) * (0.35 + 0.65 * t)
    g.sheet(np.stack((x, y, z), -1), w.banner(1.35), 0.6, 0.55, 7)
    del c
    t = np.linspace(0, 1, 30)
    g.rope(np.stack((-26 + 56 * t, -3 + 0 * t, 13 - 4 * np.sin(np.pi * t)), 1), 0.9, w.rope_stuff())
    w.ring_of_dust((0, 0, -53), 50, 6, 0.85, 0.45, 0.6)
    w.lights((0, 0, 0), 85, 1.3)
    s.straight_view(116, (3, 0, 0), 5)


def executioners_arc():
    """One rough sweep of steel goes half round at the height of a neck; the greatsword ends it."""
    a = np.radians(np.linspace(205, 372, 110))
    for k in range(8):
        r = 62 - 3.3 * k
        p = np.stack((r * np.cos(a), r * 0.95 * np.sin(a), 0.20 * r * np.cos(a) + 0.7 * k - 4), 1)
        p = p + (0.9 * noise(p * (1, 1, 0.2), 7, k))[:, None] * (0, 0, 1)
        streak(p, 1.35 - 0.10 * k, 0.75 - 0.075 * k, 0.40)
    end = np.array((62 * np.cos(a[-1]), 59 * np.sin(a[-1]), 0.20 * 62 * np.cos(a[-1]) - 4))
    way = end / np.linalg.norm(end)
    way = np.array((np.cos(a[-1]), np.sin(a[-1]), 0.18))
    sword_at(shapes.greatsword(), frame(way, (0.2, -0.95, 0.15)), end - way * 118, 0.92, 2.8)
    for x, y, turn, big in ((-36, 26, 40, 0.62), (4, 40, 0, 0.62), (44, 34, -30, 0.62)):
        w.enemy("pierced", _rotation((0, 0, turn)), (x, y, -58), big, 1.7)
    w.lights((0, 0, 0), 95, 1.35)
    s.straight_view(134, (-2, 0, -3), 24)


def warlords_decree():
    """The point has ripped a ring into the floor round someone with a great sword; its broken rim and its dust go outward."""
    def ripped(x, y):
        r = np.hypot(x, y) + 2.6 * noise(np.stack((x, y, 0 * x), -1), 9, 3)
        return -13 * np.exp(-(((r - 62) / 5.0) ** 2)) + 6 * np.exp(-(((r - 73) / 5.5) ** 2)) + 2.5 * np.exp(-(((r - 53) / 4) ** 2))
    w.floor((0, 0), (170, 160), extra=ripped, step=0.7, cell=15)
    things, grips = person("turns", _rotation((0, 0, 20)))
    moved(things, kit.Matrix.Scale(0.86, 4))
    way = np.array((0.74, -0.62, -0.25))
    sword_at(shapes.greatsword(), frame(way, (0.6, 0.7, 0.2)), grips["r"][1] * 0.86, 0.86, 3.0)
    rng = np.random.default_rng(8)
    # THE RIM: pieces of the floor thrown up all round, the largest next to the groove, smaller and higher farther out.
    many = 420
    a, q = rng.uniform(0, 2 * np.pi, many), rng.uniform(0, 1, many) ** 1.6
    r = 68 + 38 * q
    w.chips(rng, np.stack((r * np.cos(a), r * np.sin(a), 4 + rng.uniform(0, 1, many) * (8 + 20 * q)), 1), rng.uniform(1.2, 6.5, many) * (1.1 - 0.75 * q), w.stone(1.5))
    for r, much in ((84, 1.0), (98, 0.8), (112, 0.45)):
        a = np.linspace(0, 2 * np.pi, 120)
        p = np.stack((r * np.cos(a), r * np.sin(a), 10 + 0 * a), 1)
        s.fuel_tube(p, 6.5 * (1 + 0.6 * noise(p, 14, 2)), front=much, back=0.5 * much)
    w.lights((0, 0, 0), 175, 1.7, 0.4)
    s.straight_view(262, (0, -6, 34), 40)


def broken_slab(rng, half, turn, place, material):
    """A thick piece of the floor, its rim broken all round; for the large ones, where the plain hull of a few points looks like a board."""
    f = Field((-half[0] - 2, -half[1] - 2, -half[2] - 2), (half[0] + 2, half[1] + 2, half[2] + 2), 0.6)
    f.add(Box((0, 0, 0), half, 1.2), 0.05)
    for k in range(34):
        a = 2 * np.pi * k / 34 + rng.uniform(-0.1, 0.1)
        way = np.array((np.cos(a), np.sin(a)))
        rim = way / np.max(np.abs(way))
        r = rng.uniform(5, 15)
        f.cut(Ball((*(rim * np.array(half[:2]) + way * r * rng.uniform(0.25, 0.75)), rng.uniform(-half[2], half[2])), (r, r, r * rng.uniform(0.7, 1.6))), 0.8)
    s.solid("slab", f, material, (1.1, 6), turn, place)


def leaping_cleave():
    """The blade has split the floor: two slabs, tall as a man, stand tipped up left and right of it."""
    rng = np.random.default_rng(4)
    sword_at(shapes.greatsword(), frame((0.02, 0.10, -1), (0.35, -0.95, 0)), (0, -6, 110), 0.95, 2.8)
    for side in (-1, 1):
        turn = _rotation((0, 0, side * -14)) @ _rotation((0, side * 62, 0)) @ _rotation((0, 0, 90))
        broken_slab(rng, (31, 49, 8), turn, np.array((side * 40.0, 8, 31)), w.stone(1.4))
    for _ in range(26):
        side = rng.choice((-1, 1))
        corners, faces = s.rock(rng, rng.uniform(2, 8))
        thing = kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + (side * rng.uniform(8, 88), rng.uniform(-44, 22), rng.uniform(1, 50) * rng.random()), faces, smooth=False)
        thing.data.materials.append(w.stone(1.2))
    w.floor((0, 0), (140, 90), step=0.9, extra=lambda x, y: -24 * np.exp(-((x / (9 + 0.05 * np.abs(y))) ** 2)))
    t = np.linspace(-1, 1, 50)
    w.dust(np.stack((94 * t, 40 + 0 * t, 14 + 0 * t), 1), 14, 0.7)
    w.dust(np.stack((80 * t, -48 + 0 * t, 2 + 0 * t), 1), 7, 0.0, 0.45)
    w.lights((0, 0, 50), 120, 1.35)
    s.straight_view(160, (0, 0, 52), 10)


def sundering_throw():
    """The greatsword stands slanting in the rut it has ripped, iron splinters all round it, a chain on its hilt."""
    way = np.array((0.42, 0.18, -0.89))
    way /= np.linalg.norm(way)
    foot = np.array((8.0, 0, 0))
    turn = frame(way, (0.85, -0.45, 0.3))
    place = foot - way * 112
    sword_at(shapes.greatsword(), turn, place, 0.95, 2.7)
    top = place - way * 26
    t = np.linspace(0, 1, 40)[:, None]
    end = np.array((-104.0, -44, 72))
    chain(top + (end - top) * t - np.array((0, 0, 13.0)) * np.sin(np.pi * t), 1.9, w.steel(1.3))
    rng = np.random.default_rng(7)

    def rut(x, y):
        off = np.abs(y + 0.05 * x)
        return np.where(x < 10, -9 * np.exp(-((off / 6) ** 2)) + 5.5 * np.exp(-(((off - 11) / 5) ** 2)), 0) * np.clip((14 - x) / 8, 0, 1)
    w.ground((0, 0), (125, 85), extra=rut)
    a, r = rng.uniform(0, 2 * np.pi, 95), rng.uniform(13, 72, 95)
    iron = w.steel(1.6)
    for k in range(95):
        corners, faces = s.hull(shapes.spike(rng, rng.uniform(5, 15), rng.uniform(0.8, 1.9)), 0.05, 1)
        out = np.array((np.cos(a[k]) * 0.75, np.sin(a[k]) * 0.75, rng.uniform(0.5, 1.3)))
        kit.new_mesh("splinter", corners @ frame(out, (0.3, 0.8, 0.2)).T + (foot[0] + r[k] * np.cos(a[k]), 0.8 * r[k] * np.sin(a[k]), 0), faces, smooth=False).data.materials.append(iron)
    w.lights((0, 0, 45), 120, 1.35)
    s.straight_view(156, (-6, 0, 49), 16)


# the shield -----------------------------------------------------------------------------------------------------------------------------------


def shield_bash():
    """The iron shield has slammed up under a chin; the head snaps back."""
    w.enemy("stands", _rotation((0, 0, -56)) @ _rotation((-30, 0, 0)), (-13, 6, -62), 0.95, 1.8)
    turn = _rotation((0, 0, -34)) @ _rotation((-16, 27, 0))
    w.put_shield(turn, (-20, -13, -16), 0.88, 3, 1.35)
    hit = np.array((4.0, -20, 21))
    w.flash(hit + (0, -8, 3), 2.6e3, 3)
    w.dust(np.array(((-2, 12, 18), (4, 14, 26), (12, 14, 34.0))), (6, 9, 6), 0.7)
    w.lights((0, 0, 0), 85, 1.3)
    s.straight_view(110, (0, 0, -1))


def shield_charge():
    """The shield's edge shoves a heap of earth and stones along; someone runs bent behind it."""
    things, _ = person("low", _rotation((0, 0, 58)), (-40, 14, 0))
    w.put_shield(_rotation((0, 0, 52)) @ _rotation((-12, 0, 0)), (6, -6, 48), 1.05, 2, 1.35)
    rng = np.random.default_rng(5)
    many = 150
    a = rng.uniform(-1.35, 1.35, many)
    r = np.abs(rng.normal(0, 1, many)) * 19
    at = np.stack((27 + 0.55 * r * np.cos(a) + rng.uniform(-4, 10, many), -16 + 30 * np.sin(a) * rng.random(many) ** 0.6, np.clip(26 - 0.75 * r + rng.uniform(-8, 12, many), 1, 60)), 1)
    w.clods(rng, at, rng.uniform(2.0, 8.5, many), 1.7)
    for _ in range(26):
        corners, faces = s.rock(rng, rng.uniform(2, 6))
        spot = (rng.uniform(22, 74), rng.uniform(-44, 12), rng.uniform(6, 66))
        kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + spot, faces, smooth=False).data.materials.append(w.stone(1.3))

    def furrow(x, y):
        off = np.abs(y + 6)
        return np.where(x < 14, -6 * np.exp(-((off / 20) ** 4)) + 4 * np.exp(-(((off - 27) / 5) ** 2)), 0) + 16 * np.exp(-(((x - 30) / 14) ** 2) - ((y + 8) / 30) ** 2)
    w.ground((0, 0), (130, 80), extra=furrow)
    for z, wide in ((12, 11), (40, 8)):
        t = np.linspace(0, 1, 40)
        w.dust(np.stack((14 - 118 * t, 34 + 0 * t, z + 6 * t), 1), wide, 0.65)
    w.lights((0, 0, 50), 110, 1.4)
    s.straight_view(148, (-2, 0, 50), 7)


def shield_wall():
    """Oak boards have folded out on both sides of a planted iron shield; bolts stick in the wood."""
    rng = np.random.default_rng(4)
    wood, iron = w.oak(1.35), w.steel(1.2)
    for side in (-1, 1):
        for k in range(5):
            f = Field((-9, -4, -50), (9, 4, 50), 0.6)
            high = 43 + rng.uniform(-3.5, 3.5)
            f.add(Box((0, 0, 0), (7.9, 1.9, high), 0.7), 0.05)
            for _ in range(3):
                f.cut(Ball((rng.uniform(-8, 8), -2.6, rng.uniform(-40, 40)), (0.4, 1.1, rng.uniform(8, 20))), 0.1)
            s.solid("board", f, wood, (0.22, 2), _rotation((0, 0, side * 8)), (side * (34 + 16.2 * k), 6 + 2.4 * k * 0.9, 46))
        for z in (18, 74):
            f = Field((-44, -3, -4), (44, 3, 4), 0.5)
            f.add(Box((0, 0, 0), (41, 1.1, 3.0), 0.5), 0.05)
            for x in np.linspace(-36, 36, 9):
                f.add(Ball((x, -1.2, 0), (1.5, 1.1, 1.5)), 0.2)
            s.solid("band", f, iron, (0.10, 2), _rotation((0, 0, side * 8)), (side * 66, 7.0, z))
    w.put_shield(np.eye(3), (0, -7, 45), 1.0, 2, 1.35)
    for x, z in ((-82, 58), (-60, 30), (-44, 66), (50, 52), (72, 74), (88, 34), (64, 20)):
        way = np.array((rng.uniform(-0.3, 0.3), 1.0, rng.uniform(-0.35, 0.05)))
        w.put_bolt(np.array((x, 7.0, z)), way, 34, 1.0, 1.0, 1.4, wood=True)
    w.streamer(((-28, 2, 92), (-34, -5, 80), (-30, -8, 62), (-36, -7, 47.0)), (9, 11, 9), 3)
    w.streamer(((31, 2, 90), (36, -5, 79), (32, -7, 65.0)), (8, 9, 7), 5)
    w.ground((0, 0), (165, 120))
    w.lights((0, 0, 45), 130, 1.35)
    s.straight_view(186, (0, 0, 47), 7)


def braced_guard():
    """An iron shield full of deep dents; someone stands crouched behind it."""
    things, _ = person("low", _rotation((0, 0, 4)), (3, 34, -108))
    w.put_shield(_rotation((-4, 5, -8)), (0, 0, -8), 1.12, 9, 1.4)
    rng = np.random.default_rng(3)
    hit = np.array((14.0, -14, 13))
    w.flash(hit + (0, -10, 3), 2.6e3, 3)
    spots = np.stack((rng.uniform(-46, 48, 14), rng.uniform(-30, -16, 14), rng.uniform(-30, 44, 14)), 1)
    w.chips(rng, spots, rng.uniform(1.0, 2.6, 14))
    w.dust(np.array(((-40, 20, -46), (0, 20, -50), (40, 20, -46.0))), (9, 11, 9), 0.7)
    w.lights((0, 0, 0), 85, 1.35)
    s.straight_view(118, (0, 0, 2))


def fortress():
    """Dented iron shields stand rim over rim in a ring; someone stands in the middle."""
    person("stands", _rotation((0, 0, -10)))
    uneven = np.random.default_rng(11)
    for k in range(9):
        # NO TWO STAND ALIKE, or the ring looks like a tub.
        a = 2 * np.pi * (k + 0.5 + uneven.uniform(-0.12, 0.12)) / 9 - np.pi / 2
        out = np.array((np.cos(a), np.sin(a), 0))
        w.put_shield(_rotation((0, 0, np.degrees(a) + 90)) @ _rotation((uneven.uniform(-22, -8), uneven.uniform(-15, 15), 0)), out * (78 + 16 * (k % 2)) + (0, 0, 33 + uneven.uniform(-7, 9)), 1.04, 4, 1.15 + 0.15 * (k % 2))
    rng = np.random.default_rng(2)
    for foot in ((-46, -70, 70), (40, -74, 58)):
        # BLOCKED BLOWS fly back as iron scraps.
        w.chips(rng, np.array(foot) + w.fan(rng, 16, 10, 170) * rng.uniform(4, 34, 16)[:, None], rng.uniform(1.0, 3.6, 16))
    # THEY SLAMMED into the floor: earth stands up along their feet.
    b = rng.uniform(0, 2 * np.pi, 260)
    r = rng.uniform(88, 108, 260)
    w.clods(rng, np.stack((r * np.cos(b), r * np.sin(b), rng.uniform(1, 9, 260)), 1), rng.uniform(1.6, 6.0, 260))
    w.ground((0, 0), (190, 160), step=0.9, extra=lambda x, y: 6 * np.exp(-(((np.hypot(x, y) - 94) / 9) ** 2)))
    w.ring_of_dust((0, 0, 6), 108, 9, 0.6, 0.4)
    w.lights((0, 0, 70), 155, 1.4)
    s.straight_view(236, (0, 0, 80), 21)


# the axe --------------------------------------------------------------------------------------------------------------------------------------


def battle_rage():
    """A torn blue-grey strip has snapped tight round the arm that holds the axe up."""
    things, grips = person("raises", _rotation((0, 0, 12)))
    turn, at = grips["r"]
    only_near(things, at, 24)
    way = np.array((0.30, -0.25, 0.92))
    iron_weapon(shapes.axe(), frame(way, (0.95, -0.1, -0.3)), at - way / np.linalg.norm(way) * 4, 1.0, 2.8)
    # WHERE THE ARM RUNS: from the fist toward the elbow, read off the body itself.
    c = body_points([k for k in things if not k.hide_render])
    low = c[np.linalg.norm(c - at, axis=1) < 34]
    line = []
    for r in np.linspace(6, 27, 26):
        near = low[np.abs(np.linalg.norm(low - at, axis=1) - r) < 1.6]
        near = near[near[:, 2] < at[2] + 1]
        line.append((near.mean(0), np.quantile(np.linalg.norm(near - near.mean(0), axis=1), 0.7)))
    mid, thick = np.array([k[0] for k in line]), np.array([k[1] for k in line])
    a = np.linspace(0, 1, 170)
    pos = np.stack([np.interp(a, np.linspace(0, 1, 26), mid[:, k]) for k in range(3)], 1)
    axis = (mid[-1] - mid[0]) / np.linalg.norm(mid[-1] - mid[0])
    one = np.cross(axis, (0, 1.0, 0.1))
    one /= np.linalg.norm(one)
    two = np.cross(axis, one)
    b = 2 * np.pi * 4.3 * a
    r = np.interp(a, np.linspace(0, 1, 26), thick) + 1.9
    ring = pos + r[:, None] * (np.cos(b)[:, None] * one + np.sin(b)[:, None] * two)
    u = np.linspace(-0.5, 0.5, 7)
    net = np.stack([ring + axis * (k * 5.2) for k in u], 1)
    g.sheet(net, w.banner(1.45), 0.5, 0, 2)
    end = ring[-1]
    w.streamer((end, end + (9, -6, -4), end + (20, -7, 2), end + (34, -5, -7)), (5, 7, 6), 4, 0.5)
    end = ring[0]
    w.streamer((end, end + (-9, -5, -2), end + (-19, -7, 4), end + (-30, -4, -3)), (5, 6, 5), 6, 0.5)
    w.lights(at, 60, 1.35)
    s.straight_view(80, at + (3, 0, 7))


def cleaving_blow():
    """An enemy's plated back: the axe has hooked the largest plate and tears it half off."""
    c = body_points(w.enemy("stands", _rotation((0, 0, 172)), (-8, 0, -92), 1.18, 2.1))

    def front(x, z):
        return c[np.hypot(c[:, 0] - x, c[:, 2] - z) < 6][:, 1].min()
    rng = np.random.default_rng(3)
    for (x, z), turn, size in (((-24, 21), (12, 6, -20), 1.35), ((-19, -4), (-4, -5, -14), 1.30), ((1, -20), (-12, 3, 0), 1.20)):
        s.solid("plate", w.loose_plate(int(size * 10)), w.steel(1.25), (0.10, 2.4), _rotation(turn) * size, (x, front(x, z) - 1.5, z))
    y = front(8, 8)
    s.solid("torn", w.loose_plate(12), w.steel(1.6), (0.12, 2.4), _rotation((10, 24, 42)) * 2.0, (17, y - 14, 11))
    way = np.array((-0.55, -0.30, 0.78))
    iron_weapon(shapes.axe(), frame(way, (-0.72, 0.35, -0.55)), np.array((52.0, y - 17, -30)), 1.05, 2.8)
    a = np.linspace(0, 1, 20)
    cut = np.stack((-3 + 4 * np.sin(4 * a), 0 * a, 24 - 40 * a), 1)
    cut[:, 1] = [front(x, z) - 0.5 for x, _, z in cut]
    k, fc, _ = tube_mesh(cut, 1.5 * np.sin(np.pi * a) + 0.2, 10)
    kit.new_mesh("cut", k, fc).data.materials.append(w.blood())
    drops(rng, cut[-3] - (0, 3, 0), w.fan(rng, 7, -100, -70, 0), rng.uniform(0.8, 1.5, 7), rng.uniform(4, 24, 7), w.blood())
    w.lights((0, 0, 0), 85, 1.6)
    s.straight_view(112, (4, 0, -2))


def helmet():
    """A closed iron helmet, 30 cm tall, its face to -y."""
    f = Field((-15, -17, -18), (15, 17, 18), 0.32)
    f.add(Ball((0, 0, 3), (11.8, 14.0, 13.2)), 0.1)
    f.add(Cone((0, 0, 1), (0, 0.5, -14), 11.2, 9.6), 2)
    f.add(Cone((0, -11.5, 4), (0, -12.2, -11), 2.6, 3.6), 3.0)
    f.add(Tube(np.stack((0 * np.linspace(0, 1, 24), -14.6 * np.cos(np.linspace(0.3, 2.7, 24)), 3 + 13.8 * np.sin(np.linspace(0.3, 2.7, 24))), 1), 0.95), 0.5)
    for side in (-1, 1):
        f.cut(Box((side * 5.0, -13, 3.6), (4.0, 5.0, 0.85), 0.3, (0, side * 6, side * 12)), 0.2)
        for k in range(3):
            f.cut(Cone((side * (3.0 + 1.6 * k), -20, -5 - 1.4 * k), (side * (2.6 + 1.4 * k), -6, -5 - 1.4 * k), 0.55, 0.55), 0.1)
    f.cut(Cone((0, 0, -30), (0, 0, -6), 8.6, 8.8), 0.4)
    a = np.linspace(0, 2 * np.pi, 40)
    f.add(Tube(np.stack((9.8 * np.cos(a), 0.4 + 10.4 * np.sin(a), -14 + 0 * a), 1), 0.95), 0.4)
    return f


def skull_splitter():
    """An axe has gone deep into an iron helmet from above; armour scraps and dark blood fly."""
    f = helmet()
    f.cut(Box((1.0, -1, 13), (11, 1.3, 7.5), 0.2, (0, 6, 0)), 0.4)
    s.solid("helmet", f, w.steel(1.3, 0.9), (0.12, 2.4), _rotation((14, 9, 20)) * 1.65, (0, 0, -13))
    b = Field((-56, -16, -62), (56, 26, -14), 0.8)
    b.add(Cone((0, 6, -52), (0, 4, -22), 19, 12), 0.2)
    for side in (-1, 1):
        b.add(Cone((side * 6, 5, -36), (side * 46, 6, -56), 10, 12), 8)
    s.solid("shoulders", b, w.hide(1.1), (0.7, 6), _rotation((8, 5, 0)), (-1, 3, 0))
    way = np.array((-0.80, 0.18, -0.48))
    way /= np.linalg.norm(way)
    turn = frame(way, (0, 0, -1))
    hit = np.array((1.0, -5, 3))
    iron_weapon(shapes.axe(), turn, hit - turn @ np.array((18.0, 0, 42.5)) * 1.15, 1.15, 2.8)
    rng = np.random.default_rng(6)
    out = w.fan(rng, 15, 15, 165)
    w.chips(rng, hit + out * rng.uniform(18, 44, 15)[:, None], rng.uniform(1.2, 3.2, 15))
    drops(rng, hit, w.fan(rng, 26, 10, 170), rng.uniform(0.7, 2.0, 26), rng.uniform(12, 42, 26), w.blood())
    w.lights((0, 0, 0), 80, 1.3)
    s.straight_view(102, (4, 0, 1))


def headlong_charge():
    """The axe ploughs a deep furrow beside running boots; gravel sprays higher and higher."""
    things, grips = person("runs", _rotation((0, 0, 64)), (-14, 26, 0))
    only_near(things, np.array((-6.0, 20, 20)), 52)
    way = np.array((0.52, -0.20, -0.83))
    way /= np.linalg.norm(way)
    turn = frame(way, (0.82, 0.10, 0.52))
    place = np.array((-20.0, -20, 47))
    iron_weapon(shapes.axe(), turn, place, 1.15, 2.8)
    foot = place + way * 52
    rng = np.random.default_rng(4)

    def furrow(x, y):
        off = np.abs(y - foot[1] - 0.10 * (x - foot[0]))
        return np.where(x < foot[0] + 8, -9 * np.exp(-((off / 5.5) ** 2)) + 6 * np.exp(-(((off - 11) / 5) ** 2)), 0)
    w.ground((0, 0), (100, 75), extra=furrow)
    many = 420
    t = rng.uniform(0, 1, many)
    a = np.radians(np.clip(rng.normal(128, 17, many), 80, 175))
    far = 62 * t ** 0.8
    at = np.stack((foot[0] + 4 + far * np.cos(a), foot[1] + rng.normal(0, 4 + 10 * t, many), 3 + far * np.sin(a) * 1.05), 1)
    w.clods(rng, at[:210], rng.uniform(0.7, 3.0, 210), 1.8)
    s.flakes(at[210:], rng.uniform(0.3, 1.0, many - 210), w.earth(2.1), 3)
    q = np.linspace(0, 1, 40)
    w.dust(np.stack((foot[0] - 8 - 76 * q, foot[1] + 14 + 0 * q, 12 + 26 * q), 1), 8 + 9 * q, 0.75)
    w.lights((0, 0, 35), 90, 1.4)
    s.straight_view(100, (-6, 0, 29), 8)


def thrown_axe():
    """A thrown axe rings off in white sparks and turns sharply to the next enemy; behind it hangs its sharp-cornered path."""
    corner = np.array((-26.0, 20, 22))
    at = np.array((14.0, -10, -8))
    start = np.array((-70.0, 40, -40))
    t = np.linspace(0, 1, 40)
    for a, b, much in ((start, corner, 0.5), (corner, at, 0.8)):
        for off in (-3.0, 0.0, 3.0):
            streak(a + (b - a) * t[:, None] + (0, 0, off), 0.75, much, 0.35)
    # IT TURNS as it flies: three pale rounds of its edge.
    turn = _rotation((0, 0, -18)) @ _rotation((0, 58, 0))
    c, _ = kit.quads_of(shapes.axe()[0])
    middle = np.array((0.0, 0, 30))
    place = at - turn @ middle * 1.05
    iron_weapon(shapes.axe(), turn, place, 1.05, 2.9)
    del c
    for r, much in ((27, 0.55), (23, 0.35)):
        for q in (0, 180):
            a = np.radians(np.linspace(q + 20, q + 145, 50))
            p = at + np.stack((r * np.cos(a), 0 * a, -r * np.sin(a)), 1) @ _rotation((0, 0, -18)).T
            streak(p, 0.9, much, 0.35)
    rng = np.random.default_rng(5)
    w.enemy("pierced", _rotation((0, 0, 20)), corner + (-8, 12, -62), 0.72, 1.7)
    w.spark_fan(rng, corner, w.fan(rng, 10, -70, 130), rng.uniform(3, 11, 10), 0.24)
    w.flash(corner + (0, -8, 0), 2e3, 3)
    w.lights((0, 0, 0), 85, 1.35)
    s.straight_view(106, (-3, 0, -3))


# the greataxe ---------------------------------------------------------------------------------------------------------------------------------


def blood_frenzy():
    """Torn banner strips, soaked dark at their ends, hang from the head of a greataxe."""
    way = np.array((0.10, 0.0, 1.0))
    turn = frame(way, (0.98, -0.18, -0.1))
    place = np.array((-9.0, 0, -76))
    iron_weapon(shapes.greataxe(), turn, place, 1.12, 2.8)
    rng = np.random.default_rng(5)
    clean, soaked = w.banner(1.35), s.cloth((0.030, 0.012, 0.014), (0.130, 0.040, 0.042), 0.35)
    for k, x in enumerate((-27, -20, -13, -6, 2, 8, 15, 21, 27)):
        # NO TWO ALIKE: each has its own width, length and swing, and hangs from its own height.
        top = place + turn @ np.array((x, rng.uniform(1.5, 5), rng.uniform(80, 88) - 0.012 * x * x)) * 1.12
        long, swing, wide = rng.uniform(26, 74), rng.uniform(2, 13), rng.uniform(2.6, 6.6)
        mid = top + (0.35 * swing, -3, -long * 0.5)
        end = mid + (swing, rng.uniform(-6, 3), -long * 0.5)
        w.streamer((top, (top + mid) / 2 + (rng.uniform(-2, 3), -3, 0), mid), (0.6 * wide, wide, wide), k, 0.35, clean, up=(1, rng.uniform(-0.6, 0.6), 0))
        w.streamer((mid + (0, -0.4, 3), (mid + end) / 2 + (rng.uniform(-4, 1), -2, 0), end), (wide, 0.9 * wide, 0.5 * wide), k + 9, 0.85, soaked, up=(1, rng.uniform(-0.6, 0.6), 0))
        drops(rng, end, w.fan(rng, 2, -100, -80, 0), rng.uniform(0.6, 1.2, 2), rng.uniform(4, 14, 2), w.blood())
    w.lights((0, 0, 0), 85, 1.3)
    s.straight_view(106, (0, 0, -4))


def sundering_arc():
    """Three enemies side by side carry the same straight wet cut, all at one height; sparks fly from the last."""
    height, wet = 4.0, w.blood()
    for x, turn in ((-34, 22), (0, 0), (34, -22)):
        things = w.enemy("stands", _rotation((0, 0, turn)), (x, 4, -62), 0.72, 1.9)
        c = body_points(things)
        line = []
        for q in np.linspace(-17, 17, 40):
            near = c[(np.abs(c[:, 0] - x - q) < 1.6) & (np.abs(c[:, 2] - height - 0.09 * (x + q)) < 2.2)]
            if len(near):
                line.append((x + q, near[:, 1].min() - 0.2, height + 0.09 * (x + q)))
        line = np.array(line)
        t = np.linspace(0, 1, len(line))
        cc, f, _ = tube_mesh(line, 1.7 * np.sin(np.pi * np.clip(t * 0.94 + 0.03, 0, 1)) ** 0.6, 12)
        kit.new_mesh("cut", cc, f).data.materials.append(wet)
        rng = np.random.default_rng(int(x) + 60)
        for i in range(4, len(line) - 3, 6):
            q = np.linspace(0, 1, 12)
            long = rng.uniform(5, 15)
            cc, f, _ = tube_mesh(line[i] - np.outer(q, (0, 0.6, long)), np.interp(q, (0, 0.7, 0.92, 1), (0.8, 0.42, 0.85, 0.1)), 9)
            kit.new_mesh("run", cc, f).data.materials.append(wet)
    a = np.linspace(-1, 1, 90)
    for k in range(4):
        p = np.stack((66 * a, -34 - 16 * (1 - a**2) + 0 * a, height + 5.6 * a + 1.3 * (k - 1.5)), 1)
        streak(p, 0.75, 0.42 - 0.07 * k, 0.25)
    rng = np.random.default_rng(5)
    w.spark_fan(rng, (45, -30, 9), w.fan(rng, 26, -35, 60), rng.uniform(8, 24, 26), 0.42)
    w.flash((44, -34, 9), 2.6e3, 3)
    w.lights((0, 0, 0), 95, 1.35)
    s.straight_view(124, (0, 0, 2))


def annihilator():
    """A greataxe has whirled round and round: gravel stands in a ring, and the torn floor is thrown up where it struck last."""
    rng = np.random.default_rng(5)

    def torn(x, y):
        r, a = np.hypot(x, y), np.arctan2(y, x)
        out = 0 * x
        for k in range(3):
            out += -5.5 * np.exp(-(((r - 46 - 10 * k - 2.5 * np.sin(a + k)) / 2.3) ** 2)) + 2.4 * np.exp(-(((r - 50.5 - 10 * k - 2.5 * np.sin(a + k)) / 2.2) ** 2))
        return out
    w.ground((0, 0), (125, 115), extra=torn, step=0.6)
    a = np.radians(np.linspace(-20, 285, 130))
    for k in range(5):
        r = 72 - 6 * k
        streak(np.stack((r * np.cos(a), r * np.sin(a), 20 + 2.6 * k + 5 * np.sin(a)), 1), 1.6 - 0.2 * k, 0.60 - 0.08 * k, 0.35)
    end = a[-1]
    way = np.array((np.cos(end), np.sin(end), -0.10))
    side = np.array((-np.sin(end), np.cos(end), 0.35))
    iron_weapon(shapes.greataxe(), frame(way, side), -way * 12 + (0, 0, 25), 0.95, 2.9)
    foot = way * 74
    for _ in range(44):
        b, r = rng.uniform(0, 2 * np.pi), rng.uniform(3, 24)
        corners, faces = s.rock(rng, rng.uniform(1.8, 7))
        kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + foot + (r * np.cos(b), r * np.sin(b) * 0.7, rng.uniform(4, 52)), faces, smooth=False).data.materials.append(w.stone(1.35))
    b = rng.uniform(0, 2 * np.pi, 170)
    r = rng.uniform(74, 96, 170)
    w.clods(rng, np.stack((r * np.cos(b), r * np.sin(b), rng.uniform(1, 24, 170)), 1), rng.uniform(0.8, 3.0, 170), 1.8)
    w.ring_of_dust((0, 0, 8), 86, 8, 0.6, 0.35)
    w.lights((0, 0, 10), 150, 1.4)
    s.straight_view(204, (0, 0, 10), 34)


def savage_leap():
    """The axe has sunk in to its shaft; stone splinters as long as forearms shoot out flat to all sides."""
    rng = np.random.default_rng(9)
    way = np.array((-0.36, 0.12, -0.93))
    way /= np.linalg.norm(way)
    iron_weapon(shapes.greataxe(), frame(way, (0.90, -0.30, -0.36)), -way * 78, 1.0, 2.8)
    stuff = w.stone(1.45)
    for k in range(30):
        a = 2 * np.pi * (k + rng.uniform(-0.3, 0.3)) / 30
        out = np.array((np.cos(a), np.sin(a), rng.uniform(0.10, 0.46)))
        corners, faces = s.hull(shapes.spike(rng, rng.uniform(17, 33), rng.uniform(2.2, 4.2)), 0.15, 1)
        kit.new_mesh("splinter", corners @ frame(out, (0.2, 0.3, 0.9)).T + out * rng.uniform(26, 48) + (0, 0, 3), faces, smooth=False).data.materials.append(stuff)
    w.floor((0, 0), (115, 100), extra=lambda x, y: -11 * np.exp(-((np.hypot(x, y) / 20) ** 2)) + 4 * np.exp(-(((np.hypot(x, y) - 25) / 6) ** 2)), step=0.7, cell=11, crack=0.8)
    w.ring_of_dust((0, 0, 4), 58, 8, 0.7, 0.4)
    w.lights((0, 0, 25), 110, 1.4)
    s.straight_view(146, (0, 0, 27), 21)


def spinning_axe():
    """The greataxe rolls upright over the floor like a wheel and saws a rut into it."""
    turn = _rotation((0, 0, -28)) @ _rotation((0, 52, 0))
    middle = np.array((6.0, 0, 46))
    place = middle - turn @ np.array((0, 0, 62.0)) * 0.92
    iron_weapon(shapes.greataxe(), turn, place, 0.92, 2.9)
    flat = _rotation((0, 0, -28))
    for r, wide, much in ((50, 1.6, 0.70), (46, 1.2, 0.45), (42, 0.9, 0.30)):
        for q in (0, 180):
            a = np.radians(np.linspace(q - 10, q + 128, 70))
            p = middle + np.stack((r * np.cos(a), 0 * a, -r * np.sin(a)), 1) @ flat.T
            streak(p, wide, much, 0.35)
    along = flat @ np.array((1.0, 0, 0))

    def rut(x, y):
        off = np.abs(x * along[1] - y * along[0] + 2)
        far = x * along[0] + y * along[1]
        return np.where(far < 12, -9 * np.exp(-((off / 4) ** 2)) + 5 * np.exp(-(((off - 8.5) / 4) ** 2)), 0)
    w.ground((0, 0), (110, 85), extra=rut)
    rng = np.random.default_rng(4)
    many = 200
    t, a = rng.uniform(0, 1, many), np.radians(rng.normal(150, 14, many))
    at = np.stack((6 + 62 * t * np.cos(a), rng.normal(6, 5 + 6 * t, many), 2 + 62 * t * np.sin(a)), 1)
    w.clods(rng, at, rng.uniform(0.7, 2.8, many), 1.8)
    q = np.linspace(0, 1, 30)
    w.dust(np.stack((-14 - 66 * q, 24 + 0 * q, 9 + 14 * q), 1), 8 + 7 * q, 0.75)
    w.lights((0, 0, 45), 95, 1.4)
    s.straight_view(122, (0, 0, 43), 10)


# the warhammer --------------------------------------------------------------------------------------------------------------------------------


def warcry():
    """Someone roars with arms thrown wide, one boot on the hammer's head; dust drives outward in rings."""
    things, _ = person("roars", _rotation((0, 0, -6)))
    s.put_hammer(_rotation((0, 0, 24)) @ _rotation((180, 0, 0)), (34, -34, 96), 0.86, bright=2.6)
    for r, wide, much in ((72, 9, 0.85), (100, 9, 0.6)):
        w.ring_of_dust((0, 0, 8), r, wide, much, 0.45)
    a = np.radians(np.linspace(20, 160, 50))
    for k in range(3):
        r = 40 + 17 * k
        w.dust(np.stack((r * np.cos(a), 20 + 0 * a, 150 + 0.8 * r * np.sin(a) - 16), 1), 2.0 + 0.7 * k, 0.55 - 0.12 * k)
    w.streamer(((-52, -8, 138), (-66, -10, 128), (-74, -8, 110), (-90, -6, 104.0)), (9, 11, 9), 3)
    w.ground((0, 0), (145, 110), step=0.8)
    rng = np.random.default_rng(3)
    b, r = rng.uniform(0, 2 * np.pi, 70), rng.uniform(55, 108, 70)
    w.clods(rng, np.stack((r * np.cos(b), r * np.sin(b), rng.uniform(4, 26, 70)), 1), rng.uniform(1, 4, 70), 1.8)
    w.lights((0, 0, 100), 140, 1.4)
    s.straight_view(206, (0, 0, 98), 8)


def earthquake():
    """Floor slabs stand up as one knee-high ring that rolls outward; in its middle broken slabs grind."""
    rng = np.random.default_rng(12)
    stuff = w.stone(1.4)
    for reach, many, lean, high in ((88, 17, 40, 13), (60, 13, -44, 12)):
        for k in range(many):
            # TWO ROWS: the outer one falls outward, the inner one inward, and their upper edges meet as the crest.
            a = 2 * np.pi * (k + 0.5 * (reach < 70) + rng.uniform(-0.16, 0.16)) / many
            b = np.radians(lean + rng.uniform(-11, 11))
            out, side = np.array((np.cos(a), np.sin(a), 0)), np.array((-np.sin(a), np.cos(a), 0))
            down = out * np.cos(b) - np.array((0, 0, np.sin(b)))
            turn = np.stack((side, -down, np.cross(side, -down)), 1)
            half = np.array((np.pi * reach / many * rng.uniform(0.80, 1.02), rng.uniform(14, 20)))
            q = np.sort(rng.uniform(0, 2 * np.pi, 9) * 0.35 + np.linspace(0, 2 * np.pi, 10)[:-1])
            rim = np.stack((np.cos(q), np.sin(q)), 1)
            rim = rim / np.maximum(np.abs(rim).max(1, keepdims=True), 0.8) * half * rng.uniform(0.86, 1.08, (9, 1))
            s.slab(rng, rim, 8.0, turn, out * reach + (0, 0, high + rng.uniform(-3, 5)), stuff, blunt=0.35)
    b, r = rng.uniform(0, 2 * np.pi, 46), 40 * np.sqrt(rng.uniform(0, 1, 46))
    for x, y, size in zip(r * np.cos(b), r * np.sin(b), rng.uniform(4, 11, 46), strict=True):
        corners, faces = s.rock(rng, size)
        kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + (x, y, 0.35 * size), faces, smooth=False).data.materials.append(w.stone(1.1))
    w.floor((0, 0), (175, 165), extra=lambda x, y: -14 * np.exp(-((np.hypot(x, y) / 62) ** 6)), step=0.9)
    b, r = rng.uniform(0, 2 * np.pi, 110), rng.uniform(66, 112, 110)
    w.chips(rng, np.stack((r * np.cos(b), r * np.sin(b), rng.uniform(4, 46, 110)), 1), rng.uniform(1.0, 4.2, 110), stuff)
    w.ring_of_dust((0, 0, 8), 112, 9, 0.8, 0.45)
    w.lights((0, 0, 10), 165, 1.5)
    s.straight_view(258, (0, 0, 6), 44)


def worldbreaker():
    """The floor has slammed up into one huge broken block; everyone has fallen flat round it, a fissure runs toward us."""
    rng = np.random.default_rng(8)
    stuff = w.stone(1.3)
    for k in range(17):
        a = 2.399 * k
        r = 9.5 * np.sqrt(k) * 1.25
        tall = 112 * np.exp(-((r / 41) ** 2)) + rng.uniform(0, 14)
        p = shapes.spike(rng, tall + 26, rng.uniform(13, 19) * (1 - 0.3 * r / 60))
        corners, faces = s.hull(p, 0.7, 2)
        lean = _rotation((rng.uniform(-5, 5) - 11 * np.sin(a) * r / 40, rng.uniform(-5, 5) + 13 * np.cos(a) * r / 40, 0))
        corners = shapes.roughened(corners, corners / (np.linalg.norm(corners, axis=1, keepdims=True) + 1), 6, 0.8, k)
        kit.new_mesh("block", corners @ lean.T + (r * np.cos(a), r * np.sin(a) + 8, -16), faces, smooth=False).data.materials.append(stuff)

    def crack(x, y):
        off = np.abs(x + 4 - 7 * np.sin(y / 13))
        r = np.hypot(x, y - 8)
        return np.where(y < -18, -22 * np.clip(1.3 - off / (6.2 - 0.02 * np.abs(y)), 0, 1), 0) - 15 * np.exp(-(((r - 56) / 13) ** 2))
    w.floor((0, 0), (145, 115), extra=crack, step=0.8, cell=17, crack=0.8)
    for x, y, turn in ((-88, -14, 80), (84, 4, -70), (62, -62, -20)):
        w.enemy("pierced", _rotation((0, 0, turn)) @ _rotation((82, 0, 0)), (x, y, 8), 0.44, 1.8)
    w.ring_of_dust((0, 8, 3), 74, 11, 0.8, 0.4)
    for _ in range(30):
        corners, faces = s.rock(rng, rng.uniform(2, 7))
        b, r = rng.uniform(0, np.pi), rng.uniform(52, 92)
        kit.new_mesh("rock", corners @ _rotation(rng.uniform(0, 360, 3)).T + (r * np.cos(b), rng.uniform(-24, 20), 6 + r * np.sin(b)), faces, smooth=False).data.materials.append(stuff)
    w.lights((0, 0, 45), 140, 1.45)
    s.straight_view(196, (0, 0, 46), 17)


def shockwave_leap():
    """From above: the hammer's head has sunk in; ruts run away from it like a star, torn by heels."""
    rng = np.random.default_rng(6)
    ways = [2 * np.pi * (k + rng.uniform(-0.15, 0.15)) / 9 for k in range(9)]

    def ruts(x, y):
        out = -13 * np.exp(-((np.hypot(x, y) / 19) ** 4)) + 5 * np.exp(-(((np.hypot(x, y) - 25) / 5) ** 2))
        for a in ways:
            far = x * np.cos(a) + y * np.sin(a)
            for side in (-3.7, 3.7):
                off = np.abs(-x * np.sin(a) + y * np.cos(a) + side)
                on = np.clip((far - 27) / 5, 0, 1) * np.clip((90 - far) / 8, 0, 1)
                out = out + on * (-5.5 * np.exp(-((off / 2.4) ** 2)))
            off = np.abs(-x * np.sin(a) + y * np.cos(a))
            out = out + np.clip((far - 27) / 5, 0, 1) * np.clip((94 - far) / 8, 0, 1) * 3.0 * np.exp(-(((off - 8.6) / 2.6) ** 2)) + 7.5 * np.exp(-(((far - 95) / 5) ** 2) - ((off / 8) ** 2))
        return out
    w.ground((0, 0), (125, 120), extra=ruts, step=0.55, rough=1.0)
    s.put_hammer(_rotation((0, 0, 30)) @ _rotation((-12, 9, 0)) @ _rotation((180, 0, 0)), np.array((-12.0, -14, 78)), 1.15, bright=2.8)
    b, r = rng.uniform(0, 2 * np.pi, 60), rng.uniform(22, 44, 60)
    w.clods(rng, np.stack((r * np.cos(b), r * np.sin(b), rng.uniform(1, 13, 60)), 1), rng.uniform(1.2, 4.2, 60), 1.8)
    w.ring_of_dust((0, 0, 3), 40, 5.5, 0.55, 0.3)
    w.lights((0, 0, 0), 155, 1.4, 0.5)
    kit.camera((0, -205, 305), (0, -1, 4), 31)


def catapult_stone():
    """A boulder, wide as shoulders, has broken out of the floor and flies up; crumbs fall from it."""
    rng = np.random.default_rng(11)
    stuff = w.stone(1.4)
    middle = np.array((9.0, 0, 21))
    boulder = Field((-42, -38, -36), (42, 38, 36), 0.7)
    boulder.add(Ball((0, 0, 0), (37, 32, 31)), 0.1)
    for _ in range(15):
        # BROKEN SIDES: a very large ball cut out of it leaves a side that is nearly flat.
        way = rng.normal(0, 1, 3)
        way /= np.linalg.norm(way)
        far = rng.uniform(70, 140)
        boulder.cut(Ball(way * (far + rng.uniform(23, 30)), (far, far, far)), 0.8)
    s.solid("boulder", boulder, stuff, (1.5, 7), _rotation((20, 30, 10)), middle)
    way = np.array((0.42, 0, 0.9))
    many = 90
    t = rng.uniform(0.35, 1.15, many)
    at = middle - way * (76 * t)[:, None] + np.stack((rng.normal(0, 13, many), rng.normal(-6, 9, many), rng.normal(0, 4, many)), 1)
    for spot, size in zip(at, rng.uniform(1.0, 5.6, many) ** 1.1, strict=True):
        c, f = s.rock(rng, size)
        kit.new_mesh("crumb", c @ _rotation(rng.uniform(0, 360, 3)).T + spot, f, smooth=False).data.materials.append(stuff)
    q = np.linspace(0, 1, 40)
    for off in (-15, 0, 15):
        w.dust(middle - way * (30 + 54 * q)[:, None] + (off, 16, 0), 5.5 * np.interp(q, (0, 0.6, 1), (0.6, 1.2, 1.5)), 0.6)

    def pit(x, y):
        r = np.hypot(x + 22, y) + 5 * noise(np.stack((x, y, 0 * x), -1), 13, 2)
        return -24 * np.clip((36 - r) / 9, 0, 1) + 5 * np.exp(-(((r - 41) / 5) ** 2))
    w.floor((-20, 0), (110, 66), level=-58, extra=pit, step=0.7, cell=14, crack=0.7)
    w.lights((0, 0, 0), 95, 1.4)
    s.straight_view(128, (0, 0, -3), 16)


PICTURES = {k.__name__: k for k in (combat_stance, rending_strike, bladestorm, lunge, skirmish, war_shout, executioners_arc, warlords_decree, leaping_cleave, sundering_throw, shield_bash, shield_charge, shield_wall, braced_guard, fortress,
                                    battle_rage, cleaving_blow, skull_splitter, headlong_charge, thrown_axe, blood_frenzy, sundering_arc, annihilator, savage_leap, spinning_axe, warcry, earthquake, worldbreaker, shockwave_leap, catapult_stone)}
