"""What the importers of the worlds' pieces share (`generate_void_pieces.py`, `generate_war_pieces.py`): a picture, a model and a whole catalogue into one folder.

Runs inside the editor. The files and their record come from `tools/models/piece_export.py`.
"""
from __future__ import annotations

import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import replace  # noqa: E402
from generate_void_town import there  # noqa: E402


def imported(here: str, file: pathlib.Path, name: str, options=None):
    """One file as `here`/`name`, made again from nothing. Answers what was made."""
    replace(f"{here}/{name}")
    task = unreal.AssetImportTask()
    for key, value in {"filename": str(file), "destination_path": here, "destination_name": name, "automated": True, "save": False, "replace_existing": True, "options": options}.items():
        if value is not None:
            task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return there(f"{here}/{name}")


def picture(here: str, file: pathlib.Path, name: str, kind: str, says: str) -> None:
    """A picture of a set: its `colour`, its `normal` (green up, and the engine wants it down) or its `orm`."""
    kinds = unreal.TextureCompressionSettings
    made = imported(here, file, name)
    asked = {"srgb": kind == "colour", "compression_settings": kinds.TC_NORMALMAP if kind == "normal" else kinds.TC_BC7, "flip_green_channel": kind == "normal", "never_stream": True}
    for key, value in asked.items():
        fx.set_and_check(made, key, value)
    fx.save(made)
    unreal.log(f"{says} PICTURE {name}: {made.blueprint_get_size_x()} by {made.blueprint_get_size_y()}")


def axis(g, x: float, y: float, z: float):
    """One of the piece's own axes in the world, as long as the piece is large."""
    made = g.node(unreal.MaterialExpressionTransform, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    g.wire(g.triple(x, y, z), made, "")
    return made


def model(here: str, file: pathlib.Path, name: str, told: dict, looks: dict, says: str, sets: int = 1, reach=None, off: float = 1.0) -> None:
    """A model that wears its materials. `looks`: the material for each slot by the slot's name. `sets`: how many sets of places it must have kept.
    `reach`: how far what moves in it goes out of its box. `off`: by how much its box may differ from what its file says."""
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False, "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    made = imported(here, file, name, ui)
    slots = [str(one.material_slot_name) for one in made.static_materials]
    if len(slots) != len(looks) or (len(slots) > 1 and set(slots) != set(looks)):
        fx.stop(f"{name} has the slots {slots}, and its file says {list(looks)}")
    for number, slot in enumerate(slots):
        made.set_material(number, there(looks[slot] if slot in looks else next(iter(looks.values()))))
    if reach:
        for key in ("positive_bounds_extension", "negative_bounds_extension"):
            made.set_editor_property(key, unreal.Vector(*reach))
    fx.save(made)
    # A mesh does not say it itself in Python; a script's run has no instance of the subsystem, so its default object is asked (`generate_war_signs.py`).
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    kept = meshes.get_num_uv_channels(made, 0)
    if kept < sets:
        fx.stop(f"{name} kept {kept} sets of places and needs {sets}: what moves in it would not know where it is")
    size, many = made.get_bounding_box(), made.get_num_triangles(0)
    reach = reach or (0.0, 0.0, 0.0)
    low, high = [a - b for a, b in zip(told["low"], reach, strict=True)], [a + b for a, b in zip(told["high"], reach, strict=True)]
    found = (size.min.x, size.min.y, size.min.z), (size.max.x, size.max.y, size.max.z)
    wrong = min(max(abs(a - b) for a, b in zip((*found[0], *found[1]), (*one, *two), strict=True)) for one, two in ((low, high), (told["low"], told["high"])))
    if wrong > off:
        fx.stop(f"{name} reaches from {size.min} to {size.max}, and its file says from {told['low']} to {told['high']}")
    if many != told["triangles"]:
        unreal.log_warning(f"{says} MODEL {name}: {many} triangles in the engine, {told['triangles']} in its file")
    unreal.log(f"{says} MODEL {name}: {many} triangles, {kept} sets of places, {', '.join(looks)}")


def models(record: pathlib.Path, make, says: str, only=()) -> None:
    """Every model of a record. One that cannot be made does not take the later ones with it: the end names all that failed."""
    known, failed = json.loads(record.read_text()), []
    for name, told in known.items():
        if only and name not in only:
            continue
        try:
            make(record.parent, name, told)
        except (SystemExit, Exception) as why:  # noqa: BLE001 - whatever stops one model is said, and the next is made
            unreal.log_error(f"{says} MODEL {name}: NOT MADE: {type(why).__name__}: {why}")
            failed.append(name)
    if failed:
        fx.stop(f"{len(failed)} of {len(known)} models were NOT MADE: {', '.join(failed)}")
    unreal.log(f"{says}S: {len(known)} models")
