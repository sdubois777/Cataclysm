"""The pictures of the skill bar for the Void's Greatsword, Dagger, Spear and Fist. `skillpic_scenes.py` renders them; `skillpic_slime.py` has what
they are put together from.
"""

from __future__ import annotations

import numpy as np
import skillpic_scenes as s
import skillpic_shapes as shapes
import skillpic_slime as v
from field import Ball, Cone, Field, Tube, _rotation, noise, spline, tube_mesh
from skillpic_demonic import frame, kit, light, only_near, person
from skillpic_demonic_b import blade
from skillpic_grave import sheet

DAGGER_LONG = 34.0


def body_points(things):
    return np.concatenate([s.as_it_is(k) for k in things])


def front_of(things, x, z, near=3.0):
    """The foremost place of a body seen from the front at (x, z)."""
    c = body_points(things)
    c = c[np.hypot(c[:, 0] - x, c[:, 2] - z) < near]
    return c[np.argmin(c[:, 1])]


# the greatsword -------------------------------------------------------------------------------------------------------------------------------


def swallowed_light():
    """Eyes stand open along the flat of a broad blade, one after another."""
    way = np.array((0.66, 0.0, 0.75))
    turn = frame(way, (0.75, -0.10, -0.66))
    place = np.array((-49.0, 0, -52))
    blade(shapes.greatsword(), turn, place, 1.0, bright=1.7)
    # THE FLESH that holds the eyes has grown along the blade.
    line = np.array([place + turn @ np.array((0.5 * np.sin(z / 6), -1.3, z)) for z in np.linspace(33, 128, 60)])
    c, f, _ = tube_mesh(line, 3.0 * np.interp(np.linspace(0, 1, 60), (0, 0.1, 0.8, 1), (0.4, 1, 0.85, 0.1)) * (1 + 0.35 * noise(line, 6, 2)), 18, 0.6)
    kit.new_mesh("flesh", c, f).data.materials.append(v.wet())
    for k, (z, size, open_) in enumerate(((43, 5.2, 1.0), (57.5, 6.3, 1.0), (73.5, 6.8, 1.0), (89.5, 5.9, 0.95), (103, 4.6, 0.75), (113.5, 3.5, 0.40))):
        v.eye(place + turn @ np.array((0.4 * (-1) ** k, -2.2, z)), (0, -1, 0.06), size, open_=open_, turn=-41 + 4 * (-1) ** k, look=(-0.10, -1, 0.05), glow=1.3)
    rng = np.random.default_rng(3)
    v.slime(rng, [place + turn @ np.array((4.0, -1, z)) for z in (39, 52, 66, 80, 97)], (9, 14, 11, 15, 8), 1.1)
    v.lights((0, 0, 0), 85, 1.0)
    s.straight_view(98, (2, 0, 0))


def erasure():
    """One wide tear lies across the air, bent like the swing that made it; its corners are already closing."""
    a = np.radians(np.linspace(158, 22, 9))
    line = np.stack((56 * np.cos(a) * 0.98, 0 * a, 30 * np.sin(a) - 23), 1) @ _rotation((0, 12, 0)).T
    v.tear(line, (0.2, 3.0, 8.5, 12.0, 12.6, 10.0, 6.0, 2.0, 0.2), lip=1.35, strands=15, seed=3, light_=7, size=11)
    v.lights((0, 0, 0), 80, 1.1)
    s.straight_view(112, (0, 0, -2))


def collapse():
    """The floor bends down like cloth to a sword that stands in it; threads drag dark bodies in."""
    def down(x, y):
        r = np.hypot(x, y)
        a = np.arctan2(y, x)
        return -52 * np.exp(-((r / 38) ** 1.35)) + 5.0 * np.sin(9 * a + 0.035 * r) * np.exp(-(((r - 42) / 26) ** 2))
    v.floor((0, 0), (125, 115), extra=down, slime_=lambda x, y: 1.25 * np.exp(-((np.hypot(x, y) / 30) ** 2)), hot=lambda x, y, b: np.clip(1 - b / 0.8, 0, 1) * np.exp(-np.hypot(x, y) / 15) * 1.6, step=0.8, cell=17)
    blade(shapes.greatsword(), frame((0.03, 0.10, -1), (0.95, -0.3, 0)), (0, 0, 72), 0.92, bright=2.2)
    for k, (x, y, turn) in enumerate(((-62, -8, 70), (58, 14, -80), (-34, 52, 30), (40, -44, -120))):
        things = v.dark_body("pierced", _rotation((0, 0, turn)) @ _rotation((-16, 0, 0)), (x, y, -8), 0.42, 1.8)
        c = body_points(things)
        for q in range(3):
            v.thread(c[int(len(c) * (0.2 + 0.25 * q))], (0, 0, -26 + 9 * q), 0.8, 2.5, 7 * k + q)
    light((0, 0, -30), 4.0e4, 8, v.VIOLET)
    v.lights((0, 0, 0), 130, 1.2, behind=0.5)
    s.straight_view(164, (0, 0, 6), 33)


