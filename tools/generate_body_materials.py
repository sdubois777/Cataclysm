"""Build the materials that change the look of a body itself: made of embers, a glow on its outline, and a weapon that is hot.

    python tools/run_editor_python.py --allow-rendering tools/generate_body_materials.py

`--allow-rendering` is needed from Unreal 5.9, which compiles no material without a renderer
(`run_editor_python.ALLOW_RENDERING`).

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. It builds the one that has no
file: remove `M_FX_BodyEmbers.uasset`, `M_FX_BodyHeat.uasset`, `M_FX_WeaponHeat.uasset`, `M_FX_CrustStone.uasset` or one of the cuts' from
`game/Content/Effects/Materials/` and run it again.

`FCataclysmSkillBodies` (`CataclysmSkillBodies.cpp`) sets their numbers. Both take the time from the world's clock.

M_FX_BodyEmbers: charcoal with glowing veins. From `FallsAt` on, within `FallsIn` seconds, it is eaten from the head down with a
burning edge, and what is left sinks to the floor.
M_FX_BodyHeat: laid over the body's own material. Light on the outline only, so that the body stays to be seen: strong at `StartedAt`
and thin half a second later.
M_FX_WeaponHeat: laid over a weapon's own material. Its striking end, `HotCm` long up to `EndZ` on the weapon's own up axis, begins to
glow at `StartedAt`, is hottest at `HottestAt` and cools from `CoolsAt` on. It stays dark iron with the heat in thin lines;
`White` 1 makes the middle of a line pale, 0 leaves it the damage type's colour. `Whole` 1 is a blade: all of its hot part glows, red, then the colour,
then pale.
M_FX_CrustStone: a plate of a crust of stone (`ACataclysmSkillModel`, Unbroken). Dark basalt that the scene lights, and nothing of its faces glows.
Only a thin seam round its sides does, in the damage type's colour made deeper: `SeamZ` is where on the plate's own up axis, `SeamThin` half its
width there, and `Glows` how bright, which the game lowers on a plate that has broken off, so its edge is dark soon after.
M_FX_CutWide, M_FX_CutThin: the fire of one cut of a blade as one sprite (`tools/cut_fire.py`, which holds their words and numbers).
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import cut_fire  # noqa: E402
import generate_effect_materials as fx  # noqa: E402
import generate_ground_looks as ground  # noqa: E402

#: The defaults. `FallsAt` lies so far ahead that a body nobody lets fall stands.
SCALARS = {"FallsAt": 1.0e8, "FallsIn": 1.0, "FloorZ": 0.0, "StartedAt": -100.0, "Strong": 3.0, "Thin": 1.7, "EndZ": 50.0, "HotCm": 25.0, "White": 0.0,
           "HottestAt": -99.0, "CoolsAt": 1.0e8, "AshCm": 0.0, "FlaredAt": -100.0, "Whole": 0.0, "Glows": 1.0, "SeamZ": 0.0, "SeamThin": 1.0}
BODY_CM = 190.0
#: ON CARDS (hair, beard, brows) a material of a body must be cut by the cards' own picture of where hair is, or each card is seen
#: as a whole strip. A material made with `Graph.on_cards` has the switch `OnCards` and the picture `CardCover` (red: how much of the
#: card is hair there, by the cards' first coordinates, as Epic's card material reads its `Coverage-Depth-Seed`). The switch is off in
#: the material itself, which a body wears, and on in its instance `MI_..._Cards`, which `CataclysmPlayerFigure` puts on a mesh of
#: cards with that mesh's own picture. A card is drawn by a material that is cut out where its coverage is above CARD_CUT.
ON_CARDS, CARD_COVER, CARD_CUT = "OnCards", "CardCover", 0.2
#: The engine's own cut of a material that is cut out (`OpacityMaskClipValue`), which these materials leave as it is.
CLIP = 0.3333
CARDS = {"M_FX_BodyEmbers": "MI_FX_BodyEmbers_Cards"}


class Graph(fx.Graph):
    def scalar(self, name: str):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=SCALARS[name])

    def colour(self, name: str):
        return (self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name,
                          default_value=unreal.LinearColor(1.0, 0.35, 0.05, 1.0)), "")

    def one_of(self, value, axis: str):
        made = self.node(unreal.MaterialExpressionComponentMask, r=axis == "x", g=axis == "y", b=axis == "z", a=False)
        self.wire(value, made, "")
        return made

    def outline(self, power: float):
        return self.node(unreal.MaterialExpressionFresnel, exponent=power, base_reflect_fraction=0.0)

    def least(self, a, b):
        return self.two(unreal.MaterialExpressionMin, a, b)

    def on_cards(self, value, noise, cut):
        """`value` on a body, and on cards what `cut(value, the cards' coverage)` makes of it: one switch, `OnCards`, off here."""
        where = self.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=0)
        # THE DEFAULT PICTURE IS NEVER SEEN: the game gives every mesh of cards its own.
        cover = self.picture(CARD_COVER, noise, where)
        switch = self.node(unreal.MaterialExpressionStaticSwitchParameter, parameter_name=ON_CARDS, default_value=False)
        self.wire(cut(value, cover), switch, "True")
        self.wire(value, switch, "False")
        return switch


def material(name: str, blend, skeletal: bool = True):
    made = fx.create(name, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx.set_and_check(made, "blend_mode", blend)
    fx.set_and_check(made, "used_with_skeletal_mesh", skeletal)
    # THE PLAYER'S OWN BODY, HEAD, HAIR AND CLOTHES ARE MOVED BY MORPH TARGETS (weight, muscle, whose face a hair lies on). A material
    # without this is replaced by the engine's grey one on such a mesh in a packaged game (`SkeletalMeshSceneProxy.cpp`, 1836 to 1862).
    fx.set_and_check(made, "used_with_morph_targets", skeletal)
    return made


def cards_instance(made, name: str) -> None:
    """The instance of a body's material that a mesh of cards wears: the switch `OnCards` on, everything else its parent's."""
    one = fx.create(name, fx.MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    fx.LIBRARY.set_material_instance_parent(one, made)
    if not fx.LIBRARY.set_material_instance_static_switch_parameter_value(one, ON_CARDS, True):
        fx.stop(f"{name}: its parent has no switch {ON_CARDS}")
    fx.LIBRARY.update_material_instance(one)
    fx.save(one)


def embers(noise) -> None:
    made = material("M_FX_BodyEmbers", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", True)
    g = Graph(made)
    now = g.node(unreal.MaterialExpressionTime)
    # WHERE THE POINT WAS BEFORE IT SANK, or the pattern would slide over a falling body.
    place = g.node(unreal.MaterialExpressionWorldPosition,
                   world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    x, y, z = (g.one_of(place, axis) for axis in "xyz")
    across = g.times(g.add(x, g.times(y, 0.7)), 1.0 / 55.0)
    up = g.times(z, 1.0 / 55.0)
    one = g.picture("Noise", noise, g.pair(across, g.add(up, g.times(now, 0.10))))
    other = g.picture("Noise", noise, g.pair(g.times(across, 2.3), g.add(g.times(up, 2.3), g.times(now, 0.17))))
    rough = g.add(g.times(one, 0.6), g.times(other, 0.4))
    height = g.held(g.times(g.minus(z, g.scalar("FloorZ")), 1.0 / BODY_CM))
    gone = g.held(g.over(g.minus(now, g.scalar("FallsAt")), g.scalar("FallsIn")))
    # HOW FAR THE EDGE IS FROM HERE: the head goes first, along a torn line.
    left = g.minus(g.add(g.times(rough, 0.45), g.times(g.minus(1.0, height), 0.55)), g.minus(g.times(gone, 1.15), 0.12))
    burning = g.times(g.held(g.minus(1.0, g.times(left, 7.0))), g.held(g.times(gone, 12.0)))
    vein = g.held(g.times(g.minus(rough, 0.56), 6.0))
    hot = g.times(vein, vein)
    colour, dark = g.colour("ElementColour"), g.colour("ElementColourDark")
    glow = g.add(g.add(g.times(hot, 2.6), g.times(g.outline(3.0), 0.7)), g.times(burning, 3.5))
    white = g.times(g.times(hot, hot), 0.35)
    g.out(g.add(g.add(g.times(colour, glow), g.times(dark, 0.06)), white), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # ON CARDS only where hair is: the lesser of what is left of the body here and the cards' coverage, both against the engine's cut.
    g.out(g.on_cards(g.add(left, CLIP), noise, lambda mask, cover: g.least(mask, g.add(cover, CLIP - CARD_CUT))),
          unreal.MaterialProperty.MP_OPACITY_MASK)
    down = g.times(g.times(g.times(gone, gone), height), -0.65 * BODY_CM)
    g.out(g.pair(g.pair(g.number(0.0), g.number(0.0)), down), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    cards_instance(made, CARDS["M_FX_BodyEmbers"])


def heat(noise) -> None:
    made = material("M_FX_BodyHeat", unreal.BlendMode.BLEND_TRANSLUCENT)
    g = Graph(made)
    now = g.node(unreal.MaterialExpressionTime)
    where = g.times(g.node(unreal.MaterialExpressionTextureCoordinate), 3.0)
    moving = g.picture("Noise", noise, g.add(where, g.pair(g.number(0.0), g.times(now, 0.5))))
    later = g.held(g.times(g.minus(now, g.scalar("StartedAt")), 2.0))
    strength = g.between(g.scalar("Strong"), g.scalar("Thin"), later)
    # AT ITS STRONGEST the glow covers more of the body, and afterwards the outline alone.
    outline = g.between(g.outline(1.2), g.outline(3.0), later)
    # COVERING AND NOT ONLY ADDED: light added to a pale body is not seen.
    g.out(g.times(g.colour("ElementColour"), strength), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.held(g.times(outline, g.add(0.5, g.times(moving, 1.4)))), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


WEAPON = """
float Up = saturate((Now - StartedAt) / max(HottestAt - StartedAt, 0.05));
float Heat = Up * Up * (1 - smoothstep(0.0, 0.4, Now - CoolsAt));
// THE EDGE OF THE HEAT creeps down from the striking end, uneven, as metal heats.
float In = 1 - abs(P.z - EndZ) / HotCm;
float Rough = Noise.Sample(NoiseSampler, P.xz / 26 + float2(0, Now * 0.11)).r * 0.6 + Noise.Sample(NoiseSampler, P.yz / 13).r * 0.4;
float Here = smoothstep(0.0, 0.55, In + 0.35 * (Rough - 0.5) - 0.45 * (1 - Heat)) * Heat;
// DARK IRON WITH THE HEAT IN THIN LINES: a head that glowed all over looked drawn (the owner on the film, 2026-12-23). The lines widen as it comes
// down and are thin again a tenth of a second after the blow.
float Lines = 1 - abs(2 * Noise.Sample(NoiseSampler, P.xz / 15 + 0.31).r - 1), Others = 1 - abs(2 * Noise.Sample(NoiseSampler, P.yz / 11 + 0.67).r - 1);
float Wide = Heat * (0.55 + 0.45 * exp(-9 * max(Now - HottestAt, 0)));
float Line = max(smoothstep(0.93 - 0.22 * Wide, 0.99, Lines), 0.8 * smoothstep(0.94 - 0.18 * Wide, 0.99, Others)) * Here;
float Faces = saturate(dot(normalize(N), normalize(V)));
if (AshCm > 0)
{
	// ASHEN EDGE: THE BLADE IS ASH, grey and crumbling, with cinders in its cracks and embers along both edges, `AshCm` from its middle. The edges
	// flare white as it takes a fire (`FlaredAt`).
	float Edge = smoothstep(0.6, 0.95, length(P.xy) / AshCm + 0.35 * (Rough - 0.5)) * Here;
	float Flare = exp(-5 * max(Now - FlaredAt, 0));
	float Cinder = max(smoothstep(0.93, 0.99, Lines), smoothstep(0.95, 0.99, Others)) * Here * (0.35 + 0.3 * sin(Now * 2.1 + P.z * 0.4));
	Cover = saturate(max(Here * 0.94, Edge));
	float3 Ash = lerp(float3(0.012, 0.011, 0.010), float3(0.095, 0.092, 0.088), smoothstep(0.3, 0.7, Rough)) * (0.45 + 0.55 * Faces);
	return Ash + Colour * (1.5 * Cinder + (1.4 + Rough) * Edge * (1 + 2 * Flare)) + float3(1.0, 0.8, 0.55) * 7.0 * White * Flare * Edge;
}
float3 Iron = float3(0.010, 0.009, 0.009) * (0.4 + Rough) + Colour * Colour * 0.35 * Here * (1 - Faces);
if (Whole > 0)
{
	// A BLADE GLOWS ALL OVER ITS HOT PART, as iron in a forge: a dull dark red first, then the damage type's colour, and pale at the end, unevenly, and
	// the hottest lines in it still show. A blade is a hand wide: of thin lines on dark iron nothing was seen from the game's distance, so Backswing's
	// "red to white" was a patch of light on the floor (the film of 2026-12-26). A hammer's head keeps its lines.
	float Temper = saturate(Heat * (0.7 + 0.6 * Rough));
	float3 Metal = Colour * float3(0.9, 0.42, 0.3) * 0.9 * smoothstep(0.04, 0.4, Temper) + Colour * 2.4 * smoothstep(0.35, 0.8, Temper)
		+ float3(1.0, 0.8, 0.55) * 5.0 * White * smoothstep(0.72, 1.0, Temper) + Colour * 1.6 * Line;
	Cover = saturate(Here * (0.55 + 0.45 * Temper));
	return lerp(Iron, Metal, smoothstep(0.0, 0.25, Temper));
}
Cover = saturate(max(Here * 0.55, Line));
return lerp(Iron, Colour * (0.6 + 3.2 * Line) + float3(1.0, 0.7, 0.35) * 2.2 * White * smoothstep(0.7, 1.0, Line) * Wide, Line);
"""


def weapon(noise) -> None:
    made = material("M_FX_WeaponHeat", unreal.BlendMode.BLEND_TRANSLUCENT, skeletal=False)
    g = Graph(made)
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(g.colour("ElementColour"), only, "")
    place = g.node(unreal.MaterialExpressionTransformPosition,
                   transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                   transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), place, "")
    asked = {"Now": g.node(unreal.MaterialExpressionTime), "P": place, "Colour": only,
             "Noise": g.node(unreal.MaterialExpressionTextureObject, texture=noise,
                             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)}
    asked |= {"N": g.node(unreal.MaterialExpressionPixelNormalWS), "V": g.node(unreal.MaterialExpressionCameraVectorWS)}
    asked |= {name: g.scalar(name) for name in ("StartedAt", "HottestAt", "CoolsAt", "EndZ", "HotCm", "White", "AshCm", "FlaredAt", "Whole")}
    its = ground.code(g, WEAPON, asked, ground.THREE, (("Cover", ground.ONE),))
    g.out((its, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((its, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


CRUST = """
// ONLY ITS EDGE GLOWS: one thin seam round its sides, uneven along its length, in the damage type's colour made deeper. Its faces are stone.
float Off = abs(P.z - SeamZ) / max(SeamThin, 0.0001);
float Uneven = smoothstep(0.35, 0.8, Noise.Sample(NoiseSampler, UV * 3.0 + float2(Now * 0.03, 0.0)).r);
Glow = Colour * float3(1.0, 0.5, 0.4) * Glows * (1.0 - smoothstep(0.5, 1.0, Off)) * (0.5 + 1.1 * Uneven);
// DARK BASALT, half as bright as the broken stone of `M_FX_Rock`, which on a lit leg was as grey as the floor (the film of 2026-12-30).
return float3(0.045, 0.041, 0.039) * (0.35 + 0.9 * S.r) * (0.6 + 0.4 * S.b);
"""


def crust(noise) -> None:
    # LIT AND OPAQUE, as a new material is: the scene's light is what shows it as stone.
    made = fx.create("M_FX_CrustStone", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    g = Graph(made)
    stones = {name: unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/{name}") for name in (ground.STONES_N, ground.STONES_S)}
    if None in stones.values():
        fx.stop("the stones' pictures are not there: run tools/generate_ground_looks.py first")
    bends = g.node(unreal.MaterialExpressionTextureSample, texture=stones[ground.STONES_N], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    skin = g.node(unreal.MaterialExpressionTextureSample, texture=stones[ground.STONES_S],
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(g.colour("Fire"), only, "")
    # BY THE PLATE'S OWN MEASURES, so the seam goes with it on the leg and in flight.
    place = g.node(unreal.MaterialExpressionTransformPosition,
                   transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                   transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), place, "")
    asked = {"S": (skin, "RGBA"), "P": place, "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Now": g.node(unreal.MaterialExpressionTime),
             "Colour": only, "Noise": g.node(unreal.MaterialExpressionTextureObject, texture=noise,
                                             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)}
    asked |= {name: g.scalar(name) for name in ("Glows", "SeamZ", "SeamThin")}
    its = ground.code(g, CRUST, asked, ground.THREE, (("Glow", ground.THREE),))
    g.out((bends, "RGB"), unreal.MaterialProperty.MP_NORMAL)
    g.out((its, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((its, "Glow"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.number(0.9), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(0.2), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def cut(name: str):
    """The maker of one kind of cut (`tools/cut_fire.py`): a sprite's material whose words draw the whole cut."""
    def make(noise) -> None:
        made = fx.create(name, fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
        # AS `M_FX_Sprite`: what it returns is laid over the scene, and `Cover` is how much of the scene it hides.
        for key, value in {"shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "blend_mode": unreal.BlendMode.BLEND_ALPHA_COMPOSITE,
                           "two_sided": True, "used_with_niagara_sprites": True}.items():
            fx.set_and_check(made, key, value)
        g = Graph(made)
        particle = g.node(unreal.MaterialExpressionParticleColor)
        asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Alpha": (particle, "A"), "Colour": (particle, ""),
                 "Own": g.node(unreal.MaterialExpressionParticleRandom), "Now": g.node(unreal.MaterialExpressionTime),
                 "Noise": g.node(unreal.MaterialExpressionTextureObject, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)}
        its = ground.code(g, cut_fire.words(name), asked, ground.THREE, (("Cover", ground.ONE),))
        g.out((its, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        g.out((its, "Cover"), unreal.MaterialProperty.MP_OPACITY)
        fx.LIBRARY.recompile_material(made)
        fx.save(made)
    return make


def build() -> None:
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise")
    if noise is None:
        fx.stop("T_FX_Noise is not there: run tools/generate_effect_materials.py first")
    for name, make in (("M_FX_BodyEmbers", embers), ("M_FX_BodyHeat", heat), ("M_FX_WeaponHeat", weapon), ("M_FX_CrustStone", crust),
                       *((name, cut(name)) for name in cut_fire.CUTS)):
        if unreal.EditorAssetLibrary.does_asset_exist(f"{fx.MATERIALS}/{name}"):
            unreal.log(f"{name} is there already.")
            continue
        make(noise)
        unreal.log(f"Built {fx.MATERIALS}/{name}")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the body materials raised: {error}")
        sys.exit(1)
