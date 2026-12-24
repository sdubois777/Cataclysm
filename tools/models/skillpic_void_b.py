"""The pictures of the skill bar for the Void's Wand, Staff, Whip and Warhammer and its aura. `skillpic_scenes.py` renders them; `skillpic_slime.py`
has what they are put together from.
"""

from __future__ import annotations

import numpy as np
import skillpic_scenes as s
import skillpic_shapes as shapes
import skillpic_slime as v
from field import Ball, Cone, Field, Tube, _rotation, noise, spline, tube_mesh
from skillpic_demonic import frame, kit, light, person
from skillpic_void import body_points

# the wand -------------------------------------------------------------------------------------------------------------------------------------


def unmaking():
    """A large eye stands open above an enemy and looks down at it; the enemy's edges crumble to black dust."""
    v.eye((0, 0, 25), (0, -1, -0.12), 23.0, open_=0.92, look=(0, -0.86, -0.50), glow=1.6, slit=0.19)
    things = v.dark_body("pierced", _rotation((0, 0, 20)), (0, -14, -66), 0.52, 2.0)
    c = body_points(things)
    rng = np.random.default_rng(5)
    pick = c[rng.integers(0, len(c), 1500)]
    side = np.where(pick[:, 0] > np.median(c[:, 0]), 1, -1)
    far = rng.exponential(1.0, 1500)
    at = pick + np.stack((side * far * 8.5, rng.normal(0, 2, 1500), far * 6.5 + rng.normal(0, 1.5, 1500)), 1)
    n = kit.Nodes("black_dust")
    n.set(Base_Color=(0.030, 0.026, 0.036), Roughness=0.5)
    s.flakes(at, rng.uniform(0.25, 1.1, 1500) * np.exp(-far * 0.35), n.material, 4)
    v.slime(rng, ((-17, -13, 9), (-6, -18, 3), (9, -17, 4), (19, -12, 10)), (9, 6, 11, 7), 1.6)
    light((0, -30, 2), 7e3, 8, v.VIOLET)
    v.lights((0, 0, 0), 95, 1.2)
    s.straight_view(120, (0, 0, -7))


def null_bolt():
    """A ball without any light flies past; dust and light bend round it and go out behind it."""
    middle = np.array((15.0, 0, 7))
    n = kit.Nodes("nothing")
    n.set(Base_Color=(0, 0, 0), Roughness=1.0, Specular_IOR_Level=0.0)
    q = np.linspace(-1, 1, 60)
    c, f, _ = tube_mesh(middle + q[:, None] * (0, 0, 22.0), 22.0 * np.sqrt(np.clip(1 - q**2, 0.0004, 1)), 80)
    kit.new_mesh("ball", c, f).data.materials.append(n.material)
    # THE RIM of bent light round it, brighter in front.
    way = np.array((0.90, 0, 0.42))
    way /= np.linalg.norm(way)
    a = np.linspace(0, 2 * np.pi, 160)
    for r, thick, strong in ((23.0, 1.0, 1.0), (25.6, 1.5, 0.55), (29.0, 2.2, 0.30)):
        p = middle + np.stack((r * np.cos(a), 0 * a + 2, r * np.sin(a)), 1)
        ahead = 0.5 + 0.5 * (np.stack((np.cos(a), 0 * a, np.sin(a)), 1) @ way)
        s.fuel_tube(p, thick * (0.20 + 1.0 * ahead**1.5), back=strong, line=0.42 * strong)
    rng = np.random.default_rng(6)
    stuff = s.cloth((0.10, 0.095, 0.115), (0.30, 0.29, 0.34), 0.2)
    side = np.cross(way, (0, 1.0, 0))
    many = 2300
    t, off, y = rng.uniform(-1.7, 0.5, many), rng.normal(0, 1, many) * 24, rng.uniform(-9, 26, many)
    r = np.hypot(off, t * 10)
    off = off * np.where(t > -0.9, np.maximum(1, 25.5 / np.maximum(np.abs(off), 4)) ** np.exp(-((t / 0.55) ** 2)), 1)
    at = middle + way * (t * 44)[:, None] + side * off[:, None] + (0, 1.0, 0) * y[:, None]
    keep = (np.linalg.norm(at - middle, axis=1) > 25) & (r > 0)
    s.flakes(at[keep], rng.uniform(0.15, 0.7, many)[keep], stuff, 5)
    # BLACK SHREDS trail behind it.
    for k in range(17):
        u = np.linspace(0, 1, 50)
        b = rng.uniform(-1, 1)
        p = middle - way * (13 + rng.uniform(34, 62) * u)[:, None] + side * (b * 19 * (1 - 0.45 * u) + 2.0 * np.sin(6 * u + k))[:, None] + (0, rng.uniform(-6, 9), 0)
        c, f, _ = tube_mesh(p, rng.uniform(1.0, 3.0) * np.interp(u, (0, 0.25, 1), (0.8, 1, 0.03)), 10)
        kit.new_mesh("shred", c, f).data.materials.append(v.wet())
    v.lights((0, 0, 0), 80, 1.3)
    s.straight_view(102, (1, 0, 0))


def bald_head(bright=1.0):
    """A bald head and its neck that look to -y, 30 cm tall: anybody."""
    f = Field((-13, -15, -24), (13, 14, 16), 0.30)
    f.add(Ball((0, 1.5, 4.5), (8.0, 9.8, 9.0)), 0.1)
    f.add(Ball((0, -3.2, -2), (6.3, 6.4, 8.5)), 2.5)
    f.add(Ball((0, -6.0, -8.4), (3.7, 3.2, 2.7)), 1.8)
    f.add(Cone((0, 3, -6), (0, 5, -24), 5.4, 6.6), 2.5)
    for side in (-1, 1):
        f.add(Ball((side * 4.6, -6.0, -1.0), (2.2, 2.2, 1.6)), 1.5)
        f.add(Ball((side * 3.2, -8.4, 4.4), (2.9, 1.2, 0.9), (0, side * 12, 0)), 1.0)
        f.cut(Ball((side * 3.1, -9.7, 1.9), (2.0, 2.0, 1.3)), 0.9)
        f.add(Ball((side * 3.1, -7.2, 1.8), 1.6), 0.3)
        f.add(Ball((side * 8.2, 2.0, 0.5), (0.9, 2.0, 3.2), (0, 0, side * -18)), 0.5)
    f.add(Cone((0, -8.6, 3.4), (0, -11.5, -1.6), 0.9, 1.4), 1.0)
    n = kit.Nodes("skin")
    fine, wide = n.noise(0.8, 7, 0.7), n.noise(6, 5, 0.6)
    n.set(Base_Color=n.mix([k * bright for k in (0.085, 0.080, 0.088)], [k * bright for k in (0.25, 0.235, 0.245)], n.fit(wide, 0.34, 0.66)), Roughness=0.55, Specular_IOR_Level=0.45, Normal=n.bump(fine, 0.10))
    return f, n.material


