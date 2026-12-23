"""The small finished pieces a creature is dressed with: eyes, teeth and tentacles, each once fine and once light.

The fine one is only there to be photographed onto the light one. A light piece is numbers, no Blender object: corner points,
faces, and a place in the shared picture for each corner of each face. `set_down` puts one on a body as often as wanted.
A tentacle is made straight and bent along a path afterwards.
"""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np
from field import Ball, Field, noise, ridges

EYE = 4.0  # the radius of the ball an eye piece is made with
LONG = 60.0  # the length a tentacle piece is made with
OPENING = {"eye_open": (2.7, -0.2), "eye_half": (1.7, -0.9), "eye_slit": (0.95, -0.2)}


@dataclass
class Light:
    """Corners, faces, and for each corner of each face its place in the picture (0 to 1 both ways)."""

    corners: np.ndarray
    faces: list[tuple[int, ...]]
    places: list[tuple[tuple[float, float], ...]]
    along: np.ndarray  # 0 at the foot, 1 at the tip


@dataclass
class Fine:
    corners: np.ndarray
    faces: np.ndarray
    layers: dict[str, np.ndarray]
    look: str  # "skin", "eye", or "tooth" and "tooth_2" to "tooth_5" for the rings behind the first


def grid_faces(rows, columns, closed=True):
    r, c = np.meshgrid(np.arange(rows - 1), np.arange(columns if closed else columns - 1), indexing="ij")
    a = r * columns + c
    b = r * columns + (c + 1) % columns
    return np.stack((a, b, b + columns, a + columns), -1).reshape(-1, 4)


# eyes ----------------------------------------------------------------------------------------------------------------


def _eye_field(kind):
    high, shift = OPENING[kind]
    f = Field((-9, -9, -5), (9, 9, 7), 0.13)
    f.add(Ball((0, 0, -2.6), (8.0, 7.4, 3.4)), 1)
    f.add(Ball((0, 0, -0.2), (5.1, 5.0, 4.9)), 3)
    f.cut(Ball((0, shift, 4.2), (4.0, high, 4.4)), 0.9)
    return f


def fine_eye(kind, quads_of) -> list[Fine]:
    f = _eye_field(kind)
    corners, faces = quads_of(f)
    away = f.slope(corners)
    keep = corners[:, 2] > -3.6
    turn = np.arctan2(corners[:, 1], corners[:, 0])
    far = np.hypot(corners[:, 0], corners[:, 1])
    rings = ridges(np.stack((far * 1.0, turn * 0.9, corners[:, 2] * 0), -1) + 50, 1.1, 3, 2)
    corners = corners + away * (0.30 * (rings - 0.6) * np.clip((far - 2.0) / 2, 0, 1))[:, None]
    lid = np.clip(1 - (f.at(corners + away * 0) + np.abs(corners[:, 1] - OPENING[kind][1]) - OPENING[kind][0]) / 1.6, 0, 1)
    skin = Fine(corners, faces[keep[faces].all(1)], {
        "open": f.shade(corners, away, (0.6, 1.2, 2.4)), "pale": 0.55 * np.clip(1.3 - far / 5.5, 0, 1),
        "flesh": 0.8 * lid * (far < 4.6), "throat": np.zeros(len(corners)), "tip": np.zeros(len(corners))}, "skin")
    across, down = 72, 40
    a, b = np.pi * np.arange(down) / (down - 1), 2 * np.pi * np.arange(across) / across
    ball = EYE * np.stack((np.outer(np.sin(a), np.cos(b)), np.outer(np.sin(a), np.sin(b)), np.outer(np.cos(a), np.ones(across))), -1)
    where = np.repeat(np.minimum(a / (np.pi / 2), 1), across)
    x, y, _ = ball.reshape(-1, 3).T
    slit = np.hypot(x / 0.42, y / 1.75)
    return [skin, Fine(ball.reshape(-1, 3), grid_faces(down, across), {"tip": where, "slit": slit}, "eye")]


