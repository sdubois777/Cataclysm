"""The pictures of the skill bar for Death's Sword, Greatsword, Dagger, Fist and Greataxe. `skillpic_scenes.py` renders them; `skillpic_grave.py`
has what they are put together from.
"""

from __future__ import annotations

import numpy as np
import skillpic_grave as g
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Ball, Cone, Field, _rotation, noise, ridges, tube_mesh
from skillpic_demonic import frame, kit, only_near, person, weapon
from skillpic_demonic_b import SWORD_AT, SWORD_WIDE, blade, blade_edge, chain

GREAT_AT, GREAT_WIDE = (6, 12, 26, 28, 60, 108, 126, 138), (3.6, 3.5, 3.5, 5.4, 5.2, 4.6, 3.4, 0.05)


def pale_edge(at, wide, broad, much=1.0, start=9):
    return lambda c: blade_edge(c, at, wide, broad) * (c[:, 2] > start) * much


def wisp(points, wide, *, back=0.0, front=0.0, line=0.0):
    """A thread of cold breath: fuel in the finishing's cold colours."""
    s.fuel_tube(points, wide, back=back, front=front, line=line)


# the sword ------------------------------------------------------------------------------------------------------------------------------------


def cold_blood():
    """A level blade from which black icicles hang, longer toward its middle; its edge is a thin cold line."""
    way = np.array((0.95, -0.16, 0.26))
    way /= np.linalg.norm(way)
    place = np.array((-46.0, 0, -5))
    turn = frame(way, (-0.22, 0.30, 0.90))
    blade(shapes.sword(), turn, place, 1.0, steel=g.dull_steel(3.0), glow=lambda c: pale_edge(SWORD_AT, SWORD_WIDE, 0.7, 0.8)(c) * (c[:, 0] > 0))
    rng = np.random.default_rng(3)
    n = kit.Nodes("black_ice")
    fine = n.noise(1.2, 6, 0.65)
    n.set(Base_Color=n.mix((0.004, 0.0035, 0.004), (0.030, 0.022, 0.024), n.fit(fine, 0.4, 0.7)), Roughness=n.fit(fine, 0.3, 0.7, 0.10, 0.28), Specular_IOR_Level=0.9, Normal=n.bump(fine, 0.12))
    for z in np.linspace(11, 86, 24) + rng.uniform(-1.2, 1.2, 24):
        foot = place + turn @ np.array((-np.interp(z, SWORD_AT, SWORD_WIDE) * 0.75, 0, z))
        long = 25 * np.exp(-(((z - 48) / 30) ** 2)) * rng.uniform(0.45, 1.1) + 3
        t = np.linspace(0, 1, 16)
        c, f, _ = tube_mesh(foot + np.outer(t, (rng.normal(0, 0.5), 0, -long)), np.interp(t, (0, 0.12, 1), (1.9, 1.5, 0.05)) * (1 + 0.14 * np.sin(t * 40)) * rng.uniform(0.7, 1.15), 12)
        kit.new_mesh("icicle", c, f).data.materials.append(n.material)
    # THE FROZEN BLOOD has crept up the blade.
    p = place + np.array([turn @ np.array((-0.9 + 0.8 * np.sin(z / 5), -0.7, z)) for z in np.linspace(9, 84, 60)])
    c, f, _ = tube_mesh(p, 1.7 * np.interp(np.linspace(0, 1, 60), (0, 0.6, 1), (1, 0.8, 0.1)) * (1 + 0.4 * noise(p, 4, 2)), 12)
    kit.new_mesh("creep", c, f).data.materials.append(n.material)
    g.cold_lights((0, 0, -4), 65, 1.6)
    s.straight_view(94, (0, 0, -5))


def mercy_stroke():
    """A dull thin line lies across a dark enemy from its shoulder to its hip; above it a blade is raised on the same line."""
    g.dark_enemy("stands", _rotation((0, 0, 8)), (0, 0, 0), 1.0, 1.6)
    a, b = np.array((-34.0, -34, 112)), np.array((26.0, -34, 42))
    s.fuel_tube(a + (b - a) * np.linspace(0, 1, 40)[:, None], np.full(40, 0.42), line=0.85)
    way = np.array((0.68, 0.02, -0.73))
    blade(shapes.greatsword(), frame(way, (0.35, -0.85, 0.35)), np.array((-43.0, -40, 163)), 0.62, bright=2.6)
    g.light((-6, -46, 78), 1.6e4, 6)
    g.cold_lights((0, 0, 90), 90, 1.5)
    s.straight_view(124, (-6, 0, 92))


def danse_macabre():
    """A tall bare skeleton turns a hooded figure by the hand, black cloth whirling round them both."""
    pose = {"pelvis": (0, 0, -6), "chest": (4, 6, -14), "head": (8, 10, -26), "jaw": 12, "upperarm_l": (0.85, -0.45, 0.12), "forearm_l": (0.75, -0.40, 0.50), "hand_l": (0.8, -0.3, 0.3), "upperarm_r": (-0.8, 0.1, -0.35), "forearm_r": (-0.55, -0.3, 0.75), "hand_r": (-0.4, -0.2, 0.9),
            "thigh_l": (0.42, -0.35, -1), "calf_l": (0.10, 0.45, -1), "thigh_r": (-0.18, 0.10, -1), "calf_r": (-0.10, 0.35, -1), "fists": (0.45, 0.15)}
    now = g.skeleton(pose, _rotation((0, 0, 22)), (-27, 0, 0), 1.12, eyes=2.0)
    things, grips = person("hooks", _rotation((0, 0, -66)), (0, 0, 0))
    move = now["middle_01_l"][0] - grips["r"][1] + (1, 0, -1)
    for thing in things:
        thing.matrix_world = kit.Matrix.Translation(tuple(move)) @ thing.matrix_world
    # THE BLACK CLOTH: a band that opens wide as it goes round.
    t = np.linspace(0, 1, 110)
    for first, high, reach in ((200, 44, 78), (20, 92, 70)):
        a = np.radians(first + 250 * t)
        middle = np.stack((4 + reach * np.cos(a) * (0.75 + 0.35 * t), reach * 0.62 * np.sin(a), high + 34 * t - 8 * np.sin(3 * a)), 1)
        u = np.linspace(-0.5, 0.5, 14)
        wide = 46 * np.sin(np.pi * np.clip(t * 0.9 + 0.1, 0, 1)) ** 0.8 + 3
        net = middle[None] + np.stack([np.stack((5 * np.sin(4 * v + 9 * t), 5 * np.cos(5 * v + 7 * t), v * wide), 1) for v in u])
        g.sheet(net, g.black_cloth(), 0.4, 0.35, int(first))
    g.light((-20, -60, 120), 2.4e4, 16)
    g.cold_lights((0, 0, 95), 140, 1.7)
    s.straight_view(212, (6, 0, 98), 3)


