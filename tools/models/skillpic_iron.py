"""What the pictures of War's skills are put together from: dented steel, oak, rope, leather, blue-grey banner cloth, brown earth, and its machines.

A man could have made all of it, so nothing glows: light is only a short white spark or a pale flash of powder. Our own shapes, no bought ones.
"""

from __future__ import annotations

import functools

import numpy as np
import skillpic_grave as g
import skillpic_scenes as s
from field import Ball, Cone, Field, Tube, _rotation, noise, ridges, spline, tube_mesh
from skillpic_demonic import frame, light, stone_floor
from skillpic_shapes import Box, Drum

bpy, kit = s.bpy, s.kit
FLASH = (1.0, 0.82, 0.58)


# stuffs ---------------------------------------------------------------------------------------------------------------------------------------


def _one(name, make):
    """A material that is alike everywhere is made once in a scene."""
    if name not in bpy.data.materials:
        make(kit.Nodes(name))
    return bpy.data.materials[name]


def steel(bright=1.0, dents=0.5):
    """Oiled, dented, scratched plate; brown in its hollows."""
    def make(n):
        fine, wide = n.noise(0.7, 7, 0.72), n.noise(6, 5, 0.6)
        c = n.mix([k * bright for k in (0.085, 0.084, 0.084)], [k * bright for k in (0.30, 0.295, 0.29)], n.fit(wide, 0.34, 0.66))
        c = n.mix(c, (0.070, 0.043, 0.027), n.fit(n.noise(3.0, 7, 0.75), 0.56, 0.70, 0, 0.7))
        c = n.mix(c, (0.80, 0.79, 0.77), n.math("MULTIPLY", s.worn_edge(n), 0.85))
        n.set(Base_Color=c, Metallic=0.88, Roughness=n.fit(fine, 0.3, 0.7, 0.30, 0.55), Normal=n.bump(n.math("ADD", n.math("MULTIPLY", fine, 0.35), n.math("MULTIPLY", n.noise(4.5, 3, 0.5), 2.0)), 0.16 * dents))
    return _one(f"steel_{bright}_{dents}", make)


def oak(bright=1.0):
    def make(n):
        fine, wide = n.noise(0.7, 7, 0.72), n.noise(7, 5, 0.6)
        c = n.mix([k * bright for k in (0.050, 0.033, 0.021)], [k * bright for k in (0.225, 0.155, 0.100)], n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.5), n.math("MULTIPLY", fine, 0.5)), 0.36, 0.64))
        c = n.mix(c, [k * bright for k in (0.42, 0.33, 0.24)], n.math("MULTIPLY", s.worn_edge(n), 0.7))
        n.set(Base_Color=c, Roughness=0.82, Specular_IOR_Level=0.25, Normal=n.bump(n.math("ADD", fine, wide), 0.22))
    return _one(f"oak_{bright}", make)


def banner(dark=1.0):
    return s.cloth([k * dark for k in (0.050, 0.068, 0.098)], [k * dark for k in (0.185, 0.225, 0.285)], 0.35)


def leather():
    return s.leather((0.055, 0.034, 0.022), (0.23, 0.15, 0.10))


def rope_stuff():
    return s.cloth((0.115, 0.090, 0.060), (0.34, 0.275, 0.19), 0.25)


def earth(bright=1.0):
    def make(n):
        fine, wide = n.noise(1.6, 8, 0.75), n.noise(11, 5, 0.6)
        c = n.mix([k * bright for k in (0.028, 0.019, 0.012)], [k * bright for k in (0.135, 0.094, 0.062)], n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.5), n.math("MULTIPLY", fine, 0.5)), 0.36, 0.64))
        n.set(Base_Color=n.mix(c, [k * bright for k in (0.25, 0.205, 0.155)], n.fit(n.noise(0.9, 5, 0.8), 0.66, 0.74, 0, 0.8)), Roughness=0.95, Specular_IOR_Level=0.2, Normal=n.bump(n.math("ADD", fine, n.cells(1.4)), 0.5), Alpha=n.math("SUBTRACT", 1.0, n.layer("gone")))
    return _one(f"brown_earth_{bright}", make)


