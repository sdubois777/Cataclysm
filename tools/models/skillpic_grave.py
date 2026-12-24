"""What the pictures of Death's skills are put together from: old bone, rusted iron, grey linen, black earth, dirty frost, graves, faces.

Dry and dull. The light is pale ice blue and small: an edge, an eye socket, a soul. No fire, no slime, no sparks, no red.
"""

from __future__ import annotations

import numpy as np
import skillpic_dead as dead
import skillpic_scenes as s
from field import Ball, Cone, Field, Tube, _rotation, noise, ridges, spline, tube_mesh
from skillpic_shapes import Box, Drum

bpy, kit = s.bpy, s.kit
PALE = (0.34, 0.66, 1.0)
DUST = (0.24, 0.235, 0.225)


# stuffs ---------------------------------------------------------------------------------------------------------------------------------------


def old_bone(bright=1.0):
    n = kit.Nodes("old_bone")
    fine, wide = n.noise(0.7, 7, 0.7), n.noise(7, 5, 0.62)
    c = n.mix([k * bright for k in (0.175, 0.150, 0.105)], [k * bright for k in (0.46, 0.415, 0.315)], n.fit(wide, 0.34, 0.62))
    c = n.mix(c, (0.055, 0.045, 0.032), n.fit(n.noise(3.2, 7, 0.72), 0.55, 0.70, 0, 0.85))
    c = n.mix(c, [k * bright for k in (0.60, 0.555, 0.445)], n.math("MULTIPLY", s.worn_edge(n), 0.6))
    n.set(Base_Color=c, Roughness=n.fit(fine, 0.3, 0.7, 0.55, 0.8), Specular_IOR_Level=0.3, Normal=n.bump(n.math("ADD", fine, n.math("MULTIPLY", n.noise(2.4, 5, 0.6), 1.4)), 0.10))
    return n.material


def rust(bright=1.0):
    n = kit.Nodes("rust")
    fine, wide = n.noise(0.6, 7, 0.75), n.noise(4.5, 6, 0.65)
    c = n.mix([k * bright for k in (0.040, 0.034, 0.030)], [k * bright for k in (0.135, 0.078, 0.046)], n.fit(wide, 0.42, 0.62))
    c = n.mix(c, [k * bright for k in (0.24, 0.215, 0.195)], n.math("MULTIPLY", s.worn_edge(n, 0.52, 0.62), n.fit(fine, 0.4, 0.6, 0, 0.9)))
    n.set(Base_Color=c, Metallic=0.45, Roughness=n.fit(fine, 0.3, 0.7, 0.50, 0.80), Normal=n.bump(n.math("ADD", fine, n.math("MULTIPLY", wide, 1.6)), 0.14))
    return n.material


def dull_steel(pale=0.0):
    """A blade of the dead: dark, worn; `pale` is the cold light of its edge."""
    material = s.black_steel(1.5, (0.60, 0.61, 0.62))
    if pale:
        n = kit.Nodes("dull_steel")
        fine, wide = n.noise(0.5, 6, 0.65), n.noise(4, 5, 0.6)
        c = n.mix((0.060, 0.058, 0.058), (0.21, 0.205, 0.20), n.fit(wide, 0.35, 0.65))
        c = n.mix(c, (0.70, 0.72, 0.75), n.math("MULTIPLY", s.worn_edge(n), 0.8))
        n.set(Base_Color=c, Metallic=0.85, Roughness=n.fit(fine, 0.3, 0.7, 0.32, 0.55), Normal=n.bump(fine, 0.07), Emission_Color=PALE, Emission_Strength=n.math("MULTIPLY", n.layer("glow"), pale))
        material = n.material
    return material


def linen(dark=1.0):
    return s.cloth([k * dark for k in (0.150, 0.146, 0.136)], [k * dark for k in (0.34, 0.33, 0.31)], 0.30)


def black_cloth():
    return s.cloth((0.016, 0.016, 0.019), (0.085, 0.087, 0.095), 0.35)


