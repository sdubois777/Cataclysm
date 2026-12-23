"""The Voidling as Blender meshes: skin, teeth and eyes with their materials, from what `voidling.py` describes."""

from __future__ import annotations

import blender_kit as kit
import numpy as np


def skin_material():
    n = kit.Nodes("voidling_skin")
    open_, flesh, vein, tip = (n.layer(k) for k in ("open", "flesh", "vein", "tip"))
    patches = n.fit(n.noise(9, 4, 0.55), 0.42, 0.66)
    fine = n.noise(1.6, 6, 0.65)
    black, bruise, pale = (0.010, 0.008, 0.014), (0.060, 0.034, 0.072), (0.20, 0.13, 0.19)
    colour = n.mix(black, bruise, patches)
    colour = n.mix(colour, pale, n.math("MULTIPLY", n.fit(open_, 0.86, 1.0), n.fit(fine, 0.46, 0.72, 0, 0.42)))
    colour = n.mix(colour, (0.17, 0.045, 0.10), n.math("MULTIPLY", tip, 0.6))
    colour = n.mix(colour, (0.23, 0.035, 0.075), flesh)
    colour = n.mix(colour, (0.004, 0.002, 0.006), n.fit(open_, 0.62, 0.18))
    lines = n.math("MULTIPLY", vein, n.fit(n.noise(14, 3), 0.44, 0.62))
    n.set(Base_Color=colour, Roughness=n.fit(fine, 0.3, 0.7, 0.20, 0.46), Specular_IOR_Level=0.6)
    n.set(Emission_Color=(0.36, 0.06, 1.0), Emission_Strength=n.math("MULTIPLY", lines, 1.1))
    bumps = n.bump(n.noise(1.3, 4, 0.55, (1, 1, 0.3)), 0.22)
    n.set(Normal=bumps)
    return n.material


def tooth_material():
    n = kit.Nodes("voidling_tooth")
    along = n.layer("tip")
    colour = n.mix((0.13, 0.055, 0.05), (0.62, 0.52, 0.38), n.fit(along, 0.05, 0.75))
    colour = n.mix(colour, (0.16, 0.10, 0.07), n.fit(n.noise(1.4, 4, 0.6, (1, 1, 0.3)), 0.52, 0.75, 0, 0.6))
    n.set(Base_Color=colour, Roughness=0.3)
    return n.material


def eye_material():
    n = kit.Nodes("voidling_eye")
    r, own = n.layer("tip"), n.layer("own")
    streaks = n.noise(0.35, 3)
    white = n.mix((0.34, 0.26, 0.22), (0.16, 0.10, 0.15), own)
    colour = n.mix(white, (0.10, 0.012, 0.03), n.fit(n.math("ADD", r, n.math("MULTIPLY", streaks, 0.35)), 0.62, 1.0))
    iris = n.mix((0.42, 0.16, 0.80), (0.05, 0.01, 0.12), n.fit(streaks, 0.35, 0.65))
    inside = n.fit(r, 0.56, 0.50)
    colour = n.mix(colour, iris, inside)
    colour = n.mix(colour, (0.001, 0.001, 0.001), n.fit(r, 0.27, 0.23))
    n.set(Base_Color=colour, Roughness=0.05, Emission_Color=(0.40, 0.10, 1.0))
    n.set(Emission_Strength=n.math("MULTIPLY", inside, n.fit(r, 0.24, 0.30, 0, 0.7)))
    return n.material


