"""The one set of pictures all imps share: burnt crust, horn, claw and tooth. Worked out in numbers, no Blender.

    python tools/models/imp_pictures.py <folder>

writes `imp_colour.png`, `imp_normal.png` (Unreal's way round) and `imp_rough_shade_heat.png`, 1024 each way. The blue of the last is where heat
shows first: at the edges of the coals and in the cracks. The burnt skin has three parts beside each other: `CALM` for the head, `BROKEN` for the
body, `COALS` for the open back. A piece of skin takes any place inside its part, and the bare flesh for it lies `BARE` further down; horns, claws and teeth lie along their own strips.
"""

from __future__ import annotations

import pathlib
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from field import noise, ridges, shards  # noqa: E402

SIZE = 1024
#: How many points of the picture show one centimetre of skin.
FINE = 9.0
#: Left, bottom, wide, high, as shares of the picture.
CRUST = (0.0, 0.625, 1.0, 0.375)
CALM, BROKEN, COALS = (0.0, 0.625, 0.28, 0.375), (0.28, 0.625, 0.50, 0.375), (0.78, 0.625, 0.22, 0.375)
#: How far below the crust the bare flesh of the same place lies: the material reads both and says where the crust has come off.
BARE = 0.375
STRIPS = {"horn": (0.0, 0.135, 1.0, 0.10), "claw": (0.0, 0.015, 0.50, 0.10), "tooth": (0.52, 0.015, 0.36, 0.10), "eye": (0.90, 0.015, 0.09, 0.10)}


#: Three directions at right angles, none along an axis.
ASLANT = np.linalg.qr(np.array(((0.62, 0.35, 0.70), (-0.51, 0.86, 0.12), (0.33, -0.44, 0.83))))[0]


