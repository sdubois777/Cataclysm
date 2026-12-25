"""Eight things that Death's Fist and Whip hold and leave: stalks round a fist, stalks out of a wound, the print of a hand, a vial; a lash that is a spine, shut and with its ribs out as hooks, a hand of bone, a collar.

Lengths are centimetres, +x is the front, z is up. What a corner knows is the same as in `death_arms_shapes.py`: red and the second picture place say how far it lies from
the thing's fixed end, and that place also the number of its piece. ON THE LASH red is another number: 0 on the spine, and on a rib how far from its root the corner lies.
Bones are the shared real ones (`grave_parts.light`), and those three things need Blender; the others do not. The print is thinned by Blender too.
"""

from __future__ import annotations

import functools

import numpy as np
from dead_bones import FINGERS, frame
from dead_bones import laid as bone_laid
from death_arms_shapes import Arms
from death_grips_surfaces import LARGER, STRIPS, deep, off_the_hand, torn_at
from grave_parts import NOWHERE, shared
from war_parts import LONG_CM, turn, unit

#: So many triangles at most.
MOST = {"hemlock_fist": 1200, "hemlock_out": 500, "handprint": 600, "vial": 900, "lash": 8000, "lash_hooks": 8000, "grip_hand": 3000, "collar": 900}
X, Y, Z = np.eye(3)


class Grips(Arms):
    strips = STRIPS

    def __init__(self, seed):
        super().__init__(seed)
        #: For each shape that was added: how far its corners lie from the fixed end, and what red says where that is another number.
        self.far, self.red = [], []

    def goes(self, first, how, red=None):
        """`how` says for the corners of every shape since `first` how far they lie from the fixed end."""
        for k in range(first, len(self.corners)):
            far = np.clip(np.broadcast_to(how(self.corners[k]) if callable(how) else how, len(self.corners[k])), 0, 1)
            self.far.append(far)
            self.red.append(far if red is None else np.clip(np.broadcast_to(red(self.corners[k]) if callable(red) else red, len(far)), 0, 1))

    def ended(self, name):
        if self.triangles() > MOST[name]:
            raise SystemExit(f"{name} has {self.triangles()} triangles and may have {MOST[name]}")
        made = self.fixed(lambda c: np.concatenate(self.far))
        red = np.concatenate(self.red)
        for face, colour in zip(self.faces, self.colours, strict=True):
            colour[:, 0] = red[list(face)]
        return made


# dead stalks -----------------------------------------------------------------------------------------------------------------


def stalk(p, way, radius, sides=5, knots=(), torn=0.0, thin=1.0, dark=None, foot=False):
    """A dry stalk along `way`: a little angular, thicker at its knots, and where it is `torn` it ends hollow, in splinters of that length."""
    way = np.asarray(way, float)
    n = len(way)
    ahead = unit(np.gradient(way, axis=0))
    side = [unit(np.cross(ahead[0], (0.31, 0.52, 0.80)))]
    for d in ahead[1:]:
        side.append(unit(side[-1] - d * (side[-1] @ d)))
    side = np.array(side)
    at = np.linspace(0, 1, n)
    thick = radius * (1 + (thin - 1) * at) * (1 + p.rng.uniform(-0.05, 0.05, n))
    for k in knots:
        thick[k] *= 1.32
    a = np.arange(sides) / sides * 2 * np.pi
    round_ = np.cos(a)[None, :, None] * side[:, None] + np.sin(a)[None, :, None] * np.cross(ahead, side)[:, None]
    rings = way[:, None] + round_ * thick[:, None, None]
    shade = np.full((n, sides), 0.72) + p.rng.uniform(-0.08, 0.10)
    shade[list(knots)] -= 0.30
    if dark is not None:
        shade *= dark(at)[:, None]
    first = len(p.faces)
    if torn:
        up = p.rng.uniform(0.05, 1.0, sides) ** 1.4 * torn
        rings[-1] += ahead[-1] * up[:, None]
        # HOLLOW: its skin turns in, and one looks down into the dark.
        rings = np.concatenate((rings, (way[-1] + round_[-1] * thick[-1] * 0.60 + ahead[-1] * (up * 0.7)[:, None])[None], (way[-1] + round_[-1] * thick[-1] * 0.45 - ahead[-1] * 2.2 * radius)[None]))
        shade = np.vstack((shade, np.full(sides, 0.35), np.zeros(sides)))
    before = len(p.corners)
    p.loft(rings, "stalk", None)
    ends = [(n + 2 if torn else n) - 1] + ([0] if foot else [])
    for ring in ends:
        ids = list(range(ring * sides, (ring + 1) * sides))
        start = p.count - rings.shape[0] * sides
        p.faces.append(tuple(start + k for k in (ids if ring else ids[::-1])))
        p.places.append(np.repeat(p.places[-1][:1], sides, 0) + np.random.default_rng(1).uniform(0, 0.002, (sides, 2)))
        p.colours.append(np.tile((0.0, 0.0, 0.0, 1.0), (sides, 1)))
    start = p.count - rings.shape[0] * sides
    flat = shade.ravel()
    for face, colour in zip(p.faces[first:], p.colours[first:], strict=True):
        colour[:, 2] = np.clip(flat[[k - start for k in face]], 0, 1)
    p.round.update(range(first, len(p.faces)))
    return before


