"""Death's village: the small scene in the game. The drawing's small sheet, baked into pictures and files by
`tools/models/village_small_bake.py`, is brought in here with materials that lay those SAME pictures, and the list is written that
`Cataclysm.VillageSmall` reads: where every row stands, what it wears, its lamp and where its two pictures are taken from.

    CATACLYSM_VILLAGE_SMALL=<the bake's folder> python tools/run_editor_python.py --allow-rendering tools/generate_village_small.py

Everything is made under `/Game/Models/Village/Small` and made again from the folder each time. Since 2026-12-31 the whole village takes its look from this folder
(`tools/generate_village.py`, `ACataclysmVillageGround`), so it is committed with the village's own assets. The list
is `<folder>/small_in_game.json`. `tools/village_small.py` runs this, then the game, then lays the pictures beside the drawing's.

WHICH WAY A FILE IS TURNED when it is brought in is read from three small boxes 10 m along the drawing's directions. The drawing's
right must arrive as the engine's X and its up the screen as the engine's minus Y; a quarter turn then lays the drawing's up the
screen on the world's X and its right on the world's Y, which is how the village itself lies. Anything else stops this script.

THE WORDS OF THE FLOOR (`FLOOR`) are meant for the village's own ground too, once this scene looks as the sheet does.
"""

from __future__ import annotations

import json
import math
import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

HERE = "/Game/Models/Village/Small"
#: Where the first row stands, and how far the next is: where the village itself is raised (`ACataclysmVillageGround::SandboxCorner`)
FIRST_ROW, ROW_EVERY = (50000.0, 0.0, 0.0), 4000.0
#: THE NIGHT, BY THE SUM OF THE FIRST SMALL RUN (2026-12-30, commit b10c471e8; the moon 2.366 of colour (0.86, 0.93, 1.0), the sky 10.26 of
#: colour (0.72, 0.84, 1.0)). On level frost, whose picture is 0.30 of full white, the game showed 0.39, 0.47, 0.59 in the moon and
#: 0.10, 0.20, 0.36 in a tree's shade: the sky alone gave 0.33, 0.67, 1.21 times a surface's own colour and the moon 0.97, 0.91, 0.77
#: more. ORDERED: lit dry grass (78, 72, 62) of 255, whose picture is (109, 102, 90), so moon and sky together give 0.46 times a
#: surface's own colour, the same in red, green and blue; the moon about a quarter of what it was; shade 1.0 to 1.15 times as blue as
#: red. So the moon gives 0.22 times what it gave, and the sky the rest: 0.25, 0.26, 0.29. THE SKY'S LIGHT IS A PICTURE OF THE SKY THAT
#: THE MOON LIGHTS, so a weaker moon makes it weaker by the same share: its own strength rises to 25.1 and its colour takes the
#: sky's blue away. For the same reason a night 25% lighter or darker changes the moon's strength only.
MOON, MOON_COLOUR = 0.52, (0.86, 0.93, 1.0)
SKY, SKY_COLOUR = 25.1, (1.0, 0.605, 0.446)
#: Every picture is taken in these nights: the sum's, and a quarter below and above it, because what the game's film curve makes of a
#: darker light is not in the sum
NIGHTS = (("dim", 0.75), ("sum", 1.0), ("bright", 1.25))
#: How far the unseen block under a row reaches from the row's middle, and down: the floor's own 16 m
CARRIES = (800.0, 800.0, 50.0)
#: The lantern's light, by its own curve: about 110 of 255 at 1 m, 75 at 2 m and nothing at 3.5 m are ordered. At 31 the first run
#: showed 0.146 more than the night at 1 m; under the new night 0.096 more is 110, so 20.5. The flame is 2 cm in radius. Its bars'
#: shades are painted into the light (`BARS`), and it casts no shadow.
LAMP = {"strength": 20.5, "reach": 350.0, "exponent": 3.0, "colour": (1.0, 0.56, 0.22), "source": 2.0}
FROST = "float3(0.40, 0.41, 0.42)"
#: Pictures: name here, file, kind (colour, slopes for a floor that is laid by place, slopes for a form that is unfolded, numbers)
PICTURES = {f"{surface}_{kind}": (f"{surface}_{file}.png", how)
            for surface, flat in (("grass", True), ("frosted", True), ("bare", True), ("bark", False), ("old_wood", False), ("ice", False))
            for kind, file, how in (("colour", "colour", "colour"), ("slopes", "slopes", "laid" if flat else "unfolded"), ("mask", "rough_height", "numbers"))}
