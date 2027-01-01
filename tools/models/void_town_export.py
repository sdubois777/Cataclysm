"""The pieces of the Void's town as files the engine takes in, and the table of them the game reads.

    python tools/models/void_town_export.py table                                                     the table, CataclysmTownPieceRows.inl
    blender --background --factory-startup --python tools/models/void_town_export.py -- <folder> [a piece's name ...]

(the second through `.claude/windows/blender_slot.py --geometry`: it renders nothing.) Writes `<folder>/<piece>.fbx` for every piece of `CATALOGUE` and
`<folder>/void_pieces.json`, which `tools/generate_void_pieces.py` reads.

WHAT A FILE HOLDS. Centimetres, one slot. The piece's own X is the game's Y and its own Y the game's X, so a piece's front, its -Y, looks along the game's
-X, toward the camera, and a turn on the screen is a yaw of minus that (as `village_export.py`).
- The first places: where a face lies on its picture, in whole pictures.
- A corner's colour: red is its tone. What lives has more: green says what it is (0 skin, a third a sucker, two thirds a lid, 1 a ball), blue which lid
  (0 the lower, a half none, 1 the upper), alpha how far along its arm it is, 0 at the root.
- What lives has three more sets of places that are no places. Six numbers in THE GAME'S axes: from the middle of its eye to the corner, IN METRES, then the
  line a lid turns about, or the way a ball looks. The first is 0 and the second too where nothing turns. They are written from the eye's middle and not from
  the piece's, because the engine may keep them as half numbers, and those are fine only near 0.

THE TABLE (`rows`) says of each piece what it is, which look it wears, the cells it fits, the boxes that stop a body and how high it is. It is made from the
pieces themselves, so it cannot tell another story than they do; `tools/tests/test_void_pieces.py` makes it again and compares.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import void_piece_chapel as chapel  # noqa: E402
import void_piece_city as city  # noqa: E402
import void_piece_houses as houses  # noqa: E402
import void_piece_living as living  # noqa: E402
import void_piece_things as things  # noqa: E402
from void_piece_atlas import SIZE  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
TABLE = ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmTownPieceRows.inl"
CATALOGUE = (*houses.CATALOGUE, *chapel.CATALOGUE, *living.CATALOGUE, *things.CATALOGUE, "city")
#: A house's edges stay sharp past this angle, as the sheets drew them; what lives is round everywhere.
SHARP = 70.0
#: The same for the small things, whose edges are finer.
SHARP_THING = 50.0
#: Half a wall's thickness, and how much a house's own cells leave free on each side
HALF_THICK, INSET = 37.0, 30.0
#: A body is stopped by what is higher than this; the plan lets nothing higher lie on walked ground.
STEP = 22.0
#: What each kind is in the game (`ECataclysmTownPieceKind`) and which of the materials it wears (`ECataclysmTownPieceLook`)
WALLS = ("wall_whole_1", "wall_whole_2", "wall_window", "wall_torn", "wall_knee_1", "wall_knee_2", "corner_tall", "corner_low", "buttress", "doorway", "door_side", "door_low", "door_steps", "rafters")
LYING = ("arm_edge_1", "arm_edge_2", "arm_house_1", "arm_house_2", "fountain_eye")
THINGS = {"fountain": "Fountain", "fountain_eye": "FountainEye", "well": "Well", "stall": "Stall", "stall_fallen": "Stall", "cart": "Wagon", "cart_broken": "Wagon", "bench": "Bench", "bench_over": "Bench",
          "fill_rafters": "OnRuinFloor", "fill_slates": "OnRuinFloor", "fill_heap": "OnRuinFloor", "bed": "OnRuinFloor", "hearth": "OnRuinFloor", "drift_1": "Plate", "drift_2": "Plate", "drift_3": "Plate",
          "sunken_1": "Sunken", "sunken_2": "Sunken", "sunken_3": "Sunken", "sunken_4": "Sunken"}


def piece(name):
    if name in things.CATALOGUE or name == "city":
        return (city if name == "city" else things).piece(name)
    return (houses if name in houses.CATALOGUE else chapel if name in chapel.CATALOGUE else living).piece(name)


def kind_of(name) -> str:
    if name in things.CATALOGUE or name == "city":
        return "City" if name == "city" else THINGS.get(name, "Small")
    for start, kind in {"house": "House", "ruin": "HouseRuin", "low": "HouseLow", "heap": "Heap", "column": "Column", "drum": "Drum", "altar": "Altar", "tomb": "Tomb", "arm_stand": "ArmStanding", "arm_edge": "ArmOverEdge",
                        "arm_house": "ArmRoundHouse", "arm_city": "ArmToCity", "growth_ground": "GrowthOnGround", "growth_wall": "GrowthOnWall", "sac": "Sac", "slime": "Slime"}.items():
        if name.startswith(start):
            return kind
    return {"buttress": "Buttress", "rafters": "Rafters"}.get(name) or ("Corner" if name.startswith("corner") else "Door" if name.startswith("door") else "Wall")


def look_of(name) -> str:
    if name in houses.CATALOGUE or name in chapel.OF_HOUSES:
        return "House"
    if name in chapel.CATALOGUE:
        return "Chapel"
    if name == "city":
        return "City"
    if name in things.CATALOGUE and name not in things.OF_LIVING:
        return "Sunken" if name.startswith("sunken") else "Things"
    return "ArmLying" if name in LYING else "ArmToCity" if name in living.CITY else "Arm" if name in living.ARMS else "Growth"


# the boxes -----------------------------------------------------------------------------------------------------------------------


def _box(x0, x1, y0, y1, high, turn=0.0):
    """A box from the piece's own measures, `turn` in degrees on the screen; answered in the game's axes: middle, half, yaw, height."""
    return ((y0 + y1) / 2, (x0 + x1) / 2, (y1 - y0) / 2, (x1 - x0) / 2, -turn, high)


def _along(path, thick, here, many):
    """Boxes along the part of an arm where `here`, each as long as its share of it."""
    at = np.flatnonzero(here)
    out = []
    for part in np.array_split(at, many):
        a, b = path[part[0]], path[min(part[-1] + 1, len(path) - 1)]
        way = (b - a)[:2] / np.linalg.norm((b - a)[:2])
        off = (path[part, :2] - (a + b)[:2] / 2) @ np.array((way, (-way[1], way[0]))).T
        wide, across = thick[part].max(), (off[:, 1].max() + off[:, 1].min()) / 2
        middle = (a + b)[:2] / 2 + across * np.array((-way[1], way[0]))
        half, deep = np.abs(off[:, 0]).max() + 0.5 * wide, (off[:, 1].max() - off[:, 1].min()) / 2 + wide
        out.append((middle[1], middle[0], deep, half, -np.degrees(np.arctan2(way[1], way[0])), float((path[part, 2] + thick[part]).max())))
    return out


def boxes(name, corners) -> list:
    """What stops a body, at most three. None for what lies under a step's height, hangs on a wall, or stands where no body comes."""
    low, high = corners.min(0), corners.max(0)
    top = float(high[2])
    if name in ("fountain", "well"):
        # SIX SIDES about a round wall: three boxes through the middle.
        r = 186.0 if name == "fountain" else 78.0
        return [_box(-r, r, -r * 0.577, r * 0.577, top, turn) for turn in (0, 60, 120)]
    if name.startswith("stall"):
        return [_box(-124, 124, -82, 82, top)]
    if name.startswith("cart"):
        return [_box(-112, 112, -78, 78, top), _box(112, high[0], -42, 42, 60.0)]
    if kind_of(name) in ("Bench", "Small"):
        # WITHOUT the crumbs beside it. No higher than a step: it stops nobody.
        return [] if top <= STEP else [_box(-78, 78, -50, 50, top)] if name == "fallen_wall" else [_box(-32, 40, -25, 25, top)] if name == "stone_big" else [_box(low[0], high[0], low[1], high[1], top)]
    if name in things.CATALOGUE or name == "city":
        return []
    if name in houses.CELLS:
        across, deep = houses.CELLS[name]
        # AS THE GAME'S PLAN HAS IT: the cells less what they leave free, and not the eaves over the lane.
        return [_box(-across * 200 + INSET, across * 200 - INSET, -deep * 200 + INSET, deep * 200 - INSET, top)]
    if name.startswith("heap"):
        return [_box(low[0] + 30, high[0] - 30, low[1] + 20, high[1] - 20, top)]
    if name.startswith("corner"):
        return [_box(-200, HALF_THICK, -HALF_THICK, HALF_THICK, top), _box(-HALF_THICK, HALF_THICK, HALF_THICK, 200, top)]
    if name == "doorway":
        return [_box(-200, chapel.DOOR.left - 200, -HALF_THICK, HALF_THICK, top), _box(chapel.DOOR.right - 200, 200, -HALF_THICK, HALF_THICK, top)]
    if name in ("door_side", "door_low"):
        return [_box(-200, 330 - 200, -HALF_THICK, HALF_THICK, top)]
    if name.startswith("wall"):
        return [_box(-200, 200, -HALF_THICK, HALF_THICK, top)]
    if name == "buttress" or name.startswith(("column", "drum")):
        return [_box(low[0], high[0], low[1], high[1], top)]
    if name == "altar" or name.startswith("tomb"):
        # WITHOUT the crumbs beside it and the corner of the lid that reaches out.
        return [_box(-116, 116, -55, 55, top)]
    if name.startswith("sac"):
        return [_box(-32, 32, -32, 32, top)]
    if name in ("arm_edge_1", "arm_edge_2", "arm_house_1", "arm_house_2"):
        body = living.CATALOGUE[name]()
        path, thick = body.path, body.thick
        lies = (path[:, 2] + thick > STEP) & (path[:, 2] - thick < 100)
        # OVER AN EDGE the ground is on its near side; round a house it lies beside the house's own box.
        lies &= path[:, 1] < 20 if name.startswith("arm_edge") else np.arange(len(path)) > 0
        return _along(path, thick, lies, 3 if name != "arm_house_2" else 1)
    return []


