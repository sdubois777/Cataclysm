"""The pieces of War's battlefield as files the engine takes in, and the table of them the game reads.

    python tools/models/war_field_export.py table                                                     the table, CataclysmFieldPieceRows.inl
    python tools/models/war_field_export.py page                                                      every piece's size, cells and stops, in words
    blender --background --factory-startup --python tools/models/war_field_export.py -- <folder> [a piece's name ...]

(the last through `.claude/windows/blender_slot.py --geometry`: it renders nothing.) Writes `<folder>/<piece>.fbx` and `<folder>/war_pieces.json`, which
`tools/generate_war_pieces.py` reads. What a file is made like is said in `piece_export.py`, which the Void's town shares.

A PIECE HERE HAS ITS OWN AXES TURNED: its x is the game's Y and its y the game's X, so its front, its -y, looks toward the camera.
WHAT IS IN A CORNER'S COLOUR: red its tone, green how much mud lies on it, blue how burnt it is, alpha where it glows. `far_end` has in red how much haze lies over it.
SLOTS are named after their picture set: wood, iron, camp. A file has only the ones it wears. `fire` and `far_fire` are cards that `tools/generate_war_pieces.py` moves.
"""

from __future__ import annotations

import functools
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import piece_export as files  # noqa: E402
import war_piece_camp as camp  # noqa: E402
import war_piece_far as far  # noqa: E402
import war_piece_large as large  # noqa: E402
import war_piece_trench as trench  # noqa: E402
from void_piece_atlas import SIZE  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
TABLE = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmFieldPieceRows.inl"
CATALOGUE = (*trench.CATALOGUE, *large.CATALOGUE, *camp.CATALOGUE, "far_end", "fire", "far_fire", "street_fire")
SLOTS = ("wood", "iron", "camp")
#: A body steps over what is no higher than this, and a block lower than this lifts it.
STEP, BLOCK = 22.0, 120.0
#: What each piece is in the game (`ECataclysmFieldPieceKind`), by how its name begins: the longest that fits.
KINDS = {"side": "TrenchSide", "floor_boards": "TrenchFloor", "strut": "TrenchStrut", "cheek": "TrenchCheek", "bridge": "Bridge", "boards_in_earth": "FilledWay", "basket": "Basket", "stakes": "Stakes",
         "great_sword": "GreatSword", "bombard": "Engine", "trebuchet": "Engine", "catapult": "Engine", "ram": "Engine", "bombard_broken": "EngineBroken", "trebuchet_broken": "EngineBroken",
         "catapult_broken": "EngineBroken", "ram_broken": "EngineBroken", "palisade": "Palisade", "palisade_low": "PalisadeLow", "corner_1": "PalisadeCorner", "corner_2": "PalisadeCornerLow", "gate": "Gate",
         "group": "GroupUpright", "large": "GroupUpright", "large_tent": "Tent", "tent": "Tent", "trodden": "GroupLying", "table": "Table", "far_end": "FarEnd", "fire": "Fire", "far_fire": "Fire", "street_fire": "Fire", "fire_basket": "Single"}
#: Cells it takes, (along the game's X, along its Y), where it is not one by one. None for what follows the trench's cell, for single things, and for a tent alone, which would leave too much of its plot free.
CELLS = {"great_sword": (4, 2), "gate": (1, 2), **dict.fromkeys(("bombard", "trebuchet", "catapult", "ram", "bombard_broken", "trebuchet_broken", "catapult_broken", "ram_broken"), (3, 3)),
         **dict.fromkeys(camp.LARGE, (2, 2)), **dict.fromkeys(("tent_ridge", "tent_round"), (0, 0))}
#: The middle of what stands there, in the piece's own axes: it becomes the origin of the file, so that a group lies in the middle of its cell.
MIDDLE = {"group_barrels": (20, -20), "group_balls": (76, 30), "group_stores": (14, 8), "group_standard": (0, -28), "group_spears": (22, -26), "group_cart": (8, -56), "group_smithy": (-57, 0),
          "group_kitchen": (4, 4), "group_ridden_down": (0, 30), "group_logs": (-37, 0),
          "great_sword": (0, -160), **dict.fromkeys(("bombard", "bombard_broken"), (0, -52)), **dict.fromkeys(("trebuchet", "trebuchet_broken"), (0, -137)), **dict.fromkeys(("catapult", "catapult_broken"), (0, -50)),
          **dict.fromkeys(("ram", "ram_broken"), (0, 42))}


