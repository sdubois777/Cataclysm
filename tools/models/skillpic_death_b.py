"""The pictures of the skill bar for Death's Spear, Staff, Wand, Whip and Crossbow. `skillpic_scenes.py` renders them; `skillpic_grave.py` has what
they are put together from.
"""

from __future__ import annotations

import numpy as np
import skillpic_grave as g
import skillpic_scenes as s
import skillpic_shapes as shapes
from field import Ball, Cone, Field, Tube, _rotation, noise, ridges, spline, tube_mesh
from skillpic_death import blade, wisp
from skillpic_demonic import frame, kit, person
from skillpic_demonic_b import chain
from skillpic_shapes import Box


def one_hand(side="r", arm=True):
    """The names of one hand's bones, with its forearm."""
    fingers = [f"{a}.{b}.{side}" for a in ("metacarpal", "proximal", "middle", "distal") for b in ("index", "middle", "ring", "little", "thumb")]
    return [f"hand_center.{side}", *fingers, *([f"arm_radius.{side}", f"arm_ulna.{side}"] if arm else [])]


def bone_line(points, start=1.0, end=1.0, material=None, step=5.0, ribs=None):
    """A backbone along a line, one vertebra after another; `ribs(share)` gives how long the two hooked ribs of a vertebra are."""
    points = np.asarray(points, float)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))]
    material = material or g.old_bone(1.2)
    q, joints = 0.0, []
    while q < gone[-1]:
        big = start + (end - start) * q / gone[-1]
        joints.append((q, big))
        q += step * big
    corners, faces = kit.quads_of(g.vertebra())
    for q, big in joints:
        here, ahead = (np.array([np.interp(np.clip(q + k, 0, gone[-1]), gone, points[:, i]) for i in range(3)]) for k in (0, 2.0))
        behind = np.array([np.interp(max(q - 2.0, 0), gone, points[:, i]) for i in range(3)])
        turn = frame(ahead - behind, np.cross((0, 1.0, 0.15), ahead - behind))
        kit.new_mesh("vertebra", corners * big @ turn.T + here, faces).data.materials.append(material)
        long = ribs(q / gone[-1]) if ribs else 0
        if long:
            for side in (-1, 1):
                p = spline(np.array(((side * 2, 1, 0), (side * long * 0.75, -0.5, -long * 0.10), (side * long * 0.95, -2, long * 0.55), (side * long * 0.55, -3, long * 1.0))), 16)
                c, f, _ = tube_mesh(p * big @ turn.T + here, np.interp(np.linspace(0, 1, 16), (0, 0.6, 1), (0.85, 0.65, 0.05)) * big, 9)
                kit.new_mesh("rib", c, f).data.materials.append(material)
    return joints


# the spear ------------------------------------------------------------------------------------------------------------------------------------


def grim_reach():
    """The spear's head has moved far out of its shaft on a row of old vertebrae."""
    steel, shaft = shapes.spear()
    way = np.array((0.80, -0.20, 0.52))
    way /= np.linalg.norm(way)
    turn = frame(way, (0.45, -0.60, -0.65))
    head = np.array((13.0, 0, 9))
    s.solid("steel", steel, g.dull_steel(4.0), (0.04, 1.8), turn, head - way * 100, lambda c: {"glow": np.clip(1 - np.abs(np.abs(c[:, 0]) - np.interp(c[:, 2], (113, 119, 128, 135, 140), (4.7, 5.0, 3.5, 1.7, 0.1))) / 0.8, 0, 1) * (c[:, 2] > 110) * 0.8})
    s.solid("shaft", shaft, g.old_wood(1.4), (0.08, 2), turn, head - way * 147)
    t = np.linspace(0, 1, 40)[:, None]
    bone_line(head - way * 57 + way * 49 * t, 0.86, 0.72, step=4.4)
    g.cold_lights((0, 0, 0), 70, 2.0)
    s.straight_view(92, (0, 0, 0))


