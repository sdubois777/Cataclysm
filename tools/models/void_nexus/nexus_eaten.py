"""What the Void Nexus has eaten: a hand and a face that press outward through thin skin with light behind it, and an imp's skull."""
import numpy as np
import blender_kit as kit
from field import Ball, Field, Tube, noise, ridges, spline
from nexus_eye import soft


def hand():
    parts = [Ball((0, 2, 3.2), (5.6, 6.4, 2.6), (0, 0, 6)), Tube(((-1, -3, 3.2), (-3, -13, 2.6), (-7, -26, 0.5)), (3.3, 2.9, 3.6))]
    for a, base, long, lift in ((0.34, 4.4, 11.5, 3.6), (0.10, 1.6, 13.0, 4.2), (-0.12, -1.5, 12.2, 4.4), (-0.42, -4.2, 9.6, 3.6)):
        go = np.array((np.sin(a), np.cos(a), 0))
        b = np.array((base, 6.6, 3.4))
        parts.append(Tube(spline((b, b + go * long * 0.42 + (0, 0, lift * 0.55), b + go * long * 0.75 + (0, 0, lift * 0.50), b + go * long + (0, 0, lift * 0.15)), 10), np.linspace(1.55, 1.05, 10)))
        parts.append(Ball(b + (0, 0, 0.7), 1.8))
    parts.append(Tube(spline(((4.6, -1, 3.0), (8.6, 2.5, 5.2), (10.4, 7.2, 4.6)), 8), np.linspace(1.9, 1.15, 8)))
    return parts, []


def face():
    parts = [Ball((0, 3, 0.5), (9.6, 12.5, 8.5)), Ball((0, -9.5, 1.5), (6.2, 5.6, 5.6)), Tube(spline(((-7, 4.6, 6.6), (-3.4, 5.9, 8.9), (0, 5.0, 8.9), (3.4, 6.1, 8.9), (7, 4.2, 6.6)), 12), 1.45),
             Tube(((0, 4.6, 8.8), (0.2, 0.4, 11.4), (0.2, -0.6, 10.4)), (1.1, 1.6, 1.3)), Ball((-5.6, -0.6, 6.0), (2.6, 1.9, 2.2)), Ball((5.6, -0.8, 6.0), (2.6, 1.9, 2.2)),
             Tube(spline(((-4.0, -5.4, 7.4), (0, -3.6, 9.2), (4.0, -5.6, 7.4)), 9), 0.9), Tube(spline(((-4.4, -12.0, 6.0), (0, -17.0, 6.6), (4.4, -12.2, 6.0)), 9), 1.25), Ball((0, -14.5, 1.5), (5.6, 5.0, 5.0))]
    hollows = [(Ball((-3.7, 2.2, 9.0), (2.7, 2.0, 2.8)), 1.6), (Ball((3.7, 2.0, 9.0), (2.8, 2.2, 3.0)), 1.6), (Ball((0.2, -9.4, 9.0), (4.3, 6.6, 9.5)), 1.4)]
    return parts, hollows


def blister(kind, seed=0, web=False, step=0.36, wide=(21, 25)):
    """The skin over it: a stretched sheet with a torn, thick edge that goes over into the hide."""
    f = Field((-46, -52, -20 if web else -14), (46, 52, 22), step, far=12)
    sheet = Ball((0, 0, -3.5), (*wide, 6.5))
    f.add(sheet, 1)
    parts, hollows = {"hand": hand, "face": face}[kind]()
    for part in parts:
        f.add(part, 3.4)
    for hole, edge in hollows:
        f.cut(hole, edge)
    rng = np.random.default_rng(seed)
    # FOLDS pulled taut from what pushes outward to the edge.
    points = ((-4.5, 18, 4), (0, 20, 5), (4, 19, 5), (8, 16, 4.6), (11, 7, 4)) if kind == "hand" else ((-9, 6, 4), (9, 6, 4), (0, 15, 4), (-6, -12, 4), (6, -13, 4), (0, -15, 5))
    for p in points:
        for _ in range(2):
            a = np.arctan2(p[1], p[0]) + rng.uniform(-0.45, 0.45)
            end = np.array((wide[0] * np.cos(a), wide[1] * np.sin(a), -3.0))
            f.add(Tube(spline((p, (np.array(p) + end) / 2 - (0, 0, 0.8), end), 9), np.linspace(0.75, 0.55, 9)), 1.6)
    a = np.linspace(0, 2 * np.pi, 70)
    ragged = 1 + 0.10 * noise(np.stack((np.cos(a) * 2.4, np.sin(a) * 2.4, a * 0 + seed), -1), 1.0, seed) + 0.05 * noise(np.stack((np.cos(a) * 7, np.sin(a) * 7, a * 0), -1), 1.0, seed + 1)
    rim = np.stack((wide[0] * ragged * np.cos(a), wide[1] * ragged * np.sin(a), a * 0 - 2.6), -1)
    f.add(Tube(rim, 2.6 * (1 + 0.6 * noise(np.stack((np.cos(a) * 4, np.sin(a) * 4, a * 0 + 5), -1), 1.0, seed + 2))), 2.4)
    for k in range(9):
        b = 2 * np.pi * (k + rng.uniform(-0.3, 0.3)) / 9
        way = np.array((np.cos(b), np.sin(b), 0))
        f.add(Tube(spline((way * wide[0] * 1.02 - (0, 0, 2.5), way * wide[0] * 1.24 - (0, 0, 4.2), way * wide[0] * (2.0 if web else 1.48) - (0, 0, 14 if web else 9)), 7), np.linspace(3.2, 1.2 if web else 1.8, 7)), 5)
    if not web:
        f.add(Ball((0, 0, -13), (wide[0] * 1.28, wide[1] * 1.22, 11)), 6)
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    corners = corners + away * (0.40 * (ridges(corners, 6, seed, 3) - 0.62))[:, None]
    flat = np.hypot(corners[:, 0] / wide[0], corners[:, 1] / wide[1])
    edge = 0.90 + 0.07 * noise(corners, 5, seed + 3)
    thin = 1 - soft(flat, edge - 0.12, edge)
    # WHAT LIES BEHIND THE SKIN KEEPS THE LIGHT OFF IT, so it is dark against the glow.
    body = np.min([part(corners) for part in parts], axis=0)
    glow = thin * soft(body, 0.2, 5.5)
    hole = np.max([soft(-hole_(corners), -1.2, 0.6) for hole_, _ in hollows], axis=0) if hollows else 0 * glow
    glow = glow * (1 - hole)
    keep = corners[:, 2] > (-99 if web else -11)
    glow = glow * (away[:, 2] > -0.2)
    return corners, faces[keep[faces].all(1)], {"open": f.shade(corners, away, (0.8, 1.8, 3.6)) * (1 - 0.9 * hole), "inside": hole, "thin": thin, "behind": glow, "crest": 0.5 * thin * soft(-body, -0.6, 0.4)}


