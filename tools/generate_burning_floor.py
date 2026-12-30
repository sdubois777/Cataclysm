"""Make what burning ground is drawn with: `M_FX_FloorFlame` on `SM_FX_FloorFlame`, and `M_FX_FloorSoot`.

    python tools/run_editor_python.py --allow-rendering tools/generate_burning_floor.py

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. IT BUILDS WHAT HAS NO FILE and leaves the rest: to
build one again, remove its file first. `CataclysmBurningFloor.cpp` places the flames and tells both materials when they began and when they end.

THE FLOOR THAT IS THERE, ON FIRE (the owner, 2026-12-25). The soot is a decal: the floor's own stones show through it, and it fades unevenly to nothing past
the edge. The flames are cards that face the camera, 15 to 45 cm high, wide at the foot and torn at the tip. EACH LIVES LESS THAN A SECOND and then stands
again beside its old place, as wide and as high as chance has it. Their feet overlap, so that low fire is one ragged sheet and not single tongues.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import generate_effect_materials as fx  # noqa: E402 -- it lies beside this script
from generate_ground_looks import MESHES, NEVER, ONE, THREE, code, fire  # noqa: E402

FLAME, SOOT = "FloorFlame", "FloorSoot"
#: The card as it is modelled, in cm. The material makes each as large as it is told.
CARD_CM = 40.0
#: As `CataclysmBurningFloor.cpp` holds it.
PAST_THE_EDGE_CM = 20.0

#: BOTH HALVES OF THE FLAME'S MATERIAL BEGIN WITH THIS, so that a flame's picture and its place never disagree about which life it is in.
#: `Own` is its chance, its height in cm, how much later it is lit and whether it is smoke.
LIFE = """
float Smoke = step(0.5, More.y);
float Lives = lerp(0.55 + 0.35 * Own.x, 1.5 + 0.6 * Own.x, Smoke);
float t = Now / Lives + Own.x * 37.0, Which = floor(t), Age = t - Which;
float H = frac(sin(fmod(Which, 977.0) * 12.9898 + Own.x * 78.233) * 43758.5453), I = frac(H * 7.13), J = frac(H * 13.71);
float Burns = saturate((Now - BornAt - More.x) * 5.0) * saturate(1.0 - (Now - ClosesAt) * 2.0);
"""

STANDS = LIFE + f"""
float Grows = lerp(0.55 + 0.55 * smoothstep(0.0, 0.5, Age), 0.5 + 0.8 * Age, Smoke);
float Wide = lerp(54.0 + 28.0 * I, 46.0, Smoke) * Grows * (H < 0.5 ? -1.0 : 1.0);
float Tall = lerp(2.0 * Own.y * (0.7 + 0.55 * J) * lerp(0.45, 1.0, Burns), 70.0, Smoke) * Grows;
// UP, AND MORE THAN HALF TOWARD THE CAMERA'S OWN UP: near the middle of the picture the game's camera looks down so steeply that a card which stood
// straight was seen a third as high as it is, and its flames as leaves that lie on the floor (films of 2026-12-25). Its foot is 4 cm over the floor.
float3 Up = normalize(float3(0, 0, 1) + 2.2 * ResolvedView.ViewUp), Side = ResolvedView.ViewRight;
float High = 1.0 - UV.y;
float3 Now3 = Side * ((UV.x - 0.5) * Wide + (J - 0.5) * 0.5 * Tall * High) + Up * (High * Tall)
    + float3((I - 0.5) * 20.0, (H - 0.5) * 20.0, 4.0 + Smoke * (14.0 + 55.0 * Age));