def pale_stride():
    """In mid-stride someone is bare bones: one long step, the sword cutting upward."""
    pose = {"pelvis": (16, 0, 0), "belly": (6, 0, -8), "chest": (6, 0, -16), "neck": (-10, 0, 6), "head": (-14, 0, 8), "jaw": 10,
            "thigh_l": (0.05, -0.95, -0.45), "calf_l": (0.02, -0.12, -1), "foot_l": (0.05, -1, -0.15), "thigh_r": (-0.05, 0.75, -0.72), "calf_r": (0, 0.92, -0.42), "foot_r": (0, 0.25, -1),
            "upperarm_r": (-0.25, -0.75, 0.45), "forearm_r": (0.05, -0.70, 0.75), "hand_r": (0.05, -0.62, 0.78), "upperarm_l": (0.45, 0.75, -0.55), "forearm_l": (0.30, 0.45, -0.85), "fists": (0.5, 0.95), "lift": (0, 0, 0)}
    now = g.skeleton(pose, _rotation((0, 0, 72)), (-14, 0, 0), 1.0, eyes=2.2)
    hand = now["middle_01_r"][0] * 0.65 + now["hand_r"][0] * 0.35
    way = np.array((0.22, -0.05, 0.97))
    blade(shapes.sword(), frame(way, (0.92, -0.35, -0.2)), hand + (2.2, -2, -2), 0.92, steel=g.dull_steel(5.0), glow=pale_edge(SWORD_AT, SWORD_WIDE, 0.8))
    a = np.radians(np.linspace(-66, 52, 60))
    wisp(np.stack((hand[0] - 34 + 100 * np.cos(a), 6 + 0 * a, hand[2] + 6 + 84 * np.sin(a)), 1), np.interp(np.linspace(0, 1, 60), (0, 0.8, 1), (0.1, 1.2, 0.3)), back=0.5, line=0.28)
    g.earth_floor((0, 0), (120, 70), rime=lambda x, y: 0.5 * np.exp(-np.hypot(x - 45, y) / 30))
    g.cold_lights((0, 0, 85), 130, 1.8)
    s.straight_view(218, (12, 0, 102), 5)


def death_warrant():
    """A narrow grave has torn open right behind an enemy's heels."""
    g.earth_floor((0, 0), (110, 120), [(-4, -22, 30, 84, 0, 46)], 0.7, 5)
    g.dark_enemy("stands", _rotation((0, 0, 180)), (-4, 40, 0), 0.95, 1.5)
    rng = np.random.default_rng(4)
    side = rng.choice((-1, 1), 60)
    g.clods(rng, np.stack((-4 + side * rng.uniform(17, 34, 60), rng.uniform(-66, 22, 60), rng.uniform(1, 5, 60)), 1), rng.uniform(1.2, 4.2, 60))
    g.light((-4, -20, -26), 3.2e4, 10)
    # A FEW OLD BONES look out of its walls.
    g.skeleton({}, _rotation((90, 0, 0)), (-4, 68, -45), 0.8, only=("skull", "ripcage", "spine", "arm_", "clav"))
    g.cold_lights((0, 0, 30), 120, 1.7)
    kit.camera((0, -205, 190), (-4, 4, 26), 36)


# the greatsword -------------------------------------------------------------------------------------------------------------------------------


def grave_muster():
    """The greatsword stands upright among leaning gravestones, low mist between them."""
    blade(shapes.greatsword(), frame((0.03, 0.06, -1.0), (0.96, -0.28, 0)), np.array((0.0, -14, 104)), 0.92, bright=2.6)
    rng = np.random.default_rng(5)
    for k, (x, y, big, lean) in enumerate(((-52, 14, 1.05, 12), (50, 8, 1.0, -14), (-26, 60, 0.95, -9), (30, 66, 0.98, 8), (-88, 70, 0.95, -16), (86, 76, 0.95, 17), (2, 108, 0.9, 5))):
        s.solid("stone", g.gravestone(34, 54 + 6 * (k % 3), 8, k + 1), g.grave_stone(1.25), (0.3, 5), _rotation((rng.uniform(-9, 6), lean, rng.uniform(-22, 22))) * big, (x, y, -3))
    g.earth_floor((0, 30), (170, 150), step=1.1)
    for y, high in ((-30, 7), (32, 14), (84, 22)):
        t = np.linspace(-1, 1, 50)
        wisp(np.stack((130 * t, y + 0 * t, high + 3 * np.sin(5 * t + y)), 1), 9 + 0 * t, back=0.9)
    g.light((0, 44, 20), 9e4, 24)
    g.cold_lights((0, 0, 50), 140, 1.7)
    s.straight_view(156, (0, 0, 51), 9)


def gravebell():
    """A cracked iron bell swings, and rust falls from it."""
    turn = _rotation((0, 30, 0)) @ _rotation((-16, 0, 0)) @ _rotation((0, 0, -8)) * 1.08
    top = np.array((-17.0, 0, 34))
    s.solid("bell", g.bell(), g.rust(1.5), (0.35, 5), turn, top)
    s.solid("clapper", g.clapper(), g.rust(1.2), (0.2, 3), _rotation((-10, 12, 0)) * 1.05, top)
    rng = np.random.default_rng(6)
    many = 500
    t = rng.uniform(0, 1, many)
    a = np.radians(rng.uniform(-150, -84, many) + 24)
    r = 62 + rng.normal(0, 5, many)
    at = np.stack((top[0] + r * np.cos(a) * 1.0, rng.normal(0, 14, many), top[2] + r * np.sin(a) - 16 * t), 1)
    s.flakes(at, rng.uniform(0.2, 0.9, many), g.rust(1.8), 4)
    for k in range(3):
        a = np.radians(np.linspace(-164, -100 + 6 * k, 40))
        wisp(np.stack((top[0] + (60 - 13 * k) * np.cos(a), 26 + 0 * a, top[2] + (60 - 13 * k) * np.sin(a)), 1), np.linspace(0.2, 2.2 - 0.4 * k, 40), back=0.32)
    g.cold_lights((0, 0, 0), 70, 1.9)
    s.straight_view(96, (0, 0, 0))


def barrow_guard():
    """A tall skeleton holds a grave's stone lid before it like a shield."""
    pose = {"pelvis": (6, 0, 0), "chest": (8, 0, 14), "neck": (0, 0, -8), "head": (2, 0, -14), "jaw": 6, "upperarm_l": (0.55, -0.45, -0.75), "forearm_l": (-0.55, -0.80, 0.15), "hand_l": (-0.8, -0.5, 0.2),
            "upperarm_r": (-0.75, 0.20, -0.60), "forearm_r": (-0.35, -0.75, 0.10), "hand_r": (-0.25, -0.9, 0.1), "fists": (0.7, 0.9)}
    now = g.skeleton(pose, _rotation((0, 0, -10)), (0, 0, 0), 1.0, eyes=3.0)
    lid = g.gravestone(58, 92, 8, 3)
    s.solid("lid", lid, g.grave_stone(1.35), (0.35, 6), _rotation((4, -7, 0)), (9, -36, 48))
    hand = now["middle_01_r"][0]
    blade(shapes.sword(), frame((-0.20, -0.18, 0.95), (0.85, -0.45, 0)), hand + (0, -1.5, -1), 0.95, steel=g.rust(1.6))
    g.earth_floor((0, 0), (130, 90), step=1.0)
    rng = np.random.default_rng(2)
    g.clods(rng, np.stack((rng.uniform(-50, 60, 26), rng.uniform(-50, -10, 26), rng.uniform(50, 165, 26)), 1), rng.uniform(0.6, 2.4, 26))
    g.cold_lights((0, 0, 120), 100, 1.8)
    s.straight_view(142, (0, 0, 118), 2)