def earth(pale=1.0):
    n = kit.Nodes("earth")
    fine, wide = n.noise(1.6, 8, 0.75), n.noise(11, 5, 0.6)
    c = n.mix([k * pale for k in (0.012, 0.010, 0.009)], [k * pale for k in (0.060, 0.050, 0.042)], n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.5), n.math("MULTIPLY", fine, 0.5)), 0.36, 0.64))
    c = n.mix(c, (0.19, 0.178, 0.16), n.fit(n.noise(0.9, 5, 0.8), 0.66, 0.74, 0, 0.8))
    n.set(Base_Color=n.mix(c, (0.40, 0.45, 0.49), n.layer("rime")), Roughness=0.95, Specular_IOR_Level=0.2, Normal=n.bump(n.math("ADD", fine, n.cells(1.4)), 0.5))
    return n.material


def grave_stone(bright=1.0):
    n = kit.Nodes("grave_stone")
    fine, wide = n.noise(0.9, 7, 0.72), n.noise(14, 5, 0.6)
    c = n.mix([k * bright for k in (0.085, 0.085, 0.082)], [k * bright for k in (0.24, 0.237, 0.225)], n.fit(wide, 0.34, 0.66))
    c = n.mix(c, (0.040, 0.042, 0.034), n.fit(n.noise(5, 6, 0.7), 0.54, 0.66, 0, 0.8))
    c = n.mix(c, [k * bright for k in (0.38, 0.375, 0.36)], n.math("MULTIPLY", s.worn_edge(n), 0.7))
    n.set(Base_Color=c, Roughness=0.88, Specular_IOR_Level=0.3, Normal=n.bump(n.math("ADD", fine, n.math("MULTIPLY", wide, 0.8)), 0.22))
    return n.material


def frost():
    n = kit.Nodes("frost")
    fine, wide = n.noise(0.6, 7, 0.75), n.noise(6, 5, 0.6)
    c = n.mix((0.20, 0.24, 0.27), (0.66, 0.72, 0.76), n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.5), n.math("MULTIPLY", fine, 0.5)), 0.38, 0.62))
    n.set(Base_Color=c, Roughness=0.42, Specular_IOR_Level=0.6, Normal=n.bump(fine, 0.12), Emission_Color=PALE, Emission_Strength=0.05)
    return n.material


def ghostly(strength=0.8, dark=(0.05, 0.075, 0.095), light=(0.42, 0.52, 0.58)):
    """The stuff of a soul: pale and dull, brighter where its surface turns away from us."""
    n = kit.Nodes("ghostly")
    turned = n.tree.nodes.new("ShaderNodeLayerWeight")
    turned.inputs["Blend"].default_value = 0.35
    wide = n.noise(5, 5, 0.65)
    c = n.mix(dark, light, n.fit(wide, 0.32, 0.66))
    lit = n.fit(turned.outputs["Facing"], 0.25, 0.95, 0.10, 1.0)
    # A FACE says with "hollow" where its sockets and its mouth are: without that they are as pale as the rest.
    c = n.mix(c, (0.004, 0.006, 0.008), n.layer("hollow"))
    lit = n.math("MULTIPLY", lit, n.math("SUBTRACT", 1.0, n.layer("hollow")))
    n.set(Base_Color=c, Roughness=0.8, Specular_IOR_Level=0.1, Normal=n.bump(n.noise(1.4, 5, 0.6), 0.10), Emission_Color=(0.30, 0.52, 0.72), Emission_Strength=n.math("MULTIPLY", lit, strength))
    return n.material


def rope_stuff():
    return s.cloth((0.115, 0.108, 0.095), (0.30, 0.285, 0.25), 0.25)


# bodies ---------------------------------------------------------------------------------------------------------------------------------------


