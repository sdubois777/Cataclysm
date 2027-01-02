"""What the Siege Commander's orders raise and what he wears that does not bend, as files for the engine: the poles with one, two and three black cloths,
his map whole on his back and torn in his hand, and his signal pistol.

    python tools/models/commander_things.py                                                                      every thing's size
    blender --background --factory-startup --python tools/models/commander_things.py -- <folder> [a thing's name ...]

(through `.claude/windows/blender_slot.py --geometry`: it renders nothing.) Writes `<folder>/<thing>.fbx` and
`<folder>/commander_things.json`, which `tools/generate_commander_models.py` reads. They are made as the pieces of War's battlefield are
(`war_piece_camp.py`) and wear its three picture sets, so what he raises and wears is of the same wood, wool and iron as what stands round him.
Axes as there: the piece's own -y looks toward the camera, which is the game's -X.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import piece_export as files  # noqa: E402
from field import noise  # noqa: E402
from void_piece_atlas import SIZE  # noqa: E402
from war_piece_body import clod, turn  # noqa: E402
from war_piece_camp import LEVEL, Camp, hanging  # noqa: E402
from war_piece_large import LIE_X  # noqa: E402

SLOTS = ("wood", "iron", "camp")
#: Soot-black wool: the panel's own brown at a tenth of its light.
SOOT = 0.10
POLE_HIGH = 330.0
#: One cloth, and from the middle of one to the middle of the next: a gap as wide as a hand with its fingers spread stays between them.
CLOTH_WIDE, CLOTH_LONG, CLOTHS_APART = 58.0, 168.0, 80.0


def clean(p):
    """Nothing of his is as muddy as what lies in the field: a little, and more where it is low."""
    return 0.10 + 0.55 * np.exp(-np.clip(p[:, 2], 0, None) / 14.0)


def dusty(p):
    return np.full(len(p), 0.12)


def pole(cloths: int):
    """It shoots up out of the ground: a split post, a crossbar, and black cloths side by side, so that they are counted from above and from any side."""
    yard = Camp(600 + cloths, clean)
    rng, half = yard.rng, (cloths - 1) * CLOTHS_APART / 2 + CLOTH_WIDE / 2 + 9
    with yard.placed((0, 0, 0), turn(0.03, -0.02)):
        yard.round_wood((0, 0, -30), (0, 0, POLE_HIGH), 5.0, 8, 3, name="post", bark=0, tone=0.40)
        yard.round_wood((-half, -13, POLE_HIGH - 22), (half, -13, POLE_HIGH - 20), 3.4, 7, 3, name="bar", bark=0, tone=0.44)
        for side in (-1, 1):
            yard.rope([(side * 0.45 * half, -12, POLE_HIGH - 22), (side * 5, -2, POLE_HIGH - 58)], 1.3, 0.5, "rope", 5)
        yard.lathe("tip", [(4.8, -12), (5.4, -2), (6.6, 6), (4.6, 20), (0.2, 42)], (0, 0, POLE_HIGH), LEVEL, 8, "great", (0.40, 0.46, 0.58, 0.60, 0.66), squash=0.5)
        for k in range(cloths):
            x = (k - (cloths - 1) / 2) * CLOTHS_APART
            made, lies = hanging(61 + 7 * cloths + k, CLOTH_WIDE, CLOTH_LONG, 46.0, ((0.20, 0.16, 0.14), (0.75, 0.10, 0.12)))
            columns = np.unique(np.r_[np.arange(0, 46, 4), 45])
            rows = np.unique(np.r_[0, 3, np.arange(8, made.shape[0] - 1, 5), made.shape[0] - 1])
            q, uv = made[np.ix_(rows, columns)] + (x, -15, POLE_HIGH - 24), lies[np.ix_(rows, columns)]
            place = np.stack((6 + uv[..., 1], 20 + uv[..., 0] + 24 * k), -1)
            yard.skin("cloth", q, place, "wool", SOOT, True, None, inner=0.07, out=(x, 60, POLE_HIGH - 90))
            for tie in np.linspace(-0.42, 0.42, 4):
                yard.lathe("tie", [(3.3, -1.8), (4.9, -0.9), (4.9, 0.9), (3.3, 1.8)], (x + tie * CLOTH_WIDE, -13, POLE_HIGH - 21), LIE_X, 6, "rope")
    for k in range(9):
        a = 0.72 * k
        clod(yard.body, "clod", yard.p(21 * np.cos(a), 21 * np.sin(a), 1), rng.uniform(8, 15), 0.40)
    return yard


def sheet_of_map(wide, long, seed, torn):
    """A stiff sheet that hangs from a hand at its upper edge: it bends round the fingers and its lower end rolls up again. `torn`: its right edge is ripped."""
    n, m = 13, 10
    t, s = np.meshgrid(np.linspace(0, 1, n), np.linspace(-0.5, 0.5, m), indexing="ij")
    edge = 0.5 * np.ones(n)
    if torn:
        edge = 0.36 + 0.10 * noise(np.c_[np.linspace(0, 1, n) * 90, np.zeros(n), np.zeros(n)], 17, seed) + 0.05 * (np.arange(n) % 2)
    s = -0.5 + (s + 0.5) * (edge[:, None] + 0.5)
    roll = np.clip(t - 0.66, 0, 1) / 0.34 * 1.45 * np.pi
    r = 0.34 * long / (1.45 * np.pi)
    y = -12 * (2 * s) ** 2 * (1 - 0.5 * t) + np.where(t > 0.66, r * (1 - np.cos(roll)), 0)
    z = -np.minimum(t, 0.66) * long - np.where(t > 0.66, r * np.sin(roll), 0)
    return np.stack((s * wide, y, z), -1), np.stack((6 + t * 160, 88 + s * 150), -1)


def map_half():
    yard = Camp(611, dusty)
    p, place = sheet_of_map(64.0, 66.0, 5, torn=True)
    yard.skin("map", p, place[..., [1, 0]], "map", 0.56, True, None, inner=0.40, out=(0, 60, -20))
    return yard


def map_roll():
    """The map rolled, as he carries it slanting over his back: its loose end, and two straps."""
    yard = Camp(612, dusty)
    a = np.linspace(0, 2 * np.pi * 1.5, 25)
    r, x = 5.2 + 1.3 * a / a[-1], np.array((-46.0, -45.2, 0.0, 45.2, 46.0))
    p = np.stack(np.broadcast_arrays(x[:, None], (r * np.cos(a))[None], (r * np.sin(a))[None]), -1)
    run = np.r_[0, np.cumsum(np.hypot(*np.diff(np.stack((r * np.cos(a), r * np.sin(a))), axis=1)))]
    place = np.stack(np.broadcast_arrays((x[:, None] + 46) * 2.2 + 20, run[None] * 1.8 + 8), -1)
    yard.skin("roll", p, place, "map", 0.52, True, None, inner=0.30, out=(0, 0, 0))
    for at in (-25.0, 25.0):
        yard.lathe("strap", [(6.6, -2.4), (7.5, -2.2), (7.5, 2.2), (6.6, 2.4)], (at, 0, 0), LIE_X, 12, "hide", 0.26)
        yard.lathe("buckle", [(1.0, -2.0), (2.4, -1.6), (2.4, 1.6), (1.0, 2.0)], (at, -7.6, 0), LIE_X, 6, "strap", 0.60)
    return yard


#: In the piece's own axes, the barrel along +y, the grip's middle at the origin: where the shot comes out.
PISTOL_MUZZLE = (0.0, 45.0, 11.0)


def pistol():
    """A signal pistol as long as a forearm: a bell-mouthed barrel as wide as a fist, a wooden stock bound with iron, and a hammer one sees from above."""
    yard = Camp(613, dusty)
    along = turn(-np.pi / 2, 0)
    _, y, z = PISTOL_MUZZLE
    yard.lathe("barrel", [(3.2, 0), (5.4, 1), (5.6, 9), (4.7, 10), (4.4, 34), (5.1, 36), (5.1, 39), (6.3, 47), (7.4, 50), (6.6, 50.4), (4.6, 44), (4.2, 30)], (0, y - 50, z), along, 14, "gun",
               (0.30, 0.34, 0.40, 0.42, 0.44, 0.50, 0.50, 0.56, 0.62, 0.40, 0.10, 0.04))
    yard.beam((0, y - 46, z - 5.0), (0, y - 16, z - 4.4), 6.4, 6.0, tone=0.30, name="stock")
    yard.beam((0, y - 46, z - 3.0), (0, -7, -9), 5.4, 7.0, tone=0.28, name="grip")
    yard.lathe("cap", [(0.2, -3), (3.6, -2), (4.6, 1), (3.8, 4)], (0, -8, -11), turn(0.5, 0), 10, "strap", 0.52)
    for at in (y - 40, y - 22):
        yard.lathe("band", [(5.6, -1.4), (6.5, -1.1), (6.5, 1.1), (5.6, 1.4)], (0, at, z - 0.6), along, 12, "strap", 0.56)
    yard.beam((2.4, y - 50, z + 1), (2.4, y - 54, z + 11), 1.9, 3.4, tone=0.5, name="hammer")
    yard.rod([(0, -1, 3), (0, 4.5, -3), (0, 9.5, 0), (0, 11, 5)], 0.7, "strap", 0.55)
    return yard


CATALOGUE = {"pole_1": functools.partial(pole, 1), "pole_2": functools.partial(pole, 2), "pole_3": functools.partial(pole, 3),
             "map_half": map_half, "map_roll": map_roll, "pistol": pistol}


@functools.cache
def piece(name):
    return CATALOGUE[name]().body


def told(name) -> dict:
    """What the importer holds the model to, in the game's axes."""
    body = piece(name)
    corners, faces = np.vstack(body.corners), np.vstack(body.faces)
    halves = corners[np.concatenate((faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]))]
    seen = np.linalg.norm(np.cross(halves[:, 1] - halves[:, 0], halves[:, 2] - halves[:, 0]), axis=1) > 2e-3
    low, high = corners.min(0), corners.max(0)
    return {"slots": [SLOTS[k] for k in np.unique(body.slots())], "triangles": int(seen.sum()), "low": [round(float(v), 1) for v in low[[1, 0, 2]]], "high": [round(float(v), 1) for v in high[[1, 0, 2]]]}


def kept(name) -> dict:
    made = piece(name)
    corners, faces, tone, soil, laid = made.all()
    _, slot = np.unique(made.slots(), return_inverse=True)
    return {"corners": corners, "faces": faces, "color": np.c_[tone, soil, made.burnt(), np.concatenate(made.glow)], "places": [laid / SIZE], "slot": slot, "looks": made.looks()}


def export(folder, only=()):
    files.export(folder, "commander_things.json", "COMMANDER THING", CATALOGUE, only, kept, told, lambda name: ["war_" + slot for slot in told(name)["slots"]], lambda name: 48.0)


if __name__ == "__main__":
    given = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    if given:
        target = pathlib.Path(given[0])
        target.mkdir(parents=True, exist_ok=True)
        export(target, tuple(given[1:]))
    else:
        for name in CATALOGUE:
            one = told(name)
            print(f"{name:10s} {one['triangles']:6,} triangles  {one['slots']}  from {one['low']} to {one['high']}")