def barrow_leap():
    """Two boots have come down on a grave slab; it breaks under them, and pale mist strikes out from beneath."""
    things, _ = person("wide", _rotation((0, 0, 16)), (0, 0, 10))
    only_near(things, np.array((0, 0, 20.0)), 34)
    rng = np.random.default_rng(9)
    sites = np.r_[rng.uniform((-52, -34), (52, 34), (16, 2)), ((0, 0),)]
    stone = g.grave_stone(1.4)
    for k in range(len(sites)):
        outline = s.cell(np.asarray(sites), k)
        outline = np.clip(outline, (-58, -36), (58, 36))
        middle = outline.mean(0)
        far = np.hypot(*middle)
        away = middle / max(far, 1)
        turn = _rotation((-away[1] * 26 * np.exp(-far / 40), away[0] * 26 * np.exp(-far / 40), rng.uniform(-3, 3)))
        s.slab(rng, (outline - middle) * 0.965, 8.0, turn, np.array((*(middle * 1.05), 1.5 - 7 * np.exp(-far / 22) + rng.uniform(-0.8, 0.8))), stone)
    g.earth_floor((0, 0), (150, 100), step=0.9)
    a = np.linspace(0, 2 * np.pi, 80)
    wisp(np.stack((66 * np.cos(a), 44 * np.sin(a), 2 + 0 * a), 1), 5 + 0 * a, back=0.7)
    wisp(np.stack((66 * np.cos(a[40:]), 46 * np.sin(a[40:]), 0 * a[40:]), 1), 3 + 0 * a[40:], front=0.45)
    g.clods(rng, np.stack((rng.normal(0, 34, 40), rng.normal(-6, 20, 40), rng.uniform(12, 44, 40)), 1), rng.uniform(0.6, 2.8, 40), stone)
    g.light((0, 0, -4), 4e4, 14)
    g.cold_lights((0, 0, 20), 110, 1.8)
    s.straight_view(136, (0, 0, 24), 24)


def wailing_host():
    """Starved faces tear out of the ground and scream; one is right before us."""
    rng = np.random.default_rng(7)
    for (x, y, z), big, turn in (((-3, -30, 7), 1.75, (-14, 0, 6)), ((-38, 24, 17), 1.25, (-10, -14, 26)), ((37, 20, 13), 1.2, (-8, 13, -24)), ((-17, 62, 37), 1.0, (-14, -6, 10)), ((25, 66, 40), 1.0, (-12, 10, -12))):
        g.put_face(_rotation(turn), np.array((x, y, z), float), big, 1.0, g.ghostly(0.7), 0.0, rng)
        for k in range(13):
            a = 2 * np.pi * k / 13 + rng.uniform(-0.2, 0.2)
            top = np.array((x + 5.6 * big * np.cos(a), y + 6 + 4 * np.sin(a), z + rng.uniform(1, 8) * big))
            g.strip(top, (x + rng.normal(0, 2.4) * big, y + 13 + rng.normal(0, 2), z - rng.uniform(20, 34) * big), rng.uniform(2.6, 4.6) * big, rng, g.ghostly(0.35), 4 * big, torn=0.8)
    g.earth_floor((0, 20), (120, 120), extra=lambda x, y: -22 + 0 * x, step=0.9)
    g.light((-2, -52, 2), 1.4e4, 6)
    g.cold_lights((0, 0, 10), 95, 1.4)
    s.straight_view(114, (0, 0, 13), 4)


# the dagger -----------------------------------------------------------------------------------------------------------------------------------


def grave_shroud():
    """Torn grey linen winds round someone, and dust blows out of its hem."""
    person("crossed", _rotation((0, 0, 14)))
    rng = np.random.default_rng(3)
    cloth = g.linen(1.25)
    # THE BANDS go round the body, one over the other, and their ends hang loose.
    for k in range(11):
        high, lean = 62 + 9.5 * k, rng.uniform(-13, 13)
        a = np.linspace(0, 2 * np.pi, 70)
        body = np.interp(high, (55, 80, 105, 130, 150, 170), (25, 23, 23, 27, 27, 15))
        deep = np.interp(high, (55, 80, 105, 130, 150, 170), (22, 19, 20, 27, 22, 15))
        wide = rng.uniform(7, 10)
        u = np.linspace(-0.5, 0.5, 6)
        net = np.stack([np.stack(((body + 1.2 + 0.7 * np.sin(5 * a + k)) * np.cos(a), (deep + 1.6 + 0.7 * np.cos(4 * a + k)) * np.sin(a) - 2, high + v * wide + np.tan(np.radians(lean)) * body * np.cos(a) + 0.8 * np.sin(7 * a + 3 * k)), 1) for v in u])
        g.sheet(net, cloth, 0.4, 0.22, k)
    for _ in range(12):
        a = rng.uniform(np.pi, 2 * np.pi)
        top = np.array((26 * np.cos(a), 22 * np.sin(a), rng.uniform(62, 128)))
        g.strip(top, top + (30 * np.cos(a) + rng.normal(0, 6), 14 * np.sin(a), -rng.uniform(26, 48)), rng.uniform(5, 9), rng, cloth, 5)
    t = np.linspace(-1, 1, 50)
    for y, high in ((30, 40), (-34, 34), (-38, 48)):
        wisp(np.stack((70 * t, y + 0 * t, high + 6 * np.sin(5 * t + y)), 1), 9 * np.sqrt(1.02 - t**2), back=0.9)
    g.cold_lights((0, 0, 110), 110, 1.8)
    s.straight_view(152, (0, 0, 106))


def gravepoint():
    """A dagger stands to its guard in a dark chest; black earth runs out of the wound."""
    g.dark_enemy("pierced", _rotation((0, 0, 4)), (0, 0, 0), 1.0, 1.7)
    hit = np.array((1.0, -14.0, 84.0))
    way = np.array((-0.50, 0.80, 0.22))
    way /= np.linalg.norm(way)
    s.put_dagger(frame(way, (0.35, -0.10, 0.90)), hit - way * 15, 1.25)
    rng = np.random.default_rng(5)
    many = 420
    t = rng.uniform(0, 1, many) ** 0.7
    at = np.stack((hit[0] + rng.normal(0, 1.6, many) + 5.5 * t * rng.normal(0, 1, many), hit[1] - 3 - 7 * np.sqrt(t) + rng.normal(0, 1.5, many), hit[2] - 2 - 50 * t), 1)
    g.clods(rng, at[:150], rng.uniform(0.5, 1.9, 150), g.earth(1.7))
    s.flakes(at[150:], rng.uniform(0.2, 0.7, many - 150), g.earth(2.0), 3)
    g.light(hit + (-8, -20, 10), 7e3, 4)
    g.cold_lights(hit, 65, 1.9)
    s.straight_view(82, hit + (2, 0, -4), 3)


