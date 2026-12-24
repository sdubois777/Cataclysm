"""Brings the things of `void_things.py` into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by `CATACLYSM_MODEL_FOLDER` and writes, for each thing in it, three pictures, one material and one
static mesh into `/Game/Models/Void`. They are made from nothing, so they may go into git once somebody has said so.
"""

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

shared.HERE = "/Game/Models/Void"


def main():
    for file in sorted(pathlib.Path(shared.FOLDER).glob("*.fbx")):
        name = file.stem
        title = f"Void_{name}"
        wears = shared.material(shared.pictures(name, title), title, 7.0)
        ui = unreal.FbxImportUI()
        ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
        ui.import_mesh, ui.automated_import_should_detect_type = True, False
        ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        data = ui.static_mesh_import_data
        data.set_editor_property("combine_meshes", True)
        data.set_editor_property("auto_generate_collision", False)
        data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
        made = shared.bring(str(file).replace("\\", "/"), f"SM_{title}", ui, unreal.FbxFactory())
        made.set_material(0, wears)
        shared.assets.save_loaded_asset(made)
        size = made.get_bounding_box()
        shared.say(f"{title}: {made.get_num_triangles(0)} triangles, from {size.min} to {size.max}")


if __name__ == "__main__":
    main()
