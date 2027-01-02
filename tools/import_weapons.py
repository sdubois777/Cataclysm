"""Bring our own weapons into the game's files. Runs inside the editor:

    CATACLYSM_WEAPON_FOLDER=<folder> python tools/run_editor_python.py --allow-rendering tools/import_weapons.py

The folder holds, for each weapon, `<row name>.fbx` and `<row name>_colour.png`, `_normal.png`, `_orm.png` and `_wear.png`, which `tools/models/weapon_models.py make`
(`weapon_whips.py make` for the whips) makes from nothing. For each it writes, under `/Game/Models/Weapons/<Type>/`, `SM_Weapon_<Base>`, `T_Weapon_<Base>_*` and `MI_Weapon_<Base>`. All of them
share one material, `/Game/Models/Weapons/M_Weapon_Made`, so a skill that wants something of a weapon's surface has one place to ask it of. IT SHOWS HOW WELL
KEPT THE WEAPON IS (`weapon_wear.py`), by the number the game tells the mesh (`CataclysmPlayerFigure::KeptAs`).

A WHIP HAS A SECOND MODEL, `<row name>_rope.fbx`, whose lash hangs on a row of bones: it becomes `SK_Weapon_<Base>` beside the coil, with a skeleton of
its own and the same pictures. AND WHAT IS SHOT, `Shot_Arrow` and `Shot_Bolt`, goes to `/Game/Models/Weapons/Shots/`; it lies along +X.

IT ENDS WITH AN ERROR when a model is not held at its origin, points another way than +Z, or has more than one place for a material. The table of weapon
models says scale 1 and no turn for every one of them but the shields, because each is made as the hand holds it. And when a rope is not what
`CataclysmWhipRope.cpp` counts on: its bones and their order, its two material slots, its length.
"""

from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gear_wear  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
import item_pictures  # noqa: E402
import weapon_wear  # noqa: E402
from generate_ground_looks import replace  # noqa: E402

FOLDER, MATERIAL = "/Game/Models/Weapons", "M_Weapon_Made"
KINDS = {"colour": ("COLOR", unreal.TextureCompressionSettings.TC_DEFAULT), "normal": ("NORMAL", unreal.TextureCompressionSettings.TC_NORMALMAP),
         "orm": ("MASKS", unreal.TextureCompressionSettings.TC_MASKS), "wear": ("MASKS", unreal.TextureCompressionSettings.TC_MASKS)}