def reaping_arc():
    """A bent blade of old bone, longer than a man, sweeps through the whole picture."""
    line = spline(np.array(((-46, 0, -34), (-40, 0, 2), (-19, 0, 29), (12, 0, 33), (39, 0, 12.0))), 90)
    t = np.linspace(0, 1, 90)
    wide = np.interp(t, (0, 0.08, 0.35, 0.8, 1), (3.4, 6.4, 8.6, 4.4, 0.1))
    way = np.gradient(line, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    inward = np.stack((way[:, 2], 0 * t, -way[:, 0]), 1)
    corners, faces = [], []
    ring = ((-0.62, 0.42), (-0.70, 0.0), (-0.62, -0.42), (-0.1, -0.30), (1.0, 0.0), (-0.1, 0.30))
    for k in range(90):
        rough = 1 + 0.06 * np.sin(k * 0.9) + 0.08 * noise(line[k:k + 1], 3, 5)[0]
        for a, b in ring:
            corners.append(line[k] + inward[k] * a * wide[k] * rough + np.array((0, 1.0, 0)) * b * min(wide[k], 5) * 0.8)
    for k in range(89):
        for i in range(6):
            faces.append((6 * k + i, 6 * k + (i + 1) % 6, 6 * k + 6 + (i + 1) % 6, 6 * k + 6 + i))
    faces += [tuple(range(6)), tuple(range(539, 533, -1))]
    thing = kit.new_mesh("sickle", np.array(corners), faces)
    more = thing.modifiers.new("rounder", "SUBSURF")
    more.levels = more.render_levels = 2
    thing.data.materials.append(g.old_bone(1.3))
    s.fuel_tube(line + inward * (wide * 0.98)[:, None] + (0, -0.6, 0), np.full(90, 0.32), line=0.75)
    # THE SPEAR it has folded out of, bound with cord.
    _, shaft = shapes.spear()
    s.solid("shaft", shaft, g.old_wood(1.4), (0.08, 2), frame((0.12, 0, 0.99), (1, 0, 0)), (-55, 1, -98))
    g.rope(np.array([(-46 + 4.6 * np.cos(a), 4.6 * np.sin(a) + 0.5, -30 + 0.42 * a) for a in np.linspace(0, 40, 200)]), 0.55)
    for k in range(3):
        p = line[8:80] + inward[8:80] * (wide[8:80] * 1.2 + 4 + 4.5 * k)[:, None]
        wisp(p + (0, 6, 0), np.linspace(0.1, 1.5 - 0.3 * k, 72), back=0.32)
    g.cold_lights((0, 0, 0), 75, 2.0)
    s.straight_view(102, (-3, 0, 0))


def horse_skull():
    """A horse's skull, 58 cm long: its nose points to +x, its crown up; left and right are y."""
    f = Field((-24, -13, -30), (42, 13, 16), 0.4)
    f.add(Ball((-10, 0, 3), (11, 7.6, 8.6)), 0.5)
    f.add(Cone((-4, 0, 2), (26, 0, -7), 7.0, 4.4), 3.0)
    f.add(Cone((24, 0, -6.5), (36, 0, -12.5), 4.2, 3.4), 2.0)
    for side in (-1, 1):
        f.add(Ball((0.5, side * 6.2, 4.0), (5.2, 2.0, 4.2)), 1.2)
        f.cut(Ball((1.0, side * 8.2, 3.4), (3.7, 4.2, 3.0)), 0.7)
        f.cut(Ball((27.5, side * 2.4, -4.0), (6.4, 1.9, 1.7), (0, 24, 0)), 0.6)
        f.add(Cone((-6, side * 7.2, -1.5), (13, side * 5.4, -4.5), 1.5, 1.2), 1.4)
        f.cut(Ball((-8, side * 6.6, -5.0), (6, 2.2, 2.6)), 1.0)
        # THE LOWER JAW, a plate behind and a bar in front.
        f.add(Ball((-10, side * 5.8, -13), (6.5, 1.3, 9.0), (0, 14, 0)), 1.0)
        f.add(Cone((-9, side * 5.4, -20), (15, side * 3.8, -19.5), 1.9, 1.9), 1.6)
        f.add(Cone((15, side * 3.8, -19.5), (34, side * 1.6, -19.8), 1.9, 1.7), 1.0)
        for k in range(7):
            f.add(Box((4.5 + 2.9 * k, side * (4.7 - 0.12 * k), -10.7 - 0.46 * k), (1.15, 0.95, 2.0), 0.35), 0.2)
            f.add(Box((4.5 + 2.9 * k, side * (4.5 - 0.12 * k), -16.6 - 0.10 * k), (1.15, 0.90, 1.8), 0.35), 0.2)
    for k in range(4):
        for side in (-1, 1):
            f.add(Box((37.2 - 0.4 * k, side * (0.9 + 0.95 * k), -14.8), (0.75, 0.5, 2.1), 0.3, (0, -32, 0)), 0.2)
            f.add(Box((36.0 - 0.4 * k, side * (0.8 + 0.85 * k), -18.2), (0.75, 0.45, 1.9), 0.3, (0, 38, 0)), 0.2)
    return f


def pale_rider():
    """A horse of bare bones at a gallop: its skull and the arch of its neck, a torn mane of dust behind."""
    bone = g.old_bone(1.35)
    turn = _rotation((0, 22, 0)) @ _rotation((0, 0, -16))
    head = np.array((13.0, -8, 15.0))
    s.solid("skull", horse_skull(), bone, (0.22, 4), turn, head)
    for side in (-1, 1):
        spot = head + turn @ np.array((1.0, side * 5.6, 3.4))
        t = np.linspace(-1, 1, 8)
        c, f, _ = tube_mesh(spot + np.outer(t * 1.0, (0, 0, 1)), 1.15 * np.sqrt(np.clip(1 - t**2, 0.03, 1)), 12)
        kit.new_mesh("eye", c, f).data.materials.append(s.light_itself(g.PALE, 3.5))
    neck = spline(np.array((head + turn @ np.array((-19, 0, 4)), (-19, 0, 26), (-33, 4, 6), (-43, 8, -22), (-46, 12, -56.0))), 60)
    bone_line(neck, 1.35, 1.9, bone, step=5.0)
    # THE RIBS of its breast.
    for k in range(6):
        for side in (-1, 1):
            q = spline(np.array(((-46 - 5 * k, 12 + 2 * side, -34 - 3 * k), (-40 - 6 * k, 12 + side * 15, -45), (-31 - 6 * k, 10 + side * 13, -66), (-22 - 6 * k, 9 + side * 4, -78.0))), 24)
            c, f, _ = tube_mesh(q, np.interp(np.linspace(0, 1, 24), (0, 0.5, 1), (1.4, 1.7, 1.1)), 10)
            kit.new_mesh("rib", c, f).data.materials.append(bone)
    rng = np.random.default_rng(4)
    cloth = g.linen(0.8)
    for k in range(15):
        i = int(3 + k * 3.4)
        top = neck[i] + (rng.normal(-2, 1), rng.normal(3, 3), 5.5)
        g.strip(top, top + (-rng.uniform(24, 42), rng.uniform(-4, 12), rng.uniform(-3, 16)), rng.uniform(4, 8), rng, cloth, 4, torn=0.7)
    for k in range(6):
        t = np.linspace(0, 1, 40)
        wisp(np.stack((-10 - 60 * t, 16 + 0 * t, 34 - 13 * k + 8 * np.sin(4 * t + k)), 1), np.interp(t, (0, 0.5, 1), (0.4, 3.0, 0.4)), back=0.38)
    g.cold_lights((0, 0, 0), 90, 2.0)
    s.straight_view(116, (-6, 0, -2))


def rime_lines(rng, middle, many, reach, start=5.0, bend=4.0, wide=2.4):
    """Crooked streaks that shoot out on the floor from one place: a function of x and y, 1 on them."""
    lines = []
    for k in range(many):
        a = 2 * np.pi * k / many + rng.uniform(-0.2, 0.2)
        far = reach * rng.uniform(0.65, 1.0)
        q = np.linspace(start, far, 9)
        side = np.r_[0, np.cumsum(rng.normal(0, bend, 8))] * np.linspace(0, 1, 9)
        p = np.stack((middle[0] + q * np.cos(a) - side * np.sin(a), middle[1] + q * np.sin(a) + side * np.cos(a)), 1)
        lines.append((p, wide))
        for _ in range(3):
            i = int(rng.integers(2, 7))
            b = a + rng.choice((-1, 1)) * rng.uniform(0.4, 0.9)
            end = p[i] + rng.uniform(0.18, 0.4) * reach * np.array((np.cos(b), np.sin(b)))
            lines.append((np.linspace(p[i], end, 5) + rng.normal(0, 0.9, (5, 2)) * np.linspace(0, 1, 5)[:, None], wide * 0.6))

    def on(x, y):
        out = 0 * x
        for p, w in lines:
            for i, (a, b) in enumerate(zip(p[:-1], p[1:], strict=True)):
                d = b - a
                t = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1]) / (d @ d + 1e-9), 0, 1)
                out = np.maximum(out, np.clip(1.5 - np.hypot(x - a[0] - t * d[0], y - a[1] - t * d[1]) / (w * (1 - 0.75 * (i + t) / len(p))), 0, 1))
        return out
    return on


def crystals(rng, on, low, high, many, tall):
    """Small standing splinters of ice where `on` is 1."""
    spots = rng.uniform(low, high, (many * 12, 2))
    spots = spots[on(spots[:, 0], spots[:, 1]) > 0.6][:many]
    ice = g.frost()
    for spot in spots:
        size = rng.uniform(0.35, 1.0) * tall
        corners, faces = s.hull(shapes.spike(rng, size, size * 0.22), 0.0)
        kit.new_mesh("ice", corners @ _rotation((rng.uniform(-28, 28), rng.uniform(-28, 28), rng.uniform(0, 360))).T + (*spot, -0.3), faces, smooth=False).data.materials.append(ice)


def pale_vault():
    """The spear's point has struck the floor; dirty frost shoots out from it in crooked streaks."""
    rng = np.random.default_rng(6)
    on = rime_lines(rng, (0, 0), 11, 70)
    g.earth_floor((0, 0), (100, 90), rime=on, step=0.5, rough=0.8, extra=lambda x, y: 1.6 * on(x, y))
    crystals(rng, on, (-62, -58), (62, 58), 170, 8)
    way = np.array((0.30, 0.16, -0.94))
    way /= np.linalg.norm(way)
    blade(shapes.spear(), frame(way, (0.85, -0.45, 0.2)), -way * 133, 1.0, steel=g.dull_steel(3.0), glow=lambda c: np.clip((c[:, 2] - 118) / 20, 0, 1) * 0.4)
    g.light((0, -10, 9), 5e3, 5)
    g.cold_lights((0, 0, 10), 110, 1.9)
    kit.camera((0, -160, 118), (-4, 2, 13), 35)