def light_eye(kind, tile, sides=9, rings=(0.0, 0.34, 0.62, 0.86, 1.0), wide=7.0) -> Light:
    f = _eye_field(kind)
    z = np.arange(-4.0, 6.0, 0.05)

    def height(x, y):
        line = np.stack((np.full_like(z, x), np.full_like(z, y), z), -1)
        inside = z[f.at(line) < 0]
        ball = np.sqrt(max(EYE**2 - x * x - y * y, 0.0))
        return max(inside.max() if len(inside) else -4.0, ball)

    corners, flat = [(0.0, 0.0, height(0, 0))], [(0.0, 0.0)]
    for k, r in enumerate(rings[1:]):
        for s in range(sides):
            a = 2 * np.pi * (s + 0.5 * (k % 2)) / sides
            x, y = r * wide * np.cos(a), r * wide * np.sin(a)
            corners.append((x, y, height(x, y) if k < len(rings) - 2 else -3.4))
            flat.append((r * np.cos(a), r * np.sin(a)))
    faces = [(0, 1 + s, 1 + (s + 1) % sides) for s in range(sides)]
    for k in range(len(rings) - 2):
        inner, outer = 1 + k * sides, 1 + (k + 1) * sides
        for s in range(sides):
            n = (s + 1) % sides
            if k % 2 == 0:
                faces += [(inner + s, outer + s, inner + n), (inner + n, outer + s, outer + n)]
            else:
                faces += [(inner + s, outer + s, outer + n), (inner + s, outer + n, inner + n)]
    x0, y0, size = tile
    places = [tuple((x0 + size * (0.5 + 0.48 * flat[i][0]), y0 + size * (0.5 + 0.48 * flat[i][1])) for i in face) for face in faces]
    return Light(np.array(corners) / EYE, faces, places, np.zeros(len(corners)))


# tentacles and teeth, both round and long -------------------------------------------------------------------------------


def thickness(kind, t):
    """How thick a piece is along its length, 1 at its normal thickness."""
    t = np.asarray(t, float)
    if kind == "tentacle":
        return (1 - 0.90 * t**0.85) * (1 + 1.5 * np.exp(-t / 0.032))
    if kind == "strand":
        lumps = 1 + 0.22 * np.sin(t * 23 + 1) + 0.16 * np.sin(t * 41)
        return (1 - 0.80 * t) * lumps * (1 + 1.1 * np.exp(-t / 0.05)) + 0.28 * np.exp(-(((t - 0.93) / 0.05) ** 2))
    # EVERY TOOTH BRINGS THE SWELLING OF THE GUM it grows out of.
    if kind == "tooth_broken":
        return np.interp(t, (0, 0.05, 0.10, 0.15, 0.20, 0.55, 0.62), (0.5, 1.45, 1.62, 1.40, 1.0, 0.72, 0.60))
    return np.interp(t, (0, 0.05, 0.10, 0.15, 0.20, 0.6, 0.9, 1), (0.5, 1.45, 1.62, 1.40, 1.0, 0.62, 0.2, 0.03))


def _bend(kind, t, long):
    """The middle line of a tooth; tentacles are made straight."""
    line = np.stack((np.zeros_like(t), np.zeros_like(t), t * long), -1)
    if kind.startswith("tooth"):
        line[:, 1] = 0.20 * long * t**2
    return line


TOOTH_LONG, TOOTH_THICK = 8.0, 1.0


def _measures(kind):
    return (TOOTH_LONG, TOOTH_THICK, 0.62 if kind == "tooth_broken" else 1.0) if kind.startswith("tooth") else (LONG, 2.2, 1.0)


def fine_round(kind, down=420, around=96) -> list[Fine]:
    long, thick, end = _measures(kind)
    if kind.startswith("tooth"):
        down, around = 120, 64
    t, a = np.linspace(0, end, down), 2 * np.pi * np.arange(around) / around
    tt, aa = np.meshgrid(t, a, indexing="ij")
    r = thick * thickness(kind, tt)
    p = np.stack((r * np.cos(aa), r * np.sin(aa), tt * long), -1)
    lift, pale, flesh = np.zeros_like(r), np.zeros_like(r), np.zeros_like(r)
    if kind == "tentacle":
        under = np.clip(-np.sin(aa) * 1.4, 0, 1)
        lift = 0.10 * r * (ridges(p * (1, 1, 2.2), 1.6, 11, 2) - 0.6) * (1 - under)
        pale = 0.75 * under
        place, k = 0.05, 0
        while place < 0.95:
            here = thick * thickness(kind, place)
            size = 0.55 * here
            off = -np.pi / 2 + (0.42 if k % 2 else -0.42)
            q = np.hypot((tt - place) * long, ((aa - off + np.pi) % (2 * np.pi) - np.pi) * r) / size
            lift += size * (0.42 * np.exp(-(((q - 0.8) / 0.24) ** 2)) - 0.30 * np.exp(-((q / 0.5) ** 2)))
            flesh = np.maximum(flesh, 0.35 * np.exp(-((q / 0.55) ** 2)))
            pale = np.maximum(pale, np.exp(-(((q - 0.8) / 0.3) ** 2)))
            place += size * 1.05 / long
            k += 1
    elif kind == "strand":
        lift = 0.16 * r * (ridges(p * (1, 1, 0.35), 1.5, 5, 2) - 0.6)
        pale = np.clip(0.35 + 0.8 * noise(p, 6, 8) + 0.5 * tt, 0, 1)
        flesh = np.clip(0.2 * noise(p, 4, 21) + 0.12 * tt, 0, 0.22)
    else:
        lift = 0.07 * r * (ridges(np.stack((np.cos(aa) * 3, np.sin(aa) * 3, tt * 0.9), -1), 0.9, 4, 2) - 0.6)
        if kind == "tooth_broken":
            last = np.clip((tt - 0.54) / 0.08, 0, 1)
            lift += -r * 0.98 * np.clip((tt - 0.605) / 0.015, 0, 1)
            p[..., 2] += last * 0.8 * noise(np.stack((np.cos(aa) * 2, np.sin(aa) * 2, 0 * aa), -1), 1.0, 6)
    r = r + lift
    p[..., 0], p[..., 1] = r * np.cos(aa), r * np.sin(aa)
    p = p + np.repeat(_bend(kind, t, long)[:, None] * (1, 1, 0), around, 1)
    if kind.startswith("tooth"):
        layers = {"tip": tt.ravel()}
        return [Fine(p.reshape(-1, 3), grid_faces(down, around), layers, "tooth" if kind == "tooth_broken" else kind)]
    layers = {"open": np.clip(0.95 - 0.5 * flesh, 0, 1), "pale": pale, "flesh": flesh, "throat": 0 * r, "tip": 0 * r}
    return [Fine(p.reshape(-1, 3), grid_faces(down, around), {k: v.ravel() for k, v in layers.items()}, "skin")]


