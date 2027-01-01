"""What is alive in the Void's town, light enough for the game: nine black arms with suckers and eyes, the growth round their roots, brood sacs, slime.

    blender --background --factory-startup --python void_piece_living.py -- <folder> [panel ...]     takes the pictures `living_*.png`
    python void_piece_living.py                                                                       names, triangles, sizes

The arm's skin is the approved pictures' own formula (`void_town.arm_shape`): what is large in it is a real shape here, the rest lies in the picture.
EACH CORNER CARRIES (layer "color"): red tone, green what it is (0 skin, 0.33 sucker, 0.66 lid, 1 eyeball), blue 0, ALPHA ITS SHARE ALONG THE ARM
(0 at the root in the depth, 1 at the tip; all corners of one eye or sucker carry the share of the place they sit on, so they ride on the arm).
LARGE EYES OPEN, CLOSE AND LOOK: each corner of a ball or lid also carries the ball's middle (`pivot`), the axis its lids turn about (`hinge`) and
which lid it is (`lid`: 1 upper, -1 lower, 0 ball). `moved` below does with them what the game's material must do. Lengths are centimetres.
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_take as taking  # noqa: E402
from field import noise, ridges, shards, spline  # noqa: E402
from void_piece_atlas import WIDE, _stack  # noqa: E402

#: The arm the skin's picture is made of, and how long its way round is.
THICK = 45.0
ROUND = 2 * np.pi * THICK
PANELS = _stack(4.8, (("skin", ROUND), ("growth", 250.0), ("sucker", 40.0), ("lid", 50.0), ("slime", 100.0)))
#: Three brood sacs and three eyes, each on 133 x 130 cm; above them about 530 cm are free (the fountain's eye, step 3).
TILE = WIDE / 3
PANELS |= _stack(414.4, (("sac", 130.0), ("eye", 130.0)))
TWIST = 2 * (2 * np.pi / 3) / WIDE
SKIN, SUCKER, LID, BALL = 0.0, 0.33, 0.66, 1.0


# the skin ----------------------------------------------------------------------------------------------------------------------


def skin_of(v, a):
    """`arm_shape`'s skin for an arm of `THICK`: how far it stands out (cm), how open it lies, how pale. `v` along, `a` round; the suckers' side is at -90 degrees."""
    run = v / THICK
    off = (a + np.pi / 2 + np.pi) % (2 * np.pi) - np.pi
    below = np.clip(1.25 - np.abs(off) / 0.85, 0, 1)
    strands = np.abs(np.sin(1.5 * (a + TWIST * v))) ** 0.7
    ring = 40 * np.stack((np.cos(a), np.sin(a), run), -1)
    wrinkles = ridges(ring * (1, 1, 1.6) + 311, 17, 7, 3)
    lumps = noise(ring + 77, 34, 9)
    lift = THICK * (0.13 * (strands - 0.75) + 0.10 * (wrinkles - 0.62) * (1 - below) + 0.07 * lumps - 0.10 * below)
    open_ = np.clip(0.30 + 0.85 * strands**1.4, 0, 1) * np.clip(0.45 + 0.9 * wrinkles, 0, 1)
    return lift, open_, 0.35 * below


def _soft(grid, by, wrap=True):
    """A grid of 1 cm smoothed along both ways; its second way goes round."""
    k = np.exp(-0.5 * (np.arange(-3 * by, 3 * by + 1) / by) ** 2)
    k /= k.sum()
    n = len(k) // 2
    grid = np.pad(grid, ((n, n), (0, 0)), "edge")
    grid = np.apply_along_axis(lambda c: np.convolve(c, k, "valid"), 0, grid)
    grid = np.pad(grid, ((0, 0), (n, n)), "wrap" if wrap else "edge")
    return np.apply_along_axis(lambda c: np.convolve(c, k, "valid"), 1, grid)


_KEPT = {}


def low_skin():
    """The large part of the skin's form on a grid of 400 (along, 1 cm) x 283 (round): what the light arm's corners stand out by. It comes again after 400 cm."""
    if "low" not in _KEPT:
        v, a = np.meshgrid(np.arange(-8, WIDE + taking.FADE + 8), np.arange(round(ROUND)) * 2 * np.pi / round(ROUND), indexing="ij")
        whole = skin_of(v, a)[0]
        soft = _soft(whole, 7)
        _KEPT["whole"], _KEPT["soft"] = whole, soft
        n = int(WIDE)
        part = soft[8 : 8 + n].copy()
        f = int(taking.FADE)
        share = np.linspace(0, 1, f)[:, None]
        share = share * share * (3 - 2 * share)
        part[:f] = share * soft[8 : 8 + f] + (1 - share) * soft[8 + n : 8 + n + f]
        _KEPT["low"] = part
    return _KEPT["low"]


def grid(nu, nv):
    i = np.arange((nu - 1) * nv).reshape(nu - 1, nv)[:, :-1].ravel()
    return np.stack((i, i + nv, i + nv + 1, i + 1), 1)


def _fine(look, u, v, z, where, **layers):
    return taking.Fine(look, np.stack((u, v, z), -1).reshape(-1, 3), grid(*u.shape), where.reshape(-1, 3), {k: np.broadcast_to(np.asarray(x, float), u.shape).ravel() for k, x in layers.items()})


def _skin(number):
    low_skin()
    n = round(ROUND)
    whole, soft = _KEPT["whole"], _KEPT["soft"]
    j = np.arange(-6, n + 7)
    v, a = np.meshgrid(np.arange(-8, WIDE + taking.FADE + 8), j * 2 * np.pi / n, indexing="ij")
    _, open_, pale = skin_of(v, a)
    z = (whole - soft)[:, j % n] * 1.25
    # THE NET OF CREASES that breaks its shine into small pieces.
    p = np.stack((THICK * np.cos(a), THICK * np.sin(a), v), -1)
    p = p + 3.0 * np.stack([noise(p, 13, k) for k in (21, 22, 23)], -1)
    for size, deep in ((17, 1.5), (7.5, 0.55)):
        z = z - deep * np.exp(-shards(p.reshape(-1, 3), size, 24)[1].reshape(a.shape) / 0.55)
    r = THICK + z
    return [_fine("flesh", v, j[None] * ROUND / n + 0 * v, z, np.stack((r * np.cos(a), r * np.sin(a), v), -1), open=open_, pale=pale)]


def _flat(high, step=1.0):
    return np.meshgrid(np.arange(-6, WIDE + 6 + step, step), np.arange(-6, high + 6 + step, step), indexing="ij")


def _round(u, v, z, number):
    r = WIDE / (2 * np.pi)
    return np.stack(((r + z) * np.cos(u / r), (r + z) * np.sin(u / r), v + 1000.0 * number), -1)


def _growth(number):
    """Black skin that has crept over stone: thick cords that fork and join, thin ones between them, folds."""
    u, v = _flat(250)
    p = _round(u, v, 0 * u, 0)
    p = p + 9 * np.stack([noise(p, 40, k) for k in (31, 32, 33)], -1)
    cord = np.clip((ridges(p, 52, 34, 1) - 0.72) / 0.28, 0, 1) ** 1.2
    thin = np.clip((ridges(p, 22, 35, 1) - 0.74) / 0.26, 0, 1)
    fold = ridges(p, 11, 36, 2)
    z = 4.2 * cord + 2.0 * thin + 1.5 * (fold - 0.6) + 0.9 * noise(p, 15, 37)
    return [_fine("flesh", u, v, z, _round(u, v, z, number), open=np.clip(0.35 + 0.7 * np.maximum(cord, thin) + 0.3 * fold, 0, 1), pale=0.05 * cord)]


def _slime(number):
    u, v = _flat(100)
    p = _round(u, v, 0 * u, 0)
    z = 3.0 * noise(p, 22, 41) + 2.0 * ridges(p, 17, 44, 1) + 1.1 * noise(p, 8, 42) + 5.0 * np.clip(noise(p, 6, 43) - 0.35, 0, 1)
    return [_fine("slime", u, v, z, _round(u, v, z, number), open=0.9, pale=0.25)]


#: How large the sucker of the picture is, as `arm_shape` counts a sucker's size.
DISC = 13.5


def _sucker(number):
    u, v = _flat(40, 0.5)
    k = np.clip(np.floor(u / 40), 0, 9)
    x, y = u - 40 * k - 20, v - 20
    p = np.stack((x, y, 60.0 * k), -1)
    q = np.hypot(x, y) * (1 + 0.05 * noise(p, 9, 51)) / DISC
    turn = np.arctan2(y, x)
    lines = np.cos(turn * 11 + 1.5 * noise(p, 7, 52)) * np.exp(-(((q - 0.72) / 0.24) ** 2))
    z = DISC * (0.10 * np.exp(-(((q - 0.80) / 0.18) ** 2)) - 0.26 * np.exp(-((q / 0.50) ** 2)) + 0.022 * lines) + 0.35 * noise(p, 4, 53) + 0.5 * noise(p, 11, 54)
    pale = np.clip(np.exp(-(((q - 0.80) / 0.26) ** 2)) * (0.8 + 0.3 * lines), 0, 1)
    return [_fine("flesh", u, v, z, p + (0, 0, 9000), open=np.clip(1 - 0.85 * np.exp(-((q / 0.45) ** 2)), 0, 1), pale=pale)]


def _lid(number):
    """An eye's lid from its rim (below) to where it sinks into the arm: smooth, wet, drawn into rings."""
    u, v = _flat(50, 0.5)
    p = _round(u, v, 0 * u, 0)
    rings = ridges(np.stack((v * 1.5 + 2.5 * noise(p, 30, 61), 0 * u, noise(p, 50, 62) * 6), -1), 9, 63, 2)
    z = 3.4 * (rings - 0.6) * np.clip(v / 12, 0, 1) + 1.1 * np.exp(-(((v - 3) / 2.5) ** 2)) + 0.5 * noise(p, 13, 64)
    return [_fine("flesh", u, v, z, _round(u, v, z, number), open=np.clip(0.55 + 0.4 * rings, 0, 1), pale=0.16 * np.exp(-((v / 5) ** 2)))]