def fall_inward():
    """A black drop falls with a violet tail; the floor already dips in rings where it will land."""
    way = np.array((0.34, 0, -0.94))
    head = np.array((6.0, 0, -4))
    f = Field((-26, -20, -34), (26, 20, 66), 0.6)
    f.add(Ball((0, 0, -8), (14.5, 13.5, 17)), 0.2)
    f.add(Cone((0, 0, -2), (0, 0, 56), 12.0, 0.6), 7.0)
    # A BODY curled up shows through the slime: a back, a knee, a shoulder.
    for spot, r in (((-9, -7, -14), 6.0), ((8, -9, -6), 6.5), ((-3, -10, 4), 5.0), ((10, -3, -18), 4.5)):
        f.add(Ball(spot, r), 3.0)
    v.lump(f, turn=frame(-way, (0.9, 0, 0.3)), place=head, wrinkle=(1.0, 8))
    rng = np.random.default_rng(5)
    for k in range(11):
        t = np.linspace(0, 1, 50)
        a = rng.uniform(0, 2 * np.pi)
        off = np.array((np.cos(a), np.sin(a), 0)) * rng.uniform(5, 11)
        p = head - way * (6 + rng.uniform(46, 66) * t)[:, None] + off * (1 - t)[:, None] + 1.8 * np.stack((np.sin(6 * t + k), 0 * t, 0 * t), 1)
        c, fc, _ = tube_mesh(p, rng.uniform(1.2, 2.4) * np.interp(t, (0, 0.3, 1), (1, 0.7, 0.03)), 10)
        kit.new_mesh("tail", c, fc).data.materials.append(v.wet())
    t = np.linspace(0, 1, 60)
    s.fuel_tube(head - way * (8 + 60 * t)[:, None] + (0, 13, 0), np.interp(t, (0, 0.3, 1), (13, 8, 0.6)), back=0.9)
    v.eye(head + (-4, -12.4, 5), (-0.18, -1, 0.1), 3.6, open_=0.9, turn=15)

    def rings(x, y):
        r = np.hypot(x - 22, y)
        return -13 * np.exp(-((r / 26) ** 2)) + 3.2 * np.cos(r / 4.6) * np.exp(-r / 34)
    v.floor((22, 0), (92, 60), level=-56, extra=rings, slime_=lambda x, y: 1.1 * np.exp(-((np.hypot(x - 22, y) / 17) ** 2)), step=0.6, cell=15)
    light(head + (0, 30, 34), 1.4e4, 10, v.VIOLET)
    v.lights((0, 0, 0), 95, 1.0)
    s.straight_view(122, (2, 0, 4), 12)


def dark_star():
    """A heavy ball of black slime cracks open and turns inside out; light bends round it."""
    f = Field((-36, -36, -36), (36, 36, 36), 0.7)
    f.add(Ball((0, 0, 0), 23.0), 0.2)
    rng = np.random.default_rng(4)
    for _ in range(26):
        w = rng.normal(0, 1, 3)
        w /= np.linalg.norm(w)
        f.add(Ball(w * rng.uniform(19, 23), rng.uniform(3, 7.5)), 4.0)
    cuts = (((-6, -26, 25), (-1, -28, 10), (-9, -28, -3), (3, -27, -12), (0, -23, -25)), ((-9, -28, -3), (-18, -23, 3), (-27, -12, 9)), ((-1, -28, 10), (12, -24, 12), (23, -14, 17)), ((3, -27, -12), (16, -21, -10), (25, -11, -16)))
    for k, line in enumerate(cuts):
        p = spline(np.array(line, float), 24)
        f.cut(Tube(p, np.interp(np.linspace(0, 1, 24), (0, 0.5, 1), (0.4, 3.4 if k == 0 else 2.3, 0.3)) + 0.3), 1.4)
    f.cut(Ball((0, 0, 0), 15.5), 0.5)
    v.lump(f, wrinkle=(1.0, 6))
    c, fc, _ = tube_mesh(np.linspace(-1, 1, 24)[:, None] * (0, 0, 17.5), 17.5 * np.sqrt(np.clip(1 - np.linspace(-1, 1, 24) ** 2, 0.003, 1)), 40)
    core = kit.new_mesh("core", c, fc)
    core.data.materials.append(v.inner_light(11, 7))
    s.known_there(core, deep=np.ones(len(c)))
    # THE BENT LIGHT: two uneven rings of it far behind.
    for reach, thick, lean, strong in ((34.5, 1.3, 16, 0.75), (40.5, 0.8, -9, 0.40)):
        a = np.linspace(0, 2 * np.pi, 120)
        p = np.stack((reach * np.cos(a), 24 + 0 * a, reach * 0.93 * np.sin(a)), 1) @ _rotation((0, lean, 0)).T
        s.fuel_tube(p, thick * (1 + 0.7 * np.sin(a + 0.8)), back=strong, line=strong * 0.35)
    v.slime(rng, [(x, -4, -22 - 0.02 * x * x + abs(x) * 0.25) for x in (-13, -5, 2, 10)], (11, 19, 13, 8), 2.0)
    light((0, -27, 0), 2.2e3, 3, v.VIOLET)
    v.lights((0, 0, 0), 75, 1.1)
    s.straight_view(98, (0, 0, -2))


# the dagger -----------------------------------------------------------------------------------------------------------------------------------


def dagger_outline(count=90):
    """The dagger's edge seen flat, as a closed line in x and z, its point up."""
    steel, grip = shapes.dagger()[:2]
    right = []
    for part in (steel, grip):
        c, _ = kit.quads_of(part)
        right.append(c)
    c = np.concatenate(right)
    z = np.linspace(c[:, 2].min(), c[:, 2].max(), count)
    wide = np.array([np.abs(c[np.abs(c[:, 2] - q) < 0.6][:, 0]).max(initial=0.05) for q in z])
    return z, wide