def soul_lance():
    """The spear flies level and leaves a straight line of falling dust; pale breaths rise behind it."""
    way = np.array((0.93, -0.30, 0.10))
    way /= np.linalg.norm(way)
    place = np.array((-62.0, 0, 12))
    blade(shapes.spear(), frame(way, (0.1, 0.35, 0.9)), place, 0.80, steel=g.dull_steel(3.0), glow=lambda c: np.clip((c[:, 2] - 112) / 25, 0, 1) * 0.5)
    rng = np.random.default_rng(3)
    many = 5200
    t = rng.uniform(-0.55, 0.92, many)
    fall = rng.exponential(1.0, many) * np.interp(t, (-0.55, 0.9), (17, 3.5))
    at = place + way * (t * 104)[:, None] + np.stack((rng.normal(0, 0.8, many), rng.normal(0, 1.6, many), -1 - fall), 1)
    s.flakes(at, rng.uniform(0.10, 0.42, many), s.cloth(g.DUST, (0.42, 0.41, 0.39)), 3)
    for x in (-30, -13, 5, 23):
        q = np.linspace(0, 1, 40)
        wisp(np.stack((x - 16 * q + 4 * np.sin(6 * q + x), 8 + 0 * q, 16 - 0.1 * x + 23 * q), 1), np.interp(q, (0, 0.4, 1), (0.3, 1.5, 0.1)), back=0.50, line=0.10)
    g.cold_lights((0, 0, 0), 75, 2.0)
    s.straight_view(98, (-6, 0, 5))


# the staff ------------------------------------------------------------------------------------------------------------------------------------


def grasping_dead():
    """Dry grey arms of the dead shoot up out of black earth, their fingers bent to grip."""
    rng = np.random.default_rng(8)
    bone = g.old_bone(1.1)
    skin = g.linen(0.75)
    holes = []
    for k, (x, y, big, lean) in enumerate(((-4, -22, 1.35, 5), (-31, 0, 1.15, -13), (26, -6, 1.2, 14), (8, 26, 1.1, 5), (-16, 36, 1.05, -6), (44, 30, 1.0, 16), (-52, 34, 1.0, -17))):
        side = "lr"[k % 2]
        way = np.array((np.sin(np.radians(lean)), -0.05, 1.0))
        pose = {f"upperarm_{side}": way, f"forearm_{side}": way, f"hand_{side}": way + (0.10 * rng.normal(), -0.22, 0), "fists": (0.42, 0.42), f"roll_{side}": rng.uniform(-60, 60)}
        now = g.dead.bones(pose, ("skull",))[2]
        move = np.array((x, y, 13.0 + 6 * (k == 0))) - now[f"lowerarm_{side}"][0] * big * 0.35 - now[f"hand_{side}"][0] * big * 0.65
        there = g.skeleton(pose, None, move, big, only=one_hand(side), material=bone)
        holes.append((x, y))
        a, b = there[f"lowerarm_{side}"][0], there[f"hand_{side}"][0]
        for _ in range(5):
            top = a + (b - a) * rng.uniform(0.35, 1.0) + rng.normal(0, 1.2, 3)
            g.strip(top, top + (rng.normal(0, 4), rng.normal(-2, 2), -rng.uniform(8, 17)), rng.uniform(2.5, 5), rng, skin, 1.4)
    g.earth_floor((0, 10), (110, 90), heaps=[(x, y, 13, 6) for x, y in holes], step=0.7)
    b = rng.uniform(0, 2 * np.pi, 90)
    i = rng.integers(0, len(holes), 90)
    g.clods(rng, np.array(holes)[i] @ np.array(((1, 0, 0), (0, 1, 0))) + np.stack((10 * np.cos(b), 9 * np.sin(b), rng.uniform(2, 11, 90)), 1), rng.uniform(0.7, 3.0, 90))
    g.light((0, 12, 6), 1.2e4, 10)
    g.cold_lights((0, 0, 20), 95, 2.0)
    s.straight_view(116, (-2, 0, 28), 15)


def marrow_lance():
    """A lance of bone, thick as a body, has grown joint by joint through the whole picture; splinters fly from it."""
    bone = g.old_bone(1.3)
    way = np.array((0.80, -0.30, 0.52))
    way /= np.linalg.norm(way)
    place = np.array((-52.0, 14, -36))
    q = 0.0
    rng = np.random.default_rng(5)
    for k in range(6):
        long, r = 19.0 - 1.0 * k, 6.6 - 0.75 * k
        f = Field((-r * 2.2, -r * 2.2, -3 - r), (r * 2.2, r * 2.2, long + r + 1), 0.45)
        f.add(Cone((0, 0, 0), (0, 0, long), r * 0.86, r * 0.76), 0.3)
        f.cut(Ball((r * 0.9, -r * 0.5, long * 0.5), (r * 0.4, r * 0.5, long * 0.35)), r * 0.4)
        for i in range(3):
            a = 2 * np.pi * i / 3 + 0.7 * k
            f.add(Ball((r * 0.62 * np.cos(a), r * 0.62 * np.sin(a), 0.5), (r * 0.85, r * 0.85, r * 0.72)), r * 0.35)
            f.add(Ball((r * 0.52 * np.cos(a), r * 0.52 * np.sin(a), long - 0.5), (r * 0.74, r * 0.74, r * 0.62)), r * 0.35)
        s.solid("joint", f, bone, (0.3, 3.4), frame(way, (0.4, -0.8, 0)), place + way * q)
        q += long + 1.0
    f = Field((-7, -7, -3), (7, 7, 33), 0.35)
    f.add(Cone((0, 0, 0), (0, 0, 30), 3.6, 0.15), 0.2)
    f.add(Ball((0, 0, 0), (4.2, 4.2, 3.0)), 1.2)
    s.solid("point", f, bone, (0.25, 3), frame(way, (0.4, -0.8, 0)), place + way * q)
    for _ in range(70):
        along = rng.uniform(10, q + 20)
        out = np.cross(way, rng.normal(0, 1, 3))
        out /= np.linalg.norm(out)
        corners, faces = s.hull(shapes.spike(rng, rng.uniform(3, 10), rng.uniform(0.5, 1.3)), 0.0)
        kit.new_mesh("splinter", corners @ frame(out + 0.6 * way + rng.normal(0, 0.3, 3), (0.3, 0.8, 0.1)).T + place + way * along + out * rng.uniform(7, 24), faces, smooth=False).data.materials.append(bone)
    t = np.linspace(0, 1, 40)
    wisp(place + way * (t * (q + 22))[:, None] + (0, 13, -3), np.interp(t, (0, 0.6, 1), (5, 4, 0.5)), back=0.35)
    g.cold_lights((0, 0, 0), 85, 2.0)
    s.straight_view(108, (0, 0, 0))


def bone_choir():
    """Two skeletons in torn linen side by side, the heads back and the jaws wide open; a ring of rime goes out from them."""
    rng = np.random.default_rng(9)
    cloth = g.linen(1.1)
    for x, turn, tip in ((-23, 16, -8), (22, -18, 9)):
        pose = {"chest": (-8, 0, 0), "neck": (-12, 0, 0), "head": (-14, tip, 0), "jaw": 30, "upperarm_l": (0.55, -0.35, -0.7), "forearm_l": (0.35, -0.75, 0.5), "upperarm_r": (-0.55, -0.35, -0.7), "forearm_r": (-0.35, -0.75, 0.5)}
        now = g.skeleton(pose, _rotation((0, 0, turn)), (x, 0, 0), 1.0, eyes=2.4, without=("leg", "foot", "meta", "hip"), material=g.old_bone(1.2))
        middle = now["neck_01"][0]
        for k in range(15):
            a = 2 * np.pi * k / 15 + rng.uniform(-0.1, 0.1)
            top = middle + (12 * np.cos(a), 9 * np.sin(a) + 1, -1 + rng.normal(0, 1))
            out = middle + (25 * np.cos(a), 18 * np.sin(a), -rng.uniform(24, 46))
            g.strip(top, out, 9.5, rng, cloth, 3)
        for k in range(2):
            a = np.linspace(0, 2 * np.pi, 50)
            g.rope(np.stack((middle[0] + (11 + k) * np.cos(a), middle[1] + 1 + (8.5 + k) * np.sin(a), middle[2] - 1.5 * k + 0.8 * np.sin(3 * a)), 1), 0.7)
    for k, reach in enumerate((44, 57, 70)):
        a = np.linspace(0, 2 * np.pi, 110)
        s.fuel_tube(np.stack((reach * np.cos(a), 34 + 0 * a, 164 + reach * np.sin(a)), 1) + 0.9 * noise(np.stack((reach * np.cos(a), reach * np.sin(a), 0 * a), 1), 7, k)[:, None], np.full(110, 1.3 - 0.25 * k), back=0.42 - 0.08 * k, line=0.22 - 0.05 * k)
    g.cold_lights((0, 0, 155), 90, 1.9)
    s.straight_view(116, (0, 0, 153), -3)