def hemlock_fist():
    """Two stalks, each three times round the fist, not laid neatly: they cross, kink at their knots and stand off here and there."""
    p = Grips(1201)
    for k, (start, step_, out, thick, way_round) in enumerate(((-6.0, 3.9, 5.42, 0.68, 1), (5.4, -3.5, 5.95, 0.60, 1))):
        n = 46
        t = np.linspace(0, 3.05, n)
        a = way_round * t * 2 * np.pi + (0.4, 2.3)[k]
        knots = [4, 13, 22, 31, 39] if k == 0 else [6, 15, 25, 34, 42]
        r = out + 0.26 * np.sin(2.3 * a + k) + 0.22 * np.sin(3.7 * a + 2 * k) + p.rng.uniform(-0.10, 0.10, n)
        r = np.maximum(r, 4.5 + thick)
        for j in knots:
            r[j] += 0.14
        x = start + step_ * t + 0.55 * np.sin(1.9 * a + 1.3 * k) + p.rng.uniform(-0.12, 0.12, n)
        way = np.stack((x, r * np.cos(a), r * np.sin(a)), 1)
        # BOTH ENDS stand off, broken.
        way[-1] += unit(way[-1] * (0, 1, 1)) * 0.7
        way = np.where(np.hypot(way[:, 1], way[:, 2])[:, None] > 6.9 - thick, way * [1, 1, 1], way)
        first = stalk(p, way, thick, 5, knots, torn=1.5, foot=True)
        p.goes(first, np.r_[np.repeat(np.linspace(0, 1, n), 5), np.ones(10)])
    # BROKEN ENDS that stick out where a side shoot broke off.
    for a, x, lean, long, thick in ((0.7, -4.2, 0.5, 3.3, 0.40), (2.2, 3.4, -0.4, 2.6, 0.36), (3.6, -1.0, 0.7, 3.8, 0.42), (5.0, 5.2, 0.6, 2.9, 0.36), (5.9, -6.0, -0.5, 2.4, 0.34)):
        out, along = np.array((0, np.cos(a), np.sin(a))), np.array((0, -np.sin(a), np.cos(a)))
        foot = X * x + out * 5.5
        bend = foot + 0.45 * long * unit(out * 0.75 + along * 0.7 + X * lean * 0.4)
        tip = bend + 0.6 * long * unit(out * 0.65 + along * 0.5 + X * lean)
        first = stalk(p, [foot, bend, tip], thick, 5, (1,), torn=1.0, thin=0.8)
        p.goes(first, 0.6)
    return {"hemlock_fist": (p.ended("hemlock_fist"), (0, 0, 100), NOWHERE)}


def hemlock_out():
    """Five dead stalks out of one wound, all broken off, no two as long; the longest bent in the middle."""
    p = Grips(1202)
    for k, (long, up, beside, bent, thick) in enumerate(((24.5, 6, 2, 9, 0.78), (19.5, 21, -15, -14, 0.66), (22, -13, 17, 12, 0.70), (12.5, -21, -14, 6, 0.58), (15.5, 14, 25, -22, 0.60))):
        p.number = k
        a, b = np.radians((up, beside))
        ahead = np.array((np.cos(a) * np.cos(b), np.cos(a) * np.sin(b), np.sin(a)))
        side = unit(np.cross(ahead, (0.2 * k - 0.3, 0.4, 1)))
        root = np.array((0.0, 0.9 * np.sin(2.4 * k), 0.9 * np.cos(2.4 * k)))
        kink = 0.55 if k % 2 else 0.68
        elbow = root + ahead * long * kink + side * long * 0.03
        tip = elbow + turn(ahead, np.cross(ahead, side), bent) * long * (1 - kink)
        way = [root - ahead * 1.0, root + (elbow - root) * 0.45 + side * 0.4, elbow - (elbow - root) * 0.03, elbow + (tip - elbow) * 0.08, tip]
        first = stalk(p, way, thick, 5, (1, 2), torn=1.6, thin=0.74, dark=lambda at: np.clip(0.30 + 2.6 * at, 0, 1))
        p.goes(first, lambda c, ahead=ahead, long=long: (c @ ahead) / long)
        # THE STUMP of a side shoot at the knot.
        shoot = unit(ahead + 1.1 * (side if k % 2 else -side))
        first = stalk(p, [way[1], way[1] + shoot * 1.6, way[1] + shoot * (2.9 + 0.5 * k)], thick * 0.62, 4, (), torn=0.9, thin=0.8)
        p.goes(first, 0.45)
    return {"hemlock_out": (p.ended("hemlock_out"), (0, 0, 110), NOWHERE)}


