"""Build the material ground that can hurt the player is drawn with.

    python tools/run_editor_python.py --allow-rendering tools/generate_hazard_ground_material.py

**It builds what has no file and leaves the rest.** Remove
`game/Content/Effects/M_HazardGround.uasset` or `M_HazardFloor.uasset` first to build it again. `generate_telegraph_material.py`
records why. `run_editor_python.ALLOW_RENDERING` says why it needs a renderer.

WHY IT EXISTS. The owner played the build in which ground that can hurt the player was marked with the telegraph's flat fill
and said, on 2026-12-12: ".... well it looks awful. They're just blue circles on the ground, no effects or anything."

WHAT IT SHOWS SINCE 2026-12-24: THE STONE ITSELF, burnt, frozen or rotten and broken into pieces of different height, with the damage type's
colour only deep in the cracks. The coordinating session's ruling, after a first build in which it was a flat film of colour; before that two
copies of a bought pack's flames slid over each other. The pieces are our own picture `T_Ground_Rock`, which the Warhammer's lava wears
(`generate_ground_looks.py`), and what moves in the cracks is `T_FX_Noise`.

WHY THERE IS NO RING. The first build had a thin bright ring at the edge. The owner played it and said, on 2026-12-12: "These look a
little better, but I think we can get rid of the rings on the outside and make them a bit easier to see". So the stone is whole up to its
edge, which is broken off unevenly, by 28 cm at the most and never outside the true edge, and a crack closes it all round. That crack is dark
and glows in about a third of its length only: in the pictures of 2026-12-24 a glow all the way round was a ring again.

READABLE ON EVERY FLOOR: the dark stone shows on a light floor and the cracks shine on a dark one. All of it is light of its own, for the
reason `generate_telegraph_material.py` gives: brightness that comes from the material does not depend on the room's lighting.

SINCE 2026-12-25 IT LIES ON THE FLOOR as a decal, `M_HazardFloor`, under everything a skill draws. Necrotic Ground's fog would hide a decal, so a floor in
that fog keeps the mesh, `M_HazardGround`. And DEMONIC'S GROUND IS NOT DRAWN WITH IT: `generate_burning_floor.py`.

EVERY VALUE IS A PARAMETER, and `ACataclysmTelegraphMarker` sets every one of them on its own dynamic instance, so the defaults here are
only what the asset looks like opened on its own. They are kept equal to the game's (a test checks).

  Colour       vector   the damage type's primary colour
  Saturation   scalar   how far the colour is pushed away from its own grey; 1 leaves it as it is
  Intensity    scalar   how far above one the cracks shine where they are hottest
  DimIntensity scalar   how brightly the broken stone is drawn; below one, so it darkens a light floor
  Opacity      scalar   how much of the floor it hides
  Floor        scalar   how brightly the two thirds of the cracks shine that are not hot, as a fraction of the brightest, before it is squared
  Gain         scalar   how hard the two sliding noises' product is pushed toward full heat
  PanSpeed     scalar   how fast the heat wanders, in the picture's widths a second
  TileCm       scalar   how many centimetres of floor the picture covers, from WORLD position, so a lane does not stretch it
  EdgeScale    vector   one over the distance from the mesh's middle to its edge on each axis, or zero on an axis without an edge
  UnevenCm     scalar   how far inside the true edge the stone can be broken off, in cm
  HalfWedge    scalar   how far a wedge opens to either side, in radians; nought cuts nothing out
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
#: THE SAME LOOK LAID ON THE FLOOR, and what the game draws it with. The one above is a mesh over the floor, for a floor in Necrotic Ground's fog alone.
ON_THE_FLOOR_NAME = "M_HazardFloor"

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
UNEVEN_PARAMETER_NAME = "UnevenCm"
HALF_WEDGE_PARAMETER_NAME = "HalfWedge"
STRAIGHT_PARAMETER_NAME = "Straight"
PATTERN_PARAMETER_NAME = "Pattern"

#: The defaults, equal to the game's `ACataclysmTelegraphMarker::Hazard*`
#: constants. The reasons for each are written there, in one place.
DEFAULT_COLOUR = (0.274677, 0.686685, 0.838799)  # Death's primary, the first type the owner saw
DEFAULT_SATURATION = 1.5
DEFAULT_INTENSITY = 1.3
DEFAULT_DIM_INTENSITY = 0.3
DEFAULT_OPACITY = 0.96
DEFAULT_FLOOR = 0.45
DEFAULT_GAIN = 3.0
DEFAULT_PAN_SPEED = 0.08
DEFAULT_TILE_CM = 200.0
DEFAULT_UNEVEN_CM = 28.0

#: A circle of the engine's basic cylinder: 50 units from the middle to the rim
#: on both flat axes, and no edge on the vertical one.
DEFAULT_EDGE_SCALE = (1.0 / 50.0, 1.0 / 50.0, 0.0)

#: The directions the two copies of the noise slide in. Different ones, so that the heat wanders and is not one sheet that slides.
PAN_A = (0.5, 0.3)
PAN_B = (-0.35, 0.22)
#: Two and a half centimetres toward where the dungeons' sunlight comes from (`dungeon_light.py`, `SUN_YAW`), in the picture's widths.
TOWARD_THE_SUN = (0.011, -0.007)

LOOK = """
// HOW FAR INSIDE THE EDGE, in cm. `Where` is 0 in the middle and 1 at the edge; how fast it grows over the floor says how large the ground is.
float2 AcrossX = ddx(Across) * TileCm, AcrossY = ddy(Across) * TileCm;
float Turned = AcrossX.x * AcrossY.y - AcrossX.y * AcrossY.x;
float2 Grows = float2(ddx(Where) * AcrossY.y - ddy(Where) * AcrossX.y, ddy(Where) * AcrossX.x - ddx(Where) * AcrossY.x) / (abs(Turned) < 1e-9 ? 1e-9 : Turned);
float ReachCm = 1 / max(length(Grows), 1e-5);
// THE EDGE IS BROKEN OFF piece by piece, a low piece further in than a high one.
float Torn = min(UnevenCm, 0.2 * ReachCm) * saturate(0.9 - 0.75 * A.r + 0.5 * (Edge - 0.5));
float In = (1 - Where) * ReachCm - Torn;
// THE FIRE WANDERS in the cracks: about a third of them shine, the others are dark in the same colour.
float Fire = smoothstep(1.25, 1.65, NoiseA * NoiseB * Gain);
// SOME CRACKS RUN OUT: where the still noise is low only the middle of a wide one is left, and further on nothing.
float Vein = smoothstep(0.25, 0.8, A.g - 0.6 * (1 - smoothstep(0.46, 0.58, Still)));
// ONE MORE CRACK FOLLOWS THE EDGE, seven centimetres inside it, and closes the ground all round. IT IS DARK, and glows deep down in about a
// third of its length, 2 to 5 cm wide. How fast `In` grows over the floor makes centimetres of it: beside a high piece it jumps.
float2 Climbs = float2(ddx(In) * AcrossY.y - ddy(In) * AcrossX.y, ddy(In) * AcrossX.x - ddx(In) * AcrossY.x) / (abs(Turned) < 1e-9 ? 1e-9 : Turned);
float Beside = abs(In - 7) / clamp(length(Climbs), 0.4, 3);
float Rim = exp(-Beside * Beside / 2.6) * smoothstep(0.66, 0.76, Still);
float Wall = max(smoothstep(0.0, 0.3, A.g), exp(-Beside * Beside / 12));
float Heat = max(Vein * Fire, 0.75 * Rim);
// EACH PIECE STANDS AT A HEIGHT OF ITS OWN: the side toward the dungeon's sun is light, the one behind a higher piece dark, and the walls
// of a crack darker still.
float Lit = saturate(0.45 + (A.r - Toward.r) * 5);
float Rough = 0.3 + A.b * (0.45 + 0.55 * B.b);
float Stone = lerp(0.45, 1.35, A.r) * (0.3 + 1.4 * Lit) * Rough * (1 - 0.8 * Wall) * (1 + 0.9 * (1 - smoothstep(0, 4, In)));
float Grey = dot(Colour, 1.0 / 3.0);
// THE SATURATED COLOUR ALONE MADE DEMONIC'S RED LIKE A WARNING: half of it is the paler one that a hotter fire has, which is orange.
float3 Pure = max(lerp(Grey.xxx, Colour, Saturation), 0);
float3 Hot = lerp(Pure, sqrt(Colour), 0.55);
Seen = saturate(max(Opacity, Heat)) * smoothstep(0, 1.5, In);
return lerp(Grey.xxx, Colour, 0.3) * (DimIntensity * 0.32 * Stone) + Hot * (Intensity * Heat * Heat) + Pure * (0.5 * Intensity * Floor * Floor * Vein * (1 - Fire));
"""


#: A picture on the floor is a square, and a wedge is cut out of it.
CUT = "Seen *= HalfWedge > 0 ? step(length(Local), 50) * step(abs(atan2(Local.y, Local.x)), HalfWedge) : 1;\nreturn "


def build(on_the_floor: bool) -> None:
    name = ON_THE_FLOOR_NAME if on_the_floor else ASSET_NAME
    material = fx.create(name, PACKAGE_PATH, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    if on_the_floor:
        # ON THE FLOOR AND NOT OVER IT, since 2026-12-25: a see-through mesh is drawn after every decal, so it hid what a skill had opened in the floor.
        fx.set_and_check(material, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    else:
        fx.set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        # NOT FOGGED, for the reason `generate_telegraph_material.py` gives: Necrotic Ground's fog must not hide ground that
        # can hurt the player. Issue #3251. (That fog has been the game's own sheets since 2026-12-30, and lies under this anyway.)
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

    edge_scale = vector(EDGE_SCALE_PARAMETER_NAME, DEFAULT_EDGE_SCALE)
    if on_the_floor:
        # THE PICTURE IS 100 UNITS WIDE AND ITS MIDDLE IS NOUGHT, as the engine's basic shapes are.
        local = g.times(g.add(g.node(unreal.MaterialExpressionTextureCoordinate), -0.5), 100.0)
        # A LANE'S ENDS ARE ROUND: `Straight` of its half length lies between them, and only what is past that counts along it.
        past = g.node(unreal.MaterialExpressionMax)
        sides = g.node(unreal.MaterialExpressionAbs)
        g.wire(local, sides, "")
        g.wire(g.add(sides, g.times(g.pair(scalar(STRAIGHT_PARAMETER_NAME, 0.0), 0.0), -1.0)), past, "A")
        g.wire(g.pair(0.0, 0.0), past, "B")
        here = g.times(past, flat(edge_scale, "rg"))
    else:
        here = g.times(g.node(unreal.MaterialExpressionLocalPosition), edge_scale)
    out = g.node(unreal.MaterialExpressionLength)
    g.wire(here, out, "")
    look = code(g, CUT.join(LOOK.rsplit("return ", 1)) if on_the_floor else LOOK, {
        "A": cracks(across), "B": cracks(g.add(g.times(across, 1.9), 0.37)),
        "Toward": cracks(g.add(across, g.pair(*TOWARD_THE_SUN))), "Across": across, "TileCm": scalar(TILE_PARAMETER_NAME, DEFAULT_TILE_CM),
        "Edge": sliding(1.3, (0.0, 0.0), 0.0), "Still": sliding(1.1, (0.0, 0.0), 0.2),
        "NoiseA": sliding(0.45, PAN_A, 0.0), "NoiseB": sliding(0.77, PAN_B, 0.4), "Where": out, "Colour": vector(COLOUR_PARAMETER_NAME, DEFAULT_COLOUR),
        "Saturation": scalar(SATURATION_PARAMETER_NAME, DEFAULT_SATURATION), "Intensity": scalar(INTENSITY_PARAMETER_NAME, DEFAULT_INTENSITY),
        "DimIntensity": scalar(DIM_INTENSITY_PARAMETER_NAME, DEFAULT_DIM_INTENSITY), "Opacity": scalar(OPACITY_PARAMETER_NAME, DEFAULT_OPACITY),
        "Floor": scalar(FLOOR_PARAMETER_NAME, DEFAULT_FLOOR), "Gain": scalar(GAIN_PARAMETER_NAME, DEFAULT_GAIN),
        "UnevenCm": scalar(UNEVEN_PARAMETER_NAME, DEFAULT_UNEVEN_CM)}
        | ({"Local": local, "HalfWedge": scalar(HALF_WEDGE_PARAMETER_NAME, 0.0)} if on_the_floor else {}), THREE, (("Seen", ONE),))
    g.out((look, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((look, "Seen"), unreal.MaterialProperty.MP_OPACITY)
    if on_the_floor:
        # BLACK UNDER ITS OWN LIGHT, so that it looks the same in every room.
        g.out(g.triple(0.0, 0.0, 0.0), unreal.MaterialProperty.MP_BASE_COLOR)
        g.out(g.number(0.0), unreal.MaterialProperty.MP_SPECULAR)
        g.out(g.number(1.0), unreal.MaterialProperty.MP_ROUGHNESS)
    fx.LIBRARY.recompile_material(material)
    fx.save(material)
    unreal.log(f"Built {PACKAGE_PATH}/{name}: {'on the floor' if on_the_floor else 'over it'}, the cracks of {PATTERN_TEXTURE_PATH}.")


if __name__ == "__main__":
    try:
        for each, lies in ((ASSET_NAME, False), (ON_THE_FLOOR_NAME, True)):
            if not unreal.EditorAssetLibrary.does_asset_exist(f"{PACKAGE_PATH}/{each}"):
                build(lies)
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building {ASSET_NAME} raised: {error}")
        sys.exit(1)
