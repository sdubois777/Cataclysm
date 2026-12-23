"""Six ideas to choose from: three for the Trap and three for the Gadget, which are plain cones in the game today.

    blender --background --factory-startup -t 4 --python device_ideas.py -- <folder>

THESE ARE NOT MODELS FOR THE GAME: nothing here counts triangles or has a picture of its surface. They only have to show the owner
what each idea is, waiting and at work, from near and from the game's camera. They belong to no Cataclysm: worn iron, wood, leather,
clay and bone. What gives each its colour is the light inside, which takes the colour of the skill it holds; here it is a pale gold.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import blender_kit as kit  # noqa: E402
import numpy as np  # noqa: E402
from field import noise, ridges, spline, tube_mesh  # noqa: E402

LIGHT = (1.0, 0.42, 0.09)


# what they are made of --------------------------------------------------------------------------------------------------------


def iron():
    n = kit.Nodes("iron")
    fine, wide = n.noise(1.1, 6, 0.65), n.noise(9, 4, 0.6)
    colour = n.mix((0.030, 0.029, 0.029), (0.13, 0.125, 0.12), n.fit(fine, 0.36, 0.72))
    n.set(Base_Color=n.mix(colour, (0.085, 0.034, 0.014), n.fit(wide, 0.50, 0.64, 0, 0.85)), Roughness=n.fit(fine, 0.3, 0.7, 0.32, 0.66), Metallic=0.55)
    n.set(Normal=n.bump(fine, 0.12, n.bump(n.noise(3.2, 3), 0.25)))
    return n.material


def wood():
    n = kit.Nodes("wood")
    grain, wide = n.noise(1.6, 6, 0.65, (1, 1, 0.10), 0.6), n.noise(12, 3)
    colour = n.mix((0.018, 0.011, 0.007), (0.095, 0.060, 0.036), n.fit(grain, 0.36, 0.66))
    n.set(Base_Color=n.mix(colour, (0.045, 0.040, 0.035), n.fit(wide, 0.48, 0.68, 0, 0.7)), Roughness=0.78, Normal=n.bump(grain, 0.35))
    return n.material


def leather():
    n = kit.Nodes("leather")
    fine, wide = n.noise(0.7, 6, 0.65), n.noise(5, 4)
    n.set(Base_Color=n.mix((0.022, 0.013, 0.008), (0.090, 0.052, 0.030), n.fit(wide, 0.34, 0.68)), Roughness=n.fit(fine, 0.3, 0.7, 0.42, 0.75), Normal=n.bump(fine, 0.10))
    return n.material


def bone():
    n = kit.Nodes("bone")
    streaks, stains = n.noise(0.9, 5, 0.62, (1, 1, 0.2)), n.noise(4.5, 4)
    colour = n.mix((0.17, 0.105, 0.055), (0.50, 0.43, 0.31), n.fit(stains, 0.20, 0.60))
    n.set(Base_Color=n.mix(colour, (0.07, 0.042, 0.024), n.fit(streaks, 0.58, 0.76, 0, 0.6)), Roughness=0.55, Normal=n.bump(streaks, 0.12))
    return n.material


def clay():
    n = kit.Nodes("clay")
    fine, wide = n.noise(1.0, 6, 0.65), n.noise(11, 4)
    colour = n.mix((0.060, 0.034, 0.022), (0.165, 0.098, 0.064), n.fit(wide, 0.34, 0.66))
    n.set(Base_Color=n.mix(colour, (0.030, 0.025, 0.022), n.fit(fine, 0.52, 0.72, 0, 0.8)), Roughness=0.82, Normal=n.bump(fine, 0.12))
    glow = n.math("MULTIPLY", n.layer("crack"), n.fit(fine, 0.3, 0.6, 0.4, 1.0))
    n.set(Emission_Color=LIGHT, Emission_Strength=n.math("MULTIPLY", glow, 4.0))
    return n.material


def light(strength=2.6):
    """The skill that waits inside: not an even lamp but embers with dark between them, and flames one can see through at their edge."""
    n = kit.Nodes("light")
    fire = n.fit(n.noise(5.0, 6, 0.62, (1, 1, 0.55), 1.6), 0.40, 0.68, 0.03, 1.0)
    n.set(Base_Color=(0.02, 0.010, 0.005), Roughness=0.7, Emission_Color=n.mix((0.75, 0.11, 0.015), (1.0, 0.60, 0.22), fire), Emission_Strength=n.math("MULTIPLY", fire, strength))
    edge = n.tree.nodes.new("ShaderNodeLayerWeight")
    n.put(edge.inputs["Blend"], 0.45)
    n.set(Alpha=n.math("MULTIPLY", n.fit(edge.outputs["Facing"], 0.85, 0.25), n.fit(fire, 0.0, 0.35, 0.35, 1.0)))
    n.material.surface_render_method = "BLENDED"
    return n.material


# simple bodies ------------------------------------------------------------------------------------------------------------------


class Workshop:
    """Puts parts of one idea at its place. Every part is a little crooked, each in its own way."""

    def __init__(self, place, turn, seed):
        self.place, self.rng = np.array(place, float), np.random.default_rng(seed)
        a = np.radians(turn)
        self.turn = np.array(((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1)))
        self.stuff = {"iron": iron(), "wood": wood(), "leather": leather(), "bone": bone(), "clay": clay(), "light": light()}

    def add(self, corners, faces, of, uneven=0.25, wave=6.0):
        corners = np.asarray(corners, float)
        if uneven:
            where = corners + self.rng.uniform(0, 500, 3)
            corners = corners + uneven * np.stack([noise(where, wave, k) for k in (1, 2, 3)], -1)
        thing = kit.new_mesh(of, corners @ self.turn.T + self.place, faces)
        thing.data.materials.append(self.stuff[of])
        return thing

    def rod(self, points, thick, of="iron", sides=14, uneven=0.25, flat=None):
        """A bar along some points; `flat` squeezes it along one direction, which makes a strap or a blade of it."""
        points = np.asarray(points, float)
        many = max(12, 10 * len(points))
        line = spline(points, many) if len(points) > 2 else points[0] + np.linspace(0, 1, many)[:, None] * (points[1] - points[0])
        thick = np.atleast_1d(np.asarray(thick, float))
        r = np.interp(np.linspace(0, 1, many), np.linspace(0, 1, len(thick)), thick)
        corners, faces, *_ = tube_mesh(line, r, sides)
        if flat is not None:
            way, share = np.asarray(flat[:3], float) / np.linalg.norm(flat[:3]), flat[3]
            middle = np.vstack((np.repeat(line, sides, 0), line[[0, -1]]))
            off = corners - middle
            corners = middle + off - (off @ way)[:, None] * way * (1 - share)
        return self.add(corners, faces, of, uneven)

    def lathe(self, profile, of, at=(0, 0, 0), around=160, uneven=0.4, keep=None, lay=None):
        """A body turned round the upright line from (radius, height) pairs. `keep` leaves some of its faces out."""
        profile = spline(np.asarray(profile, float), 12 * len(profile))
        a = np.linspace(0, 2 * np.pi, around, endpoint=False)
        r, z = np.maximum(profile[:, 0], 0.01)[:, None], profile[:, 1][:, None]
        corners = np.stack((r * np.cos(a), r * np.sin(a), z + 0 * a), -1).reshape(-1, 3)
        i, j = np.meshgrid(np.arange(len(profile) - 1), np.arange(around), indexing="ij")
        n = (j + 1) % around
        faces = np.stack((i * around + j, i * around + n, (i + 1) * around + n, (i + 1) * around + j), -1).reshape(-1, 4)
        veins = ridges(corners, 19.0, 5, 1)
        crack = np.clip((veins - np.quantile(veins, 0.93)) * 25, 0, 1)
        if keep is not None:
            faces = faces[keep(corners[faces].mean(1))]
        if lay is not None:
            corners = corners @ np.asarray(lay).T
        thing = self.add(corners + at, faces, of, uneven)
        kit.paint(thing, "crack", crack)
        return thing

    def lump(self, at, size, of, uneven=0.3):
        b = np.linspace(-np.pi / 2, np.pi / 2, 14)
        return self.lathe(np.stack((np.cos(b) * size, np.sin(b) * size), 1), of, at, 28, uneven)

    def bound(self, at, way, r, wide, turns=6):
        """Leather or cord wound round a joint."""
        way = np.asarray(way, float) / np.linalg.norm(way)
        side = np.cross(way, (0.3, 0.2, 0.9))
        side /= np.linalg.norm(side)
        other, t = np.cross(way, side), np.linspace(0, 1, turns * 12)
        a = 2 * np.pi * turns * t
        self.rod(np.asarray(at) + (t - 0.5)[:, None] * wide * way + r * (np.cos(a)[:, None] * side + np.sin(a)[:, None] * other), wide / turns * 0.62, "leather", 6, 0.12)

    def lamp(self, at, watts=0.5):
        """The light it throws on the floor round it."""
        data = kit.bpy.data.lights.new("glow", "POINT")
        data.energy, data.color, data.shadow_soft_size = watts * 1e4, LIGHT, 6
        thing = kit.bpy.data.objects.new("glow", data)
        thing.location = np.asarray(at, float) @ self.turn.T + self.place
        kit.bpy.context.scene.collection.objects.link(thing)


def ring(radius, high, start=0.0, stop=2 * np.pi, many=14):
    a = np.linspace(start, stop, many)
    return np.stack((radius * np.cos(a), radius * np.sin(a), 0 * a + high), 1)


# the traps --------------------------------------------------------------------------------------------------------------------------


def jaws(w: Workshop, shut):
    """1. AN IRON JAW: two forged half rings with teeth of unequal length; the skill burns in the plate one steps on."""
    lift = np.radians(76 if shut else 7)
    for side in (1, -1):
        a = np.linspace(0.05, np.pi - 0.05, 13)
        arc = np.stack((27 * np.cos(a), side * 25 * np.sin(a) * np.cos(lift), 4 + 25 * np.sin(a) * np.sin(lift)), 1)
        w.rod(arc, (1.7, 1.4, 1.6, 1.4, 1.7), uneven=0.5)
        for k in range(9):
            b = np.pi * (k + 0.8 + w.rng.uniform(-0.2, 0.2)) / 9.6
            root = np.array((27 * np.cos(b), side * 25 * np.sin(b) * np.cos(lift), 4 + 25 * np.sin(b) * np.sin(lift)))
            up = np.array((0, side * -np.sin(lift), np.cos(lift)))
            w.rod((root, root + up * w.rng.uniform(5.5, 10.5) + w.rng.normal(0, 0.8, 3)), (1.5, 1.0, 0.15), sides=6, uneven=0.2)
        w.rod(((side * 27, 0, 3), (side * 34, 0, 5.5), (side * 43, 2 * side, 2)), (2.6, 2.0, 1.4), flat=(0, 0, 1, 0.45))
        w.lump((side * 27, 0, 4), 3.4, "iron")
    w.rod(((-27, 0, 2), (0, 0, 1.2), (27, 0, 2)), 2.4, flat=(0, 0, 1, 0.4))
    w.rod(((0, -18, 1.6), (0, 0, 1.0), (0, 18, 1.6)), 2.0, flat=(0, 0, 1, 0.4))
    w.lathe(((0, 1.4), (9.5, 1.4), (10.5, 2.4), (9.5, 3.4), (7.8, 3.0), (7.4, 2.2)), "iron")
    w.lathe(((0, 2.6), (4, 2.8), (7.4, 2.3)), "light")
    w.rod([(-43 - 5 * k, 6 * np.sin(k * 0.9), 1.2) for k in range(7)], [1.4 if k % 2 else 0.8 for k in range(28)])
    w.rod(((-74, -2, 13), (-73, -3, -3)), (2.2, 1.6), "iron")
    w.lamp((0, 0, 14), 0.10 if not shut else 0.3)


def urn(w: Workshop, broken):
    """2. A SEALED URN, sunk into the floor to its shoulder: what it holds shows through the cracks. It bursts."""
    line = ((14, -6), (20, 2), (23, 11), (21, 19), (14, 25), (9.5, 28), (9.8, 31), (12, 33), (11, 34.5))
    if broken:
        w.lathe(line, "clay", keep=lambda p: (p[:, 2] < 7 + 6 * np.sin(3 * np.arctan2(p[:, 1], p[:, 0]) + 1)))
        for k in range(13):
            a, far = 2.4 * k, w.rng.uniform(27, 62)
            size, at = w.rng.uniform(0.35, 0.8), np.array((far * np.cos(a), far * np.sin(a), w.rng.uniform(0, 26) if k % 3 == 0 else 0.5))
            part = w.rng.uniform(0, 2 * np.pi)
            q, _ = np.linalg.qr(w.rng.normal(size=(3, 3)))
            w.lathe([(r * size, h * size) for r, h in line], "clay", at, 40, 0.3, lambda p, part=part: np.abs((np.arctan2(p[:, 1], p[:, 0]) - part + np.pi) % (2 * np.pi) - np.pi) < 0.42, q)
        w.lathe(((0, 3), (10, 4), (15, 12), (11, 26), (4, 44), (0.2, 54)), "light", uneven=6.0)
        w.lamp((0, 0, 40), 1.0)
        return
    w.lathe(line, "clay")
    w.lathe(((12.6, 32), (13.2, 34), (9, 37), (3, 38.5), (0, 39)), "leather", uneven=0.9)
    w.bound((0, 0, 30), (0, 0, 1), 10.2, 3.6, 4)
    for k in range(3):
        a = 2.1 * k + 0.4
        w.rod(((9 * np.cos(a), 9 * np.sin(a), 36), (17 * np.cos(a), 17 * np.sin(a), 30), (23.5 * np.cos(a + 0.1), 23.5 * np.sin(a + 0.1), 14)), 0.7, "leather")
        w.lump((23.2 * np.cos(a + 0.1), 23.2 * np.sin(a + 0.1), 13), 1.7, "bone")
    for k in range(9):
        a = 0.7 * k
        w.rod(((24 * np.cos(a), 24 * np.sin(a), 0), (30 * np.cos(a + 0.1), 30 * np.sin(a + 0.1), 2.4)), (4.5, 1.2), "clay", 8, 1.4, (0, 0, 1, 0.5))
    w.lamp((0, 0, 24), 0.16)


def claw(w: Workshop, open_):
    """3. A FOLDED CLAW: five iron fingers closed over a stone in which the skill waits. They spring apart and it goes off."""
    w.lathe(((0, 0), (17, 0.5), (18, 3), (13, 6), (9, 7)), "iron", uneven=0.7)
    for k in range(5):
        a = 2 * np.pi * (k + w.rng.uniform(-0.12, 0.12)) / 5
        out, long = np.array((np.cos(a), np.sin(a), 0)), w.rng.uniform(0.88, 1.12)
        shape = ((13, 3), (30, 9), (42, 3), (52, 1)) if open_ else ((13, 3), (21, 15), (14, 28), (2.5, 34))
        w.rod([out * r * (long if r > 14 else 1) + (0, 0, h * long) for r, h in shape], (2.6, 2.4, 2.0, 1.5, 0.3), flat=(-np.sin(a), np.cos(a), 0, 0.75))
        joint = out * shape[1][0] * long + (0, 0, shape[1][1] * long)
        w.lump(joint, 3.1, "iron")
        w.bound(out * 16 + (0, 0, 6 if open_ else 8), out + (0, 0, 0.7), 2.8, 4.0, 4)
    w.lump((0, 0, 16), 9.5 if not open_ else 8.0, "light", 1.6)
    if open_:
        w.lathe(((0, 10), (7, 20), (13, 32), (8, 48), (2, 62), (0.1, 70)), "light", uneven=7.0)
    w.lamp((0, 0, 36), 0.2 if not open_ else 1.0)


# the gadgets --------------------------------------------------------------------------------------------------------------------------


def bolt_thrower(w: Workshop, works):
    """4. A BOLT-THROWER on three legs: a heavy bow of iron and horn on a post, the skill in a cage where the bolt would lie."""
    for k in range(3):
        a = 2 * np.pi * k / 3 + 0.5
        foot = np.array((44 * np.cos(a), 44 * np.sin(a), 0))
        w.rod(((0, 0, 66), foot * 0.45 + (0, 0, 40), foot), (4.2, 3.6, 3.0), "wood", uneven=1.0)
        w.rod((foot + (0, 0, 9), foot * 1.06 - (0, 0, 3)), (3.8, 0.6), "iron", 8)
        w.bound(foot * 0.36 + (0, 0, 45), foot * -0.5 + (0, 0, 60), 4.4, 7)
    w.lathe(((5, 60), (8, 62), (8, 68), (5, 72)), "iron")
    w.rod(((-38, 0, 80), (0, 0, 82), (46, 0, 86)), (4.2, 5.0, 4.0), "wood", 8, 0.6)
    pull = 22 if not works else 6
    for side in (1, -1):
        w.rod(((40, 0, 86), (38, side * 22, 88), (28 if not works else 34, side * 44, 90), (18 if not works else 30, side * 56, 92)), (4.0, 3.2, 2.2, 1.1), "iron", flat=(0, 0, 1, 1.0))
        w.rod(((37, side * 6, 86.5), (35, side * 22, 88.5), (27 if not works else 32, side * 38, 90)), (3.6, 2.8, 1.4), "bone")
        w.rod(((18 if not works else 30, side * 56, 92), (18 - pull if not works else 30, 0, 90)), 0.55, "leather", 6, 0.1)
        w.bound((38, side * 9, 87), (0, 1, 0), 4.6, 6)
    cage(w, (6, 0, 98), 11)
    w.rod(((-38, 0, 80), (-46, 0, 72), (-44, 0, 60)), (2.4, 2.0, 1.4))
    if works:
        w.rod(((52, 0, 92), (90, 0, 95), (150, 0, 98)), (4.0, 2.4, 0.3), "light", uneven=1.2)
        w.lamp((80, 0, 96), 0.7)
    w.lamp((6, 0, 98), 0.25)


def cage(w: Workshop, at, size, bars=7):
    """Bent iron bars round a burning core."""
    at = np.asarray(at, float)
    for k in range(bars):
        a = 2 * np.pi * (k + w.rng.uniform(-0.1, 0.1)) / bars
        out = np.array((np.cos(a), np.sin(a), 0)) * size
        w.rod((at - (0, 0, size * 1.1), at + out * 0.95 - (0, 0, size * 0.45), at + out + (0, 0, size * 0.4), at + (0, 0, size * 1.25)), 0.9, uneven=0.4)
    w.rod(ring(size * 0.98, 0) + at, 0.9)
    w.lump(at + (0, 0, size * 1.3), size * 0.2, "iron")
    w.lump(at, size * 0.62, "light", 1.2)


def lantern(w: Workshop, works):
    """5. A CROOKED LANTERN STAFF driven into the floor: an iron hook, chains, and a cage that swings toward the enemy as it casts."""
    w.rod(((0, 0, -4), (3, 1, 40), (-3, -2, 84), (4, 0, 122), (18, 0, 144), (34, 0, 140), (38, 0, 128)), (4.0, 3.6, 3.3, 3.0, 2.6, 2.0, 1.2), "wood", uneven=1.4)
    for z, wide in ((30, 9), (86, 12), (120, 8)):
        w.bound((np.interp(z, (0, 40, 84, 122), (0, 3, -3, 4)), 0, z), (0, 0, 1), 4.0, wide, 7)
    for k in range(6):
        a = 1.05 * k
        w.rod(((3 * np.cos(a), 3 * np.sin(a), 12), (13 * np.cos(a), 13 * np.sin(a), 5), (19 * np.cos(a), 19 * np.sin(a), -3)), (2.2, 2.0, 0.6), uneven=0.5)
    swing = np.array((26.0, 0, 12.0)) if works else np.zeros(3)
    core = np.array((38.0, 0, 96)) + swing
    w.rod(((38, 0, 128), (np.array((38, 0, 128)) + core + (0, 0, 20)) / 2, core + (0, 0, 19)), [1.3 if k % 2 else 0.7 for k in range(14)])
    cage(w, core, 14, 8)
    for k in range(4):
        w.rod(((-2, 2, 104 - k * 6), (-9 - k, 5 + 3 * k, 97 - 7 * k), (-10 - k, 6 + 3 * k, 86 - 8 * k)), (0.5, 0.45), "leather", 6)
        w.rod(((-10 - k, 6 + 3 * k, 86 - 8 * k), (-10 - k, 6 + 3 * k, 77 - 8 * k)), (1.3, 0.2), "bone", 6)
    if works:
        w.rod((core + (10, 0, 0), core + (45, 0, -10), core + (95, 0, -36)), (6.0, 3.4, 0.3), "light", uneven=2.0)
        w.lamp(core + (45, 0, 0), 0.7)
    w.lamp(core, 0.35)


def idol(w: Workshop, works):
    """6. A HORNED IDOL: a beast's skull on a bound post, iron nails through it; its sockets burn and its jaw falls open as it casts."""
    w.rod(((0, 0, -4), (1, 0, 40), (-1, 0, 88)), (8.0, 6.4, 5.4), "wood", uneven=1.6)
    for k in range(4):
        a = np.pi / 2 * k + 0.6
        w.rod(((26 * np.cos(a), 26 * np.sin(a), -2), (15 * np.cos(a), 15 * np.sin(a), 14), (6 * np.cos(a), 6 * np.sin(a), 34)), (3.6, 3.2, 2.2), "wood", uneven=1.2)
    for z, wide in ((36, 10), (62, 9), (80, 9)):
        w.bound((0, 0, z), (0, 0, 1), 6.6, wide, 7)
    # THE SKULL looks along +X: brain case, brow, a long snout, cheeks, teeth.
    brow = (0, 0, 102)
    w.rod(((-13, 0, 101), (-4, 0, 105), (8, 0, 103), (22, 0, 97), (36, 0, 91)), (6, 11.5, 10.5, 7.0, 3.4), "bone", 24, 1.2)
    for side in (1, -1):
        w.rod(((-4, side * 9, 100), (6, side * 11.5, 98), (18, side * 7, 93), (30, side * 4, 90)), (2.8, 3.2, 2.4, 1.6), "bone", uneven=0.6)
        w.rod(((-2, side * 8, 110), (9, side * 10, 108), (14, side * 6, 103)), (3.2, 3.6, 2.4), "bone", uneven=0.6)
        w.lump((9.5, side * 8.6, 102.5), 3.6, "light", 0.4)
        w.rod(((-6, side * 9, 109), (-14, side * 24, 118), (-10, side * 39, 113), (4, side * 44, 100), (15, side * 38, 95)), (4.8, 4.2, 3.4, 2.2, 0.4), "bone", 16, 1.0)
        drop = 14 if works else 4
        w.rod(((-2, side * 8, 94), (10, side * 7, 90 - drop * 0.6), (32, side * 2.5, 86 - drop * 1.4)), (2.6, 2.2, 1.5), "bone", uneven=0.5)
        for k in range(6):
            x = 14 + 3.4 * k
            w.rod(((x, side * (6.4 - 0.7 * k), 91 - 0.4 * k), (x + 0.4, side * (6.0 - 0.7 * k), 87 - 0.4 * k - w.rng.uniform(0, 1.6))), (1.0, 0.15), "bone", 6, 0.1)
    for a, b in (((2, 4, 118), (1, 2, 106)), ((-6, -5, 117), (-4, -3, 106)), ((13, -2, 113), (11, -1, 102))):
        w.rod((a, b), (0.9, 0.7), "iron", 6, 0.1)
        w.lump(a, 1.7, "iron", 0.2)
    if works:
        w.rod(((26, 0, 84), (60, 0, 78), (120, 0, 60)), (4.0, 6.0, 0.4), "light", uneven=2.5)
        w.lamp((60, 0, 84), 0.8)
    w.lamp(np.array(brow) + (24, 0, 4), 0.12)