def skeleton(pose=None, turn=None, place=(0, 0, 0), big=1.0, *, only=None, without=None, material=None, eyes=0.0):
    """The bare skeleton; it gives {joint: (place, turn)} as it now stands in the picture. `eyes` is the cold light in its sockets."""
    turn = np.eye(3) if turn is None else np.asarray(turn, float)
    corners, faces, joints = dead.bones(pose or {}, only, without)
    thing = kit.new_mesh("bones", corners * big @ turn.T + place, faces)
    more = thing.modifiers.new("rounder", "SUBSURF")
    more.levels = more.render_levels = 1
    thing.data.materials.append(material or old_bone())
    now = {k: (turn @ p * big + place, turn @ q) for k, (p, q) in joints.items()}
    if eyes:
        for side in (-1, 1):
            middle, way = now["head"]
            spot = middle + way @ np.array((side * 3.2, -5.6, 5.4)) * big
            c, f, _ = tube_mesh(spot + np.linspace(-1, 1, 7)[:, None] * (0, 0, 0.75 * big), 0.8 * big * np.sqrt(np.clip(1 - np.linspace(-1, 1, 7) ** 2, 0.02, 1)), 12)
            kit.new_mesh("eye", c, f).data.materials.append(s.light_itself(PALE, eyes))
            light(spot + way @ np.array((0, -2.2 * big, 0)), 260 * big**2 * eyes, 0.6 * big)
    return now


def light(place, watts, size=4, colour=PALE):
    s.glow_at(place, watts, size, colour)


def painted(thing, material):
    thing.data.materials.clear()
    thing.data.materials.append(material)
    return thing


def dark_enemy(pose, turn=None, place=(0, 0, 0), big=1.0, bright=1.0):
    """Our own Imp only as a dark body: whom Death strikes may be anyone."""
    things = s.put_body("imp_" + pose, (np.eye(3) if turn is None else turn) * big, place)
    for k in things:
        painted(k, s.charred(5, 0, 0.05, [k * bright for k in (0.028, 0.027, 0.028)], [k * bright for k in (0.15, 0.148, 0.15)]))
    return things


# cloth, rope, chain ---------------------------------------------------------------------------------------------------------------------------


def sheet(points, material, thick=0.35, torn=0.0, seed=0):
    """A cloth through a net of places (rows, columns, 3); `torn` takes ragged pieces out of its last rows."""
    points = np.asarray(points, float)
    rows, cols = points.shape[:2]
    k = np.arange(rows * cols).reshape(rows, cols)
    faces = np.stack((k[:-1, :-1], k[:-1, 1:], k[1:, 1:], k[1:, :-1]), -1).reshape(-1, 4)
    if torn:
        flat = points.reshape(-1, 3)
        middle = flat[faces].mean(1)
        down = np.repeat(np.linspace(0, 1, rows - 1), cols - 1)
        size = np.linalg.norm(points[0, 0] - points[0, -1]) + 1e-6
        rag = noise(np.stack((np.tile(np.linspace(0, 1, cols - 1), rows - 1) * 9, down * 2.2, 0 * down), 1), 0.55, seed) * 0.5 + noise(middle, size / 14 + 1, seed + 1) * 0.35
        faces = faces[down < 1.0 - torn * np.clip(0.5 + rag, 0, 1)]
    thing = kit.new_mesh("sheet", points.reshape(-1, 3), faces.tolist())
    give = thing.modifiers.new("thick", "SOLIDIFY")
    give.thickness = thick
    soft = thing.modifiers.new("soft", "SUBSURF")
    soft.levels = soft.render_levels = 1
    thing.data.materials.append(material)
    return thing


def strip(top, bottom, wide, rng, material, sway=2.0, rows=26, cols=9, torn=0.45):
    """One torn strip that hangs from `top` to `bottom`."""
    top, bottom = np.asarray(top, float), np.asarray(bottom, float)
    t = np.linspace(0, 1, rows)[:, None, None]
    u = np.linspace(-0.5, 0.5, cols)[None, :, None]
    way = bottom - top
    side = np.cross(way, (rng.normal(0, 0.3), 1.0, 0))
    side /= np.linalg.norm(side)
    out = np.cross(side, way / np.linalg.norm(way))
    phase = rng.uniform(0, 6)
    p = top + way * t + side * u * wide * (1 - 0.25 * t) + out * (np.sin(u * 7 + phase + 3 * t) * wide * 0.12) + (side * np.sin(5 * t + phase) + out * np.cos(4 * t + phase)) * sway * t
    return sheet(p, material, 0.3, torn, int(rng.integers(1000)))