def reaping_hour():
    """From above: enemies' shadows have turned on the floor like the hands of a clock; each ends in a pale edge."""
    x, y = s.grid((-130, -130), (130, 130), 0.7)
    r = np.hypot(x, y)
    shadow, edge = 0 * x, 0 * x
    spots = []
    for k in range(6):
        b = np.radians(20 + 60 * k)
        spot = np.array((64 * np.cos(b), 64 * np.sin(b)))
        spots.append(spot)
        c = np.radians(20 + 60 * k + 104)
        u, v = (x - spot[0]) * np.cos(c) + (y - spot[1]) * np.sin(c), -(x - spot[0]) * np.sin(c) + (y - spot[1]) * np.cos(c)
        wide = np.interp(u, (-4, 0, 14, 40, 58), (0, 5.5, 6.5, 3.6, 0.0))
        d = np.abs(v) - wide
        on = (u > -4) & (u < 58)
        shadow = np.maximum(shadow, on * np.clip(1 - d / 0.8, 0, 1))
        edge = np.maximum(edge, on * (v < 0) * np.clip(1 - np.abs(d) / 0.8, 0, 1) * np.clip((u - 6) / 25, 0, 1))
    n = kit.Nodes("clock_floor")
    fine, wide_ = n.noise(1.5, 7, 0.72), n.noise(16, 5, 0.6)
    c = n.mix((0.085, 0.083, 0.080), (0.21, 0.205, 0.195), n.fit(n.math("ADD", n.math("MULTIPLY", fine, 0.5), n.math("MULTIPLY", wide_, 0.5)), 0.36, 0.64))
    n.set(Base_Color=n.mix(c, (0.002, 0.002, 0.0025), n.layer("shadow")), Roughness=0.9, Specular_IOR_Level=0.2, Normal=n.bump(fine, 0.5), Emission_Color=g.PALE, Emission_Strength=n.math("MULTIPLY", n.layer("edge"), 3.2))
    rng = np.random.default_rng(3)
    sites = rng.uniform((-130, -130), (130, 130), (70, 2))
    _, border, _, _ = shapes.near_piece(x, y, sites)
    s.ground(x, y, -1.6 * np.clip(1 - border / 0.8, 0, 1), n.material, shadow=shadow, edge=edge, fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((r - 104) / 18, 0, 1))
    for k, spot in enumerate(spots):
        g.dark_enemy("stands", _rotation((0, 0, 20 + 60 * k + 90)), np.array((*spot, 0)), 0.34, 1.8)
    things, _ = person("stands", _rotation((0, 0, 20)))
    for thing in things:
        thing.matrix_world = kit.Matrix.Scale(0.36, 4) @ thing.matrix_world
    g.cold_lights((0, 0, 20), 170, 1.6)
    kit.camera((0, -120, 460), (0, -3, 6), 27)


def draped(profile, folds, rng, rows=64, cols=150, flare=0.0):
    """A cloth that hangs round something: `profile` is ((height, half width, half depth), ...) from the top down."""
    z, wide, deep = (np.array(k, float) for k in zip(*profile, strict=True))
    q = np.linspace(0, 1, rows)
    a = np.linspace(0, 2 * np.pi, cols)
    order = np.argsort(z)
    out = []
    phases = rng.uniform(0, 6, 4)
    for u in q:
        h = z[0] + (z[-1] - z[0]) * u
        w, d = np.interp(h, z[order], wide[order]), np.interp(h, z[order], deep[order])
        fold = 1 + folds * u**0.8 * (0.5 * np.sin(11 * a + phases[0] + 1.5 * u) + 0.32 * np.sin(17 * a + phases[1]) + 0.3 * np.sin(5 * a + phases[2] - 2 * u))
        out.append(np.stack((w * fold * np.cos(a) + flare * u**2, d * fold * np.sin(a), h + 1.6 * u * np.sin(9 * a + phases[3])), 1))
    return np.array(out)


def veilstep():
    """A black burial cloth stands as if someone were under it, but nobody is: it is already sinking in and empty at its foot."""
    rng = np.random.default_rng(12)
    net = draped(((172, 1, 1), (170, 7, 8), (163, 11, 12), (152, 13, 13), (146, 24, 14), (136, 28, 17), (112, 25, 20), (84, 30, 24), (52, 40, 31), (26, 50, 38)), 0.17, rng, flare=12)
    # IT FALLS IN on one side.
    dent = np.exp(-(((net[..., 0] + 14) / 15) ** 2) - (((net[..., 2] - 108) / 26) ** 2)) * (net[..., 1] < 4)
    net[..., 1] += 15 * dent
    g.sheet(net, g.black_cloth(), 0.5, 0.35, 5)
    t = np.linspace(-1, 1, 40)
    for y in (24, -34, -46):
        wisp(np.stack((62 * t + 6, y + 9 * np.sin(4 * t + y), 5 + 4 * np.sin(6 * t + y)), 1), 7 * np.sqrt(1.02 - t**2), back=0.9)
    g.light((8, 0, 20), 5e4, 16)
    g.earth_floor((0, 0), (120, 80), step=1.0)
    g.cold_lights((0, 0, 90), 130, 2.6)
    s.straight_view(196, (4, 0, 92), 4)


def wraith_knife():
    """A pale knife, long as an arm, flies through the dark and leaves cold threads behind it."""
    way = np.array((0.80, -0.22, 0.52))
    way /= np.linalg.norm(way)
    turn = frame(way, (0.42, -0.32, -0.80))
    place = np.array((2.0, 0, 0)) - way * 11
    steel, grip = shapes.dagger()[:2]
    for name, part in (("steel", steel), ("grip", grip)):
        s.solid(name, part, g.ghostly(1.0, (0.09, 0.12, 0.15), (0.55, 0.66, 0.73)), (0.05, 1.8), turn * 1.55, place)
    rng = np.random.default_rng(8)
    for _ in range(13):
        t = np.linspace(0, 1, 60)
        side, high = np.cross(way, (0, 1.0, 0)), np.array((0, 1.0, 0))
        off, a = rng.uniform(1, 6.5), rng.uniform(0, 6)
        p = place - way * (4 + (30 + rng.uniform(-6, 26)) * t)[:, None] + (off * (0.4 + t))[:, None] * (np.cos(a + 5 * t)[:, None] * side + np.sin(a + 5 * t)[:, None] * high)
        wisp(p, np.interp(t, (0, 0.2, 1), (0.9, 0.7, 0.05)), back=0.5, line=0.22)
    g.light(place + way * 20 + (0, -14, 0), 4e3, 4)
    g.cold_lights((0, 0, 0), 60, 1.6)
    s.straight_view(82)


# the fist -------------------------------------------------------------------------------------------------------------------------------------