def parts(name) -> list:
    """An arm as lengths of itself, in the game's axes: middle, half, yaw, and how low and how high each is. Its whole box holds the ground between its bends and what
    stands under it, so nothing can be asked of that: whether it is seen from a place, whether it comes between the camera and somebody."""
    if kind_of(name) not in ("ArmStanding", "ArmOverEdge", "ArmRoundHouse"):
        return []
    body = living.CATALOGUE[name]()
    path, thick, out = body.path, body.thick, []
    for part in np.array_split(np.flatnonzero(path[:, 2] + thick > -500), 20):
        a, b, wide = path[part[0]], path[min(part[-1] + 1, len(path) - 1)], thick[part].max()
        way = (b - a)[:2]
        long = np.linalg.norm(way)
        way = way / long if long > 1 else np.array((1.0, 0.0))
        off = (path[part, :2] - (a + b)[:2] / 2) @ np.array((way, (-way[1], way[0]))).T
        middle, half = (off.max(0) + off.min(0)) / 2, (off.max(0) - off.min(0)) / 2 + wide * np.array((0.6, 0.95))
        at = (a + b)[:2] / 2 + middle[0] * way + middle[1] * np.array((-way[1], way[0]))
        out.append([float(v) for v in (at[1], at[0], half[1], half[0], -np.degrees(np.arctan2(way[1], way[0])), (path[part, 2] - thick[part]).min(), (path[part, 2] + thick[part]).max())])
    return out