def rope(points, thick, material=None):
    """Three strands laid round each other along a line."""
    points = np.asarray(points, float)
    gone = np.r_[0, np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))]
    many = max(20, int(gone[-1] / thick * 2.2))
    q = np.linspace(0, gone[-1], many)
    p = np.stack([np.interp(q, gone, points[:, i]) for i in range(3)], 1)
    way = np.gradient(p, axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True) + 1e-9
    one = np.cross(way, (0.15, 0.95, 0.28))
    one /= np.linalg.norm(one, axis=1, keepdims=True) + 1e-9
    two = np.cross(way, one)
    material = material or rope_stuff()
    for k in range(3):
        a = (q / (thick * 5.2) + k / 3) * 2 * np.pi
        c, f, _ = tube_mesh(p + thick * 0.56 * (np.cos(a)[:, None] * one + np.sin(a)[:, None] * two), np.full(many, thick * 0.60), 9)
        kit.new_mesh("rope", c, f).data.materials.append(material)


# stone, wood, iron ----------------------------------------------------------------------------------------------------------------------------


def gravestone(wide=34, tall=52, thick=8, seed=1):
    """A weathered head stone with a round top; it stands on the floor at the origin."""
    rng = np.random.default_rng(seed)
    f = Field((-wide / 2 - 3, -thick, -16), (wide / 2 + 3, thick, tall + 4), 0.6)
    f.add(Box((0, 0, (tall - wide / 2 - 14) / 2), (wide / 2, thick / 2, (tall - wide / 2 + 14) / 2), 1.2), 0.1)
    f.add(Drum((0, -thick / 2 + 0.3, tall - wide / 2), (0, thick / 2 - 0.3, tall - wide / 2), wide / 2 - 0.3, wide / 2 - 0.3), 1.0)
    f.cut(Box((0, -thick / 2 - 0.2, tall * 0.46), (wide / 2 - 4.5, 1.0, tall * 0.34), 0.8), 0.4)
    f.add(Box((0, -thick / 2 + 0.6, tall * 0.60), (1.5, 1.0, 8.5), 0.4), 0.2)
    f.add(Box((0, -thick / 2 + 0.6, tall * 0.65), (5.5, 1.0, 1.5), 0.4), 0.2)
    for _ in range(9):
        a = rng.uniform(-0.3, np.pi + 0.3)
        f.cut(Ball((np.cos(a) * wide / 2, rng.uniform(-thick / 2, thick / 2), tall - wide / 2 + np.sin(a) * wide / 2 if a > 0 else rng.uniform(5, tall / 2)), rng.uniform(1, 3.4, 3)), 0.6)
    return f


def bell():
    """A cracked iron bell, 60 cm tall, its mouth down, its crown at the origin."""
    f = Field((-31, -31, -62), (31, 31, 10), 0.55)
    line = spline(((9, -2), (14, -6), (16.5, -18), (18.5, -34), (22.5, -48), (28, -58)), 30)
    for (r, z), (r2, z2) in zip(line[:-1], line[1:], strict=True):
        f.add(Drum((0, 0, z), (0, 0, z2), r, r2), 0.6)
    for (r, z), (r2, z2) in zip(line[4:-1], line[5:], strict=True):
        f.cut(Drum((0, 0, z - 0.6), (0, 0, z2 - 1.4), r - 2.6, r2 - 2.6), 0.3)
    for z, r in ((-8.5, 14.8), (-41, 20.8), (-44.5, 21.8), (-55, 26.8)):
        a = np.linspace(0, 2 * np.pi, 60)
        f.add(Tube(np.stack((r * np.cos(a), r * np.sin(a), z + 0 * a), 1), 1.0), 0.6)
    a = np.linspace(0, np.pi, 20)
    f.add(Tube(np.stack((5 * np.cos(a), 0 * a, -2 + 8 * np.sin(a)), 1), 1.9), 0.8)
    # THE CRACK, from the lip upward, seen from the front.
    p = np.array(((3, -27, -61), (5, -25, -52), (0, -22, -44), (4, -20, -36), (1, -19, -28)), float)
    for a_, b_ in zip(p[:-1], p[1:], strict=True):
        f.cut(Cone(a_, b_, 1.5, 1.1), 0.2)
    return f


def clapper():
    f = Field((-7, -7, -66), (7, 7, -12), 0.4)
    f.add(Cone((0, 0, -14), (0, 0, -55), 1.3, 1.6), 0.2)
    f.add(Ball((0, 0, -58), (5.2, 5.2, 6.0)), 1.0)
    return f


