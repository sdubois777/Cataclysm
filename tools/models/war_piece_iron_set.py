"""The picture set `iron` of War's battlefield: the giant sword's blade from end to end, and plain forged steel, gun metal and iron bands.

As `war_piece_set.py`; here the blue of `iron_orm.png` is how much of a place is bare metal.

    blender --background --factory-startup --python war_piece_iron_set.py -- <folder> [panels]
"""

from __future__ import annotations

import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_take as taking  # noqa: E402
import war_field_parts as own  # noqa: E402
from field import noise  # noqa: E402
from void_piece_atlas import Panel, round_the  # noqa: E402
from war_piece_set import faces_of  # noqa: E402

#: The blade: two halves that share 10 cm. `BLADE` is the half's length, its panel's height its width with room round it.
BLADE, BLADE_LONG, BLADE_WIDE, CUT = 530.0, 1050.0, 150.0, 525.0
PANELS = {"blade_a": Panel(4.8, 4.8, BLADE, 160.0), "blade_b": Panel(4.8, 172.8, BLADE, 160.0), "great": Panel(4.8, 340.8, 400.0, 150.0), "gun": Panel(4.8, 498.8, 400.0, 180.0),
          "strap": Panel(4.8, 686.8, 400.0, 60.0)}
DICE = 41


def blade():
    """The approved blade (`war_field_parts.great_blade`), thinner, so that it can be walked on: upper side, n by m corners, and how near the edge each is."""
    corners, _, across = own.great_blade(np.random.default_rng(DICE), BLADE_LONG, BLADE_WIDE, 20.0)
    half = len(corners) // 2
    return corners[:half].reshape(-1, 48, 3), corners[half:].reshape(-1, 48, 3), across[:half].reshape(-1, 48)


def _half(number, name, start):
    upper, _, across = blade()
    keep = (upper[:, 24, 0] > start - 14) & (upper[:, 24, 0] < start + BLADE + 14)
    keep = np.convolve(keep, np.ones(3), "same") > 0
    p, a = upper[keep], across[keep]
    x = p[..., 0]
    trodden = np.clip(1 - np.abs(p[..., 1]) / 62, 0, 1) * np.clip((x - 90) / 80, 0, 1) * np.clip((900 - x) / 120, 0, 1)
    trodden = np.clip(trodden * 1.5 + 0.35 * noise(p * (0.4, 1, 1), 26, 7) * (trodden > 0), 0, 1)
    bright = np.maximum(trodden, np.clip((a - 0.80) / 0.15, 0, 1) * 0.8)
    there = p - (start, -80.0, 0)
    out = [taking.Fine("great", there.reshape(-1, 3), faces_of(*x.shape), p.reshape(-1, 3), {"bright": bright.ravel()})]
    # Round it lies the same steel, so that a light body's edge never shows a hole.
    u, v = np.meshgrid(np.arange(-8, BLADE + 9, 2.0), np.arange(-8, 169, 2.0), indexing="ij")
    flat = np.stack((u, v, np.full(u.shape, -12.0)), -1).reshape(-1, 3)
    out.append(taking.Fine("great", flat, faces_of(*u.shape), flat + (start, -80, 0), {"bright": np.full(len(flat), 0.5)}))
    return out


def _flat(number, name, look, height, step=0.75, **layers):
    u, v = np.meshgrid(np.arange(-6, 407, step), np.arange(-6, PANELS[name].high + 6.1, step), indexing="ij")
    flat = np.stack((u, v, 0 * u), -1).reshape(-1, 3)
    at = round_the(flat)
    flat[:, 2] = height(at)
    return [taking.Fine(look, flat, faces_of(*u.shape), at + 1000.0 * number, {k: np.full(len(flat), v) for k, v in layers.items()})]


def hammered(p):
    return 1.1 * noise(p, 16, 5) + 0.55 * noise(p, 6, 6) - 1.6 * np.clip(noise(p, 11, 7) - 0.42, 0, 1)


MAKERS = {"blade_a": lambda k: _half(k, "blade_a", 0.0), "blade_b": lambda k: _half(k, "blade_b", BLADE_LONG - BLADE),
          "great": lambda k: _flat(k, "great", "great", hammered, bright=0.15), "gun": lambda k: _flat(k, "gun", "gun", lambda p: 0.7 * hammered(p + 300)),
          "strap": lambda k: _flat(k, "strap", "iron", lambda p: 0.5 * hammered(p + 600))}


def looks_of():
    from war_field_looks import steel

    return {"great": steel("great", (0.050, 0.051, 0.055), (0.125, 0.128, 0.137), 0.62, 0.55, True, 64.0), "gun": steel("gun", (0.034, 0.035, 0.038), (0.098, 0.100, 0.108), 0.55, 0.8),
            "iron": steel("iron", (0.040, 0.041, 0.044), (0.120, 0.122, 0.130), 0.75)}


if __name__ == "__main__":
    folder, *only = sys.argv[sys.argv.index("--") + 1 :]
    where = pathlib.Path(folder)
    where.mkdir(parents=True, exist_ok=True)
    taking.take(where, "iron", PANELS, MAKERS, looks_of, only=only, blue="metal")
