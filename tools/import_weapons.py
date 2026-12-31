"""Bring our own weapons into the game's files. Runs inside the editor:

    CATACLYSM_WEAPON_FOLDER=<folder> python tools/run_editor_python.py --allow-rendering tools/import_weapons.py

The folder holds, for each weapon, `<row name>.fbx` and `<row name>_colour.png`, `_normal.png` and `_orm.png`, which `tools/models/weapon_models.py make`
makes from nothing. For each it writes, under `/Game/Models/Weapons/<Type>/`, `SM_Weapon_<Base>`, `T_Weapon_<Base>_*` and `MI_Weapon_<Base>`. All of them
share one material, `/Game/Models/Weapons/M_Weapon_Made`, so a skill that wants something of a weapon's surface has one place to ask it of.

IT ENDS WITH AN ERROR when a model is not held at its origin, points another way than +Z, or has more than one place for a material. The table of weapon
models says scale 1 and no turn for every one of them, because each is made as the hand holds it.
"""

from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import item_pictures  # noqa: E402
from generate_ground_looks import replace  # noqa: E402
from import_whip import KINDS  # noqa: E402

FOLDER, MATERIAL = "/Game/Models/Weapons", "M_Weapon_Made"
WHERE = unreal.MaterialProperty


def bring(source: pathlib.Path, folder: str, name: str, options=None):
    replace(f"{folder}/{name}")
    task = unreal.AssetImportTask()
    for key, value in {"filename": source.as_posix(), "destination_path": folder, "destination_name": name, "automated": True, "save": False,
                       "replace_existing": True}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
        task.set_editor_property("factory", unreal.FbxFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return unreal.EditorAssetLibrary.load_asset(f"{folder}/{name}") or fx.stop(f"{folder}/{name} was not made")


def pictures(source: pathlib.Path, base: str, folder: str, name: str) -> dict:
    made = {}
    for kind, (_, packed) in KINDS.items():
        made[kind] = bring(source / f"{base}_{kind}.png", folder, f"T_{name}_{kind}")
        fx.set_and_check(made[kind], "srgb", kind == "colour")
        fx.set_and_check(made[kind], "compression_settings", packed)
        fx.save(made[kind])
    return made


def material(first: dict):
    """The one material. It is made once and then left alone: every instance names it."""
    if (look := fx.there(FOLDER, MATERIAL)) is not None:
        return look
    look = fx.create(MATERIAL, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    g = fx.Graph(look)
    node = {kind: g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=kind, texture=one,
                         sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{KINDS[kind][0]}")) for kind, one in first.items()}
    g.out(node["colour"], WHERE.MP_BASE_COLOR)
    g.out(node["normal"], WHERE.MP_NORMAL)
    for channel, goes in (("R", WHERE.MP_AMBIENT_OCCLUSION), ("G", WHERE.MP_ROUGHNESS), ("B", WHERE.MP_METALLIC)):
        g.out((node["orm"], channel), goes)
    fx.LIBRARY.recompile_material(look)
    fx.save(look)
    return look


def model(source: pathlib.Path, base: str, folder: str, name: str, look) -> None:
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": False, "import_mesh": True, "import_animations": False, "import_materials": False, "import_textures": False,
                       "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_STATIC_MESH}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("static_mesh_import_data")
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False,
                       "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS}.items():
        data.set_editor_property(key, value)
    made = bring(source / f"{base}.fbx", folder, f"SM_{name}", ui)
    slots = made.get_editor_property("static_materials")
    if len(slots) != 1:
        fx.stop(f"SM_{name} has {len(slots)} places for a material")
    made.set_material(0, look)
    box = made.get_bounding_box()
    low, high = box.min, box.max
    if not (low.z < 0 < high.z and low.x < 0 < high.x and low.y < 0 < high.y) or high.z - low.z < max(high.x - low.x, high.y - low.y) and "Shield" not in base and "Crossbow" not in base:
        fx.stop(f"SM_{name} is not held at its origin or does not point up: {low} to {high}")
    fx.save(made)
    unreal.log(f"WEAPON| {base}: SM_{name}, {made.get_num_triangles(0)} triangles, Z {low.z:.1f} to {high.z:.1f}, X {low.x:.1f} to {high.x:.1f}, Y {low.y:.1f} to {high.y:.1f}")


def build() -> None:
    source = pathlib.Path(os.environ.get("CATACLYSM_WEAPON_FOLDER") or fx.stop("CATACLYSM_WEAPON_FOLDER does not name the weapons' folder"))
    bases = item_pictures.rows()
    names = [file.stem for file in sorted(source.glob("*.fbx"))]
    if not names or (strange := [name for name in names if name not in bases]):
        fx.stop(f"{source} holds no weapon, or models of no item base: {names and strange}")
    if missing := [f"{name}_{kind}.png" for name in names for kind in KINDS if not (source / f"{name}_{kind}.png").is_file()]:
        fx.stop(f"nothing was made: {missing} are missing in {source}")
    for base in names:
        folder, asset = item_pictures.model_for(base, bases)
        name = asset.removeprefix("SM_")
        seen = pictures(source, base, folder, name)
        parent = material(seen)
        replace(f"{folder}/MI_{name}")
        look = fx.create(f"MI_{name}", folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(look, parent)
        for kind, one in seen.items():
            fx.LIBRARY.set_material_instance_texture_parameter_value(look, kind, one)
            if fx.LIBRARY.get_material_instance_texture_parameter_value(look, kind) != one:
                fx.stop(f"MI_{name} did not take its picture {kind}")
        fx.LIBRARY.update_material_instance(look)
        fx.save(look)
        model(source, base, folder, name, look)
    unreal.log(f"WEAPON| DONE: {len(names)} weapons")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Bringing the weapons in raised {type(error).__name__}: {error}")
        sys.exit(1)