#: The eyeball's picture: 64 cm from its middle lie 100 degrees from its front.
DEGREES, REACH = 100.0, 62.0


def _eye(number):
    """Three eyes seen straight on, unrolled: as far from the picture's middle as from the eye's front."""
    u, v = np.meshgrid(np.arange(-5, WIDE + 6, 0.5), np.arange(-5, 136, 0.5), indexing="ij")
    k = np.clip(np.floor(u / TILE), 0, 2)
    x, y = u - TILE * (k + 0.5), v - 65
    far = np.hypot(x, y)
    a = np.minimum(far / REACH * np.radians(DEGREES), np.pi * 0.72)
    way = np.stack((x, y), -1) / np.maximum(far, 1e-6)[..., None]
    ball = 4.0 * np.stack((np.sin(a) * way[..., 0], np.sin(a) * way[..., 1], np.cos(a)), -1)
    narrow = np.array((0.42, 0.58, 0.34))[k.astype(int)]
    return [_fine("eye", u, v, 0 * u, ball + np.stack((0 * k, 0 * k, 40 * k), -1), tip=np.minimum(a / (np.pi / 2), 1), slit=np.hypot(ball[..., 0] / narrow, ball[..., 1] / 1.75))]


# the brood ---------------------------------------------------------------------------------------------------------------------

SACS = (0, 2, 4)
TO_CAMERA, SCREEN_UP = np.array((0.0, -0.5, 0.866)), np.array((0.0, 0.866, 0.5))
#: Where the eye lies in a sac: in its own middle, seen from the camera.
MIDDLE = np.array((0.0, 0.0, 30.0))


def fine_sac(k):
    """The approved brood sac; inside it lies an eye instead of a curled body."""
    import void_town_brood as brood

    corners, faces, layers = brood.sac(SACS[k], False)
    q = np.stack((corners[:, 0] - (0.0, 3.0, -4.0)[k], (corners - MIDDLE) @ SCREEN_UP - (0.0, -2.0, 3.0)[k]), 1)
    q = q + 1.3 * np.stack([noise(np.c_[q, 0 * q[:, :1]], 9, s + k) for s in (71, 72)], 1)
    turn = (0.15, -0.35, 0.6)[k]
    q = q @ np.array(((np.cos(turn), -np.sin(turn)), (np.sin(turn), np.cos(turn))))
    far = np.hypot(*q.T)
    slit = np.clip((1.15 - np.hypot(q[:, 0] / 2.7, q[:, 1] / 11.5)) / 0.3, 0, 1)
    rays = 0.5 + 0.5 * np.cos(np.arctan2(q[:, 1], q[:, 0]) * 23 + 2 * noise(np.c_[q, 0 * q[:, :1]], 5, 75))
    rim = np.exp(-(((far - 15.0) / 1.8) ** 2))
    iris = np.clip((15.5 - far) / 2, 0, 1) * (0.72 + 0.28 * rays)
    layers = dict(layers)
    layers["thin"] = layers["thin"] * np.clip(iris + 0.34 * np.exp(-(((far - 17) / 9).clip(0) ** 2)), 0, 1)
    layers["body"] = np.maximum(slit, 0.85 * rim)
    layers["vein"] = layers["vein"] * np.where(far < 14, 0.45, 1.0)
    return corners, faces, layers