def wraithwalk():
    """A torn black cloth without a head drifts through the dark, its rags trailing."""
    rows, cols = 70, 130
    q, a = np.linspace(0, 1, rows), np.linspace(0, 2 * np.pi, cols)
    net = []
    for u in q:
        middle = np.array((26 - 74 * u**1.5, 0, 152 - 112 * u))
        w = np.interp(u, (0, 0.05, 0.12, 0.3, 0.6, 1), (8, 13, 25, 24, 27, 40))
        d = np.interp(u, (0, 0.05, 0.12, 0.3, 0.6, 1), (7, 10, 14, 15, 17, 26))
        fold = 1 + 0.17 * u**0.8 * (np.sin(9 * a + 2 * u) * 0.6 + 0.4 * np.sin(15 * a + 1) + 0.4 * np.sin(4 * a - 3 * u))
        net.append(np.stack((middle[0] + w * fold * np.cos(a), middle[1] + d * fold * np.sin(a), middle[2] + 5 * u * np.sin(6 * a) - 7 * np.cos(a) * (u < 0.2) * u), 1))
    g.sheet(np.array(net), g.black_cloth(), 0.5, 0.75, 6)
    # A COLLAR that stands open round nothing.
    ring = np.stack([np.stack((26 + (8 + 4.5 * v) * np.cos(a), (7 + 4 * v) * np.sin(a), 151 + 9 * v + 3.5 * v * np.sin(a) + 1.2 * np.sin(8 * a) * v), 1) for v in np.linspace(0, 1, 8)])
    g.sheet(ring, g.black_cloth(), 0.6, 0.15, 2)
    # THE SLEEVES hang forward, empty.
    for side in (-1, 1):
        p = spline(np.array(((26 + side * 20, -2, 142), (32 + side * 25, -14, 122), (38 + side * 19, -32, 108), (30 + side * 17, -40, 86.0))), 40)
        t = np.linspace(0, 1, 40)
        wide = np.interp(t, (0, 0.6, 1), (7.5, 8.5, 13))
        b = np.linspace(0, 2 * np.pi, 40)
        sleeve = np.stack([p[k] + wide[k] * (np.cos(b)[:, None] * np.array((0.9, 0.3, 0.1)) + np.sin(b)[:, None] * np.array((0.0, 0.65, 0.5))) * (1 + 0.14 * t[k] * np.sin(5 * b))[:, None] for k in range(40)])
        g.sheet(sleeve, g.black_cloth(), 0.4, 0.4, 9 + side)
    for k in range(9):
        t = np.linspace(0, 1, 50)
        wisp(np.stack((10 - (40 + 7 * k) * t, 24 + 0 * t, 122 - 9 * k - 30 * t + 5 * np.sin(6 * t + k)), 1), np.interp(t, (0, 0.4, 1), (0.6, 3.2, 0.2)), back=0.42)
    g.light((27, -2, 158), 1.2e4, 5)
    g.light((-30, 60, 120), 9e4, 30)
    g.cold_lights((0, 0, 95), 125, 4.2)
    s.straight_view(178, (0, 0, 98))


def grave_mouth():
    """A grave gapes like a mouth, its edges thrown up like lips, cold light far down; more of it flies out."""
    def gape(x, y):
        """0 in the middle line, 1 at the edge: pointed at both ends like a mouth."""
        return np.abs(y - 4 * np.sin(x / 26)) / (31 * np.clip(1 - (x / 66) ** 2, 0.02, 1)) + 0.05 * noise(np.stack((x, y, 0 * x), -1), 6, 7)

    def lips(x, y):
        r = gape(x, y)
        # THE EDGES stand up like lips and lean over; within them it goes straight down.
        return 17 * np.exp(-(((np.maximum(r, 1.0) - 1.12) / 0.30) ** 2)) * np.clip((74 - np.abs(x)) / 24, 0, 1) * (1 + 0.35 * noise(np.stack((x, y, 0 * x), -1), 11, 3)) * np.clip((r - 0.86) / 0.14, 0, 1) - 78 * np.clip((1.0 - r) / 0.14, 0, 1)
    g.earth_floor((0, 0), (120, 105), extra=lips, step=0.6, rough=1.1)
    rng = np.random.default_rng(6)
    x = rng.uniform(-62, 62, 170)
    y = rng.choice((-1, 1), 170) * 31 * (1 - (x / 66) ** 2) * rng.uniform(1.05, 1.7, 170) + 4 * np.sin(x / 26)
    g.clods(rng, np.stack((x, y, rng.uniform(3, 15, 170)), 1), rng.uniform(1.2, 5.0, 170))
    for k, (x, y, z) in enumerate(((-3, 0, 36), (19, 4, 54), (-24, 6, 58), (4, 2, 76), (33, 4, 82))):
        t = np.linspace(0, 1, 40)
        way = np.array((x, y, z)) * (1 - 1.45 * t[:, None]) + np.stack((3 * np.sin(5 * t + k), 0 * t, 0 * t), 1)
        wisp(way, np.interp(t, (0, 0.06, 0.25, 1), (2.6, 4.2, 2.6, 0.3)), back=0.85, front=0.12)
        s.fuel_tube(np.array((x, y - 1, z)) + np.linspace(-1, 1, 7)[:, None] * (0, 0, 2.2), 2.5 * np.sqrt(np.clip(1.05 - np.linspace(-1, 1, 7) ** 2, 0.02, 1)), line=1.5, front=0.5)
        g.light((x, y - 5, z), 2.2e3, 2)
    g.light((0, 0, -40), 3.2e5, 14)
    g.cold_lights((0, 0, 20), 100, 1.3)
    s.straight_view(142, (0, 0, 27), 40)


# the wand -------------------------------------------------------------------------------------------------------------------------------------


def soul_snare():
    """An enemy's soul, pale and dull, is pulled half out and hangs from its shoulders; a loop holds it."""
    g.dark_enemy("stands", _rotation((0, 0, 16)), (-8, 0, -6), 0.92, 1.3)
    ghost = g.ghostly(1.0)
    for thing in s.put_body("imp_pierced", _rotation((0, 0, 16)) * 0.92, (15, 13, 23)):
        g.painted(thing, ghost)
    for k in range(9):
        t = np.linspace(0, 1, 40)
        a, b = np.array((-14 + 3.4 * k, 2, 76 + 3 * np.sin(k))), np.array((8 + 2.4 * k, 12, 100 + 4 * np.cos(k)))
        wisp(a + (b - a) * t[:, None] + np.stack((3 * np.sin(5 * t + k), 0 * t, 0 * t), 1), np.full(40, 0.7), back=0.45)
    a = np.linspace(0, 2 * np.pi, 80)
    loop = np.stack((17 + 21 * np.cos(a), 6 + 15 * np.sin(a), 100 + 6 * np.cos(a + 0.6)), 1)
    g.rope(loop, 0.8, g.linen(1.8))
    t = np.linspace(0, 1, 50)[:, None]
    end = np.array((62.0, -46, 60))
    g.rope(loop[72] + (end - loop[72]) * t - np.array((0, 0, 5.0)) * np.sin(np.pi * t), 0.8, g.linen(1.8))
    g.light((16, -6, 118), 1.4e4, 10)
    g.cold_lights((0, 0, 85), 100, 1.6)
    s.straight_view(134, (4, 0, 86))