# the print -------------------------------------------------------------------------------------------------------------------

CHEST = 20.0


def handprint():
    import blender_kit as kit

    bpy = kit.bpy
    fine = 0.36
    ys, zs = np.arange(-12, 12.01, fine), np.arange(-15, 15.01, fine)
    y, z = np.meshgrid(ys, zs)
    # Its edge lies ON the chest and not over it: the raised skin round the hand sinks back to nothing where the picture ends.
    d = off_the_hand(y, z)
    down = deep(y, z) + 0.10 * np.clip((d - 1.2) / 1.5, 0, 1)
    around = y / CHEST
    r = CHEST - down
    corners = np.stack((r * np.cos(around) - CHEST, r * np.sin(around), z), -1).reshape(-1, 3)
    wide, index = len(ys), np.arange(y.size).reshape(y.shape)
    keep = (d < torn_at(y, z) + 0.8)[:-1, :-1] | (d < torn_at(y, z) + 0.8)[1:, 1:]
    faces = [(int(index[i, j]), int(index[i, j + 1]), int(index[i + 1, j + 1]), int(index[i + 1, j])) for i in range(len(zs) - 1) for j in range(wide - 1) if keep[i, j]]
    used = np.unique(faces)
    new = np.zeros(len(corners), int)
    new[used] = np.arange(len(used))
    thing = kit.new_mesh("print", corners[used], [tuple(int(new[k]) for k in f) for f in faces])
    bpy.context.view_layer.objects.active = thing
    thing.select_set(True)
    change = thing.modifiers.new("fewer", "DECIMATE")
    change.ratio, change.use_collapse_triangulate = 585 / (2 * len(faces)), True
    bpy.ops.object.modifier_apply(modifier=change.name)
    spots, three = np.array([k.co[:] for k in thing.data.vertices]), [tuple(k.vertices[:]) for k in thing.data.polygons]
    away = np.array([k.normal[:] for k in thing.data.vertices])
    bpy.data.objects.remove(thing)
    # THE PICTURE is laid on by angle and height, as the shape was made.
    flat = np.stack((np.arctan2(spots[:, 1], spots[:, 0] + CHEST) * CHEST, spots[:, 2]), 1)
    low, high = STRIPS["hand"]
    places = np.stack(((flat[:, 0] + 12.5) * LARGER / LONG_CM, low + (high - low) / 2 + flat[:, 1] * LARGER / LONG_CM), 1)
    p = Grips(1203)
    p.add(spots, three, [places[list(f)] for f in three], shade=np.full(len(spots), 0.80))
    p.looks.append(unit(away))
    p.goes(0, lambda c: np.clip((off_the_hand(flat[:, 0], flat[:, 1]) + 2) / 4, 0, 1))
    return {"handprint": (p.ended("handprint"), (0, 0, 122), (0, 0, -40))}


# the vial --------------------------------------------------------------------------------------------------------------------


