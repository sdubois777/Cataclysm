"""Brings the four bodies of `death_servant_models.py` into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by `CATACLYSM_MODEL_FOLDER` and writes into `/Game/Models/DeathServants`: the three pictures and one skeletal mesh
for each servant whose file is there, on the player's own skeleton `SK_Mannequin`, so that every clip made for the player can be played on them. It makes NO
MATERIAL; the red, green and blue of a corner and its second picture place are explained in `death_body_shapes.py`.
"""

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

HERE = "/Game/Models/DeathServants"
PLAYER = "/Game/Characters/Mannequins/"
SERVANTS = ("BarrowGuard", "Husk", "BoneReaper", "SkeletalMage")


def body(name, skeleton, physics):
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_mesh = True
    ui.import_animations = ui.import_materials = ui.import_textures = ui.create_physics_asset = False
    ui.automated_import_should_detect_type = False
    ui.mesh_type_to_import, ui.skeleton = unreal.FBXImportType.FBXIT_SKELETAL_MESH, skeleton
    data = ui.skeletal_mesh_import_data
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("update_skeleton_reference_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = shared.bring(f"{shared.FOLDER}/{name}.fbx", f"SK_{name}", ui, unreal.FbxFactory())
    if made.skeleton != skeleton:
        raise RuntimeError(f"{name} is on another skeleton")
    made.set_editor_property("physics_asset", physics)
    meshes = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    # THE SECOND PICTURE PLACE COUNTS PIECES up to 150 and holds a share beside the number: half precision would lose the share.
    settings.set_editor_property("use_full_precision_u_vs", True)
    settings.set_editor_property("recompute_normals", False)
    meshes.set_lod_build_settings(made, 0, settings)
    meshes.regenerate_lod(made, 3, False, False)
    shared.assets.save_loaded_asset(made)
    shared.say(f"{name}: corners at each distance {[meshes.get_num_verts(made, k) for k in range(meshes.get_lod_count(made))]}, {made.get_bounds()}")


def main():
    shared.HERE = HERE
    skeleton, physics = unreal.load_asset(PLAYER + "Meshes/SK_Mannequin"), unreal.load_asset(PLAYER + "Rigs/PA_Mannequin")
    if not skeleton or not physics:
        raise RuntimeError("the player's skeleton or its physics parts are missing")
    shared.pictures("servant", "Death_Servants", "rough_shade_cover")
    for name in (k for k in SERVANTS if pathlib.Path(shared.FOLDER, f"{k}.fbx").exists()):
        body(name, skeleton, physics)
    shared.say("done")


if __name__ == "__main__":
    main()
