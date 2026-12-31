"""Death's silent village: its surfaces as pictures that come again, which is what the game gets. Numbers only, no Blender.

`village_bake.py` draws each surface of the look sample flat, once, and hands the result to the functions here: `seamless` makes a picture
come again without a seam, `height_of` reads the height out of its slopes, `road` lays the ruts, the clods and the ice of the sample's
fine ground into the trodden earth. Every picture is an array whose first index runs UP the picture and whose second runs across it,
as Blender keeps them.
"""

from __future__ import annotations

import numpy as np
import village_scene_things as things

#: Every picture: how wide and how high it is in cm, and in points. None is wider than 10.24 m or larger than 2048 points.
PICTURES = {
    "earth_a": ((800, 800), (2048, 2048)), "earth_b": ((640, 640), (2048, 2048)), "trodden": ((512, 512), (1024, 1024)), "dug": ((400, 400), (1024, 1024)),
    "road": ((512, 2048), (512, 2048)), "boards": ((400, 400), (1024, 1024)), "shakes": ((400, 400), (1024, 1024)), "coffin": ((400, 400), (1024, 1024)),
    "field_stone": ((400, 400), (1024, 1024)), "chapel_stone": ((400, 400), (1024, 1024)), "grave_stone": ((400, 400), (1024, 1024)),
    "bone": ((400, 400), (1024, 1024)), "cloth": ((400, 400), (1024, 1024)), "bark": ((400, 400), (1024, 1024)),
}
#: Two more, made here and not drawn: where frost lies on what looks up (8 m), and which of the two earths lies where (51.2 m)
MASKS = {"frost": (800, 512), "which": (5120, 512)}
#: The ice in a rut: smooth, so that the moon glints in it
ICE_ROUGH, ICE_COLOUR = 0.14, (0.012, 0.016, 0.022)
#: THE ROAD is trodden flat between its ruts: its clods stand a third as high as the look sample's
ROAD_LUMPY = 0.5