def hollow_edge():
    """Of the dagger only the outline is left, black and wet; inside it there is deep dark with a little light."""
    z, wide = dagger_outline()
    turn, big = _rotation((0, 38, 0)), 2.05
    middle = (z.min() + z.max()) / 2
    place = np.array((0.0, 0, 0))
    up = np.stack((wide, 0 * z, z - middle), 1)
    down = np.stack((-wide, 0 * z, z - middle), 1)[::-1]
    line = np.concatenate((up, down, up[:1])) * big
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    q = np.linspace(0, gone[-1], 420)
    line = np.stack([np.interp(q, gone, line[:, k]) for k in range(3)], 1)
    r = 1.25 * (1 + 0.28 * noise(line, 5, 3) + 0.18 * noise(line, 1.8, 4))
    r[-1], line[-1] = r[0], line[0]
    c, f, _ = tube_mesh(line @ turn.T + place, r, 16)
    kit.new_mesh("outline", c, f).data.materials.append(v.wet(1.4))
    u = np.linspace(-1, 1, 16)
    net = np.stack([np.stack((wide * big * k, 1.0 + 5 * (1 - k * k) + 0 * z, (z - middle) * big), 1) for k in u])
    k = np.arange(16 * len(z)).reshape(16, len(z))
    inside = kit.new_mesh("inside", net.reshape(-1, 3) @ turn.T + place, np.stack((k[:-1, :-1], k[:-1, 1:], k[1:, 1:], k[1:, :-1]), -1).reshape(-1, 4))
    inside.data.materials.append(v.inner_light(7, 6))
    s.known_there(inside, deep=np.outer(np.abs(u) ** 1.5, np.interp(z, (z.min(), z.max()), (0.25, 1.15))).ravel())
    rng = np.random.default_rng(3)
    low = [p for p in (line @ turn.T)[::9] if rng.random() < 0.40 and p[2] < 20]
    v.slime(rng, low, rng.uniform(5, 14, len(low)), 1.0)
    s.fuel_tube(line @ turn.T + (0, 8, 0), np.full(420, 1.6), back=0.55)
    v.lights((0, 0, 0), 60, 1.3)
    s.straight_view(82, (0, 0, 0))


def absent_cut():
    """A round hole goes right through an enemy's chest; one sees the light behind; the dagger's point is still in it."""
    f = Field((-33, -20, -34), (33, 20, 36), 0.6)
    f.add(Ball((0, 2, 6), (22, 13, 23)), 0.2)
    f.add(Ball((0, 2, -18), (16, 11, 18)), 6)
    for side in (-1, 1):
        f.add(Ball((side * 21, 2, 19), (9, 9, 8.5)), 5)
        f.add(Cone((side * 24, 2, 17), (side * 30, 0, -20), 6.4, 5.2), 3)
        f.add(Ball((side * 9.5, -8, 12), (10, 5.0, 7.5), (0, side * 12, 0)), 3)
        for k in range(4):
            f.cut(Ball((side * 11, -11.0, -3.5 - 4.6 * k), (8, 1.4, 0.7), (0, side * 16, 0)), 1.2)
    f.add(Cone((0, 2, 24), (0, 0, 36), 7, 6.4), 3)
    f.cut(Cone((-1, -30, 3), (-1, 30, 5), 9.4, 8.6), 1.4)
    n = s.charred(5, 0, 0.05, (0.040, 0.039, 0.044), (0.20, 0.195, 0.215))
    s.solid("chest", f, n, (0.9, 6))
    a = np.linspace(0, 2 * np.pi, 120)
    for y, r, thick in ((-9.0, 9.6, 1.5), (-6.0, 9.0, 1.8), (0.0, 8.7, 1.4)):
        p = np.stack((-1 + r * np.cos(a), y + 0.7 * np.sin(3 * a), 3.4 + r * np.sin(a)), 1)
        w = thick * (1 + 0.35 * noise(p, 5, 3) + 0.2 * noise(p, 1.8, 5))
        w[-1] = w[0]
        c, fc, _ = tube_mesh(p, w, 16)
        kit.new_mesh("rim", c, fc).data.materials.append(v.wet())
    c, fc, _ = tube_mesh(np.array(((-1, 24.0, 4), (-1, 24.4, 4), (-1, 24.8, 4))), np.full(3, 15.0), 40)
    back = kit.new_mesh("behind", c, fc)
    back.data.materials.append(v.inner_light(9, 9))
    s.known_there(back, deep=np.ones(len(c)))
    rng = np.random.default_rng(2)
    v.slime(rng, [(-1 + 9 * np.cos(b), -10.5, 3.4 + 9 * np.sin(b)) for b in np.radians((205, 232, 262, 290, 322))], (9, 17, 24, 14, 8), 1.2)
    way = np.array((-0.52, 0.80, 0.18))
    way /= np.linalg.norm(way)
    s.put_dagger(frame(way, (0.35, 0.1, 0.9)), np.array((0.0, -4, 3)) - way * 31, 1.15)
    light((-1, 10, 4), 2.6e3, 5, v.VIOLET)
    v.lights((0, 0, 0), 80, 1.2)
    s.straight_view(82, (3, 0, 2))


