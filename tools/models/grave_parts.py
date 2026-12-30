"""What Death's things are put together from: real human bones made light, old wood, rusted iron, linen, grave earth.

Lengths are centimetres, z is up, a thing looks along +x. The bones are the shared ones of `dead_bones.py` (Blender Studio, CC0). Each is thinned once
in Blender, and how deep a place lies in its hollows is measured on the fine bone, so that the eyes of a light skull are still black.
"""

from __future__ import annotations

import functools

import numpy as np
from dead_bones import read
from death_things_surfaces import STRIPS
from demon_parts import AHEAD, LEFT, UP, Dark
from demon_surfaces import CM, EDGE, SIZE
from field import noise
from war_parts import smooth_way, turn, unit

NOWHERE = (0, 0, 0)
#: What a skull is made of: its cap with the face, its upper teeth, and what belongs to its jaw. `skull_01` is the jaw's bone.
SKULL, JAW, TEETH = "skull_00", "skull_01", tuple(f"skull_{k:02d}" for k in range(2, 30))
#: The middle of the skull's cap in the shared skeleton, and the joint of its jaw.
MIDDLE, JOINT = np.array((0.0, -6.0, 165.5)), np.array((0.0, -2.2, 160.6))


@functools.cache
def shared():
    return read()


def joined(names):
    corners, faces, at = [], [], 0
    for name in names:
        c, f, _ = shared()[name]
        corners.append(c)
        faces.append(np.where(f < 0, -1, f + at))
        at += len(c)
    return np.vstack(corners), np.vstack(faces)


@functools.cache
def light(names, most):
    """These bones as one shape of about `most` triangles: corners, faces, their places flat in cm, how open each corner lies, and how it looks outward."""
    import blender_kit as kit
    from mathutils.bvhtree import BVHTree

    bpy = kit.bpy
    corners, faces = joined(names)
    faces = [tuple(int(k) for k in f if k >= 0) for f in faces]
    for one in bpy.context.selected_objects:
        one.select_set(False)
    fine = kit.new_mesh("fine", corners, faces)
    tree = BVHTree.FromPolygons(corners.tolist(), faces)
    fine_looks = np.array([k.normal[:] for k in fine.data.vertices])
    thing = kit.new_mesh("light", corners, faces)
    bpy.data.objects.remove(fine)
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    change = thing.modifiers.new("fewer", "DECIMATE")
    change.ratio, change.use_collapse_triangulate = min(1.0, most / sum(len(f) - 2 for f in faces)), True
    bpy.ops.object.modifier_apply(modifier=change.name)
    thing.data.validate()
    uv = kit.unfolded(thing)
    spots = np.array([k.co[:] for k in thing.data.vertices])
    three = np.array([k.vertices[:] for k in thing.data.polygons])
    away = np.array([k.normal[:] for k in thing.data.vertices])
    bpy.data.objects.remove(thing)
    # HOW OPEN a corner lies: 40 ways out from it, and how far each gets before it meets bone again.
    k = np.arange(40) + 0.5
    ball = np.stack((np.sqrt(1 - (1 - k / 20) ** 2) * np.cos(k * 2.39996), np.sqrt(1 - (1 - k / 20) ** 2) * np.sin(k * 2.39996), 1 - k / 20), 1)
    open_ = np.zeros(len(spots))
    looks = np.empty_like(away)
    for n, (at, out) in enumerate(zip(spots, away, strict=True)):
        near = tree.find_nearest(at.tolist())[0]
        looks[n] = fine_looks[np.linalg.norm(corners - np.array(near), axis=1).argmin()]
        ways = ball[ball @ out > 0.1]
        free = [tree.ray_cast((at + 0.35 * out).tolist(), way.tolist(), 7.0)[3] for way in ways]
        open_[n] = np.average([1.0 if far is None else (far / 7.0) ** 0.7 for far in free], weights=ways @ out)
    return spots, three, uv, open_, unit(looks)