def light_round(kind, box, sides, rings) -> Light:
    """`rings` is how many there are, or where they lie from 0 to 1. `box` is the piece's part of the picture: left, bottom, wide, high. Its length lies along the wide side."""
    long, thick, end = _measures(kind)
    x0, y0, wide, high = box
    t = np.array(rings) if np.ndim(rings) else np.linspace(0, 1, rings) ** 1.25 * end
    rings = len(t)
    r = thick * thickness(kind, t)
    line = _bend(kind, t, long)
    a = 2 * np.pi * np.arange(sides) / sides
    corners = (line[:, None] + r[:, None, None] * np.stack((np.cos(a), np.sin(a), 0 * a), -1)[None]).reshape(-1, 3)
    faces, places = [], []
    for i in range(rings - 1):
        for s in range(sides):
            n = (s + 1) % sides
            faces.append((i * sides + s, i * sides + n, (i + 1) * sides + n, (i + 1) * sides + s))
            u, w = x0 + wide * (0.01 + 0.98 * t[[i, i + 1]] / end), y0 + high * (0.06 + 0.88 * np.array((s, s + 1)) / sides)
            places.append(((u[0], w[0]), (u[0], w[1]), (u[1], w[1]), (u[1], w[0])))
    if kind == "tooth_broken":
        faces.append(tuple((rings - 1) * sides + s for s in range(sides)))
        places.append(tuple((x0 + wide * 0.985, y0 + high * (0.06 + 0.88 * s / sides)) for s in range(sides)))
    return Light(corners, faces, places, np.repeat(t, sides))


# setting a piece down ---------------------------------------------------------------------------------------------------


def frame(out, turn=0.0):
    """Three directions as columns, the last along `out`; the second points up as far as it can, turned by `turn`."""
    z = np.asarray(out, float) / np.linalg.norm(out)
    y = np.array((0, 0, 1.0)) - z * z[2] if abs(z[2]) < 0.96 else np.array((0, 1.0, 0)) - z * z[1]
    y /= np.linalg.norm(y)
    x = np.cross(y, z)
    return np.stack((np.cos(turn) * x + np.sin(turn) * y, -np.sin(turn) * x + np.cos(turn) * y, z), 1)


def set_down(light: Light, place, out, size, turn=0.0) -> np.ndarray:
    return np.asarray(place) + size * light.corners @ frame(out, turn).T


def bent(light: Light, path, thick) -> np.ndarray:
    """The corners of a straight tentacle laid along a path; its under side (minus y) stays turned to the ground."""
    path = np.asarray(path, float)
    step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
    at = light.corners[:, 2] / LONG * step[-1]
    middle = np.stack([np.interp(at, step, path[:, k]) for k in range(3)], 1)
    along = np.gradient(path, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    up = np.array((0, 0, 1.0)) if abs(along[0][2]) < 0.9 else np.array((0, 1.0, 0))
    ups = []
    for w in along:
        up = up - w * (up @ w)
        up /= np.linalg.norm(up)
        ups.append(up)
    ups = np.stack([np.interp(at, step, np.array(ups)[:, k]) for k in range(3)], 1)
    ways = np.stack([np.interp(at, step, along[:, k]) for k in range(3)], 1)
    ups -= ways * (ups * ways).sum(1, keepdims=True)
    ups /= np.linalg.norm(ups, axis=1, keepdims=True)
    ways /= np.linalg.norm(ways, axis=1, keepdims=True)
    sides = np.cross(ups, ways)
    scale = thick / 2.2
    return middle + scale * (light.corners[:, :1] * sides + light.corners[:, 1:2] * ups)
