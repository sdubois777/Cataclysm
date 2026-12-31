"""Bring the models of War's signs and gear into the game's files and build the materials that move them. The gear is what its skills strap on, throw, stand
behind and push. Runs inside the editor, from Unreal 5.9 on:

    copy the .fbx files of the signs and the gear (`tools/models/war_signs.py` and `war_gear.py` make them) to game/Saved/Models/WarSigns
    python tools/run_editor_python.py --allow-rendering tools/generate_war_signs.py

NOT RUN YET (2026-12-23). `--allow-rendering` is required: without a renderer Unreal 5.9 compiles no material here. War's one set of pictures has to be
there first: `tools/import_machines.py` brings it. The words that move the signs and give them their skin are in `tools/war_sign_moves.py`,
which says what each of a sign's seven numbers means. It replaces what it built before.

NOTHING HERE COMES FROM AN ART PACK. The models and pictures are the project's own, made in Blender.
"""

from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import war_sign_moves as moves  # noqa: E402
from generate_ground_looks import NEVER, code, replace  # noqa: E402

#: The packaged game takes /Game/Effects along whole; the pictures go with the materials that use them.
MODELS, PICTURES = "/Game/Effects/Meshes", "/Game/Models/War/T_War_"
FROM = pathlib.Path(__file__).resolve().parents[1] / "game" / "Saved" / "Models" / "WarSigns"
KINDS = {many: getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{many}") for many in (1, 2, 3, 4)}
SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER, "Lift": 0.05}


def turned(g, source, to_the_world: bool):
    """A direction from the model's own axes to the world's, or back."""
    sources, targets = unreal.MaterialVectorCoordTransformSource, unreal.MaterialVectorCoordTransform
    made = g.node(unreal.MaterialExpressionTransform,
                  transform_source_type=sources.TRANSFORMSOURCE_INSTANCE if to_the_world else sources.TRANSFORMSOURCE_WORLD,
                  transform_type=targets.TRANSFORM_WORLD if to_the_world else targets.TRANSFORM_INSTANCE)
    g.wire(source, made, "")
    return made


def carried(g, source):
    """Worked out at the corners and carried to the pixels."""
    made = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(source, made, "")
    return made