def told(name) -> dict:
    """Everything the importer and the table say of a piece, in the game's axes."""
    corners, faces, *_ = piece(name)
    low, high = corners.min(0), corners.max(0)
    cells = houses.CELLS.get(name) or ((1, 1) if name in chapel.CATALOGUE or name.startswith("heap") else (0, 0))
    return {"kind": kind_of(name), "look": look_of(name), "triangles": 2 * len(faces), "low": [round(float(v), 1) for v in low[[1, 0, 2]]], "high": [round(float(v), 1) for v in high[[1, 0, 2]]],
            # Deep first: the game's X looks into the screen.
            "cells": [int(cells[1]), int(cells[0])], "boxes": [[round(float(v), 1) + 0.0 for v in box] for box in boxes(name, corners)], "parts": [[round(v, 1) + 0.0 for v in one] for one in parts(name)]}


def table(known=None) -> str:
    """The rows as C++ reads them."""
    def f(v):
        return f"{v:.1f}f"

    lines = ["// MADE BY tools/models/void_town_export.py table, FROM THE PIECES THEMSELVES. Change a piece there and make this again; do not write here."]
    for name in CATALOGUE:
        one = (known or {}).get(name) or told(name)
        stops = ", ".join("{FVector2D(" + f"{b[0]:.1f}, {b[1]:.1f}" + "), FVector2D(" + f"{b[2]:.1f}, {b[3]:.1f}" + f"), {f(b[4])}, {f(b[5])}" + "}" for b in one["boxes"])
        lengths = ", ".join("{FVector2D(" + f"{b[0]:.1f}, {b[1]:.1f}" + "), FVector2D(" + f"{b[2]:.1f}, {b[3]:.1f}" + f"), {f(b[4])}, {f(b[5])}, {f(b[6])}" + "}" for b in one["parts"])
        lo, hi = (", ".join(f"{v:.1f}" for v in one[k]) for k in ("low", "high"))
        lines.append("{" + f'TEXT("{name}"), ECataclysmTownPieceKind::{one["kind"]}, ECataclysmTownPieceLook::{one["look"]}, FIntPoint({one["cells"][0]}, {one["cells"][1]}), FVector({lo}), FVector({hi}), {{{stops}}}, {one["triangles"]}, {{{lengths}}}' + "},")
    return "\n".join(lines) + "\n"