PICTURES |= {"straw": ("straw_colour.png", "card"), "rut_slopes": ("rut_slopes.png", "unfolded"), "rut_masks": ("rut_masks.png", "numbers"), "torn": ("torn.png", "numbers")}

# THE DRAWING'S RIGHT IS THE WORLD'S Y AND ITS UP THE SCREEN THE WORLD'S X, so a picture lies as it was drawn. Two lays of the same
# tile, the second turned and at another size, so that the eye finds no tile coming again; frost where `torn` says it lies first.
FLOOR = """
float2 At = float2(Where.y, -Where.x);
float2 On1 = At / 300.0;
float2 On2 = float2(At.x * 0.829 - At.y * 0.559, At.x * 0.559 + At.y * 0.829) / 437.0 + 0.37;
float Second = smoothstep(0.42, 0.58, Torn.Sample(TornSampler, At / 2300.0 + 0.11).r);
float Amount = lerp(Frost, saturate(Where.y / 340.0 + 0.5), Across);
float Lies = smoothstep(1.50, 1.68, Torn.Sample(TornSampler, At / 800.0).r * 1.65 + 0.09 + 1.5 * Amount);
float3 Colour = lerp(lerp(GrassC.Sample(GrassCSampler, On1).rgb, FrostedC.Sample(GrassCSampler, On1).rgb, Lies),
                     lerp(GrassC.Sample(GrassCSampler, On2).rgb, FrostedC.Sample(GrassCSampler, On2).rgb, Lies), Second);
float2 S1 = lerp(GrassS.Sample(GrassSSampler, On1).rg, FrostedS.Sample(GrassSSampler, On1).rg, Lies) * 2 - 1;
float2 S2 = lerp(GrassS.Sample(GrassSSampler, On2).rg, FrostedS.Sample(GrassSSampler, On2).rg, Lies) * 2 - 1;
// A SLOPE of the second lay is turned back; green is up the picture.
float2 Way = lerp(float2(S1.r, -S1.g), float2(S2.r * 0.829 - S2.g * 0.559, -S2.r * 0.559 - S2.g * 0.829), Second) * Relief;
float Coarse = lerp(0.92, 0.62, Lies);
"""
FLOOR_ENDS = """
Skin = normalize(float3(-Way.y, Way.x, sqrt(saturate(1 - dot(Way, Way)))));
Rough = Coarse;
return Colour * Bright;
"""
# THE ROAD'S STRIP: the floor's own look at its sides, so no seam shows; bare earth where the road is, darker in the ruts' bottoms
# but never black, less frost on it and none in the ruts; the ruts' slopes from their own picture, laid along the strip.
# ICE where water stood in a rut (the masks' green, which thins out over the last centimetres): NO LINE ROUND IT. The mud first
# darkens and gleams as wet mud does, then the ice's own picture comes in, so its milky places and hairline cracks lie well inside.
ROAD = FLOOR + """
float3 M = RutM.Sample(RutMSampler, UV).rgb;
float2 OnBare = At / 200.0;
float2 SB = BareS.Sample(GrassSSampler, OnBare).rg * 2 - 1;
float Wet = saturate(M.g * 2.5);
float Inside = smoothstep(0.55, 1.0, M.g);
float LiesOnRoad = Lies * (1 - 0.6 * M.b) * (1 - M.r) * (1 - Wet);
float3 Mud = BareC.Sample(GrassCSampler, OnBare).rgb * EarthLight * lerp(1.0, RutDark, M.r) * lerp(1.0, 0.72, Wet);
float3 Earth = lerp(lerp(Mud, IceC.Sample(GrassCSampler, At / 100.0).rgb, Inside * 0.85), FROSTC, LiesOnRoad * 0.88);
Colour = lerp(Colour, Earth, M.b);
float2 SR = RutS.Sample(RutSSampler, UV).rg * 2 - 1;
float3 Rut = TransformTangentVectorToWorld(Parameters.TangentToWorld, float3(SR * RutDeep, sqrt(saturate(1 - dot(SR, SR)))));
float3 Level = normalize(float3(-Way.y, Way.x, sqrt(saturate(1 - dot(Way, Way)))));
Skin = normalize(lerp(Level, normalize(Rut + float3(SB.g, SB.r, 0) * 0.7 * (1 - Wet)), M.b));
Rough = lerp(Coarse, lerp(lerp(0.90, 0.62, LiesOnRoad), lerp(0.55, IceM.Sample(GrassCSampler, At / 100.0).r, Inside), Wet), M.b);
return Colour * Bright;
""".replace("FROSTC", FROST)
# A FORM THAT IS UNFOLDED IN METRES (bark, old wood): its picture at its own size, frost only on what looks up.
SKIN = """
float2 On = UV / Tile;
float3 Colour = Seen.Sample(SeenSampler, On).rgb * lerp(0.84, 1.16, Tone.r);
float2 S = Slopes.Sample(SlopesSampler, On).rg * 2 - 1;
float Chance = Torn.Sample(TornSampler, Where.xy / 97.0 + Where.z / 53.0).r;
float White = smoothstep(FrostFrom, FrostTo, N.z + FrostChance * Chance) * FrostMuch;
Skin = float3(S * Relief, sqrt(saturate(1 - dot(S, S))));
Rough = lerp(Mask.Sample(SeenSampler, On).r, 0.62, White);
return lerp(Colour, FROSTC, White) * Bright;
""".replace("FROSTC", FROST)
PLAIN = """
float Chance = Torn.Sample(TornSampler, Where.xy / 61.0 + Where.z / 37.0).r;
float3 Colour = lerp(Low.rgb, High.rgb, smoothstep(0.3, 0.7, Chance) * lerp(0.6, 1.0, Tone.r));
float White = smoothstep(0.9, 1.2, N.z + 0.6 * Chance) * Frost;
return lerp(Colour, FROSTC, White) * Bright;
""".replace("FROSTC", FROST)
# A CARD OF A TUFT: the picture's blades, frost on them where the tuft is frosted and more towards the tips (the foot is at the
# picture's lower edge, which a file brought in has at 1).
CARD = """
float4 P = Straw.Sample(StrawSampler, UV);
Cover = P.a;
float3 Colour = P.rgb * lerp(0.86, 1.10, Tone.r);
return lerp(Colour, float3(0.47, 0.48, 0.49), Tone.g * lerp(0.45, 0.85, 1 - UV.y)) * Bright;
"""
# THE BARS' SHADES IN THE LAMP'S OWN LIGHT: a flame that has a size throws no hard wedge behind a bar but a shade that is as many
# degrees wide at every distance, so it is narrow at the lantern's foot and wide and soft far out. The light's own space has its
# first number along the world's Z and its third along the world's X while the light is not turned (`LightFunctionCommon.ush`).
BARS = """
float Turn = 6.2831853 / Bars;
float Off = abs(frac((atan2(From.y, From.z) - First) / Turn + 0.5) - 0.5) * Turn;
return 1 - Deep * (1 - smoothstep(0.03, 0.30, Off));
"""
#: The plain looks of the bake's list that glow, and what they give off; and what casts no shadow, so the flame's light gets out
GLOW = {"horn": (0.45, 0.225, 0.077), "wax": (0.10, 0.06, 0.03), "flame": (3.0, 2.16, 1.08)}
MORE_PLAIN = {"horn": ((0.42, 0.25, 0.10), (0.66, 0.44, 0.20), 0.45), "flame": ((1.0, 0.7, 0.3), (1.0, 0.8, 0.45), 0.8)}
NO_SHADOW = ("horn", "wax", "flame")


