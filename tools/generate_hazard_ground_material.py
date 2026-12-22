"""Build the material ground that can hurt the player is drawn with.

    python tools/run_editor_python.py --allow-rendering tools/generate_hazard_ground_material.py

**`--allow-rendering` is required from Unreal 5.9.** It gives the editor a renderer, without which 5.9's
`recompile_material` refuses to compile a material in a commandlet. See `run_editor_python.ALLOW_RENDERING`.

**It builds from nothing and refuses to run over an existing asset.** Remove
`game/Content/Effects/M_HazardGround.uasset` first. `generate_telegraph_material.py`
records why: deleting the asset from inside the editor reports success and
leaves the file, and emptying the graph in place crashes the editor.

**It needs the pattern texture in this checkout.** `T_TiledFire` belongs to the
RPGEnvironmentVFX pack, which is gitignored and exists only in the main checkout.
In a worktree, copy the one file across before running this:

    mkdir -p game/Content/RPGEnvironmentVFX/Essentials/Textures
    cp /c/Projects/Cataclysm/game/Content/RPGEnvironmentVFX/Essentials/Textures/T_TiledFire.uasset \
       game/Content/RPGEnvironmentVFX/Essentials/Textures/

The material then refers to the texture by path. A checkout without the pack
loads the material with that reference missing, as `NS_Impact_Ground` already
loads with its Vefects mesh missing; the main checkout, which packages the game,
has it, and the cook follows the reference.

This runs inside the editor's interpreter, not the system Python. See
`tools/run_editor_python.py`.

WHY IT EXISTS. The owner played the build in which ground that can hurt the
player was marked with the telegraph's flat fill and said, on 2026-12-12:
".... well it looks awful. They're just blue circles on the ground, no effects or
anything." The coordinating session ruled the replacement the same day: a
generated animated material on the marker's existing disc and lane meshes, with
a scrolling pattern faded toward the edge; one pattern for every type in this
first slice. The genre research behind it is in docs/DECISIONS.md under that
date.

WHY THERE IS NO RING. The first build of this material had a thin bright ring
at the edge, with the telegraph's dark outline band outside it. The owner played
it and said, on 2026-12-12: "These look a little better, but I think we can get
rid of the rings on the outside and make them a bit easier to see". So the ring
is gone, the pattern holds near full strength to within a tenth of the edge so
the boundary still reads, and the pattern is stronger.

WHY THE COLOUR DARKENS WHERE THE PATTERN IS DIM. In the owner's screenshot the
pale blue pattern was faint on the light grey graveyard floor and strong on a
darker band of floor. A bright pale colour drawn over a light floor is close to
the floor. So the dim parts of the pattern are drawn in a dark, more saturated
copy of the colour, which darkens a light floor, and only the bright streaks are
driven above one, which stands out on a dark floor.

WHY UNLIT, AND WHY EMISSIVE ABOVE ONE. Unlit for the reason
`generate_telegraph_material.py` gives: brightness that comes from the material
is a fact about the game rather than about the room's lighting. Above one
because the first floor the owner looks at is the graveyard's, which is dark,
and the ruling was "readable rather than subtle".

WHAT IT MAKES. One material. Every value below is a parameter, and
`ACataclysmTelegraphMarker` sets every one of them on its own dynamic instance,
so the defaults here are only what the asset looks like opened on its own. They
are kept equal to the game's (a test checks), so the two never disagree about
what the look is.

  Colour       vector   the damage type's primary colour
  Saturation   scalar   how far the colour is pushed away from its own grey; 1
                        leaves it as it is, above 1 makes it more saturated
  Intensity    scalar   how far above one the emissive colour is driven where
                        the pattern is brightest
  DimIntensity scalar   the emissive colour's brightness where the pattern is
                        dimmest; below one, so it darkens a light floor
  Opacity      scalar   the pattern's opacity at its brightest
  Floor        scalar   the least the pattern ever shows, as a fraction of its
                        brightest, so the whole area is tinted even where the
                        texture is dark
  Gain         scalar   how hard the two scrolling copies' product is pushed
                        toward full brightness
  PanSpeed     scalar   texture tiles per second the pattern scrolls
  TileCm       scalar   how many centimetres of floor one texture tile covers,
                        taken from WORLD position so a lane does not stretch it
  EdgeScale    vector   one over the distance from the mesh's middle to its edge
                        on each axis, or zero on an axis that has no edge to
                        fade toward; the same idea as the telegraph's SweepScale
  FadeStart    scalar   how far out, as a fraction of the way to the edge, the
                        pattern starts to fade
  Pattern      texture  T_TiledFire

Per pixel:

    Where   = length(LocalPosition * EdgeScale)              0 middle, 1 edge
    Churn   = saturate(grey(Pattern(A)) * grey(Pattern(B)) * Gain)
              A and B scroll in two different directions at PanSpeed
    Shade   = lerp(Floor, 1, Churn)
    Fade    = 1 - saturate((Where - FadeStart) / (1 - FadeStart))
    Deep    = max(lerp(grey(Colour), Colour, Saturation), 0)
    Emissive= Deep * lerp(DimIntensity, Intensity, Churn) * Fade
    Opacity = saturate(Opacity * Shade * Fade)

`lerp` with an alpha above one carries on past its second value, which is what
pushes the colour away from its grey. `max(..., 0)` stops a channel the colour
barely has from going below nought.
"""