# the files -----------------------------------------------------------------------------------------------------------------------


def to_the_game(v):
    """A place or a direction of the piece in the game's axes."""
    return np.asarray(v)[..., [1, 0, 2]]


def kept(name) -> dict:
    """What the file of a piece holds: corners (the piece's own), faces, a colour for each corner, and the sets of places for each face's corners."""
    corners, faces, tone, laid, *more = piece(name)
    color = np.ones((len(corners), 4))
    color[:, :3] = tone[:, None]
    places = [laid / SIZE]
    if more:
        marks, pivot, hinge, lid = more
        turns = np.linalg.norm(hinge, axis=1) > 0.5
        color[:, 1], color[:, 2], color[:, 3] = marks[:, 1], 0.5 + 0.5 * lid, marks[:, 3]
        six = np.c_[to_the_game(corners - pivot) / 100, to_the_game(hinge)] * turns[:, None]
        places += [six[:, k : k + 2][faces] for k in (0, 2, 4)]
    return {"corners": corners, "faces": faces, "color": color, "places": places}


def seen_by_the_game(file: dict, open_=1.0, player=None, sway=0.0, now=0.0):
    """THE MATERIAL'S OWN STEPS (`MOVES` in `tools/generate_void_pieces.py`) on what a file holds, for a piece that stands at the world's origin unturned:
    where its corners are, in the game's axes. The tests hold it beside `living.moved`."""
    at = to_the_game(file["corners"]).astype(float)
    six = np.zeros((len(at), 6))
    for k, place in enumerate(file["places"][1:]):
        six[file["faces"].ravel(), 2 * k : 2 * k + 2] = place.reshape(-1, 2)
    r, h, lid = six[:, :3] * 100, six[:, 3:], np.round(file["color"][:, 2] * 2 - 1)
    out = at.copy()
    for i in np.flatnonzero((h * h).sum(1) > 0.25):
        long = np.linalg.norm(h[i])
        axis = h[i] / long

        def turned(v, about, angle):
            return v * np.cos(angle) + np.cross(about, v) * np.sin(angle) + about * (about @ v) * (1 - np.cos(angle))

        q = r[i]
        if lid[i]:
            # THE GAME'S AXES ARE A MIRROR of the piece's, so every turn goes the other way round.
            q = turned(q, axis, -lid[i] * (long - 0.86) * (1 - open_))
        elif player is not None:
            to = np.asarray(player, float) - (at[i] - r[i])
            up = np.array((0, 0, 1.0)) if abs(axis[2]) < 0.94 else np.array((1.0, 0, 0))
            across = np.cross(up, axis)
            across /= np.linalg.norm(across)
            over = np.cross(axis, across)
            ahead, side, high = to @ axis, to @ across, to @ over
            share = np.clip((ahead / np.linalg.norm(to) + 0.5) / 0.6, 0, 1)
            share = share * share * (3 - 2 * share)
            yaw = np.clip(np.arctan2(side, ahead), -0.55, 0.55) * share
            pitch = np.clip(np.arctan2(high, np.hypot(ahead, side)), -0.25, 0.25) * share
            q = turned(turned(q, across, -pitch), over, yaw)
        out[i] = at[i] - r[i] + q
    return out