def nail(long=30.0, thick=1.3):
    """A forged iron nail with four sides; its head is at the origin and its point goes down -z."""
    f = Field((-3.4 * thick, -3.4 * thick, -long - 1), (3.4 * thick, 3.4 * thick, 2.4 * thick), thick * 0.13)
    for k in range(8):
        w = np.interp(k / 8, (0, 0.6, 1), (1.0, 0.8, 0.15)) * thick * 0.75
        f.add(Box((0, 0, -long * (k + 0.5) / 8), (w, w, long / 15), thick * 0.12), thick * 0.4)
    f.add(Box((0, 0, 0.3 * thick), (2.3 * thick, 2.1 * thick, 0.55 * thick), 0.35 * thick), 0.1)
    f.add(Ball((0, 0, 0.8 * thick), (1.9 * thick, 1.7 * thick, 0.8 * thick)), 0.3 * thick)
    return f


def hook(big=1.0):
    """A hook of old bone, 60 cm tall: its eye above, its point turned up on the right."""
    f = Field((-26 * big, -7 * big, -36 * big), (24 * big, 7 * big, 36 * big), 0.42 * big)
    p = spline(np.array(((0, 0, 28), (1, 0, 12), (-2, 0, -6), (-1, 0, -21), (8, 0, -29), (17, 0, -22), (18, 0, -9.0))) * big, 60)
    t = np.linspace(0, 1, 60)
    f.add(Tube(p, np.interp(t, (0, 0.1, 0.45, 0.8, 1), (3.4, 2.7, 3.7, 2.6, 0.12)) * big + 0.25 * big * np.sin(t * 50) * np.sin(t * 17)), 0.3 * big)
    a = np.linspace(0, 2 * np.pi, 24)
    f.add(Tube(np.stack((4.2 * np.cos(a), 0 * a, 31 + 3.6 * np.sin(a)), 1) * big, 1.5 * big), 0.8 * big)
    return f


def vertebra(big=1.0):
    """One vertebra; the backbone goes along z, its spine points to +y."""
    f = Field((-7 * big, -4 * big, -3.4 * big), (7 * big, 9 * big, 3.4 * big), 0.26 * big)
    f.add(Cone((0, 0, -2 * big), (0, 0, 2 * big), 2.7 * big, 2.7 * big), 0.5 * big)
    f.cut(Ball((0, 3.4 * big, 0), (1.2 * big, 1.1 * big, 5 * big)), 0.2 * big)
    f.add(Cone((0, 4.6 * big, 0.2 * big), (0, 8.2 * big, -1.6 * big), 1.0 * big, 0.6 * big), 0.8 * big)
    for side in (-1, 1):
        f.add(Cone((side * 1.6 * big, 2.6 * big, 0), (side * 6.0 * big, 4.2 * big, 0.6 * big), 1.05 * big, 0.6 * big), 0.8 * big)
        f.add(Ball((side * 2.3 * big, 3.6 * big, 1.8 * big), 0.95 * big), 0.5 * big)
    return f


def coffin(long=95, wide=34, deep=22, closed=False):
    """The boards of a narrow coffin, its head end up at +z: closed walls, a floor at +y and, if `closed`, a lid with a little overhang at -y."""
    f = Field((-wide / 2 - 2, -deep / 2 - 2, -long / 2 - 2), (wide / 2 + 2, deep / 2 + 2, long / 2 + 2), 0.7)
    outline = [(-0.32, -0.5), (0.32, -0.5), (0.5, 0.24), (0.30, 0.5), (-0.30, 0.5), (-0.5, 0.24)]
    for (a, b), (c, d) in zip(outline, outline[1:] + outline[:1], strict=True):
        p, q = np.array((a * wide, 0, b * long)), np.array((c * wide, 0, d * long))
        # CLOSE TOGETHER, or the walls are a row of rods with gaps between them.
        for y in np.linspace(-deep / 2 + 1.5, deep / 2 - 1.5, max(5, int(deep / 1.7))):
            f.add(Cone(p + (0, y, 0), q + (0, y, 0), 1.6, 1.6), 0.8)
    for y, over in ((deep / 2 - 1.5, 0.0),) + (((-deep / 2, 1.2),) if closed else ()):
        for z in np.arange(-0.5 * long, 0.5 * long + 0.1, 1.7):
            half = np.interp(z / long, (-0.5, 0.24, 0.5), (0.32, 0.5, 0.30)) * wide + over
            f.add(Cone((-half, y, z), (half, y, z), 1.5, 1.5), 0.8)
    return f


