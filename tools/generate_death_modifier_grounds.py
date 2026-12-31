"""Build what two of Death's dungeon modifiers look like: Cryptquake's pit of bones and Necrotic Ground's low fog. Runs inside the editor, from Unreal 5.9 on:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_modifier_grounds.py

It makes everything: the pit's two pictures (`bone_pit_pictures.py`, about half a minute) and two materials. It needs
`T_FX_Noise` and `T_Ground_Rock`, which the game has.
- `M_Death_BonePit`, a decal that follows the line of sight down into the pictures, as `M_FX_BrokenGround` does. Its pictures hold how pale a bone is
  where that one's hold the heat, and it shows the second BEFORE the floor gives way too: cracks that run from the middle outward, and a floor that sags.
- `M_Death_LowFog`, for level sheets below the knee. The fog stays where it is in the world and drifts with a wind; the camera only looks into it.
`CataclysmFloorObstacle.cpp` and `CataclysmLowFog.cpp` place them; both work out the rest from the time.
"""
from __future__ import annotations

import pathlib
import subprocess
import sys
import tempfile

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import NEVER, ONE, ROCK, THREE, code, replace  # noqa: E402

PICTURES = ("T_Ground_Death_BonePit_A", "T_Ground_Death_BonePit_B")
#: What `ACataclysmFloorObstacle` sets, and `Steps`, how finely the sight is followed: 1.5 m deep, one step is 3 cm. `Gapes` and `Stays` are `bone_pit_pictures.py`'s:
#: how wide the cracks are as the floor gives way, and round the open pit.
PIT_NUMBERS = {"DepthCm": 150.0, "RadiusCm": 400.0, "Turn": 0.0, "WarnsAt": NEVER, "BornAt": NEVER, "Steps": 56.0, "Gapes": 0.5, "Stays": 0.25}
PIT = """
float Age = Now - BornAt, Warned = saturate(Now - WarnsAt);
Cover = 0; N = float3(0, 0, 1); Glow = 0;
// THE DECAL'S AXES, turned round by `Turn`, lie along the floor.
float2 Across = float2(cos(Turn), sin(Turn)), Down = float2(-Across.y, Across.x);
float2 Along = -V.xy / max(V.z, 0.25) * DepthCm / (2.5 * RadiusCm);
float2 Shift = float2(dot(Along, Across), dot(Along, Down));
float4 a = A.SampleLevel(ASampler, UV, 0), b = B.SampleLevel(BSampler, UV, 0);
// WHAT OF A CRACK IS OPEN when it gapes by this share: the picture says how far a place lies from its middle.
#define GAPE(Crack, Share) (smoothstep(0.999 - (Share), 1 - 0.75 * (Share), Crack) * smoothstep(0.0, 0.08, Share))
if (Age < 0)
{
    // THE SECOND BEFORE: from the middle outward the floor cracks, each crack a hairline that opens as wide as a hand is long, and it sags between them.
    float Out = length(UV - 0.5) * 2.5, Come = smoothstep(0.0, 0.4, 1.5 * Warned + 0.1 - Out) * step(0.0, Now - WarnsAt), Line = GAPE(b.a, Gapes * Come);
    // THE SHINE LIES 30 CM DOWN: the near edge of the crack hides it, and its far side is seen as torn stone.
    float Deep = smoothstep(1 - 0.8 * Gapes * Come, 1.02, B.SampleLevel(BSampler, UV + Shift * 30 / DepthCm, 0).a) * smoothstep(0.0, 0.08, Come) * Line;
    float Rough = Crust.SampleLevel(CrustSampler, UV * RadiusCm / 60, 1).b;
    Cover = 1 - (1 - 0.30 * a.a * Come) * (1 - 0.97 * Line);
    Glow = Pale * 0.09 * Deep * smoothstep(0.1, 0.6, Warned);
    return lerp(float3(0.006, 0.006, 0.006), float3(0.030, 0.025, 0.020) * (0.3 + Rough), Line * (1 - Deep));
}
// EVERY PLATE OF THE FLOOR HAS ITS TURN, from the middle outward: all of it has fallen after 0.35 seconds.
#define GONE(Order) saturate((Age + 0.02 - (Order) * 0.24) * 9)
float Before = 0, After = 1;
[loop] for (int i = 1; i <= int(Steps); ++i)
{
    float At = i / Steps;
    float4 Here = A.SampleLevel(ASampler, UV + Shift * At, 0);
    if (Here.r * GONE(Here.b) <= At) { After = At; break; }
    Before = At;
}
[loop] for (int k = 0; k < 5; ++k)
{
    float Mid = 0.5 * (Before + After);
    float4 Here = A.SampleLevel(ASampler, UV + Shift * Mid, 0);
    if (Here.r * GONE(Here.b) <= Mid) After = Mid; else Before = Mid;
}
float2 Q = UV + Shift * After;
a = A.SampleLevel(ASampler, Q, 0); b = B.SampleLevel(BSampler, Q, 0);
float Still = GONE(a.b), Bone = a.g;
float2 Slope = (b.rg - 0.5) * 16 * DepthCm / RadiusCm * Still;
N = normalize(float3(Slope.x * Across + Slope.y * Down, 1));
// OLD STONE, EARTH AND BONE, each with a grain of its own.
float2 W = Q * RadiusCm / 150;
float4 q = Crust.SampleLevel(CrustSampler, W * 4.2, 1);
float Lot = Noise.SampleLevel(NoiseSampler, Q * 5.3, 0).r;
float3 Earth = float3(0.040, 0.033, 0.027) * (0.45 + 1.0 * q.b);
float3 Old = lerp(float3(0.055, 0.038, 0.024), float3(0.40, 0.335, 0.235), Bone) * (0.72 + 0.45 * Lot);
float3 Base = lerp(Earth, Old, step(0.08, Bone));
// A STEEP SIDE LIES IN SHADE: below a bone that is the gap to the next, and so no bone looks drawn out downward. AND THE DEEPER THE DARKER.
float Lit = lerp(1, (0.12 + 0.88 * smoothstep(0.30, 0.62, N.z)) * (0.04 + 0.96 * pow(b.b, 1.5)) * (1 - 0.62 * smoothstep(0.25, 1.0, a.r)), Still);
Base *= Lit;
// WHERE A PLATE OF THE FLOOR HANGS IN IT, THE FLOOR ITSELF IS SEEN, only darker.
float Hangs = smoothstep(0.55, 0.8, N.z) * (1 - smoothstep(0.36, 0.44, a.r)) * (1 - step(0.08, Bone));
Base = lerp(Base, float3(0.006, 0.006, 0.006), Hangs);
Cover = a.a * lerp(1, 1 - 0.8 * Lit, Hangs) * saturate(Still * 4);
// THE CRACKS that run on into the whole floor stay, narrower, and those between plates until these have fallen; so does the floor's sag.
float Gone = saturate(a.a * 4) * saturate(Still * 4), Line = GAPE(b.a, lerp(Gapes, Stays, saturate(Age * 3)));
Cover = max(Cover, max(0.9 * Line * (1 - a.a * saturate(Still * 4)), 0.30 * a.a * (1 - saturate(Still * 4))));
Base = lerp(float3(0.006, 0.006, 0.006), Base, Gone);
Glow = Pale * 0.09 * Line * smoothstep(0.5, 1.0, b.a) * (1 - a.a) * saturate(1 - Age * 2);
return Base;
"""
#: What `ACataclysmLowFog` sets. `Most` is what ONE of its sheets hides at its thickest.
FOG_NUMBERS = {"Most": 0.15, "Bright": 0.22, "Wind": 37.0, "Wide": 1000.0, "SoftCm": 30.0, "Left": 0.3}
#: `ACataclysmLowFog::MostThinned` patches of ground that hurts: X and Y of the middle, and how far each reaches. None reaches anywhere until the game says so.
THIN = tuple(f"Thin{each}" for each in range(8))
#: BANKS WITH BARE FLOOR BETWEEN THEM, torn into threads. The sheets share the banks and each has threads of its own, which drift at another speed: seen from above
#: that is what gives it height. IT ENDS SOFTLY at whatever stands in it, so no sheet cuts a leg off with a line.
FOG = """
float2 Way = float2(0.59, 0.81) * Wind * Now;
float2 q = (Where.xy - Way * (0.8 + 0.25 * Sheet.x)) / Wide;
float Warp = Noise.Sample(NoiseSampler, q * 0.40 + Sheet.x * 0.37 + Now * 0.003).r - 0.5;
float Bank = Noise.Sample(NoiseSampler, (Where.xy - Way * 0.8) / Wide * 0.42 + Warp * 0.16 + Sheet.x * 0.012).r;
float Threads = Noise.Sample(NoiseSampler, q * float2(1.1, 0.75) + Warp * 0.30 + Sheet.x * 0.61 - Now * 0.006).r;
float Thick = smoothstep(0.60, 0.84, Bank) * saturate(0.60 + 2.8 * (Threads - 0.62));
// OVER GROUND THAT HURTS LITTLE OF IT IS LEFT, and all of it again a metre beyond.
float Here = 1;
#define THIN(Patch) if (Patch.z > 0) Here = min(Here, lerp(Left, 1, smoothstep(Patch.z, Patch.z + 100, length(Where.xy - Patch.xy))));
PATCHES
Cover = Most * Thick * Here * saturate(Sheet.y) * saturate((Behind - Before) / SoftCm);
return float3(0.86, 1.0, 0.90) * Bright;
""".replace("PATCHES", "\n".join(f"THIN({name})" for name in THIN))


