"""What lies below the brow: the plain with War's army on it and the city that burns, as ONE unlit picture thrown from the player's own eye onto a light model.

The scene is the approved one (`war_field_far.py`). It is seen from one distance only: a house is 80 cm high and stands 130 m away, so a step to the side moves its roof by less than
a point of the screen. Houses, tents and companies are therefore only in the picture; the wall, its towers, the siege towers and the keep, which are higher, have a body of their own.
Centimetres; the origin is where the player stands on the brow, the camera 8 m before them looks along +y.

    blender --background --factory-startup --python war_piece_far.py -- <folder> [samples=64]     writes far_colour.png
    python war_piece_far.py                                                                     counts triangles
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

#: The game's eye above the player's place, as in the approved picture 3.
EYE = np.array((0.0, -400.0, 782.8))
#: The city's middle, the plain's height, how many centimetres one of the city's metres is, and how the city is turned.
MIDDLE, DEEP, SIZE, TURN = np.array((-1500.0, 12900.0)), -6500.0, 10.4, 0.10
#: How the picture is thrown: how far down it looks, and how far it reaches to each side and up and down (tangents).
DOWN, WIDE, HIGH = np.radians(41.5), 1.6, 0.47
PICTURE = (4096, 1024)
SEED = 47
WALL = -345.0
#: The corners of the city's wall in that picture, in its metres (`void_town_city.wall_corners` with the seed above), and its gate.
CORNERS = ((339.5, 30.5), (266.7, 113.7), (250.8, 188.0), (124.3, 227.8), (46.9, 294.8), (-49.0, 284.5), (-229.2, 307.3), (-372.4, 182.4), (-400.4, 81.0), (-301.4, -65.7), (-200.1, -126.2), (-155.5, -211.9), (-82.7, -267.4), (-0.8, -331.6), (197.6, -296.8), (241.8, -257.9), (303.6, -131.4))
GATE = (111.2, -312.0)
#: Where the city and two towers burn, in the city's own metres: flames and smoke of the game belong there. The last number is how wide the fire is (m).
BURNS = ((-118.0, -148.0, 30.0), (128.0, -140.0, 30.0), (-205.0, 62.0, 30.0), (-205.0, -443.0, 5.0), (215.0, -451.0, 5.0))
TOWERS = ((-330, -108), (-205, -98), (-40, -112), (75, -100), (215, -106), (345, -112))


def place(x, y, z=0.0):
    """From the city's metres to the piece's centimetres."""
    c, s = np.cos(TURN), np.sin(TURN)
    x, y, z = np.broadcast_arrays(*(np.asarray(k, float) for k in (x, y, z)))
    return np.stack(((c * x - s * y) * SIZE + MIDDLE[0], (s * x + c * y) * SIZE + MIDDLE[1], z * SIZE + DEEP), -1)


def thrown(p):
    """Where a place lies in the picture: 0 to 1, from the left and from below."""
    q = np.asarray(p, float) - EYE
    far = q[..., 1] * np.cos(DOWN) - q[..., 2] * np.sin(DOWN)
    up = q[..., 1] * np.sin(DOWN) + q[..., 2] * np.cos(DOWN)
    return np.stack((q[..., 0] / far / WIDE, up / far / HIGH), -1) * 0.5 + 0.5


def plain(across=56, up=22):
    """The plain as the picture's own net laid on the ground, so that nothing bends between its corners. Its rim fades into haze."""
    u, v = np.meshgrid(np.linspace(0, 1, across + 1), np.linspace(0, 1, up + 1), indexing="ij")
    a, b = (u * 2 - 1) * WIDE, (v * 2 - 1) * HIGH
    way = np.stack((a, np.cos(DOWN) + b * np.sin(DOWN), -np.sin(DOWN) + b * np.cos(DOWN)), -1)
    p = EYE + way * ((DEEP - EYE[2]) / way[..., 2])[..., None]
    # BELOW THE PICTURE'S LOWER EDGE the trodden ground goes on to under the hill.
    p[:, 0, 1] = -1500
    i = np.arange((across + 1) * (up + 1)).reshape(across + 1, up + 1)
    faces = np.stack((i[:-1, :-1], i[1:, :-1], i[1:, 1:], i[:-1, 1:]), -1).reshape(-1, 4)
    fade = np.clip(np.maximum((np.abs(u * 2 - 1) - 0.72) / 0.26, (v - 0.78) / 0.20), 0, 1)
    return p.reshape(-1, 3), faces, fade.ravel()


class Solid:
    def __init__(self):
        self.p, self.f, self.many = [], [], 0

    def add(self, corners, faces):
        """Only what the eye can see is kept."""
        corners, faces = np.asarray(corners, float), np.asarray(faces)
        q = corners[faces]
        out = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        seen = (out * (EYE + (0, 0, 2500) - q.mean(1))).sum(1) > 0
        self.p.append(corners)
        self.f.append(faces[seen] + self.many)
        self.many += len(corners)

    def tower(self, x, y, rings, around=8, start=0.0):
        """`rings`: radius and height; its top is closed by a point."""
        a = 2 * np.pi * np.arange(around) / around + start
        p = np.concatenate([place(x + r * np.cos(a), y + r * np.sin(a), z) for r, z in rings])
        k = np.arange(around)
        j = (k + 1) % around
        self.add(p, np.concatenate([np.stack((k, j, j + around, k + around), 1) + around * n for n in range(len(rings) - 1)]))

    def box(self, x, y, low, high, half, angle=0.0):
        self.tower(x, y, [(half * 2**0.5, low), (half * 2**0.5, high), (0.1, high + 0.1)], 4, angle + np.pi / 4)