def found(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def model(name: str):
    file = FROM / f"{name}.fbx"
    if not file.exists():
        fx.stop(f"{file} is not there")
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False,
                       "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = str(file).replace("\\", "/"), MODELS, f"SM_War_{name}"
    task.automated = task.replace_existing = task.save = True
    task.options, task.factory = ui, unreal.FbxFactory()
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = found(f"{MODELS}/SM_War_{name}")
    # A SCRIPT RUN HAS NO INSTANCE of this subsystem (Unreal 5.9); the class's own object answers as well.
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    rows = meshes.get_num_uv_channels(made, 0)
    if rows != 4:
        fx.stop(f"{name} has {rows} rows of picture places and not 4, so its pieces would not move")
    # HALF NUMBERS WOULD ROUND the places where the pieces hang, and the pieces would come apart at their seams.
    settings = meshes.get_lod_build_settings(made, 0)
    settings.set_editor_property("use_full_precision_u_vs", True)
    meshes.set_lod_build_settings(made, 0, settings)
    if not meshes.get_lod_build_settings(made, 0).get_editor_property("use_full_precision_u_vs"):
        fx.stop(f"{name} did not take full numbers for the places where its pieces hang")
    return made


def material(name: str):
    _, move, skin, both_sides = moves.ALL[name]
    # WHAT IS AS THIN AS SMOKE is seen through; everything else is solid with holes.
    thin = name in getattr(moves, "SEEN_THROUGH", ())
    replace(f"{fx.MATERIALS}/M_War_{name}")
    made = fx.create(f"M_War_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"used_with_instanced_static_meshes": True, "tangent_space_normal": False,
                       "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT if thin else unreal.BlendMode.BLEND_MASKED, "two_sided": both_sides,
                       **({"translucency_lighting_mode": unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL} if thin else {})}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)
    when, shape = (g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=at,
                          const_default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)) for at in (0, 3))
    numbers = {key: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=key, default_value=value) for key, value in SCALARS.items()}

    def world(x, y, z):
        return turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(x, y, z, 0.0)), False)

    asked = {
        "Piece": g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1), "HangXY": g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=2),
        "HangZ": g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=3), "When": when, "Shape": shape, "Now": g.node(unreal.MaterialExpressionTime),
        "BornAt": numbers["BornAt"], "ClosesAt": numbers["ClosesAt"], "Closing": g.number(moves.CLOSING[name]),
        "See": g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=6, const_default_value=0.0),
        "P": g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                    local_origin=unreal.LocalPositionOrigin.INSTANCE),
        "Fall": world(0.0, 0.0, -1.0), "East": world(1.0, 0.0, 0.0), "N": turned(g, g.node(unreal.MaterialExpressionVertexNormalWS), False)}
    its = code(g, move, {key: asked[key] for key in moves.MOVE_ASKS}, KINDS[3], tuple((key, KINDS[many]) for key, many in moves.MOVE_GIVES.items()))
    corner = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(g.node(unreal.MaterialExpressionVertexColor), corner, "")
    seen = {"N": carried(g, turned(g, (its, "Bent"), True)), "Told": carried(g, (its, "Told")), "UV": g.node(unreal.MaterialExpressionTextureCoordinate),
            "Lift": numbers["Lift"], "Corner": corner, "Back": g.node(unreal.MaterialExpressionTwoSidedSign),
            "Where": g.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)}
    seen = {key: seen[key] for key in moves.SKIN_ASKS}
    if name != "Cut":
        for key, file, kind in zip(moves.SKIN_PICTURES, ("colour", "normal", "orm"), ("COLOR", "NORMAL", "MASKS"), strict=True):
            seen[key] = g.node(unreal.MaterialExpressionTextureObject, texture=found(PICTURES + file), sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))
    look = code(g, skin, seen, KINDS[3], tuple((key, KINDS[many]) for key, many in moves.SKIN_GIVES.items()))
    into = unreal.MaterialProperty
    g.out(turned(g, (its, "return"), True), into.MP_WORLD_POSITION_OFFSET)
    for out, where in (("return", into.MP_BASE_COLOR), ("Glow", into.MP_EMISSIVE_COLOR), ("Skin", into.MP_NORMAL), ("Rough", into.MP_ROUGHNESS),
                       ("Metal", into.MP_METALLIC), ("Cover", into.MP_OPACITY if thin else into.MP_OPACITY_MASK)):
        g.out((look, out), where)
    g.out(g.number(0.5 if name == "Cut" else 0.25), into.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def layer(name: str, words: str, numbers: dict, asks) -> None:
    """A second material over a body's own or a weapon's: the chalk-white stripe, and the dents in the shield."""
    replace(f"{fx.MATERIALS}/M_War_{name}")
    made = fx.create(f"M_War_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # LIT BY THE ROOM, or white chalk would shine in the dark. What it costs has to be measured.
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    for key, value in {"used_with_skeletal_mesh": True, "used_with_morph_targets": True, "tangent_space_normal": False, "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT,
                       "translucency_lighting_mode": unreal.TranslucencyLightingMode.TLM_SURFACE}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)
    asked = {key: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=key, default_value=value) for key, value in numbers.items()}
    look = code(g, words, asked | asks(g) | {
        "N": g.node(unreal.MaterialExpressionVertexNormalWS),
        "Noise": g.node(unreal.MaterialExpressionTextureObject, texture=found(f"{fx.TEXTURES}/T_FX_Noise"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)},
        KINDS[3], tuple((key, KINDS[many]) for key, many in moves.SKIN_GIVES.items()))
    into = unreal.MaterialProperty
    for out, where in (("return", into.MP_BASE_COLOR), ("Glow", into.MP_EMISSIVE_COLOR), ("Skin", into.MP_NORMAL), ("Rough", into.MP_ROUGHNESS),
                       ("Metal", into.MP_METALLIC), ("Cover", into.MP_OPACITY)):
        g.out((look, out), where)
    g.out(g.number(0.1), into.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def of_the_stripe(g) -> dict:
    return {"Now": g.node(unreal.MaterialExpressionTime), "P": carried(g, g.node(unreal.MaterialExpressionPreSkinnedPosition))}


def of_the_dents(g) -> dict:
    ways = {key: g.node(unreal.MaterialExpressionVectorParameter, parameter_name=key, default_value=unreal.LinearColor(*value, 0.0))
            for key, value in moves.DENTS_WAYS.items()}
    return ways | {"AcrossW": turned(g, ways["Across"], True), "UpW": turned(g, ways["Up"], True),
                   "P": g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                               local_origin=unreal.LocalPositionOrigin.INSTANCE)}


def build() -> None:
    layer("Stripe", moves.STRIPE, moves.STRIPE_NUMBERS, of_the_stripe)
    layer("Dents", moves.DENTS, moves.DENTS_NUMBERS, of_the_dents)
    for name, (models, *_) in moves.ALL.items():
        look = material(name)
        for each in models:
            shape = model(each)
            shape.set_material(0, look)
            for side in ("positive_bounds_extension", "negative_bounds_extension"):
                shape.set_editor_property(side, unreal.Vector(moves.REACH, moves.REACH, moves.REACH))
            fx.save(shape)
    unreal.log(f"Built {len(moves.ALL)} materials, the chalk stripe and the shield's dents for {sum(len(models) for models, *_ in moves.ALL.values())} models of War's signs and gear.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's signs raised {type(error).__name__}: {error}")
        sys.exit(1)
