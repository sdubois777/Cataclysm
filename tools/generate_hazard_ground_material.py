"""Build the material ground that can hurt the player is drawn with.

    python tools/run_editor_python.py --allow-rendering tools/generate_hazard_ground_material.py

**It builds from nothing and refuses to run over an existing asset.** Remove
`game/Content/Effects/M_HazardGround.uasset` first. `generate_telegraph_material.py`
records why. `run_editor_python.ALLOW_RENDERING` says why it needs a renderer.

WHY IT EXISTS. The owner played the build in which ground that can hurt the player was marked with the telegraph's flat fill
and said, on 2026-12-12: ".... well it looks awful. They're just blue circles on the ground, no effects or anything."

WHAT IT SHOWS SINCE 2026-12-23: SCORCHED, CRACKED GROUND, with the damage type's colour moving slowly deep in the cracks. The
coordinating session's ruling; until then two copies of a bought pack's flames slid over each other. The cracks are our own picture
`T_Ground_Rock`, which the Warhammer's lava wears (`generate_ground_looks.py`), and what moves in them is `T_FX_Noise`.

WHY THERE IS NO RING. The first build had a thin bright ring at the edge. The owner played it and said, on 2026-12-12: "These look a
little better, but I think we can get rid of the rings on the outside and make them a bit easier to see". So the scorched ground holds
to within a tenth of the edge, and the cracks run up to it.

READABLE ON EVERY FLOOR: the crust darkens a light floor, the cracks shine on a dark one. Unlit, and the cracks above one, for the
reason `generate_telegraph_material.py` gives: brightness that comes from the material does not depend on the room's lighting.

EVERY VALUE IS A PARAMETER, and `ACataclysmTelegraphMarker` sets every one of them on its own dynamic instance, so the defaults here are
only what the asset looks like opened on its own. They are kept equal to the game's (a test checks).

  Colour       vector   the damage type's primary colour
  Saturation   scalar   how far the colour is pushed away from its own grey; 1 leaves it as it is
  Intensity    scalar   how far above one the cracks shine where they are hottest
  DimIntensity scalar   how brightly the crust takes the colour; below one, so it darkens a light floor
  Opacity      scalar   how much of the floor the crust hides
  Floor        scalar   the least a crack ever shines, as a fraction of its brightest, so none goes out
  Gain         scalar   how hard the two sliding noises' product is pushed toward full heat
  PanSpeed     scalar   how fast the heat wanders, in the picture's widths a second
  TileCm       scalar   how many centimetres of floor the picture covers, from WORLD position, so a lane does not stretch it
  EdgeScale    vector   one over the distance from the mesh's middle to its edge on each axis, or zero on an axis without an edge
  FadeStart    scalar   how far out, as a fraction of the way to the edge, it starts to fade
  Pattern      texture  T_Ground_Rock: R how high a plate stands, G the cracks between, B its rough surface
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402 -- it lies beside this file, and the editor does not look there
from generate_ground_looks import ONE, THREE, code  # noqa: E402

#: Where the material lands. `/Game/` is `game/Content/`.
PACKAGE_PATH = "/Game/Effects"
ASSET_NAME = "M_HazardGround"

#: The cracks, and what moves in them.
PATTERN_TEXTURE_PATH = "/Game/Effects/Textures/T_Ground_Rock"
NOISE_TEXTURE_PATH = "/Game/Effects/Textures/T_FX_Noise"

#: The names `ACataclysmTelegraphMarker` sets. A name that differs leaves that
#: value at the default below on every hazard in the game.
COLOUR_PARAMETER_NAME = "Colour"
SATURATION_PARAMETER_NAME = "Saturation"
INTENSITY_PARAMETER_NAME = "Intensity"
DIM_INTENSITY_PARAMETER_NAME = "DimIntensity"
OPACITY_PARAMETER_NAME = "Opacity"
FLOOR_PARAMETER_NAME = "Floor"
GAIN_PARAMETER_NAME = "Gain"
PAN_SPEED_PARAMETER_NAME = "PanSpeed"
TILE_PARAMETER_NAME = "TileCm"
EDGE_SCALE_PARAMETER_NAME = "EdgeScale"
FADE_START_PARAMETER_NAME = "FadeStart"
PATTERN_PARAMETER_NAME = "Pattern"

#: The defaults, equal to the game's `ACataclysmTelegraphMarker::Hazard*`
#: constants. The reasons for each are written there, in one place.
DEFAULT_COLOUR = (0.274677, 0.686685, 0.838799)  # Death's primary, the first type the owner saw
DEFAULT_SATURATION = 1.5
DEFAULT_INTENSITY = 4.0
DEFAULT_DIM_INTENSITY = 0.3
DEFAULT_OPACITY = 0.75
DEFAULT_FLOOR = 0.4
DEFAULT_GAIN = 3.0
DEFAULT_PAN_SPEED = 0.08
DEFAULT_TILE_CM = 200.0
DEFAULT_FADE_START = 0.9

#: A circle of the engine's basic cylinder: 50 units from the middle to the rim
#: on both flat axes, and no edge on the vertical one.
DEFAULT_EDGE_SCALE = (1.0 / 50.0, 1.0 / 50.0, 0.0)

#: The directions the two copies of the noise slide in. Different ones, so that the heat wanders and is not one sheet that slides.
PAN_A = (0.5, 0.3)
PAN_B = (-0.35, 0.22)

LOOK = """
// THE CRACKS: the picture's own, and between them finer ones.
float Vein = saturate(smoothstep(0.08, 0.6, A.g) + 0.3 * smoothstep(0.35, 0.9, B.g));
// THE COLOUR WANDERS in them, and none goes out.
float Lot = lerp(Floor, 1, smoothstep(0.25, 0.85, saturate(NoiseA * NoiseB * Gain)));
float Heat = Vein * Lot;
float3 Deep = max(lerp(dot(Colour, 1.0 / 3.0).xxx, Colour, Saturation), 0);
// THE CRUST is nearly black and rough. A breath of the colour lies only close round a hot crack: spread wider it made a flat coloured disc,
// and Demonic's looked like the red warning (2026-12-24).
float Rough = 0.35 + 0.78 * A.b * (0.55 + 0.45 * B.b);
float Round = smoothstep(0.3, 0.9, Soft.g);
Seen = saturate(max(Opacity * lerp(1.15, 1.3, Rough), Heat * 1.4)) * (1 - saturate((Where - FadeStart) / max(1 - FadeStart, 0.0001)));
return Deep * (DimIntensity * (0.01 + 0.04 * Rough * (0.3 + A.r) + 0.25 * Round * Lot * Lot) + Intensity * Heat * Heat);
"""


def build() -> None:
    material = fx.create(ASSET_NAME, PACKAGE_PATH, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx.set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # NOT FOGGED, for the reason `generate_telegraph_material.py` gives: Necrotic Ground's fog must not hide ground that
    # can hurt the player. Issue #3251.
    fx.set_and_check(material, "use_translucency_vertex_fog", False)
    pattern, noise = (unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")
                      for path in (PATTERN_TEXTURE_PATH, NOISE_TEXTURE_PATH))
    g = fx.Graph(material)

    def scalar(name: str, default: float):
        return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=default)

    def vector(name: str, default):
        made = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*default, 1.0))
        return flat(made, "rgb")

    def flat(source, channels: str):
        made = g.node(unreal.MaterialExpressionComponentMask, **{one: one in channels for one in "rgba"})
        g.wire(source, made, "")
        return made

    # IN NODES AND NOT IN THE WORDS ABOVE: a place in the world is a number of two parts, which only the nodes can divide.
    across = g.over(flat(g.node(unreal.MaterialExpressionWorldPosition), "rg"), scalar(TILE_PARAMETER_NAME, DEFAULT_TILE_CM))
    gone = g.times(g.node(unreal.MaterialExpressionTime), scalar(PAN_SPEED_PARAMETER_NAME, DEFAULT_PAN_SPEED))

    def cracks(where, **more):
        # ONE PARAMETER NAME ON ALL SAMPLES, so that whoever sets the picture sets it once.
        made = g.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=PATTERN_PARAMETER_NAME, texture=pattern,
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, **more)
        g.wire(where, made, "UVs")
        return made

    def sliding(times: float, way: tuple[float, float], aside: float):
        made = g.node(unreal.MaterialExpressionTextureSample, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        g.wire(g.add(g.add(g.times(across, times), aside), g.pair(g.times(gone, way[0]), g.times(gone, way[1]))), made, "UVs")
        return (made, "R")

    here = g.times(g.node(unreal.MaterialExpressionLocalPosition), vector(EDGE_SCALE_PARAMETER_NAME, DEFAULT_EDGE_SCALE))
    out = g.node(unreal.MaterialExpressionLength)
    g.wire(here, out, "")
    look = code(g, LOOK, {
        "A": cracks(across), "B": cracks(g.add(g.times(across, 1.9), 0.37)),
        # THE SAME PICTURE SMALL AND SOFT: what the cracks shine on.
        "Soft": cracks(across, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=3),
        "NoiseA": sliding(0.45, PAN_A, 0.0), "NoiseB": sliding(0.77, PAN_B, 0.4), "Where": out, "Colour": vector(COLOUR_PARAMETER_NAME, DEFAULT_COLOUR),
        "Saturation": scalar(SATURATION_PARAMETER_NAME, DEFAULT_SATURATION), "Intensity": scalar(INTENSITY_PARAMETER_NAME, DEFAULT_INTENSITY),
        "DimIntensity": scalar(DIM_INTENSITY_PARAMETER_NAME, DEFAULT_DIM_INTENSITY), "Opacity": scalar(OPACITY_PARAMETER_NAME, DEFAULT_OPACITY),
        "Floor": scalar(FLOOR_PARAMETER_NAME, DEFAULT_FLOOR), "Gain": scalar(GAIN_PARAMETER_NAME, DEFAULT_GAIN),
        "FadeStart": scalar(FADE_START_PARAMETER_NAME, DEFAULT_FADE_START)}, THREE, (("Seen", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Seen"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(material)
    fx.save(material)
    unreal.log(f"Built {PACKAGE_PATH}/{ASSET_NAME}: unlit, translucent, the cracks of {PATTERN_TEXTURE_PATH}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building {ASSET_NAME} raised: {error}")
        sys.exit(1)