def hungering_soul():
    """The host dies: out of its dark chest a starved pale face tears free toward us, its torn tail still in the wound."""
    turn = _rotation((0, 0, 10))
    things = g.dark_enemy("stands", turn, (16, 10, -92), 1.20, 1.7)
    c = np.concatenate([s.as_it_is(k) for k in things])
    near = c[np.hypot(c[:, 0] - 14, c[:, 2] - 4) < 5]
    wound = np.array((8, near[:, 1].min(), 4.0))
    rng = np.random.default_rng(5)
    way = _rotation((-7, 0, -9))   # its tail streams along its own +y, back into the wound; from the side its brow looks like a cap's peak
    face = wound + way @ np.array((0, -46.0, 0)) + (0, 0, -5)
    g.put_face(way, face, 1.85, 1.0, g.ghostly(0.9), 30, rng, brow=False)
    for _ in range(16):
        # WHAT IT LEAVES BEHIND: thin threads of cold between the wound and the cloth.
        t = np.linspace(0, 1, 40)
        off = rng.normal(0, 6, 3)
        wisp(wound + off * 0.5 + (face - wound + way @ np.array((0, 14, 0))) * t[:, None] + off * np.sin(np.pi * t)[:, None], np.interp(t, (0, 0.4, 1), (0.9, 0.6, 0.1)), back=0.5, front=0.15)
    g.light(wound + (0, -9, 0), 9e3, 5)
    g.cold_lights((0, 0, 0), 80, 1.9)
    s.straight_view(116, (4, 0, 2))


def requiem():
    """A high ridge of black earth, full of old bones, rolls toward us."""
    rng = np.random.default_rng(7)
    x, y = s.grid((-135, -150), (135, 130), 1.0)
    at = np.stack((x, y, 0 * x), -1)
    line = 12 * np.cos(x / 48) + 5 * noise(at, 26, 3)
    d = y - line
    high = (54 * np.cos(x / 95) ** 2 + 6 * noise(at, 17, 4)) * np.where(d < 0, np.exp(-((d / 13) ** 2)), np.exp(-((d / 34) ** 2)))
    z = high + 2.2 * ridges(at, 12, 6) + 1.3 * noise(at, 3.5, 5)
    s.ground(x, y, z, g.earth(1.35), rime=np.clip((-d - 22) / 30, 0, 1) * np.clip(noise(at, 9, 8) + 0.1, 0, 1) * 0.8, fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((np.hypot(x / 120, (y + 10) / 135) - 0.78) / 0.2, 0, 1))
    bone = g.old_bone(1.3)
    for k in range(6):
        px = -62 + 25 * k + rng.uniform(-5, 5)
        top = 54 * np.cos(px / 95) ** 2
        spot = np.array((px, 12 * np.cos(px / 48) - 13, top * rng.uniform(0.45, 0.85)))
        turn = _rotation((rng.uniform(-30, 20), rng.uniform(-40, 40), rng.uniform(-35, 35)))
        size = rng.uniform(1.0, 1.35)
        now = g.dead.bones({"jaw": 18}, ("skull",))[2]
        g.skeleton({"jaw": 18}, turn, spot - turn @ (now["head"][0] + (0, 0, 5)) * size, size, only=("skull", "jaw"), material=bone)
    for _ in range(34):
        px = rng.uniform(-80, 80)
        share = rng.uniform(0.15, 1.05)
        spot = np.array((px, 12 * np.cos(px / 48) - 13 * np.sqrt(-np.log(np.clip(share, 0.05, 0.98))), 54 * np.cos(px / 95) ** 2 * share))
        long = rng.uniform(15, 30)
        way = np.array((rng.normal(0, 0.7), -rng.uniform(0.3, 0.9), rng.uniform(0.0, 1.0)))
        way /= np.linalg.norm(way)
        f = Field((-4, -4, -long - 3), (4, 4, 4), 0.35)
        f.add(Cone((0, 0, 0), (0, 0, -long), 1.4, 1.2), 0.2)
        for bx in (-1.4, 1.4):
            f.add(Ball((bx, 0, 0), 2.0), 0.8)
        s.solid("bone", f, bone, (0.12, 2), frame(way, (0.7, 0.3, 0.1)), spot + way * long * 0.45)
    t = np.linspace(-1, 1, 60)
    wisp(np.stack((92 * t, 46 + 0 * t, 40 * np.cos(92 * t / 95) ** 2), 1), 9 + 0 * t, back=0.55)
    g.light((0, 60, 60), 5e4, 24)
    g.cold_lights((0, 0, 28), 130, 2.0)
    s.straight_view(150, (0, 0, 27), 9)


def grave_return():
    """From above: a pale shade lies in an open grave, its arms crossed over its breast."""
    ghost = g.ghostly(1.0, (0.06, 0.085, 0.105), (0.46, 0.55, 0.60))
    turn = _rotation((-90, 0, 0))
    things, _ = person("crossed", turn, (0, -88, -26))
    for thing in things:
        g.painted(thing, ghost)
    g.earth_floor((0, 0), (125, 140), [(0, 0, 74, 206, 0, 46)], 0.8, 9, 1.8)
    rng = np.random.default_rng(3)
    b = rng.uniform(-100, 100, 70)
    g.clods(rng, np.stack((rng.choice((-1, 1), 70) * rng.uniform(42, 66, 70), b, rng.uniform(1, 6, 70)), 1), rng.uniform(1.5, 5.5, 70))
    g.light((0, 0, 4), 4e4, 22)
    g.cold_lights((0, 0, 0), 200, 1.7)
    kit.camera((0, -70, 480), (0, 2, -12), 27)


def restless_spirits():
    """Pale faces cling to a hooded figure's shoulders; one tears loose and flies at us."""
    person("across", _rotation((0, 0, 0)))
    rng = np.random.default_rng(6)
    for (x, y, z), big, turn, tail in (((-31, -10, 151), 1.0, (0, 12, -34), 24), ((-41, 6, 134), 0.92, (0, 22, -52), 24), ((30, -8, 153), 1.0, (0, -14, 32), 24), ((-19, 12, 172), 0.85, (-8, -8, -18), 22), ((20, 12, 174), 0.85, (-8, 9, 18), 22), ((30, -62, 118), 1.45, (4, -16, 12), 46)):
        g.put_face(_rotation(turn), np.array((x, y, z), float), big, 0.9, g.ghostly(0.9), tail, rng)
    g.light((26, -84, 124), 6e3, 6)
    g.cold_lights((0, 0, 145), 95, 1.6)
    s.straight_view(124, (0, 0, 143))


# the whip -------------------------------------------------------------------------------------------------------------------------------------