def old_wood(bright=1.0, tint=(1, 1, 1), grain=1.0):
    """Grey rotten boards; `tint` makes them browner, and `grain` draws their marks out along z, that many times as long."""
    bright = np.multiply(bright, tint)
    n = kit.Nodes("old_wood")
    fine, wide = n.noise(0.8, 7, 0.72, (1, 1, 1 / grain)), n.noise(6, 5, 0.6, (1, 1, 1 / grain))
    c = n.mix((0.030, 0.026, 0.022) * bright, (0.135, 0.120, 0.100) * bright, n.fit(n.math("ADD", n.math("MULTIPLY", wide, 0.5), n.math("MULTIPLY", fine, 0.5)), 0.36, 0.64))
    c = n.mix(c, (0.27, 0.25, 0.22) * bright, n.math("MULTIPLY", s.worn_edge(n), 0.7))
    n.set(Base_Color=c, Roughness=0.9, Specular_IOR_Level=0.2, Normal=n.bump(n.math("ADD", fine, wide), 0.3))
    return n.material


def boards(outline_low, outline_high, count, rng, thick=1.6, gap=0.6):
    """Boards side by side in x from `outline_low` to `outline_high` (functions of x), each with broken ends; the front looks to -y."""
    out = []
    for k in range(count):
        x0, x1 = -0.5 + k / count, -0.5 + (k + 1) / count
        out.append((x0, x1, outline_low((x0 + x1) / 2) + rng.uniform(-1, 1), outline_high((x0 + x1) / 2) + rng.uniform(-1, 1), thick, gap))
    return out


# faces ----------------------------------------------------------------------------------------------------------------------------------------


def soul_face(scream=1.0, brow=True):
    """A starved face, 26 cm tall, that looks to -y: deep sockets, sunken cheeks, the mouth open as far as `scream` says."""
    low = -8.5 - 6.5 * scream
    f = Field((-11, -13, low - 6), (11, 12, 15), 0.22)
    f.add(Ball((0, 1.5, 4.5), (7.4, 9.0, 8.6)), 0.1)
    f.add(Ball((0, -3.4, 0.5), (6.0, 6.0, 7.5)), 2.0)
    f.add(Cone((0, -4.2, -3), (0, -4.6, low), 4.3, 2.3), 2.2)
    for side in (-1, 1):
        f.add(Ball((side * 4.8, -5.2, -0.6), (2.0, 2.2, 1.3), (0, side * 18, side * 25)), 1.2)
        if brow:
            f.add(Ball((side * 3.2, -8.2, 5.0), (2.9, 1.3, 0.95), (0, side * 16, 0)), 1.0)
        else:
            f.add(Ball((side * 3.0, -5.6, 5.2), (3.2, 2.2, 1.6), (0, side * 16, 0)), 2.6)
        f.cut(Ball((side * 3.0, -9.6, 2.1), (2.25, 3.5, 2.1), (0, side * 14, 0)), 0.7)
        f.cut(Ball((side * 6.0, -6.0, -5.0), (1.9, 3.6, 3.4), (0, side * 14, 0)), 1.4)
        f.cut(Ball((side * 7.9, -2.0, 6.0), (1.5, 3.4, 3.0)), 1.6)
    f.add(Cone((0, -8.8, 3.4), (0, -11.0, -1.0), 0.75, 1.1), 0.8)
    for side in (-1, 1):
        f.cut(Ball((side * 0.7, -11.6, -1.9), (0.45, 0.9, 0.5)), 0.2)
    f.cut(Ball((0, -9.4, -5.2 - 3.4 * scream), (2.0 + 0.7 * scream, 5.4, 1.0 + 3.7 * scream)), 0.7)
    return f