def mesh_of(name, file):
    import bpy

    corners, faces = file["corners"], file["faces"]
    mesh = bpy.data.meshes.new(name)
    mesh.materials.append(bpy.data.materials.new("void_" + look_of(name)))
    mesh.vertices.add(len(corners))
    # THE GAME'S X IS THE PIECE'S Y. Blender's -Y is the game's +Y, so the piece is turned a quarter here and not mirrored.
    mesh.vertices.foreach_set("co", np.c_[corners[:, 1], -corners[:, 0], corners[:, 2]].astype(np.float32).ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(len(faces), dtype=np.int32) * 4)
    for number, place in enumerate(file["places"]):
        mesh.uv_layers.new(name=f"UV{number}").uv.foreach_set("vector", place.astype(np.float32).ravel())
    mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", file["color"][faces.ravel()].astype(np.float32).ravel())
    mesh.update(calc_edges=True)
    mesh.validate()
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    if name not in living.CATALOGUE and name not in things.OF_LIVING:
        mesh.set_sharp_from_angle(angle=np.radians(SHARP_THING if name in things.CATALOGUE else SHARP))
    return mesh


def export(folder, only=()):
    import bpy

    record = folder / "void_pieces.json"
    known = json.loads(record.read_text()) if only and record.exists() else {}
    for name in only or CATALOGUE:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        body = bpy.data.objects.new(name, mesh_of(name, kept(name)))
        bpy.context.scene.collection.objects.link(body)
        body.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="EDGE", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        known[name] = told(name)
        if len(body.data.polygons) * 2 != known[name]["triangles"]:
            raise RuntimeError(f"{name}: Blender kept {len(body.data.polygons)} of {known[name]['triangles'] // 2} faces")
        print("VOID PIECE file", name, known[name]["triangles"], "triangles", flush=True)
    record.write_text(json.dumps(known, indent=1))
    print(f"VOID PIECES: wrote {len(only or CATALOGUE)} of {len(CATALOGUE)} to {folder}; {sum(v['triangles'] for v in known.values()):,} triangles")


if __name__ == "__main__":
    given = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else sys.argv[1:]
    if given == ["table"]:
        TABLE.write_text(table(), encoding="utf-8", newline="\n")
        print(f"wrote {len(CATALOGUE)} rows to {TABLE}")
    elif given:
        target = pathlib.Path(given[0])
        target.mkdir(parents=True, exist_ok=True)
        export(target, tuple(given[1:]))
    else:
        print(__doc__)
        sys.exit(2)
