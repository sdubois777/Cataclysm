"""The moving parts of War's siege weapons and what flies from them, as files the engine takes in.

    blender --background --factory-startup --python tools/models/war_siege_parts.py -- <folder> [a part's name ...]
    python tools/models/war_siege_parts.py page                        every part's size and triangles

(the first through `.claude/windows/blender_slot.py --geometry`: it renders nothing.) Writes `<folder>/<part>.fbx` and `<folder>/war_siege_parts.json`, which
`tools/generate_war_pieces.py` reads from the folder `CATACLYSM_WAR_SIEGE_PARTS`.

THE ORDINARY FIELD DOES NOT CHANGE: `bombard`, `catapult` and `trebuchet` stay whole pieces of `war_field_export.py`. The same models are cut up here where
`war_piece_large.py` marks their parts (`Yard.part`), so a weapon of parts at rest is the whole piece again, but for what it fires. Each part that turns has
its origin on its own axle. `AXLES` are those places; `CataclysmSiegeMotion.h` holds the same ones, and `tools/tests/test_war_siege_parts.py` compares them.

Axes, slots and colours are those of `war_field_export.py`: a part's x is the game's Y and its y the game's X.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import piece_export as files  # noqa: E402
import war_field_export as field  # noqa: E402
import war_piece_large as large  # noqa: E402
from void_piece_atlas import SIZE  # noqa: E402
from war_piece_body import Body, turn  # noqa: E402

#: What the two parts of the trebuchet hang on, in its own axes before it is moved to its middle: `trebuchet` has them as `middle` and `high`.
_AXLE, _TIP = np.array((0, -40, 646.0)), np.array((0, -596, 96.0))
_HANGS = _AXLE - (_TIP - _AXLE) / np.linalg.norm(_TIP - _AXLE) * 176
#: Each weapon's moving parts: the piece it is cut from, which marks of it, and its origin in that piece. None is what is left over.
CUT = {
    "bombard_gun": ("bombard", None, (0, -52, 0)), "bombard_wall": ("bombard", "wall", (0, -214, 0)),
    "catapult_frame": ("catapult", None, (0, -50, 0)), "catapult_arm": ("catapult", "arm", (0, 0, 60)), "catapult_hook": ("catapult", "hook", (0, -50, 0)),
    "trebuchet_frame": ("trebuchet", None, (0, -137, 7)), "trebuchet_arm": ("trebuchet", "arm", tuple(_AXLE)), "trebuchet_weight": ("trebuchet", "weight", tuple(_HANGS)),
}


def axles() -> dict:
    """Where the origin of each part lies from the middle of its weapon's place on the ground, in the game's axes."""
    out = {}
    for name, (whole, _, at) in CUT.items():
        x, y = field.MIDDLE[whole]
        out[name] = tuple(round(float(v), 1) for v in (at[1] - y, at[0] - x, at[2] - (7.0 if whole == "trebuchet" else 0.0)))
    return out


def _cut(whole, mark, at) -> Body:
    body = large.piece(whole)
    chosen = body.parts[mark] if mark else [n for n in range(len(body.corners)) if not any(n in part for part in body.parts.values())]
    out = Body()
    for n in chosen:
        first = sum(len(c) for c in body.corners[:n])
        out.corners.append(body.corners[n] - at)
        out.faces.append(body.faces[n] - first + out.many)
        for key in ("laid", "tone", "soil", "slot", "glow"):
            getattr(out, key).append(getattr(body, key)[n])
        out.many += len(body.corners[n])
        out.count["part"] += 2 * len(body.faces[n])
    return out


def _yard(seed, soil=0.10):
    return large.Yard(seed, lambda p: np.full(len(p), soil))


def stone(r=25.0, seed=301):
    yard = _yard(seed, 0.24)
    yard.shot((0, 0, 0), r, 0.40)
    return yard.body


def iron_ball():
    """The bombard's: cast iron with its seam, 46 cm across."""
    yard = _yard(311, 0.04)
    a = np.linspace(0.02, np.pi - 0.02, 13)
    line = [(23.0 * np.sin(v) + (0.7 if k == 6 else 0), -23.0 * np.cos(v)) for k, v in enumerate(a)]
    yard.lathe("iron ball", line, (0, 0, 0), np.eye(3), 18, "gun", 0.34)
    return yard.body