def hemlock():
    """A fist wound round with dry dead stalks; dull green drops hang from them."""
    things, grips = person("hooks", _rotation((0, 0, 50)))
    at = grips["r"][1]
    only_near(things, at + (-13, 0, 0), 22)
    rng = np.random.default_rng(4)
    dry = s.cloth((0.125, 0.105, 0.060), (0.34, 0.30, 0.19), 0.3)
    n = kit.Nodes("dull_green")
    n.set(Base_Color=(0.055, 0.082, 0.022), Roughness=0.16, Specular_IOR_Level=0.8)
    way = np.array((0.95, -0.30, 0.02))
    way /= np.linalg.norm(way)
    side, high = np.cross(way, (0, 0, 1.0)), np.array((0, 0, 1.0))
    for k in range(15):
        t = np.linspace(0, 1, 90)
        a = rng.uniform(0, 6) + (1 if k % 2 else -1) * 2 * np.pi * rng.uniform(1.0, 1.9) * t
        r = 5.6 + 1.0 * rng.random() + 0.5 * np.sin(20 * t + k)
        along = rng.uniform(-15, -6) + t * rng.uniform(14, 23)
        p = at + way * along[:, None] + r[:, None] * (np.cos(a)[:, None] * side + 1.0 * np.sin(a)[:, None] * high)
        thick = rng.uniform(0.35, 0.72)
        c, f, _ = tube_mesh(p, thick * np.interp(t, (0, 0.1, 0.9, 1), (0.3, 1, 0.9, 0.2)) * (1 + 0.35 * (np.sin(t * 60) > 0.93)), 8)
        kit.new_mesh("stalk", c, f).data.materials.append(dry)
        if k % 2 == 0:
            q = np.linspace(0, 1, 20)[:, None]
            start = p[int(rng.integers(30, 80))]
            out = start - at - way * ((start - at) @ way)
            end = start + out * rng.uniform(1.0, 2.0) + way * rng.uniform(-3, 8)
            c, f, _ = tube_mesh(start + (end - start) * q - np.array((0, 0, 3.0)) * q**2, np.interp(q[:, 0], (0, 1), (thick, 0.12)), 7)
            kit.new_mesh("stalk", c, f).data.materials.append(dry)
            low = end - np.array((0, 0, 3.0))
            z = np.linspace(-1, 1, 10)
            c, f, _ = tube_mesh(low + np.outer(z * 1.5 - 1.2, (0, 0, 1)), 0.95 * np.interp(z, (-1, -0.8, -0.3, 0.4, 1), (0.05, 0.6, 1, 0.55, 0.05)), 12)
            kit.new_mesh("drop", c, f).data.materials.append(n.material)
    g.cold_lights(at, 55, 2.0)
    s.straight_view(56, at + (-5, 0, -1))


def hand_print(x, z, middle, big=1.0):
    """How deep an open hand has sunk into a surface: 1 at its middle."""
    f = Field((-13, -4, -13), (13, 4, 16), 0.5)
    f.add(Ball((0, 0, -3), (4.6, 2.6, 5.0)), 0.5)
    for k, (a, long) in enumerate(((-22, 8.4), (-7, 9.6), (6, 9.2), (20, 7.4))):
        a = np.radians(a)
        root = np.array((-3.4 + 2.3 * k, 0, 1.2))
        f.add(Cone(root, root + np.array((np.sin(a) * long, 0, np.cos(a) * long)), 1.15, 0.85), 0.8)
    f.add(Cone((-3.8, 0, -4), (-9.0, 0, 0.6), 1.5, 1.0), 1.0)
    p = np.stack(((x - middle[0]) / big, 0 * x, (z - middle[1]) / big), -1).reshape(-1, 3)
    low, step = np.array((-13, -4, -13.0)), 0.5
    q = np.clip((p - low) / step, 0, np.array(f.d.shape) - 1.001)
    k = q.astype(int)
    u, v = (q - k)[:, 0], (q - k)[:, 2]
    flat = f.d[:, 8, :]
    d = (flat[k[:, 0], k[:, 2]] * (1 - u) + flat[k[:, 0] + 1, k[:, 2]] * u) * (1 - v) + (flat[k[:, 0], k[:, 2] + 1] * (1 - u) + flat[k[:, 0] + 1, k[:, 2] + 1] * u) * v
    out = np.any((p < low) | (p > (13, 4, 16)), axis=1)
    return np.where(out, 9.0, d).reshape(x.shape)


def gravetouch():
    """A sunken black handprint on a grey chest, dark veins going out from it; black runs from it downward."""
    x, z = s.grid((-46, -46), (46, 46), 0.2)
    d = hand_print(x, z, (0, 3), 1.55)
    at = np.stack((x, 0 * x, z), -1)
    ribs = 1.5 * np.cos((z + 0.10 * np.abs(x) ** 1.25) / 1.75) * np.clip(np.abs(x) / 16, 0, 1) * np.clip(1.2 - np.abs(x) / 44, 0, 1)
    body = -13 * ((x / 34) ** 2) ** 1.4 + 2.2 * np.exp(-((np.abs(x) - 15) / 11) ** 2 - ((z - 12) / 12) ** 2) - 2.6 * np.exp(-((x / 3.2) ** 2)) + ribs * 0.55 + 0.35 * noise(at, 3, 3)
    into = np.clip(0.5 - d / 2.4, 0, 1)
    rng = np.random.default_rng(6)
    vein = 0 * x
    for _ in range(30):
        a = rng.uniform(0, 2 * np.pi)
        spot, way = np.array((9 * np.cos(a), 3 + 11 * np.sin(a))), a
        size = rng.uniform(0.7, 1.25)
        for k in range(16):
            way += rng.normal(0, 0.34)
            old, spot = spot, spot + 1.9 * np.array((np.cos(way), np.sin(way)))
            t = np.clip(((x - old[0]) * (spot - old)[0] + (z - old[1]) * (spot - old)[1]) / 1.9**2, 0, 1)
            vein = np.maximum(vein, np.clip(1.4 - np.hypot(x - old[0] - t * (spot - old)[0], z - old[1] - t * (spot - old)[1]) / (0.8 * size * (1 - (k + t) / 18)), 0, 1))
    run = 0 * x
    for px, long in ((-6, 26), (-2, 34), (2.4, 29), (6, 19), (-10, 14)):
        line = px + 1.0 * np.sin(z / 5 + px)
        run = np.maximum(run, np.clip(1.4 - np.abs(x - line) / 0.95, 0, 1) * (z < -4) * np.clip((z + 4 + long) / 2, 0, 1))
    n = kit.Nodes("dead_skin")
    fine, wide = n.noise(0.8, 7, 0.7), n.noise(8, 5, 0.6)
    c = n.mix((0.115, 0.112, 0.108), (0.275, 0.265, 0.25), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.6), n.math("MULTIPLY", fine, 0.4)), 0.34, 0.66))
    c = n.mix(c, (0.022, 0.020, 0.024), n.layer("vein"))
    c = n.mix(c, (0.006, 0.0055, 0.006), n.layer("black"))
    n.set(Base_Color=c, Roughness=n.fit(n.layer("black"), 0, 1, 0.62, 0.16), Specular_IOR_Level=0.45, Normal=n.bump(fine, 0.10))
    corners = np.stack((x, -(body - 3.4 * into + 0.55 * vein + 0.7 * run), z), -1).reshape(-1, 3)
    rows, cols = x.shape
    k = np.arange(rows * cols).reshape(rows, cols)
    chest = kit.new_mesh("chest", corners, np.stack((k[:-1, :-1], k[:-1, 1:], k[1:, 1:], k[1:, :-1]), -1).reshape(-1, 4).tolist())
    chest.data.materials.append(n.material)
    s.known_there(chest, vein=(np.clip(vein, 0, 1) * 0.85).ravel(), black=np.clip(np.maximum(into * 1.3, run), 0, 1).ravel(), gone=np.clip((np.hypot(x / 41, z / 43) - 0.80) / 0.2, 0, 1).ravel())
    g.cold_lights((0, 0, 0), 60, 1.5)
    s.straight_view(76)