def stone(bright=1.0):
    def make(n):
        fine, wide = n.noise(1.2, 7, 0.72), n.noise(14, 5, 0.6)
        c = n.mix([k * bright for k in (0.040, 0.037, 0.033)], [k * bright for k in (0.130, 0.121, 0.110)], n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.5), n.math("MULTIPLY", fine, 0.5)), 0.36, 0.64))
        c = n.mix(c, (0.014, 0.012, 0.010), n.layer("deep"))
        n.set(Base_Color=n.mix(c, [k * bright for k in (0.25, 0.235, 0.215)], n.math("MULTIPLY", s.worn_edge(n), 0.55)), Roughness=0.88, Specular_IOR_Level=0.3, Normal=n.bump(fine, 0.3), Alpha=n.math("SUBTRACT", 1.0, n.layer("gone")))
    return _one(f"war_stone_{bright}", make)


def blood():
    from skillpic_demonic import wet_blood
    return wet_blood()


def hide(bright=1.0):
    return s.charred(5, 0, 0.05, [k * bright for k in (0.040, 0.036, 0.032)], [k * bright for k in (0.185, 0.165, 0.145)])


def enemy(pose, turn=None, place=(0, 0, 0), big=1.0, bright=1.5):
    """Our own Imp only as a dark outline: whom War strikes may be anyone."""
    return g.dark_enemy(pose, turn, place, big, bright)


# air ------------------------------------------------------------------------------------------------------------------------------------------


def dust(points, wide, much=0.7, front=0.0):
    """Brown dust that hangs along a line; the finishing draws it."""
    points = np.asarray(points, float)
    s.fuel_tube(points, np.broadcast_to(np.asarray(wide, float), (len(points),)), back=much, front=front)


def ring_of_dust(middle, reach, wide=5.0, much=0.7, front=0.35, flat=1.0):
    a = np.linspace(0, 2 * np.pi, 90)
    p = np.asarray(middle, float) + np.stack((reach * np.cos(a), reach * flat * np.sin(a), 0 * a), 1)
    dust(p, wide, much)
    if front:
        dust(p[45:], wide * 0.7, 0.0, front)


def spark_fan(rng, foot, ways, longs, thick=0.24, much=1.0):
    """Short white sparks from one place: a few long ones, many short ones, thin, each a little bent by its fall."""
    for way, long in zip(np.repeat(ways, 3, 0), np.repeat(longs, 3), strict=True):
        way = np.asarray(way, float) / np.linalg.norm(way) + rng.normal(0, 0.16, 3)
        far = long * (0.25 + 1.35 * rng.uniform(0, 1) ** 1.6)
        t = np.linspace(rng.uniform(0.05, 0.55), 1, 14)
        fall = np.outer(t**2, (0, 0, -0.16 * far))
        s.fuel_tube(np.asarray(foot, float) + np.outer(t, way * far * 1.25) + fall, thick * rng.uniform(0.22, 0.58) * np.interp(t, (t[0], 0.5 + t[0] / 2, 1), (0.05, 1.0, 0.10)), line=much)


def fan(rng, many, low=0.0, high=360.0, y=-0.35):
    a = np.radians(rng.uniform(low, high, many))
    return np.stack((np.cos(a), np.full(many, y), np.sin(a)), 1)


def clods(rng, places, sizes, bright=1.4):
    g.clods(rng, places, sizes, earth(bright))


def chips(rng, places, sizes, material=None):
    """Sharp splinters of iron or stone."""
    material = material or steel(1.5)
    for spot, size in zip(places, sizes, strict=True):
        corners, faces = s.rock(rng, size, (rng.uniform(0.5, 0.9), rng.uniform(0.15, 0.35), rng.uniform(1.0, 1.7)), 0.35)
        kit.new_mesh("chip", corners @ _rotation(rng.uniform(0, 360, 3)).T + spot, faces, smooth=False).data.materials.append(material)


def lights(at, far, key=1.0, back=0.75):
    """The upper left light of all pictures; from behind a dull warm grey, as if through dust."""
    kit.lamp(kit.Vector(at) + kit.Vector((-0.85, -0.75, 1.0)) * far, at, far * 0.42, 34 * (far / 100) ** 2 * key, (1.0, 0.95, 0.87))
    kit.lamp(kit.Vector(at) + kit.Vector((0.95, 0.30, -0.10)) * far, at, far * 0.55, 13 * (far / 100) ** 2 * back, (0.95, 0.74, 0.52))
    kit.lamp(kit.Vector(at) + kit.Vector((0.25, 1.0, 0.85)) * far, at, far * 0.6, 26 * (far / 100) ** 2 * back, (0.80, 0.84, 0.92))
    kit.background((0.48, 0.45, 0.42), 0.055)