def bale():
    """The trebuchet's: brushwood and straw tied round with rope, soaked in pitch. It burns, so it is charred all over."""
    yard = _yard(321, 0.0)
    rng = yard.rng
    z = np.linspace(-46, 46, 9)
    line = [(2, -48), *[(34 + 5 * np.cos(v / 30) + rng.uniform(-1.5, 1.5), v) for v in z], (2, 48)]
    yard.lathe("bale", line, (0, 0, 0), turn(np.pi / 2), 14, "rope", 0.42)
    for y in (-27, 0, 27):
        yard.lathe("rope", [(38, -3.2), (43, -2), (43, 2), (38, 3.2)], (0, y, 0), turn(np.pi / 2), 14, "rope", 0.62)
    for k in range(13):
        c, y = 2.4 * k, rng.uniform(-40, 30)
        foot = np.array((33 * np.cos(c), y, 33 * np.sin(c)))
        yard.round_wood(tuple(foot), tuple(foot * (1.28, 1, 1.28) + (0, rng.uniform(18, 42), 0)), 2.6, 5)
    yard.body.fire = lambda p: 0.62 + 0.30 * np.sin(p[:, 0] / 9) * np.cos(p[:, 1] / 11 + p[:, 2] / 13)
    return yard.body


def cord():
    """100 cm of the trebuchet's sling along the game's X from its origin, two ropes side by side. The game stretches it."""
    yard = _yard(331, 0.0)
    for x in (-3.5, 3.5):
        yard.rope([(x, 0, 0), (x * 1.5, 33, -0.6), (x * 1.2, 66, 0.5), (x, 100, 0)], 2.2)
    return yard.body


def beam(long, wide, high, seed):
    """A piece of a frame, torn off at both ends, lying."""
    yard = _yard(seed, 0.16)
    yard.beam((0, -long / 2, 0), (0, long / 2, 0), wide, high, (True, True), 0.5)
    yard.bands((0, -long * 0.22, 0), (0, long * 0.2, 0), wide / 2 + 1, 1, wide=4)
    yard.body.fire = lambda p: 0.55 * np.clip((p[:, 1] + long * 0.1) / (long * 0.6), 0, 1)
    return yard.body


def wheel():
    """One wheel, lying on its side."""
    yard = _yard(351, 0.2)
    yard.wheel((0, 0, 0), 41, spin=np.eye(3))
    return yard.body


def hoop():
    """An iron hoop of the bombard, sprung open, lying."""
    yard = _yard(361, 0.05)
    t = np.linspace(0, 1.72 * np.pi, 15)
    ring = np.c_[(44 + 6 * t / 6) * np.cos(t), (44 + 6 * t / 6) * np.sin(t), 3 * np.sin(2 * t)]
    yard.ribbon("hoop", ring, np.c_[np.cos(t), np.sin(t), 0 * t], (0.05, 0.1, 1.0), 5, 3.4, "gun", 0.6)
    return yard.body


LOOSE = {"siege_stone": stone, "siege_ball": iron_ball, "siege_bale": bale, "siege_cord": cord, "siege_beam": lambda: beam(190, 26, 28, 341), "siege_spar": lambda: beam(120, 17, 18, 342),
         "siege_wheel": wheel, "siege_hoop": hoop}
CATALOGUE = (*CUT, *LOOSE)


@functools.cache
def part(name) -> Body:
    return _cut(*CUT[name]) if name in CUT else LOOSE[name]()


def told(name) -> dict:
    made = part(name)
    corners, faces = np.vstack(made.corners), np.vstack(made.faces)
    low, high = corners.min(0), corners.max(0)
    halves = corners[np.concatenate((faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]))]
    seen = np.linalg.norm(np.cross(halves[:, 1] - halves[:, 0], halves[:, 2] - halves[:, 0]), axis=1) > 2e-3
    return {"kind": "SiegePart", "slots": [field.SLOTS[k] for k in np.unique(made.slots())], "triangles": int(seen.sum()), "low": [round(float(v), 1) for v in low[[1, 0, 2]]],
            "high": [round(float(v), 1) for v in high[[1, 0, 2]]]}


def kept(name) -> dict:
    made = part(name)
    corners, faces, tone, soil, laid = made.all()
    _, slot = np.unique(made.slots(), return_inverse=True)
    return {"corners": corners, "faces": faces, "color": np.c_[tone, soil, made.burnt(), np.concatenate(made.glow)], "places": [laid / SIZE], "slot": slot, "looks": made.looks()}


def page() -> str:
    rows = [f"| {name} | {one['low']} | {one['high']} | {', '.join(one['slots'])} | {one['triangles']:,} |" for name in CATALOGUE for one in (told(name),)]
    return "\n".join(("| Part | Lowest corner (game's axes, cm) | Highest | Slots | Triangles |", "|---|---|---|---|---|", *rows, "", *(f"{name}: {at}" for name, at in axles().items()))) + "\n"


def export(folder, only=()):
    files.export(folder, "war_siege_parts.json", "WAR SIEGE PART", CATALOGUE, only, kept, told, lambda name: ["war_" + slot for slot in told(name)["slots"]], lambda name: 48.0)


if __name__ == "__main__":
    files.command(sys.argv, __doc__, CATALOGUE, None, None, export, {"page": page})