def quietus():
    """A bony hand draws down over a dead face and closes its eyes."""
    n = kit.Nodes("dead_face")
    fine, wide = n.noise(0.6, 7, 0.7), n.noise(5, 5, 0.6)
    n.set(Base_Color=n.mix((0.13, 0.125, 0.12), (0.33, 0.32, 0.30), n.fit(wide, 0.34, 0.66)), Roughness=0.6, Specular_IOR_Level=0.4, Normal=n.bump(fine, 0.09))
    f = g.soul_face(0.25)
    for side in (-1, 1):
        f.add(Ball((side * 3.0, -6.4, 2.2), (2.1, 1.5, 1.7)), 0.6)
        f.cut(Ball((side * 3.0, -8.2, 1.35), (1.9, 0.9, 0.16)), 0.15)
    turn = _rotation((-10, 0, 16))
    s.solid("face", f, n.material, (0.10, 2.0), turn * 1.35, (2, 0, -7))
    pose = {"upperarm_r": (-0.4, -0.3, 0.8), "forearm_r": (0.45, -0.25, -0.86), "hand_r": (0.30, -0.10, -0.95), "fists": (0.2, 0.16), "roll_r": 90}
    only = ("arm_radius.r", "arm_ulna.r", "hand_center.r", "metacarpal", "proximal.i", "proximal.m", "proximal.r", "proximal.l", "proximal.t", "middle.i", "middle.m", "middle.r", "middle.l", "distal.i", "distal.m", "distal.r", "distal.l", "distal.t")
    now = g.dead.bones(pose, only)[2]
    move = np.array((0.0, -21, 12)) - now["middle_01_r"][0] * 1.45
    g.skeleton(pose, None, move, 1.45, only=[k for k in only if k.endswith(".r")] + [f"{a}.{b}.r" for a in ("metacarpal", "proximal", "middle", "distal") for b in ("index", "middle", "ring", "little", "thumb")])
    rng = np.random.default_rng(3)
    at = np.stack((rng.normal(0, 15, 260), rng.normal(-8, 9, 260), rng.normal(0, 17, 260)), 1)
    s.flakes(at, rng.uniform(0.1, 0.45, 260), s.cloth(g.DUST, (0.4, 0.39, 0.37)), 3)
    g.cold_lights((0, 0, 0), 55, 1.8)
    s.straight_view(56, (0, 0, 3))


def severing_rush():
    """Someone runs at us bent low; on both sides a flat grey edge reaches far out."""
    person("low", _rotation((0, 0, 8)))
    for side in (-1, 1):
        t = np.linspace(0, 1, 60)
        u = np.linspace(0, 1, 12)
        front = np.stack((side * (18 + 92 * t), -26 + 46 * t**1.4, 66 + 5 * t), 1)
        net = np.stack([front + np.stack((0 * t, (26 * (1 - t) ** 0.6 + 2) * v, 2.2 * np.sin(6 * t + v)), 1) for v in u])
        g.sheet(net, g.ghostly(0.25, (0.10, 0.11, 0.115), (0.34, 0.35, 0.355)), 0.8, 0.5, 4 + side)
        s.fuel_tube(front, np.interp(t, (0, 0.6, 1), (1.0, 0.8, 0.15)), line=0.55, back=0.35)
    g.earth_floor((0, 0), (170, 90), step=1.1)
    g.cold_lights((0, 0, 70), 140, 1.9)
    s.straight_view(212, (0, 0, 78), 7)


def nightshade():
    """A vial breaks: its neck and shards, and dark green juice that splashes out ragged."""
    rng = np.random.default_rng(8)
    n = kit.Nodes("juice")
    fine = n.noise(1.2, 5, 0.6)
    n.set(Base_Color=n.mix((0.010, 0.022, 0.006), (0.040, 0.075, 0.018), n.fit(fine, 0.35, 0.65)), Roughness=0.10, Specular_IOR_Level=0.8, Normal=n.bump(n.noise(2.6, 4, 0.6), 0.25))
    juice = n.material
    foot = np.array((0.0, 0, -13))
    for k in range(46):
        a = rng.uniform(0.08, np.pi - 0.08)
        way = np.array((np.cos(a) * 1.15, rng.uniform(-0.55, 0.55), np.sin(a) * rng.uniform(0.35, 1.0)))
        long = rng.uniform(12, 34)
        t = np.linspace(0, 1, 26)
        p = foot + np.outer(t, way * long) - np.outer(t**2, (0, 0, 9.0 * abs(np.cos(a))))
        thick = np.interp(t, (0, 0.25, 0.7, 0.9, 1), (2.6, 1.3, 0.55, 1.2, 0.1)) * rng.uniform(0.5, 1.15)
        c, f, _ = tube_mesh(p + 0.5 * noise(p, 4, k)[:, None], thick, 12)
        kit.new_mesh("juice", c, f).data.materials.append(juice)
    x, y = s.grid((-46, -26), (46, 26), 0.5)
    a = np.arctan2(y, x)
    r = np.hypot(x, y * 1.55) / (28 * (1 + 0.28 * np.sin(5 * a + 1) * np.cos(3 * a) + 0.18 * np.sin(11 * a)))
    pool = np.clip((1 - r) / 0.2, 0, 1)
    s.ground(x, y, foot[2] - 3.6 + 3.8 * pool**0.5 + 0.2 * noise(np.stack((x, y, 0 * x), -1), 6, 2), juice, fuel_back=0 * x, fuel_front=0 * x, gone=1.0 * (pool < 0.03))
    g.earth_floor((0, 0), (62, 48), extra=lambda x, y: foot[2] - 2.2 + 0 * x, step=0.5, rough=0.35)
    # THE VIAL: the neck with its cork whole, the belly in shards.
    m = kit.Nodes("glass")
    m.set(Base_Color=(0.42, 0.52, 0.46), Roughness=0.04, Specular_IOR_Level=0.8, Transmission_Weight=0.85, IOR=1.4)
    neck = Field((-9, -9, -9), (9, 9, 15), 0.22)
    neck.add(Cone((0, 0, 1), (0, 0, 9), 2.9, 2.4), 0.3)
    neck.add(shapes.Drum((0, 0, 9.2), (0, 0, 11.0), 3.7, 3.7), 0.4)
    neck.add(Ball((0, 0, -3.5), (7.0, 7.0, 6.6)), 1.2)
    neck.cut(Ball((0, 0, -3.6), (6.3, 6.3, 6.0)), 0.2)
    neck.cut(Cone((0, 0, -2), (0, 0, 12), 1.9, 1.7), 0.3)
    for k in range(9):
        b = 2 * np.pi * k / 9
        neck.cut(Ball((6.5 * np.cos(b), 6.5 * np.sin(b), -7.0), (2.8, 2.8, rng.uniform(3, 8.5)), (0, 0, np.degrees(b))), 0.1)
    turn = _rotation((0, 24, 0))
    s.solid("glass", neck, m.material, (0, 1), turn * 1.25, (3, -3, 8))
    cork = Field((-3, -3, 8), (3, 3, 15), 0.2)
    cork.add(shapes.Drum((0, 0, 9), (0, 0, 13.8), 1.9, 2.4), 0.4)
    s.solid("cork", cork, g.old_wood(1.6), (0.15, 1), turn * 1.25, (3, -3, 8))
    for _ in range(16):
        a, r = rng.uniform(0, np.pi), rng.uniform(10, 27)
        corners = rng.normal(0, 1, (3, 3)) * 2.6 + (r * np.cos(a), -6, foot[2] + r * np.sin(a))
        shard = kit.new_mesh("shard", corners, [(0, 1, 2)], smooth=False)
        shard.modifiers.new("thick", "SOLIDIFY").thickness = 0.4
        shard.data.materials.append(m.material)
    g.cold_lights((0, 0, 0), 60, 2.2)
    s.straight_view(70, (0, 0, 0), 16)