from __future__ import annotations

import sys

import unreal

#: Where the material lands. `/Game/` is `game/Content/`.
PACKAGE_PATH = "/Game/Effects"
ASSET_NAME = "M_HazardGround"
ASSET_PATH = f"{PACKAGE_PATH}/{ASSET_NAME}"

#: The pattern. Slice 1 uses one for every damage type; a pattern per type is
#: slice 2, after the owner has seen this one.
PATTERN_TEXTURE_PATH = "/Game/RPGEnvironmentVFX/Essentials/Textures/T_TiledFire"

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
DEFAULT_COLOUR = (0.274677, 0.686685, 0.838799)  # Death's primary, the first type the owner sees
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

#: The directions the two copies of the pattern scroll in, in tiles per tile of
#: PanSpeed. Different directions and different lengths, so the two never line up
#: and the product churns rather than sliding as one sheet.
PAN_A = (1.0, 0.6)
PAN_B = (-0.7, 0.45)

#: The second copy is sampled at a different size so its features do not sit on
#: the first copy's.
SECOND_COPY_SCALE = 0.73

#: Floors a divisor, so a FadeStart of 1 does not divide by nought.
SMALLEST_DIVISOR = 0.0001


def add(material, kind, x: int, y: int):
    """One expression node, positioned so the built graph can be read."""
    node = unreal.MaterialEditingLibrary.create_material_expression(material, kind, x, y)
    if node is None:
        unreal.log_error(f"Could not create a {kind} node.")
        raise SystemExit(1)
    return node


def wire(source, target, to_input: str = "", from_output: str = "") -> None:
    """Connect one expression's output to another's input, or stop.

    `connect_material_expressions` returns False for a pin name it does not
    recognise rather than raising, so a mistyped name would leave the node
    unwired and the material would still compile. See the same function in
    tools/generate_telegraph_material.py.
    """
    if not unreal.MaterialEditingLibrary.connect_material_expressions(source, from_output, target, to_input):
        unreal.log_error(f"Could not connect to the {to_input or 'first'!r} input. The pin name is wrong.")
        raise SystemExit(1)


def set_and_check(node, name: str, value) -> None:
    """Set a property and read it back, because a setter that quietly ignores a value is the failure to fear.

    A FLOAT IS COMPARED WITHIN A MILLIONTH. The engine stores it as a 32-bit float, so 0.6 reads back as
    0.6000000238; an exact comparison stopped the first run of this script on 2026-12-12 with the value set
    correctly.
    """
    node.set_editor_property(name, value)
    read = node.get_editor_property(name)
    if isinstance(value, float):
        if abs(read - value) > 1e-6:
            unreal.log_error(f"{name} did not take the value {value!r}; it reads {read!r}.")
            raise SystemExit(1)
        return
    if read != value:
        unreal.log_error(f"{name} did not take the value {value!r}.")
        raise SystemExit(1)


