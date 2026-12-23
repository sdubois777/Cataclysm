"""Brings the whip and the wand of `weapon_models.py` into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads `Whip.fbx`, `Wand.fbx` and the three `weapon_*.png` from the folder named by `CATACLYSM_MODEL_FOLDER` and writes into `/Game/Models/Weapons`:
`SM_Weapon_Whip` and `SM_Weapon_Wand`, plain static meshes; three pictures; and one material, `M_Weapons`, which both wear.

FOR `game/Data/WeaponMeshes.csv`: scale 1, and nought in all six grip columns. The hand holds the origin and the length points along +Z.

THE MATERIAL HANGS THE WHIP'S COILS STRAIGHT DOWN however the hand is turned, and lets them sway a little. Its number `Coils`
hides them: set it to 0 on the weapon in the hand while a skill's effect draws the lash, and back to 1 after. What it reads of each corner stands
at `further` in `weapon_models.py`; the same steps stand in Python at `hanging` in `weapon_shapes.py`, where they are tested.

Nothing here comes from an art pack, so it may go into git once somebody has said so.
"""

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402
import weapon_hang  # noqa: E402

HERE = "/Game/Models/Weapons"
#: How many centimetres a coil's lowest place sways, and how far outside its own box a model may be drawn.
SWAY, ROOM = 2.5, 90.0


def material(made):
    edit, into = shared.edit, unreal.MaterialProperty
    path = f"{HERE}/M_Weapons"
    if shared.assets.does_asset_exist(path):
        shared.assets.delete_asset(path)
    m = shared.tools.create_asset("M_Weapons", HERE, unreal.Material, unreal.MaterialFactoryNew())

    def node(kind, **settings):
        one = edit.create_material_expression(m, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(a, pin, b, name):
        if not edit.connect_material_expressions(a, pin, b, name):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {b.get_name()} '{name}'")

    def out(a, pin, which):
        if not edit.connect_material_property(a, pin, which):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {which}")

    def picture(name, kind):
        return node("TextureSample", texture=made[name], sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))

    def direction(x, y, z):
        one = node("Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        link(node("Constant3Vector", constant=unreal.LinearColor(x, y, z, 1)), "", one, "")
        return one

    colour, normal, rest = picture("colour", "COLOR"), picture("normal", "NORMAL"), picture("rough_shade_glow", "MASKS")
    shade, dark = node("LinearInterpolate", const_a=0.35, const_b=1.0), node("Multiply")
    link(rest, "G", shade, "Alpha")
    link(colour, "RGB", dark, "A")
    link(shade, "", dark, "B")
    out(dark, "", into.MP_BASE_COLOR)
    out(normal, "RGB", into.MP_NORMAL)
    out(rest, "R", into.MP_ROUGHNESS)
    out(rest, "G", into.MP_AMBIENT_OCCLUSION)

    # FROM THE CORNER TO THE PLACE THE COILS HANG AT, taken in Unreal's exact numbers before the script below sees it.
    place = node("TransformPosition", transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL,
                 transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    link(node("Constant3Vector", constant=unreal.LinearColor(0, 0, weapon_hang.HANG, 1)), "", place, "")
    here = node("WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    way = node("Subtract")
    link(place, "", way, "A")
    link(here, "", way, "B")
    hang = node("Custom", code=weapon_hang.CODE, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="CoilsHangDown")
    inputs = {"ToHang": (way, ""), "Along": (direction(0, 0, 1), ""), "Side": (direction(1, 0, 0), ""), "One": (node("TextureCoordinate", coordinate_index=1), ""),
              "Two": (node("TextureCoordinate", coordinate_index=2), ""), "Corner": (node("VertexColor"), ""), "Clock": (node("Time"), ""),
              "Sway": (node("ScalarParameter", parameter_name="Sway", default_value=SWAY), ""),
              weapon_hang.COILS: (node("ScalarParameter", parameter_name=weapon_hang.COILS, default_value=1.0), "")}
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    hang.set_editor_property("inputs", pins)
    for name, (a, pin) in inputs.items():
        link(a, pin, hang, name)
    out(hang, "", into.MP_WORLD_POSITION_OFFSET)
    edit.recompile_material(m)
    shared.assets.save_loaded_asset(m)
    return m


def model(file, wears):
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    for name, value in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False),
                        ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS), ("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)):
        data.set_editor_property(name, value)
    made = shared.bring(str(file).replace("\\", "/"), f"SM_Weapon_{file.stem}", ui, unreal.FbxFactory())
    meshes = shared.editor_tool(unreal.StaticMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    # THE FURTHER PICTURE PLACES HOLD CENTIMETRES, so they need full precision and must stay where they are.
    for name, value in (("use_full_precision_u_vs", True), ("generate_lightmap_u_vs", False), ("recompute_normals", False)):
        settings.set_editor_property(name, value)
    meshes.set_lod_build_settings(made, 0, settings)
    if file.stem == "Whip":
        for side in ("positive_bounds_extension", "negative_bounds_extension"):
            made.set_editor_property(side, unreal.Vector(ROOM, ROOM, ROOM))
    made.set_material(0, wears)
    shared.assets.save_loaded_asset(made)
    if meshes.get_num_uv_channels(made, 0) != 3:
        raise RuntimeError(f"{file.stem} has not three rows of picture places")
    shared.say(f"{file.stem}: {made.get_num_triangles(0)} triangles, {made.get_bounding_box()}")


def main():
    shared.HERE = HERE
    folder = pathlib.Path(shared.FOLDER)
    wears = material(shared.pictures("weapon", "Weapons"))
    for name in ("Whip", "Wand"):
        model(folder / f"{name}.fbx", wears)
    shared.say("done")


if __name__ == "__main__":
    main()