def silence():
    """Black skin has grown over a face where its mouth was."""
    f, skin = bald_head(1.15)
    turn = _rotation((-3, 0, 17)) * 1.75
    s.solid("head", f, skin, (0.12, 2.0), turn, (1, 0, 3))
    m = Field((-13, -15, -16), (13, 8, 4), 0.25)
    m.add(Ball((0, -7.4, -5.4), (6.0, 4.7, 4.4)), 0.2)
    for x, z, x2, z2, r in ((-4, -4, -8.6, 1.4, 1.2), (4, -4, 8.8, 0.6, 1.2), (-4.4, -6, -8.7, -7, 1.5), (4.4, -6, 8.7, -7.6, 1.5), (-3, -8, -5.6, -12.6, 1.2), (3, -8, 5.0, -13, 1.2), (-1.5, -2.6, -2.2, 0.8, 0.8), (2.2, -3, 4.8, 0.2, 0.8)):
        root = np.array((x, -8.2, z))
        end = np.array((x2, -2.6 if abs(x2) > 7 else -7.2, z2))
        m.add(Tube(spline(np.array((root, (root + end) / 2 + (0, -2.4, 0), end)), 12), np.linspace(r, 0.35, 12)), 1.1)
    # THE SHAPE OF A MOUTH that screams under it.
    m.cut(Ball((0, -13.0, -5.8), (2.6, 2.4, 2.9)), 1.5)
    v.lump(m, turn=turn, place=(1, 0, 3), wrinkle=(0.45, 2.2))
    rng = np.random.default_rng(4)
    v.slime(rng, [turn @ np.array(k) + (1, 0, 3) for k in ((-3.0, -10.5, -9), (0.4, -11.2, -9.5), (3.2, -10.4, -9))], (8, 14, 6), 1.1)
    light((20, 26, -4), 3e3, 8, v.VIOLET)
    v.lights((0, 0, 0), 58, 1.2)
    s.straight_view(66, (0, 0, -3))


def step_between():
    """A tall tear stands open like a curtain; many eyes look out of it."""
    a = np.linspace(-1, 1, 9)
    line = np.stack((3.5 * np.sin(2.4 * a), 0 * a, 57 * a), 1)
    v.tear(line, (0.2, 9, 16, 19.5, 20, 19, 15, 8, 0.2), lip=2.1, strands=9, seed=3, light_=4.5, size=13)
    rng = np.random.default_rng(5)
    for x, z, size, open_ in ((-3, 12, 7.0, 1.0), (7, -5, 5.6, 0.9), (-7, -13, 4.8, 1.0), (6, 27, 4.4, 0.8), (-8, 31, 3.4, 1.0), (2, -29, 4.4, 0.9), (9, 11, 3.0, 1.0), (-11, 1, 2.8, 0.8), (-2, 42, 2.6, 0.9), (-5, -39, 2.6, 0.9), (10, -20, 2.6, 1.0), (1, -14, 2.4, 0.8)):
        v.eye((x + 3.5 * np.sin(2.4 * z / 57), 9, z), (rng.normal(0, 0.12), -1, rng.normal(0, 0.1)), size, open_=open_, turn=rng.uniform(-25, 25), look=(0.10, -1, 0), glow=1.8)
    v.lights((0, 0, 0), 95, 1.3)
    light((0, -22, 0), 2.5e3, 10, v.VIOLET)
    s.straight_view(124)


def dread_whisper():
    """A small mouth has opened in the air at an enemy's ear; its shadow stands behind it, tall and with teeth."""
    f, skin = bald_head(0.95)
    s.solid("head", f, skin, (0.12, 2.0), _rotation((8, 0, 58)) * 1.35, (17, -4, -16))
    v.mouth((-7.5, -13, -13), (0.86, -0.46, 0.05), 6.2, 7.4, rings=3, count=20, long=0.50, lip=0.24, light_=5, deep=0.7, seed=5)
    rng = np.random.default_rng(3)
    v.slime(rng, ((-12, -13, -18), (-8, -16, -20), (-4, -16, -19)), (8, 12, 7), 0.9)
    for k in range(6):
        u = np.linspace(0, 1, 40)
        s.fuel_tube(np.stack((-3 + 9 * u, -15 + 0 * u, -13 + (k - 2.5) * (0.8 + 1.7 * u) + 0.7 * np.sin(9 * u + k)), 1), np.interp(u, (0, 0.4, 1), (0.2, 0.7, 0.1)), front=0.40)
    # THE SHADOW: flat black, taller than the enemy, its jaws open over it.
    g = Field((-46, 20, -62), (46, 44, 58), 0.9)
    g.add(Ball((3, 33, 25), (21, 7, 23)), 0.2)
    g.add(Ball((3, 33, -22), (31, 7, 34)), 9)
    for side in (-1, 1):
        g.add(Cone((3 + side * 24, 33, -6), (3 + side * 34, 31, 17), 6, 4), 4)
        for q in range(4):
            root = np.array((3 + side * 34 + (q - 1.5) * 2.4, 31, 18))
            g.add(Cone(root, root + ((q - 1.5) * 3.4 - side * 3, -2, 15), 2.0, 0.3), 1.2)
        g.add(Cone((3 + side * 11, 33, 42), (3 + side * 17, 33, 56), 4, 0.4), 3)
    g.cut(Ball((3, 24, 16.5), (13.5, 9, 9.5)), 0.6)
    v.lump(g, wrinkle=(1.2, 9), material=v.wet(0.75, 0.2))
    parts = v.bone()
    for k in range(20):
        b = 2 * np.pi * (k + 0.5) / 20
        root = np.array((3 + 13.0 * np.cos(b), 27.5, 16.5 + 9.0 * np.sin(b)))
        t, fc, dark = v._tooth(k % 5)
        inward = np.array((-np.cos(b) * 0.8, -0.35, -np.sin(b)))
        thing = kit.new_mesh("tooth", t * (7.0 + 1.6 * np.sin(5 * k)) @ frame(inward, (0, 1, 0)).T + root, fc)
        thing.data.materials.append(parts)
        s.known_there(thing, root=dark)
    for side in (-1, 1):
        t = np.linspace(-1, 1, 12)
        c, fc, _ = tube_mesh(np.stack((3 + side * 9 + 3.6 * t, 25.0 + 0 * t, 34 + side * 1.3 * t), 1), 1.5 * np.sqrt(np.clip(1 - t**2, 0.01, 1)), 12)
        kit.new_mesh("eye", c, fc).data.materials.append(s.light_itself((0.20, 0.07, 1.0), 6))
    s.fuel_tube(np.array(((3, 50, -30), (3, 50, 0), (3, 50, 36.0))), np.array((32, 30, 24.0)), back=0.55)
    v.lights((0, 0, 0), 90, 1.3)
    light((-6, -26, -8), 1.6e3, 5, v.VIOLET)
    s.straight_view(108, (2, 0, 0))


