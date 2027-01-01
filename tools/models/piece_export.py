"""What the exporters of the worlds' pieces share (`void_town_export.py`, `war_field_export.py`): how a piece becomes a file, and how a row says its measures.

WHAT A FILE HOLDS. Centimetres. The piece's own X is the game's Y and its own Y the game's X, so a piece's front, its -Y, looks along the game's -X, toward
the camera, and a turn on the screen is a yaw of minus that (as `village_export.py`). `kept` gives for a piece: `corners` (n, 3) in its own axes, `faces`
(m, 4), `color` (n, 4), `places` (a list of (m, 4, 2), one for each set of texture coordinates), and, where it has them, `slot` (m,) and `looks` (m, 4, 3).
"""

from __future__ import annotations

import json
import pathlib
import sys

import numpy as np


def to_the_game(v):
    """A place or a direction of the piece in the game's axes."""
    return np.asarray(v)[..., [1, 0, 2]]


def measures(one: dict) -> str:
    """Cells, reach and stops of a row, as C++ reads them."""
    def f(v):
        return f"{v:.1f}f"

    stops = ", ".join("{FVector2D(" + f"{b[0]:.1f}, {b[1]:.1f}" + "), FVector2D(" + f"{b[2]:.1f}, {b[3]:.1f}" + f"), {f(b[4])}, {f(b[5])}" + "}" for b in one["boxes"])
    lo, hi = (", ".join(f"{v:.1f}" for v in one[k]) for k in ("low", "high"))
    return f"FIntPoint({one['cells'][0]}, {one['cells'][1]}), FVector({lo}), FVector({hi}), {{{stops}}}"


def mesh_of(name, file, slots, sharp=None):
    """`sharp`: edges past this many degrees stay sharp, and none where it is None. A file that says where its corners look is kept as it is."""
    import bpy

    corners, faces = file["corners"], file["faces"]
    mesh = bpy.data.meshes.new(name)
    for slot in slots:
        mesh.materials.append(bpy.data.materials.new(slot))
    mesh.vertices.add(len(corners))
    # THE GAME'S X IS THE PIECE'S Y. Blender's -Y is the game's +Y, so the piece is turned a quarter here and not mirrored.
    mesh.vertices.foreach_set("co", np.c_[corners[:, 1], -corners[:, 0], corners[:, 2]].astype(np.float32).ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(len(faces), dtype=np.int32) * 4)
    if file.get("slot") is not None:
        mesh.polygons.foreach_set("material_index", file["slot"].astype(np.int32))
    for number, place in enumerate(file["places"]):
        mesh.uv_layers.new(name=f"UV{number}").uv.foreach_set("vector", place.astype(np.float32).ravel())
    mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER").data.foreach_set("color", file["color"][faces.ravel()].astype(np.float32).ravel())
    mesh.update(calc_edges=True)
    mesh.validate()
    mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
    if file.get("looks") is not None:
        if len(mesh.polygons) != len(faces):
            raise RuntimeError(f"{name}: Blender kept {len(mesh.polygons)} of {len(faces)} faces")
        n = file["looks"].reshape(-1, 3)
        mesh.normals_split_custom_set(np.c_[n[:, 1], -n[:, 0], n[:, 2]].tolist())
    elif sharp is not None:
        mesh.set_sharp_from_angle(angle=np.radians(sharp))
    return mesh


def export(folder, record, says, catalogue, only, kept, told, slots_of, sharp_of):
    """Writes the files of `only`, or of the whole catalogue, and their record, which the importer reads. `says` begins each line of the log."""
    import bpy

    record = folder / record
    known = json.loads(record.read_text()) if only and record.exists() else {}
    for name in only or catalogue:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.unit_settings.scale_length = 0.01
        file = kept(name)
        body = bpy.data.objects.new(name, mesh_of(name, file, slots_of(name), sharp_of(name)))
        bpy.context.scene.collection.objects.link(body)
        body.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{name}.fbx"), use_selection=True, object_types={"MESH"}, bake_anim=False, mesh_smooth_type="EDGE", axis_forward="-Z", axis_up="Y", colors_type="LINEAR")
        known[name] = told(name)
        if len(body.data.polygons) != len(file["faces"]):
            raise RuntimeError(f"{name}: Blender kept {len(body.data.polygons)} of {len(file['faces'])} faces")
        print(says, "file", name, known[name]["triangles"], "triangles", flush=True)
    record.write_text(json.dumps(known, indent=1))
    print(f"{says}S: wrote {len(only or catalogue)} of {len(catalogue)} to {folder}; {sum(v['triangles'] for v in known.values()):,} triangles")


def command(argv, doc, catalogue, path, table, export_, more=None):
    """What both exporters do when they are called: `table`, a word of `more`, or a folder to write into."""
    given = argv[argv.index("--") + 1 :] if "--" in argv else argv[1:]
    if given == ["table"]:
        path.write_text(table(), encoding="utf-8", newline="\n")
        print(f"wrote {len(catalogue)} rows to {path}")
    elif len(given) == 1 and given[0] in (more or {}):
        print(more[given[0]]())
    elif given:
        target = pathlib.Path(given[0])
        target.mkdir(parents=True, exist_ok=True)
        export_(target, tuple(given[1:]))
    else:
        print(doc)
        sys.exit(2)