def raised():
    solid = Solid()
    ring = np.array(CORNERS)
    ring = np.concatenate([a + (b - a) * np.linspace(0, 1, 4)[:3, None] for a, b in zip(ring, np.roll(ring, -1, 0), strict=True)])
    n, out = len(ring), ring / np.linalg.norm(ring, axis=1, keepdims=True)
    i, j = np.arange(n), (np.arange(n) + 1) % n
    p = np.concatenate([place(*(ring + off * out).T, z) for off, z in ((2.2, 0), (2.2, 12), (-2.2, 12))])
    solid.add(p, np.concatenate([np.stack((i, j, j + n, i + n), 1), np.stack((i + n, j + n, j + 2 * n, i + 2 * n), 1)]))
    for x0, y0 in CORNERS:
        solid.tower(x0, y0, [(5.4, 0), (5.6, 20), (0.1, 20.1)])
    for s in (-1, 1):
        solid.tower(GATE[0] + 8.5 * s, GATE[1] + 2.5 * s, [(6.5, 0), (6.5, 24), (0.1, 24.1)])
    for x0, y0 in TOWERS:
        solid.tower(x0, WALL + y0, [(8.2, 0.5), (5.6, 24), (0.1, 24.1)], 4, np.pi / 4)
    # THE KEEP: mound, tower with its roof, four turrets.
    own = -np.pi / 2 + 0.82
    solid.tower(0, 0, [(47, 0), (41, 5.5), (0.2, 6.5)], 12)
    c, s = np.cos(own), np.sin(own)
    solid.box(-6 * c, -6 * s, 5, 71, 13.5, own)
    solid.tower(-6 * c, -6 * s, [(15.5, 70.5), (0.2, 86)], 4, own + np.pi / 4)
    for u, v in ((-1, -1), (-1, 1), (1, -1), (1, 1)):
        high = 86 if (u, v) == (-1, 1) else 77
        q = (-6 + 13.5 * u, 13.5 * v)
        solid.tower(c * q[0] - s * q[1], s * q[0] + c * q[1], [(4.8, 6), (5.4, high), (0.2, high + 13)], 6)
    return np.concatenate(solid.p), np.concatenate(solid.f)


def far_end():
    """Corners, faces, places in the picture, and how much of the haze lies over each corner."""
    p, f, fade = plain()
    q, g = raised()
    corners = np.concatenate((p, q))
    # What stands on a shared corner keeps its own; unused ones go.
    faces = np.concatenate((f, g + len(p)))
    used, back = np.unique(faces, return_inverse=True)
    corners, fade = corners[used], np.concatenate((fade, np.zeros(len(q))))[used]
    return corners, back.reshape(-1, 4), np.clip(thrown(corners), 0.0005, 0.9995), fade


def fires():
    """Places for the game's own flames and smoke: x, y, z and width in cm."""
    return [(*place(x, y, 2.0).round(0).tolist(), wide * SIZE) for x, y, wide in BURNS]


def bake(folder, samples=64):
    import blender_kit as kit
    import void_town as town
    import war_field_far as beyond
    import war_field_looks as looks

    bpy = kit.bpy
    kit.fresh_scene()
    kit.use_graphics_card(int(samples))
    where, hit, count = beyond.build(np.random.default_rng(SEED), MIDDLE, DEEP, SIZE, TURN, town.fast_mesh)
    print("WAR below:", count)
    # THE GLOW between the roofs, as in the approved picture; its smoke and flames are the game's own.
    r, a = np.meshgrid(np.linspace(0, 1, 14), np.linspace(0, 2 * np.pi, 37), indexing="ij")
    i = np.arange(13 * 37).reshape(13, 37)[:, :-1].ravel()
    for k, at in enumerate(hit):
        for layer, (high, wide, share, strength) in enumerate(((1.5, 40, 0.80, 0.36), (4.5, 27, 0.60, 0.62), (13.0, 44, 0.20, 0.20), (22.0, 56, 0.12, 0.16))):
            p = where_all(at[0] + wide * r * np.cos(a) + 0.4 * high, at[1] + wide * r * np.sin(a), high)
            town.fast_mesh("city_glow", p, np.stack((i, i + 37, i + 38, i + 1), 1), looks.embers_glow(f"glow_{k}_{layer}", strength, share, SIZE * (17 if layer < 2 else 40), 7.0 * k + layer), 0, edge=(np.clip(1 - r.ravel() ** 2, 0, 1) ** 1.3))
    eye = kit.camera(EYE, EYE + (0, np.cos(DOWN), -np.sin(DOWN)), np.degrees(2 * np.arctan(WIDE)))
    eye.data.clip_end = 300000
    scene = bpy.context.scene
    kit.background(beyond.HAZE, 1.0)
    scene.view_settings.view_transform, scene.view_settings.look = "Standard", "None"
    render = scene.render
    render.resolution_x, render.resolution_y, render.resolution_percentage = *PICTURE, 100
    render.image_settings.file_format, render.image_settings.color_mode = "PNG", "RGB"
    render.filepath = str(folder / "far_colour.png")
    bpy.ops.render.render(write_still=True)
    print("TAKEN far")


def where_all(x, y, z):
    return place(x.ravel(), y.ravel(), np.full(x.size, float(z)))


if __name__ == "__main__":
    if "--" in sys.argv:
        where, *more = sys.argv[sys.argv.index("--") + 1 :]
        bake(pathlib.Path(where), **{k: float(v) for k, v in (m.split("=") for m in more)})
    else:
        corners, faces, uv, fade = far_end()
        print(f"far_end: plain {2 * len(plain()[1]):,} and what stands on it {2 * len(raised()[1]):,} triangles;  x {corners[:, 0].min():.0f} {corners[:, 0].max():.0f}  y {corners[:, 1].min():.0f} {corners[:, 1].max():.0f}")
        print("fires:", fires())