# the staff ------------------------------------------------------------------------------------------------------------------------------------


def gravity_well():
    """A round black throat in the floor; the floor flows into it in rings, with stones on it, and small arms stand at its rim."""
    v.hole((0, 0, -3), 44, deep=1.25, folds=11, light_=9, seed=2, rim=0.12)

    def flow(x, y):
        r, b = np.hypot(x, y), np.arctan2(y, x)
        return np.where(r < 47, -14 * np.clip((47 - r) / 6, 0, 1) ** 2, 0) + 3.0 * np.sin(3 * b + r / 4.6) * np.exp(-(((r - 60) / 26) ** 2))
    v.floor((0, 0), (125, 115), extra=flow, slime_=lambda x, y: np.clip(1.35 - np.hypot(x, y) / 82 + 0.30 * np.sin(3 * np.arctan2(y, x) + np.hypot(x, y) / 4.6), 0, 1), step=0.8, cell=16, open_=lambda x, y: 1.0 * (np.hypot(x, y) < 45))
    rng = np.random.default_rng(3)
    b, r = rng.uniform(0, 2 * np.pi, 44), rng.uniform(46, 96, 44)
    s.put_rocks(rng, np.stack((r * np.cos(b), r * np.sin(b), 3 + 0 * r), 1), rng.uniform(1.6, 5.4, 44), v.void_stone())
    for k in range(7):
        q = 2 * np.pi * (k + 0.3) / 7
        way = np.array((np.cos(q), np.sin(q), 0))
        aside = np.array((-np.sin(q), np.cos(q), 0)) * rng.choice((-1, 1))
        tall = rng.uniform(19, 33)
        v.arm((way * 35 + (0, 0, -9), way * 44 + (0, 0, tall * 0.45), way * 49 + aside * 4 + (0, 0, tall * 0.92), way * 53 + aside * 12 + (0, 0, tall), way * 52 + aside * 17 + (0, 0, tall * 0.75)), 4.4, inward=way, count=70, seed=k)
    v.lights((0, 0, 0), 125, 1.5, 0.8, 0.25)
    s.straight_view(158, (0, 0, -6), 48)


def crush():
    """A half clear black ball shrinks round enemies and presses them into a heap."""
    middle = np.array((0.0, 0, 0))
    for (x, y, z), turn, tilt in (((-9, 0, -33), 60, 14), ((10, 5, -35), -50, -16), ((1, -9, -39), 5, 4)):
        v.dark_body("bound", _rotation((0, tilt, 0)) @ _rotation((0, 0, turn)), (x, y, z), 0.50, 2.4)
    n = kit.Nodes("half_clear")
    turned = n.tree.nodes.new("ShaderNodeLayerWeight")
    turned.inputs["Blend"].default_value = 0.45
    fine = n.noise(7, 5, 0.6)
    n.set(Base_Color=(0.010, 0.008, 0.016), Roughness=0.06, Specular_IOR_Level=0.9, Normal=n.bump(fine, 0.5), Alpha=n.fit(turned.outputs["Facing"], 0.10, 0.85, 0.26, 1.0), Emission_Color=v.VIOLET, Emission_Strength=n.fit(turned.outputs["Facing"], 0.35, 0.95, 0.0, 0.55))
    q = np.linspace(-1, 1, 70)
    c, f, _ = tube_mesh(middle + q[:, None] * (0, 0, 36.0), 36.0 * np.sqrt(np.clip(1 - q**2, 0.0004, 1)), 90)
    c = c * (1 + 0.035 * noise(c, 15, 4) + 0.012 * noise(c, 5, 6))[:, None]
    ball = kit.new_mesh("ball", c, f)
    ball.data.materials.append(n.material)
    # FINGERS OF PRESSURE: ridges that run in to its poles.
    a = np.linspace(0, 2 * np.pi, 140)
    for r, y, thick, strong in ((44, 20, 1.0, 0.35), (51, 26, 0.8, 0.20)):
        s.fuel_tube(np.stack((r * np.cos(a), y + 0 * a, r * np.sin(a)), 1), thick * (1 + 0.6 * np.sin(2 * a)), back=strong)
    rng = np.random.default_rng(5)
    for k in range(16):
        b = 2 * np.pi * (k + rng.uniform(-0.2, 0.2)) / 16
        way = np.array((np.cos(b), 0, np.sin(b)))
        corners, faces = s.hull(shapes.spike(rng, rng.uniform(9, 17), rng.uniform(1.0, 1.9)), 0.0)
        kit.new_mesh("push", corners @ frame(-way, (0, 1, 0)).T + way * rng.uniform(51, 58), faces, smooth=False).data.materials.append(v.shard_stuff(2.2))
    light((0, -8, 0), 5e3, 8, v.VIOLET)
    v.lights((0, 0, 0), 90, 1.4)
    s.straight_view(116)