def vial():
    """A squat bottle, blown badly. Its neck sits on a broken line, with a wall one can see when it has come off."""
    p = Grips(1204)
    n = 14
    a = np.arange(n) / n * 2 * np.pi
    jag = np.array((0.5, -0.35, 0.15, 0.75, -0.1, -0.6, 0.2, -0.25, 0.6, 0.1, -0.5, 0.35, -0.2, 0.0)) * 0.75
    lean = 0.09 * np.sin(2 * a + 0.6) + 0.05 * np.sin(3 * a + 2)

    def rings(rows, z_of=lambda k, z: z, r_of=1.0):
        out = []
        for k, (z, r) in enumerate(rows):
            around = r * r_of * (1 + lean * min(1, r / 2.5))
            out.append(np.stack((around * np.cos(a), around * np.sin(a), np.broadcast_to(z_of(k, z), n)), 1))
        return np.array(out)

    def skin(rows, surface, shades, z_of=lambda k, z: z, inside=False, ends=(False, False)):
        made = rings(rows, z_of)
        if inside:
            made = made[:, ::-1]
        first = len(p.faces)
        p.loft(made, surface, None)
        start = p.count - made.shape[0] * n
        low, tall = p.strip(surface)
        for ring, use in ((0, ends[0]), (len(rows) - 1, ends[1])):
            if use:
                ids = [start + ring * n + k for k in range(n)]
                p.faces.append(tuple(ids if ring else ids[::-1]))
                q = made[ring][:, :2] if ring else made[ring][::-1, :2]
                p.places.append(np.stack(((q[:, 0] + 20) / LONG_CM, low + (q[:, 1] + tall / 2) / LONG_CM), 1))
                p.colours.append(np.tile((0.0, 0.0, 0.5, 1.0), (n, 1)))
        for face, colour in zip(p.faces[first:], p.colours[first:], strict=True):
            colour[:, 2] = [shades[(k - start) // n] for k in face]
        p.round.update(range(first, len(p.faces)))

    seam = 3.1
    # THE DARK REST inside shows through the glass as high as a third of it.
    body = [(-7.0, 1.9), (-6.75, 2.6), (-5.9, 2.95), (-3.4, 3.0), (-2.9, 3.0), (0.0, 2.95), (1.4, 2.6), (2.4, 1.85), (seam, 1.42)]
    skin(body, "glass", (0.10, 0.12, 0.14, 0.17, 0.62, 0.78, 0.85, 0.85, 0.95), lambda k, z: z + jag * (k == 8), ends=(True, False))
    skin([(seam, 1.42), (seam - 0.1, 0.98), (1.6, 1.0), (-2.6, 2.3)], "glass", (1.0, 0.9, 0.35, 0.0), lambda k, z: z + jag * (k < 2), ends=(False, True))
    p.goes(0, lambda c: (c[:, 2] + 7) / 14)
    p.number, first = 1, len(p.corners)
    neck = [(seam, 1.42), (3.9, 1.30), (4.9, 1.28), (5.1, 1.80), (5.6, 1.88), (6.0, 1.62), (6.0, 1.10)]
    skin(neck, "glass", (0.95, 0.80, 0.70, 0.80, 0.95, 0.90, 0.40), lambda k, z: z + jag * (k == 0))
    skin([(6.0, 1.10), (4.0, 0.98), (seam - 0.1, 0.98), (seam, 1.42)], "glass", (0.3, 0.0, 0.9, 1.0), lambda k, z: z + jag * (k > 1), inside=False)
    skin([(5.7, 1.05), (6.5, 1.18), (6.95, 1.16), (7.0, 0.95)], "cork", (0.2, 0.75, 0.85, 0.8), lambda k, z: z + 0.10 * np.sin(a + 1) * (k > 1), ends=(False, True))
    # GREY THREAD keeps the cork in.
    p.rope([np.array((1.42 * np.cos(t), 1.42 * np.sin(t), 4.25 + 0.03 * t)) for t in np.linspace(0, 4.2 * np.pi, 22)], 0.17, 4, count=22, surface="rope")
    p.goes(first, lambda c: (c[:, 2] + 7) / 14)
    return {"vial": (p.ended("vial"), (0, 0, 110), NOWHERE)}


# the lash --------------------------------------------------------------------------------------------------------------------

BEADS, LASH = 40, 400.0
#: Real vertebrae from the small of the back upward; toward its end the lash has the small ones of the chest again and again.
KINDS = ("spine_lumbar_l3", "spine_lumbar_l2", "spine_lumbar_l1", "spine_thoracic_t12", "spine_thoracic_t11", "spine_thoracic_10", "spine_thoracic_9")
#: How far a rib is turned out from the spine, in degrees, and how much of its own bend it keeps: shut and as a hook.
TURNED = {"lash": (0.0, 0.27), "lash_hooks": (64.0, 0.80)}


@functools.cache
def beads():
    """How thick each vertebra of the lash is, and where it begins and ends. The last piece is one thin bone."""
    thick = np.linspace(12.0, 4.0, BEADS - 1)
    long = np.r_[thick / thick.sum() * (LASH - 22.0), 22.0]
    return thick, np.concatenate(([0], np.cumsum(long)))


def lash(kind):
    degrees, bow = TURNED[kind]
    out, back = np.sin(np.radians(degrees)), np.cos(np.radians(degrees))

    def made():
        p = Grips(1205)
        thick, at = beads()
        for k in range(BEADS - 1):
            p.number, stiff = k, (at[k] + at[k + 1]) / 2 / LASH
            name = KINDS[min(k // 3, len(KINDS) - 1)]
            c = shared()[name][0]
            mid = (c[:, 0].min() + c[:, 0].max()) / 2
            # ITS BODY is the thick part before the hole: what lies nearest to the front.
            body = c[c[:, 1] < c[:, 1].min() + 2.6]
            size = thick[k] / np.ptp(c[:, 0])
            low, high = body[:, 2].min(), body[:, 2].max()
            long, heart = (at[k + 1] - at[k]) * 0.93, body[:, 1].mean()

            def how(q, k=k, mid=mid, low=low, high=high, long=long, heart=heart, size=size):
                # LONGER than a man's, as an animal's tail is; what stands out behind the body leans toward the handle and keeps its own shape.
                along = (q[:, 2] - low) / (high - low)
                along = np.clip(along, 0, 1) + 0.35 * (along - np.clip(along, 0, 1))
                return np.stack((at[k] + 0.03 * long + along * long, (q[:, 0] - mid) * size, (q[:, 1] - heart) * size), 1)

            # A PIECE IS STIFF: all its corners say the same place along the lash.
            first = p.bones((name,), 108, how, size=size, pale=0.18)
            p.goes(first, stiff, 0.0)
            # DRIED SINEW from one body to the next.
            first = stalk(p, [(at[k] - 0.8 * (k > 0), 0, 0), (at[k + 1] + 0.8, 0, 0)], 0.17 * thick[k], 4)
            for colour in p.colours[-4:]:
                colour[:, 2] = 0.22
            p.goes(first, stiff, 0.0)
            if k < 2:
                continue
            for side, rib in ((1, "ripcage_07"), (-1, "ripcage_09")):
                q = shared()[rib][0]
                head, tip = q[q[:, 1].argmax()], q[q[:, 1].argmin()]
                middle = q.mean(0)
                way, flat = unit(tip - head), np.linalg.svd(q - middle)[2][2]
                bulge = unit(np.cross(flat, way))
                bulge = bulge * np.sign((middle - head) @ bulge)
                reach = np.linalg.norm(tip - head)
                line = np.polyfit((q - head) @ way / reach, (q - head) @ bulge / reach, 4)
                root = at[k] + 0.55 * (at[k + 1] - at[k])
                long = min(2.15 * thick[k], root - 0.3)

                # ITS BEND is a real rib's, its skin is drawn round it anew: thinned out so far, the real one had corners in place of its bend.
                # SHUT it lies back along the spine, toward the handle, its point turned in; turned out about its root it is a hook against the pull.
                a = np.linspace(0, 1, 6)
                arc = np.polyval(line, a) - np.polyval(line, 0) * (1 - a)
                b = bow * arc + 0.16 * thick[k] / long * np.clip(a * 6, 0, 1) * back
                run = np.stack((root - (a * back - b * out) * long, side * (a * out + b * back) * long, 0.03 * long * np.sin(np.pi * a)), 1)
                ahead = unit(np.gradient(run, axis=0))
                across = unit(np.cross((0, 0, 1.0), ahead))
                # FLAT and thicker than a man's against its length, or one would not see it from above; its end is a point.
                full = thick[k] * np.interp(a, (0, 0.2, 0.75, 1), (0.17, 0.135, 0.12, 0.015))[:, None, None]
                turned = np.arange(4) / 4 * 2 * np.pi + 0.5
                skin = np.cos(turned)[None, :, None] * across[:, None] + 0.75 * np.sin(turned)[None, :, None] * np.cross(ahead, across)[:, None]
                first, faces = p.piece(), len(p.faces)
                p.loft(run[:, None] + full * skin, "bone")
                p.round.update(range(faces, len(p.faces)))
                for colour in p.colours[faces:]:
                    colour[:, 2] = 0.62
                p.goes(first, stiff, lambda q, root=root, long=long: np.hypot(q[:, 0] - root, q[:, 1]) / long)
        p.number = BEADS - 1
        first = p.long_bone((at[-2] - 1.0, 0, 0), (LASH, 0, 0), "leg_fibula.l", thick=1.4, most=90)
        p.goes(first, (at[-2] + LASH) / 2 / LASH, 0.0)
        return {kind: (p.ended(kind), (-LASH / 2, 0, 70), NOWHERE)}

    return made


# the hand --------------------------------------------------------------------------------------------------------------------

#: The body it holds stands upright: how far its middle is from the wrist, and half as thick.
HELD, BODY = 30.0, 20.0
#: From the wrist to the longest finger's tip along the bones; how far each finger is spread from the hand's own direction, in degrees.
HAND, SPREAD = 60.0, {"index": 9, "middle": 2, "ring": -6, "little": -14}
#: The hand is wider across the knuckles than a man's, so that one sees between its bones.
WIDER = 1.28
WAY = np.linspace(-70, 90, 641)
#: How far from the body's middle the bones run: at the wrist as far as the wrist is, then close round the body.
AWAY = np.interp(np.abs(WAY), (0, 20, 45), (HELD, BODY + 5.6, BODY + 4.2))
ROUND = np.concatenate(([0], np.cumsum(np.diff(WAY) / ((AWAY[1:] + AWAY[:-1]) / 2))))
ROUND = ROUND - np.interp(0, WAY, ROUND)


def wound(q):
    """A flat hand (along it, toward its thumb, out of its back) laid round the body: its palm looks along +x at the wrist and its fingers go to -y and round."""
    q = np.asarray(q, float)
    turned, r = np.interp(q[..., 0], WAY, ROUND), np.interp(q[..., 0], WAY, AWAY) + q[..., 2]
    return np.stack((HELD - r * np.cos(turned), -r * np.sin(turned), q[..., 1]), -1)


def unwound(q):
    """How far along the flat hand a place lies."""
    return np.interp(np.arctan2(-q[:, 1], HELD - q[:, 0]), ROUND, WAY)


def hand_plan(size):
    """For each bone of a flat right hand: from where to where it lies, and which way its side looks."""
    b = shared()
    at = lambda name: b[f"{name}.r"][2]  # noqa: E731
    wrist = at("hand_center")
    was = frame(at("proximal.middle") - wrist, at("proximal.index") - at("proximal.little"))

    def put(q):
        # NARROW at the wrist and wide at the knuckles, so that the rope finds a place to hold.
        out = ((np.asarray(q, float) - wrist) @ was) * size
        out[..., 1] *= np.interp(out[..., 0], (0, 0.42 * HAND), (0.78, WIDER))
        return out

    def long(name, after):
        c, a = b[f"{name}.r"][0], at(name)
        return np.linalg.norm((at(after) if after else c[np.linalg.norm(c - a, axis=1).argmax()]) - a) * size

    plan = {}
    for finger in FINGERS:
        names = [f"{part}.{finger}" for part in ("metacarpal", "proximal", "middle", "distal")]
        q = put(at(names[1])) * (1, 1, 0)
        plan[names[0]] = (put(at(names[0])), q, Y)
        yaw = np.radians(SPREAD[finger])
        for name, after in zip(names[1:], (*names[2:], None), strict=True):
            end = q + np.array((np.cos(yaw), np.sin(yaw), 0)) * long(name, after)
            plan[name], q = (q, end, np.array((-np.sin(yaw), np.cos(yaw), 0))), end
    q = put(at("metacarpal.thumb"))
    # THE THUMB goes round the body the other way.
    for name, after, way in (("metacarpal", "proximal", (-0.42, 0.90, -0.10)), ("proximal", "distal", (-0.88, 0.47, 0)), ("distal", None, (-0.99, -0.10, 0))):
        end = q + unit(way) * long(f"{name}.thumb", after and f"{after}.thumb")
        plan[f"{name}.thumb"], q = (q, end, unit((0.35, 0.45, 0.80))), end
    return plan, put, max(q[0] for _, q, _ in plan.values())


def grip_hand():
    p = Grips(1206)
    size = 3.2
    for _ in range(6):
        size *= HAND / hand_plan(size)[2]
    plan, put, _ = hand_plan(size)
    b = shared()
    p.number = 5
    first = p.bones(("hand_center.r",), 480, lambda q: wound(put(q)), size=size, pale=0.10)
    # THE ROPE'S LOOP lies twice round the wrist and is knotted on its back; its torn end hangs on toward where it was pulled from.
    a = np.linspace(0, 4 * np.pi, 31)
    p.rope(wound(np.stack((-2.8 + 0.17 * a + 0.2 * np.sin(1.3 * a), -0.4 + 8.2 * np.sin(a), -0.7 + 6.9 * np.cos(a)), 1)), 1.15, 6, count=31, surface="rope")
    p.rope(wound([(-3.6, -2.4, 6.4), (-1.9, 0.0, 8.4), (0.0, 2.4, 6.4), (-1.8, 0.2, 5.9)]), 1.15, 6, count=8, surface="rope")
    end = wound((-1.8, 0.2, 6.6))
    p.rope([end, end + (-7, 0.6, 0.4), end + (-13, -0.4, -1.2), end + (-19, 0.5, -3.0)], 1.15, 6, count=6, surface="rope")
    for face, colour, spots in zip(p.faces, p.colours, p.places, strict=True):
        if STRIPS["rope"][0] < spots[:, 1].mean() < STRIPS["rope"][1]:
            colour[:, 2] = 0.80 if len(face) else 0
    p.goes(first, lambda q: np.where(q[:, 0] < -8, 0, unwound(q) / HAND))
    numbers = {"index": 0, "middle": 1, "ring": 2, "little": 3, "thumb": 4}
    side_was = b["proximal.index.r"][2] - b["proximal.little.r"][2]
    was = frame(b["proximal.middle.r"][2] - b["hand_center.r"][2], side_was)
    after = {"metacarpal": "proximal", "proximal": "middle", "middle": "distal"}
    root, tip = (wound(plan[name][n]) for name, n in (("metacarpal.thumb", 0), ("distal.thumb", 1)))
    for name, (flat0, flat1, side) in plan.items():
        part, finger = name.split(".")
        c, _, a = b[f"{name}.r"]
        follows = "distal" if finger == "thumb" and part == "proximal" else after.get(part)
        end = b[f"{follows}.{finger}.r"][2] if follows else c[np.linalg.norm(c - a, axis=1).argmax()]
        beside = was @ unit((0.2, 0.5, 0.85)) if finger == "thumb" else side_was
        half = (flat0 + flat1) / 2
        q0, q1, goal = wound(flat0), wound(flat1), wound(half + 0.5 * side) - wound(half - 0.5 * side)
        p.number = numbers[finger] if part != "metacarpal" or finger == "thumb" else 5
        # ITS JOINTS stand a little apart: there the dark shows.
        gap = 0.035 * (q1 - q0)
        first = p.bones((f"{name}.r",), {"metacarpal": 104, "proximal": 110, "middle": 96, "distal": 64}[part],
                        lambda q, a=a, end=end, q0=q0, q1=q1, gap=gap, beside=beside, goal=goal: bone_laid(q, (a, end, beside), (q0 + gap, q1 - gap, goal), size * 1.12), size=size, pale=0.16)
        p.goes(first, (lambda q: 0.1 + 0.9 * np.linalg.norm(q - root, axis=1) / np.linalg.norm(tip - root)) if finger == "thumb" else lambda q: unwound(q) / HAND)
    return {"grip_hand": (p.ended("grip_hand"), (-25, 0, 110), NOWHERE)}


# the collar ------------------------------------------------------------------------------------------------------------------

INSIDE, WALL, HIGH = 12.0, 1.3, 6.4


def collar():
    """Two forged half rings on a hinge. Each is a plate with a thicker rim above and below; where they meet stands an ear on each, with a hole for the bolt."""
    p = Grips(1207)
    middle = np.array((INSIDE + WALL + 1.1, 0, 0))
    out = INSIDE + WALL
    n = p.sides(out + 0.3) // 2 + 2
    #: Seen in a cut: how far from the middle and how high; the rims are thicker.
    cut = np.array(((INSIDE, -HIGH / 2), (out + 0.35, -HIGH / 2), (out + 0.65, -HIGH / 2 + 0.35), (out + 0.60, -HIGH / 2 + 1.0), (out, -HIGH / 2 + 1.35),
                    (out, HIGH / 2 - 1.35), (out + 0.60, HIGH / 2 - 1.0), (out + 0.65, HIGH / 2 - 0.35), (out + 0.35, HIGH / 2), (INSIDE, HIGH / 2)))
    for k, side in enumerate((1, -1)):
        p.number, first, faces = k, len(p.corners), len(p.faces)
        # FROM THE HINGE (at 180 degrees) round to where they meet.
        a = np.radians(np.linspace(173, 2.0, n))
        rows = []
        for one in a:
            away = np.array((np.cos(one), side * np.sin(one), 0))
            dent = 1 + 0.010 * np.sin(3 * one + k) + p.rng.uniform(-0.004, 0.004)
            rows.append(middle + cut[:, :1] * dent * away + cut[:, 1:] * Z * (1 + 0.03 * np.sin(2.3 * one + 2 * k)))
        rows = np.array(rows)
        p.loft(rows if side > 0 else rows[:, ::-1], "iron", None, own_sides=False)
        start = p.count - rows.shape[0] * len(cut)
        for row, surface in ((0, "iron"), (n - 1, "bright")):
            ids = [start + row * len(cut) + j for j in range(len(cut))]
            p.faces.append(tuple(ids if row else ids[::-1]))
            q = rows[row] if side > 0 else rows[row][::-1]
            p.places.append(p.flat(q if row else q[::-1], surface))
            p.colours.append(np.tile((0.0, 1.0 * (row > 0), 0.75, 1.0), (len(cut), 1)))
        for colour in p.colours[faces:]:
            colour[:, 2] = 0.62
        # THE EAR where they meet, its inner side rubbed bare, and the bolt's end on one of them.
        ear = middle + X * (out + 1.9) + Y * side * 0.62
        corners = np.array([ear + X * x + Y * side * y + Z * z for y in (-0.5, 0.5) for x, z in ((-2.4, -1.7), (1.2, -1.7), (2.0, -0.8), (2.0, 0.8), (1.2, 1.7), (-2.4, 1.7))])
        sides = [(j, (j + 1) % 6, 6 + (j + 1) % 6, 6 + j) for j in range(6)]
        six = [tuple(range(5, -1, -1)), tuple(range(6, 12)), *sides]
        if side > 0:
            six = [f[::-1] for f in six]
        p.add(corners, six, [p.flat(corners[list(f)], "bright" if j == 0 else "iron") for j, f in enumerate(six)], wear=[1, 0] + [0.6] * 6, shade=np.full(12, 0.68))
        for one in (48, 158):
            away = np.array((np.cos(np.radians(one)), side * np.sin(np.radians(one)), 0))
            p.rivet(middle + away * (out - 0.05), away, 0.7, 5)
        # THE HINGE: two knuckles are his, the middle one is the other's.
        for low, high in ((-2.9, -1.05), (1.05, 2.9)) if k == 0 else ((-0.95, 0.95),):
            p.turned(Z * low, Z, ((0, 0.95), (high - low, 0.95)), "iron", 7, 0.02)
        p.goes(first, lambda q: q[:, 0] / (2 * middle[0]))
    p.number, first = 0, len(p.corners)
    p.turned(-Z * 3.4, Z, ((0, 0.75), (0.5, 0.75), (0.5, 0.45), (6.3, 0.45), (6.3, 0.75), (6.8, 0.75)), "iron", 6, 0.02)
    p.rope([ear + Y * 2.34, ear - Y * 0.9], 0.62, 6, count=2, surface="iron")
    # THE RING FOR THE CHAIN behind the hinge, on a staple.
    p.rope([(-0.4, 0, 0.0), (-1.9, 0, 0.9), (-2.7, 0, 0.0), (-1.9, 0, -0.9), (-0.4, 0, -0.1)], 0.42, 5, count=7, surface="iron")
    p.ring((-4.3, 0, -0.3), (0.05, 1, 0.12), 2.3, 0.48, 6, 11, surface="iron")
    # WHERE THE CHAIN PULLS the ring is rubbed bare.
    rubbed, points = STRIPS["bright"], np.vstack(p.corners)
    for face, spots in zip(p.faces, p.places, strict=True):
        if points[list(face), 0].mean() < -5.6:
            spots[:, 1] = rubbed[0] + 0.008 + (spots[:, 1] - spots[:, 1].min())
    p.goes(first, lambda q: q[:, 0] / (2 * middle[0]))
    return {"collar": (p.ended("collar"), (-14, 0, 110), NOWHERE)}


FIST = {name: (make, 0.0) for name, make in (("hemlock_fist", hemlock_fist), ("hemlock_out", hemlock_out), ("handprint", handprint), ("vial", vial))}
WHIP = {name: (make, 0.0) for name, make in (("lash", lash("lash")), ("lash_hooks", lash("lash_hooks")), ("grip_hand", grip_hand), ("collar", collar))}
#: What is looked at from 1.5 m by itself: which place, from which side.
PIECES = {"hemlock_fist": (hemlock_fist, (0, 0, 100), (0.8, -0.9, 0.7)), "hemlock_out": (hemlock_out, (11, 0, 110), (0.5, -1, 0.6)), "handprint": (handprint, (0, 0, 122), (1, -0.25, 0.35)),
          "vial": (vial, (0, 0, 110), (1, -0.6, 0.5)), "lash": (WHIP["lash"][0], (-150, 0, 70), (0.1, -0.7, 1)), "lash_hooks": (WHIP["lash_hooks"][0], (-150, 0, 70), (0.1, -0.7, 1)),
          "grip_hand": (grip_hand, (2, 0, 110), (-0.5, -0.9, 0.7)), "collar": (collar, (0, 0, 110), (0.6, -0.8, 0.9))}