def death_grip():
    """A large bony hand on a grey rope closes round an enemy's body."""
    g.dark_enemy("pierced", _rotation((0, 0, 0)), (16, 6, -72), 1.05, 1.5)
    pose = {"upperarm_r": (0.2, 0, 1), "forearm_r": (0.97, -0.10, 0.12), "hand_r": (0.98, -0.12, 0.05), "fists": (0.5, 0.40), "roll_r": 78}
    big = 3.1
    now = g.dead.bones(pose, ("skull",))[2]
    move = np.array((-17.0, -20, 4)) - now["hand_r"][0] * big
    there = g.skeleton(pose, None, move, big, only=one_hand("r", False), material=g.old_bone(1.35))
    root = there["hand_r"][0]
    t = np.linspace(0, 1, 60)[:, None]
    end = np.array((-86.0, -34, -10))
    g.rope(root + (4, 0, 0) + (end - root) * t - np.array((0, 0, 4.0)) * np.sin(np.pi * t), 2.3, g.linen(1.5))
    a = np.linspace(0, 2 * np.pi * 3.2, 120)
    g.rope(np.stack((root[0] + 1.2 * a / 3 - 3, root[1] + 6.8 * np.cos(a), root[2] + 6.8 * np.sin(a)), 1), 1.3, g.linen(1.5))
    g.cold_lights((0, 0, 0), 80, 2.0)
    s.straight_view(102, (0, 0, 3))


def soul_lash():
    """The lash is a spine whose ribs stand open like hooks; it swings through the picture."""
    iron, grip = shapes.whip_grip()
    hold = np.array((-36.0, 0, -33))
    turn = frame((0.30, -0.1, 0.95), (0.95, 0, -0.3))
    s.solid("iron", iron, g.rust(1.6), (0.05, 1.6), turn, hold)
    s.solid("grip", grip, g.linen(0.7), (0.05, 2), turn, hold)
    line = spline(np.array((hold + turn @ np.array((0, 0, 17)), (-29, 0, 6), (-12, 0, 28), (12, 0, 25), (17, 0, 3), (9, -6, -15), (24, -8, -29), (43, -8, -22.0))), 170)
    bone_line(line, 1.0, 0.52, g.old_bone(1.35), step=4.3, ribs=lambda q: 9.5 * np.interp(q, (0, 0.1, 0.5, 1), (0, 0.5, 1.0, 0.6)))
    wisp(line[60:] + (0, 6, 0), np.linspace(0.2, 1.8, 110), back=0.40)
    g.cold_lights((0, 0, 0), 75, 2.0)
    s.straight_view(102, (0, 0, -2))


def last_toll():
    """A wide loop of rope has drawn tight round enemies and sweeps them together; a rusted bell strikes above."""
    for x, y, turn in ((-15, 2, 28), (14, 4, -26), (0, -11, 4)):
        g.dark_enemy("bound", _rotation((0, 0, turn)), (x, y, 0), 0.62, 1.7)
    a = np.linspace(0, 2 * np.pi, 120)
    stuff = g.linen(1.7)
    loop = np.stack((33 * np.cos(a), -2 + 25 * np.sin(a), 31 + 2.5 * np.sin(3 * a)), 1)
    g.rope(loop, 1.5, stuff)
    t = np.linspace(0, 1, 60)[:, None]
    end = np.array((-82.0, -66, 14))
    start = loop[70]
    g.rope(start + (end - start) * t, 1.5, stuff)
    s.solid("bell", g.bell(), g.rust(1.7), (0.4, 5), _rotation((0, -18, 0)) * 0.62, (3, 10, 111))
    s.solid("clapper", g.clapper(), g.rust(1.3), (0.2, 3), _rotation((0, 6, 0)) * 0.62, (3, 10, 111))
    for k in range(3):
        b = np.radians(np.linspace(196, 344, 60))
        wisp(np.stack((-4 + (33 + 9 * k) * np.cos(b), 14 + 0 * b, 88 + (27 + 7 * k) * np.sin(b)), 1), np.full(60, 0.8 - 0.15 * k), back=0.45 - 0.1 * k, line=0.14)
    g.earth_floor((0, 0), (110, 80), step=0.9)
    g.light((0, -40, 30), 9e3, 8)
    g.cold_lights((0, 0, 55), 100, 1.9)
    s.straight_view(128, (0, 0, 56), 9)


def soul_herd():
    """A bone hook, tall as a man, has bitten into an enemy from behind."""
    g.dark_enemy("pierced", _rotation((0, 0, -58)), (-20, 8, -46), 0.80, 1.6)
    s.solid("hook", g.hook(1.42), g.old_bone(1.45), (0.35, 5), _rotation((0, 24, 0)) @ _rotation((0, 0, 200)), (19, -9, 3))
    top = np.array((19.0, -9, 3)) + _rotation((0, 24, 0)) @ np.array((0, 0, 46.0))
    t = np.linspace(0, 1, 40)[:, None]
    chain(top + (np.array((74.0, -30, 70)) - top) * t, 1.6, g.rust(1.9))
    g.cold_lights((0, 0, 0), 85, 2.0)
    s.straight_view(116, (4, 0, 4))


def gallows_chain():
    """An iron collar, open like jaws, at the end of a rusted chain."""
    iron = g.rust(1.7)
    middle = np.array((12.0, 0, 6))
    for side in (-1, 1):
        f = Field((-25, -7, -25), (25, 7, 25), 0.35)
        a = np.radians(np.linspace(8, 172, 40))
        r = 17.5
        for y in np.linspace(-4.0, 4.0, 5):
            f.add(Tube(np.stack((r * np.cos(a), y + 0 * a, r * np.sin(a)), 1), 1.5), 0.6)
        for b in np.radians((30, 58, 86, 114, 142)):
            f.add(Cone((np.cos(b) * (r - 1), 0, np.sin(b) * (r - 1)), (np.cos(b) * (r - 6.2), 0, np.sin(b) * (r - 6.2)), 1.5, 0.1), 0.4)
            f.add(Ball((np.cos(b) * (r + 1.6), 0, np.sin(b) * (r + 1.6)), (1.5, 1.9, 1.5)), 0.3)
        f.add(Cone((-r, -4.6, 0), (-r, 4.6, 0), 2.3, 2.3), 0.5)
        # BOTH HALVES hang in one hinge on the left and stand open to the right.
        turn = _rotation((0, -26 * side, 0)) @ np.diag((1, 1, side))
        s.solid("collar", f, iron, (0.15, 2.6), _rotation((0, 0, 20)) @ turn, middle + _rotation((0, 0, 20)) @ (np.array((-r, 0, 0)) - turn @ np.array((-r, 0, 0))))
    root = middle + _rotation((0, 0, 20)) @ np.array((-20.5, 0, 0))
    t = np.linspace(0, 1, 60)[:, None]
    end = np.array((-66.0, -8, -40))
    chain(root + (end - root) * t + np.array((0, 0, -9.0)) * np.sin(np.pi * t), 2.1, g.rust(2.0))
    for k in range(4):
        q = np.linspace(0, 1, 40)
        wisp(np.stack((-10 - 44 * q, 12 + 0 * q, 10 - 6 * k - 22 * q), 1), np.interp(q, (0, 0.3, 1), (0.2, 1.4, 0.1)), back=0.34)
    g.cold_lights((0, 0, 0), 75, 2.0)
    s.straight_view(100, (-4, 0, -1))


# the crossbow ---------------------------------------------------------------------------------------------------------------------------------