def under_its_skin():
    """An enemy swells; eyes open all over its skin and its back begins to split."""
    f = Field((-38, -30, -46), (38, 30, 44), 0.75)
    f.add(Ball((0, 0, 6), (27, 21, 26)), 0.2)
    f.add(Ball((-10, -4, 18), (17, 15, 15)), 5)
    f.add(Ball((13, -3, -4), (17, 16, 16)), 5)
    f.add(Ball((-3, -13, -6), (12, 9, 10)), 4)
    # A HEAD that has almost gone under, arms pushed aside, short legs.
    f.add(Ball((-19, -15, 7), (7.0, 7.5, 8.5), (0, 20, 0)), 3)
    f.add(Cone((-24, -4, 14), (-33, -8, -20), 5.5, 4.0), 4)
    f.add(Cone((25, -3, 10), (33, -7, -20), 5.5, 4.0), 4)
    for side in (-1, 1):
        f.add(Cone((side * 12, 0, -14), (side * 14, 0, -44), 8, 6), 5)
    split = spline(np.array(((-3, 2, 38), (1, -10, 32), (-1, -19, 21), (4, -23, 9), (2, -24, -2.0))), 24)
    f.cut(Tube(split, np.interp(np.linspace(0, 1, 24), (0, 0.5, 1), (4.0, 3.2, 0.5))), 1.2)
    n = s.charred(5, 0, 0.05, (0.030, 0.027, 0.034), (0.135, 0.125, 0.150))
    s.solid("body", f, n, (1.1, 7))
    c, fc, _ = tube_mesh(split + (0, 5, -4.0), np.full(24, 6.0), 14)
    core = kit.new_mesh("inside", c, fc)
    core.data.materials.append(v.inner_light(8, 5))
    s.known_there(core, deep=np.ones(len(c)))
    rng = np.random.default_rng(8)
    spots = []
    for x, z, size in ((-9, 17, 6.0), (13, 5, 6.8), (-10, -7, 4.8), (14, 23, 4.2), (-19, 26, 3.4), (3, -17, 4.0), (24, -7, 3.2), (-24, 12, 2.8), (21, 15, 2.6), (-3, 4, 2.6), (14, -14, 2.6), (-20, -8, 2.4), (6, 14, 2.4), (-15, 5, 2.2)):
        try:
            p, out = f.hit(np.array((x, -60.0, z)), np.array((0, 1.0, 0)))
        except ValueError:
            continue
        spots.append((p, size))
        v.eye(p - out * size * 0.28, out + (0, -0.4, 0), size, open_=rng.uniform(0.75, 1.0), turn=rng.uniform(-35, 35), look=(0, -1, 0.05), glow=1.2)
    for i in range(3, 22, 3):
        v.thread(split[i] + (-3.5, -2, 0), split[i] + (3.5, -2, 1.5), 0.6, 0.5, i)
    v.splash(rng, split[8], [(rng.normal(0, 0.8), -0.4, 1.0) for _ in range(9)], 22, 1.5)
    light(split[12] + (0, -4, 2), 1.5e3, 3, v.VIOLET)
    v.lights((0, 0, 0), 85, 1.2)
    s.straight_view(98, (0, 0, 1))


def slip_out():
    """A long black smear runs low through the dark, one violet slit where its eyes are."""
    f = Field((-66, -18, -26), (48, 18, 30), 0.7)
    f.add(Ball((30, 0, 8), (10, 8, 8.5), (0, 18, 0)), 0.2)
    f.add(Cone((26, 0, 5), (6, 0, 2), 9, 10), 5)
    f.add(Cone((6, 0, 2), (-30, 0, 5), 10, 5), 6)
    f.add(Cone((-30, 0, 5), (-62, 0, 11), 5, 1), 5)
    f.add(Cone((18, -7, 0), (38, -11, -14), 4.2, 2.6), 3)
    f.add(Cone((5, -3, -4), (13, -5, -21), 5.0, 2.6), 4)
    f.add(Cone((-6, 3, -3), (-27, 4, -18), 4.8, 1.6), 4)
    v.lump(f, wrinkle=(1.1, 9))
    rng = np.random.default_rng(6)
    for k in range(34):
        t = np.linspace(0, 1, 50)
        x0, z0 = rng.uniform(-22, 26), rng.uniform(-9, 14)
        far = rng.uniform(34, 62)
        p = np.stack((x0 - far * t, rng.uniform(-8, 8) + 0 * t, z0 + (3 + 0.10 * z0) * t * 1.5 + 1.8 * np.sin(5 * t + k)), 1)
        c, fc, _ = tube_mesh(p, rng.uniform(0.7, 2.2) * np.interp(t, (0, 0.25, 1), (0.6, 1, 0.03)), 9)
        kit.new_mesh("smear", c, fc).data.materials.append(v.wet())
    t = np.linspace(-1, 1, 20)
    p = np.stack((33 + 5.2 * t, -8.6 + 1.2 * t**2, 10.6 - 0.8 * t), 1)
    c, fc, _ = tube_mesh(p, 1.15 * np.sqrt(np.clip(1 - t**2, 0.01, 1)), 12)
    kit.new_mesh("eyes", c, fc).data.materials.append(s.light_itself((0.24, 0.09, 1.0), 9))
    s.fuel_tube(p + (0, -1, 0), 1.0 * np.sqrt(np.clip(1 - t**2, 0.01, 1)), back=0.0, front=0.5, line=0.7)
    s.fuel_tube(np.stack((np.linspace(20, -58, 40), 14 + 0 * np.linspace(0, 1, 40), np.linspace(4, 12, 40)), 1), np.linspace(9, 2, 40), back=0.55)
    v.floor((0, 0), (90, 45), level=-23, step=0.7)
    light((36, -14, 11), 1.1e3, 3, v.VIOLET)
    v.lights((0, 0, 0), 80, 1.5, 0.8)
    s.straight_view(108, (-6, 0, 1), 6)


def trade_places():
    """Two tears stand open side by side like the wings of a door; a hand with a dagger comes out of one."""
    for x, lean, k in ((-24, 8, 1), (24, -8, 2)):
        a = np.linspace(-1, 1, 9)
        line = np.stack((x + 5 * np.sign(x) * (1 - a**2) * 1.0, 0 * a, 43 * a), 1) @ _rotation((0, lean, 0)).T
        v.tear(line, (0.2, 5, 9.5, 12, 12.6, 12, 9, 5, 0.2), front=(0.42 * np.sign(x), -1, 0), lip=1.3, strands=8, seed=k + 4, light_=7, size=10)
    things, grips = person("strikes", _rotation((0, 0, 0)))
    turn, at = grips["r"]
    move = np.array((18.0, -12, -6)) - at
    for thing in things:
        thing.matrix_world = kit.Matrix.Translation(tuple(move)) @ thing.matrix_world
    kit.bpy.context.view_layer.update()
    only_near(things, at + move, 15)
    way = np.array((-0.70, -0.45, 0.55))
    s.put_dagger(frame(way, (0.5, -0.2, 0.5)), at + move - way / np.linalg.norm(way) * 2, 1.05)
    v.lights((0, 0, 0), 90, 1.2)
    s.straight_view(114, (0, 0, 0))