def there(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def bring(file: pathlib.Path, name: str, options=None) -> None:
    replace(f"{HERE}/{name}")
    task = unreal.AssetImportTask()
    values = {"filename": str(file), "destination_path": HERE, "destination_name": name, "automated": True, "save": False, "replace_existing": True}
    if options:
        values |= {"options": options, "factory": unreal.FbxFactory()}
    for key, value in values.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def pictures(folder: pathlib.Path) -> None:
    kinds, wrap, clamp = unreal.TextureCompressionSettings, unreal.TextureAddress.TA_WRAP, unreal.TextureAddress.TA_CLAMP
    for name, (file, how) in PICTURES.items():
        bring(folder / file, f"T_Small_{name}")
        made = there(f"{HERE}/T_Small_{name}")
        slopes = how in ("laid", "unfolded")
        # A PICTURE OF SLOPES has green up, as the drawing reads it. A FLOOR LAID BY PLACE reads it so itself; a form that is unfolded
        # is read by the engine, which wants green down. NEVER STREAMED, for the reason `generate_dungeon_stone.py` gives.
        edge = clamp if how == "card" else wrap
        for key, value in {"srgb": how in ("colour", "card"), "compression_settings": kinds.TC_NORMALMAP if slopes else kinds.TC_BC7, "address_x": edge, "address_y": edge,
                           "never_stream": True, "flip_green_channel": how == "unfolded"}.items():
            fx.set_and_check(made, key, value)
        if how == "card":
            # THIN BLADES stay as many when the picture is seen small.
            try:
                made.set_editor_property("do_scale_mips_for_alpha_coverage", True)
                made.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0.0, 0.0, 0.0, 0.35))
            except Exception as error:  # noqa: BLE001 -- the card still works without it, thinner from afar
                unreal.log_warning(f"VILLAGE SMALL: the straw's picture does not keep its blades when small: {error}")
        fx.save(made)