def crow(turn, place, big=1.0, spread=1.0, seed=1):
    """A ragged black crow, 45 cm long: its beak points to -y, `spread` 1 is wings wide open and 0 folded back."""
    turn, place = np.asarray(turn, float) * big, np.asarray(place, float)
    rng = np.random.default_rng(seed)
    n = kit.Nodes("feather")
    fine = n.noise(0.7, 6, 0.7)
    n.set(Base_Color=n.mix((0.007, 0.007, 0.009), (0.060, 0.064, 0.074), n.math("MULTIPLY", s.worn_edge(n), n.fit(fine, 0.35, 0.65))), Roughness=0.42, Specular_IOR_Level=0.6, Normal=n.bump(fine, 0.10))
    f = Field((-9, -27, -9), (9, 22, 12), 0.35)
    f.add(Ball((0, 0, 0), (5.6, 11.5, 5.4), (8, 0, 0)), 0.5)
    f.add(Cone((0, -8, 1.5), (0, -14, 3.4), 4.0, 3.2), 2.0)
    f.add(Ball((0, -15.4, 3.9), (3.4, 4.0, 3.3)), 1.0)
    f.add(Cone((0, 8, -0.5), (0, 17, -2.0), 3.6, 1.6), 2.0)
    s.solid("crow", f, n.material, (0.55, 1.5), turn, place)
    b = Field((-3, -28, -1), (3, -15, 7), 0.16)
    b.add(Cone((0, -17.6, 3.9), (0, -25.2, 2.6), 1.6, 0.25), 0.3)
    b.add(Cone((0, -17.2, 2.6), (0, -23.4, 1.2), 1.1, 0.2), 0.2)
    s.solid("beak", b, s.black_steel(1.1, (0.4, 0.4, 0.42)), (0.03, 1), turn, place)

    def feather(root, way, flat, long, wide):
        way = way / np.linalg.norm(way)
        side = np.cross(way, flat)
        side /= np.linalg.norm(side)
        up = np.cross(side, way)
        t = np.linspace(0, 1, 9)
        w = wide * np.interp(t, (0, 0.2, 0.75, 1), (0.35, 0.9, 1.0, 0.15))
        rows = np.stack([root + way * long * q + up * long * 0.06 * np.sin(np.pi * q) + side * x * ww for q, ww in zip(t, w, strict=True) for x in (-0.5, 0.0, 0.5)]).reshape(9, 3, 3)
        rows[:, 1] += up * wide * 0.10
        return rows
    for side in (-1, 1):
        shoulder = np.array((side * 4.0, -5.0, 2.5))
        elbow = shoulder + np.array((side * (4 + 11 * spread), 6 - 6 * spread, 5.5 * spread))
        wrist = elbow + np.array((side * (1 + 13 * spread), 3 - 9 * spread, 2.5 * spread))
        arm = spline(np.array((shoulder, elbow, wrist)), 20)
        c, fc, _ = tube_mesh(arm @ turn.T + place, np.linspace(2.5, 1.1, 20) * big, 10)
        kit.new_mesh("arm", c, fc).data.materials.append(n.material)
        for k in range(26):
            u = k / 25
            root = arm[int(u * 19)]
            back = np.array((side * (0.10 + 0.10 * u), 1.0, -0.12))
            out = np.array((side * 1.0, 0.18 - 0.55 * u, 0.15))
            way = back * (1 - spread * u**2.2) + out * spread * u**2.2 + rng.normal(0, 0.05, 3)
            long = np.interp(u, (0, 0.5, 0.85, 1), (13, 16, 24, 21)) * rng.uniform(0.88, 1.06)
            net = feather(root, way, np.array((0, 0, 1.0)), long, 3.7)
            g.sheet((net.reshape(-1, 3) @ turn.T + place).reshape(9, 3, 3), n.material, 0.12 * big)
            if k % 2 == 0:
                net = feather(root + (0, -0.6, 0.9), way, np.array((0, 0, 1.0)), long * 0.45, 3.4)
                g.sheet((net.reshape(-1, 3) @ turn.T + place).reshape(9, 3, 3), n.material, 0.12 * big)
    for k in range(7):
        net = feather(np.array((0, 13.0, -1.2)), np.array((0.10 * (k - 3), 1, -0.1)), np.array((0, 0, 1.0)), 16, 3.6)
        g.sheet((net.reshape(-1, 3) @ turn.T + place).reshape(9, 3, 3), n.material, 0.12 * big)


def carrion_crows():
    """A crow dives at us, wings wide; others circle behind it."""
    crow(_rotation((30, 14, 22)), (-3, -18, 0), 1.42, 1.0, 1)
    for k, (x, z, y, big, turn) in enumerate(((-31, 28, 80, 0.8, (20, 40, 110)), (30, 32, 90, 0.8, (15, -35, -100)), (36, -24, 80, 0.75, (10, -30, -40)), (-35, -27, 95, 0.75, (15, 35, 60)), (3, 45, 120, 0.75, (10, 12, 150)))):
        crow(_rotation(turn), (x, y, z), big, 0.9, 3 + k)
    g.light((0, 90, 20), 3e4, 24)
    g.light((-20, -80, 40), 9e3, 10)
    g.cold_lights((0, 0, 0), 75, 2.8)
    s.straight_view(92, (0, 0, 2))


def coffin_nail():
    """Long iron nails pin a broken coffin board fast."""
    rng = np.random.default_rng(6)
    wood = g.old_wood(1.7)
    turn = _rotation((0, -13, 0))
    f = Field((-21, -4, -44), (21, 4, 44), 0.35)
    for k, (x, wide, low, high) in enumerate(((-11.4, 6.3, -33, 37), (0.6, 5.2, -39, 40), (11.6, 5.4, -30, 33))):
        f.add(Box((x, 0.5 * (k % 2), (low + high) / 2), (wide, 1.35, (high - low) / 2), 0.4), 0.02)
        for _ in range(9):
            end = high if rng.random() < 0.5 else low
            f.cut(Ball((x + rng.uniform(-wide, wide), 0, end), (rng.uniform(0.6, 2.0), 4, rng.uniform(3, 11))), 0.15)
        for _ in range(4):
            f.cut(Ball((x + rng.uniform(-wide, wide), -1.6, rng.uniform(low, high)), (0.22, 0.9, rng.uniform(8, 18))), 0.1)
    s.solid("board", f, wood, (0.22, 1.6), turn, (0, 6, 0))
    for x, z, lean in ((-11, 19, (16, 12, 0)), (3, -2, (12, -10, 0)), (12, 16, (18, -14, 0)), (-7, -22, (14, 9, 0))):
        spot = turn @ np.array((x, 0, z)) + (0, 4.0, 0)
        out = np.array((np.sin(np.radians(lean[1])), -1.0, np.sin(np.radians(lean[0]))))
        out /= np.linalg.norm(out)
        s.solid("nail", g.nail(26, 1.65), g.rust(2.2), (0.08, 1.8), frame(out, (1, 0, 0.1)), spot + out * 15.5)
    # THE CRACKS the nails have made, and black earth that trickles out.
    at = np.stack((rng.normal(0, 9, 200), rng.uniform(-10, 0, 200), rng.uniform(-42, 10, 200)), 1)
    s.flakes(at, rng.uniform(0.15, 0.6, 200), g.earth(2.0), 3)
    g.light((-16, -30, 14), 5e3, 5)
    g.cold_lights((0, 0, 0), 75, 2.1)
    s.straight_view(86, (0, 0, 0), 8)


