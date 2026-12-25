"""The crack that the arms of Grasping Tentacles come out of: torn stone about a metre long, and wet black inside.

Lengths are centimetres, z is up, its zero lies on the floor in its middle and its front looks toward +x. After the page of looks the owner approved on 2026-12-23:
"a crack with four arms, tips feeling over the floor". The arms are not made here: they are the Void's form Arm, laid out by `CataclysmGraspingArms.cpp`. NOTHING OF IT
GLOWS and it has no round edge: an arm of the player's own stands up out of a round hole (`void_form_shapes.py`), and the two must not be taken for each other.
"""

from __future__ import annotations

import functools

import numpy as np
from field import noise
from placed_parts import rows_and_columns, slab
from portal_shapes import NOWHERE, Torn

#: The crack's edge, once round: a long jagged gap, widest where the arms come out, with two side cracks that run out thin.
EDGE = ((56, 5), (38, 9), (31, 21), (35, 40), (26, 24), (13, 17), (2, 22), (-12, 15), (-25, 18), (-36, 8), (-60, 11), (-40, -3), (-33, -13), (-20, -14), (-24, -35), (-11, -19),
        (4, -16), (15, -21), (27, -11), (40, -6))
#: The slabs it broke through: where each lies, how large, and how far it leans outward and is turned. No two of one size, and nothing on the side cracks.
SLABS = {"slab1": ((47, -21, 8), 25, 22, 1), "slab2": ((8, 40, 9), 31, 25, 2), "slab3": ((-43, 27, 5), 19, 16, 3), "slab4": ((-49, -20, 9), 27, 27, 4), "slab5": ((9, -40, 6), 22, 19, 5)}


@functools.cache
def inside():
    """Wet black that stands up a little at the edge, like the slime of the Void's other holes, and what crumbled round it. Under three centimetres high, because an
    enemy's warning is drawn over that height."""
    p = Torn(701)
    edge = np.array(EDGE, float)
    ends = np.vstack((edge, edge[:1]))
    at = np.linspace(0, len(edge), 60, endpoint=False)
    ring = np.column_stack([np.interp(at, np.arange(len(ends)), ends[:, k]) for k in (0, 1)])
    ring += 1.6 * np.column_stack((noise(np.column_stack((ring, 0 * at)), 5, 1), noise(np.column_stack((ring, 0 * at)), 5, 2)))
    rows = []
    for share, up in ((1.05, -0.6), (1.0, 1.3), (0.94, 2.1), (0.84, 1.0), (0.6, 0.6), (0.3, 0.6), (0.02, 0.6)):
        rows.append(np.column_stack((ring * share, np.full(len(ring), up) + (0.5 * noise(np.column_stack((ring, 0 * at)), 9, 3) if share > 0.8 else 0))))
    rows = np.array(rows)
    shade = np.repeat(np.array((0.4, 0.5, 0.5, 0.25, 0.05, 0, 0))[:, None], len(ring), 1)
    rows_and_columns(p, rows, rows[..., :2] + 100, "slime", closed=True, shade=shade)
    for _ in range(16):
        k = p.rng.integers(len(ring))
        size = p.rng.uniform(1.4, 4.4)
        x, y = ring[k] * p.rng.uniform(1.12, 1.75)
        p.clod((x, y, size * 0.3), size, "stone")
    return p


def piece(size, lean, seed):
    """A floor slab with its zero in its own middle. It leans away from the crack, its inner edge up."""
    p = Torn(710 + seed)
    n = 5 + seed % 3
    c = (np.sort(p.rng.uniform(0, 1, n)) * 0.7 + np.arange(n)) / n * 2 * np.pi
    outline = np.column_stack((np.cos(c) * size * p.rng.uniform(0.6, 0.95, n), np.sin(c) * size * p.rng.uniform(0.8, 1.35, n)))
    slab(p, (0, 0, 0), outline, 6 + 0.12 * size, (4 - 2 * seed, lean, 0))
    return p


def there():
    parts = {"inside": (inside(), NOWHERE, NOWHERE)}
    for name, (at, size, lean, seed) in SLABS.items():
        parts[name] = (piece(size, lean, seed), at, (0, 0, round(float(np.degrees(np.arctan2(at[1], at[0]))), 1)))
    return parts


CRACK = {"there": (there, 0.0)}