def flash(place, watts, size=5):
    light(place, watts, size, FLASH)


def floor(middle, half, level=0.0, *, extra=None, step=0.6, cell=16.0, seed=4, crack=0.5):
    thing = stone_floor(middle, half, level, seed, crack, None, step, cell, stone())
    if extra:
        c = np.empty(len(thing.data.vertices) * 3, np.float32)
        thing.data.vertices.foreach_get("co", c)
        c = c.reshape(-1, 3)
        c[:, 2] += extra(c[:, 0], c[:, 1])
        thing.data.vertices.foreach_set("co", c.ravel())
        thing.data.update()
    return thing


def ground(middle, half, *, extra=None, step=0.6, seed=3, rough=1.4, level=0.0):
    """Brown trodden earth."""
    x, y = s.grid((middle[0] - half[0], middle[1] - half[1]), (middle[0] + half[0], middle[1] + half[1]), step)
    at = np.stack((x, y, 0 * x), -1)
    z = level + rough * (1.6 * ridges(at, 14, seed) + 0.8 * noise(at, 4.5, seed + 1) + 0.5 * noise(at, 2.0, seed + 2))
    if extra:
        z = z + extra(x, y)
    far = np.hypot((x - middle[0]) / half[0], (y - middle[1]) / half[1])
    return s.ground(x, y, z, earth(1.15), fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((far - 0.74) / 0.24, 0, 1))


# plates and shields ---------------------------------------------------------------------------------------------------------------------------