def ball_mesh(middle, look, radius, across=20, down=12):
    """An eyeball whose pole looks along `look`; `where` is 0 at the middle of the pupil and 1 at the edge of the front half."""
    look = np.asarray(look, float)
    side = np.cross(look, (0.31, 0.11, 0.94))
    side /= np.linalg.norm(side)
    up = np.cross(look, side)
    corners, where = [middle + look * radius], [0.0]
    for i in range(1, down):
        a = np.pi * i / down
        for k in range(across):
            b = 2 * np.pi * k / across
            corners.append(middle + radius * (np.cos(a) * look + np.sin(a) * (np.cos(b) * side + np.sin(b) * up)))
            where.append(min(a / (np.pi / 2), 1.0))
    corners.append(middle - look * radius)
    where.append(1.0)
    faces = [(0, 1 + k, 1 + (k + 1) % across) for k in range(across)]
    for i in range(down - 2):
        for k in range(across):
            m = (k + 1) % across
            a = 1 + i * across
            faces.append((a + k, a + across + k, a + across + m, a + m))
    last, a = len(corners) - 1, 1 + (down - 2) * across
    faces += [(last, a + (k + 1) % across, a + k) for k in range(across)]
    return np.array(corners), faces, np.array(where)


def tooth_mesh(foot, lean, long, thick, seed, sides=8, steps=6):
    """A tooth: a bent cone, thickest a little above its foot."""
    rng = np.random.default_rng(seed)
    lean = np.array(lean, float) / np.linalg.norm(lean)
    bend = np.cross(lean, (0.2, 0.9, 0.3)) * rng.uniform(-0.16, 0.16) + np.array((0, 0, 0.10))
    t = np.linspace(0, 1, steps)
    points = np.array(foot) - lean * long * 0.22 + (t * long * 1.22)[:, None] * lean + (t**2 * long)[:, None] * bend
    return kit.tube_mesh(points, thick * np.interp(t, (0, 0.25, 0.7, 1), (0.8, 1.0, 0.55, 0.06)), sides)


def many(name, parts, material):
    """Several small meshes as one."""
    corners, faces, where, first = [], [], [], 0
    for c, f, w in parts:
        corners.append(c)
        faces += [tuple(k + first for k in face) for face in f]
        where.append(w)
        first += len(c)
    thing = kit.new_mesh(name, np.vstack(corners), faces)
    kit.paint(thing, "tip", np.concatenate(where))
    thing.data.materials.append(material)
    return thing


def detailed(body):
    """Skin, tentacles, teeth and eyes, as fine as the pictures on the light body are made from."""
    f = body.f
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    open_ = f.shade(corners, away)
    flesh = np.zeros(len(corners))
    for shape in body.flesh:
        flesh = np.maximum(flesh, np.clip(-shape(corners) / 2.5 + 0.25, 0, 1))
    pull = corners * (1.0, 1.0, 0.2)
    sinew = kit.ridges(pull, 4.2, body.seed, 2)
    folds = kit.ridges(corners, 7.5, body.seed + 5)
    depth = 1.0 * (sinew - 0.6) + 0.5 * (folds - 0.6)
    corners = corners + away * (depth * (1 - 0.4 * flesh))[:, None]
    skin = kit.new_mesh("skin", corners, faces)
    kit.paint(skin, "open", np.clip(open_ - 0.35 * np.clip(0.55 - sinew, 0, 1), 0, 1))
    kit.paint(skin, "flesh", flesh)
    kit.paint(skin, "vein", np.clip((kit.ridges(corners * (1, 1, 0.6), 11, body.seed + 3, 2) - 0.90) / 0.08, 0, 1) * (1 - flesh))
    kit.paint(skin, "tip", np.zeros(len(corners)))
    material = skin_material()
    skin.data.materials.append(material)
    arms = many("tentacles", [kit.tube_mesh(p, r, 12) for p, r, _, _ in body.tubes], material)
    kit.paint(arms, "open", np.full(len(arms.data.vertices), 0.93))
    kit.paint(arms, "flesh", np.zeros(len(arms.data.vertices)))
    kit.paint(arms, "vein", np.zeros(len(arms.data.vertices)))
    teeth = many("teeth", [tooth_mesh(a, n, long, thick, s) for a, n, long, thick, _, s in body.teeth], tooth_material())
    eyes = many("eyes", [ball_mesh(a, n, r) for a, n, r, _ in body.eyes], eye_material())
    each = len(eyes.data.vertices) // max(len(body.eyes), 1)
    kit.paint(eyes, "own", np.repeat(np.random.default_rng(body.seed).random(len(body.eyes)), each))
    return [skin, arms, teeth, eyes]