def pictures() -> dict:
    folder = pathlib.Path(tempfile.mkdtemp(prefix="death_modifiers_"))
    # BY THE PYTHON OF THIS MACHINE: the editor's own has neither numpy nor Pillow.
    made = subprocess.run(["python", str(pathlib.Path(__file__).with_name("bone_pit_pictures.py")), str(folder)], capture_output=True, text=True, check=False)
    if made.returncode:
        fx.stop(f"the pictures were not made: {made.stderr[-600:]}")
    tasks = []
    for name in PICTURES:
        replace(f"{fx.TEXTURES}/{name}")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(folder / f"{name}.png"), "destination_path": fx.TEXTURES, "destination_name": name, "automated": True,
                           "save": False, "replace_existing": True}.items():
            task.set_editor_property(key, value)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    found = {}
    for name in PICTURES:
        found[name] = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} was not brought in")
        for key, value in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_BC7, "address_x": unreal.TextureAddress.TA_CLAMP,
                           "address_y": unreal.TextureAddress.TA_CLAMP,
                           # WHOLE FROM THE FIRST FRAME: the warning is one second long, and a picture that is still coming in has no cracks yet.
                           "never_stream": True}.items():
            fx.set_and_check(found[name], key, value)
        fx.save(found[name])
    return found


def begun(name: str, settings: dict):
    replace(f"{fx.MATERIALS}/{name}")
    made = fx.create(name, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in settings.items():
        fx.set_and_check(made, key, value)
    return made, fx.Graph(made)


def numbers(g, asked: dict) -> dict:
    return {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value) for name, value in asked.items()}


