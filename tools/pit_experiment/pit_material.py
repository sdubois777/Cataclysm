"""EXPERIMENT, 2026-12-23: the decal material of the pit. Runs inside the editor:

    python tools/run_editor_python.py tools/pit_experiment/pit_material.py

It reads C:/fx1_shots/warhammer_pit/work/T_Pit_A.png and T_Pit_B.png (`pit_picture.py` makes them) and replaces what it built before.
"""
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import generate_effect_materials as fx  # noqa: E402

WORK = pathlib.Path("C:/fx1_shots/warhammer_pit/work")
#: What the film sets each frame: `CataclysmSkillFilm.cpp`.
SCALARS = {"DepthCm": 80.0, "RadiusCm": 500.0, "Open": 1.0, "Grow": 2.0, "Hot": 1.0, "Fade": 1.0}
CODE = """
// THE LINE OF SIGHT IS FOLLOWED DOWN into the height picture until it meets it. The decal's axes are the floor's.
float Deep = DepthCm * Open;
float2 Shift = -V.xy / max(V.z, 0.25) * Deep / (2.5 * RadiusCm);
float Before = 0, After = 1;
[loop] for (int i = 1; i <= 32; ++i)
{
    float At = i / 32.0;
    if (A.SampleLevel(ASampler, UV + Shift * At, 0).r <= At) { After = At; break; }
    Before = At;
}
[loop] for (int k = 0; k < 5; ++k)
{
    float Mid = 0.5 * (Before + After);
    if (A.SampleLevel(ASampler, UV + Shift * Mid, 0).r <= Mid) After = Mid; else Before = Mid;
}
float2 Q = UV + Shift * After;
float4 a = A.SampleLevel(ASampler, Q, 0), b = B.SampleLevel(BSampler, Q, 0);
float Out = length(UV - 0.5) / 0.4;
float There = a.a * (1 - smoothstep(Grow - 0.18, Grow, Out)) * Fade * step(max(abs(UV.x - 0.5), abs(UV.y - 0.5)), 0.498);
float Own = smoothstep(0.05, 0.6, a.r);
float Dim = (0.12 + 0.88 * b.b) * (1 - 0.85 * smoothstep(0.1, 0.95, a.r));
float3 Stone = float3(0.105, 0.085, 0.075) * (0.45 + 1.3 * a.b);
Cover = 1 - (1 - Own) * Dim;
float3 Base = Stone * Own * Dim / max(Cover, 0.001);
Cover *= There;
N = normalize(float3((b.rg - 0.5) * 16 * Deep / RadiusCm, 1));
Glow = pow(a.g, 1.6) * Hot * There * float3(2.6, 0.36, 0.03);
return Base;
"""


def replace(path: str) -> None:
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
        fx.stop(f"could not remove {path}")


def build() -> None:
    names = ("T_Pit_A", "T_Pit_B")
    replace(f"{fx.MATERIALS}/M_FX_Pit")
    for name in names:
        replace(f"{fx.TEXTURES}/{name}")
    tasks = []
    for name in names:
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(WORK / f"{name}.png"), "destination_path": fx.TEXTURES, "destination_name": name,
                           "automated": True, "save": False, "replace_existing": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    pictures = {}
    for name in names:
        made = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} was not imported")
        for key, value in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
                           "address_x": unreal.TextureAddress.TA_CLAMP, "address_y": unreal.TextureAddress.TA_CLAMP}.items():
            fx.set_and_check(made, key, value)
        fx.save(made)
        pictures[name] = made
    made = fx.create("M_FX_Pit", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "tangent_space_normal", False)
    g = fx.Graph(made)
    code = g.node(unreal.MaterialExpressionCustom)
    outputs = []
    for name, kind in (("Cover", unreal.CustomMaterialOutputType.CMOT_FLOAT1), ("N", unreal.CustomMaterialOutputType.CMOT_FLOAT3),
                       ("Glow", unreal.CustomMaterialOutputType.CMOT_FLOAT3)):
        one = unreal.CustomOutput()
        one.set_editor_property("output_name", name)
        one.set_editor_property("output_type", kind)
        outputs.append(one)
    asked = ["UV", "V", "A", "B", *SCALARS]
    inputs = []
    for name in asked:
        one = unreal.CustomInput()
        one.set_editor_property("input_name", name)
        inputs.append(one)
    code.set_editor_property("inputs", inputs)
    code.set_editor_property("additional_outputs", outputs)
    code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    code.set_editor_property("code", CODE)
    code.set_editor_property("description", "Pit")
    g.wire(g.node(unreal.MaterialExpressionTextureCoordinate), code, "UV")
    g.wire(g.node(unreal.MaterialExpressionCameraVectorWS), code, "V")
    for to, name in (("A", "T_Pit_A"), ("B", "T_Pit_B")):
        g.wire(g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=pictures[name],
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), code, to)
    for name, value in SCALARS.items():
        g.wire(g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value), code, name)
    g.out((code, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((code, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out((code, "N"), unreal.MaterialProperty.MP_NORMAL)
    g.out((code, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.92), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    unreal.log(f"Built {fx.MATERIALS}/M_FX_Pit")
    # A DARK FLOOR TO TRY IT ON, a stand-in for the film alone: the stone we have is pale.
    replace(f"{fx.MATERIALS}/M_Pit_DarkFloor")
    floor = fx.create("M_Pit_DarkFloor", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(floor, "used_with_instanced_static_meshes", True)
    g = fx.Graph(floor)
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    flat = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), flat, "")
    where = g.node(unreal.MaterialExpressionFrac)
    g.wire(g.times(flat, 1.0 / 420.0), where, "")
    grain = g.picture("Noise", noise, where)
    g.out(g.times(g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.055, 0.052, 0.06, 1.0)),
                  g.add(0.55, grain)), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.number(0.8), unreal.MaterialProperty.MP_ROUGHNESS)
    fx.LIBRARY.recompile_material(floor)
    fx.save(floor)
    unreal.log(f"Built {fx.MATERIALS}/M_Pit_DarkFloor")


try:
    build()
except SystemExit:
    raise
except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
    unreal.log_error(f"Building the pit raised: {error}")
    sys.exit(1)