# the greataxe ---------------------------------------------------------------------------------------------------------------------------------


def death_rattle():
    """A string of large old bones hangs round an enemy's neck."""
    big = 1.0
    things = g.dark_enemy("stands", _rotation((0, 0, 0)), (0, 0, 0), big, 1.5)
    c = np.concatenate([s.as_it_is(k) for k in things])
    top = c[np.abs(c[:, 0]) < 4]
    high = top[:, 2].max()
    middle = np.array((0.0, -24, high - 15))
    a = np.radians(np.linspace(196, 344, 90))
    line = np.stack((middle[0] + 29 * np.cos(a), middle[1] - 5 + 9 * np.sin(a), middle[2] + 4 + 32 * np.sin(a)), 1)
    g.rope(line, 0.75)
    rng = np.random.default_rng(5)
    bone = g.old_bone(1.35)
    for k in range(9):
        i = int(6 + k * 77 / 8)
        spot = line[i]
        if k == 4:
            turn, size = _rotation((10, 0, 4)), 1.05
            now = g.dead.bones({"jaw": 8}, ("skull", "jaw"))[2]
            g.skeleton({"jaw": 8}, turn, spot + (0, -5, -17) - turn @ now["head"][0] * size, size, only=("skull", "jaw"), material=bone)
            continue
        long = rng.uniform(15, 23)
        f = Field((-4, -4, -long - 3), (4, 4, 4), 0.25)
        f.add(Cone((0, 0, -1), (0, 0, -long + 1), 1.35, 1.25), 0.2)
        for z, r in ((0, 1.9), (-long, 2.1)):
            for x in (-1.3, 1.3):
                f.add(Ball((x, 0, z), r), 0.8)
        s.solid("bone", f, bone, (0.12, 2), _rotation((rng.uniform(-8, 8), rng.uniform(-15, 15), rng.uniform(0, 90))), spot + (0, -3 - 1.5 * (k % 2), -1.0))
    g.light(middle + (0, -40, -4), 9e3, 6)
    g.cold_lights(middle, 75, 1.9)
    s.straight_view(92, middle + (0, 0, -4), 0)


def grim_swath():
    """The greataxe mows tall dead grey grass, close over the ground."""
    rng = np.random.default_rng(3)
    way = np.array((0.80, 0.52, 0.20))
    weapon_at = np.array((-62.0, -52, 0))
    turn = frame(way, (0.50, -0.80, 0.10))
    weapon(shapes.greataxe(), turn, weapon_at, 1.12, bright=4.2)
    many = 2100
    x, y = rng.uniform(-90, 95, many), rng.uniform(-46, 80, many)
    cut = (y < 26 - 0.10 * x) & (x < 64)
    tall = np.where(cut, rng.uniform(3, 9, many), rng.uniform(34, 62, many))
    lean, turn_ = rng.uniform(0.05, 0.35, many), rng.uniform(0, 2 * np.pi, many)
    spot = np.stack((x, y, 0 * x), 1)
    loose = rng.random(many) < 0.10
    spot[loose & cut] += np.stack((rng.uniform(10, 30, many), 0 * x, rng.uniform(8, 48, many)), 1)[loose & cut]
    tall[loose & cut] = rng.uniform(18, 36, (loose & cut).sum())
    lean[loose & cut] = rng.uniform(0.8, 3.0, (loose & cut).sum())
    out = np.stack((np.cos(turn_), np.sin(turn_), 0 * turn_), 1)
    side = np.stack((-np.sin(turn_), np.cos(turn_), 0 * turn_), 1) * rng.uniform(0.7, 1.5, many)[:, None]
    unit = 1 / np.sqrt(1 + lean**2)
    half = spot + out * (tall * lean * 0.4 * unit)[:, None] + np.outer(tall * 0.55 * unit, (0, 0, 1))
    tip = spot + out * (tall * lean * 1.3 * unit)[:, None] + np.outer(tall * 0.97 * unit, (0, 0, 1))
    corners = np.stack((spot - side, spot + side, half + side * 0.8, half - side * 0.8, tip), 1).reshape(-1, 3)
    k = np.arange(many)[:, None] * 5
    grass = kit.new_mesh("grass", corners, [*(k + (0, 1, 2, 3)).tolist(), *(k + (3, 2, 4)).tolist()], smooth=False)
    n = kit.Nodes("dead_grass")
    n.set(Base_Color=n.mix((0.030, 0.029, 0.026), (0.135, 0.130, 0.115), n.fit(n.noise(13, 5, 0.65), 0.35, 0.65)), Roughness=0.85)
    grass.data.materials.append(n.material)
    g.earth_floor((0, 10), (140, 110), step=1.0)
    a = np.radians(np.linspace(150, 58, 50))
    wisp(np.stack((-30 + 84 * np.cos(a), -34 + 66 * np.sin(a), 16 + 0 * a), 1), np.linspace(0.3, 2.6, 50), back=0.8, line=0.45)
    g.cold_lights((0, 0, 20), 120, 1.9)
    kit.camera((6, -210, 88), (4, 0, 21), 32)