def constant(material, value: float, x: int, y: int):
    node = add(material, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    return node


def scalar(material, name: str, default: float, x: int, y: int):
    node = add(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def vector(material, name: str, default, x: int, y: int):
    node = add(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", unreal.LinearColor(default[0], default[1], default[2], 1.0))
    return node


def mask(material, source, channels: str, x: int, y: int):
    """Some of a vector's channels. Unreal refuses arithmetic between vectors of different widths."""
    node = add(material, unreal.MaterialExpressionComponentMask, x, y)
    for channel in "rgba":
        node.set_editor_property(channel, channel in channels)
    wire(source, node)
    return node


def binary(material, kind, a, b, x: int, y: int):
    node = add(material, kind, x, y)
    wire(a, node, "A")
    wire(b, node, "B")
    return node


def unary(material, kind, source, x: int, y: int):
    node = add(material, kind, x, y)
    wire(source, node)
    return node


def sampler_type_for(texture):
    """The sampler type a texture needs, decided from its own settings.

    SET EXPLICITLY RATHER THAN LEFT TO THE EDITOR. A sampler type that does not
    match the texture is a material compile error, and whether setting the
    texture property from Python makes the editor choose it is not something
    this project has measured. This is the editor's own rule as recalled, not
    read from engine source (the installed engine ships no source for it), so
    the run's log line names the type chosen.
    """
    compression = texture.get_editor_property("compression_settings")
    srgb = texture.get_editor_property("srgb")
    kinds = unreal.TextureCompressionSettings
    samplers = unreal.MaterialSamplerType
    if compression == kinds.TC_NORMALMAP:
        return samplers.SAMPLERTYPE_NORMAL
    if compression == kinds.TC_MASKS:
        return samplers.SAMPLERTYPE_MASKS
    if compression == kinds.TC_ALPHA:
        return samplers.SAMPLERTYPE_ALPHA
    if compression in (kinds.TC_GRAYSCALE, kinds.TC_DISPLACEMENTMAP):
        return samplers.SAMPLERTYPE_GRAYSCALE if srgb else samplers.SAMPLERTYPE_LINEAR_GRAYSCALE
    return samplers.SAMPLERTYPE_COLOR if srgb else samplers.SAMPLERTYPE_LINEAR_COLOR


def build_churn(material, pattern_texture):
    """Returns (Churn, Shade): the scrolling pattern, 0 to 1 per pixel, and it lifted to at least Floor."""
    here = add(material, unreal.MaterialExpressionWorldPosition, -2200, -200)
    flat = mask(material, here, "rg", -2000, -200)
    tile = scalar(material, TILE_PARAMETER_NAME, DEFAULT_TILE_CM, -2200, -60)
    uv = binary(material, unreal.MaterialExpressionDivide, flat, tile, -1800, -160)

    now = add(material, unreal.MaterialExpressionTime, -2200, 60)
    speed = scalar(material, PAN_SPEED_PARAMETER_NAME, DEFAULT_PAN_SPEED, -2200, 160)
    travelled = binary(material, unreal.MaterialExpressionMultiply, now, speed, -1800, 100)

    weight = add(material, unreal.MaterialExpressionConstant3Vector, -1400, 320)
    weight.set_editor_property("constant", unreal.LinearColor(1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0, 1.0))

    copies = []
    for index, (direction, size) in enumerate(((PAN_A, 1.0), (PAN_B, SECOND_COPY_SCALE))):
        y = -260 + index * 260
        coordinate = uv
        if size != 1.0:
            coordinate = binary(material, unreal.MaterialExpressionMultiply, uv,
                                constant(material, size, -1800, y + 60), -1600, y)
        panner = add(material, unreal.MaterialExpressionPanner, -1400, y)
        set_and_check(panner, "speed_x", direction[0])
        set_and_check(panner, "speed_y", direction[1])
        wire(coordinate, panner, "Coordinate")
        wire(travelled, panner, "Time")

        sample = add(material, unreal.MaterialExpressionTextureSampleParameter2D, -1150, y)
        # ONE PARAMETER NAME ON BOTH SAMPLES, so the game sets the pattern once and both copies follow it.
        sample.set_editor_property("parameter_name", PATTERN_PARAMETER_NAME)
        sample.set_editor_property("texture", pattern_texture)
        set_and_check(sample, "sampler_type", sampler_type_for(pattern_texture))
        wire(panner, sample, "UVs")

        grey = binary(material, unreal.MaterialExpressionDotProduct,
                      mask(material, sample, "rgb", -900, y), weight, -700, y)
        copies.append(grey)

    gain = scalar(material, GAIN_PARAMETER_NAME, DEFAULT_GAIN, -700, 300)
    product = binary(material, unreal.MaterialExpressionMultiply, copies[0], copies[1], -500, -120)
    pushed = binary(material, unreal.MaterialExpressionMultiply, product, gain, -350, -60)
    churn = unary(material, unreal.MaterialExpressionSaturate, pushed, -200, -60)

    floor_value = scalar(material, FLOOR_PARAMETER_NAME, DEFAULT_FLOOR, -350, 80)
    shade = add(material, unreal.MaterialExpressionLinearInterpolate, -50, 0)
    wire(floor_value, shade, "A")
    wire(constant(material, 1.0, -200, 140), shade, "B")
    wire(churn, shade, "Alpha")
    return churn, shade


def build_fade(material):
    """The pattern's fade toward the edge: 1 inside FadeStart, falling to 0 at the edge."""
    here = add(material, unreal.MaterialExpressionLocalPosition, -2200, 600)
    scale = vector(material, EDGE_SCALE_PARAMETER_NAME, DEFAULT_EDGE_SCALE, -2200, 720)
    scaled = binary(material, unreal.MaterialExpressionMultiply, here, mask(material, scale, "rgb", -2000, 720),
                    -1800, 640)
    where = unary(material, unreal.MaterialExpressionLength, scaled, -1600, 640)

    # --- the fade --------------------------------------------------------------
    start = scalar(material, FADE_START_PARAMETER_NAME, DEFAULT_FADE_START, -1600, 780)
    past = binary(material, unreal.MaterialExpressionSubtract, where, start, -1350, 660)
    room = binary(material, unreal.MaterialExpressionSubtract, constant(material, 1.0, -1600, 900), start, -1350, 820)
    room_floored = binary(material, unreal.MaterialExpressionMax, room,
                          constant(material, SMALLEST_DIVISOR, -1350, 940), -1150, 820)
    fraction = binary(material, unreal.MaterialExpressionDivide, past, room_floored, -950, 700)
    faded = unary(material, unreal.MaterialExpressionSaturate, fraction, -800, 700)
    return unary(material, unreal.MaterialExpressionOneMinus, faded, -650, 700)


def build_deep_colour(material):
    """The colour pushed away from its own grey by Saturation, never below nought on a channel."""
    colour = vector(material, COLOUR_PARAMETER_NAME, DEFAULT_COLOUR, -400, -600)
    rgb = mask(material, colour, "rgb", -200, -600)
    weight = add(material, unreal.MaterialExpressionConstant3Vector, -200, -480)
    weight.set_editor_property("constant", unreal.LinearColor(1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0, 1.0))
    grey = binary(material, unreal.MaterialExpressionDotProduct, rgb, weight, 0, -520)
    saturation = scalar(material, SATURATION_PARAMETER_NAME, DEFAULT_SATURATION, 0, -400)
    pushed = add(material, unreal.MaterialExpressionLinearInterpolate, 200, -560)
    wire(grey, pushed, "A")
    wire(rgb, pushed, "B")
    wire(saturation, pushed, "Alpha")
    return binary(material, unreal.MaterialExpressionMax, pushed, constant(material, 0.0, 200, -420), 400, -520)


def build() -> None:
    if unreal.EditorAssetLibrary.does_asset_exist(ASSET_PATH):
        unreal.log_error(
            f"{ASSET_PATH} already exists. This script only builds from nothing. Remove the file and run it again:\n"
            f"    rm game/Content/Effects/{ASSET_NAME}.uasset\n"
            "See tools/generate_telegraph_material.py for why it does not delete or edit in place.")
        raise SystemExit(1)

    pattern_texture = unreal.EditorAssetLibrary.load_asset(PATTERN_TEXTURE_PATH)
    if pattern_texture is None:
        unreal.log_error(
            f"{PATTERN_TEXTURE_PATH} is not in this checkout. It belongs to a gitignored pack; copy the one file in "
            "from the main checkout as this script's docstring shows, then run it again.")
        raise SystemExit(1)

    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name=ASSET_NAME,
        package_path=PACKAGE_PATH,
        asset_class=unreal.Material,
        factory=unreal.MaterialFactoryNew(),
    )
    if material is None:
        unreal.log_error(f"Could not create {ASSET_PATH}.")
        raise SystemExit(1)

    set_and_check(material, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    set_and_check(material, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # NOT FOGGED, for the reason `generate_telegraph_material.py` gives: Necrotic Ground's fog must not hide ground that
    # can hurt the player. Issue #3251.
    set_and_check(material, "use_translucency_vertex_fog", False)

    churn, shade = build_churn(material, pattern_texture)
    fade = build_fade(material)
    deep = build_deep_colour(material)

    # Emissive = Deep * lerp(DimIntensity, Intensity, Churn) * Fade
    dim = scalar(material, DIM_INTENSITY_PARAMETER_NAME, DEFAULT_DIM_INTENSITY, 200, -250)
    intensity = scalar(material, INTENSITY_PARAMETER_NAME, DEFAULT_INTENSITY, 200, -150)
    brightness = add(material, unreal.MaterialExpressionLinearInterpolate, 400, -200)
    wire(dim, brightness, "A")
    wire(intensity, brightness, "B")
    wire(churn, brightness, "Alpha")
    lit = binary(material, unreal.MaterialExpressionMultiply, deep, brightness, 600, -300)
    emissive = binary(material, unreal.MaterialExpressionMultiply, lit, fade, 800, 0)
    unreal.MaterialEditingLibrary.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Opacity = saturate(Opacity * Shade * Fade)
    shown = binary(material, unreal.MaterialExpressionMultiply, shade, fade, 200, 200)
    opacity = scalar(material, OPACITY_PARAMETER_NAME, DEFAULT_OPACITY, 200, 500)
    seen = binary(material, unreal.MaterialExpressionMultiply, opacity, shown, 400, 550)
    capped = unary(material, unreal.MaterialExpressionSaturate, seen, 800, 600)
    unreal.MaterialEditingLibrary.connect_material_property(capped, "", unreal.MaterialProperty.MP_OPACITY)

    unreal.MaterialEditingLibrary.recompile_material(material)

    if not unreal.EditorAssetLibrary.save_asset(ASSET_PATH):
        unreal.log_error(f"Could not save {ASSET_PATH}.")
        raise SystemExit(1)

    unreal.log(f"Built {ASSET_PATH}: unlit, translucent, pattern {PATTERN_TEXTURE_PATH} sampled as "
               f"{sampler_type_for(pattern_texture)}, two copies scrolling apart, faded toward the edge from "
               f"{DEFAULT_FADE_START}, no ring, colour saturated by {DEFAULT_SATURATION}, emissive from "
               f"{DEFAULT_DIM_INTENSITY} to {DEFAULT_INTENSITY}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building {ASSET_PATH} raised: {error}")
        sys.exit(1)
