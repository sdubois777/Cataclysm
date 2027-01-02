"""The Void Nexus's eyes: a ball sunk in torn lids, with a cuttlefish's wavy, nearly level pupil. No two alike."""
import numpy as np
import blender_kit as kit
import pieces
from field import Ball, Field, Tube, noise, ridges, spline, tube_mesh


def soft(value, low, high):
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


#: how far the upper and the lower lid stand from the middle, against the ball's size, and what is torn out of the upper one
KINDS = {"great": (0.46, 0.44, ((0.42, 0.13, 0.26), (-0.50, 0.09, 0.14))), "open": (0.44, 0.40, ((-0.3, 0.12, 0.14),)), "half": (0.16, 0.40, ((0.35, 0.10, 0.10),)),
         "low": (0.40, 0.10, ()), "shut": (0.035, 0.02, ()), "torn": (0.36, 0.42, ((0.10, 0.20, 0.46), (0.55, 0.12, 0.25)))}


class Eye:
    WIDE = 0.86

    def __init__(self, middle, size, out, turn=0.0, kind="open", seed=0, gaze=(0.0, 0.0)):
        self.c, self.r, self.kind, self.seed, self.gaze = np.array(middle, float), float(size), kind, seed, gaze
        out = np.array(out, float) / np.linalg.norm(out)
        up = np.array((0, 0, 1.0)) - out * out[2] if abs(out[2]) < 0.97 else np.array((0, 1.0, 0)) - out * out[1]
        up /= np.linalg.norm(up)
        side = np.cross(up, out)
        c, s = np.cos(turn), np.sin(turn)
        self.m = np.stack((c * side + s * up, c * up - s * side, out), 1)

    def wave(self, u, k):
        u = np.asarray(u, float)
        return noise(np.stack((u * 4.2, np.full_like(u, 3.7 * k), np.full_like(u, 0.4)), -1), 1.0, self.seed + k)

    def lid(self, u, upper):
        high, low, tears = KINDS[self.kind]
        # THE CORNERS SIT AT DIFFERENT HEIGHTS, and the widest place is not the middle.
        shape = np.clip(1 - (np.abs(np.asarray(u) + 0.10) / self.WIDE) ** 2.2, 0, 1) ** 0.75
        slant = 0.10 * np.asarray(u)
        if upper:
            out = high * shape * (1 + 0.30 * self.wave(u, 1))
            for at, wide, deep in tears:
                out = out + deep * np.clip(1 - np.abs((np.asarray(u) - at) / wide), 0, 1) ** 0.7
            return out + slant
        return -low * shape * (1 + 0.30 * self.wave(u, 2)) + slant

    def on(self, u, v, far=1.0):
        """A point over the ball, `far` times its size away from its middle."""
        u, v = np.broadcast_arrays(np.asarray(u, float), np.asarray(v, float))
        flat = np.hypot(u, v)
        a = np.minimum(flat, 1.45)
        way = np.stack((u / np.maximum(flat, 1e-6) * np.sin(a), v / np.maximum(flat, 1e-6) * np.sin(a), np.cos(a)), -1)
        return self.c + self.r * np.asarray(far)[..., None] * (way @ self.m.T)

    def box(self):
        return self.c - 1.45 * self.r, self.c + 1.45 * self.r

    def __call__(self, p):
        """The gap between the lids, which is cut out of the flesh."""
        q = (p - self.c) @ self.m
        far = np.maximum(np.linalg.norm(q, axis=-1), 1e-6)
        a = np.arccos(np.clip(q[..., 2] / far, -1, 1))
        flat = np.maximum(np.hypot(q[..., 0], q[..., 1]), 1e-6)
        u, v = q[..., 0] / flat * a, q[..., 1] / flat * a
        d = np.maximum(np.maximum(v - self.lid(u, True), self.lid(u, False) - v), np.maximum(np.abs(u) - self.WIDE, a - 1.2))
        return np.maximum(d * self.r * 0.9, self.r * 0.86 - far)

    def into(self, f, join=20.0, folds=3, roots=0):
        r, u = self.r, np.linspace(-1.12, 1.12, 26)
        f.add(Ball(self.c, r * 1.10), join)
        for k in range(folds):
            v = self.lid(u, True) + 0.20 + 0.21 * k + 0.09 * self.wave(u, 5 + k)
            f.add(Tube(self.on(u, v, 1.15 - 0.03 * k), r * (0.135 - 0.015 * k) * (1 + 0.55 * self.wave(u, 9 + k))), r * 0.10)
        for k in range(folds - 1):
            v = self.lid(u, False) - 0.17 - 0.19 * k - 0.07 * self.wave(u, 13 + k)
            f.add(Tube(self.on(u * 0.94, v, 1.12 - 0.02 * k), r * (0.095 - 0.015 * k) * (1 + 0.6 * self.wave(u, 17 + k))), r * 0.09)
        rng = np.random.default_rng(self.seed)
        for k in range(roots):
            # FLESH THAT RUNS OUT INTO THE SKIN AROUND IT, so that no smooth ring stands round the eye.
            a, long = 2 * np.pi * (k + rng.uniform(-0.45, 0.45)) / roots, rng.uniform(1.3, 2.1)
            t = np.linspace(0, 1, 8)
            bend = a + rng.uniform(-0.5, 0.5) * t
            line = self.c + r * (np.stack((np.cos(bend) * (0.9 + (long - 0.9) * t), np.sin(bend) * (0.9 + (long - 0.9) * t), 0.46 - 0.62 * t), -1) @ self.m.T)
            f.add(Tube(line, r * np.linspace(rng.uniform(0.30, 0.46), 0.16, 8)), r * 0.42)
        f.cut(self, r * 0.05)
        v = np.linspace(-self.WIDE * 0.98, self.WIDE * 0.92, 40)
        for upper in (True, False):
            f.add(Tube(self.on(v, self.lid(v, upper) + (0.02 if upper else -0.02), 1.075), r * (0.088 if upper else 0.066) * (1 + 0.75 * self.wave(v * 1.6, 21 + upper))), r * 0.06)
        # SCRAPS OF THE TORN LID hang down over the ball.
        for at, wide, deep in KINDS[self.kind][2]:
            for side in (-1, 1):
                a = at + side * wide * 0.85
                top = float(self.lid(a, True))
                fall = np.linspace(0, 1, 7)
                f.add(Tube(self.on(a - side * 0.05 * fall, top + 0.04 - fall * (0.10 + deep * rng.uniform(0.5, 0.95)), 1.09 + 0.03 * np.sin(np.pi * fall)), r * np.linspace(0.085, 0.018, 7)), r * 0.05)
        return self

    def threads(self, count):
        """Slime between the lids: points and thicknesses of thin threads."""
        rng, out = np.random.default_rng(self.seed + 5), []
        for u in np.linspace(-0.62, 0.62, count) + rng.uniform(-0.09, 0.09, count):
            top, low = float(self.lid(u, True)), float(self.lid(u + 0.05, False))
            t = np.linspace(0, 1, 14)
            whole = rng.random() < 0.6
            end = 1.0 if whole else rng.uniform(0.35, 0.6)
            far = 1.10 + 0.05 * np.sin(np.pi * t)
            line = self.on(u + 0.05 * t * end, top + (low - top) * t * end, far)
            out.append((line, self.r * (0.007 + 0.022 * (2 * np.abs(t - 0.5)) ** 3 if whole else np.where(t > 0.85, 0.024, 0.008 + 0.018 * (1 - t) ** 4))))
        return out

    def ball(self, rings=230, across=420):
        a, b = 1.75 * (np.arange(rings) / (rings - 1)), 2 * np.pi * np.arange(across) / across
        aa, bb = np.meshgrid(a, b, indexing="ij")
        way = np.stack((np.sin(aa) * np.cos(bb), np.sin(aa) * np.sin(bb), np.cos(aa)), -1).reshape(-1, 3)
        x, y = way[:, 0] - self.gaze[0], way[:, 1] - self.gaze[1]
        far, turn, s = np.hypot(x, y), np.arctan2(y, x), self.seed
        iris = 0.53 * (1 + 0.035 * np.sin(turn * 5 + s) + 0.02 * np.sin(turn * 13 + 2 * s))
        x = x / 0.53
        y = y / 0.53
        # THE PUPIL: one wavy slit that lies nearly level, thicker in its three hanging folds, uneven at its edge.
        line = 0.19 * np.cos(x * 5.6 + 0.4) * (1 - 0.3 * np.abs(x)) + 0.07 * x + 0.05 * noise(np.stack((x * 3, x * 0 + s, x * 0), -1), 1.0, s)
        half = (0.150 + 0.065 * np.cos(x * 5.6 + 0.4)) * np.sqrt(np.clip(1 - (x / 0.80) ** 2, 0, 1)) * (1 + 0.35 * noise(np.stack((x * 11, x * 0, x * 0 + s), -1), 1.0, s + 3))
        pupil = 1 - soft(np.abs(y - line) - half, -0.012, 0.022)
        near = np.abs(y - line) - half
        swirl = turn + 0.16 * noise(np.stack((x * 2.2, y * 2.2, x * 0 + s), -1), 1.0, s + 2)
        ring = np.stack((np.cos(swirl) * 8, np.sin(swirl) * 8, far * 4.5), -1)
        fibres = ridges(ring, 1.0, s, 3)
        fine = noise(np.stack((np.cos(turn) * 26, np.sin(turn) * 26, far * 5), -1), 1.0, s + 1)
        inside = 1 - soft(far / iris, 0.94, 1.03)
        spots = soft(noise(np.stack((x * 5, y * 5, x * 0 + s), -1), 1.0, s + 9), 0.10, 0.55)
        light = inside * (1 - pupil) * (0.05 + 0.60 * soft(fibres + 0.12 * fine, 0.52, 0.95)) * (1 - 0.85 * spots) * (1 - 0.85 * soft(far / iris, 0.40, 0.92))
        light = light * (0.55 + 0.85 * np.exp(-np.clip(near, 0, None) / 0.10))
        # BLACK VEINS from the edge into the white, thick at the lids and branching thinner.
        bent = turn + 0.16 * noise(way * 3.2, 1.0, s + 5) + 0.06 * noise(way * 9, 1.0, s + 6)
        branch = np.abs(noise(np.stack((np.cos(bent) * 3.6, np.sin(bent) * 3.6, far * 0.9), -1), 1.0, s + 7))
        small = np.abs(noise(np.stack((np.cos(bent) * 9, np.sin(bent) * 9, far * 2.2), -1), 1.0, s + 8))
        thick = 0.05 + 0.20 * soft(far, 0.55, 1.15)
        veins = np.maximum(1 - soft(branch, 0.25 * thick, thick), 0.75 * (1 - soft(small, 0.15 * thick, 0.8 * thick))) * (1 - inside)
        white = np.array((0.155, 0.135, 0.120)) * (0.75 + 0.35 * noise(way * 4, 1.0, s + 4))[:, None]
        white = white * (1 - 0.80 * soft(far, 0.66, 1.05))[:, None]
        colour = white * (1 - veins[:, None]) + np.array((0.006, 0.003, 0.007)) * veins[:, None]
        own = np.array((0.050, 0.012, 0.130)) * (0.35 + 1.1 * soft(fibres, 0.4, 0.9))[:, None]
        colour = colour * (1 - inside[:, None]) + own * inside[:, None]
        rim = np.exp(-((far / iris - 1.0) / 0.09) ** 2)
        colour = colour * (1 - 0.92 * np.maximum(rim, pupil * inside))[:, None]
        grow = 1 + 0.055 * np.clip(1 - (far / 0.60) ** 2, 0, 1)
        corners = self.c + self.r * 1.0 * ((way * grow[:, None]) @ self.m.T)
        return corners, pieces.grid_faces(rings, across), {"red": colour[:, 0], "green": colour[:, 1], "blue": colour[:, 2], "glow": light}