def step(x, low, high):
    t = np.clip((np.asarray(x, float) - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, share):
    share = np.asarray(share)[..., None]
    return np.asarray(a, float) * (1 - share) + np.asarray(b, float) * share


def crust():
    """Height in centimetres, colour, roughness, shade and heat of the burnt skin: rows from below, columns from the left."""
    high, wide = round(CRUST[3] * SIZE), round(CRUST[2] * SIZE)
    y, x = np.meshgrid(np.arange(high) / FINE, np.arange(wide) / FINE, indexing="ij")
    # THE SHEET LIES ASLANT in the noise: laid along its grid, the noise shows as small squares.
    p = np.stack((x, y, 0 * x), -1).reshape(-1, 3) @ ASLANT
    bent = p + 1.9 * np.stack((noise(p, 5, 501), noise(p, 5, 502), noise(p, 5, 515)), 1) + 0.6 * np.stack((noise(p, 1.6, 503), noise(p, 1.6, 504), noise(p, 1.6, 516)), 1)
    face, gap = shards(bent, 5.6, 505)
    small, thin = shards(bent, 2.1, 506)
    # NOT EVENLY BROKEN: here large plates, there it has crumbled into small ones, elsewhere the skin is only wrinkled.
    crumbled = step(noise(p, 11, 507), -0.15, 0.4)
    fine, grain = noise(p, 1.1, 509) * 0.6 + noise(p, 0.5, 517) * 0.4, noise(p, 0.27, 510)
    wide_crack = np.exp(-((gap / (0.15 + 0.12 * step(noise(p, 7, 518), -0.3, 0.6))) ** 2))
    thin_crack = np.exp(-((thin / 0.11) ** 2)) * crumbled
    lift = 0.26 * face + 0.15 * small * crumbled - 0.42 * wide_crack - 0.16 * thin_crack + 0.055 * fine + 0.025 * grain
    worn = step(lift + 0.10 * fine, 0.10, 0.34)
    colour = mix((0.021, 0.017, 0.0155), (0.046, 0.037, 0.032), step(fine + 0.6 * noise(p, 6, 512), -0.5, 0.7))
    colour = mix(colour, (0.100, 0.086, 0.076), 0.75 * worn)
    colour = mix(colour, (0.006, 0.004, 0.003), np.clip(wide_crack + 0.7 * thin_crack, 0, 1))
    glassy = step(noise(p, 3.5, 513), 0.25, 0.5)
    rough = np.clip(0.80 + 0.12 * fine - 0.34 * glassy, 0.3, 1)
    shade = np.clip(1 - 0.75 * wide_crack - 0.45 * thin_crack, 0, 1)
    heat = np.clip(np.maximum(np.exp(-((gap / 0.5) ** 2)), 0.75 * np.exp(-((thin / 0.26) ** 2)) * (0.4 + 0.6 * crumbled)) + 0.22 * noise(p, 2.5, 514), 0, 1)
    whole = [k.reshape(high, wide, *k.shape[1:]) for k in (lift, colour, rough, shade, heat)]
    for part, box in ((_calm, CALM), (_coals, COALS)):
        own = slice(round(box[0] * SIZE), round((box[0] + box[2]) * SIZE))
        q = p.reshape(high, wide, 3)[:, own].reshape(-1, 3)
        for all_, new in zip(whole, part(q), strict=True):
            all_[:, own] = new.reshape(high, -1, *all_.shape[2:])
    return whole


def _calm(p):
    """The head's skin, burnt fast to the skull: the body's own colours, but more finely drawn and with fewer cracks, so that sockets and jaw are not lost in them."""
    bent = p + 2.6 * np.stack([noise(p, 8, 561 + k) for k in range(3)], 1) + 0.5 * np.stack([noise(p, 1.8, 564 + k) for k in range(3)], 1)
    _, gap = shards(bent, 9.5, 567)
    crack = np.exp(-((gap / (0.17 + 0.16 * step(noise(p, 6, 568), -0.3, 0.6))) ** 2)) * step(noise(p, 8, 569), -0.40, -0.05)
    drawn = ridges(bent * (1, 1, 0.55), 2.4, 570, 2)
    fine, grain = noise(p, 1.0, 571) * 0.6 + noise(p, 0.45, 572) * 0.4, noise(p, 0.25, 573)
    pits = step(noise(p, 0.7, 574), 0.52, 0.72) * step(noise(p, 5, 575), 0.0, 0.4)
    lift = 0.24 * (drawn - 0.6) + 0.05 * fine + 0.02 * grain - 0.50 * crack - 0.12 * pits
    colour = mix((0.021, 0.017, 0.0155), (0.046, 0.037, 0.032), step(0.7 * noise(p, 6, 576) + 0.5 * fine, -0.5, 0.6))
    colour = mix(colour, (0.100, 0.086, 0.076), 0.6 * step(drawn + 0.15 * fine, 0.70, 0.98))
    colour = mix(colour, (0.006, 0.004, 0.003), np.clip(crack + 0.6 * pits, 0, 1))
    return lift, colour, np.clip(0.74 + 0.13 * fine, 0.3, 1), np.clip(1 - 0.8 * crack - 0.4 * pits, 0, 1), np.clip(np.exp(-((gap / 0.5) ** 2)) * 0.8, 0, 1)


def _coals(p):
    """What lies in the open back: single coals, black between them, ash on top. They are hottest along their edges, and not all of them burn."""
    bent = p + 0.7 * np.stack([noise(p, 2.4, 581 + k) for k in range(3)], 1)
    face, gap = shards(bent, 4.2, 584)
    fine, grain = noise(p, 0.8, 585), noise(p, 0.3, 586)
    top, between = step(gap, 0.25, 1.1), 1 - step(gap, 0.06, 0.24)
    ash = top * step(noise(p, 2.2, 587) + 0.4 * fine, -0.05, 0.4)
    lift = 0.75 * top + 0.22 * face + 0.05 * fine + 0.02 * grain - 0.3 * between
    colour = mix((0.012, 0.009, 0.008), (0.024, 0.019, 0.017), step(fine, -0.4, 0.5))
    colour = mix(mix(colour, (0.115, 0.104, 0.096), 0.55 * ash), (0.002, 0.001, 0.001), between)
    # THE EDGE burns, broken here and there; a thin split in a coal shows a little of it too.
    edge = np.maximum(np.exp(-(((gap - 0.42) / 0.24) ** 2)), 0.45 * step(gap, 0.3, 0.45) * np.exp(-(((gap - 0.4) / 0.6) ** 2))) * step(noise(p, 1.7, 588) + 0.25 * fine, -0.30, 0.15)
    split = step(ridges(bent, 1.9, 589, 1), 0.955, 0.995) * step(gap, 0.3, 0.6)
    heat = np.clip(edge + 0.55 * split, 0, 1) * step(noise(p, 3.4, 590), -0.40, 0.10)
    return lift, colour, np.clip(0.86 + 0.1 * fine, 0.3, 1), np.clip(1 - 0.9 * between, 0, 1), heat


def flesh():
    """What lies under the crust: meat dried hard over a fire, drawn into cords and folds, black where it was burnt through."""
    high, wide = round(CRUST[3] * SIZE), round(CRUST[2] * SIZE)
    y, x = np.meshgrid(np.arange(high) / FINE, np.arange(wide) / FINE, indexing="ij")
    p = np.stack((x, y, 0 * x), -1).reshape(-1, 3) @ ASLANT
    bent = p + 2.2 * np.stack((noise(p, 6, 541), noise(p, 6, 542), noise(p, 6, 543)), 1)
    cords, folds, fine = ridges(bent, 3.4, 544, 2), ridges(bent, 1.3, 545, 2), noise(p, 0.6, 546) * 0.6 + noise(p, 0.3, 547) * 0.4
    burnt, holes = step(noise(p, 8, 548) + 0.4 * noise(p, 2.4, 549), -0.05, 0.45), step(noise(p, 1.3, 550) + 0.3 * fine, 0.55, 0.75)
    lift = 0.34 * (cords - 0.6) + 0.16 * (folds - 0.6) + 0.03 * fine - 0.12 * holes
    colour = mix((0.040, 0.0125, 0.0085), (0.125, 0.040, 0.024), step(cords + 0.25 * fine, 0.45, 0.95))
    colour = mix(colour, (0.022, 0.012, 0.010), 0.8 * burnt)
    colour = mix(colour, (0.150, 0.082, 0.056), 0.45 * step(folds, 0.8, 0.98) * (1 - burnt))
    colour = mix(colour, (0.008, 0.004, 0.003), holes)
    shade = np.clip(1.05 - 1.1 * step(0.62 - cords, 0, 0.35) * 0.5 - 0.5 * holes, 0, 1)
    return [k.reshape(high, wide, *k.shape[1:]) for k in (lift, colour, np.clip(0.58 + 0.12 * fine + 0.2 * burnt, 0.3, 1), shade, np.clip(1.1 - 1.3 * cords, 0, 1))]


def strip(kind):
    """A horn, claw or tooth unrolled: its length lies along the strip, its round way across it."""
    _, _, w, h = STRIPS[kind]
    wide, high = round(w * SIZE), round(h * SIZE)
    a, t = np.meshgrid(np.arange(high) / high * 2 * np.pi, np.linspace(0, 1, wide), indexing="ij")
    long = {"horn": 30.0, "claw": 9.0, "tooth": 6.0, "eye": 2.0}[kind]
    p = np.stack((np.cos(a) * 1.6, np.sin(a) * 1.6, t * long), -1).reshape(-1, 3)
    p = p @ ASLANT
    a, t = a.ravel(), t.ravel()
    fine, streak = noise(p, 0.5, 521), ridges(p @ ASLANT.T * (1, 1, 0.12) @ ASLANT, 0.8, 522, 2)
    if kind == "eye":
        lift, colour, rough = 0 * t, mix((0.004, 0.003, 0.003), (0.012, 0.008, 0.006), step(fine, 0, 0.6)), 0 * t + 0.18
    elif kind == "horn":
        rings = np.sin(t * long * 2.1 + 0.8 * noise(p, 2.5, 523)) * (1 - step(t, 0.45, 0.8))
        crack = step(ridges(p @ ASLANT.T * (1, 1, 0.2) @ ASLANT, 1.9, 524, 1), 0.965, 0.995)
        lift = 0.10 * rings + 0.09 * (streak - 0.5) - 0.16 * crack + 0.03 * fine
        colour = mix((0.020, 0.016, 0.014), (0.155, 0.126, 0.100), step(t + 0.16 * fine + 0.12 * streak, 0.25, 1.05))
        colour = mix(colour, (0.007, 0.005, 0.004), np.clip(crack + 0.5 * step(-rings, 0.5, 1), 0, 1))
        rough = 0.62 + 0.15 * fine
    else:
        lift = 0.05 * (streak - 0.5) + 0.02 * fine
        if kind == "claw":
            colour = mix((0.022, 0.017, 0.015), (0.270, 0.225, 0.165), step(t + 0.22 * streak + 0.1 * fine, 0.25, 0.95))
        else:
            colour = mix((0.200, 0.120, 0.058), (0.440, 0.360, 0.235), step(t + 0.2 * fine, 0.2, 0.75))
            colour = mix(colour, (0.090, 0.045, 0.022), 0.7 * step(streak, 0.62, 0.9))
            colour = mix((0.014, 0.007, 0.005), colour, step(t + 0.05 * fine, 0.12, 0.22))
        rough = 0.46 + 0.15 * fine
    shade = np.clip(0.75 + 1.5 * lift, 0.3, 1)
    # THE EYE IS A COAL: hottest where it looks out, dying towards its back, with a dark skin that has split.
    if kind == "eye":
        split = step(ridges(p, 0.9, 526, 2), 0.72, 0.93)
        heat = step(t, 0.36, 1.0) ** 0.8 * (0.34 + 0.66 * np.maximum(split, step(t, 0.80, 0.97))) * np.clip(1 + 0.35 * noise(p, 1.3, 525), 0.4, 1.2)
        heat = np.clip(heat, 0, 0.92)
    else:
        heat = 0 * t
    return [k.reshape(high, wide, *k.shape[1:]) for k in (lift, colour, rough, shade, heat)]


def normal_of(lift, per_cm):
    """The way a surface of that height looks, as Unreal reads it: green is turned round."""
    down, across = np.gradient(lift, 1 / per_cm)
    way = np.stack((-across, down, np.ones_like(lift)), -1)
    return way / np.linalg.norm(way, axis=-1, keepdims=True) * 0.5 + 0.5


def pictures():
    """Three pictures between 0 and 1, the first row at the bottom. The colour is light, not yet turned into what a file holds."""
    colour, normal, third = np.zeros((SIZE, SIZE, 3)), np.ones((SIZE, SIZE, 3)) * (0.5, 0.5, 1), np.ones((SIZE, SIZE, 3)) * (0.8, 1, 0)
    for box, parts, per_cm in [(CRUST, crust(), FINE), ((CRUST[0], CRUST[1] - BARE, *CRUST[2:]), flesh(), FINE), *((STRIPS[k], strip(k), 10.0 * SIZE / 1024) for k in STRIPS)]:
        x, y = round(box[0] * SIZE), round(box[1] * SIZE)
        lift, tint, rough, shade, heat = parts
        here = slice(y, y + lift.shape[0]), slice(x, x + lift.shape[1])
        colour[here], normal[here], third[here] = tint, normal_of(lift, per_cm), np.stack((rough, shade, heat), -1)
    return colour, normal, third


def to_file(light):
    light = np.clip(light, 0, 1)
    return np.where(light <= 0.0031308, 12.92 * light, 1.055 * light ** (1 / 2.4) - 0.055)


def save(path, picture):
    """Write a PNG: three colours, 8 bits each."""
    rows = np.round(np.clip(picture, 0, 1)[::-1] * 255).astype(np.uint8)
    high, wide, _ = rows.shape
    raw = np.concatenate((np.zeros((high, 1), np.uint8), rows.reshape(high, -1)), 1).tobytes()

    def part(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))

    pathlib.Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", wide, high, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(raw, 9)) + part(b"IEND", b""))


def main():
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    colour, normal, third = pictures()
    for name, picture in (("colour", to_file(colour)), ("normal", normal), ("rough_shade_heat", third)):
        save(folder / f"imp_{name}.png", picture)


if __name__ == "__main__":
    main()