# the spear ------------------------------------------------------------------------------------------------------------------------------------


def long_dark():
    """From above: far out the floor has turned black in a ring; the enemies there have a violet rim, the middle is still light."""
    r_of = np.hypot

    def dark(x, y):
        at = np.stack((x, y, 0 * x), -1)
        return np.clip((r_of(x, y) - 47 + 6 * noise(at, 14, 3) + 3 * noise(at, 5, 4)) / 5, 0, 1)
    v.floor((0, 0), (170, 170), slime_=lambda x, y: dark(x, y) * 1.2, step=1.0, cell=21, crack=0.3, extra=lambda x, y: -2.5 * dark(x, y),
            hot=lambda x, y, b: 0.30 * np.exp(-(((r_of(x, y) - 49 + 6 * noise(np.stack((x, y, 0 * x), -1), 14, 3)) / 2.2) ** 2)))
    things, grips = person("wide", _rotation((0, 0, 25)))
    for thing in things:
        thing.matrix_world = kit.Matrix.Scale(0.62, 4) @ thing.matrix_world
    way = np.array((0.62, -0.75, 0.05))
    blade(shapes.spear(), frame(way, (0.7, 0.6, 0.2)), np.array((-26.0, 24, 58)), 0.62, bright=2.8)
    for k in range(5):
        a = 2 * np.pi * k / 5 + 0.95
        spot = np.array((78 * np.cos(a), 78 * np.sin(a), 0))
        v.dark_body("stands", _rotation((0, 0, np.degrees(a) - 90)), spot, 0.70, 0.5)
        light(spot + (15 * np.cos(a), 15 * np.sin(a), 10), 3.0e4, 5, v.VIOLET)
    # THE LIGHT IN THE MIDDLE falls steeply on the floor that is still bare.
    light((-20, -20, 150), 7.0e5, 14, (0.93, 0.95, 1.0))
    v.lights((0, 0, 20), 150, 0.5, 0.2, 0.15)
    kit.camera((0, -200, 395), (0, -4, 4), 27)


def lance_of_nothing():
    """A very long, narrow tear runs away from us into the dark and stands wider where it went through two enemies."""
    t = np.linspace(0, 1, 15)
    line = np.array((-34.0, -95, -16)) + np.outer(t, (76.0, 330, 42))
    wide = 3.6 + 6.5 * np.exp(-(((t - 0.30) / 0.065) ** 2)) + 10.0 * np.exp(-(((t - 0.66) / 0.07) ** 2)) + 2.0 * t
    wide[0], wide[-1] = 0.3, 0.3
    v.tear(line, wide, front=(0.72, -0.62, 0.30), lip=1.2, strands=20, seed=6, light_=8, size=9)
    for share, big in ((0.30, 0.62), (0.66, 0.86)):
        spot = np.array((-34.0, -95, -16)) + share * np.array((76.0, 330, 42))
        for side in (-1, 1):
            v.dark_body("pierced", _rotation((0, 0, 20 * side)), spot + (side * 19 * big - 2, 8, -56 * big), big, 1.6)
    v.lights((0, 20, 0), 130, 1.2)
    kit.camera((16, -205, 26), (4, 60, 3), 33)


def axis():
    """A tall column of black flesh with eyes stands in the floor, which turns round it; small arms hold on to the stones."""
    rng = np.random.default_rng(3)
    f = Field((-34, -34, -4), (34, 34, 142), 0.8)
    a = np.linspace(0, 1, 40)
    for k in range(5):
        b = 2 * np.pi * k / 5 + 4.2 * a
        r = np.interp(a, (0, 0.10, 0.4, 0.8, 1), (19, 10, 6.0, 5.4, 1.5))
        f.add(Tube(np.stack((r * np.cos(b), r * np.sin(b), 132 * a - 2), 1), np.interp(a, (0, 0.12, 0.85, 1), (8.5, 7.4, 5.2, 1.4))), 2.4)
    v.lump(f, wrinkle=(1.0, 7))
    iron, _ = shapes.spear()
    s.solid("steel", iron, s.black_steel(2.4, (0.8, 0.8, 0.85)), (0.04, 1.8), np.eye(3) * 1.25, (0, 0, -8))
    for x, z, size, turn in ((-1, 80, 8.4, 6), (6, 104, 5.0, -20), (-7, 55, 5.4, 22), (6, 42, 4.0, -14), (-5, 118, 3.4, 14), (8, 66, 2.8, 0), (-9, 95, 2.8, 0), (-10, 29, 3.0, 10)):
        p, out = f.hit(np.array((x, -60.0, z)), np.array((0, 1.0, 0)))
        v.eye(p - out * size * 0.25, out + (0, -0.6, 0), size, open_=0.95, turn=turn, look=(0.02, -1, 0.0), glow=1.3)

    def turning(x, y):
        r, b = np.hypot(x, y), np.arctan2(y, x)
        return 3.4 * np.sin(4 * b + r / 8.5) * np.exp(-r / 60) - 5 * np.exp(-((r / 24) ** 2))
    v.floor((0, 0), (110, 90), extra=turning, slime_=lambda x, y: np.clip(1.25 - np.hypot(x, y) / 42 + 0.35 * np.sin(4 * np.arctan2(y, x) + np.hypot(x, y) / 8.5), 0, 1), step=0.7, cell=13)
    for k in range(10):
        b = 2 * np.pi * k / 10 + rng.uniform(-0.2, 0.2)
        way = np.array((np.cos(b), np.sin(b), 0))
        turned = np.array((-np.sin(b), np.cos(b), 0))
        far = rng.uniform(34, 52)
        v.arm((way * 11 + (0, 0, 3), way * 21 + (0, 0, rng.uniform(9, 17)), way * far * 0.8 + turned * 8 + (0, 0, 6), way * far + turned * 17 + (0, 0, 1.5), way * far * 0.97 + turned * 26 + (0, 0, 3)), 3.8, inward=(0, 0, -1), count=70, seed=k)
    v.lights((0, 0, 60), 130, 1.2)
    s.straight_view(158, (0, 0, 61), 11)