def none_spared():
    """Pale grave candles stand in a ring; a black bolt flies through one flame and blows it out."""
    rng = np.random.default_rng(4)
    n = kit.Nodes("wax")
    fine = n.noise(2.4, 5, 0.6)
    n.set(Base_Color=n.mix((0.23, 0.22, 0.19), (0.52, 0.50, 0.44), n.fit(fine, 0.35, 0.65)), Roughness=0.5, Specular_IOR_Level=0.4, Normal=n.bump(fine, 0.2))
    spots = []
    for k in range(12):
        a = 2 * np.pi * (k + 0.5) / 12
        x, y, tall = 50 * np.cos(a), 34 * np.sin(a), rng.uniform(13, 24)
        f = Field((-7, -7, -1), (7, 7, tall + 3), 0.3)
        f.add(Cone((0, 0, 0), (0, 0, tall), 3.6, 3.2), 0.2)
        f.add(Ball((0, 0, 0), (5.8, 5.6, 1.4)), 1.0)
        for _ in range(6):
            b, low = rng.uniform(0, 2 * np.pi), rng.uniform(0.2, 0.75) * tall
            f.add(Cone((3.3 * np.cos(b), 3.3 * np.sin(b), tall - 0.6), (3.6 * np.cos(b), 3.6 * np.sin(b), low), 0.6, 0.9), 0.5)
        f.cut(Ball((0, 0, tall + 0.6), (2.4, 2.4, 1.3)), 0.4)
        s.solid("candle", f, n.material, (0.08, 2), np.eye(3), (x, y, 0))
        spots.append((x, y, tall))
    out_ = min(range(12), key=lambda k: abs(spots[k][0] - 13) + 2 * (spots[k][1] + 34))
    for k, (x, y, tall) in enumerate(spots):
        if k == out_:
            t = np.linspace(0, 1, 40)
            wisp(np.stack((x - 22 * t + 3 * np.sin(6 * t), y + 0 * t, tall + 2 + 26 * t), 1), np.interp(t, (0, 0.4, 1), (0.4, 1.9, 0.3)), back=0.0, front=0.42)
            continue
        q = np.linspace(-1, 1, 9)
        s.fuel_tube(np.array((x, y, tall + 3.6)) + np.outer(q * 3.0, (0, 0, 1)), 1.35 * np.interp(q, (-1, -0.4, 1), (0.4, 1, 0.08)), line=1.1, back=0.75)
        g.light((x, y - 1, tall + 5), 1.5e3, 2)
    x, y, tall = spots[out_]
    way = np.array((-0.96, -0.24, 0.10))
    way /= np.linalg.norm(way)
    tip = np.array((x, y, tall + 3)) + way * 24
    put_bolt(tip, way)
    g.earth_floor((0, 0), (110, 85), step=0.8, rough=0.9)
    g.cold_lights((0, 0, 15), 95, 1.5)
    s.straight_view(128, (0, 0, 20), 24)


def put_bolt(tip, way, big=1.0):
    """A black iron bolt, 34 cm long, its point at `tip`."""
    way = np.asarray(way, float) / np.linalg.norm(way)
    f = Field((-4, -4, -36), (4, 4, 1), 0.16)
    f.add(Cone((0, 0, -33), (0, 0, -7), 0.75, 0.75), 0.1)
    for k in range(4):
        a = np.pi / 2 * k
        f.add(Box((np.cos(a) * 1.6, np.sin(a) * 1.6, -30), (1.3 if k % 2 == 0 else 0.18, 0.18 if k % 2 == 0 else 1.3, 3.0), 0.1), 0.1)
    f.add(Cone((0, 0, -9), (0, 0, -5.5), 0.8, 1.7), 0.2)
    f.add(Cone((0, 0, -5.5), (0, 0, 0), 1.7, 0.05), 0.2)
    turn = frame(way, (0.3, 0.8, 0.4)) * big
    s.solid("bolt", f, s.black_steel(2.0, (0.6, 0.6, 0.62)), (0.03, 1.2), turn, tip)


def parting_shot():
    """A bolt flies low over the floor; beneath it a jagged seam of rime runs along with it."""
    rng = np.random.default_rng(9)
    a, b = np.array((-60.0, 26)), np.array((52.0, -22))
    q = np.linspace(0, 1, 15)
    p = a + (b - a) * q[:, None] + np.outer(rng.normal(0, 3.2, 15) * (q < 0.98), (0.4, 0.9))
    branches = [(p, 4.4)]
    for i in range(2, 14):
        way = np.array((rng.uniform(0.2, 1.0), rng.choice((-1, 1)) * rng.uniform(0.6, 1.2)))
        branches.append((np.linspace(p[i], p[i] + way * rng.uniform(8, 19), 4) + rng.normal(0, 0.8, (4, 2)), 1.9))

    def on(x, y):
        out = 0 * x
        for line, w in branches:
            for k, (c, e) in enumerate(zip(line[:-1], line[1:], strict=True)):
                d = e - c
                t = np.clip(((x - c[0]) * d[0] + (y - c[1]) * d[1]) / (d @ d + 1e-9), 0, 1)
                out = np.maximum(out, np.clip(1.5 - np.hypot(x - c[0] - t * d[0], y - c[1] - t * d[1]) / (w * (1 - 0.6 * (k + t) / len(line))), 0, 1))
        return out
    g.earth_floor((0, 0), (100, 80), rime=on, extra=lambda x, y: 2.2 * on(x, y), step=0.5, rough=0.8)
    crystals(rng, on, (-62, -42), (60, 46), 230, 9)
    way = np.array((b[0] - a[0], b[1] - a[1], 0.0))
    way /= np.linalg.norm(way)
    tip = np.array((43.0, -18, 25))
    put_bolt(tip, way, 1.75)
    t = np.linspace(0, 1, 40)
    wisp(tip - way * (50 + 46 * t)[:, None], np.interp(t, (0, 1), (1.4, 0.1)), back=0.5, line=0.16)
    g.light((20, -24, 14), 4e3, 5)
    g.cold_lights((0, 0, 10), 95, 1.9)
    kit.camera((0, -170, 88), (-1, 2, 12), 34)


def effigy():
    """A dried corpse in the player's own armour climbs out of a grave, its arms open."""
    things, _ = person("roars", _rotation((0, 0, -8)), (0, 10, -88))
    rng = np.random.default_rng(5)
    # THE HEAD: a skull with dried skin under the hood, in place of the living face.
    for thing in things:
        thing.hide_render = thing.name.startswith(("face", "eyes", "mask"))
    skin = s.cloth((0.085, 0.070, 0.052), (0.29, 0.25, 0.19), 0.5)
    for thing in things:
        if thing.name.startswith("body"):
            g.painted(thing, skin)
    turn = _rotation((-16, 0, -8))
    g.skeleton({"jaw": 7}, turn, np.array((-2.0, 16.7, 59.0)) - turn @ np.array((0, -0.7, 162.6)), only=("skull", "jaw"), material=skin, eyes=2.2)
    neck = Field((-9, 8, 34), (7, 32, 62), 0.5)
    neck.add(Cone((-1, 23, 36), (-2, 19, 58), 4.6, 3.6), 0.2)
    s.solid("neck", neck, skin, (0.5, 3))
    g.earth_floor((0, 0), (130, 100), [(0, 8, 96, 60, 0, 60)], 0.9, 8, 2.0)
    b = rng.uniform(0, 2 * np.pi, 90)
    g.clods(rng, np.stack((rng.uniform(48, 70, 90) * np.cos(b), 8 + rng.uniform(31, 48, 90) * np.sin(b), rng.uniform(1, 9, 90)), 1), rng.uniform(1.2, 5.5, 90))
    g.light((0, 6, -10), 4e4, 14)
    g.light((-40, -70, 95), 2.2e4, 12)
    g.cold_lights((0, 0, 40), 115, 3.2)
    s.straight_view(134, (0, 0, 40), 10)


PICTURES = {k.__name__: k for k in (grim_reach, reaping_arc, pale_rider, pale_vault, soul_lance, grasping_dead, marrow_lance, bone_choir, wraithwalk, grave_mouth, soul_snare, hungering_soul, requiem, grave_return, restless_spirits,
                                    death_grip, soul_lash, last_toll, soul_herd, gallows_chain, carrion_crows, coffin_nail, none_spared, parting_shot, effigy)}