def no_way_out():
    """Walls of black skin rise in a ring and fold over a crowd like a sack that is being drawn shut."""
    rng = np.random.default_rng(6)
    a = np.linspace(0, 2 * np.pi, 200)
    gap = np.radians(-90)
    q = np.linspace(0, 1, 60)
    net = []
    for u in q:
        r = np.interp(u, (0, 0.15, 0.45, 0.72, 0.88, 1), (62, 58, 54, 38, 13, 21))
        z = np.interp(u, (0, 0.15, 0.45, 0.72, 0.88, 1), (-3, 12, 46, 73, 88, 106))
        fold = 1 + (0.03 + 0.17 * u) * (0.6 * np.sin(13 * a + 1.1) + 0.4 * np.sin(21 * a + 2 * u))
        net.append(np.stack((r * fold * np.cos(a), r * fold * np.sin(a), z + 2.5 * np.sin(7 * a) * u), 1))
    net = np.array(net)
    # A SLIT IN FRONT is still open.
    off = np.abs((a - gap + np.pi) % (2 * np.pi) - np.pi)
    wide = np.interp(q, (0, 0.05, 0.4, 0.70, 0.80), (0.56, 0.58, 0.46, 0.12, 0.0))
    push = np.clip(1 - off[None] / np.maximum(wide[:, None], 1e-3), 0, 1) * (wide[:, None] > 0.01)
    k = np.arange(60 * 200).reshape(60, 200)
    faces = np.stack((k[:-1, :-1], k[:-1, 1:], k[1:, 1:], k[1:, :-1]), -1).reshape(-1, 4)
    faces = faces[(push.reshape(-1)[faces] <= 0).all(1)]
    skin = kit.new_mesh("sack", net.reshape(-1, 3), faces)
    skin.modifiers.new("thick", "SOLIDIFY").thickness = 2.4
    skin.data.materials.append(v.wet(1.3))
    for side in (-1, 1):
        b = gap + side * wide[:48]
        r = np.interp(q[:48], (0, 0.15, 0.45, 0.72, 0.88), (62, 58, 54, 38, 13))
        z = np.interp(q[:48], (0, 0.15, 0.45, 0.72, 0.88), (-3, 12, 46, 73, 88))
        p = np.stack((r * np.cos(b), r * np.sin(b), z), 1)
        w = 2.6 * (1 + 0.3 * noise(p, 7, 2 + side))
        c, f, _ = tube_mesh(p, w, 14)
        kit.new_mesh("seam", c, f).data.materials.append(v.wet())
    for i in range(6, 40, 4):
        b = wide[i]
        r = np.interp(q[i], (0, 0.15, 0.45, 0.72, 0.88), (62, 58, 54, 38, 13))
        z = np.interp(q[i], (0, 0.15, 0.45, 0.72, 0.88), (-3, 12, 46, 73, 88))
        v.thread((r * np.cos(gap - b), r * np.sin(gap - b), z), (r * np.cos(gap + b), r * np.sin(gap + b), z + rng.uniform(-5, 5)), 1.0, 3, i)
    for x, y, turn in ((-14, -6, 25), (15, -4, -20), (0, 16, 0)):
        v.dark_body("stands", _rotation((0, 0, turn)), (x, y, 0), 0.44, 2.2)
    v.floor((0, 0), (110, 95), slime_=lambda x, y: 1.2 * np.exp(-(((np.hypot(x, y) - 64) / 9) ** 2)), step=0.9)
    light((0, 12, 44), 2.0e4, 14, v.VIOLET)
    v.lights((0, 0, 45), 120, 1.3)
    s.straight_view(152, (0, 0, 45), 9)


def fold_space():
    """The stone floor folds up like paper; someone steps from one side of the fold to the other."""
    rng = np.random.default_rng(4)
    # THE LINE OF THE FOLDED FLOOR, seen from the side: level, up a steep wall, over a sharp crest, down again.
    line = spline(np.array(((-112, -24), (-66, -25), (-38, -22), (-20, 6), (-9, 47), (0, 60), (9, 47), (20, 6), (38, -22), (66, -25), (112, -24.0))), 260)
    y = np.linspace(-46, 60, 130)
    x = np.repeat(line[:, 0][None], 130, 0) + 4.0 * np.sin(y / 17)[:, None]
    z = np.repeat(line[:, 1][None], 130, 0) + 2.0 * np.sin(y / 23 + 1)[:, None]
    gone = np.r_[0, np.cumsum(np.hypot(*np.diff(line, axis=0).T))]
    flat = np.stack((np.repeat(gone[None], 130, 0), np.repeat(y[:, None], 260, 1)), -1)
    sites = rng.uniform((0, -46), (gone[-1], 60), (150, 2))
    _, border, _, _ = shapes.near_piece(flat[..., 0], flat[..., 1], sites)
    gap = np.clip(1 - border / 0.7, 0, 1)
    n = v.void_stone()
    thing = s.ground(x, np.repeat(y[:, None], 260, 1), z - 1.6 * gap, n, deep=gap, hot=gap * np.exp(-((np.abs(gone - gone[-1] / 2)[None] / 32) ** 2)) * 0.55, slime=0 * x, fuel_back=0 * x, fuel_front=0 * x, gone=0 * x)
    thing.modifiers.new("thick", "SOLIDIFY").thickness = -4.0
    things, _ = person("low", _rotation((0, 0, 72)))
    for thing in things:
        thing.matrix_world = kit.Matrix.Translation((-15, -52, 21)) @ kit.Matrix.Rotation(np.radians(-16), 4, "Y") @ kit.Matrix.Scale(0.36, 4) @ thing.matrix_world
    for k, (q, off) in enumerate(((196, -14), (206, 14), (222, -4))):
        spot = np.array((line[q, 0], off - 26, line[q, 1] + 1))
        v.dark_body("crouches", _rotation((0, 38 - 14 * k, 0)) @ _rotation((0, 0, 70)), spot, 0.30, 2.2)
        v.thread(spot + (0, 0, 8), (line[150, 0], off - 26, line[150, 1]), 0.8, 2, k)
    light((0, -10, -6), 1.6e4, 10, v.VIOLET)
    v.lights((0, 0, 10), 110, 1.4)
    s.straight_view(142, (0, 0, 12), 15)


def glass_shard(rng, long, wide):
    """A long flat splinter like broken glass, its point at +z."""
    many = 7
    a = np.sort(rng.uniform(0, 2 * np.pi, many))
    ring = np.stack((np.cos(a) * wide, np.sin(a) * wide * 0.30, rng.uniform(-0.12, 0.12, many) * long), 1)
    top, low = np.array((rng.uniform(-0.2, 0.2) * wide, 0, long * 0.62)), np.array((rng.uniform(-0.3, 0.3) * wide, 0, -long * 0.38))
    corners = np.vstack((ring, top, low))
    faces = [(k, (k + 1) % many, many) for k in range(many)] + [((k + 1) % many, k, many + 1) for k in range(many)]
    return corners, faces