BONES = ["handle", *(f"lash_{k + 1:02d}" for k in range(28))]
#: A rope from the foot of its handle to the end of its tail.
LONG_CM, MAY_DIFFER_CM = 378.0, 2.0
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
    """The one material. It is made once in a run, anew: every instance names it, so it keeps its place and gets its nodes again. `first` are the pictures it
    reads where no instance names one, which every instance does."""
    look = fx.there(FOLDER, MATERIAL)
    if look is None:
        look = fx.create(MATERIAL, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    else:
        fx.LIBRARY.delete_all_material_expressions(look)
    fx.set_and_check(look, "used_with_skeletal_mesh", True)               # the whips' ropes, since their models are ours too
    g = fx.Graph(look)
    node = {kind: g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=kind, texture=one,
                         sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{KINDS[kind][0]}")) for kind, one in first.items()}
    told = g.node(unreal.MaterialExpressionScalarParameter, parameter_name=gear_wear.TOLD, default_value=0.0, use_custom_primitive_data=True,
                  primitive_data_index=gear_wear.TOLD_AT)
    alone = g.node(unreal.MaterialExpressionScalarParameter, parameter_name=gear_wear.CONDITION, default_value=gear_wear.STARTS)
    state = g.between(alone, g.minus(told, 1.0), g.held(g.times(told, 1000.0)))         # 0 for a mesh nobody told anything, and 1 + its condition otherwise
    colour, rough, metal = weapon_wear.laid_on(g, node["colour"], (node["orm"], "G"), (node["orm"], "B"), tuple((node["wear"], channel) for channel in "RGBA"), state)
    for value, goes in ((colour, WHERE.MP_BASE_COLOR), (node["normal"], WHERE.MP_NORMAL), ((node["orm"], "R"), WHERE.MP_AMBIENT_OCCLUSION), (rough, WHERE.MP_ROUGHNESS),
                        (metal, WHERE.MP_METALLIC)):
        g.out(value, goes)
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
    lies = ("Shield", "Crossbow", "Fist", "Whip", "Shot_")                # wider than they are high, or worn, coiled, or flying along X
    if not (low.z < 0 < high.z and low.x < 0 < high.x and low.y < 0 < high.y) or high.z - low.z < max(high.x - low.x, high.y - low.y) and not any(one in base for one in lies):
        fx.stop(f"SM_{name} is not held at its origin or does not point up: {low} to {high}")
    fx.save(made)
    unreal.log(f"WEAPON| {base}: SM_{name}, {made.get_num_triangles(0)} triangles, Z {low.z:.1f} to {high.z:.1f}, X {low.x:.1f} to {high.x:.1f}, Y {low.y:.1f} to {high.y:.1f}")


def rope(source: pathlib.Path, base: str, folder: str, name: str, look) -> None:
    """The whip whose lash falls to the floor: `UCataclysmWhipRopeComponent` puts each of its bones where the rope is."""
    path = f"SK_{name}"
    # A SKELETON OF AN EARLIER RUN would be asked to take this one's bones, so it goes first.
    replace(f"{folder}/{path}")
    replace(f"{folder}/{path}_Skeleton")
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": True, "import_mesh": True, "import_animations": False, "import_materials": False, "import_textures": False,
                       "create_physics_asset": False, "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("skeletal_mesh_import_data")
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    made = bring(source / f"{base}_rope.fbx", folder, path, ui)
    skeleton = made.get_editor_property("skeleton")
    bones = [str(one) for one in unreal.AnimPoseExtensions.get_bone_names(skeleton.get_reference_pose())]
    slots = list(made.get_editor_property("materials"))
    places = [str(one.get_editor_property("material_slot_name")) for one in slots]
    long = 2.0 * made.get_bounds().box_extent.z
    if bones != BONES or places != ["handle", "lash"] or abs(long - LONG_CM) > MAY_DIFFER_CM:
        fx.stop(f"{path} is {long:.1f} cm long, has the bones {bones} and the material slots {places}")
    for one in slots:
        one.set_editor_property("material_interface", look)
    made.set_editor_property("materials", slots)
    fx.save(skeleton)
    fx.save(made)
    unreal.log(f"WEAPON| {base}: {path}, {len(bones)} bones, {long:.1f} cm long")


def build() -> None:
    source = pathlib.Path(os.environ.get("CATACLYSM_WEAPON_FOLDER") or fx.stop("CATACLYSM_WEAPON_FOLDER does not name the weapons' folder"))
    bases = item_pictures.rows()
    names = [file.stem for file in sorted(source.glob("*.fbx")) if not file.stem.endswith("_rope")]
    if not names or (strange := [name for name in names if name not in bases and not name.startswith("Shot_")]):
        fx.stop(f"{source} holds no weapon, or models of no item base: {names and strange}")
    if missing := [f"{name}_{kind}.png" for name in names for kind in KINDS if not (source / f"{name}_{kind}.png").is_file()]:
        fx.stop(f"nothing was made: {missing} are missing in {source}")
    if missing := [name for name in names if name.startswith("Weapon_Whip") and not (source / f"{name}_rope.fbx").is_file()]:
        fx.stop(f"nothing was made: no rope for {missing} in {source}")
    # BEFORE THE FIRST PICTURE: the material's own pictures are those of the first weapon, and a second import takes that weapon's away to make them anew. A material that
    # still reads them then no longer compiles.
    if (today := fx.there(FOLDER, MATERIAL)) is not None:
        fx.LIBRARY.delete_all_material_expressions(today)
    parent = None
    for base in names:
        folder, asset = (f"{FOLDER}/Shots", f"SM_{base}") if base.startswith("Shot_") else item_pictures.model_for(base, bases)
        name = asset.removeprefix("SM_")
        seen = pictures(source, base, folder, name)
        parent = parent or material(seen)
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
        if base.startswith("Weapon_Whip"):
            rope(source, base, folder, name, look)
    unreal.log(f"WEAPON| DONE: {len(names)} weapons")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Bringing the weapons in raised {type(error).__name__}: {error}")
        sys.exit(1)
