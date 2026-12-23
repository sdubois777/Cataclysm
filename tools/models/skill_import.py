"""Brings the models of `skill_models.py`, `death_models.py` and `device_models.py` into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by `CATACLYSM_MODEL_FOLDER`, one set at a time: the pictures that lie there say which, and without any it is the
Void's. It writes a static mesh for each file, and the one set of pictures all of them wear, into the place that `SETS` names. It makes NO
MATERIAL: for the Void `generate_void_forms.py` does that, and puts `skill_mouth.ush` and `skill_eye.ush` into it. What each picture place of
a model holds stands at `further_places` in `skill_shapes.py` and in `death_shapes.py`. Where a device's parts hang is in `device_parts.json`.

Nothing here comes from an art pack, so it may go into git once somebody has said so.
"""

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

#: By the pictures' first word: the place in the game's files, how a model's name begins, the pictures' name, and the third picture.
SETS = {
    "void": ("/Game/Models/VoidForms", "SM_Void_", "Void_Forms", "rough_shade_glow"),
    "death": ("/Game/Models/DeathThings", "SM_Death_", "Death_Things", "rough_shade_cover"),
    "device": ("/Game/Models/Devices", "SM_Device_", "Devices", "rough_shade_glow"),
}
#: How many rows of picture places each kind of model has: with fewer it would not move as it should.
ROWS = {"mouth": 7, "eye": 3, "arm": 1, "lash": 1, "whip": 1, "wand": 1, "spear": 1, "leech": 1, "moon": 3}
#: How far a model may move out of its own box, so that it is not left out at the screen's edge.
ROOM = 600.0


def model(file, begins, wanted):
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("generate_lightmap_u_vs", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = shared.bring(str(file).replace("\\", "/"), f"{begins}{file.stem}", ui, unreal.FbxFactory())
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    # THE FURTHER PICTURE PLACES HOLD CENTIMETRES AND DEGREES, so they need full precision and must stay where they are.
    settings.set_editor_property("use_full_precision_u_vs", True)
    settings.set_editor_property("generate_lightmap_u_vs", False)
    settings.set_editor_property("recompute_normals", False)
    meshes.set_lod_build_settings(made, 0, settings)
    for side in ("positive_bounds_extension", "negative_bounds_extension"):
        made.set_editor_property(side, unreal.Vector(ROOM, ROOM, ROOM))
    shared.assets.save_loaded_asset(made)
    rows = meshes.get_num_uv_channels(made, 0)
    if rows != wanted:
        raise RuntimeError(f"{file.stem} has {rows} rows of picture places and not {wanted}")
    shared.say(f"{file.stem}: {made.get_num_triangles(0)} triangles, {rows} rows of picture places, {made.get_bounding_box()}")


def main():
    folder = pathlib.Path(shared.FOLDER)
    found = [name for name in SETS if (folder / f"{name}_colour.png").exists()]
    if len(found) > 1:
        raise RuntimeError(f"{folder} holds the pictures of {found}: one set at a time")
    kind = found[0] if found else "void"
    shared.HERE, begins, title, third = SETS[kind]
    if found:
        shared.pictures(kind, title, third)
    for file in sorted(folder.glob("*.fbx")):
        model(file, begins, ROWS[file.stem.split("_")[0]] if kind == "void" else {"death": 2, "device": 1}[kind])
    shared.say("done")


if __name__ == "__main__":
    main()