def black_glass():
    """A shard's stuff: black all over, violet only where one looks along its face."""
    n = kit.Nodes("black_glass")
    turned = n.tree.nodes.new("ShaderNodeLayerWeight")
    turned.inputs["Blend"].default_value = 0.35
    fine = n.noise(3, 5, 0.6)
    n.set(Base_Color=n.mix((0.006, 0.005, 0.009), (0.030, 0.026, 0.040), n.fit(fine, 0.35, 0.65)), Roughness=0.10, Specular_IOR_Level=0.95, Normal=n.bump(fine, 0.12), Emission_Color=v.VIOLET, Emission_Strength=n.fit(turned.outputs["Facing"], 0.45, 0.95, 0.0, 1.6))
    return n.material


def shard_rain():
    """Black shards like broken glass hang in a fan behind a shoulder, their points forward; the first one flies."""
    rng = np.random.default_rng(12)
    person("across", _rotation((0, 0, 168)), (-6, -10, -112))
    stuff = black_glass()
    for k in range(11):
        a = np.radians(158 - 13.6 * k)
        r = 44 + 4 * (k % 2)
        spot = np.array((-4 + r * np.cos(a), 14 - 4 * (k % 2), 6 + r * 0.92 * np.sin(a)))
        way = np.array((np.cos(a) * 0.42, 0.30, np.sin(a) * 0.9 + 0.1))
        c, f = glass_shard(rng, rng.uniform(27, 34), rng.uniform(4.2, 5.6))
        kit.new_mesh("shard", c @ frame(way, (np.sin(a), 0.3, -np.cos(a))).T + spot, f, smooth=False).data.materials.append(stuff)
        s.fuel_tube(np.stack((spot - way * 13, spot, spot + way * 19)) + (0, 9, 0), np.array((4.5, 7.5, 1.5)), back=0.75)
    way = np.array((0.86, -0.42, 0.10))
    spot = np.array((26.0, -52, 6))
    c, f = glass_shard(rng, 40, 5.4)
    kit.new_mesh("shard", c @ frame(way, (0.2, 0.3, 0.9)).T + spot, f, smooth=False).data.materials.append(stuff)
    t = np.linspace(0, 1, 40)
    s.fuel_tube(spot - way * (14 + 34 * t)[:, None], np.interp(t, (0, 1), (2.4, 0.1)), back=0.6, front=0.25)
    v.lights((0, 0, 10), 100, 1.5, 0.8)
    s.straight_view(126, (-1, 0, 8))


# the whip -------------------------------------------------------------------------------------------------------------------------------------


def grasping_dark():
    """Many arms as high as a waist come up out of the floor and feel round; two have caught an enemy."""
    rng = np.random.default_rng(7)
    v.dark_body("bound", _rotation((0, 0, 12)), (4, 4, -4), 0.60, 1.9)
    middle = np.array((4.0, 4, 34))
    for k, (x, y, side) in enumerate(((-21, -12, 1), (27, -8, -1))):
        a = np.linspace(0, 1, 9)
        b = (np.pi if side > 0 else 0.0) + side * 3.6 * np.pi * a * 0.62
        ring = middle + np.stack((15.5 * np.cos(b), 15.5 * np.sin(b) - 1, -8 + 24 * a + 6 * k), 1)
        v.arm(np.vstack(((x, y, -6), (x * 1.18, y, 12), ring)), 5.4, tip=0.12, inward=middle, count=130, seed=k)
    spots = [(-50, -14), (-39, 22), (-24, 38), (18, 40), (42, 20), (54, -16), (-34, -34), (6, -38), (36, -36), (-62, 14), (64, 14), (-8, -26)]
    for k, (x, y) in enumerate(spots):
        tall = rng.uniform(40, 66) * (1.0 if y > 0 else 0.70)
        bend = rng.uniform(-15, 15) - 0.16 * x
        v.arm(((x, y, -6), (x - 0.25 * bend, y, tall * 0.36), (x + 0.45 * bend, y - 3, tall * 0.72), (x + bend, y - 6, tall), (x + bend * 1.8, y - 8, tall * 1.06), (x + bend * 2.2 + 3 * np.sign(bend), y - 8, tall * 0.88)), rng.uniform(4.6, 6.2), inward=(np.sign(bend) or 1.0, -0.5, 0), count=90, seed=k + 9)
    v.floor((0, 0), (110, 85), slime_=lambda x, y: np.max([1.25 * np.exp(-(((x - a) ** 2 + (y - b) ** 2) / 90)) for a, b in spots], axis=0), step=0.7)
    v.lights((0, 0, 28), 110, 1.35)
    light((0, 26, 14), 1.2e4, 12, v.VIOLET)
    s.straight_view(134, (0, 0, 28), 16)


def crack_together():
    """The lash has split into many black arms which slam enemies against one another."""
    for x, z, turn, tilt in ((-15, -34, 62, 20), (17, -33, -62, -20), (2, -49, 0, 0)):
        v.dark_body("bound", _rotation((0, tilt, 0)) @ _rotation((0, 0, turn)), (x, 4, z), 0.58, 3.4)
    root = np.array((-60.0, -12, 48))
    rng = np.random.default_rng(3)
    v.arm((root + (-12, 0, 6), root, root + (15, 0, -7)), 9, tip=0.80, inward=(0, 0, -1), count=50, seed=1)
    for k, ((x, z), r, turns) in enumerate((((-13, 2), 14, 1.5), ((16, 3), 14, 1.5), ((1, -20), 15, 1.35), ((2, 14), 17, 0.8))):
        a = np.linspace(0, 1, 10)
        b = np.radians(120) - 2 * np.pi * turns * a
        ring = np.array((x, 3, z)) + np.stack((r * np.cos(b), -r * 0.95 * np.abs(np.sin(b / 2 + 0.4)) - 1, r * 0.8 * np.sin(b) - 5 * a), 1)
        v.arm(np.vstack((root + (12, 0, -6 + 2 * k), root * 0.45 + ring[0] * 0.55 + (0, -7, 9 - 6 * k), ring)), 5.4, tip=0.12, inward=(x, 3, z), count=130, seed=k)
    v.splash(rng, (1, -12, 0), [(np.cos(b), -0.5, np.sin(b)) for b in np.linspace(0, 2 * np.pi, 19)], 26, 1.3, fall=0.1)
    s.fuel_tube(np.array(((0, 20, -6), (0, 20, 0), (0, 20, 6.0))), np.full(3, 21.0), back=0.95)
    v.lights((0, 0, 0), 90, 1.8, 0.9)
    s.straight_view(116, (-4, 0, 2))