def _b(x0, x1, y0, y1, turn=0.0):
    """What stops a body, in the piece's own axes and before it is moved to its middle; `turn` in degrees on the screen about the box's own middle."""
    return ((x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2, turn)


#: Everything that is higher than a step and not here is stopped by one box as large as what stands higher than a step.
STOPS = {
    "great_sword": [_b(-172, 172, -500, -440), _b(-36, 36, -867, -500)],
    "bombard_broken": [_b(-92, 92, -335, 110), (115, 105, 120, 50, 43)],
    "trebuchet": [_b(-130, 130, -440, 333), _b(-230, 230, -60, 30), _b(-45, 45, -607, -440)],
    "trebuchet_broken": [_b(-130, 130, -440, 333), _b(65, 300, 130, 335), _b(-230, -130, -60, 30), (72, -505, 30, 74, 8.6)],
    "catapult": [_b(-133, 133, -250, 222), _b(-42, 42, -323, -250)],
    "catapult_broken": [(10, -15, 120, 258, 7), _b(-274, -125, -314, -215)],
    "ram": [_b(-144, 144, -225, 206), _b(-40, 40, -293, 377)],
    "ram_broken": [_b(-159, 144, -250, 206), _b(20, 110, 206, 360)],
    "palisade": [_b(-205, 205, -30, 24)], "corner": [_b(-205, 21, -30, 22), _b(-30, 21, -205, -30)],
    "gate": [_b(-405, -185, -34, 40), _b(185, 405, -34, 40), (-172, 123, 14, 100, -17.8), (155, 123, 14, 107, 27.4)],
    "tent_round": [_b(-182, 182, -76, 76, turn) for turn in (0, 45, 90, 135)],
    "tent_ridge": [_b(-130, 130, -165, 165)],
    "group_barrels": [_b(-129, 25, -144, 103), _b(25, 170, -144, 5)],
    "group_balls": [_b(-80, 112, -75, 118), _b(-95, -35, -115, -70), _b(104, 152, 118, 178), _b(112, 248, -32, 18)],
    "group_spears": [_b(-95, 100, -95, 95)],
    "group_cart": [_b(-129, 144, -100, 79), _b(-50, 110, -192, -100)],
    "group_smithy": [_b(-145, -20, -20, 112), _b(-258, -145, 20, 112), _b(-20, 144, -40, 142), _b(-95, -10, -146, -20)],
    "group_kitchen": [_b(-178, 185, -95, 100), _b(-115, 75, -166, -95), _b(-92, 118, 100, 173)],
    "group_ridden_down": [_b(-105, 106, 0, 75), _b(-40, 100, 75, 163), _b(-95, 10, -103, 0)],
    "balls": [_b(-74, 74, -80, 71), _b(-74, -8, -117, -80), _b(104, 155, -42, 22)],
    "group_logs": [_b(-55, 66, -144, 142), _b(-140, -55, -75, 0)],
}
#: Between the groups of a place of two by two cells, so that no body walks in there: boxes in the GAME's axes (middle x, y, half x, y, turn). Each place has its own, found
#: by search, because a block must not stop anybody more than 60 cm before what he sees: a square in the middle did so by up to 110 cm.
CORES = {
    "large_smithy": [(106, -19, 153, 106, -29), (-131, -152, 101, 36, -23), (-170, 67, 134, 56, 17), (-54, -218, 92, 15, 6), (144, -208, 14, 51, -16), (-170, -210, 119, 97, -13), (-186, 48, 28, 51, -11), (132, -85, 52, 100, 17), (-61, -153, 80, 12, -25), (-174, -111, 22, 20, -42)],
    "large_kitchen": [(157, 93, 123, 20, -1), (-181, 176, 128, 76, -32), (18, 9, 67, 12, -49), (-66, 136, 15, 40, -33)],
    "large_train": [(94, -88, 90, 97, 27), (-60, 105, 27, 60, -42), (84, -129, 72, 132, 5), (-67, 162, 68, 31, 11), (91, -15, 58, 12, -19), (-164, -189, 71, 100, 25), (2, -76, 31, 51, -14), (-120, -14, 22, 12, 49)],
    "large_arms": [(191, -95, 63, 63, 33), (-128, -157, 116, 99, -14), (-19, -36, 36, 19, -13), (78, 62, 29, 55, 60), (-151, 48, 57, 17, -17), (150, -39, 12, 53, -70)],
    "large_tent_ridge": [(-120, 141, 96, 77, 83), (-7, -142, 144, 138, 0), (-73, -96, 101, 105, -41), (185, -94, 57, 140, -3), (68, 155, 33, 64, 25), (-2, 32, 58, 12, -43), (-137, 206, 130, 12, -36), (-260, -186, 12, 61, 69)],
    "large_tent_round": [(76, -8, 179, 121, -16), (-49, -65, 90, 96, -7), (130, 141, 32, 129, 44), (-108, 189, 42, 17, 41), (240, 74, 52, 12, 11), (-82, -213, 29, 155, -76), (-219, -231, 60, 53, 39), (196, 182, 12, 13, 125)],
}


@functools.cache
def piece(name):
    """A piece, moved to the middle of its place."""
    if name == "far_end":
        return far.far_end()
    if kind_of(name) == "Fire":
        return (fire(name)["corners"], fire(name)["faces"])
    body = (trench if name in trench.CATALOGUE else large if name in large.CATALOGUE else camp).piece(name)
    # THE TREBUCHETS' beams are drawn as lying on the mud's top: they are pressed into it a little, as all the others.
    body.corners = [c - (*MIDDLE.get(name, (0, 0)), 7.0 if name.startswith("trebuchet") else 0.0) for c in body.corners]
    return body


def _named(table, name, other=None):
    """The entry with the longest beginning of this name."""
    return max((entry for entry in table.items() if name.startswith(entry[0])), key=lambda entry: len(entry[0]), default=(None, other))[1]


def kind_of(name) -> str:
    return _named(KINDS, name, "Single")


def cells_of(name):
    return CELLS.get(name) or ((0, 0) if kind_of(name) in ("TrenchStrut", "TrenchCheek", "Basket", "Single", "FarEnd", "Fire") else (1, 1))


#: THE FIRE IS LOOSE CARDS whose places the material works out: (right, away) of its foot in cm within a fire 38 wide, its chance, how high it burns in cm (0 for a sheet of smoke).
FIRE_WIDE = 38.0
FLAMES = (*((9 * np.cos(a), 9 * np.sin(a), 0.137 * k + 0.05, 62.0 - 4 * (k % 3)) for k, a in enumerate(np.linspace(0, 2 * np.pi, 6, endpoint=False))), (0, 0, 0.91, 72.0), (3, -2, 0.46, 66.0))
#: How many sheets of smoke each has: a tower's stand so close that they are one long streak.
SHEETS = {"fire": 6, "far_fire": 16, "street_fire": 0}
#: Small fires in the city's streets beside the large ones of `war_piece_far.BURNS`: (right, away, up, wide), without smoke of their own.
STREETS = ((-1330, 11050, -6440, 150), (-1430, 10760, -6440, 110), (-1240, 11420, -6440, 170), (-620, 11020, -6440, 120), (-1950, 10900, -6440, 120), (330, 11250, -6440, 140))


def cards(name) -> list:
    return [*FLAMES, *((0.0, 0.0, k / SHEETS[name], 0.0) for k in range(SHEETS[name]))]


def fire(name) -> dict:
    """What the file of a fire holds: a card for each flame and each sheet of smoke, the second places its chance and height, the third its foot, both as the engine is to read them."""
    corners, faces, places, slot = [], [], ([], [], []), []
    for k, (x, y, chance, high) in enumerate(cards(name)):
        wide, tall = (16.0, 1.2 * high) if high else (45.0, 290.0)
        corners += [(x - wide, y, 0.0), (x + wide, y, 0.0), (x + wide, y, tall), (x - wide, y, tall)]
        faces.append([4 * k, 4 * k + 1, 4 * k + 2, 4 * k + 3])
        slot.append(0 if high else 1)
        places[0].append([(0, 0), (1, 0), (1, 1), (0, 1)])
        # THE ENGINE TURNS the second number of every place over.
        places[1].append([(chance, 1 - high / 100)] * 4)
        places[2].append([(y / 100, 1 - x / 100)] * 4)
    return {"corners": np.array(corners, float), "faces": np.array(faces), "color": np.ones((len(corners), 4)), "places": [np.array(p, float) for p in places], "slot": np.array(slot), "looks": None}


def stands(body, above=STEP, points=13):
    """Places all over what a body shows higher than `above`."""
    q = np.vstack(body.corners)[np.vstack(body.faces)]
    q = q[q[..., 2].max(1) > above]
    u, v = (g.ravel()[:, None, None] for g in np.meshgrid(*[np.linspace(0, 1, points)] * 2))
    p = ((q[:, 0] * (1 - u) + q[:, 1] * u) * (1 - v) + (q[:, 3] * (1 - u) + q[:, 2] * u) * v).reshape(-1, 3)
    return p[p[:, 2] > above]


def _higher(name, body):
    """Boxes of a piece in its own axes, before it is moved to its middle."""
    there = stands(body)
    if not len(there):
        return []
    for key in (name, "palisade" * name.startswith("palisade"), "corner" * name.startswith("corner")):
        if key in STOPS:
            return STOPS[key]
    x, y = MIDDLE.get(name, (0, 0))
    return [_b(there[:, 0].min() + x, there[:, 0].max() + x, there[:, 1].min() + y, there[:, 1].max() + y)]


def stops(name) -> list:
    """Boxes (middle, half, yaw, height) in the game's axes."""
    kind, body = kind_of(name), piece(name)
    if kind.startswith("Trench") or kind in ("Bridge", "FilledWay", "GroupLying", "FarEnd", "Fire"):
        return []
    def high(part):
        there = stands(piece(part))
        return max(float(there[:, 2].max()) if len(there) else 0.0, BLOCK)

    if name in camp.LARGE:
        boxes = [(y, x, half_y, half_x, -turn, BLOCK) for x, y, half_x, half_y, turn in CORES[name]]
        for part, (x, y), angle in camp.LARGE[name]:
            c, s = np.cos(angle), np.sin(angle)
            boxes += [(x + a * c - b * s, y + a * s + b * c, half_a, half_b, turn + np.degrees(angle), high(part)) for a, b, half_a, half_b, turn in _higher(part, piece(part))]
    else:
        x, y = MIDDLE.get(name, (0, 0))
        boxes = [(a - x, b - y, *rest, high(name)) for a, b, *rest in _higher(name, body)]
    return [[round(float(v), 1) + 0.0 for v in (b, a, half_b, half_a, -turn, tall)] for a, b, half_a, half_b, turn, tall in boxes]


def burns(name) -> list:
    """Where the game puts its own flames, in the game's axes: the place, how many times as wide and as high as a fire of 38 cm it burns, and which model."""
    if name == "far_end":
        # SEEN FROM A HUNDRED METRES a fire is drawn larger than it is, as in the approved picture: three in the city, two at the towers, and small ones in the streets.
        return [[round(float(y), 1), round(float(x), 1), z, *((12.0, 9.5, "far_fire") if wide > 200 else (4.6, 3.0, "far_fire") if wide < 60 else (4.6 * wide / 130, 4.0 * wide / 130, "street_fire"))]
                for x, y, z, wide in (*far.fires(), *STREETS)]
    if kind_of(name) == "Fire":
        return []
    piece(name)
    a, b = MIDDLE.get(name, (0, 0))
    return [[round(y - b, 1), round(x - a, 1), z, 2 * r / FIRE_WIDE, (2 * r / FIRE_WIDE) ** 0.3, "fire"] for x, y, z, r in camp.FIRES.get(name, [])]


def told(name) -> dict:
    """Everything the importer and the table say of a piece, in the game's axes."""
    made = piece(name)
    corners, faces = (made[0], made[1]) if isinstance(made, tuple) else (np.vstack(made.corners), np.vstack(made.faces))
    low, high = corners.min(0), corners.max(0)
    # A POINTED END is a row of faces whose one half has no area: the engine drops that half.
    halves = corners[np.concatenate((faces[:, [0, 1, 2]], faces[:, [0, 2, 3]]))]
    seen = np.linalg.norm(np.cross(halves[:, 1] - halves[:, 0], halves[:, 2] - halves[:, 0]), axis=1) > 2e-3
    return {"kind": kind_of(name), "slots": ["far"] if name == "far_end" else {"fire": ["flame", "smoke"], "far_fire": ["far_flame", "far_smoke"], "street_fire": ["far_flame"]}[name] if kind_of(name) == "Fire" else [SLOTS[k] for k in np.unique(made.slots())], "triangles": int(seen.sum()),
            "low": [round(float(v), 1) for v in low[[1, 0, 2]]], "high": [round(float(v), 1) for v in high[[1, 0, 2]]], "cells": list(cells_of(name)), "boxes": stops(name), "fires": burns(name)}


def table(known=None) -> str:
    """The rows as C++ reads them."""
    lines = ["// MADE BY tools/models/war_field_export.py table, FROM THE PIECES THEMSELVES. Change a piece there and make this again; do not write here."]
    for name in CATALOGUE:
        one = (known or {}).get(name) or told(name)
        fires = ", ".join("{FVector(" + ", ".join(f"{v:.1f}" for v in f[:3]) + f'), {f[3]:.2f}f, {f[4]:.2f}f, TEXT("{f[5]}")' + "}" for f in one["fires"])
        lines.append("{" + f'TEXT("{name}"), ECataclysmFieldPieceKind::{one["kind"]}, {files.measures(one)}, {{{fires}}}, {one["triangles"]}' + "},")
    return "\n".join(lines) + "\n"


def page() -> str:
    """The same for somebody who reads: in the piece's own words, right and away on the screen."""
    lines = ["| Piece | Kind | Cells deep x across | Across (right) cm | Deep (away) cm | High cm | What stops a body: middle right, away; size right x away; turn; high | Fires: right, away, up; wide | Triangles |", "|---|---|---|---|---|---|---|---|---|"]
    for name in CATALOGUE:
        one = told(name)
        (y0, x0, _), (y1, x1, z1) = one["low"], one["high"]
        boxes = "; ".join(f"{b[1]:.0f}, {b[0]:.0f}: {2 * b[3]:.0f} x {2 * b[2]:.0f}{f' turned {-b[4]:.0f}' if b[4] else ''}, {b[5]:.0f}" for b in one["boxes"])
        fires = "; ".join(f"{f[1]:.0f}, {f[0]:.0f}, {f[2]:.0f}; {FIRE_WIDE * f[3]:.0f}" for f in one["fires"])
        lines.append(f"| {name} | {one['kind']} | {one['cells'][0]} x {one['cells'][1]} | {x0:.0f} to {x1:.0f} | {y0:.0f} to {y1:.0f} | {z1:.0f} | {boxes or 'walked over, or no body comes there'} | {fires} | {one['triangles']:,} |".replace("0 x 0", "-"))
    return "\n".join(lines) + "\n"


def kept(name) -> dict:
    """What the file of a piece holds."""
    if kind_of(name) == "Fire":
        return fire(name)
    made = piece(name)
    if name == "far_end":
        corners, faces, uv, fade = made
        return {"corners": corners, "faces": faces, "color": np.c_[fade, np.zeros((len(fade), 2)), np.ones(len(fade))], "places": [uv[faces]], "slot": np.zeros(len(faces), int), "looks": None}
    corners, faces, tone, soil, laid = made.all()
    used, slot = np.unique(made.slots(), return_inverse=True)
    return {"corners": corners, "faces": faces, "color": np.c_[tone, soil, made.burnt(), np.concatenate(made.glow)], "places": [laid / SIZE], "slot": slot, "looks": made.looks()}


def export(folder, only=()):
    files.export(folder, "war_pieces.json", "WAR PIECE", CATALOGUE, only, kept, told, lambda name: ["war_" + slot for slot in told(name)["slots"]], lambda name: 48.0)


if __name__ == "__main__":
    files.command(sys.argv, __doc__, CATALOGUE, TABLE, table, export, {"page": page})