class Shell:
    """A curved plate: `outline(x, z)` is below 0 inside it, `bulge(x, z)` says where its middle surface lies on y."""

    def __init__(self, half, outline, bulge, thick):
        self.half, self.outline, self.bulge, self.thick = np.array(half, float), outline, bulge, thick

    def box(self):
        return -self.half, self.half

    def __call__(self, p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        return np.maximum((np.abs(y - self.bulge(x, z)) - self.thick / 2) * 0.85, self.outline(x, z))


def shield_outline(x, z, wide=31.0, tall=44.0, share=1.0):
    """A soldier's shield: level on top, straight sides, a blunt point below."""
    w = wide * np.interp(z, (-tall, -tall * 0.72, -tall * 0.30, tall * 0.2, tall), (0.10, 0.52, 0.90, 1.0, 0.96)) * share
    return np.maximum(np.abs(x) - w, np.maximum(z - tall * share, -tall * share - z))


@functools.cache
def shield(dents=0):
    """The iron shield, 62 by 88 cm, its front to -y: (plate, rim with its rivets and its boss)."""
    rng = np.random.default_rng(5)
    hits = [(rng.uniform(-20, 20), rng.uniform(-24, 32), rng.uniform(4.5, 8.5), rng.uniform(1.6, 3.4)) for _ in range(dents)]

    def bulge(x, z):
        y = 0.0085 * x**2 + 0.0012 * z**2 - 5.5
        for a, b, r, deep in hits:
            q = np.hypot(x - a, z - b) / r
            y = y + deep * np.exp(-((q * 1.15) ** 2)) - 0.30 * deep * np.exp(-(((q - 1.35) / 0.35) ** 2))
        return y
    f = Field((-35, -12, -48), (35, 12, 48), 0.6)
    f.add(Shell((34, 11, 47), shield_outline, bulge, 1.3), 0.05)
    f.add(Shell((34, 11, 47), lambda x, z: np.abs(x) - 1.5 + 0 * z + 1e3 * (shield_outline(x, z) > -1), lambda x, z: bulge(x, z) - 0.7, 1.2), 0.5)
    rim = Field((-36, -13, -49), (36, 13, 49), 0.5)
    around = []
    for z in np.linspace(-43.5, 43.5, 50):
        w = 31.0 * np.interp(z, (-44, -31.7, -13.2, 8.8, 44), (0.10, 0.52, 0.90, 1.0, 0.96))
        around.append((w, z))
    line = np.array([(x, z) for x, z in around] + [(x, 43.5) for x in np.linspace(29, -29, 24)] + [(-x, z) for x, z in around[::-1]] + [(x, -44.0) for x in (-1, 0, 1)])
    p = np.stack((line[:, 0], bulge(line[:, 0], line[:, 1]), line[:, 1]), 1)
    rim.add(Tube(np.vstack((p, p[:1])), 1.55), 0.3)
    for i in range(0, len(p), 6):
        q = p[i] * (0.88, 1, 0.92)
        rim.add(Ball((q[0], bulge(q[0], q[2]) - 0.7, q[2]), (1.4, 1.0, 1.4)), 0.2)
    rim.add(Ball((0, bulge(0.0, 4.0) - 0.6, 4), (8.4, 5.6, 8.4)), 0.6)
    a = np.linspace(0, 2 * np.pi, 40)
    rim.add(Tube(np.stack((9.4 * np.cos(a), bulge(9.4 * np.cos(a), 4 + 9.4 * np.sin(a)) - 0.8, 4 + 9.4 * np.sin(a)), 1), 1.0), 0.3)
    return f, rim


def put_shield(turn, place, big=1.0, dents=0, bright=1.0):
    plate, rim = shield(dents)
    turn = np.asarray(turn, float) * big
    s.solid("shield", plate, steel(bright, 0.8), (0.10, 2.4), turn, place)
    s.solid("rim", rim, steel(bright * 1.35, 0.5), (0.06, 1.8), turn, place)


@functools.cache
def small_shield():
    """The round shield that hangs from the belt, 34 cm across, its front to -y."""
    f = Field((-19, -8, -19), (19, 6, 19), 0.35)
    f.add(Shell((18, 6, 18), lambda x, z: np.hypot(x, z) - 16.6, lambda x, z: 0.010 * (x**2 + z**2) - 2.5, 0.9), 0.05)
    a = np.linspace(0, 2 * np.pi, 70)
    f.add(Tube(np.stack((16.6 * np.cos(a), 0.3 + 0 * a, 16.6 * np.sin(a)), 1), 1.05), 0.3)
    f.add(Tube(np.stack((8.6 * np.cos(a), -2.1 + 0 * a, 8.6 * np.sin(a)), 1), 0.7), 0.3)
    f.add(Ball((0, -2.2, 0), (5.6, 4.4, 5.6)), 0.5)
    for b in np.radians(np.arange(0, 360, 30)):
        f.add(Ball((12.8 * np.cos(b), -1.3, 12.8 * np.sin(b)), (0.95, 0.8, 0.95)), 0.15)
    return f


def loose_plate(seed=1, wide=9.0, tall=12.0):
    """One torn piece of plate armour, a little bent, with rivet holes."""
    rng = np.random.default_rng(seed)
    a = np.linspace(0, 2 * np.pi, 9)[:-1] + rng.uniform(-0.25, 0.25, 8)
    r = rng.uniform(0.72, 1.05, 8)

    def outline(x, z):
        b = np.arctan2(z / tall, x / wide)
        edge = np.interp(b % (2 * np.pi), np.r_[a % (2 * np.pi), 0][np.argsort(np.r_[a % (2 * np.pi), 0])], np.r_[r, r[0]][np.argsort(np.r_[a % (2 * np.pi), 0])], period=2 * np.pi)
        return (np.hypot(x / wide, z / tall) - edge) * min(wide, tall)
    f = Field((-wide * 1.15, -5, -tall * 1.15), (wide * 1.15, 6, tall * 1.15), 0.28)
    f.add(Shell((wide * 1.1, 5, tall * 1.1), outline, lambda x, z: 0.028 * x**2 + 0.010 * z**2 - 1.5, 0.95), 0.05)
    for _ in range(3):
        b = rng.uniform(0, 2 * np.pi)
        f.cut(Cone((0.62 * wide * np.cos(b), -5, 0.62 * tall * np.sin(b)), (0.62 * wide * np.cos(b), 5, 0.62 * tall * np.sin(b)), 0.55, 0.55), 0.1)
    return f


def put_plates(rng, places, turns, sizes, bright=1.3):
    for spot, turn, size in zip(places, turns, sizes, strict=True):
        s.solid("plate", loose_plate(int(rng.integers(40))), steel(bright), (0.08, 2), np.asarray(turn, float) * size, spot)


# cloth ----------------------------------------------------------------------------------------------------------------------------------------


def streamer(points, wide, seed=1, torn=0.45, material=None, up=(0, 0, 1.0)):
    """A torn strip of banner cloth that flies along a line, `wide` across `up`."""
    line = spline(np.asarray(points, float), 60)
    t = np.linspace(0, 1, 60)
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    side = np.asarray(up, float) - way * (way @ np.asarray(up, float))[:, None]
    side /= np.linalg.norm(side, axis=1, keepdims=True) + 1e-9
    out = np.cross(way, side)
    u = np.linspace(-0.5, 0.5, 13)
    w = np.broadcast_to(np.interp(t, np.linspace(0, 1, len(np.atleast_1d(wide))), np.atleast_1d(wide)), (60,))
    net = np.stack([line[k] + side[k] * u[:, None] * w[k] + out[k] * (np.sin(u * 6 + 7 * t[k] + seed) * w[k] * 0.13)[:, None] for k in range(60)])
    return g.sheet(net, material or banner(1.25), 0.45, torn, seed)


# crossbows, bolts, machines -------------------------------------------------------------------------------------------------------------------


def put_bolt(tip, way, long=30.0, thick=0.75, big=1.0, bright=1.3, wood=False):
    """A bolt with its point at `tip`: steel head, wooden or iron shaft, leather vanes."""
    way = np.asarray(way, float) / np.linalg.norm(way)
    turn = frame(way, (0.31, 0.77, 0.43)) * big
    head = Field((-4 * thick, -4 * thick, -11 * thick), (4 * thick, 4 * thick, 0.6), 0.24 * thick)
    head.add(Cone((0, 0, -10 * thick), (0, 0, -6 * thick), 1.25 * thick, 1.35 * thick), 0.1)
    for k in range(4):
        b = np.pi / 2 * k
        head.add(Cone((np.cos(b) * 1.2 * thick, np.sin(b) * 1.2 * thick, -5.6 * thick), (0, 0, 0), 0.9 * thick, 0.10), 0.3 * thick)
    s.solid("head", head, steel(bright * 1.3), (0.03, 1.2), turn, tip)
    rod = Field((-5 * thick, -5 * thick, -long - 0.5), (5 * thick, 5 * thick, -8 * thick), 0.26 * thick)
    rod.add(Cone((0, 0, -long), (0, 0, -8.5 * thick), thick, thick), 0.05)
    s.solid("rod", rod, oak(1.2) if wood else steel(bright * 0.8), (0.04, 1.5), turn, tip)
    vane = Field((-5 * thick, -5 * thick, -long - 0.5), (5 * thick, 5 * thick, -long * 0.6), 0.22 * thick)
    for k in range(3):
        b = 2 * np.pi * k / 3
        vane.add(Box((np.cos(b) * 2.4 * thick, np.sin(b) * 2.4 * thick, -long * 0.88), (2.0 * thick, 0.24 * thick, long * 0.10), 0.05, (0, 0, np.degrees(b))), 0.05)
    s.solid("vane", vane, leather(), (0.03, 1), turn, tip)


@functools.cache
def crossbow(heavy=False):
    """A crossbow that aims along +z, its bow along x, its upper side +y; the hand holds the origin. (wood, iron, bow, string)"""
    k = 1.55 if heavy else 1.0
    wood = Field((-6 * k, -13 * k, -34 * k), (6 * k, 7 * k, 34 * k), 0.36 * k)
    wood.add(Box((0, 1.5 * k, 8 * k), (2.3 * k, 2.4 * k, 22 * k), 0.8 * k), 0.1)
    wood.add(Cone((0, 0.5 * k, -13 * k), (0, -2.5 * k, -31 * k), 2.6 * k, 3.2 * k), 2 * k)
    wood.add(Box((0, -3.6 * k, -31 * k), (2.0 * k, 5.4 * k, 1.8 * k), 0.8 * k), 1.5 * k)
    wood.add(Cone((0, 0, -3 * k), (0, -10 * k, -7 * k), 2.0 * k, 1.8 * k), 1.0 * k)
    wood.cut(Box((0, 4.0 * k, 12 * k), (0.65 * k, 1.0 * k, 20 * k), 0.2), 0.1)
    iron = Field((-7 * k, -7 * k, -14 * k), (7 * k, 8 * k, 44 * k), 0.34 * k)
    for z, h in ((-6, 1.5), (10, 1.1), (27, 2.0)):
        iron.add(Box((0, 1.5 * k, z * k), (2.75 * k, 2.85 * k, h * k), 0.4 * k), 0.1)
    iron.cut(Box((0, 5 * k, 12 * k), (0.7 * k, 2.2 * k, 30 * k), 0.1), 0.1)
    a = np.linspace(-0.15, np.pi + 0.15, 20)
    iron.add(Tube(np.stack((5.0 * k * np.cos(a), 1.5 * k + 0 * a, (31 + 9 * np.sin(a)) * k), 1), 0.75 * k), 0.4 * k)
    iron.add(Tube(spline(np.array(((0, -1.2, 1), (0, -4.8, 0.5), (0, -6.0, -3.5))) * k, 12), 0.6 * k), 0.3 * k)
    iron.add(Cone((0, 4.4 * k, -4.5 * k), (0, 4.4 * k, -2.5 * k), 1.7 * k, 1.7 * k), 0.4 * k)
    bow = Field((-34 * k, -2 * k, 8 * k), (34 * k, 6 * k, 34 * k), 0.40 * k)
    x = np.linspace(-31, 31, 40)
    z = 27.5 - 0.0125 * x**2 + 3.0 * np.clip((np.abs(x) - 26) / 5, 0, 1) ** 2
    for y in (-0.9, 0.0, 0.9):
        bow.add(Tube(np.stack((x, 1.8 + y + 0 * x, z), 1) * k, np.interp(np.abs(x), (0, 31), (1.25, 0.62)) * k), 0.8 * k)
    line = np.array(((-30.2, 2.6, 16.5), (0, 3.6, -2.2), (30.2, 2.6, 16.5))) * k
    return wood, iron, bow, line


def put_crossbow(turn, place, big=1.0, *, heavy=False, bolt=True, loosed=False, bright=1.25):
    wood, iron, bow, line = crossbow(heavy)
    turn, place = np.asarray(turn, float) * big, np.asarray(place, float)
    s.solid("wood", wood, oak(1.25), (0.05, 2), turn, place)
    s.solid("iron", iron, steel(bright), (0.04, 1.8), turn, place)
    s.solid("bow", bow, steel(bright * 1.15), (0.05, 2), turn, place)
    k = 1.55 if heavy else 1.0
    if loosed:
        line = line.copy()
        line[1] = (0, 3.0 * k, 15.8 * k)
    g.rope(np.vstack([np.linspace(line[0], line[1], 20), np.linspace(line[1], line[2], 20)[1:]]) @ turn.T + place, 0.42 * k * big, rope_stuff())
    if bolt:
        put_bolt(place + turn @ np.array((0, 4.0 * k, 36 * k)), turn @ np.array((0, 0, 1.0)), 38 * k * big, 0.72 * k * big)


def put_ballista(turn, place, big=1.0, *, plated=False, bolt=True):
    """A squat ballista, about 170 cm wide: it aims along -y, its foot on z = 0."""
    turn, place = np.asarray(turn, float) * big, np.asarray(place, float)
    wood = Field((-54, -66, -4), (54, 78, 84), 1.0)
    # THE FOOT: one thick stake with three struts.
    wood.add(Cone((0, 4, -4), (0, 4, 44), 7.0, 6.0), 0.4)
    for x, y in ((-36, 26), (36, 26), (0, -34)):
        wood.add(Cone((x, y + 4, 0), (0, 4, 34), 4.4, 4.0), 0.8)
    wood.add(Box((0, 14, 50), (6.0, 58, 5.0), 1.0), 0.4)
    for side in (-1, 1):
        wood.add(Box((side * 20, -34, 56), (5.4, 6.5, 22), 1.0), 0.3)
    for z in (36, 76):
        wood.add(Box((0, -34, z), (28, 6.5, 4.0), 1.0), 0.3)
    wood.cut(Box((0, 0, 55.5), (1.7, 70, 2.2), 0.3), 0.2)
    s.solid("wood", wood, oak(1.3), (0.16, 3), turn, place)
    iron = Field((-32, -46, 28), (32, 78, 84), 0.8)
    for z in (36, 76):
        for x in (-24, 0, 24):
            iron.add(Box((x, -34, z), (2.0, 7.2, 4.7), 0.4), 0.1)
    for side in (-1, 1):
        iron.add(Box((side * 20, -34, 45), (6.1, 7.2, 1.6), 0.4), 0.1)
        iron.add(Box((side * 20, -34, 67), (6.1, 7.2, 1.6), 0.4), 0.1)
    for y in (-14, 24, 60):
        iron.add(Box((0, y, 50), (6.8, 2.0, 5.7), 0.4), 0.1)
    s.solid("iron", iron, steel(1.2), (0.08, 2), turn, place)
    tips = []
    for side in (-1, 1):
        # THE THICK ROPE BUNDLE that is twisted, and the arm that stands in it.
        for q in range(5):
            b = 2 * np.pi * q / 5
            z = np.linspace(40, 73, 14)
            twist = b + 0.10 * (z - 56)
            c, f, _ = tube_mesh(np.stack((side * 12.5 + 2.4 * np.cos(twist), -34 + 2.4 * np.sin(twist), z), 1) @ turn.T + place, np.full(14, 1.7 * big), 10)
            kit.new_mesh("bundle", c, f).data.materials.append(rope_stuff())
        arm = np.array(((side * 12, -34, 56), (side * 34, -26, 57), (side * 52, -10, 57.0)))
        c, f, _ = tube_mesh(spline(arm, 24) @ turn.T + place, np.linspace(4.6, 2.6, 24) * big, 16)
        kit.new_mesh("arm", c, f).data.materials.append(oak(1.3))
        for q in (0.35, 0.65, 0.92):
            spot, ahead = spline(arm, 50)[int(q * 49)], arm[2] - arm[1]
            c, f, _ = tube_mesh(np.array([spot + ahead * k for k in (-0.05, 0.0, 0.05)]) @ turn.T + place, np.full(3, np.interp(q, (0, 1), (5.2, 3.2)) * big), 16)
            kit.new_mesh("band", c, f).data.materials.append(steel(1.2))
        tips.append(arm[2])
    line = np.vstack((np.linspace(tips[0], (0, 34, 57), 20), np.linspace((0, 34, 57), tips[1], 20)[1:]))
    g.rope(line @ turn.T + place, 1.0 * big, rope_stuff())
    if bolt:
        put_bolt(place + turn @ np.array((0, -78, 57.5)), turn @ np.array((0, -1.0, 0)), 112 * big, 2.0 * big, wood=True)
    if plated:
        for x, lean in ((-31, 16), (31, -16)):
            f = Field((-19, -5, -31), (19, 5, 31), 0.6)
            f.add(Box((0, 0, 0), (17, 0.9, 29), 0.5), 0.05)
            for a in (-14, 14):
                for z in np.linspace(-25, 25, 5):
                    f.add(Ball((a, -1.0, z), (1.6, 1.1, 1.6)), 0.2)
            s.solid("plate", f, steel(1.0, 0.9), (0.14, 3), turn @ _rotation((0, 0, lean)), place + turn @ np.array((x, -45, 48)))


@functools.cache
def iron_pot(ribs=9):
    """A ribbed iron pot, 26 cm across, its lid at the top; its middle at the origin."""
    f = Field((-16, -16, -16), (16, 16, 17), 0.35)
    f.add(Ball((0, 0, 0), (12.4, 12.4, 11.6)), 0.1)
    for k in range(ribs):
        b = 2 * np.pi * k / ribs
        q = np.radians(np.linspace(-68, 66, 20))
        f.add(Tube(np.stack((12.6 * np.cos(q) * np.cos(b), 12.6 * np.cos(q) * np.sin(b), 11.8 * np.sin(q)), 1), 1.35), 0.7)
    a = np.linspace(0, 2 * np.pi, 50)
    for z, r, thick in ((0.0, 12.9, 1.3), (11.4, 6.6, 1.3)):
        f.add(Tube(np.stack((r * np.cos(a), r * np.sin(a), z + 0 * a), 1), thick), 0.5)
    f.add(Drum((0, 0, 9.5), (0, 0, 13.0), 6.4, 5.6), 0.4)
    f.add(Drum((0, 0, 12.5), (0, 0, 16.0), 1.5, 1.9), 0.4)
    return f


@functools.cache
def knife():
    """A throwing knife, 24 cm, its point at the origin, its handle toward -z: (steel, grip)."""
    f = Field((-3, -1.4, -15), (3, 1.4, 0.5), 0.13)
    f.add(Box((0, 0, -8), (1.7, 0.30, 5.6), 0.1), 0.05)
    f.add(Cone((0, 0, -3), (0, 0, 0), 0.32, 0.04), 1.5)
    for x in (-0.8, 0.8):
        f.add(Cone((x, 0, -3.2), (0, 0, 0), 0.45, 0.04), 0.7)
    h = Field((-2.6, -2, -25), (2.6, 2, -12.5), 0.16)
    h.add(Cone((0, 0, -13.5), (0, 0, -23), 1.0, 1.25), 0.2)
    h.add(Box((0, 0, -13.6), (2.1, 0.9, 0.6), 0.25), 0.2)
    return f, h


def put_knife(tip, way, big=1.0, flat=(0.3, 0.8, 0.3)):
    blade, grip = knife()
    turn = frame(way, flat) * big
    s.solid("knife", blade, steel(1.9, 0.2), (0.02, 1), turn, tip)
    s.solid("grip", grip, leather(), (0.03, 1), turn, tip)


@functools.cache
def keg():
    """A small powder keg, 34 cm long, along z: (staves, hoops)."""
    f = Field((-14, -14, -19), (14, 14, 19), 0.4)
    for k in range(14):
        b = 2 * np.pi * k / 14
        z = np.linspace(-16.5, 16.5, 12)
        r = 9.6 - 0.0098 * z**2
        f.add(Tube(np.stack((r * np.cos(b), r * np.sin(b), z), 1), 2.15), 0.10)
    f.add(Drum((0, 0, -15), (0, 0, 15), 8.6, 8.6), 0.2)
    hoops = Field((-14, -14, -19), (14, 14, 19), 0.35)
    a = np.linspace(0, 2 * np.pi, 50)
    for z in (-14.5, -7, 7, 14.5):
        r = 11.6 - 0.0098 * z**2
        for off in (-0.9, 0, 0.9):
            hoops.add(Tube(np.stack((r * np.cos(a), r * np.sin(a), z + off + 0 * a), 1), 0.7), 0.3)
    return f, hoops


@functools.cache
def claw():
    """An iron claw with four hooks, 40 cm tall, its eye above at +z, its points down."""
    f = Field((-20, -20, -23), (20, 20, 24), 0.4)
    f.add(Cone((0, 0, -10), (0, 0, 15), 2.6, 2.0), 0.3)
    a = np.linspace(0, 2 * np.pi, 24)
    f.add(Tube(np.stack((3.6 * np.cos(a), 0 * a, 18.5 + 3.6 * np.sin(a)), 1), 1.15), 0.5)
    for k in range(4):
        b = np.pi / 2 * k + 0.5
        p = spline(np.array(((0, 0, -9), (9, 0, -3), (15.5, 0, -9), (14, 0, -21.0))), 26)
        p = np.stack((p[:, 0] * np.cos(b), p[:, 0] * np.sin(b), p[:, 2]), 1)
        f.add(Tube(p, np.interp(np.linspace(0, 1, 26), (0, 0.6, 1), (2.3, 1.9, 0.12))), 0.8)
    f.add(Ball((0, 0, -9), (3.8, 3.8, 3.2)), 0.8)
    return f


def put_lash(line, thick=1.3, tip=0.25, count=260):
    """A plaited leather lash along a line."""
    line = spline(np.asarray(line, float), count)
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    one = np.cross(way, (0.21, 0.9, 0.37))
    one /= np.linalg.norm(one, axis=1, keepdims=True)
    two = np.cross(way, one)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    r = thick * np.interp(gone / gone[-1], (0, 1), (1, tip))
    for k in range(4):
        a = 2 * np.pi * k / 4 + (1 if k % 2 else -1) * gone / (thick * 1.5)
        p = line + (0.50 * r)[:, None] * (np.cos(a)[:, None] * one + np.sin(a)[:, None] * two)
        c, f, _ = tube_mesh(p, 0.62 * r, 9)
        kit.new_mesh("lash", c, f).data.materials.append(leather())
    return line, r