def many_arms():
    """Arms twice as tall as a man stand in a ring round a small figure and beat down outward."""
    rng = np.random.default_rng(5)
    things, _ = person("raises", _rotation((0, 0, 0)))
    for thing in things:
        thing.matrix_world = kit.Matrix.Scale(0.36, 4) @ thing.matrix_world
    for k in range(9):
        b = 2 * np.pi * (k + 0.5) / 9 - np.pi / 2
        way = np.array((np.cos(b), 0.8 * np.sin(b), 0))
        front = np.sin(b) < -0.4
        tall = rng.uniform(104, 128) * (0.62 if front else 1.0)
        out = rng.uniform(30, 48)
        v.arm((way * 34 + (0, 0, -8), way * 37 + (0, 0, tall * 0.35), way * 33 + (0, 0, tall * 0.70), way * 42 + (0, 0, tall * 0.98), way * (42 + out * 0.62) + (0, 0, tall * 0.92), way * (42 + out) + (0, 0, tall * 0.60)), 8.4 if not front else 6.6, tip=0.10, inward=way, count=120, seed=k)
    v.floor((0, 0), (125, 100), slime_=lambda x, y: 1.2 * np.exp(-(((np.hypot(x, y / 0.8) - 35) / 9) ** 2)), step=0.8)
    light((0, -12, 40), 8e3, 10, v.VIOLET)
    light((0, 60, 50), 2.6e4, 20, v.VIOLET)
    v.lights((0, 0, 55), 130, 1.35)
    s.straight_view(170, (0, 0, 54), 11)


def dragged_under():
    """One thick arm has taken someone round the waist and draws them down into a hole."""
    v.hole((0, 0, 0), 34, deep=1.3, folds=9, light_=8, seed=5, rim=0.14)

    def edge(x, y):
        r = np.hypot(x, y)
        return np.where(r < 42, -12 * np.clip((42 - r) / 6, 0, 1) ** 2, 0) + 1.6 * np.cos(r / 4.0) * np.exp(-(((r - 50) / 16) ** 2))
    v.floor((0, 0), (110, 90), extra=edge, slime_=lambda x, y: 1.3 - np.hypot(x, y) / 62, step=0.8)
    person("raises", _rotation((0, 0, -8)), (0, -2, -58))
    middle = np.array((0.0, -2, 46))
    a = np.linspace(0, 1, 14)
    b = np.radians(-10) - 2 * np.pi * 1.35 * a
    ring = middle + np.stack((np.interp(a, (0, 1), (27, 24)) * np.cos(b), np.interp(a, (0, 1), (23, 21)) * np.sin(b), -9 + 21 * a), 1)
    v.arm(np.vstack(((14, 6, -40), (31, 2, -14), (35, -1, 14), ring)), 9.6, tip=0.20, inward=middle, count=190, seed=2)
    light((0, -20, 0), 6e3, 12, v.VIOLET)
    v.lights((0, 0, 40), 115, 1.35)
    s.straight_view(152, (0, 0, 47), 20)


def snatch():
    """A ring of arms closes over enemies like the fingers of a hand."""
    for x, y, turn in ((-10, 0, 40), (12, 4, -35), (1, -8, 5)):
        v.dark_body("crouches", _rotation((0, 0, turn)), (x, y, 0), 0.50, 1.9)
    for k, deg in enumerate((-158, -122, -60, -22, 24, 90, 156)):
        b = np.radians(deg)
        way = np.array((np.cos(b), np.sin(b), 0))
        front = np.sin(b) < -0.5
        v.arm((way * 42 + (0, 0, -8), way * 53 + (0, 0, 22), way * 51 + (0, 0, 50), way * 34 + (0, 0, 70), way * 14 + (0, 0, 70), way * 5 + (0, 0, 60 - 2 * k % 5)), 8.6 if not front else 6.4, tip=0.09, inward=(0, 0, 26), count=120, seed=k)
    v.floor((0, 0), (110, 90), slime_=lambda x, y: 1.25 * np.exp(-(((np.hypot(x, y) - 44) / 9) ** 2)), step=0.8)
    light((0, 0, 40), 5e3, 8, v.VIOLET)
    v.lights((0, 0, 32), 105, 1.35)
    s.straight_view(142, (0, 0, 33), 13)


# the warhammer --------------------------------------------------------------------------------------------------------------------------------


def weight():
    """The hammer's head has become one large black lump that drips."""
    way = np.array((0.46, 0.0, 0.89))
    turn = frame(way, (0.86, -0.25, -0.44))
    place = np.array((13.0, 0, 20))   # the head lies at the hammer's own zero, its shaft runs to -112
    head, iron, shaft = shapes.hammer()[:3]
    s.solid("shaft", shaft, s.leather((0.050, 0.030, 0.020), (0.20, 0.13, 0.09)), (0.04, 2.0), turn, place)
    s.solid("iron", iron, s.black_steel(1.8), (0.03, 1.4), turn, place)
    c, _ = kit.quads_of(head)
    middle = c.mean(0)
    s.solid("head", head, s.black_steel(2.4), (0.05, 1.6), turn, place)
    rng = np.random.default_rng(4)
    f = Field(middle - (40, 36, 34), middle + (40, 36, 34), 0.85)
    f.add(Ball(middle + (0, 0, 1), (25, 20, 19)), 0.2)
    for _ in range(22):
        w = rng.normal(0, 1, 3)
        w /= np.linalg.norm(w)
        f.add(Ball(middle + w * (20, 16, 15), rng.uniform(5, 11)), 6)
    v.lump(f, turn=turn, place=place, wrinkle=(1.3, 8), material=v.wet(1.15))
    at = place + turn @ middle
    low = [at + (x, -9, -13 - 0.012 * x * x + rng.uniform(-3, 0)) for x in (-20, -13, -5, 3, 11, 19)]
    v.slime(rng, low, (18, 34, 24, 42, 29, 16), 3.0)
    light(at + (26, 22, -20), 1.0e4, 10, v.VIOLET)
    v.lights((0, 0, 0), 95, 1.4)
    s.straight_view(118, (2, 0, -2))