def place(g, name: str):
    """A vector the game sets, without its fourth number."""
    given = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(given, only, "")
    return only


def whole(g, name: str, kind):
    """One of the game's pictures, handed to our own words."""
    there = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} is not there")
    return g.node(unreal.MaterialExpressionTextureObject, texture=there, sampler_type=kind)


def pit() -> None:
    kinds = unreal.MaterialSamplerType
    found = pictures()
    # TRANSLUCENT FIRST, A DECAL SECOND, and `begun` sets them in this order: a decal that is still opaque does not compile for that moment.
    made, g = begun("M_Death_BonePit", {"blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "material_domain": unreal.MaterialDomain.MD_DEFERRED_DECAL,
                                        "tangent_space_normal": False})
    # THE COLOUR EVERY ENEMY OF DEATH SHINES IN, which the game gives it.
    pale = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Pale", default_value=unreal.LinearColor(0.35, 0.75, 0.45, 1.0))
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(pale, only, "")
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "V": g.node(unreal.MaterialExpressionCameraVectorWS),
             "Now": g.node(unreal.MaterialExpressionTime), "Pale": only, "A": whole(g, PICTURES[0], kinds.SAMPLERTYPE_LINEAR_COLOR),
             "B": whole(g, PICTURES[1], kinds.SAMPLERTYPE_LINEAR_COLOR), "Noise": whole(g, "T_FX_Noise", kinds.SAMPLERTYPE_MASKS),
             "Crust": whole(g, ROCK, kinds.SAMPLERTYPE_LINEAR_COLOR), **numbers(g, PIT_NUMBERS)}
    assert len(found) == len(PICTURES)
    its = code(g, PIT, asked, THREE, (("Cover", ONE), ("N", THREE), ("Glow", THREE)))
    g.out((its, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((its, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out((its, "N"), unreal.MaterialProperty.MP_NORMAL)
    g.out((its, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.9), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def fog() -> None:
    made, g = begun("M_Death_LowFog", {"blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "two_sided": True})
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "Now": g.node(unreal.MaterialExpressionTime),
             "Sheet": g.node(unreal.MaterialExpressionTextureCoordinate), "Behind": g.node(unreal.MaterialExpressionSceneDepth),
             "Before": g.node(unreal.MaterialExpressionPixelDepth), "Noise": whole(g, "T_FX_Noise", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
             **numbers(g, FOG_NUMBERS), **{name: place(g, name) for name in THIN}}
    its = code(g, FOG, asked, THREE, (("Cover", ONE),))
    g.out((its, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((its, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


if __name__ == "__main__":
    try:
        pit()
        fog()
        unreal.log("Built Cryptquake's pit of bones and Necrotic Ground's low fog.")
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the grounds of Death's modifiers raised {type(error).__name__}: {error}")
        sys.exit(1)
