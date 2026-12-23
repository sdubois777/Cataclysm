"""Brings the models of `skill_models.py` into the game's files. Run inside the Unreal editor, by `tools/run_editor_python.py`.

It reads the folder named by `CATACLYSM_MODEL_FOLDER` and writes into `/Game/Models/VoidForms`: three pictures, ONE material that
also moves them, two instances of it, and a static mesh for each file.

    MI_VoidForms            for components and instances: set the numbers as scalar parameters of a dynamic instance
    MI_VoidForms_Particles  for Niagara's mesh renderer: the same numbers come from the particle's dynamic parameters

    dynamic parameter 0: Open, Grow, Reach, Dissolve      Open 1 is wide open, 0 shut. Grow 0 is below the floor, 1 all out.
    dynamic parameter 1: TurnLow, TurnMiddle, TurnTip, Sway   degrees by which an arm's three parts turn toward its suckers; centimetres
    dynamic parameter 2: LookUp, LookSide, Glow, Edge     degrees; how bright the violet inside and the violet at the edges are

Nothing here comes from an art pack, so it may go into git once somebody has said so.
"""

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import voidling_import as shared  # noqa: E402

shared.HERE = "/Game/Models/VoidForms"
HERE, assets, edit, tools = shared.HERE, shared.assets, shared.edit, shared.tools
MOTION = pathlib.Path(__file__).resolve().parent / "skill_motion.ush"
#: The numbers in the order of the dynamic parameters, with what they are when nobody sets them.
NUMBERS = ((("Open", 1.0), ("Grow", 1.0), ("Reach", 1.0), ("Dissolve", 0.0)), (("TurnLow", 0.0), ("TurnMiddle", 0.0), ("TurnTip", 0.0), ("Sway", 3.0)),
           (("LookUp", 0.0), ("LookSide", 0.0), ("Glow", 6.0), ("Edge", 0.55)))
#: How far a model may move out of its own box, in centimetres, so that it is not left out of the picture at the screen's edge.
ROOM = {"mouth_neck": 800.0, "mouth": 60.0, "eye": 40.0, "arm_small": 50.0, "arm": 320.0}

TURN_NORMAL = """
float3 Old = normalize(Parameters.TangentToWorld[2]), New = normalize(Facing), v = mul(Map, Parameters.TangentToWorld);
float3 Axis = cross(Old, New);
float c = dot(Old, New);
return normalize(v * c + cross(Axis, v) + Axis * dot(Axis, v) / max(1 + c, 0.02));
"""
FINE_DOTS = "return 1 - Dissolve - frac(52.9829189 * frac(dot(floor(Parameters.SvPosition.xy), float2(0.06711056, 0.00583715))));"