def put_face(turn, place, big=1.0, scream=1.0, material=None, tail=0.0, rng=None, brow=True):
    """A face with a torn cloth behind it that streams along its own +y; `tail` is the cloth's length. Without `brow` nothing stands out over its eyes."""
    turn = np.asarray(turn, float)
    stuff = material or ghostly()
    def hollow(c):
        holes = [((side * 3.0, -9.6, 2.1), (2.25, 3.5, 2.1)) for side in (-1, 1)] + [((0, -9.4, -5.2 - 3.4 * scream), (2.0 + 0.7 * scream, 5.4, 1.0 + 3.7 * scream))]
        return {"hollow": np.clip((1.25 - np.min([np.linalg.norm((c - at) / size, axis=1) for at, size in holes], axis=0)) / 0.22, 0, 1)}
    s.solid("face", soul_face(scream, brow), stuff, (0.18, 2.2), turn * big, place, hollow)
    if tail:
        rng = rng or np.random.default_rng(1)
        for k in range(9):
            a = 2 * np.pi * k / 9 + rng.uniform(-0.2, 0.2)
            top = np.array((6.4 * np.cos(a), 5.5, 4 + 7.4 * np.sin(a)))
            end = np.array((5 * np.cos(a) + rng.normal(0, 2.4), 5 + tail * rng.uniform(0.6, 1.1), 4 + 6 * np.sin(a) + rng.normal(0, 2.4)))
            strip(turn @ top * big + place, turn @ end * big + place, 6.4 * big, rng, stuff, 1.8 * big, torn=0.7)


# the floor ------------------------------------------------------------------------------------------------------------------------------------


def earth_floor(middle, half, holes=(), step=0.7, seed=3, rough=1.6, heaps=(), rime=None, fade=0.70, extra=None):
    """Black earth. A hole is (x, y, long, wide, turn in degrees, depth): straight walls, a torn edge. A heap is (x, y, reach, height)."""
    x, y = s.grid((middle[0] - half[0], middle[1] - half[1]), (middle[0] + half[0], middle[1] + half[1]), step)
    at = np.stack((x, y, 0 * x), -1)
    z = rough * (1.8 * ridges(at, 15, seed) + 0.8 * noise(at, 4.5, seed + 1) + 0.5 * noise(at, 2.0, seed + 2))
    for hx, hy, reach, high in heaps:
        r = np.hypot(x - hx, y - hy) / reach
        z += high * np.exp(-2.2 * r**2) * (1 + 0.35 * noise(at, 6, seed + 5))
    inside = 0 * x
    for hx, hy, long, wide, turn, deep in holes:
        a = np.radians(turn)
        u, v = (x - hx) * np.cos(a) + (y - hy) * np.sin(a), -(x - hx) * np.sin(a) + (y - hy) * np.cos(a)
        torn = 1.6 * noise(at, 7, seed + 7) + 0.8 * noise(at, 2.6, seed + 8)
        d = np.maximum(np.abs(u) - long / 2, np.abs(v) - wide / 2) + torn
        z += 3.4 * np.exp(-(((d - 5) / 4) ** 2)) * (1 + 0.5 * noise(at, 5, seed + 9))
        into = np.clip(-d / 3.2, 0, 1)
        z = z * (1 - into) - deep * into
        inside = np.maximum(inside, into)
    if extra:
        z = z + extra(x, y)
    far = np.hypot((x - middle[0]) / half[0], (y - middle[1]) / half[1])
    white = np.clip(rime(x, y), 0, 1) if rime else 0 * x
    return s.ground(x, y, z, earth(), rime=white, fuel_back=0 * x, fuel_front=0 * x, gone=np.clip((far - fade) / (0.98 - fade), 0, 1))


def clods(rng, places, sizes, material=None):
    """Lumps of earth."""
    material = material or earth(1.3)
    for spot, size in zip(places, sizes, strict=True):
        corners, faces = s.rock(rng, size, rng.uniform(0.7, 1.2, 3), 0.9)
        kit.new_mesh("clod", corners @ _rotation(rng.uniform(0, 360, 3)).T + spot, faces, smooth=False).data.materials.append(material)


def cold_lights(at, far, key=1.0):
    s.lights(at, far, 0.35, cold=True, key=key)