def light_sac(k):
    """The same sac of 16 x 9 faces, a fold on top, a skirt on the ground; its corners lie on the fine one's. Kept in a file, for Blender alone can make the fine one."""
    kept = pathlib.Path(__file__).with_name("void_piece_sacs.npz")
    if kept.exists() and f"corners_{k}" in np.load(kept):
        got = np.load(kept)
        return got[f"corners_{k}"], got[f"faces_{k}"]
    corners, _, _ = fine_sac(k)
    around, rows = 16, 11
    heart = np.array((0, 3.0, 20.0))
    way = corners - heart
    far = np.linalg.norm(way, axis=1)
    way /= far[:, None]
    out = []
    for up in np.linspace(-0.62, 1.50, rows):
        for a in np.arange(around) * 2 * np.pi / around + 0.1:
            d = np.array((np.cos(up) * np.cos(a), np.cos(up) * np.sin(a), np.sin(up)))
            near = way @ d
            some = near > max(0.985, np.partition(near, -12)[-12] - 1e-9)
            p = heart + d * np.quantile(far[some], 0.8)
            out.append(p)
    p = np.array(out)
    p[:, 2] = np.maximum(p[:, 2], -3)
    p[:around, 2] = -3
    faces = [(r * around + j, r * around + (j + 1) % around, (r + 1) * around + (j + 1) % around, (r + 1) * around + j) for r in range(rows - 1) for j in range(around)]
    last = (rows - 1) * around
    faces += [(last + j, last + j + 1, last + around - 2 - j, last + around - 1 - j) for j in range(around // 2 - 1)]
    return p, np.array(faces)


def smooth_normals(corners, faces):
    n = np.cross(corners[faces[:, 2]] - corners[faces[:, 0]], corners[faces[:, 3]] - corners[faces[:, 1]])
    out = np.zeros_like(corners)
    for c in range(4):
        np.add.at(out, faces[:, c], n)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)


#: A sac's place on its tile: its middle as the camera sees it lies here.
SAC_AT = np.array((TILE / 2, 56.0))


def seen(p):
    """A place as the game's camera sees it: across, up, towards it."""
    return np.stack((p[..., 0], p @ SCREEN_UP, p @ TO_CAMERA), -1)


def _sac(number):
    out = []
    for k in range(3):
        corners, faces, layers = fine_sac(k)
        low, own = light_sac(k)
        shift = (TILE * k + SAC_AT[0], SAC_AT[1] - MIDDLE @ SCREEN_UP, -60.0)
        out.append(taking.Fine("sac", seen(corners) + shift, faces, corners + 300.0 * k, layers, (seen(low) + shift, own, None)))
    return out


MAKERS = {"skin": _skin, "growth": _growth, "sucker": _sucker, "lid": _lid, "slime": _slime, "sac": _sac, "eye": _eye}


def looks_of():
    import void_town_brood as brood
    import void_town_looks as looks

    def dull(material, by=0.08):
        """A picture of 2.5 points a cm loses the finest bumps; what they did to the shine is roughness here."""
        tree = material.node_tree
        socket = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Roughness"]
        more = tree.nodes.new("ShaderNodeMath")
        more.inputs[1].default_value = by
        tree.links.new(socket.links[0].from_socket, more.inputs[0])
        tree.links.new(more.outputs[0], socket)
        return material

    return {"flesh": dull(looks.flesh()), "slime": dull(looks.flesh("slime", 2.6), -0.10), "eye": looks.dim_eye(), "sac": brood.material()}


# bodies -------------------------------------------------------------------------------------------------------------------------


class Living:
    """`void_piece_house.Body` with what moves: see the top of this file."""

    def __init__(self):
        self.parts, self.many, self.eyes = [], 0, []

    def add(self, corners, faces, laid, tone=0.5, kind=SKIN, share=0.0, pivot=(0, 0, 0), hinge=(0, 0, 0), lid=0.0):
        corners, faces = np.asarray(corners, float).reshape(-1, 3), np.asarray(faces, int).reshape(-1, 4)
        n = len(corners)
        color = np.stack([np.broadcast_to(np.asarray(v, float), (n,)) for v in (tone, kind, 0.0, share)], 1)
        self.parts.append((corners, faces + self.many, np.asarray(laid, float).reshape(-1, 4, 2), color, np.broadcast_to(np.asarray(pivot, float), (n, 3)), np.broadcast_to(np.asarray(hinge, float), (n, 3)), np.broadcast_to(np.asarray(lid, float), (n,))))
        self.many += n

    def all(self):
        """Corners, faces, tone, places, then color (4), pivot (3), hinge (3) and lid for each corner."""
        c, f, l, color, pivot, hinge, lid = (np.concatenate(v) for v in zip(*self.parts, strict=True))
        return c, f, color[:, 0], l, color, pivot, hinge, lid


def moved(made, open_=1.0, look=(0.0, 0.0)):
    """The large eyes as the game's material turns them: `open_` 0 closes the lids, `look` turns the ball up and to its left (radians).
    A lid's hinge is the line it turns about; a ball's is the way it looks."""
    corners, faces, tone, laid, color, pivot, hinge, lid = made
    corners = corners.copy()
    turning = np.linalg.norm(hinge, axis=1) > 0.5
    # A LID knows how far it stands open: that is the length of its hinge less one.
    axis = hinge / np.maximum(np.linalg.norm(hinge, axis=1, keepdims=True), 1e-9)
    wide = (np.linalg.norm(hinge, axis=1) - 1 + 0.14) * np.abs(lid)     # a little over each other when shut
    ball = lid == 0
    up = np.where(np.abs(axis[:, 2:]) < 0.94, np.array((0, 0, 1.0)), np.array((0, 1.0, 0)))
    across = np.cross(up, axis)
    across /= np.maximum(np.linalg.norm(across, axis=1, keepdims=True), 1e-9)
    for turn, about in ((np.where(ball, -look[0], lid * wide * (1 - open_)), np.where(ball[:, None], across, axis)), (np.where(ball, look[1], 0.0), np.cross(axis, across))):
        p = corners - pivot
        c, s = np.cos(turn)[:, None], np.sin(turn)[:, None]
        q = p * c + np.cross(about, p) * s + about * (about * p).sum(1, keepdims=True) * (1 - c)
        corners[turning] = (q + pivot)[turning]
    return corners, faces, tone, laid, color, pivot, hinge, lid


def _directions(path):
    along = np.gradient(path, axis=0)
    along /= np.linalg.norm(along, axis=1, keepdims=True)
    up = np.array((0, 0, 1.0)) if abs(along[0][2]) < 0.9 else np.array((0, 1.0, 0))
    ups = np.empty_like(path)
    for i, w in enumerate(along):
        up = up - w * (up @ w)
        up = up / np.linalg.norm(up)
        ups[i] = up
    return along, ups, np.cross(along, ups)


def eye(body, rng, at, out, size, share, kind=0, turn=0.0, fine=True, wide=None):
    """An eye of ball radius `size` whose middle is `at`, looking along `out`. `fine`: two lids that turn; else the lids are one ring that stays."""
    z = np.asarray(out, float) / np.linalg.norm(out)
    y = np.array((0, 0, 1.0)) - z * z[2] if abs(z[2]) < 0.94 else np.array((0, 1.0, 0)) - z * z[1]
    y /= np.linalg.norm(y)
    x = np.cross(y, z)
    x, y = np.cos(turn) * x + np.sin(turn) * y, -np.sin(turn) * x + np.cos(turn) * y
    turned = np.stack((x, y, z), 1)
    around, rings = (12, (0.14, 0.45, 0.80, 1.20, 1.62)) if fine else (8, (0.35, 0.95, 1.45))
    a = np.arange(around) * 2 * np.pi / around
    rows = []
    for t in rings:
        # THE CORNEA stands out over the iris.
        r = 1 + (0.085 * np.clip(1 - (t / 0.78) ** 2, 0, 1) ** 0.7 if fine else 0.0)
        rows.append(np.stack((r * np.sin(t) * np.cos(a), r * np.sin(t) * np.sin(a), np.full(around, r * np.cos(t))), 1))
    p = np.vstack(rows)
    faces = [(k * around + j, (k + 1) * around + j, (k + 1) * around + (j + 1) % around, k * around + (j + 1) % around) for k in range(len(rings) - 1) for j in range(around)]
    faces += [(j, j + 1, around - 2 - j, around - 1 - j) for j in range(around // 2 - 1)]
    flat = np.concatenate([np.stack((np.cos(a), np.sin(a)), 1) * t for t in rings]) * REACH / np.radians(DEGREES)
    middle = np.array((TILE * (kind + 0.5), 65.0))
    laid = PANELS["eye"].at(*np.moveaxis(flat[np.array(faces)] + middle, -1, 0))
    at = np.asarray(at, float)
    body.add(p * size @ turned.T + at, faces, laid, 0.5, BALL, share, at, z if fine else 0 * z)     # a ball's hinge is where it looks
    start = float(rng.integers(0, 260))
    if not fine:
        # A RING OF SKIN round a small eye: its opening is half shut.
        n, rows = 12, []
        b = np.arange(n) * 2 * np.pi / n
        for w, h, up in ((0.98, 0.62 if wide is None else wide, 0.62), (1.18, 0.90, 0.72), (1.72, 1.60, 0.10), (2.1, 2.0, -0.75)):
            rows.append(np.stack((w * np.cos(b), h * np.sin(b), np.full(n, up) + (0.25 * (1 - np.abs(np.cos(b))) if up > 0.3 else 0)), 1))
        p = np.vstack(rows)
        faces = [(k * n + j, (k + 1) * n + j, (k + 1) * n + (j + 1) % n, k * n + (j + 1) % n) for k in range(3) for j in range(n)]
        laid = [PANELS["lid"].at(start + np.array((j, j, j + 1, j + 1)) * 10, np.array((k, k + 1, k + 1, k)) * 16 + 0.5) for k in range(3) for j in range(n)]
        body.add(p * size @ turned.T + at, faces, laid, 0.5, LID, share)
        return
    # TWO LIDS: shells that turn about the eye's own across; each from its open rim back to where the arm's skin takes it in.
    opening = (0.72, 0.56) if wide is None else wide
    along, over = 9, 5
    for s, rim in ((1, opening[0]), (-1, opening[1])):
        u = np.linspace(-1, 1, along)
        # ROUND to the eye's corners, where the two lids meet in one point.
        cross, squeeze = np.sin(1.52 * u), np.cos(1.52 * u)
        rows = []
        for k, t in enumerate(np.linspace(0, 1, over)):
            angle = rim + t * (2.15 - rim)
            r = np.array((1.06, 1.25, 1.35, 1.36, 1.22))[k]
            rows.append(np.stack((cross * r, s * np.sin(angle) * r * squeeze, np.cos(angle) * r * squeeze), 1))
        p = np.vstack(rows)
        faces = [(k * along + j, k * along + j + 1, (k + 1) * along + j + 1, (k + 1) * along + j) for k in range(over - 1) for j in range(along - 1)]
        if s < 0:
            faces = [f[::-1] for f in faces]
        place = PANELS["lid"].at(start + (np.tile(u, over) + 1) * 60, np.repeat(np.linspace(0.5, 49.5, over), along))
        body.add(p * size @ turned.T + at, faces, place[np.array(faces)], 0.5, LID, share, at, x * (1 + rim), s)
    body.eyes.append({"at": at.round(1).tolist(), "out": z.round(3).tolist(), "size": round(float(size), 1), "share": round(float(share), 3)})


def arm(path, thick, seed, eyes=(), small=6, steps=28, around=14, suckers=1.0, tip=1.0, end_eye=None, face=(0.0, -0.5, 0.866), eye_side=None):
    """An arm along a line with a thickness at each of its points.

    `eyes`: large ones, as (share along the arm, radius as a share of its thickness there, how far round from the side that faces the camera).
    `end_eye`: the arm ends in an eye instead of a tip, of this radius as a share of its thickness. `suckers` is how many of them there are."""
    rng, body = np.random.default_rng(seed), Living()
    path, thick = np.asarray(path, float), np.asarray(thick, float)
    body.path, body.thick = path, thick
    step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
    thick = thick * (1 + 0.10 * noise(np.c_[step, step * 0, step * 0 + seed % 997], 150, 3))
    # LENGTHS ALONG THE ARM are counted in its own thickness, so the picture is as large along it as round it.
    run = np.r_[0, np.cumsum(np.diff(step) * THICK / np.maximum(0.5 * (thick[1:] + thick[:-1]), 19))]
    apart = WIDE / steps
    start = 4 * apart * int(rng.integers(steps // 4))
    # DEEP DOWN, where haze lies over it, its rings lie twice as far apart.
    v, high = [0.0], np.interp(np.arange(0, run[-1] + 3 * apart, apart), run, path[:, 2])
    while v[-1] + apart < run[-1]:
        k = round(v[-1] / apart)
        many = 4 if k % 4 == 0 and high[k] < -620 else 2 if k % 2 == 0 and high[k] < -260 else 1
        v.append(v[-1] + apart * (many if v[-1] + many * apart < run[-1] else 1))
    v = np.array(v)
    s = np.interp(v, run, step)
    p = np.stack([np.interp(s, step, path[:, k]) for k in range(3)], 1)
    r = np.interp(s, step, thick)
    share = s / step[-1]
    along, ups, sides = _directions(p)
    low = low_skin()
    # THE SUCKERS' SIDE turns slowly round the arm (`arm_shape`).
    roll = np.zeros(len(s)) + 1.9 * noise(np.c_[s, s * 0 + 9, s * 0 + seed % 991], 360, 5)
    a = np.arange(around) * 2 * np.pi / around
    n = round(ROUND)

    def lift(v_, a_):
        """Of the picture's skin at a place, for an arm of one centimetre."""
        i, j = ((v_ + start) % WIDE).astype(int), (np.round(a_ / (2 * np.pi) * n)).astype(int) % n
        return low[i % int(WIDE), j] / THICK

    angles = a[None] + roll[:, None]
    out = np.cos(angles)[..., None] * sides[:, None] + np.sin(angles)[..., None] * ups[:, None]
    far = r[:, None] * (1 + 1.25 * lift(np.repeat(v[:, None], around, 1), np.repeat(a[None], len(v), 0)))
    corners = p[:, None] + far[..., None] * out
    faces, laid = [], []
    for k in range(len(v) - 1):
        u0, u1 = (start + v[k] + 0.001) % WIDE, v[k + 1] - v[k]
        for j in range(around):
            m = (j + 1) % around
            faces.append((k * around + j, k * around + m, (k + 1) * around + m, (k + 1) * around + j))
            laid.append(PANELS["skin"].at((u0, u0, u0 + u1, u0 + u1), np.array((j, j + 1, j + 1, j)) * ROUND / around))
    shares = np.repeat(share, around)
    last = (len(v) - 1) * around
    flat = corners.reshape(-1, 3)
    if end_eye is None:
        # ITS TIP is round and closed.
        ring = p[-1] + 0.55 * (flat[last:] - p[-1]) + along[-1] * r[-1] * 0.7
        flat = np.vstack((flat, ring))
        shares = np.r_[shares, np.ones(around)]
        faces += [(last + j, last + (j + 1) % around, last + around + (j + 1) % around, last + around + j) for j in range(around)]
        laid += [PANELS["skin"].at((1, 1, 9, 9), np.array((j, j + 1, j + 1, j)) * ROUND / around) for j in range(around)]
        last += around
        faces += [(last + j, last + j + 1, last + around - 2 - j, last + around - 1 - j) for j in range(around // 2 - 1)]
        laid += [PANELS["skin"].at((1, 1, 9, 9), (20, 28, 28, 20))] * (around // 2 - 1)
    # OUTWARD: the ring runs against the arm's own direction.
    body.add(flat, [f[::-1] for f in faces], [np.asarray(q)[::-1] for q in laid], 0.5, SKIN, shares)

    def skin(v_, a_):
        """A place on the arm's skin and the way out of it; `a_` is counted in the picture (suckers at -90 degrees)."""
        w = np.array([np.interp(v_, v, q) for q in (*p.T, r, roll, share)])
        k = int(np.clip(np.searchsorted(v, v_), 1, len(v) - 1))
        t = a_ + w[4]
        o = np.cos(t) * sides[k] + np.sin(t) * ups[k]
        o /= np.linalg.norm(o)
        return w[:3] + o * w[3] * (1 + 1.25 * float(lift(np.array([v_]), np.array([a_]))[0])), o, w[3], w[5], along[k]

    # SUCKERS in two rows.
    at, k = 8.0, int(rng.integers(2))
    while at < v[-1] - 8 and suckers:
        size = 0.30 * THICK
        place, o, thick_, share_, way = skin(at, -np.pi / 2 + (0.46 if k % 2 else -0.46))
        size *= thick_ / THICK * rng.uniform(0.9, 1.08)
        if size > 3.2 and rng.random() < suckers and not (place[2] < -300):
            b = np.arange(6) * np.pi / 3 + rng.uniform(0, 1)
            side = np.cross(o, way)
            rows = [(1.16, -0.16), (0.86, 0.34), (0.42, 0.20)]
            q = np.vstack([place + size * (w * (np.outer(np.cos(b), way) + np.outer(np.sin(b), side)) + h * o) for w, h in rows])
            f = [(i * 6 + j, i * 6 + (j + 1) % 6, i * 6 + 6 + (j + 1) % 6, i * 6 + 6 + j) for i in (0, 1) for j in range(6)] + [(12, 13, 14, 15), (12, 15, 16, 17)]
            tile = 40 * int(rng.integers(10)) + 20
            at_ = np.vstack([np.stack((np.cos(b), np.sin(b)), 1) * w * DISC for w, _ in rows]) + (tile, 20)
            # Turned outward: the ring runs from `way` to `side`, whose cross is -o or o.
            if np.cross(way, side) @ o < 0:
                f = [g[::-1] for g in f]
            body.add(q, f, PANELS["sucker"].at(*np.moveaxis(at_[np.array(f)], -1, 0)), rng.uniform(0.46, 0.58), SUCKER, share_)
        at += 0.30 * THICK * 1.04
        k += 1
    # EYES: the large ones where they are told, small ones near them.
    face = np.asarray(face, float) / np.linalg.norm(face)
    told = []
    for share_, size, aside, *more in eyes:
        v_ = float(np.interp(share_, share, v))
        k = int(np.clip(np.searchsorted(v, v_), 0, len(v) - 1))
        t = np.arctan2(ups[k] @ face, sides[k] @ face) - roll[k] + aside
        place, o, thick_, own, _ = skin(v_, t)
        radius = 1.3 * size * thick_
        look = o + 0.35 * face
        eye(body, rng, place - o * radius * 0.28, look, radius, own, int(rng.integers(3)), more[0] if more else rng.uniform(-0.5, 0.5))
        told.append((v_, t, 1.3 * size))
    for _ in range(small):
        v0, t0, size0 = told[int(rng.integers(len(told)))] if told and rng.random() < 0.7 else (rng.uniform(0.3, 0.9) * v[-1], rng.uniform(0, 6.28), 0.2)
        for _ in range(12):
            v_, t = v0 + rng.choice((-1, 1)) * rng.uniform(34, 95), t0 + rng.uniform(-0.9, 0.9)
            size = rng.choice((0.13, 0.09, 0.065))
            off = (t + np.pi / 2 + np.pi) % (2 * np.pi) - np.pi
            if 15 < v_ < v[-1] - 30 and abs(off) > 0.95 and all(np.hypot(v_ - q[0], (t - q[1]) * THICK) > 62 * (q[2] + size) + 6 for q in told):
                place, o, thick_, own, _ = skin(v_, t)
                eye(body, rng, place - o * size * thick_ * 0.15, o + 0.35 * face, size * thick_, own, int(rng.integers(3)), rng.uniform(-0.6, 0.6), False)
                told.append((v_, t, size))
                break
    if end_eye:
        radius = end_eye * r[-1]
        look = along[-1] if eye_side is None else along[-1] + np.asarray(eye_side, float)
        eye(body, rng, p[-1] + along[-1] * radius * 0.30, look, radius, 1.0, 0, 0.1, True, (0.80, 0.66))
    return body


# the nine arms ------------------------------------------------------------------------------------------------------------------

DEEP = -1250.0


def _arm(points, thick, seed, count=150, **more):
    line = spline(np.array(points, float), count)
    t = np.linspace(0, 1, count)
    return arm(line, np.interp(t, np.linspace(0, 1, len(thick)), thick), seed, **more)


def _curl(middle, radius, start, turns_, lean, count=9):
    """Places on a spiral that winds up into itself, in an upright plane that looks along `lean` (radians)."""
    out = []
    for t in np.linspace(0, 1, count):
        a, r = start + t * turns_ * 2 * np.pi, radius * (1 - 0.80 * t)
        out.append((middle[0] + r * np.cos(a) * np.cos(lean), middle[1] + r * np.cos(a) * np.sin(lean), middle[2] + r * np.sin(a)))
    return out


def stand_1():
    """Rises high in a bow and rolls its tip up into itself."""
    return _arm([(-120, 260, DEEP), (-60, 160, -420), (10, 20, -60), (40, -10, 130), (20, 20, 290), *_curl((-62, 30, 330), 78, 0.1, 1.25, 0.15)], (64, 58, 50, 42, 32, 20, 10), 1101, eyes=((0.62, 0.30, 0.25), (0.73, 0.22, -0.5)))


def stand_2():
    """Stands like a stump and ends in one large eye that looks about."""
    return _arm([(90, 320, DEEP), (40, 190, -430), (-10, 40, -90), (-20, -6, 70), (0, -22, 165), (22, -62, 226)], (70, 62, 54, 47, 42, 40), 1202, eyes=((0.80, 0.22, 0.9), (0.66, 0.28, -0.7)), end_eye=0.84, eye_side=(0.0, -0.35, 0.35), suckers=0.9)


def stand_3():
    """A loop: it comes up, bends over and goes down again; no tip is seen."""
    return _arm([(-330, 150, DEEP), (-250, 90, -380), (-170, 10, -40), (-95, -20, 88), (0, -26, 132), (100, 0, 84), (190, 60, -60), (290, 170, -420), (350, 250, DEEP)], (50, 54, 52, 48, 46, 44, 42, 40), 1303, eyes=((0.43, 0.30, -0.2), (0.58, 0.20, 0.4)), suckers=0.75, steps=28)


def stand_4():
    """Leans out over the depth, away from the ground, and hangs down again with a rolled tip."""
    return _arm([(40, 60, DEEP), (-10, 40, -430), (-30, 0, -80), (20, 10, 130), (110, 70, 236), (230, 150, 236), *_curl((262, 176, 140), 66, 1.2, -1.15, 0.55)], (60, 54, 47, 41, 34, 24, 15, 9), 1404, eyes=((0.50, 0.24, 0.1), (0.60, 0.30, 0.5)), suckers=0.8)


def stand_5():
    """Low and thick: only its back stands out of the edge; large eyes sit on it."""
    return _arm([(-210, 300, DEEP), (-170, 170, -430), (-120, 50, -120), (-60, -8, 6), (40, -14, 40), (130, 40, -30), (190, 150, -210), (230, 290, -560)], (66, 70, 66, 62, 58, 52, 44, 30), 1505, eyes=((0.50, 0.34, -0.1), (0.62, 0.20, 0.7), (0.41, 0.19, 0.5)), suckers=0.8)


def edge_1():
    """Comes from under the town up over an edge (which runs along x at y = 0), lies on the stone, runs along it and goes down over it again, so no tip is seen."""
    return _arm([(230, -330, -560), (215, -60, -440), (130, 110, -250), (44, 84, -90), (4, 14, 8), (-30, -92, 25), (-112, -152, 21), (-214, -150, 15), (-312, -106, 8), (-384, -44, 2), (-436, 16, -34), (-452, 48, -96)], (30, 52, 54, 50, 44, 39, 33, 26, 19, 13, 9, 6), 1606, eyes=((0.50, 0.28, 0.0), (0.62, 0.24, 0.35)), suckers=0.7, steps=26)


def edge_2():
    """A thicker one that only lays its bend over the edge and hangs down again beside it."""
    return _arm([(-330, -320, -560), (-310, -60, -430), (-220, 120, -240), (-140, 86, -90), (-100, 4, 22), (-40, -66, 34), (50, -84, 34), (122, -36, 26), (176, 76, -90), (262, 118, -250), (330, -40, -430), (345, -300, -560)], (26, 50, 56, 55, 52, 50, 48, 46, 42, 40, 36, 20), 1707, eyes=((0.46, 0.32, 0.1), (0.57, 0.22, -0.4)), suckers=0.75, steps=28)


def _city(points, thick, seed, **more):
    line = spline(np.array(points[::-1], float), 260)
    t = np.linspace(1, 0, 260)
    return arm(line, thick * np.interp(t, (0, 0.06, 0.2, 0.45, 0.8, 1), (0.15, 0.7, 1.15, 1.7, 3.0, 0.5)), seed, **more)


def city_1():
    """ONLY FOR THE HOLE in the last floor's chapel: from the rim down to the burning city, 65 m deep, as picture 3's. It leads away from the camera, to the right;
    its rim is the origin, the stone it lies on is toward -y."""
    return _city([(0, -263, -8), (0, -126, 14), (0, -6, 10), (187, -173, -195), (762, -722, -780), (2404, -2218, -2340), (4997, -4164, -4550), (7058, -5303, -6240), (7346, -5536, -6475), (7406, -5977, -6495)], 47, 2010, eyes=((0.964, 0.24, 0.1), (0.945, 0.17, 0.5)), steps=24, small=5)


def city_2():
    """The same to the left."""
    return _city([(0, -241, -8), (0, -116, 14), (0, -6, 10), (-164, -184, -195), (-643, -766, -780), (-1838, -2374, -2340), (-3325, -4555, -4550), (-4400, -5922, -6240), (-4588, -6178, -6475), (-4718, -5154, -6495)], 42, 2111, eyes=((0.958, 0.26, -0.1), (0.94, 0.16, 0.6)), steps=24, small=4, suckers=0.75)


def house_1():
    """Lies round a house of 2 x 2 cells as in picture 1: up out of the depth behind it, along its left wall, round its front corner, where it ends in an eye.
    Made for half measures of 328 x 290 cm (house_4, house_5, house_6); its origin is the house's."""
    return _arm([(-260, 830, DEEP), (-330, 660, -330), (-385, 470, -6), (-402, 300, 74), (-392, 120, 128), (-388, -60, 128), (-392, -220, 92), (-368, -352, 62), (-262, -410, 60)], (66, 62, 56, 52, 49, 47, 46, 45, 44), 1808, eyes=((0.56, 0.24, -0.25), (0.69, 0.26, 0.3), (0.83, 0.25, 0.1)), small=8, end_eye=0.80, eye_side=(0.25, -0.75, 0.55), steps=24, suckers=0.7)


def house_2():
    """Climbs over a house of 2 x 2 cells whose ridge runs from left to right (house_4, house_6): up its right wall, over the eaves, across the roof, and its
    tip lies rolled on the slates. Its origin is the house's."""
    return _arm([(760, 560, DEEP), (600, 420, -330), (470, 300, -10), (428, 160, 90), (414, 20, 190), (392, -96, 306), (300, -150, 452), (165, -60, 590), (40, 50, 600), (-60, 150, 512), (-150, 190, 462), (-215, 130, 486), (-190, 62, 540), (-140, 84, 536)], (64, 60, 54, 48, 44, 41, 37, 32, 27, 21, 16, 11, 8, 6), 1909, eyes=((0.42, 0.26, 0.0), (0.56, 0.30, 0.2)), small=4, steps=20, around=12, suckers=0.3)


# what the arms leave -------------------------------------------------------------------------------------------------------------


def patch(seed, wide, deep, thick, panel="growth", step=11.0, cords=7, ragged=0.42, up=False, eyes=2, root=(0.0, 0.0)):
    """A skin that has crept over a level: `wide` x `deep` cm, torn at its rim, at most `thick` high, with cords that run on beyond it. `up`: it lies on a wall (x and z),
    its root at the ground, and stands out toward -y."""
    rng, body = np.random.default_rng(seed), Living()
    shift = rng.uniform(0, 5000, 3)
    nu, nv = round(wide * 1.3 / step) + 1, round(deep * 1.3 / step) + 1
    u, v = np.meshgrid((np.arange(nu) - (nu - 1) / 2) * step, (np.arange(nv) - (nv - 1) / 2) * step, indexing="ij")
    u, v = u + rng.uniform(-0.1, 0.1, u.shape) * step, v + rng.uniform(-0.1, 0.1, u.shape) * step

    def much(x, y):
        p = np.stack((x, y, 0 * x), -1) + shift
        far = np.hypot((x - root[0]) / (0.5 * wide), (y - root[1]) / (0.5 * deep))
        a = np.arctan2(y - root[1], x - root[0])
        arms_ = ridges(np.stack((26 * np.cos(a), 26 * np.sin(a), 4 * far), -1) + shift, 15, 5, 2) - 0.58
        return 1 - far + ragged * 1.5 * arms_ * np.clip(far * 1.5, 0, 1) + 0.16 * noise(p, 30, 6)

    m = much(u, v)
    # THE RIM'S CORNERS go to where the skin really ends, so that its outline is torn and not stepped.
    e = 1.0
    for _ in range(4):
        g = np.stack(((much(u + e, v) - much(u - e, v)) / (2 * e), (much(u, v + e) - much(u, v - e)) / (2 * e)), -1)
        size = np.maximum((g**2).sum(-1), 1e-5)
        near = (m > -0.16) & (m < 0.07)
        go = np.clip(-(m / size)[..., None] * g, -0.55 * step, 0.55 * step) * near[..., None]
        u, v = u + go[..., 0], v + go[..., 1]
        m = much(u, v)
    faces = grid(nu, nv)
    inside = m.ravel()
    faces = faces[(inside[faces] > -0.02).sum(1) >= 4]
    p = np.stack((u, v, 0 * u), -1)
    bump = ridges(p + shift, 52, 34, 1)
    z = thick * np.clip(m / 0.34, 0, 1) ** 0.6 * np.clip(0.42 + 0.75 * bump, 0, 1) - 0.8 * (m < 0.05)
    used = np.unique(faces)
    number = np.full(u.size, -1)
    number[used] = np.arange(len(used))
    flat = np.stack((u, v, z), -1).reshape(-1, 3)[used]
    high = PANELS[panel].high
    off = np.array((WIDE / 2, high / 2))
    squeeze = min(1.0, (high - 2) / max(np.ptp(flat[:, 1]), 1), (WIDE - 2) / np.ptp(flat[:, 0]))
    centre = (flat.min(0) + flat.max(0))[:2] / 2

    def put(q, f, laid, **more):
        if up:
            q = np.stack((q[:, 0], -q[:, 2], q[:, 1]), 1)
        body.add(q, f, laid, **more)

    put(flat, number[faces], PANELS[panel].at(*np.moveaxis((flat[:, :2] - centre)[number[faces]] * squeeze + off, -1, 0)), tone=0.5)
    # CORDS run out of it, fork and end; they lie flat.
    edge = np.nonzero((m.ravel() > 0.02) & (m.ravel() < 0.22))[0]
    todo = [(k, 1.0) for k in rng.choice(edge, min(cords, len(edge)), replace=False)]
    for k, big in todo:
        at = np.array((u.ravel()[k], v.ravel()[k]))
        angle = np.arctan2(at[1] - root[1], at[0] - root[0]) + rng.normal(0, 0.35)
        line, radii, r = [at - 10 * np.array((np.cos(angle), np.sin(angle)))], [3.2], rng.uniform(2.2, 3.4) * big
        for _ in range(int(rng.integers(5, 10))):
            line.append(at)
            radii.append(r)
            angle += rng.normal(0, 0.38)
            at = at + rng.uniform(9, 13) * np.array((np.cos(angle), np.sin(angle)))
            r *= 0.84
        line, radii = np.array(line), np.array(radii)
        radii[-1] = 0.25
        way = np.gradient(line, axis=0)
        way /= np.linalg.norm(way, axis=1, keepdims=True)
        side = np.stack((-way[:, 1], way[:, 0]), 1)
        rows = np.stack([np.c_[line + side * w * radii[:, None] * 1.25, h * radii * 1.1 - 0.4] for w, h in ((-1, -0.1), (-0.5, 0.85), (0.5, 0.85), (1, -0.1))], 1)
        f = [(i * 4 + j, i * 4 + 4 + j, i * 4 + 5 + j, i * 4 + 1 + j) for i in range(len(line) - 1) for j in range(3)]
        long = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        u0, v0 = rng.uniform(5, 250), rng.uniform(10, high - 20)
        laid = [PANELS[panel].at(u0 + np.array((long[i], long[i + 1], long[i + 1], long[i])), v0 + np.array((j, j, j + 1, j + 1)) * 3.0) for i in range(len(line) - 1) for j in range(3)]
        put(rows.reshape(-1, 3), f, laid, tone=0.5)
    inner = np.nonzero(m.ravel() > 0.34)[0]
    made = []
    for k in rng.permutation(inner):
        if len(made) >= eyes:
            break
        q = np.array((u.ravel()[k], v.ravel()[k], z.ravel()[k]))
        if all(np.linalg.norm(q - o) > 46 for o in made):
            made.append(q)
            size = rng.choice((4.5, 6.5, 8.5))
            spot, out = (q - (0, 0, 0.62 * size)), np.array((*rng.normal(0, 0.15, 2), 1.0))
            if up:
                spot, out = np.array((spot[0], -spot[2], spot[1])), np.array((out[0], -1.0, 0.35))
            eye(body, rng, spot, out, size, 0.0, int(rng.integers(3)), rng.uniform(-0.4, 0.4), False)
    return body


def ground_1():
    return patch(2101, 330, 210, 5.5, cords=9, eyes=3)


def ground_2():
    return patch(2202, 210, 190, 5.0, cords=7, eyes=2)


def ground_3():
    """Along an edge or a wall's foot: long and narrow."""
    return patch(2303, 380, 110, 5.0, cords=8, eyes=2, root=(0, 20))


def ground_4():
    return patch(2404, 130, 110, 4.0, cords=6, eyes=1, step=11)


def wall_1():
    """Its foot is at z = 0, or a little below."""
    return _raised(patch(2505, 300, 250, 5.5, cords=8, eyes=3, up=True, root=(0, -60)), 118)


def wall_2():
    return _raised(patch(2606, 180, 260, 5.0, cords=6, eyes=2, up=True, root=(0, -70)), 124)


def wall_3():
    return _raised(patch(2707, 360, 130, 5.0, cords=9, eyes=2, up=True, root=(0, -25)), 50)


def wall_4():
    """High on a wall: its root is in its middle."""
    return _raised(patch(2808, 160, 140, 4.5, cords=8, eyes=1, up=True, step=11), 75)


def _raised(body, by):
    body.parts = [(c + (0, 0, by), f, laid, color, pivot + (0, 0, by), *more) for c, f, laid, color, pivot, *more in body.parts]
    return body


def sac(k):
    """Turned so that it looks at the game's camera: the eye within is drawn for that side."""
    body = Living()
    corners, faces = light_sac(k)
    n = smooth_normals(corners, faces)[faces].mean(1)
    front = n @ TO_CAMERA > 0.12
    q = seen(corners)[faces][:, :, :2] - (0, MIDDLE @ SCREEN_UP) + SAC_AT + (TILE * k, 0)
    a = np.arctan2(corners[faces][:, :, 1], corners[faces][:, :, 0])
    a = np.where(np.ptp(a, axis=1)[:, None] > 3, a % (2 * np.pi), a + 0.0)
    around = np.stack((corners[faces][:, :, 2] + 40, (a + np.pi) * 27 + 20), -1)
    laid = np.where(front[:, None, None], PANELS["sac"].at(q[..., 0], q[..., 1]), PANELS["skin"].at(around[..., 0], np.clip(around[..., 1], 1, 282)))
    body.add(corners, faces, laid, 0.5, SKIN, 0.0)
    return body


def slime_1():
    """A pool that has run together, 2.5 cm high."""
    return patch(2909, 190, 130, 2.5, "slime", 13, 5, 0.34, eyes=0)


def slime_2():
    """Strings between two neighbours 90 cm apart, hanging from about 50 cm down to the ground."""
    rng, body = np.random.default_rng(3010), Living()
    for _ in range(7):
        t = np.linspace(0, 1, 9)
        p, q = np.array((-45, rng.normal(0, 12), rng.uniform(22, 54))), np.array((45, rng.normal(0, 12), rng.uniform(20, 54)))
        line = p + (q - p) * t[:, None]
        line[:, 2] = np.maximum(line[:, 2] - 4 * rng.uniform(6, 20) * t * (1 - t), 1.5)
        radii = rng.uniform(0.6, 1.1) * (1 + 4.5 * np.abs(2 * t - 1) ** 5)
        b = np.arange(4) * np.pi / 2 + 0.4
        rows = np.stack([line + np.c_[0 * t, radii * np.cos(x), radii * np.sin(x)] for x in b], 1)
        f = [(i * 4 + j, i * 4 + (j + 1) % 4, i * 4 + 4 + (j + 1) % 4, i * 4 + 4 + j) for i in range(8) for j in range(4)]
        u0, v0 = rng.uniform(5, 290), rng.uniform(5, 80)
        body.add(rows.reshape(-1, 3), f, [PANELS["slime"].at(u0 + np.array((i, i, i + 1, i + 1)) * 11.5, v0 + np.array((j, j + 1, j + 1, j)) * 2.5) for i in range(8) for j in range(4)], 0.5)
    return body


ARMS = {"arm_stand_1": stand_1, "arm_stand_2": stand_2, "arm_stand_3": stand_3, "arm_stand_4": stand_4, "arm_stand_5": stand_5, "arm_edge_1": edge_1, "arm_edge_2": edge_2, "arm_house_1": house_1, "arm_house_2": house_2}
#: Beyond the nine: what goes down to the city.
CITY = {"arm_city_1": city_1, "arm_city_2": city_2}
LEFT = {"growth_ground_1": ground_1, "growth_ground_2": ground_2, "growth_ground_3": ground_3, "growth_ground_4": ground_4, "growth_wall_1": wall_1, "growth_wall_2": wall_2, "growth_wall_3": wall_3, "growth_wall_4": wall_4,
        "sac_1": lambda: sac(0), "sac_2": lambda: sac(1), "sac_3": lambda: sac(2), "slime_1": slime_1, "slime_2": slime_2}
CATALOGUE = ARMS | CITY | LEFT


def piece(name):
    """Corners, faces, tones, places in cm on the set, color, pivot, hinge, lid."""
    return CATALOGUE[name]().all()


if __name__ == "__main__":
    if "--" in sys.argv:
        folder, *only = sys.argv[sys.argv.index("--") + 1 :]
        kept = pathlib.Path(__file__).with_name("void_piece_sacs.npz")
        if "sac" in only or not only:
            kept.unlink(missing_ok=True)
            made = {}
            for k in range(3):
                made[f"corners_{k}"], made[f"faces_{k}"] = light_sac(k)
            np.savez_compressed(kept, **made)
        taking.take(pathlib.Path(folder), "living", PANELS, MAKERS, looks_of, fade=("skin",), only=only)
    else:
        for name in CATALOGUE:
            if name.startswith("sac") and not pathlib.Path(__file__).with_name("void_piece_sacs.npz").exists():
                continue
            corners, faces, _, laid, *_ = piece(name)
            lo, hi, ok = laid.min(1), laid.max(1), False
            for p in PANELS.values():
                ok = ok | ((lo >= (p.left - 4.01, p.low - 4.01)).all(1) & (hi <= (p.left + p.wide + 4.01, p.low + p.high + 4.01)).all(1))
            print(f"{name}: {2 * len(faces):,} triangles, {corners.min(0).round()} to {corners.max(0).round()}, outside their panel {int((ok == False).sum())}, large eyes {len(CATALOGUE[name]().eyes)}")  # noqa: E712