IDEAS = {"trap_1_iron_jaw": jaws, "trap_2_sealed_urn": urn, "trap_3_folded_claw": claw,
         "gadget_1_bolt_thrower": bolt_thrower, "gadget_2_lantern_staff": lantern, "gadget_3_horned_idol": idol}


def main():
    import skill_models

    folder = pathlib.Path(sys.argv[sys.argv.index("--") + 1])
    folder.mkdir(parents=True, exist_ok=True)
    for name, make in IDEAS.items():
        trap = name.startswith("trap")
        gap = 75 if trap else 120
        skill_models.stage(False)
        make(Workshop((-gap, 0, 0), -65, 5), False)
        make(Workshop((gap, 0, 0), -65, 5), True)
        kit.person(place=(0, 60 if trap else 90, 0))
        far = (400, 250, 60) if trap else (520, 260, 62)
        kit.camera((0, -far[0], far[1]), (0, 0, far[2] * 0.8), 50)
        kit.picture(folder / f"{name}.png", (1500, 1000))
    skill_models.stage(False)
    for k, make in enumerate(IDEAS.values()):
        make(Workshop((-300 + 120 * k + (30 if k > 2 else 0), -40, 0), -65, 5), False)
    kit.person(place=(15, 60, 0))
    kit.game_camera(800, (0, 0, 40))
    kit.picture(folder / "all_from_the_games_camera.png", (2560, 1440), (0.18, 0.2, 0.82, 0.8))


if __name__ == "__main__":
    main()