def vanishing_point():
    """Many black threads run from all sides into one violet point."""
    rng = np.random.default_rng(9)
    for k in range(64):
        a = 2 * np.pi * k / 64 + rng.uniform(-0.04, 0.04)
        far, y = rng.uniform(52, 78), rng.uniform(-34, 34)
        t = np.linspace(0, 1, 60)
        b = a + 0.75 * (1 - t) ** 2
        r = far * (1 - t) ** 1.25 + 2.6
        p = np.stack((r * np.cos(b), y * (1 - t) ** 1.5 - 1, r * np.sin(b)), 1)
        w = rng.uniform(0.8, 2.7) * np.interp(t, (0, 0.5, 1), (1.6, 0.75, 0.22)) * (1 + 0.25 * noise(p, 5, k))
        c, f, _ = tube_mesh(p, w, 10)
        kit.new_mesh("thread", c, f).data.materials.append(v.wet(1.2, 0.08))
    c, f, _ = tube_mesh(np.linspace(-1, 1, 15)[:, None] * (0, 0, 2.7), 2.7 * np.sqrt(np.clip(1 - np.linspace(-1, 1, 15) ** 2, 0.01, 1)), 24)
    kit.new_mesh("point", c, f).data.materials.append(s.light_itself((0.32, 0.15, 1.0), 26))
    s.fuel_tube(np.linspace(-1, 1, 7)[:, None] * (0, 0, 2.0) + (0, -4, 0), np.full(7, 3.0), front=1.0, line=1.0)
    light((0, -3, 0), 1.5e4, 3, (0.24, 0.09, 1.0))
    v.lights((0, 0, 0), 75, 0.55, 0.3)
    s.straight_view(98)


def anchor():
    """A spear with hooks of bone; arms grow out of its shaft and wrap what it has struck."""
    way = np.array((0.74, -0.16, -0.65))
    way /= np.linalg.norm(way)
    turn = frame(way, (0.65, -0.1, 0.74))
    head = np.array((25.0, -12, -22))
    place = head - way * 122
    blade(shapes.spear(), turn, place, 1.0, bright=2.2)
    for k, z in enumerate((104, 96, 88)):
        for side in (-1, 1):
            p = spline(np.array(((side * 1.5, 0, z), (side * 9, -1, z + 1), (side * 14, -1, z - 7), (side * 12.5, 0, z - 16.0))), 24)
            c, f, _ = tube_mesh(p @ turn.T + place, (2.2 - 0.25 * k) * np.interp(np.linspace(0, 1, 24), (0, 0.6, 1), (1, 0.75, 0.03)), 12)
            thing = kit.new_mesh("hook", c, f)
            thing.data.materials.append(v.bone())
            s.known_there(thing, root=np.zeros(len(c)))
    v.dark_body("pierced", _rotation((0, 0, -30)), (31, 8, -78), 0.98, 1.7)
    middle = np.array((31.0, 4, -18))
    rng = np.random.default_rng(5)
    for k, z in enumerate((82, 76, 70, 64, 57)):
        start = place + turn @ np.array((0, 0, z))
        a = np.linspace(0, 1, 9)
        b = np.radians(200 - 40 * k) - (3.6 + 0.35 * k) * a * (1 if k % 2 else -1)
        r = np.interp(a, (0, 0.3, 1), (30, 25, 17 + k))
        ring = middle + np.stack((r * np.cos(b), -13 * np.sin(np.pi * np.clip(a * 1.25, 0, 1)) - 6 + 0 * a, 1.0 * r * np.sin(b) + 4 - 5 * k * a), 1)
        v.arm(np.vstack((start, start * 0.55 + ring[1] * 0.45, ring[2:])), 4.9 - 0.4 * k, inward=middle, count=130, seed=k)
    v.slime(rng, [place + turn @ np.array((0, 0, z)) for z in (60, 72, 84)], (12, 9, 14), 1.3)
    v.lights((0, 0, 0), 90, 1.2)
    s.straight_view(116, (4, 0, 0))


# the fist -------------------------------------------------------------------------------------------------------------------------------------