def seamless(picture, vector=False):
    """The same picture, made to come again without a seam: its middle is laid over its own edges, and what the mixing takes from its
    contrast is given back. With `vector` the picture holds directions (a picture of slopes), which are made one long again."""
    a = np.asarray(picture, np.float64)
    high, wide = a.shape[:2]
    b = np.roll(a, (high // 2, wide // 2), (0, 1))
    y, x = np.meshgrid(np.arange(high) + 0.5, np.arange(wide) + 0.5, indexing="ij")
    # 1 in the middle, 0 at every edge.
    m = np.clip(1.5 * np.sin(np.pi * y / high) ** 2, 0, 1) * np.clip(1.5 * np.sin(np.pi * x / wide) ** 2, 0, 1)
    m = (m * m * (3 - 2 * m))[..., None] if a.ndim == 3 else m * m * (3 - 2 * m)
    if vector:
        out = 2 * (m * a + (1 - m) * b) - 1
        return (out / np.maximum(np.linalg.norm(out, axis=-1, keepdims=True), 1e-6) + 1) / 2
    mean = a.mean((0, 1))
    return mean + (m * (a - mean) + (1 - m) * (b - mean)) / np.sqrt(m * m + (1 - m) ** 2)


def height_of(slopes, cm):
    """The height in cm that a picture of slopes (red to the right, green up, as a game reads them) belongs to; `cm` is one point's width."""
    n = 2 * np.asarray(slopes, np.float64)[..., :3] - 1
    gx, gy = -n[..., 0] / np.maximum(n[..., 2], 0.05), -n[..., 1] / np.maximum(n[..., 2], 0.05)
    ky, kx = np.meshgrid(2 * np.pi * np.fft.fftfreq(n.shape[0], cm), 2 * np.pi * np.fft.fftfreq(n.shape[1], cm), indexing="ij")
    k2 = kx * kx + ky * ky
    k2[0, 0] = 1.0
    out = -1j * (kx * np.fft.fft2(gx) + ky * np.fft.fft2(gy)) / k2
    out[0, 0] = 0
    return np.real(np.fft.ifft2(out))


def slopes_of(height, cm):
    """The picture of slopes of a height in cm that comes again."""
    gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / (2 * cm)
    gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / (2 * cm)
    n = np.stack((-gx, -gy, np.ones_like(gx)), -1)
    return (n / np.linalg.norm(n, axis=-1, keepdims=True) + 1) / 2


def again(points, cells, seed):
    """Smooth noise between -1 and 1 over a square picture of `points` each way that comes again: `cells` lumps each way."""
    rng = np.random.default_rng(seed)
    value = rng.uniform(-1, 1, (cells, cells))
    t = (np.arange(points) + 0.5) * cells / points
    i, f = np.floor(t).astype(int), t - np.floor(t)
    f = f * f * f * (f * (f * 6 - 15) + 10)
    rows = value[i % cells] * (1 - f)[:, None] + value[(i + 1) % cells] * f[:, None]
    return rows[:, i % cells] * (1 - f)[None] + rows[:, (i + 1) % cells] * f[None]


def clouds(points, cells, seed, layers=4, rough=0.6):
    out, share, total = np.zeros((points, points)), 1.0, 0.0
    for k in range(layers):
        out += share * again(points, cells * 2**k, seed + 17 * k)
        total += share
        share *= rough
    return out / total


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def masks():
    """`frost`: where dirty frost lies on a thing that looks up, 0 to 1. `which`: where the thick frost lies on the land and where the
    thin, in soft lumps a seventh of the picture wide. `speck`: the frost's torn rim, lumps of a fortieth and a two-hundredth of it, as
    much above a half as below."""
    frost = smooth((0.5 + 0.5 * clouds(MASKS["frost"][1], 13, 5, 5, 0.7) + 0.17 * clouds(MASKS["frost"][1], 114, 6, 3, 0.7) - 0.56) / 0.30)
    which = np.clip(0.5 + 1.25 * clouds(MASKS["which"][1], 6, 7, 5, 0.62), 0, 1)
    speck = np.clip(0.5 + 0.75 * clouds(MASKS["which"][1], 40, 31, 2, 0.7) + 0.85 * clouds(MASKS["which"][1], 200, 37, 2, 0.7), 0, 1)
    return frost, which, speck


def road(colour, rough, height):
    """The road with its ruts: `colour`, `rough` and `height` are the trodden earth's pictures (1024 points to 5.12 m).

    Returns colour, roughness, height in cm and where the road's own picture is shown, all 2048 x 512 points of 1 cm, coming again after 20.48 m. A rut that
    lies in the moon's shadow is dark, and the water in the deepest has frozen: smooth and dark, so that the moon glints in it.
    """
    z, dark, water = (np.asarray(layer).T for layer in things.road_picture(ROAD_LUMPY))
    wide, long = things.ROAD_PICTURE
    fit = lambda a: np.tile(a[::2, ::2], (long // (a.shape[0] // 2), wide // (a.shape[1] // 2)) + (1,) * (a.ndim - 2))[:long, :wide]  # noqa: E731
    colour, rough, height = fit(colour), fit(rough), fit(height)
    colour = colour * (1 - 0.91 * np.clip(dark, 0, 1))[..., None] + np.array((0.0045, 0.0040, 0.0036)) * (0.91 * np.clip(dark, 0, 1))[..., None]
    # ICE: in the deepest ruts, and thin sheets of it beside them where the road lies low.
    ice = np.clip(water + 0.8 * smooth((-z - 3.4) / 1.2) * smooth((clouds(long, 24, 9)[:, :wide] + 0.05) / 0.2), 0, 1)
    colour = colour * (1 - ice)[..., None] + np.array(ICE_COLOUR) * ice[..., None]
    rough = rough * (1 - ice) + ICE_ROUGH * ice
    # WHERE THE ROAD'S OWN PICTURE IS SHOWN: in its ruts, on their crumbled edges and on the ice. Between them lies the ground itself,
    # trodden flat, so that the road has no border.
    shown = np.clip(1.6 * np.clip(dark, 0, 1) + ice + smooth((np.abs(z) - 1.3) / 1.6), 0, 1)
    return colour, rough, height * (1 - ice) + z, shown