def ball_material():
    n = kit.Nodes("nexus_eye")
    join = n.tree.nodes.new("ShaderNodeCombineColor")
    for k, name in enumerate(("red", "green", "blue")):
        n.put(join.inputs[k], n.layer(name))
    n.set(Base_Color=join.outputs[0], Roughness=n.fit(n.noise(5, 4), 0.35, 0.65, 0.05, 0.30), Specular_IOR_Level=0.5, Emission_Color=(0.34, 0.09, 1.0), Emission_Strength=n.math("MULTIPLY", n.layer("glow"), 1.15), Normal=n.bump(n.noise(3.5, 4), 0.5))
    return n.material


def small_piece(kind, seed, size=12.0, step=0.34):
    """One small eye as a piece of its own: lids with flesh that runs out into the skin, and the ball."""
    f = Field((-2.7 * size,) * 3, (2.7 * size, 2.7 * size, 1.5 * size), step, far=12)
    f.add(Ball((0.1 * size, -0.1 * size, -0.95 * size), (2.0 * size, 1.75 * size, 1.05 * size)), 2)
    eye = Eye((0, 0, 0), size, (0, 0, 1), 0.0, kind, seed, gaze=(0.10 * np.sin(seed), -0.12))
    eye.into(f, 9.0, 2, 7)
    corners, faces = kit.quads_of(f)
    away = f.slope(corners)
    shade = f.shade(corners, away, (0.8, 1.8, 3.6))
    corners = corners + away * (0.8 * (ridges(corners + 30 * seed, 10, seed, 2) - 0.62))[:, None]
    keep = corners[:, 2] > -1.3 * size
    return (corners, faces[keep[faces].all(1)], {"open": shade}), eye.ball(120, 240), eye.threads(3)


__all__ = ["Eye", "KINDS", "ball_material", "small_piece", "soft", "spline", "tube_mesh"]