def open_hand(big=1.0):
    """An open hand, 20 cm tall, its palm to -y and its fingers spread: a field."""
    f = Field((-13 * big, -5 * big, -17 * big), (14 * big, 5 * big, 14 * big), 0.22 * big)
    f.add(Ball((0, 0, -3.2 * big), (4.7 * big, 1.9 * big, 5.2 * big)), 0.3 * big)
    f.add(Cone((0, 0.3 * big, -7 * big), (0, 0.6 * big, -17 * big), 2.9 * big, 3.3 * big), 1.4 * big)
    for k, (a, long, r) in enumerate(((-27, 7.2, 0.86), (-9, 8.6, 0.96), (6, 9.0, 0.98), (21, 7.9, 0.92))):
        a = np.radians(a)
        root = np.array((-3.6 + 2.35 * k, 0, 0.9)) * big
        way = np.array((np.sin(a), -0.10, np.cos(a)))
        mid = root + way * long * 0.52 * big
        end = mid + (way + (0, -0.28, 0)) * long * 0.50 * big
        f.add(Cone(root, mid, r * 1.08 * big, r * big), 0.7 * big)
        f.add(Cone(mid, end, r * big, r * 0.66 * big), 0.4 * big)
        f.add(Ball(mid, r * 1.14 * big), 0.3 * big)
    f.add(Ball((3.2 * big, -0.8 * big, -5.4 * big), (2.5 * big, 1.8 * big, 3.2 * big), (0, -24, 0)), 1.0 * big)
    f.add(Cone(np.array((3.8, -0.6, -4.6)) * big, np.array((8.2, -1.2, -1.6)) * big, 1.35 * big, 1.05 * big), 0.8 * big)
    f.add(Cone(np.array((8.2, -1.2, -1.6)) * big, np.array((10.8, -1.6, 1.6)) * big, 1.05 * big, 0.62 * big), 0.4 * big)
    return f


def appetite():
    """An open black hand, and in its palm a mouth with rings of teeth."""
    f = open_hand(2.6)
    f.cut(Ball((-0.8, -8.5, -8.6), (7.4, 6.0, 7.4)), 1.0)
    turn = _rotation((0, 7, 0))
    v.lump(f, turn=turn, wrinkle=(0.35, 3.4), material=v.wet(1.5))
    v.mouth(turn @ np.array((-0.8, -4.6, -8.6)), (0.02, -1, 0.05), 7.6, 7.2, rings=3, count=21, long=0.50, lip=0.19, light_=4.5, seed=4)
    rng = np.random.default_rng(3)
    v.slime(rng, [turn @ np.array((x, -6.5, z)) for x, z in ((-6, -14.5), (-1, -16.5), (4, -15))], (8, 13, 6), 0.8)
    light((-8, 26, 12), 4e3, 8, v.VIOLET)
    v.lights((0, 0, -4), 56, 1.5)
    s.straight_view(74, (1.5, 0, -7))


def beckon():
    """A long black arm with suckers shoots across the picture and has wound itself round an enemy."""
    v.dark_body("pierced", _rotation((0, 0, -34)), (24, 12, -50), 0.80, 1.7)
    middle = np.array((24.0, 8, 3))
    a = np.linspace(0, 1, 16)
    b = np.radians(165) + 2 * np.pi * 1.9 * a
    coil = middle + np.stack((np.interp(a, (0, 0.5, 1), (19, 16.5, 14)) * np.cos(b), np.interp(a, (0, 1), (17, 14)) * np.sin(b) - 0.0, -8 + 27 * a), 1)
    v.arm(np.vstack(((-62.0, -16, -40), (-46, -15, -30), (-27, -14, -29), (-6, -13, -17), coil)), 9.6, tip=0.16, inward=middle, count=230, seed=3)
    rng = np.random.default_rng(3)
    v.slime(rng, ((-38, -15, -35), (-22, -14, -34), (-6, -13, -23), (14, -10, -14), (30, -9, -6)), (12, 17, 13, 11, 14), 1.5)
    v.lights((0, 0, 0), 85, 1.3)
    s.straight_view(110, (0, 0, -4))


def swallow():
    """A mouth as tall as an enemy closes over it from the side; the teeth reach round it."""
    v.dark_body("stands", _rotation((0, 0, -30)), (17, -8, -60), 0.92, 1.9)
    v.mouth((-7, 10, 2), (0.80, -0.60, 0.02), 34, 40, rings=4, count=34, long=0.42, lip=0.20, light_=5, deep=1.3, seed=7)
    rng = np.random.default_rng(4)
    v.slime(rng, [(-2 + 24 * np.cos(b), -14 + 10 * np.cos(b), 2 + 41 * np.sin(b)) for b in np.radians((70, 95, 120))], (17, 24, 14), 1.8)
    light((-2, -2, 0), 6e3, 9, v.VIOLET)
    v.lights((0, 0, 0), 100, 1.2)
    s.straight_view(118, (-2, 0, 0))


def pounce():
    """A beast of black slime leaps at us with both hands first; small arms already come out of the floor."""
    f = Field((-40, -44, -30), (40, 50, 40), 0.8)
    f.add(Ball((0, 4, 14), (15, 22, 13), (24, 0, 0)), 0.2)
    f.add(Ball((0, -16, 17), (9.0, 10, 9.0)), 4)
    f.add(Ball((0, 24, 26), (12, 16, 11), (20, 0, 0)), 6)
    for side in (-1, 1):
        f.add(Ball((side * 14, -5, 17), (8, 9, 8)), 5)
        f.add(Cone((side * 15, -8, 16), (side * 25, -25, 7), 6.2, 4.6), 3)
        f.add(Cone((side * 25, -25, 7), (side * 19, -40, -9), 4.8, 3.6), 2)
        for k in range(4):
            root = np.array((side * 19 + (k - 1.5) * 2.6, -40.5, -10))
            f.add(Cone(root, root + ((k - 1.5) * 2.6, -3, -9.5), 1.8, 0.35), 1.2)
        f.add(Cone((side * 9, 30, 22), (side * 19, 42, 5), 6, 3), 4)
    v.lump(f, wrinkle=(1.3, 8))
    for side in (-1, 1):
        v.eye((side * 4.2, -24.2, 20.2), (side * 0.32, -1, 0.05), 3.0, open_=0.62, turn=side * -24, glow=2.2)
    v.mouth((0, -25.2, 12.0), (0, -1, -0.25), 6.4, 3.9, rings=2, count=20, long=0.62, lip=0.20, light_=4, deep=0.8, seed=2)
    rng = np.random.default_rng(7)
    for k in range(30):
        b = rng.uniform(0.15, np.pi - 0.15)
        start = np.array((15 * np.cos(b), rng.uniform(-6, 34), 16 + 11 * np.sin(b)))
        t = np.linspace(0, 1, 26)
        long = rng.uniform(13, 27)
        p = start + np.outer(t, (0.45 * np.cos(b) * long, long * 0.7, (0.35 + 0.6 * np.sin(b)) * long)) + np.outer(np.sin(5 * t + k) * t, (1.6, 0, 1.6))
        c, fc, _ = tube_mesh(p, rng.uniform(1.1, 2.3) * np.interp(t, (0, 0.2, 1), (1.2, 0.8, 0.03)), 9)
        kit.new_mesh("mane", c, fc).data.materials.append(v.wet())
    v.floor((0, -10), (92, 70), level=-41, step=0.7)
    for k in range(9):
        b = np.pi * (0.95 + 1.15 * k / 9)
        spot = np.array((43 * np.cos(b), -14 + 24 * np.sin(b), -41))
        tall = rng.uniform(13, 23)
        v.arm((spot, spot + (0, 0, tall * 0.5), spot * (0.86, 1, 1) + (0, 0, tall * 0.95), spot * (0.66, 1, 1) + (0, 0, tall * 1.0)), 2.7, inward=(-np.sign(spot[0]) or 1, 0, 0), count=60, seed=k)
    v.lights((0, 0, 0), 95, 1.4)
    s.straight_view(112, (0, 0, -4), 7)