def material(pictures):
    path = f"{HERE}/M_VoidForms"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    m = tools.create_asset("M_VoidForms", HERE, unreal.Material, unreal.MaterialFactoryNew())
    for use in ("niagara_mesh_particles", "instanced_static_meshes", "spline_meshes"):
        m.set_editor_property(f"used_with_{use}", True)
    m.set_editor_property("tangent_space_normal", False)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", 0.0)

    def node(kind, **settings):
        one = edit.create_material_expression(m, getattr(unreal, f"MaterialExpression{kind}"), -600, 0)
        for key, value in settings.items():
            one.set_editor_property(key, value)
        return one

    def link(a, b, into="", pin=""):
        if not edit.connect_material_expressions(a, pin, b, into):
            raise RuntimeError(f"no link from {a.get_name()} '{pin}' to {b.get_name()} '{into}'")

    def two(kind, a, b, a_pin="", b_pin=""):
        one = node(kind)
        link(a, one, "A", a_pin)
        link(b, one, "B", b_pin)
        return one

    def code(text, kind, inputs, more=()):
        """HLSL with named inputs. `inputs` is a row of (name, node, pin)."""
        one = node("Custom", code=text, output_type=getattr(unreal.CustomMaterialOutputType, kind))
        rows = []
        for name, _, _ in inputs:
            row = unreal.CustomInput()
            row.set_editor_property("input_name", name)
            rows.append(row)
        one.set_editor_property("inputs", rows)
        outs = []
        for name, out_kind in more:
            out = unreal.CustomOutput()
            out.set_editor_property("output_name", name)
            out.set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, out_kind))
            outs.append(out)
        if outs:
            one.set_editor_property("additional_outputs", outs)
        for name, source, pin in inputs:
            link(source, one, name, pin)
        return one

    # THE NUMBERS: from the instance, or from the particle that wears it.
    number = {}
    for index, row in enumerate(NUMBERS):
        particle = node("DynamicParameter", parameter_index=index, default_value=unreal.LinearColor(*(value for _, value in row)))
        particle.set_editor_property("param_names", [name for name, _ in row])
        names = list(edit.get_material_expression_output_names(particle))
        for k, (name, value) in enumerate(row):
            choice = node("StaticSwitchParameter", parameter_name="FromParticle", default_value=False)
            link(particle, choice, "True", names[k])
            link(node("ScalarParameter", parameter_name=name, default_value=value), choice, "False")
            number[name] = choice
    clock = node("StaticSwitchParameter", parameter_name="FromParticle", default_value=False)
    link(two("Multiply", node("ParticleRandom"), node("Constant", r=60.0)), clock, "True")
    link(node("ScalarParameter", parameter_name="Beat", default_value=0.0), clock, "False")
    beat = two("Add", node("Time"), clock)

    # HOW IT MOVES
    corner, further = node("VertexColor"), [node("TextureCoordinate", coordinate_index=k) for k in range(1, 6)]
    look = two("AppendVector", number["LookUp"], number["LookSide"])
    turn = two("AppendVector", two("AppendVector", number["TurnLow"], number["TurnMiddle"]), number["TurnTip"])
    moves = code(MOTION.read_text(), "CMOT_FLOAT3", [
        ("P", node("PreSkinnedPosition"), ""), ("N", node("PreSkinnedNormal"), ""), *((f"D{k + 1}", one, "") for k, one in enumerate(further)),
        ("C", corner, ""), ("Open", number["Open"], ""), ("Look", look, ""), ("Turn", turn, ""), ("Grow", number["Grow"], ""), ("Reach", number["Reach"], ""),
        ("Sway", number["Sway"], ""), ("Beat", beat, "")], [("Facing", "CMOT_FLOAT3")])

    def to_world(source, pin):
        one = node("Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                   transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        link(source, one, "", pin)
        return one

    into = unreal.MaterialProperty
    first = edit.get_material_expression_output_names(moves)[0]
    edit.connect_material_property(to_world(moves, "" if str(first) == "None" else str(first)), "", into.MP_WORLD_POSITION_OFFSET)
    facing = node("VertexInterpolator")
    link(to_world(moves, "Facing"), facing)

    # WHAT IT LOOKS LIKE
    def picture(name, kind):
        return node("TextureSample", texture=pictures[name], sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))

    colour, normal, rest = picture("colour", "COLOR"), picture("normal", "NORMAL"), picture("rough_shade_glow", "MASKS")
    shade = node("LinearInterpolate", const_a=0.35, const_b=1.0)
    link(rest, shade, "Alpha", "G")
    edit.connect_material_property(two("Multiply", colour, shade, "RGB"), "", into.MP_BASE_COLOR)
    edit.connect_material_property(rest, "R", into.MP_ROUGHNESS)
    edit.connect_material_property(rest, "G", into.MP_AMBIENT_OCCLUSION)
    way = code(TURN_NORMAL, "CMOT_FLOAT3", [("Map", normal, "RGB"), ("Facing", facing, "")])
    edit.connect_material_property(way, "", into.MP_NORMAL)
    rim = node("Fresnel", exponent=3.5, base_reflect_fraction=0.0)
    link(way, rim, "Normal")
    glow = two("Add", two("Multiply", rest, number["Glow"], "B"), two("Multiply", two("Multiply", rim, rest, "", "G"), number["Edge"]))
    violet = node("VectorParameter", parameter_name="Violet", default_value=unreal.LinearColor(0.36, 0.09, 1.0, 1.0))
    edit.connect_material_property(two("Multiply", violet, glow), "", into.MP_EMISSIVE_COLOR)
    edit.connect_material_property(code(FINE_DOTS, "CMOT_FLOAT1", [("Dissolve", number["Dissolve"], "")]), "", into.MP_OPACITY_MASK)
    problems = edit.recompile_material(m)
    if problems:
        raise RuntimeError(f"the material does not compile: {problems}")
    assets.save_loaded_asset(m)
    return m


def instance(parent, name, particles):
    path = f"{HERE}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    one = tools.create_asset(name, HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(one, parent)
    if particles:
        edit.set_material_instance_static_switch_parameter_value(one, "FromParticle", True)
        edit.update_material_instance(one)
    assets.save_loaded_asset(one)
    return one


def model(file, wears):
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
    made = shared.bring(str(file).replace("\\", "/"), f"SM_Void_{file.stem}", ui, unreal.FbxFactory())
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    settings = meshes.get_lod_build_settings(made, 0)
    # THE FURTHER PICTURE PLACES HOLD CENTIMETRES AND DEGREES, so they need their full precision and must stay where they are.
    settings.set_editor_property("use_full_precision_u_vs", True)
    settings.set_editor_property("generate_lightmap_u_vs", False)
    settings.set_editor_property("recompute_normals", False)
    meshes.set_lod_build_settings(made, 0, settings)
    room = next(value for start, value in ROOM.items() if file.stem.startswith(start))
    for side in ("positive_bounds_extension", "negative_bounds_extension"):
        made.set_editor_property(side, unreal.Vector(room, room, room))
    made.set_material(0, wears)
    assets.save_loaded_asset(made)
    places = meshes.get_num_uv_channels(made, 0)
    if places != 6:
        raise RuntimeError(f"{file.stem} has {places} rows of picture places and not 6: it would not move")
    shared.say(f"{file.stem}: {made.get_num_triangles(0)} triangles, {places} rows of picture places, {made.get_bounding_box()}")


def main():
    wears = material(shared.pictures("void", "VoidForms"))
    plain = instance(wears, "MI_VoidForms", False)
    instance(wears, "MI_VoidForms_Particles", True)
    for file in sorted(pathlib.Path(shared.FOLDER).glob("*.fbx")):
        model(file, plain)
    shared.say("done")


if __name__ == "__main__":
    main()