def skull(step=0.30):
    """An imp's horned skull, its jaw gone on one side."""
    f = Field((-26, -20, -16), (26, 22, 26), step, far=10)
    f.add(Ball((0, 2, 4), (8.4, 9.4, 7.6)), 1)
    f.add(Ball((0, -6.5, -0.5), (5.4, 6.2, 4.6)), 3)
    for side in (-1, 1):
        f.add(Tube(spline(((side * 1.0, -7.2, 6.4), (side * 4.6, -7.4, 6.2), (side * 8.0, -3.6, 4.6)), 9), (1.5, 1.7, 1.8, 1.8, 1.8, 1.7, 1.6, 1.4, 1.2)), 1.4)
        f.add(Tube(spline(((side * 4.0, -8.2, -0.6), (side * 7.6, -5.4, 0.2), (side * 8.4, 1.0, 0.8)), 9), 1.15), 1.0)
        long = 1.0 if side > 0 else 0.62
        horn = spline(((side * 5.6, 0.5, 9.0), (side * 11, 1.5, 13.0), (side * 16 * (0.6 + 0.4 * long), -0.5, 19 * (0.75 + 0.25 * long)), (side * 15.5 * (0.7 + 0.3 * long), -4, 25 * long + 6 * (1 - long))), 26)
        f.add(Tube(horn, np.linspace(2.9, 0.4 if long == 1 else 1.7, 26) * (1 + 0.07 * np.sin(np.arange(26) * 1.9))), 1.2)
        f.cut(Ball((side * 3.7, -8.8, 3.0), (2.5, 3.8, 2.1), (0, side * -16, 0)), 0.8)
        f.cut(Ball((side * 0.8, -12.6, -0.4), (0.7, 2.4, 1.5)), 0.4)
    for k in range(7):
        x = -4.2 + 1.4 * k
        big = 1.8 if k in (1, 5) else 1.0
        f.add(Tube(((x, -10.6 + 0.12 * x * x, -3.4), (x * 1.04, -11.4 + 0.12 * x * x, -4.6 - 1.7 * big)), (0.72, 0.15)), 0.3)
    f.add(Tube(spline(((7.2, 1, -1.5), (6.4, -4, -7.5), (2.5, -9, -9.4), (-1.0, -9.6, -9.0)), 14), np.linspace(1.5, 1.0, 14)), 0.8)
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    corners = corners + away * (0.30 * (ridges(corners, 3.2, 2, 3) - 0.62) - 0.5 * np.clip(noise(corners, 2.4, 5) - 0.45, 0, 1))[:, None]
    return corners, faces, {"open": f.shade(corners, away, (0.6, 1.4, 2.8)), "horn": soft(corners[:, 2], 9.0, 12.5)}


def bone_material():
    n = kit.Nodes("nexus_bone")
    open_, horn, stains, fine = n.layer("open"), n.layer("horn"), n.noise(4.5, 5, 0.65), n.noise(0.9, 5, 0.6)
    colour = n.mix((0.115, 0.090, 0.060), (0.040, 0.027, 0.017), n.fit(stains, 0.40, 0.62))
    colour = n.mix(colour, (0.020, 0.016, 0.014), n.math("MULTIPLY", horn, 0.85))
    colour = n.mix((0.006, 0.004, 0.005), colour, n.fit(open_, 0.20, 0.80))
    n.set(Base_Color=colour, Roughness=n.fit(stains, 0.3, 0.7, 0.35, 0.75), Emission_Strength=0.0, Normal=n.bump(fine, 0.12))
    return n.material