def rip_away():
    """A hooked black hand tears a long wet strip out of an enemy's body."""
    v.dark_body("pierced", _rotation((0, 0, 44)), (-34, 14, -72), 1.02, 2.8)
    wound = np.array((-22.0, -5, 0))
    pose_way = np.array((0.80, -0.20, 0.42))
    pose_way /= np.linalg.norm(pose_way)
    # THE HAND: it holds the strip in bent fingers.
    f = Field((-13, -13, -30), (13, 13, 12), 0.35)
    f.add(Ball((0, 0, 0), (7.4, 4.6, 6.8)), 0.3)
    f.add(Cone((0, 1, -4), (0, 3, -30), 4.8, 5.6), 2)
    for k in range(4):
        x = -5.4 + 3.6 * k
        p = spline(np.array(((x, -0.5, 4.5), (x * 1.05, -4.5, 8.5), (x * 1.0, -8.8, 5.5), (x * 0.9, -8.8, 0.5))), 14)
        f.add(Tube(p, np.linspace(1.95, 1.0, 14)), 0.8)
    f.add(Tube(spline(np.array(((6, -1.5, -3), (8.6, -5.5, 0), (5, -9, 2.5))), 10), np.linspace(2.0, 1.2, 10)), 0.9)
    turn = frame(-pose_way, (0.35, 0.35, 0.85))
    hand = np.array((24.0, -14, 21))
    v.lump(f, turn=turn * 1.15, place=hand, wrinkle=(0.4, 4), material=v.wet(1.4))
    grab = hand + turn @ np.array((0, -7.5, 4.0))
    # THE STRIP: broad, torn, pulled long.
    t = np.linspace(0, 1, 80)
    line = wound + (grab - wound) * t[:, None] + np.outer(np.sin(np.pi * t), (0, -3, -6.0))
    u = np.linspace(-1, 1, 14)
    wide = np.interp(t, (0, 0.15, 0.6, 1), (15, 10.5, 7.0, 5.0))
    rag = 1 + 0.22 * noise(np.stack((t * 40, 0 * t, 0 * t), 1), 5, 3)
    net = np.stack([line + np.stack((0.35 * wide * k * rag, 1.2 * np.cos(3 * k + 6 * t), 0.92 * wide * k * rag), 1) for k in u])
    sheet(net.transpose(1, 0, 2), v.wet(), 1.8, 0, 2)
    rng = np.random.default_rng(4)
    for k in range(13):
        a = rng.uniform(0, 2 * np.pi)
        v.thread(wound + (0, -1 + 2 * np.cos(a), 0) + np.array((rng.uniform(-3, 2), 0, 13 * np.sin(a))), line[int(rng.integers(20, 46))] + (0, 0, 4.0 * np.sin(a)), rng.uniform(0.4, 0.8), 2, k)
    v.slime(rng, line[[14, 26, 38, 50, 62]] + (0, 0, -5), (14, 20, 11, 15, 8), 1.2)
    a = np.linspace(0, 1, 30)
    b = 5 * np.pi * a
    arm_ = hand + turn @ np.array((0, 1.5, -2)) - pose_way * -1 * (26 * a)[:, None]
    c, fc, _ = tube_mesh(arm_ + 5.8 * np.stack((np.cos(b) * 0.35, np.sin(b), np.cos(b) * 0.85), 1), 1.8 * np.interp(a, (0, 1), (1.2, 0.4)), 12)
    kit.new_mesh("creeps", c, fc).data.materials.append(v.wet())
    light(wound + (2, -6, 0), 5e3, 5, v.VIOLET)
    s.fuel_tube(np.stack((wound + (0, 12, -9), wound + (0, 12, 9))), np.full(2, 12.0), back=0.7)
    v.lights((0, 0, 0), 80, 1.7, 0.9)
    s.straight_view(98, (0, 0, 2))


PICTURES = {k.__name__: k for k in (swallowed_light, erasure, collapse, fall_inward, dark_star, hollow_edge, absent_cut, under_its_skin, slip_out, trade_places, long_dark, lance_of_nothing, axis, vanishing_point, anchor,
                                    appetite, beckon, swallow, pounce, rip_away)}