def exhume():
    """A giant of bare bones comes out of its grave to the waist, hauled up by a rusted chain."""
    pose = {"pelvis": (24, 0, 0), "chest": (14, 6, 8), "neck": (-14, 0, 0), "head": (-22, 8, 4), "jaw": 22, "upperarm_l": (0.80, -0.55, -0.25), "forearm_l": (0.30, -0.75, -0.62), "hand_l": (0.1, -0.85, -0.3), "upperarm_r": (-0.85, -0.45, -0.10), "forearm_r": (-0.35, -0.70, -0.66), "hand_r": (-0.1, -0.9, -0.2), "fists": (0.35, 0.35)}
    big = 1.5
    now = g.skeleton(pose, _rotation((0, 0, 14)), (6, 20, -128), big, eyes=2.0)
    neck = now["neck_01"][0]
    a = np.linspace(0, 2 * np.pi, 50)
    chain(np.stack((neck[0] + 17 * np.cos(a), neck[1] + 15 * np.sin(a) - 4, neck[2] - 6 + 5 * np.sin(a)), 1), 1.8, g.rust(1.7))
    t = np.linspace(0, 1, 40)[:, None]
    start, end = neck + (-6, -19, -9), np.array((-86, -110, 28.0))
    chain(start + (end - start) * t - np.array((0, 0, 5.0)) * np.sin(np.pi * t), 2.2, g.rust(1.9))
    g.earth_floor((4, 0), (170, 130), [(6, 14, 104, 72, 0, 60)], 1.0, 6, 2.2)
    rng = np.random.default_rng(5)
    b = rng.uniform(0, 2 * np.pi, 80)
    g.clods(rng, np.stack((6 + rng.uniform(54, 92, 80) * np.cos(b), 14 + rng.uniform(40, 70, 80) * np.sin(b), rng.uniform(2, 14, 80)), 1), rng.uniform(2, 8, 80))
    g.light((6, 4, -20), 6e4, 20)
    g.cold_lights((0, 0, 60), 150, 1.8)
    s.straight_view(196, (0, 0, 62), 16)


def open_grave():
    """From above: the ground has fallen in to a wide pit; old coffins stick out of its walls."""
    x, y = s.grid((-150, -150), (150, 150), 0.9)
    at = np.stack((x, y, 0 * x), -1)
    r = np.hypot(x, y) + 9 * noise(at, 34, 3) + 4 * noise(at, 11, 4)
    into = np.clip((92 - r) / 20, 0, 1)
    z = 3.0 * ridges(at, 22, 7) * (1 - 0.4 * into) - 105 * into**0.8 - 3 * noise(at, 7, 5) * into + 7 * np.exp(-(((r - 98) / 7) ** 2))
    s.ground(x, y, z, g.earth(1.25), rime=0 * x, fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((np.hypot(x, y) - 118) / 26, 0, 1))
    rng = np.random.default_rng(4)
    for k in range(5):
        a = 2 * np.pi * (k + 0.35) / 5 + rng.uniform(-0.12, 0.12)
        inward = np.array((-np.cos(a), -np.sin(a), rng.uniform(-0.50, -0.10)))
        turn = frame(inward, (-np.sin(a), np.cos(a), rng.uniform(-0.5, 0.5)))
        spot = np.array((np.cos(a) * 86, np.sin(a) * 86, rng.uniform(-62, -24)))
        s.solid("coffin", g.coffin(104, 46, 28), g.old_wood(2.2), (0.5, 4), turn, spot)
        if k in (1, 3):
            g.skeleton({"upperarm_l": (0.2, -0.2, 1), "forearm_l": (0.1, -0.3, 1), "upperarm_r": (-0.2, -0.2, 1), "forearm_r": (0, -0.4, 1)}, turn, spot - inward * 62, 0.86, only=("skull", "jaw", "arm_", "hand_", "metac", "prox", "midd", "dist", "spine", "ripc", "clav", "shou"))
    g.light((0, 0, -60), 1.6e5, 24)
    g.cold_lights((0, 0, 0), 220, 2.2)
    kit.camera((0, -150, 395), (0, -6, -24), 34)


def shallow_graves():
    """Out of a narrow grave crawls a dried dead man, a rusted bell round his neck; more graves behind him."""
    pose = {"pelvis": (62, 0, 0), "belly": (-4, 0, 6), "chest": (-10, 6, 8), "neck": (-30, 0, 0), "head": (-34, 14, 6), "jaw": 26, "upperarm_l": (0.42, -0.90, -0.05), "forearm_l": (0.05, -0.92, -0.42), "hand_l": (0.0, -1, -0.1), "upperarm_r": (-0.55, -0.35, -0.65), "forearm_r": (-0.05, -0.85, -0.42), "hand_r": (0, -1, -0.05), "fists": (0.4, 0.4)}
    now = g.skeleton(pose, _rotation((0, 0, -12)), (0, 22, -78), 1.0, eyes=1.6, material=g.old_bone(0.85))
    rng = np.random.default_rng(7)
    skin = g.linen(0.62)
    for _ in range(26):
        joint = ("spine_05", "spine_04", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r")[int(rng.integers(8))]
        top = now[joint][0] + rng.normal(0, 4, 3) + (0, -3, 5)
        g.strip(top, top + (rng.normal(0, 7), rng.normal(-4, 6), -rng.uniform(11, 24)), rng.uniform(4, 8), rng, skin, 2)
    neck = now["neck_01"][0]
    s.solid("bell", g.bell(), g.rust(1.9), (0.5, 5), _rotation((6, 8, 0)) * 0.30, neck + (3, -14, -9))
    a = np.linspace(0, 2 * np.pi, 40)
    g.rope(np.stack((neck[0] + 9 * np.cos(a) + 1, neck[1] - 4 + 11 * np.sin(a), neck[2] - 3 + 5 * np.sin(a)), 1), 0.8)
    g.earth_floor((0, 40), (150, 140), [(0, 14, 44, 66, -10, 40), (-74, 60, 36, 78, 14, 34), (70, 66, 36, 78, -16, 34)], 0.9, 8, 1.7)
    b = rng.uniform(0, 2 * np.pi, 60)
    g.clods(rng, np.stack((30 * np.cos(b), 14 + 44 * np.sin(b), rng.uniform(1, 6, 60)), 1), rng.uniform(1, 4.4, 60))
    for x, y in ((0, 20), (-74, 60), (70, 66)):
        g.light((x, y, -18), 2.2e4, 10)
    g.cold_lights((0, 0, 20), 110, 1.9)
    kit.camera((6, -196, 104), (0, 14, 20), 34)


PICTURES = {k.__name__: k for k in (cold_blood, mercy_stroke, danse_macabre, pale_stride, death_warrant, grave_muster, gravebell, barrow_guard, barrow_leap, wailing_host, grave_shroud, gravepoint, reaping_hour, veilstep, wraith_knife,
                                    hemlock, gravetouch, quietus, severing_rush, nightshade, death_rattle, grim_swath, exhume, open_grave, shallow_graves)}