class Grave(Dark):
    strips = STRIPS

    def bones(self, names, most, how, surface="bone", size=1.0, pale=0.0):
        """Bones laid where `how` puts their corners. `how` is given (corners, whether they are only directions)."""
        import blender_kit as kit

        corners, faces, uv, open_, _ = light(tuple(names), most)
        low, high = self.strips[surface]
        places = kit.laid(corners * size, faces, uv, (0.0, low + EDGE, 1.0, high - low - 2 * EDGE), 1 / CM, SIZE)
        dirt = noise(corners, 9, int(self.rng.integers(1000)))
        shade = np.clip(1.15 * open_ ** 1.6 - 0.12 + 0.12 * dirt + pale + self.rng.uniform(-0.05, 0.05), 0, 1)
        first = self.piece()
        self.add(how(corners), [tuple(f) for f in faces], places, shade=shade)
        return first

    def skull(self, at, looks, up=UP, size=1.25, most=1000, jaw=None, pale=0.0):
        """A skull whose middle lies `at`. `jaw`: how many degrees it hangs open, None for one that lost it."""
        ahead = unit(looks)
        side = unit(np.cross(up, ahead))
        frame = np.stack((side, -ahead, np.cross(ahead, side)))
        put = lambda c: np.asarray(at, float) + size * (c - MIDDLE) @ frame  # noqa: E731
        first = self.bones((SKULL,), most, put, size=size, pale=pale)
        upper = [t for t in TEETH if shared()[t][0][:, 2].mean() > 158.9]
        self.bones(upper, 14 * len(upper), put, size=size, pale=pale + 0.1)
        if jaw is not None:
            hang = lambda c: put(turn(c, (1, 0, 0), jaw, JOINT))  # noqa: E731
            lower = [t for t in TEETH if t not in upper]
            self.bones((JAW,), round(most * 0.3), hang, size=size, pale=pale)
            self.bones(lower, 12 * len(lower), hang, size=size, pale=pale + 0.1)
        return first

    def long_bone(self, a, b, name="leg_femur.l", thick=1.15, most=150, spun=0.0):
        """One long bone from `a` to `b`, its ball at `a`."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        corners, _ = joined((name,))
        top, foot = corners[corners[:, 2] > corners[:, 2].max() - 3].mean(0), corners[corners[:, 2] < corners[:, 2].min() + 3].mean(0)
        own, way = unit(foot - top), unit(b - a)
        one = unit(np.cross(own, AHEAD))
        side = turn(unit(np.cross(way, (0.3, 0.2, 1) if abs(way[2]) < 0.9 else AHEAD)), way, spun)
        old, new = np.stack((own, one, np.cross(own, one))), np.stack((way, side, np.cross(way, side)))
        size = np.array((np.linalg.norm(b - a) / np.linalg.norm(foot - top), thick, thick))
        return self.bones((name,), most, lambda c: a + ((c - top) @ old.T * size) @ new, size=thick)

    def trunk(self, points, thick, around=14, every=7.0, seed=0, ends="wood", ribs=0.13, torn=1.0):
        """A crooked trunk that rotted along its grain: ridges run up it and wander, so its outline is nowhere round. `torn`: how long its splinters are."""
        long = np.linalg.norm(np.diff(np.asarray(points, float), axis=0), axis=1).sum()
        count = max(4, int(long / every))
        way = smooth_way(np.asarray(points, float), count)
        at = np.linspace(0, 1, count)
        thick = np.interp(at, np.linspace(0, 1, len(thick)), thick)
        ahead = unit(np.gradient(way, axis=0))
        side = [unit(np.cross(ahead[0], (0.2, 1, 0.1)))]
        for d in ahead[1:]:
            side.append(unit(side[-1] - d * (side[-1] @ d)))
        side = np.array(side)
        a = np.arange(around) / around * 2 * np.pi
        spin = a[None] + 0.9 * at[:, None]
        grain = noise(np.stack((np.cos(a)[None] * 9 + 0 * at[:, None], np.sin(a)[None] * 9 + 0 * at[:, None], at[:, None] * long / 9 + 0 * a[None]), -1).reshape(-1, 3), 5.0, seed).reshape(count, around)
        knots = noise(way, 26, seed + 1)
        r = thick[:, None] * (1 + ribs * 1.9 * grain + 0.14 * knots[:, None])
        rings = way[:, None] + (np.cos(spin) * r)[..., None] * side[:, None] + (np.sin(spin) * r)[..., None] * np.cross(ahead, side)[:, None]
        # TORN, not sawn: the end stands up in splinters.
        rings[-1] += ahead[-1] * (self.rng.uniform(-0.3, 1.0, around) * thick[-1] * 1.6 * torn)[:, None]
        self.loft(rings, "wood", ends)

    def bound(self, middle, axis, radius, turns=4, thick=0.9, surface="linen", seed=0):
        """Rope or torn linen wound round something, each turn a little crooked, with a loose end that hangs."""
        axis = unit(axis)
        one = unit(np.cross(axis, (0.2, 0.9, 0.3)))
        two = np.cross(axis, one)
        rng = np.random.default_rng(seed)
        a = np.linspace(0, turns * 2 * np.pi, turns * self.sides(radius + thick))
        up = (a / (2 * np.pi) - turns / 2) * thick * 1.7 + 0.5 * thick * np.sin(a * 1.0 + rng.uniform(0, 6))
        out = radius * (1 + 0.03 * np.sin(a * 2.3 + rng.uniform(0, 6)))
        way = np.asarray(middle, float) + (np.cos(a) * out)[:, None] * one + (np.sin(a) * out)[:, None] * two + up[:, None] * axis
        self.rope(way, thick, 6, count=len(way), surface=surface)
        end, off = way[-1], unit(way[-1] - np.asarray(middle, float))
        self.rope([end - off * 0.3, end + off * 1.4 - (0, 0, 5), end + off * 1.0 - (0, 0, rng.uniform(12, 19))], thick * 0.8, 6, every=4, surface=surface)


def curved(p, name, at, turned, most=90, size=1.35):
    """A rib or a hip lying or standing somewhere: `turned` are its three angles."""
    c, _, _ = shared()[name]
    middle = c.mean(0)

    def how(corners):
        q = (corners - middle) * size
        for axis, degrees in zip((AHEAD, LEFT, UP), turned, strict=True):
            q = turn(q, axis, degrees)
        return q + np.asarray(at, float)

    return p.bones((name,), most, how, size=size)