def crooked_cracks(rng, many, reach, wide):
    """Deep crooked cracks from the middle outward: (their lines, how far each place is inside one)."""
    lines = []
    for k in range(many):
        a = 2 * np.pi * k / many + rng.uniform(-0.18, 0.18)
        r = np.linspace(4, reach * rng.uniform(0.85, 1.05), 11)
        off = np.r_[0, np.cumsum(rng.normal(0, 4.6, 10))] * np.linspace(0, 1, 11)
        lines.append(np.stack((r * np.cos(a) - off * np.sin(a), r * np.sin(a) + off * np.cos(a)), 1))

    def inside(x, y):
        out = 0 * x
        for p in lines:
            for i, (a, b) in enumerate(zip(p[:-1], p[1:], strict=True)):
                d = b - a
                t = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1]) / (d @ d + 1e-9), 0, 1)
                q = (i + t) / 10
                w = wide * np.interp(q, (0, 0.25, 0.6, 1), (0.8, 1.15, 0.9, 0.05))
                out = np.maximum(out, np.clip(1.5 - np.hypot(x - a[0] - t * d[0], y - a[1] - t * d[1]) / np.maximum(w, 0.05), 0, 1))
        return out
    return lines, inside


def fault():
    """Deep crooked cracks run out to all sides, and eyes stand open in them."""
    rng = np.random.default_rng(11)
    lines, inside = crooked_cracks(rng, 7, 88, 9.5)
    v.floor((0, 0), (125, 112), extra=lambda x, y: -19 * np.clip(inside(x, y), 0, 1) ** 0.7, slime_=lambda x, y: inside(x, y) * 1.3, step=0.7, cell=15)
    for p in lines:
        for i, size in ((3, 7.4), (6, 5.8), (8, 3.8)):
            spot = np.array((*p[i], -6.5))
            along = p[i + 1] - p[i - 1]
            v.eye(spot, (0.04, -0.30, 1), size * rng.uniform(0.88, 1.08), open_=0.95, turn=np.degrees(np.arctan2(along[1], along[0])) % 180, look=(0, -0.62, 0.8), glow=1.6)
        light((*p[5], -5), 1.6e3, 4, v.VIOLET)
    v.lights((0, 0, 0), 130, 1.2, 0.3)
    kit.camera((0, -190, 330), (0, -4, 0), 26)


def fallen_moon():
    """A black moon full of holes comes down, one huge eye open in it; its shadow is already on the floor."""
    rng = np.random.default_rng(9)
    f = Field((-46, -46, -46), (46, 46, 46), 1.0)
    f.add(Ball((0, 0, 0), 39.0), 0.2)
    eye_way = np.array((-0.06, -0.94, -0.33))
    eye_way /= np.linalg.norm(eye_way)
    for _ in range(46):
        w = rng.normal(0, 1, 3)
        w /= np.linalg.norm(w)
        if w @ eye_way > 0.70 or w[1] > 0.5:
            continue
        r = rng.uniform(3.0, 8.6)
        f.add(Ball(w * 38.2, r * 1.28), 2.5)
        f.cut(Ball(w * (40.5 + 0.1 * r), (r, r, r)), 1.0)
    f.cut(Ball(eye_way * 41, 18.5), 2.0)
    n = kit.Nodes("moon")
    fine, wide = n.noise(1.6, 7, 0.7), n.noise(13, 5, 0.6)
    n.set(Base_Color=n.mix((0.018, 0.016, 0.021), (0.105, 0.098, 0.115), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.55), n.math("MULTIPLY", fine, 0.45)), 0.36, 0.64)), Roughness=0.42, Specular_IOR_Level=0.6, Normal=n.bump(fine, 0.4))
    at = np.array((0.0, 0, 16))
    s.solid("moon", f, n.material, (1.0, 5), np.eye(3), at)
    v.eye(at + eye_way * 25.5, eye_way, 16.5, open_=0.98, look=(-0.02, -0.90, -0.42), glow=1.9, slit=0.18)

    def shadow(x, y):
        return np.clip((44 - np.hypot(x, y + 2)) / 14, 0, 1)
    v.floor((0, 0), (120, 90), level=-50, slime_=lambda x, y: 0.9 * shadow(x, y), extra=lambda x, y: -5 * shadow(x, y) + 2.0 * np.cos(np.hypot(x, y) / 4) * np.exp(-(((np.hypot(x, y) - 48) / 10) ** 2)), step=0.8)
    s.fuel_tube(np.array(((0, 44, 16), (0, 45, 18), (0, 46, 20.0))), np.array((38, 41, 36.0)), back=0.30)
    light(at + eye_way * 58, 5e3, 6, v.VIOLET)
    v.lights((0, 0, 5), 110, 1.4)
    s.straight_view(130, (0, 0, -1), 9)