def begun(name: str, tangent: bool, **more):
    replace(f"{HERE}/M_Small_{name}")
    made = fx.create(f"M_Small_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in ({"tangent_space_normal": tangent} | more).items():
        fx.set_and_check(made, key, value)
    return made, fx.Graph(made)


def picture(g, name: str, sampler: str, parameter: str | None = None):
    kind = getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}")
    if parameter:
        return g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=parameter, texture=there(f"{HERE}/T_Small_{name}"), sampler_type=kind)
    return g.node(unreal.MaterialExpressionTextureObject, texture=there(f"{HERE}/T_Small_{name}"), sampler_type=kind)


def number(g, name: str, value: float):
    return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)


def colour(g, name: str, value):
    return g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value, 1.0))


def finish(g, made, seen, shine: float = 0.3, skin: bool = True, alone: bool = False) -> None:
    # WORDS THAT ANSWER ONE THING ONLY have no name for it; with more answers the first is called "return".
    g.out(seen if alone else (seen, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    if skin:
        g.out((seen, "Skin"), unreal.MaterialProperty.MP_NORMAL)
        g.out((seen, "Rough"), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.number(shine), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def instance(name: str, parent, numbers: dict | None = None, colours: dict | None = None, textures: dict | None = None):
    replace(f"{HERE}/MI_Small_{name}")
    one = fx.create(f"MI_Small_{name}", HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    fx.LIBRARY.set_material_instance_parent(one, parent)
    for key, value in (numbers or {}).items():
        fx.LIBRARY.set_material_instance_scalar_parameter_value(one, key, value)
        if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, key) - value) > 1e-4:
            fx.stop(f"MI_Small_{name}: {key} did not take {value}")
    for key, value in (colours or {}).items():
        fx.LIBRARY.set_material_instance_vector_parameter_value(one, key, unreal.LinearColor(*value, 1.0))
    for key, value in (textures or {}).items():
        fx.LIBRARY.set_material_instance_texture_parameter_value(one, key, there(f"{HERE}/T_Small_{value}"))
    fx.save(one)
    return one


def floor_asked(g) -> dict:
    return {"Where": g.node(unreal.MaterialExpressionWorldPosition), "Torn": picture(g, "torn", "LINEAR_COLOR"),
            "GrassC": picture(g, "grass_colour", "COLOR"), "FrostedC": picture(g, "frosted_colour", "COLOR"),
            "GrassS": picture(g, "grass_slopes", "NORMAL"), "FrostedS": picture(g, "frosted_slopes", "NORMAL"),
            "Frost": number(g, "Frost", 0.0), "Across": number(g, "Across", 0.0), "Relief": number(g, "Relief", 1.0), "Bright": number(g, "Bright", 1.0)}


def materials(rows: dict, plain: dict, bars) -> None:
    both = (("Skin", THREE), ("Rough", ONE))
    made, g = begun("Floor", False)
    finish(g, made, code(g, FLOOR + FLOOR_ENDS, floor_asked(g), THREE, both), 0.25)
    for name, row in rows.items():
        instance(f"Floor_{name}", made, {"Frost": 0.0 if row["frost"] == "x" else float(row["frost"]), "Across": 1.0 if row["frost"] == "x" else 0.0})

    made, g = begun("Road", False)
    asked = floor_asked(g) | {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "RutM": picture(g, "rut_masks", "LINEAR_COLOR"), "RutS": picture(g, "rut_slopes", "NORMAL"),
                              "BareC": picture(g, "bare_colour", "COLOR"), "BareS": picture(g, "bare_slopes", "NORMAL"), "IceC": picture(g, "ice_colour", "COLOR"),
                              "IceM": picture(g, "ice_mask", "LINEAR_COLOR"), "RutDark": number(g, "RutDark", 0.70), "RutDeep": number(g, "RutDeep", 1.0),
                              # THE EARTH OF THE ROAD is ordered at (66, 62, 57) of 255 under a night that shows its picture's (81, 75, 69) at 55.
                              "EarthLight": number(g, "EarthLight", 1.5)}
    finish(g, made, code(g, ROAD, asked, THREE, both), 0.25)
    instance("Road", made, {"Frost": float(rows["road"]["frost"])})

    made, g = begun("Skin", True)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Tone": g.node(unreal.MaterialExpressionVertexColor), "N": g.node(unreal.MaterialExpressionVertexNormalWS),
             "Where": g.node(unreal.MaterialExpressionWorldPosition), "Torn": picture(g, "torn", "LINEAR_COLOR"), "Seen": picture(g, "bark_colour", "COLOR", "Seen"),
             "Slopes": picture(g, "bark_slopes", "NORMAL", "Slopes"), "Mask": picture(g, "bark_mask", "LINEAR_COLOR", "Mask")}
    asked |= {key: number(g, key, value) for key, value in {"Tile": 2.0, "FrostFrom": 1.05, "FrostTo": 1.32, "FrostChance": 0.7, "FrostMuch": 0.8, "Relief": 1.0, "Bright": 1.0}.items()}
    finish(g, made, code(g, SKIN, asked, THREE, both), 0.2)
    instance("bark", made)
    # OLD WOOD: 1.62 to 1.86 in the drawing, of which the grain gives 0.12 on average.
    instance("old_wood", made, {"FrostFrom": 1.50, "FrostTo": 1.74, "FrostChance": 0.8, "FrostMuch": 0.5}, textures={"Seen": "old_wood_colour", "Slopes": "old_wood_slopes", "Mask": "old_wood_mask"})

    # ONE COLOUR between two, by a point's own tone: twigs, stones, shavings, iron, wax, and what glows.
    made, g = begun("Plain", True, two_sided=True)
    asked = {"Tone": g.node(unreal.MaterialExpressionVertexColor), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Where": g.node(unreal.MaterialExpressionWorldPosition),
             "Torn": picture(g, "torn", "LINEAR_COLOR"), "Low": colour(g, "Low", (0.05, 0.05, 0.05)), "High": colour(g, "High", (0.15, 0.15, 0.15)),
             "Frost": number(g, "Frost", 0.0), "Bright": number(g, "Bright", 1.0)}
    g.out(number(g, "Rough", 0.85), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(number(g, "Metal", 0.0), unreal.MaterialProperty.MP_METALLIC)
    g.out(colour(g, "Glow", (0.0, 0.0, 0.0)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(g, made, code(g, PLAIN, asked, THREE), skin=False, alone=True)
    for name, (low, high, rough) in (plain | MORE_PLAIN).items():
        instance(name, made, {"Rough": rough, "Metal": 0.7 if name == "iron" else 0.0, "Frost": 0.7 if name == "stone" else 0.0},
                 {"Low": low, "High": high} | ({"Glow": GLOW[name]} if name in GLOW else {}))

    # A TUFT'S CARD: seen from both sides, lit as the ground under it (its surface looks up, also from behind), light comes through.
    made, g = begun("Card", False, two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED)
    foliage = getattr(unreal.MaterialShadingModel, "MSM_TWO_SIDED_FOLIAGE", None)
    if foliage is None:
        unreal.log_warning("VILLAGE SMALL: this engine names no two-sided foliage; the tufts are lit from the front only")
    else:
        fx.set_and_check(made, "shading_model", foliage)
    # NOT ASKED BACK: the engine keeps it as a shorter number than Python's 0.35.
    made.set_editor_property("opacity_mask_clip_value", 0.35)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Tone": g.node(unreal.MaterialExpressionVertexColor), "Straw": picture(g, "straw", "COLOR"), "Bright": number(g, "Bright", 1.0)}
    seen = code(g, CARD, asked, THREE, (("Cover", ONE),))
    g.out((seen, "Cover"), unreal.MaterialProperty.MP_OPACITY_MASK)
    g.out(g.triple(0.0, 0.0, 1.0), unreal.MaterialProperty.MP_NORMAL)
    g.out(g.number(0.85), unreal.MaterialProperty.MP_ROUGHNESS)
    if foliage is not None:
        g.out(g.times((seen, "return"), g.number(0.5)), unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    finish(g, made, seen, 0.2, skin=False)

    # THE LAMP'S BARS: what the light is multiplied by, by the side it leaves the flame on. A bar the drawing has at an angle from its
    # right towards up the screen stands in the world at a quarter turn less that angle from X towards Y.
    count, first = bars
    made, g = begun("Bars", True, material_domain=unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    asked = {"From": g.node(unreal.MaterialExpressionLightVector), "Bars": number(g, "Bars", float(count)), "First": number(g, "First", math.pi / 2 - first), "Deep": number(g, "Deep", 0.6)}
    g.out(code(g, BARS, asked, ONE), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def look_of(look: str, row: str) -> str:
    name = {"floor": f"MI_Small_Floor_{row}", "road": "MI_Small_Road", "card": "M_Small_Card", "bars": "M_Small_Bars"}.get(look, f"MI_Small_{look}")
    return f"{HERE}/{name}.{name}"


def models(folder: pathlib.Path, told: dict) -> None:
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
    ui.import_mesh, ui.automated_import_should_detect_type = True, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False, "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                       "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
        ui.static_mesh_import_data.set_editor_property(key, value)
    failed = []
    for name, one in told["models"].items():
        try:
            bring(folder / f"{name}.fbx", f"SM_Small_{name}", ui)
            made = there(f"{HERE}/SM_Small_{name}")
            fx.save(made)
            if made.get_num_triangles(0) != one["triangles"]:
                unreal.log_warning(f"VILLAGE SMALL MODEL {name}: {made.get_num_triangles(0)} triangles in the engine, {one['triangles']} in its file")
            size = made.get_bounding_box()
            unreal.log(f"VILLAGE SMALL MODEL {name}: {made.get_num_triangles(0)} triangles, from {size.min} to {size.max}")
        except SystemExit:
            failed.append(name)
        except Exception as error:  # noqa: BLE001 -- go on, and name all that failed at the end
            unreal.log_error(f"VILLAGE SMALL MODEL {name}: NOT MADE: {type(error).__name__}: {error}")
            failed.append(name)
    if failed:
        fx.stop(f"{len(failed)} of {len(told['models'])} models of the small scene were NOT MADE: {', '.join(failed)}")
    # HOW A FILE IS TURNED: the drawing's right, up the screen and up, each 10 m out.
    wanted = {"x": (1000.0, 0.0, 0.0), "y": (0.0, -1000.0, 0.0), "z": (0.0, 0.0, 1000.0)}
    for letter, place in wanted.items():
        box = there(f"{HERE}/SM_Small_mark_{letter}").get_bounding_box()
        middle = ((box.min.x + box.max.x) / 2, (box.min.y + box.max.y) / 2, (box.min.z + box.max.z) / 2)
        if max(abs(a - b) for a, b in zip(middle, place, strict=True)) > 1.0:
            fx.stop(f"the drawing's {letter}, 10 m out, arrives at {middle} and not at {place}: a file is turned otherwise than this script lays the rows out for")


def placed(row: int, drawn) -> list:
    """A place of the drawing (right, up the screen, up) as a place of the world, in the row's own stretch of ground."""
    return [FIRST_ROW[0] + ROW_EVERY * row + drawn[1], FIRST_ROW[1] + drawn[0], FIRST_ROW[2] + drawn[2]]


def game_list(told: dict) -> dict:
    rows = []
    before_the_tree = told["game_camera"]["before_the_tree_cm"]
    for k, (name, row) in enumerate(told["rows"].items()):
        body = list(row["person"])
        if name == "tree":
            # THE GAME'S CAMERA would hang in the crown: the body stands as far before the tree as the drawing's own view looks.
            body[1] = -before_the_tree
        holds = [{"mesh": f"{HERE}/SM_Small_floor.SM_Small_floor", "look": look_of("floor", name), "shadow": False}]
        holds += [{"mesh": f"{HERE}/SM_Small_{model}.SM_Small_{model}", "look": look_of(told["models"][model]["look"], name), "shadow": told["models"][model]["look"] not in NO_SHADOW}
                  for model in row["models"]]
        one = {"name": name, "at": placed(k, (0.0, 0.0, 0.0)), "models": holds,
               "views": [{"name": f"{name}_large", "eye": placed(k, row["large"]["eye"]), "at": placed(k, row["large"]["at"]), "wide": row["large"]["wide"]},
                         {"name": f"{name}_game", "body": placed(k, body)}]}
        if "lamp" in row:
            one["lamp"] = LAMP | {"at": placed(k, row["lamp"]), "colour": list(LAMP["colour"]), "function": look_of("bars", name)}
        rows.append(one)
    # A QUARTER TURN lays what arrives as (right, minus up the screen) on the world's (Y, X).
    nights = [{"name": name, "moon": round(MOON * times, 4), "moon_colour": list(MOON_COLOUR), "sky": SKY, "sky_colour": list(SKY_COLOUR)} for name, times in NIGHTS]
    return {"turn": 90.0, "carries": list(CARRIES), "lights": nights, "rows": rows}


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_VILLAGE_SMALL") or fx.stop("CATACLYSM_VILLAGE_SMALL does not name the folder village_small_bake.py wrote"))
    record = folder / "small_scene.json"
    if not record.is_file():
        fx.stop(f"{record} is not there: village_small_bake.py writes it")
    told = json.loads(record.read_text())
    missing = [str(folder / file) for file, _ in PICTURES.values() if not (folder / file).is_file()] + [str(folder / f"{name}.fbx") for name in told["models"] if not (folder / f"{name}.fbx").is_file()]
    if missing:
        fx.stop(f"not there: {', '.join(missing)}")
    pictures(folder)
    materials(told["rows"], told["plain"], told["bars"])
    models(folder, told)
    (folder / "small_in_game.json").write_text(json.dumps(game_list(told), indent=1))
    unreal.log(f"Made the small scene of Death's village: {len(PICTURES)} pictures, its materials, {len(told['models'])} models, and its list.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the small scene of Death's village raised {type(error).__name__}: {error}")
        sys.exit(1)
