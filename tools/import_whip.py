"""Bring the whip that drags on the floor into the game's files: its model with a row of bones, its three pictures and its material. Runs inside the editor:

    CATACLYSM_MODEL_FOLDER=<folder> python tools/run_editor_python.py --allow-rendering tools/import_whip.py

NOT RUN YET (2026-12-25). The folder holds `Weapon_Whip.fbx`, `whip_colour.png`, `whip_normal.png` and `whip_orm.png`, which `tools/models/whip_model.py`
makes from nothing. It writes `SK_Weapon_Whip` with a skeleton of its own, `T_Whip_*` and `M_Weapon_Whip` beside the other weapons of our own.
`SM_Weapon_Whip`, the coil, stays: skills that plant, bury or throw the weapon draw it.

IT ENDS WITH AN ERROR when the model is not what `CataclysmWhipRope.cpp` counts on: its bones and their order, its two material slots, its length.
"""

from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import replace  # noqa: E402

FOLDER = "/Game/Models/Weapons"
MODEL, MATERIAL = "SK_Weapon_Whip", "M_Weapon_Whip"
BONES = ["handle", *(f"lash_{k + 1:02d}" for k in range(28))]
SLOTS = ["handle", "lash"]
#: From the foot of the handle to the end of the tail.
LONG_CM, MAY_DIFFER_CM = 378.0, 2.0
KINDS = {"colour": ("COLOR", unreal.TextureCompressionSettings.TC_DEFAULT), "normal": ("NORMAL", unreal.TextureCompressionSettings.TC_NORMALMAP),
         "orm": ("MASKS", unreal.TextureCompressionSettings.TC_MASKS)}


def bring(source: pathlib.Path, name: str, options=None):
    replace(f"{FOLDER}/{name}")
    task = unreal.AssetImportTask()
    for key, value in {"filename": source.as_posix(), "destination_path": FOLDER, "destination_name": name, "automated": True, "save": False,
                       "replace_existing": True}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
        task.set_editor_property("factory", unreal.FbxFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return unreal.EditorAssetLibrary.load_asset(f"{FOLDER}/{name}") or fx.stop(f"{name} was not made")


def material(folder: pathlib.Path):
    seen = {}
    for kind, (_, packed) in KINDS.items():
        one = bring(folder / f"whip_{kind}.png", f"T_Whip_{kind}")
        fx.set_and_check(one, "srgb", kind == "colour")
        fx.set_and_check(one, "compression_settings", packed)
        fx.save(one)
        seen[kind] = one
    replace(f"{FOLDER}/{MATERIAL}")
    look = fx.create(MATERIAL, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(look, "used_with_skeletal_mesh", True)
    g = fx.Graph(look)
    node = {kind: g.node(unreal.MaterialExpressionTextureSample, texture=one, sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{KINDS[kind][0]}"))
            for kind, one in seen.items()}
    where = unreal.MaterialProperty
    g.out(node["colour"], where.MP_BASE_COLOR)
    g.out(node["normal"], where.MP_NORMAL)
    for channel, goes in (("R", where.MP_AMBIENT_OCCLUSION), ("G", where.MP_ROUGHNESS), ("B", where.MP_METALLIC)):
        g.out((node["orm"], channel), goes)
    fx.LIBRARY.recompile_material(look)
    fx.save(look)
    return look


def model(folder: pathlib.Path, look) -> None:
    # A SKELETON OF AN EARLIER RUN would be asked to take this one's bones, so it goes first.
    replace(f"{FOLDER}/{MODEL}")
    replace(f"{FOLDER}/{MODEL}_Skeleton")
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": True, "import_mesh": True, "import_animations": False, "import_materials": False, "import_textures": False,
                       "create_physics_asset": False, "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("skeletal_mesh_import_data")
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    made = bring(folder / "Weapon_Whip.fbx", MODEL, ui)
    skeleton = made.get_editor_property("skeleton")
    bones = [str(one) for one in unreal.AnimPoseExtensions.get_bone_names(skeleton.get_reference_pose())]
    if bones != BONES:
        fx.stop(f"{MODEL} has these bones: {bones}")
    slots = list(made.get_editor_property("materials"))
    if (names := [str(one.get_editor_property("material_slot_name")) for one in slots]) != SLOTS:
        fx.stop(f"{MODEL} has the material slots {names} and not {SLOTS}")
    for one in slots:
        one.set_editor_property("material_interface", look)
    made.set_editor_property("materials", slots)
    box = made.get_bounds().box_extent
    if abs(2.0 * box.z - LONG_CM) > MAY_DIFFER_CM:
        fx.stop(f"{MODEL} is {2.0 * box.z:.1f} cm long and not {LONG_CM:.0f}")
    fx.save(skeleton)
    fx.save(made)
    meshes = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) or unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
    unreal.log(f"WHIP| DONE: {meshes.get_num_verts(made, 0)} corners, {len(bones)} bones, {2.0 * box.z:.1f} cm long.")


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_MODEL_FOLDER") or fx.stop("CATACLYSM_MODEL_FOLDER does not name the whip's folder"))
    if missing := [name for name in ("Weapon_Whip.fbx", *(f"whip_{kind}.png" for kind in KINDS)) if not (folder / name).is_file()]:
        fx.stop(f"nothing was made: {missing} are missing in {folder}")
    model(folder, material(folder))


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Bringing the whip in raised {type(error).__name__}: {error}")
        sys.exit(1)
