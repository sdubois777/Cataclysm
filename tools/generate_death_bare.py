"""The bare skeleton of Death's Sword: brings its body and its three pictures in and gives it its material. Runs inside the editor, from Unreal 5.9 on:

    CATACLYSM_MODEL_FOLDER=<folder of BareSkeleton.fbx> python tools/run_editor_python.py --allow-rendering tools/generate_death_bare.py

NOT RUN YET (2026-12-24). The game finds the body by `FCataclysmDeathBones::Model`: Pale Stride draws it in the place of the player's body for the length of the stride,
and Danse Macabre 1.15 times as tall beside the player. IT HANGS ON THE PLAYER'S OWN SKELETON, so it takes the player's pose and plays the player's clips.

DRY BONE AND NOTHING THAT GLOWS: the owner approved "bare, dull bones" on 2026-12-23. The third picture says: red, how rough; green, how open to the light.
The importer may warn of "invalid bind poses"; the lengths that this script reads back say whether the body stands as it was made.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_death_signs import found  # noqa: E402
from generate_ground_looks import MESHES, ONE, THREE, code, replace  # noqa: E402

PLAYER = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
BODY, SURFACE, PICTURE = "SK_Death_Bare", "M_Death_Bare", "T_Death_Bare_"
PICTURES = {"colour": "COLOR", "normal": "NORMAL", "rough_shade_cover_metal": "MASKS"}
#: As tall as it was made, in cm, and how far the imported one may be from that.
TALL_CM, MAY_DIFFER_CM = 177.0, 3.0

#: IN THE CRACKS IT IS DARK. `Lift` is the little light of its own that all of Death's signs have, so that it is seen in a dungeon's shade.
SKIN = """
float3 Bone = Colour * lerp(0.25, 1.0, saturate(Mask.g / 0.8));
Rough = max(Mask.r, 0.7);
Glow = Bone * Lift;
return Bone;
"""


def bring(folder: pathlib.Path, source: str, place: str, name: str, options=None):
    if not (folder / source).is_file():
        fx.stop(f"{folder / source} is not there")
    replace(f"{place}/{name}")
    task = unreal.AssetImportTask()
    for key, value in {"filename": (folder / source).as_posix(), "destination_path": place, "destination_name": name, "automated": True, "save": False,
                       "replace_existing": True}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
        task.set_editor_property("factory", unreal.FbxFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return found(f"{place}/{name}")


def pictures(folder: pathlib.Path) -> dict:
    made = {}
    for name, kind in PICTURES.items():
        one = bring(folder, f"bare_{name}.png", fx.TEXTURES, f"{PICTURE}{name}")
        fx.set_and_check(one, "srgb", kind == "COLOR")
        fx.set_and_check(one, "compression_settings", {"COLOR": unreal.TextureCompressionSettings.TC_DEFAULT, "NORMAL": unreal.TextureCompressionSettings.TC_NORMALMAP,
                                                       "MASKS": unreal.TextureCompressionSettings.TC_MASKS}[kind])
        fx.save(one)
        made[name] = one
    return made


def surface(made: dict):
    replace(f"{fx.MATERIALS}/{SURFACE}")
    look = fx.create(SURFACE, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(look, "used_with_skeletal_mesh", True)
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    fx.set_and_check(look, "used_with_morph_targets", True)
    g = fx.Graph(look)
    seen = {name: g.node(unreal.MaterialExpressionTextureSample, texture=made[name], sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))
            for name, kind in PICTURES.items()}
    skin = code(g, SKIN, {"Colour": seen["colour"], "Mask": seen["rough_shade_cover_metal"],
                          "Lift": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Lift", default_value=0.10)}, THREE, (("Glow", THREE), ("Rough", ONE)))
    g.out(seen["normal"], unreal.MaterialProperty.MP_NORMAL)
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS)):
        g.out((skin, out), where)
    g.out(g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(look)
    fx.save(look)
    return look


def body(folder: pathlib.Path, look) -> None:
    skeleton = found(PLAYER)
    ui = unreal.FbxImportUI()
    for key, value in {"import_as_skeletal": True, "import_mesh": True, "import_animations": False, "import_materials": False, "import_textures": False,
                       "create_physics_asset": False, "automated_import_should_detect_type": False, "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH,
                       "skeleton": skeleton}.items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("skeletal_mesh_import_data")
    # THE PLAYER'S SKELETON IS NOT CHANGED by a body that is hung on it.
    data.set_editor_property("update_skeleton_reference_pose", False)
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    made = bring(folder, "BareSkeleton.fbx", MESHES, BODY, ui)
    if made.get_editor_property("skeleton") != skeleton:
        fx.stop(f"{BODY} is not on the player's skeleton")
    slots = list(made.get_editor_property("materials"))
    if len(slots) != 1:
        fx.stop(f"{BODY} has {len(slots)} materials and not one")
    slots[0].set_editor_property("material_interface", look)
    made.set_editor_property("materials", slots)
    # ONE MODEL FOR EVERY DISTANCE: two of them are seen at once at most. As in `generate_death_signs.py`, a script run has no instance of the subsystem.
    meshes = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) or unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
    box = made.get_bounds().box_extent
    if abs(2.0 * box.z - TALL_CM) > MAY_DIFFER_CM:
        fx.stop(f"{BODY} is {2.0 * box.z:.1f} cm tall and not {TALL_CM:.0f}")
    fx.save(made)
    unreal.log(f"DEATH BARE| DONE: {meshes.get_num_verts(made, 0)} corners, {meshes.get_lod_count(made)} models for distance, {2.0 * box.z:.1f} cm tall.")


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_MODEL_FOLDER") or fx.stop("CATACLYSM_MODEL_FOLDER does not name the skeleton's folder"))
    body(folder, surface(pictures(folder)))


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Bringing the bare skeleton in raised {type(error).__name__}: {error}")
        sys.exit(1)
