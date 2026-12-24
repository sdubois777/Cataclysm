"""Brings the ten imps of `imp_models.py` into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads what `creature_export.py` wrote (`Imp_1.fbx` to `Imp_10.fbx`, the movements and their list `imp_clips.json`) and the three `imp_*.png` from the folder named by `CATACLYSM_MODEL_FOLDER` and writes into `/Game/Models/Imp`:

    SK_Imp_1 to SK_Imp_10    the bodies, all on the one skeleton `SKEL_Imp`, which the first of them makes, and with the one `PA_Imp`
    Clips/Imp_<movement>_HeavyR and _HeavyL   every movement, for a heavy right arm and for a heavy left one; `imp_pack.json` says which arm a body has
    T_Imp_*                  the three pictures all of them share
    M_Imp, MI_Imp_<tone>     the material, and one of its kind for each tone of skin; which body wears which is dealt out in `imp_models.py`

THE NUMBERS OF THE MATERIAL: `Burn` 1 alive, 0 dead; `Served` 1 for the player's own; `GlowStrength`, to be set by eye in the game. Its steps stand
in `imp_skin.py`. IN THE GAME THE FRONT IS +Y, as with every creature that comes out of Blender by these scripts: turn the mesh by -90 degrees.

THE BODY STANDS 1.04 TO 1.12 M HIGH, lower than the capsule of today's Imp: its health bar has to hang by the body's height, not by the capsule's.
Nothing here comes from an art pack, so it may go into git once somebody has said so.
"""

import json
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import imp_skin  # noqa: E402
import voidling_import as shared  # noqa: E402

HERE = "/Game/Models/Imp"


def material(made):
    edit, into = shared.edit, unreal.MaterialProperty
    path = f"{HERE}/M_Imp"
    if shared.assets.does_asset_exist(path):
        shared.assets.delete_asset(path)
    m = shared.tools.create_asset("M_Imp", HERE, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)

    def node(kind, **settings):
        one = edit.create_material_expression(m, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(a, pin, b, name):
        if not edit.connect_material_expressions(a, pin, b, name):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {b.get_name()} '{name}'")

    def number(name, value):
        return node("ScalarParameter", parameter_name=name, default_value=value)

    lower = node("Add")
    link(node("TextureCoordinate"), "", lower, "A")
    link(node("Constant2Vector", r=0.0, g=imp_skin.BARE), "", lower, "B")

    def picture(name, kind, place=None):
        one = node("TextureSample", texture=made[name], sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))
        if place:
            link(place, "", one, "UVs")
        return one, "RGB"

    corner = node("AppendVector")
    known = node("VertexColor")
    link(known, "", corner, "A")
    link(known, "A", corner, "B")
    inputs = {"Corner": (corner, "")}
    for name, kind, what in (("colour", "COLOR", "Colour"), ("normal", "NORMAL", "Normal"), ("rough_shade_heat", "MASKS", "Rest")):
        inputs[f"Crust{what}"], inputs[f"Bare{what}"] = picture(name, kind), picture(name, kind, lower)
    inputs["Tone"] = node("VectorParameter", parameter_name=imp_skin.TONE, default_value=unreal.LinearColor(1, 1, 1, 1)), ""
    inputs["Burn"], inputs["Served"], inputs["GlowStrength"] = (number(imp_skin.BURN, 1.0), ""), (number(imp_skin.SERVED, 0.0), ""), (number(imp_skin.STRENGTH, 8.0), "")

    three, one_ = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    skin = node("Custom", code=imp_skin.CODE, output_type=three, description="ImpSkin")
    pins, answers = [], []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    for name, many in imp_skin.ANSWERS.items():
        answer = unreal.CustomOutput()
        answer.set_editor_property("output_name", name)
        answer.set_editor_property("output_type", three if many == 3 else one_)
        answers.append(answer)
    skin.set_editor_property("inputs", pins)
    skin.set_editor_property("additional_outputs", answers)
    for name, (a, pin) in inputs.items():
        link(a, pin, skin, name)
    for pin, which in (("return", into.MP_BASE_COLOR), ("Normal", into.MP_NORMAL), ("Rough", into.MP_ROUGHNESS), ("Shade", into.MP_AMBIENT_OCCLUSION), ("Light", into.MP_EMISSIVE_COLOR)):
        if not edit.connect_material_property(skin, pin, which):
            raise RuntimeError(f"no link from the skin's '{pin}' to {which}")
    edit.recompile_material(m)
    shared.assets.save_loaded_asset(m)
    return m


