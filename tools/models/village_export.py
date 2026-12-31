"""The pieces of Death's silent village as files the engine takes in: one FBX a piece, and the picture of the foot prints.

    blender --background --factory-startup --python tools/models/village_export.py -- <folder> [a piece's name ...]

(through `.claude/windows/blender_slot.py --geometry`: it renders nothing.) Writes `<folder>/<piece>.fbx` for the 135 pieces of
`village_pieces.CATALOGUE`, for four tufts of dead grass and three fine stones, `<folder>/village_prints.png`, and
`<folder>/village_pieces.json`: each piece's slots, triangles and box, which `tools/generate_village.py` reads.

WHAT A FILE HOLDS. Centimetres. A slot for each look of the piece, named `village_<look>`. The piece's own X is the game's Y and
its own Y the game's X, so that a piece the plan turns by `turn` on the screen has a yaw of `-turn` in the game (Blender's -Y is
the game's +Y, as for `lava_things.py`). Every corner's colour is the piece's tone there, three times; on an open grave's own
ground (`village_ground`) red is how fresh the earth is, green how deep in the hole the point lies, and blue is 1: the ground's
material knows a strip by that. A corner's place on its picture is in whole pictures, so the material needs no size.

TUFTS AND FINE STONES are the game's own here: a tuft is `village_parts.light_grass`'s five blades, each 3 to 5 cm wide where
the drawing's are 2 to 3, because from the game's camera a point of the screen is 0.6 cm of the ground; its corners look straight
up, so a tuft is lit as the ground under it is. A stone is `village_parts.rocks`, 10 cm, 48 triangles.
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import village_parts as parts  # noqa: E402
import village_pieces as pieces  # noqa: E402
import village_surfaces as surfaces  # noqa: E402

#: Which picture each look is drawn with (`village_draw.PICTURE`, which needs Blender's own modules to be read)
PICTURE = {"wood": "boards", "roof": "shakes", "coffin": "coffin", "stone": "field_stone", "mortar": "chapel_stone", "grave": "grave_stone", "bark": "bark", "thorn": "bark",
           "rope": "cloth", "linen": "cloth", "bone": "bone", "clod": "dug"}
#: Edges sharper than this stay sharp, as `village_draw.build` draws the pieces
SHARP = 45.0
#: The game's tufts and stones: how many makes; a tuft's height and a stone's size in cm at a scale of one; a blade's half width
TUFTS, PEBBLES, TUFT_HIGH, PEBBLE_SIZE, BLADE = 4, 3, 30.0, 10.0, (1.5, 2.5)
GROUND_SLOT = "ground"


def tuft(k):
    """One tuft of dead grass at the origin: five blades of two triangles leaning out from one foot, as `village_parts.light_grass`."""
    rng = np.random.default_rng(900 + k)
    n = parts.LIGHT_BLADES
    foot = np.c_[rng.normal(0, 3.3, (n, 2)), np.full(n, -2.0)]
    way = np.arange(n) * 2 * np.pi / n + rng.uniform(-0.5, 0.5, n) + rng.uniform(0, 6.28)
    long, lean = TUFT_HIGH * rng.uniform(0.6, 1.25, n), rng.uniform(0.35, 1.15, n)
    out = np.stack((np.cos(way), np.sin(way)), -1)
    side = np.concatenate((-out[:, 1:], out[:, :1], np.zeros((n, 1))), -1) * rng.uniform(*BLADE, (n, 1))
    tip = foot + np.concatenate((out * (long * lean * 0.62)[:, None], (long * (1 - 0.30 * lean))[:, None]), -1)
    corners = np.stack((foot - side, foot + side, tip + side * 0.3, tip - side * 0.3), 1).reshape(-1, 3).astype(np.float32)
    faces = np.arange(4 * n).reshape(n, 4).astype(np.int32)
    tone = np.repeat(rng.random() * 0.7 + 0.3 * rng.random(n), 4).astype(np.float32)
    laid = np.tile(np.array([(0, 0), (1, 0), (1, 1), (0, 1)], np.float32), (n, 1, 1))
    return pieces.Piece(f"tuft_{k}", {"grass": (corners, faces, tone, laid)})


def pebble(k):
    """One fine stone, half in the earth."""
    rng = np.random.default_rng(950 + k)
    heap = parts.Heap()
    parts.rocks(heap, "stone", rng, np.array([(0.0, 0.0, 0.05 * PEBBLE_SIZE)]), np.array([PEBBLE_SIZE]), 4, 0.62, 13)
    corners, faces, tone = heap.all()
    return pieces.Piece(f"pebble_{k}", {"pebble": (corners.astype(np.float32), faces.astype(np.int32), tone.astype(np.float32), np.zeros((len(faces), 4, 2), np.float32))})


def catalogue() -> dict:
    """Every piece that is written: the plan's, then the game's tufts and stones. Name to a function that makes it."""
    out = {name: (lambda name=name: pieces.piece(name)) for name in pieces.CATALOGUE}
    out |= {f"tuft_{k}": (lambda k=k: tuft(k)) for k in range(1, TUFTS + 1)}
    out |= {f"pebble_{k}": (lambda k=k: pebble(k)) for k in range(1, PEBBLES + 1)}
    return out


def in_whole_pictures(look, laid):
    """A face corner's place on its look's picture, in whole pictures. Foot prints, tufts and stones bring theirs as they are."""
    if look in PICTURE:
        return laid / np.asarray(surfaces.PICTURES[PICTURE[look]][0], np.float32)
    return laid if look in ("prints", "grass", "pebble") else laid / 100.0


def slots(piece) -> list:
    """The piece's parts in the order of its slots: look, corners (cm, the piece's own), faces, a colour for each corner, places."""
    out = []
    for look, (corners, faces, tone, laid) in piece.meshes.items():
        out.append((look, np.asarray(corners, np.float32), np.asarray(faces, np.int32), np.repeat(np.asarray(tone, np.float32)[:, None], 3, 1), in_whole_pictures(look, np.asarray(laid, np.float32))))
    if piece.ground:
        corners, faces, fresh, deep = piece.ground
        colour = np.c_[np.clip(fresh, 0, 1), np.clip(deep, 0, 1), np.ones(len(corners))].astype(np.float32)
        out.append((GROUND_SLOT, np.asarray(corners, np.float32), np.asarray(faces, np.int32), colour, np.zeros((len(faces), 4, 2), np.float32)))
    return out


def told(name, piece) -> dict:
    """What `village_pieces.json` says of a piece."""
    every = np.vstack([corners for _, corners, *_ in slots(piece)])
    return {"slots": [look for look, *_ in slots(piece)], "triangles": int(sum(2 * len(faces) for _, _, faces, *_ in slots(piece))),
            # In the game's own measure: its X is the piece's Y.
            "low": [round(float(v), 1) for v in every.min(0)[[1, 0, 2]]], "high": [round(float(v), 1) for v in every.max(0)[[1, 0, 2]]]}


def mesh_of(name, piece):
    """One Blender mesh with a material for each look, named after it."""
    import bpy

    mesh = bpy.data.meshes.new(name)
    at, faces, look, colour, place, many = [], [], [], [], [], 0
    for number, (which, corners, quads, tint, laid) in enumerate(slots(piece)):
        # THE GAME'S X IS THE PIECE'S Y. Blender's -Y is the game's +Y, so the piece is turned a quarter here and not mirrored.
        at.append(np.c_[corners[:, 1], -corners[:, 0], corners[:, 2]])
        faces.append(quads + many)
        look += [number] * len(quads)
        colour.append(tint[quads.ravel()])
        place.append(laid.reshape(-1, 2))
        many += len(corners)
        mesh.materials.append(bpy.data.materials.new(f"village_{which}"))
    at, faces, colour, place = np.vstack(at), np.vstack(faces), np.vstack(colour), np.vstack(place)
    mesh.vertices.add(len(at))
    mesh.vertices.foreach_set("co", at.astype(np.float32).ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(len(faces), dtype=np.int32) * 4)
    mesh.polygons.foreach_set("material_index", look)
    mesh.uv_layers.new(name="UVMap").uv.foreach_set("vector", place.astype(np.float32).ravel())
    mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", np.c_[colour, np.ones(len(colour))].astype(np.float32).ravel())
    mesh.update(calc_edges=True)
    mesh.validate()
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    if name.startswith("tuft"):
        mesh.normals_split_custom_set_from_vertices(np.tile((0.0, 0.0, 1.0), (len(mesh.vertices), 1)).tolist())
    elif not name.startswith("prints"):
        mesh.set_sharp_from_angle(angle=np.radians(SHARP))
    return mesh


def export(folder, only=()):
    import bpy

    # THE GAME'S MAKES of everything, as `village_pieces.Bench` asks for them.
    parts.light(True)
    record, made = folder / "village_pieces.json", catalogue()
    known = json.loads(record.read_text()) if only and record.exists() else {}
    for name in only or made:
        piece = made[name]()
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        body = bpy.data.objects.new(name, mesh_of(name, piece))
        bpy.context.scene.collection.objects.link(body)
        body.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="EDGE",
                                 axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        known[name] = told(name, piece)
        if len(body.data.polygons) * 2 != known[name]["triangles"]:
            raise RuntimeError(f"{name}: Blender kept {len(body.data.polygons)} of {known[name]['triangles'] // 2} faces")
        print("VILLAGE file", name, "triangles", known[name]["triangles"], "slots", " ".join(known[name]["slots"]))
    record.write_text(json.dumps(known, indent=1))
    # THE FOOT PRINTS' PICTURE: how deep a bare foot, a dragged foot and a hand have pressed, in red.
    import village_scene_things as things

    deep = np.asarray(things.print_picture(), np.float32)
    wide, high = deep.shape
    image = bpy.data.images.new("village_prints", wide, high, alpha=False, is_data=True)
    full = np.zeros((high, wide, 4), np.float32)
    full[..., 0] = full[..., 1] = full[..., 2] = deep.T
    full[..., 3] = 1
    image.pixels.foreach_set(full.ravel())
    image.filepath_raw, image.file_format = str(folder / "village_prints.png"), "PNG"
    image.save()
    print(f"VILLAGE wrote {len(only or made)} pieces of {len(made)} and the foot prints' picture to {folder}; {sum(v['triangles'] for v in known.values()):,} triangles in {len(known)} files")


if __name__ == "__main__":
    given = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    if not given:
        print(__doc__)
        sys.exit(2)
    target = pathlib.Path(given[0])
    target.mkdir(parents=True, exist_ok=True)
    export(target, tuple(given[1:]))