def gravity_drop():
    """Someone falls much too fast, the hammer first; below, the floor sinks in rings."""
    things, grips = person("overhead", _rotation((0, 0, 0)))
    tip = kit.Matrix.Translation((8, 0, 104)) @ kit.Matrix.Rotation(np.radians(152), 4, "Y") @ kit.Matrix.Scale(0.44, 4) @ kit.Matrix.Translation((0, 0, -100))
    for thing in things:
        thing.matrix_world = tip @ thing.matrix_world
    hold = np.array(tip @ kit.Vector(tuple((grips["r"][1] + grips["l"][1]) / 2)))
    head, iron, shaft = shapes.hammer()[:3]
    c, _ = kit.quads_of(head)
    way = np.array((-0.16, 0, -0.99))
    turn = frame(way, (0.95, -0.25, -0.15)) * 0.80
    place = hold - turn @ np.array((-2.0, 0, -76))   # the hands hold the shaft far from the head
    s.solid("head", head, s.black_steel(2.8), (0.05, 1.6), turn, place)
    s.solid("iron", iron, s.black_steel(2.0), (0.03, 1.4), turn, place)
    s.solid("shaft", shaft, s.leather((0.050, 0.030, 0.020), (0.20, 0.13, 0.09)), (0.04, 2.0), turn, place)
    end = place + turn @ np.array((0, 0, c[:, 2].mean()))
    # THE AIR it tears along: black streaks that go up, violet close behind it.
    rng = np.random.default_rng(3)
    for _ in range(22):
        x = end[0] + rng.uniform(-34, 34)
        t = np.linspace(0, 1, 30)
        start = end[2] - 6 + 0.030 * (x - end[0]) ** 2 + rng.uniform(0, 26)
        s.fuel_tube(np.stack((x + 0 * t + 0.15 * (x - end[0]) * t, 16 + rng.uniform(-8, 8) + 0 * t, start + rng.uniform(40, 78) * t), 1), np.interp(t, (0, 0.2, 1), (0.1, rng.uniform(0.5, 1.4), 0.05)), back=0.55)
    a = np.linspace(-1, 1, 60)
    s.fuel_tube(np.stack((end[0] + 24 * a, -9 + 0 * a, end[2] - 11 + 19 * a**2), 1), 1.3 * (1 - a**2) + 0.15, back=0.8, line=0.35)

    def rings(x, y):
        r = np.hypot(x - end[0], y)
        step = np.floor(r / 11 + 0.5 * noise(np.stack((x, y, 0 * x), -1), 9, 3) * 0.5)
        return -np.interp(step, (0, 1, 2, 3, 4, 5, 6), (27, 21, 15.5, 10, 5.5, 2, 0))
    v.floor((end[0], 0), (118, 90), extra=rings, slime_=lambda x, y: 1.2 * np.exp(-((np.hypot(x - end[0], y) / 17) ** 2)), step=0.7, cell=12)
    v.lights((0, 0, 40), 115, 1.6, 0.8, 0.5)
    s.straight_view(158, (2, 0, 46), 21)


def dent():
    """A smooth round hollow in the stone floor, with black slime at its bottom; nothing is broken."""
    def bowl(x, y):
        r = np.hypot(x, y)
        return np.where(r < 62, -np.sqrt(np.clip(74**2 - r**2, 0, None)) + np.sqrt(74**2 - 62.0**2), 0) * 0.98 + 2.6 * np.exp(-(((r - 65) / 6.0) ** 2))

    def runs(x, y):
        # IT HAS RUN DOWN the wall of the hollow in streams of unequal length.
        r, a = np.hypot(x, y), np.arctan2(y, x)
        long = 40 + 26 * noise(np.stack((7 * np.cos(a), 7 * np.sin(a), 0 * a), -1), 1.6, 4)
        return np.clip((long - r) / 3, 0, 1)
    v.floor((0, 0), (135, 120), extra=bowl, step=0.8, cell=17, crack=0.35, slime_=runs)
    # THE SLIME is level and shines.
    x, y = s.grid((-46, -46), (46, 46), 0.6)
    r = np.hypot(x, y) + 2.6 * noise(np.stack((x, y, 0 * x), -1), 12, 6)
    s.ground(x, y, -28.5 + 0.5 * noise(np.stack((x, y, 0 * x), -1), 9, 2) - 7 * np.clip((r - 34) / 6, 0, 1), v.wet(1.2, 0.10), fuel_back=0 * x, fuel_front=0 * x, gone=0 * x)
    for x0, y0, size in ((-9, 4, 6.0), (12, -5, 4.4), (3, 13, 3.2), (-16, -9, 2.8)):
        q = np.linspace(-0.2, 1, 12)
        c, f, _ = tube_mesh(np.array((x0, y0, -28.6)) + np.outer(q, (0, 0, size * 0.75)), size * np.sqrt(np.clip(1 - np.clip(q, 0, 1) ** 2, 0.01, 1)), 24)
        kit.new_mesh("bubble", c, f).data.materials.append(v.wet(1.2, 0.05))
    light((10, 30, 6), 1.6e4, 5, v.VIOLET)
    v.lights((0, 0, 0), 140, 2.9, 0.35, 0.12)
    s.straight_view(150, (0, 0, -8), 35)


# the aura -------------------------------------------------------------------------------------------------------------------------------------


def feeding_dark():
    """A ring of closed mouths in the floor; the nearest one has opened and swallows a dead enemy."""
    v.mouth((0, -14, 2), (0, -0.42, 0.90), 34, 27, rings=4, count=32, long=0.42, lip=0.18, light_=6, deep=1.2, seed=3)
    v.dark_body("pierced", _rotation((158, 0, 0)) @ _rotation((0, 0, 30)), (5, -6, 58), 0.66, 3.0)
    rng = np.random.default_rng(6)
    skin = v.wet()
    for k in range(6):
        b = np.radians(8 + 33 * k)
        spot = np.array((84 * np.cos(b), 12 + 62 * np.sin(b), 1.5))
        f = Field((-15, -11, -6), (15, 11, 9), 0.5)
        f.add(Ball((0, 0, 0), (12.5, 8.0, 5.4)), 0.3)
        f.cut(Tube(np.stack((np.linspace(-9.5, 9.5, 20), 1.1 * np.sin(np.linspace(0, 5, 20)), 5.6 - 0.020 * np.linspace(-9.5, 9.5, 20) ** 2), 1), 1.0), 0.8)
        turn = _rotation((22, 0, rng.uniform(-14, 14)))
        v.lump(f, turn=turn, place=spot, wrinkle=(0.7, 4), material=skin)
        for q in range(9):
            x = -8 + 2 * q
            t, fc, dark = v._tooth(q % 5)
            thing = kit.new_mesh("tooth", t * 4.4 @ frame((0, 0.4 * (-1) ** q, 0.8), (1, 0, 0)).T @ turn.T + spot + turn @ np.array((x, -0.9 * (-1) ** q, 3.2 - 0.02 * x * x)), fc)
            thing.data.materials.append(v.bone())
            s.known_there(thing, root=dark)
    v.floor((0, 14), (135, 105), slime_=lambda x, y: 1.2 * np.exp(-(((np.hypot(x / 84, (y - 12) / 62) - 1) / 0.13) ** 2)) + 1.2 * np.exp(-((np.hypot(x / 44, (y + 14) / 40)) ** 4)), step=0.9)
    v.lights((0, 0, 18), 135, 1.7, 0.8, 0.2)
    s.straight_view(160, (0, 0, 17), 36)


PICTURES = {k.__name__: k for k in (unmaking, null_bolt, silence, step_between, dread_whisper, gravity_well, crush, no_way_out, fold_space, shard_rain, grasping_dark, crack_together, many_arms, dragged_under, snatch,
                                    weight, fault, fallen_moon, gravity_drop, dent, feeding_dark)}
