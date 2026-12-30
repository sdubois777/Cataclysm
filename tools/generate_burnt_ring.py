"""Make the burnt strip round Conflagration and Living Pyre: ONE flat ring, as wide as strip and soot, with ONE material on it.

    python tools/run_editor_python.py --allow-rendering tools/generate_burnt_ring.py

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. IT BUILDS WHAT HAS NO FILE and leaves the rest: to
build one again, remove `M_FX_BurntRing` or `SM_FX_BurntRing` first. Its picture is `T_FX_BurntRing` (`tools/generate_effect_textures.py`).

WHY A MODEL AND NOT A SPRITE: two sprites of 10 x 10 m over each other were some two hundred square metres of see-through surface for a strip of a few. This
is 25 square metres, once. `CataclysmBurntRing.cpp` shows it, and it is told when it began and when it ends as every look made of models is
(`CataclysmModelLook.h`). WHERE AND WHEN IT GLOWS is worked out here from `tools/burnt_places.py`, as for the flames that stand there.
"""
from __future__ import annotations

import math
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import burnt_places  # noqa: E402 -- it lies beside this script
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import MESHES, NEVER, ONE, THREE, code, fire  # noqa: E402

NAME = "BurntRing"
SIDES = 128
#: As `CataclysmBurntRing.cpp` holds it: the light dies first, then the ground is whole again.
CLOSING = 0.9

#: `Told` is how many glows begin in a second and on how many of the youngest something burns.
LOOK = f"""
float t = max(Now - BornAt, 0), Left = ClosesAt + {CLOSING} - Now;
// THE NEAREST OF THE SIXTEEN PLACES. They do not lie at equal distances, so the neighbours are asked too.
float Turned = UV.x * 6.2831853, About = floor(Turned / 0.392699 + 0.5), Place = 0, Far = 10;
for (int i = -1; i <= 1; ++i)
{{
    float One = fmod(About + i + {burnt_places.PLACES}.0, {burnt_places.PLACES}.0);
    float Off = abs(Turned - (0.392699 * One + 0.096 * sin(2.7 * One + 1.0)));
    Off = min(Off, 6.2831853 - Off);
    if (Off < Far) {{ Far = Off; Place = One; }}
}}
// THE YOUNGEST GLOW THAT BEGAN HERE. Every {burnt_places.PLACES}th comes back to a place, so an older one is long dead.
float Youngest = floor(t * Told.x) - 1, Number = Youngest - fmod(Youngest - Place * {pow(burnt_places.NEXT, -1, burnt_places.PLACES)}.0 + 1600.0, {burnt_places.PLACES}.0);
float Age = t - (Number + 1) / Told.x, Lasts = 0.2 + Told.y / Told.x + {burnt_places.LONGER} * frac((Number + 1600.0) * 0.618034);
float Burns = saturate(Age * 1.6) * saturate((Lasts - Age) * 0.8) * saturate((Left - 0.45) * 2.5);
float4 Of = Strip.SampleBias(StripSampler, UV, -0.7);
float Drift = Noise.SampleLevel(NoiseSampler, float2(UV.x * 16.0, UV.y * 0.7 + Now * 0.06), 0).r, Grain = Noise.Sample(NoiseSampler, float2(UV.x * 24.0, UV.y)).r;
// A DYING ONE SHRINKS toward the middle of its place, where the picture is brightest.
float Hot = saturate(Of.g - 0.75 * (1 - Burns)) * Burns * saturate(0.35 + 1.1 * Drift);
float Lies = saturate(t * 7.0) * saturate((Left / 0.6 - Grain) * 3.0 + 1.0) * saturate(Left * 6.0);
Cover = saturate(Of.r) * Lies * (1 - See);
return float3(0.012, 0.010, 0.009) + lerp(Fire * float3(0.6, 0.45, 0.45), Fire * 1.8, Hot) * Hot * (0.55 + 0.6 * Drift);
"""


def material():
    made = fx.create(f"M_FX_{NAME}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    # TWO-SIDED so that nobody has to know which way round the engine takes its corners.
    for key, value in {"used_with_instanced_static_meshes": True, "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT,
                       "shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "two_sided": True}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)
    pictures = {name: unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") or fx.stop(f"{name} is not there") for name in ("T_FX_BurntRing", "T_FX_Noise")}

    def picture(name: str):
        return g.node(unreal.MaterialExpressionTextureObject, texture=pictures[name], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)

    # THE SEVEN NUMBERS OF A PIECE (`ACataclysmModelLook::NumbersEach`): the fourth and the sixth are this look's own, the seventh how far it is dissolved.
    shape = g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=3, const_default_value=unreal.LinearColor(1.15, 0.0, 4.0, 0.0))
    told = g.node(unreal.MaterialExpressionComponentMask, r=True, g=False, b=True, a=False)
    g.wire(shape, told, "")
    look = code(g, LOOK, {
        "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Now": g.node(unreal.MaterialExpressionTime),
        "BornAt": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="BornAt", default_value=0.0),
        "ClosesAt": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="ClosesAt", default_value=NEVER),
        "Told": told, "See": g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=6, const_default_value=0.0),
        "Fire": fire(g), "Strip": picture("T_FX_BurntRing"), "Noise": picture("T_FX_Noise")}, THREE, (("Cover", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def ring(look) -> None:
    """Flat, its middle in the model's own, and once round it is once across the picture, from the X toward the Y."""
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(f"SM_FX_{NAME}", MESHES, unreal.StaticMesh, None) or fx.stop(f"no SM_FX_{NAME}")
    told = unreal.StaticMesh.create_static_mesh_description(made)
    group = told.create_polygon_group()
    # THE SLOT FIRST. A mesh made in code has none, `set_material` says nothing about it, and the game then draws nothing at all.
    told.set_polygon_group_material_slot_name(group, made.add_material(look))
    corners = {}
    for side in range(SIDES + 1):
        turned = side / SIDES * math.tau
        for edge, out in ((0.0, burnt_places.OUTER_CM), (1.0, burnt_places.INNER_CM)):
            point = told.create_vertex()
            told.set_vertex_position(point, unreal.Vector(out * math.cos(turned), out * math.sin(turned), 0.0))
            corners[side, edge] = (point, unreal.Vector2D(side / SIDES, edge))
    for side in range(SIDES):
        for face in (((side, 0.0), (side + 1, 0.0), (side + 1, 1.0)), ((side, 0.0), (side + 1, 1.0), (side, 1.0))):
            built = []
            for corner in face:
                point, on = corners[corner]
                one = told.create_vertex_instance(point)
                told.set_vertex_instance_uv(one, on, 0)
                built.append(one)
            told.create_triangle(group, built)
    made.build_from_static_mesh_descriptions([told], False, False)
    if [one.get_editor_property("material_interface") for one in made.static_materials] != [look]:
        fx.stop(f"SM_FX_{NAME} does not wear its material")
    if made.get_num_triangles(0) != 2 * SIDES:
        fx.stop(f"SM_FX_{NAME}: {made.get_num_triangles(0)} faces instead of {2 * SIDES}")
    fx.save(made)


def build() -> None:
    look = fx.there(fx.MATERIALS, f"M_FX_{NAME}") or material()
    if fx.there(MESHES, f"SM_FX_{NAME}") is None:
        ring(look)
    unreal.log(f"Built the burnt ring: SM_FX_{NAME} with M_FX_{NAME}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the burnt ring raised {type(error).__name__}: {error}")
        sys.exit(1)