return Now3 - float3((UV.x - 0.5) * {CARD_CM}, 0.0, High * {CARD_CM});
"""

LOOK = LIFE + """
float High = 1.0 - UV.y;
// EACH CARD IS A PIECE OF ONE RAGGED SHEET with two or three tips of its own, which lick to the side and never stay. The noise's third half-size copy is
// the smooth one: the tips and their ways are taken from it, the tears in them from the noise itself.
float Way = smoothstep(0.4, 0.85, Noise.SampleLevel(NoiseSampler, UV * 0.5 + float2(Own.x * 2.3, Now * 0.7 + I), 3).r) - 0.5;
float X = UV.x + Way * 0.6 * High;
float Tips = smoothstep(0.42, 0.82, Noise.SampleLevel(NoiseSampler, float2(X + Own.x * 3.1 + H, Now * 0.35 + Own.x), 3).r);
float Torn = smoothstep(0.4, 0.85, Noise.Sample(NoiseSampler, float2(X * 1.25 + Own.x * 5.3 + I, UV.y * 0.55 + Now * 1.1)).r);
float Stays = smoothstep(0.0, 0.2, Age) * smoothstep(1.0, 0.6, Age);
float Mid = 1.0 - smoothstep(0.1, 0.5, abs(UV.x - 0.5));
float Shape = Mid * (0.4 + 0.75 * Tips) * (0.45 + 0.55 * Stays) - High - (0.05 + 0.8 * High) * (1.0 - Torn) * 0.7;
// ITS FOOT HAS NO EDGE: it fades into the glowing floor, sooner in its middle than at its sides.
float Foot = smoothstep(0.02, 0.32 + 0.25 * (1.0 - Mid) + 0.2 * (1.0 - Torn), High);
Cover = smoothstep(0.0, 0.22, Shape) * Foot * Stays * Burns * lerp(0.95, 0.88, Hostile);
float Hot = saturate(Shape * 1.5) * (0.3 + 0.9 * Torn) * (1.0 - 0.4 * Age) * (1.1 - 0.5 * High) * (0.55 + 0.45 * Foot);
// A HOT CORE IS PALER AND NEVER RED ALONE; what cools goes orange, then dark red-brown, then as good as black.
float3 Core = lerp(Fire, sqrt(Fire), lerp(0.3, 0.1, Hostile)) * lerp(1.35, 0.9, Hostile);
float3 Cools = Fire * float3(0.6, 0.42, 0.35) * lerp(0.9, 0.42, Hostile);
float3 Burnt = lerp(lerp(float3(0.014, 0.009, 0.007), Cools, smoothstep(0.02, 0.28, Hot)), Core, smoothstep(0.25, 0.85, Hot));
// A WISP OF BLACK SMOKE.
float Round = saturate(1.0 - 2.0 * length(UV - 0.5));
Cover = lerp(Cover, 0.34 * Round * smoothstep(0.25, 0.7, Torn) * sin(Age * 3.14159) * Burns, Smoke);
return lerp(Burnt, float3(0.012, 0.011, 0.010), Smoke);
"""

#: `Half` is half the ground's length, half its width, how round its corners are, and how far a wedge opens to either side, all in cm but the last.
#: `At` is the place on the floor in metres: divided in nodes, because a place in the world is a number of two parts, which these words cannot divide.
UNDER = f"""
float2 P = (UV - 0.5) * 2.0 * (Half.xy + {PAST_THE_EDGE_CM}), Q = abs(P) - (Half.xy - Round.x);
float In = Round.x - length(max(Q, 0.0)) - min(max(Q.x, Q.y), 0.0), Out = length(P);
if (Round.y > 0.0 && Round.y < 3.14) In = min(In, sin(clamp(Round.y - abs(atan2(P.y, P.x)), -1.5708, 1.5708)) * Out);
float A = Noise.SampleLevel(NoiseSampler, At / 2.6, 0).r, B = Noise.Sample(NoiseSampler, At / 0.74 + 0.3).r;
float Soot = smoothstep(-14.0, 40.0, In + (A - 0.5) * 60.0 + (B - 0.5) * 26.0) * smoothstep(-{PAST_THE_EDGE_CM}, -8.0, In);
float Lies = saturate((Now - BornAt - Spread * saturate(P.x / (2.0 * Half.x) + 0.5)) * 4.0);
float Gone = Now - ClosesAt, Stays = saturate((1.0 - Gone - 0.45 * A) * 2.2);
// HALF SEE-THROUGH, darker here and lighter there: the floor's own stones are seen everywhere.
Cover = saturate(Soot * (0.3 + 0.55 * B)) * Lies * Stays;
// THE FIRE'S LIGHT ON THE STONES, weak and never still.
float Light = Noise.SampleLevel(NoiseSampler, At / 1.7 + float2(0.21, 0.33) * Now, 0).r * Noise.SampleLevel(NoiseSampler, At / 1.2 - float2(0.27, 0.18) * Now, 0).r;
Glow = lerp(Fire, sqrt(Fire), 0.35) * lerp(0.17, 0.09, Hostile) * smoothstep(0.12, 0.42, Light) * smoothstep(0.0, 45.0, In) * Lies * saturate(1.0 - Gone * 2.0);
return float3(0.016, 0.013, 0.011);
"""


def flat(g, source):
    """Its first two parts."""
    made = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=False, a=False)
    g.wire(source, made, "")
    return made


def scalar(g, name: str, value: float):
    return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)


def picture(g, name: str):
    found = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} is not there")
    return g.node(unreal.MaterialExpressionTextureObject, texture=found, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)


def times(g):
    return {"Now": g.node(unreal.MaterialExpressionTime), "BornAt": scalar(g, "BornAt", 0.0), "ClosesAt": scalar(g, "ClosesAt", NEVER)}


def finished(made):
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def flame():
    made = fx.create(f"M_FX_{FLAME}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"used_with_instanced_static_meshes": True, "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT,
                       "shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "two_sided": True}.items():
        fx.set_and_check(made, key, value)
    # NOT FOGGED, as no warning is: Necrotic Ground's fog must not hide ground that can hurt the player. Issue #3251.
    fx.set_and_check(made, "use_translucency_vertex_fog", False)
    g = fx.Graph(made)

    def own(index: int, value: float):
        return g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=index, const_default_value=value)

    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), **times(g), "Own": g.pair(own(0, 0.3), own(1, 28.0)), "More": g.pair(own(2, 0.0), own(3, 0.0))}
    g.out(code(g, STANDS, asked, THREE), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    look = code(g, LOOK, asked | {"Hostile": scalar(g, "Hostile", 0.0), "Fire": fire(g), "Noise": picture(g, "T_FX_Noise")},
                THREE, (("Cover", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # WHERE THE FLOOR STILL CUTS A CARD, the cut is not seen: the card fades over the last 8 cm before it.
    near = g.node(unreal.MaterialExpressionDepthFade, fade_distance_default=8.0)
    g.out(g.times((look, "Cover"), near), unreal.MaterialProperty.MP_OPACITY)
    return finished(made)


def soot():
    made = fx.create(f"M_FX_{SOOT}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    g = fx.Graph(made)
    half = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Half", default_value=unreal.LinearColor(200.0, 200.0, 200.0, 0.0))
    look = code(g, UNDER, {
        "UV": g.node(unreal.MaterialExpressionTextureCoordinate), **times(g), "At": g.over(flat(g, g.node(unreal.MaterialExpressionWorldPosition)), 100.0),
        "Half": flat(g, half), "Round": g.pair((half, "B"), (half, "A")), "Spread": scalar(g, "Spread", 0.0),
        "Hostile": scalar(g, "Hostile", 0.0), "Fire": fire(g), "Noise": picture(g, "T_FX_Noise")}, THREE, (("Cover", ONE), ("Glow", THREE)))
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    g.out((look, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.95), unreal.MaterialProperty.MP_ROUGHNESS)
    return finished(made)


def card(look) -> None:
    """One upright card, its foot's middle in the model's own middle."""
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(f"SM_FX_{FLAME}", MESHES, unreal.StaticMesh, None) or fx.stop(f"no SM_FX_{FLAME}")
    told = unreal.StaticMesh.create_static_mesh_description(made)
    group = told.create_polygon_group()
    # THE SLOT FIRST. A mesh made in code has none, `set_material` says nothing about it, and the game then draws nothing at all.
    told.set_polygon_group_material_slot_name(group, made.add_material(look))
    corners = []
    for across, down in ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)):
        point = told.create_vertex()
        told.set_vertex_position(point, unreal.Vector((across - 0.5) * CARD_CM, 0.0, (1.0 - down) * CARD_CM))
        corners.append((point, unreal.Vector2D(across, down)))
    for face in ((0, 1, 2), (0, 2, 3)):
        built = []
        for which in face:
            one = told.create_vertex_instance(corners[which][0])
            told.set_vertex_instance_uv(one, corners[which][1], 0)
            built.append(one)
        told.create_triangle(group, built)
    made.build_from_static_mesh_descriptions([told], False, False)
    if [one.get_editor_property("material_interface") for one in made.static_materials] != [look] or made.get_num_triangles(0) != 2:
        fx.stop(f"SM_FX_{FLAME} is not one card that wears its material")
    fx.save(made)


def build() -> None:
    look = fx.there(fx.MATERIALS, f"M_FX_{FLAME}") or flame()
    if fx.there(fx.MATERIALS, f"M_FX_{SOOT}") is None:
        soot()
    if fx.there(MESHES, f"SM_FX_{FLAME}") is None:
        card(look)
    unreal.log(f"Built the burning floor: SM_FX_{FLAME} with M_FX_{FLAME}, and M_FX_{SOOT}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the burning floor raised {type(error).__name__}: {error}")
        sys.exit(1)
