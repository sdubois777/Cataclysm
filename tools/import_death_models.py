"""Bring the models of Death's Greatsword, Wand, Staff, Sword, Fist and Whip into the game's files, with their three sets of pictures. Runs inside the editor:

    CATACLYSM_MODEL_FOLDER=<folder of the Death_*.fbx> python tools/run_editor_python.py --allow-rendering tools/import_death_models.py

ONE SET ALONE with CATACLYSM_MODEL_SETS=death_grips, and several with commas between; without it all of them. It makes NO MATERIAL: `tools/generate_death_signs.py` does that and has to run after it. The models come from `tools/models/death_arms_shapes.py`
`death_reach_shapes.py` and `death_grips_shapes.py`, made in Blender by this project; nothing here comes from an art pack.

IT BRINGS IN EVERYTHING OR ENDS WITH AN ERROR: it looks for every file first, and compares each model's size with its .fbx file's (`tools/fbx_size.py`).
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import fbx_size  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
from generate_death_signs import ARMS, FARS, GRASPS, MODELS, REACHES, ROOM_CM, THIRD, found  # noqa: E402
from generate_ground_looks import replace  # noqa: E402

SETS = {ARMS: "death_arms", REACHES: "death_reach", GRASPS: "death_grips", FARS: "death_far"}
TURNED = {"horse": (0, 85, 170, 255), "crow": (0, 128, 255)}
WHOSE = {"death_arms": ("bell", "gravestone_1", "gravestone_2", "gravestone_3", "slab", "slab_broken", "ridge", "ridge_skull"),
         "death_reach": ("dead_arm", "dead_arm_shut", "wraith", "icicles"),
         "death_grips": ("hemlock_fist", "hemlock_out", "handprint", "vial", "lash", "lash_hooks", "grip_hand", "collar"),
         "death_far": ("reach", "reaper", "nail", "nail_board", "nail_board_2", "nail_bolt", "candle_1", "candle_2", "candle_3"),
         "death_turned": tuple(TURNED)}
#: THE HORSE AND THE CROW wear the pictures that others brought. Their three rows after the first hold turning points in cm, some below nought, and their colours which part turns.
#: `tools/models/death_horse.py` and `death_crow.py` made them.
NAMES = tuple(name for names in WHOSE.values() for name in names)
MAY_DIFFER_CM = 1.0


def bring(source: pathlib.Path, name: str, options=None):
    replace(f"{MODELS}/{name}")
    task = unreal.AssetImportTask()
    for key, value in {"filename": source.as_posix(), "destination_path": MODELS, "destination_name": name, "automated": True, "save": False,
                       "replace_existing": True}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
        task.set_editor_property("factory", unreal.FbxFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return found(f"{MODELS}/{name}")


def picture(source: pathlib.Path, name: str, kind: str) -> None:
    one = bring(source, name)
    fx.set_and_check(one, "srgb", kind == "colour")
    fx.set_and_check(one, "compression_settings", {"colour": unreal.TextureCompressionSettings.TC_DEFAULT, "normal": unreal.TextureCompressionSettings.TC_NORMALMAP}.get(
        kind, unreal.TextureCompressionSettings.TC_MASKS))
    fx.save(one)


def model(source: pathlib.Path, name: str) -> None:
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": False, "import_mesh": True, "import_materials": False, "import_textures": False, "import_animations": False,
                       "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_STATIC_MESH}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("static_mesh_import_data")
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False,
                       "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        data.set_editor_property(key, value)
    made = bring(source, name, ui)
    # A SCRIPT RUN HAS NO INSTANCE of this subsystem (Unreal 5.9); the class's own object answers as well.
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    # THE SECOND ROW HOLDS A PIECE'S NUMBER and a share of one, so it needs every digit and must stay where it is.
    for key, value in {"use_full_precision_u_vs": True, "generate_lightmap_u_vs": False, "recompute_normals": False}.items():
        settings.set_editor_property(key, value)
    meshes.set_lod_build_settings(made, 0, settings)
    # THE SIZE BEFORE ROOM IS ADDED ROUND IT: the box counts that room too.
    box, (low, high) = made.get_bounding_box(), fbx_size.in_unreal(*fbx_size.corners(source))
    is_low, is_high = (box.min.x, box.min.y, box.min.z), (box.max.x, box.max.y, box.max.z)
    if max(abs(one - other) for one, other in zip(low + high, is_low + is_high, strict=True)) > MAY_DIFFER_CM:
        fx.stop(f"{name} reaches from {is_low} to {is_high}, and in its .fbx file from {low} to {high}")
    turns = TURNED.get(name.removeprefix("SM_Death_"))
    if (rows := meshes.get_num_uv_channels(made, 0)) != (want := 4 if turns else 2):
        fx.stop(f"{name} has {rows} rows of picture places and not {want}")
    if turns and not meshes.has_vertex_colors(made):
        fx.stop(f"{name} has lost the colours that say which part of it turns")
    for side in ("positive_bounds_extension", "negative_bounds_extension"):
        made.set_editor_property(side, unreal.Vector(ROOM_CM, ROOM_CM, ROOM_CM))
    fx.save(made)
    unreal.log(f"DEATH MODELS| {name}: {made.get_num_triangles(0)} triangles")


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_MODEL_FOLDER") or fx.stop("CATACLYSM_MODEL_FOLDER does not name the models' folder"))
    asked = os.environ.get("CATACLYSM_MODEL_SETS", "").split(",") if os.environ.get("CATACLYSM_MODEL_SETS") else list(WHOSE)
    if unknown := set(asked) - set(WHOSE):
        fx.stop(f"there is no set {sorted(unknown)}")
    models = {f"SM_Death_{name}": folder / f"Death_{name}.fbx" for one in asked for name in WHOSE[one]}
    pictures = {(f"{ours}{THIRD[ours] if kind == 'orm' else kind}", kind): folder / f"{theirs}_{kind}.png" for ours, theirs in SETS.items() if theirs in asked for kind in ("colour", "normal", "orm")}
    if missing := [str(one) for one in (*models.values(), *pictures.values()) if not one.is_file()]:
        fx.stop(f"nothing was made, {len(missing)} files are missing: {missing}")
    # `UPRIGHT` in `generate_death_signs.py` counts on it.
    if turned := [name for name, source in models.items() if name.removeprefix("SM_Death_") not in TURNED and fbx_size.lowest_piece(source) < 0]:
        fx.stop(f"the second row of {turned} is turned over in the file, and the materials turn it once more")
    for (name, kind), source in pictures.items():
        picture(source, name, kind)
    for name, source in models.items():
        model(source, name)
    unreal.log(f"DEATH MODELS| DONE: {len(models)} models and {len(pictures)} pictures.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Bringing Death's models in raised {type(error).__name__}: {error}")
        sys.exit(1)