def tones(parent):
    out = {}
    for name, colour in imp_skin.TONES.items():
        path = f"{HERE}/MI_Imp_{name}"
        if shared.assets.does_asset_exist(path):
            shared.assets.delete_asset(path)
        one = shared.tools.create_asset(f"MI_Imp_{name}", HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        shared.edit.set_material_instance_parent(one, parent)
        shared.edit.set_material_instance_vector_parameter_value(one, imp_skin.TONE, unreal.LinearColor(*colour, 1))
        shared.assets.save_loaded_asset(one)
        out[name] = one
    return out


def body(number, wears, skeleton, physics):
    """One imp. The first is given no skeleton and makes it, and its physics parts too; the others are put on those."""
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_mesh = True
    ui.import_animations = ui.import_materials = ui.import_textures = False
    ui.create_physics_asset, ui.automated_import_should_detect_type = skeleton is None, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    if skeleton:
        ui.skeleton = skeleton
    data = ui.skeletal_mesh_import_data
    data.set_editor_property("use_t0_as_ref_pose", False)
    data.set_editor_property("update_skeleton_reference_pose", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    made = shared.bring(f"{shared.FOLDER}/Imp_{number}.fbx", f"SK_Imp_{number}", ui, unreal.FbxFactory())
    if skeleton and made.skeleton != skeleton:
        raise RuntimeError(f"imp {number} is on another skeleton")
    slot = made.get_editor_property("materials")[0]
    slot.set_editor_property("material_interface", wears)
    made.set_editor_property("materials", [slot])
    if physics:
        made.set_editor_property("physics_asset", physics)
    meshes = shared.editor_tool(unreal.SkeletalMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    settings.set_editor_property("recompute_normals", False)
    meshes.set_lod_build_settings(made, 0, settings)
    meshes.regenerate_lod(made, 3, False, False)
    shared.assets.save_loaded_asset(made)
    shared.say(f"imp {number}: corners at each distance {[meshes.get_num_verts(made, k) for k in range(meshes.get_lod_count(made))]}, {made.get_bounds()}")
    return made


def movement(name, rate, seconds, skeleton):
    ui = unreal.FbxImportUI()
    ui.import_mesh = ui.import_materials = ui.import_textures = ui.create_physics_asset = False
    ui.import_as_skeletal = ui.import_animations = True
    ui.automated_import_should_detect_type = False
    ui.mesh_type_to_import, ui.skeleton = unreal.FBXImportType.FBXIT_ANIMATION, skeleton
    data = ui.anim_sequence_import_data
    data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    data.set_editor_property("use_default_sample_rate", False)
    data.set_editor_property("custom_sample_rate", rate)
    data.set_editor_property("remove_redundant_keys", False)
    made = shared.bring(f"{shared.FOLDER}/{name}.fbx", name, ui, unreal.FbxFactory())
    long = made.get_play_length()
    if abs(long - seconds) > 0.51 / rate:
        raise RuntimeError(f"{name} is {long} seconds long and not {seconds}")
    return long


def main():
    shared.HERE = HERE
    files = json.loads(pathlib.Path(shared.FOLDER, "imp_pack.json").read_text(encoding="utf-8"))
    wears = tones(material(shared.pictures("imp", "Imp", "rough_shade_heat")))
    first = body(1, wears[files["1"]["tone"]], None, None)
    skeleton, physics = first.skeleton, first.get_editor_property("physics_asset")
    for thing, name in ((skeleton, "SKEL_Imp"), (physics, "PA_Imp")):
        if thing and thing.get_name() != name:
            shared.assets.rename_loaded_asset(thing, f"{HERE}/{name}")
            shared.assets.save_loaded_asset(thing)
    shared.assets.save_loaded_asset(first)
    for number in range(2, len(files) + 1):
        body(number, wears[files[str(number)]["tone"]], skeleton, physics)
    shared.HERE = f"{HERE}/Clips"
    for name, clip in json.loads(pathlib.Path(shared.FOLDER, "imp_clips.json").read_text(encoding="utf-8")).items():
        shared.say(f"movement {name}: {movement(name, clip['rate'], clip['seconds'], skeleton):.3f} seconds")
    # THE SKELETON AND THE PHYSICS PARTS come out of the first body's import. A body without its skeleton on the disk is loaded without a word and never moves.
    for one in (skeleton, physics):
        if not shared.assets.save_loaded_asset(one, only_if_is_dirty=False):
            raise RuntimeError(f"{one.get_name()} was not saved")
    shared.say("done")


if __name__ == "__main__":
    main()
