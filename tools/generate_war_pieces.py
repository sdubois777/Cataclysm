"""The pieces of War's battlefield in the engine: trenches, engines, camp, the plain below and their fires. Runs inside the editor:

    blender --background --factory-startup --python tools/models/war_field_export.py -- <pieces>
    python tools/run_editor_python.py --allow-rendering tools/generate_war_pieces.py

`CATACLYSM_WAR_PIECES` names the folder the first wrote, `CATACLYSM_WAR_SETS` the folder with the picture sets (`wood_colour.png` and so on, `far_colour.png`).
Everything is made again from scratch into `/Game/Models/WarField/Pieces`; the ground's own things beside it are not touched.
`CATACLYSM_WAR_PIECES_ONLY=materials` leaves pictures and models as they are and makes the materials alone.
`CATACLYSM_WAR_SIEGE_PARTS` names the folder `tools/models/war_siege_parts.py` wrote: then ONLY the moving parts of the siege's weapons and what flies from
them are made, beside the pieces and in the materials that are there.

ONE MATERIAL FOR ALL THAT STANDS, `M_War_Piece`, worn as `MI_War_wood`, `MI_War_iron` and `MI_War_camp`, each with its own three pictures. It is what
the drawings of the pieces were made with, in the same numbers (`wears` in `tools/models/war_piece_large_sheet.py`, last in the repository at commit d15988d90). `M_War_Far` is the plain below, which gives its own light.

THE FIRE IS THE BURNING GROUND'S (`generate_burning_floor.py`): its words for how a flame looks, on other cards. `M_War_Flame` and `M_War_FireSmoke` put each card
where it belongs, as large as the model is scaled. They are the only things here one sees through.
"""
from __future__ import annotations

import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import piece_import as common  # noqa: E402
from generate_burning_floor import LIFE, LOOK  # noqa: E402
from generate_ground_looks import NEVER, ONE, THREE, code, replace  # noqa: E402
from generate_void_town import finish, number, there  # noqa: E402

HERE = "/Game/Models/WarField/Pieces"
SETS = ("wood", "iron", "camp")
KINDS = ("colour", "normal", "orm")
#: The slot of a model: the material its look is made from, its pictures, and its numbers.
LOOKS = {
    "wood": ("Piece", "wood", {}),
    "iron": ("Piece", "iron", {"Iron": 1.0}),
    "camp": ("Piece", "camp", {"Hot": 1.0}),
    "far": ("Far", "far", {}),
    "flame": ("Flame", None, {"Bright": 0.62}),
    "smoke": ("FireSmoke", None, {}),
    # THE BURNING CITY: its smoke is slow and drawn out along the wind, one long streak. It hangs in the haze of the plain.
    "far_flame": ("Flame", None, {"Bright": 0.42}),
    "far_smoke": ("FireSmoke", None, {"Lives": 46.0, "Drift": 5600.0, "Most": 0.50, "Dark": 0.055, "Drawn": 3.2}),
}

#: WOOD AND COAL BURN YELLOWER than the burning ground does, which is a demon's.
FIRE = (1.0, 0.37, 0.085)
#: THE BALLS' PLACE in the wood's picture (left, low, wide, high in cm of 819.2), and what brings them to the hue of the approved row of engines: red to blue 1.38 there, 1.26 in the picture.
BALL, WARMER = (414.4, 582.8, 400.0, 90.0), (1.045, 1.0, 0.954)

#: In a corner: red its tone, green how much mud lies on it, blue how burnt it is, alpha where it glows. The pictures' third: how open to light, how rough, and a blue that is where mud splashes
#: (wood, camp), bare metal (iron) or heat (camp, where it glows).
PIECE = f"""
struct FFit {{ float Of(float X, float A, float B) {{ return saturate((X - A) / (B - A)); }} }};
FFit Fit;
float3 Open = Orm.Sample(OrmSampler, UV).rgb;
float2 Bent = Normals.Sample(NormalsSampler, UV).rg * 2 - 1;
Skin = float3(Bent, sqrt(saturate(1 - dot(Bent, Bent))));
float Glows = Mark.a * Hot;
// ON IRON mud keeps to what is rough, for its blue is taken.
float Lets = lerp(Open.b, Fit.Of(Open.g, 0.45, 0.85), Iron) * (1 - Glows);
float Mud = 0.82 * Fit.Of(Mark.g + Lets - 0.5, 0.18, 0.84);
float Coal = Fit.Of(Mark.b + 0.7 * (Lets - 0.5), 0.12, 0.75);
float3 Seen = Colour.Sample(ColourSampler, UV).rgb * Mark.r * 2 * (0.55 + 0.45 * Open.r);
float2 On = float2(UV.x, 1 - UV.y) * 819.2;
float Ball = (1 - Iron) * (1 - Hot) * step({BALL[0]:.1f}, On.x) * step({BALL[1]:.1f}, On.y) * step(On.x, {BALL[0] + BALL[2]:.1f}) * step(On.y, {BALL[1] + BALL[3]:.1f});
Seen *= lerp(1, float3{WARMER}, Ball);
Seen = lerp(Seen, float3(0.0085, 0.0078, 0.0075), Coal * lerp(0.90, 0.55, Iron));
Seen = lerp(Seen, lerp(float3(0.02035, 0.0170, 0.01395), float3(0.0737, 0.06161, 0.04823), Fit.Of(Lets, 0.25, 0.85)), Mud);
Rough = lerp(Open.g, lerp(0.58, 0.92, Fit.Of(Lets, 0.4, 0.7)), Mud);
Metal = Iron * Open.b * Mirrors * (1 - max(Mud, Coal));
float Heat = Open.b * Glows;
Glow = lerp(float3(0.60, 0.060, 0.003), float3(1.0, 0.34, 0.020), Heat) * Heat * Shine;
return Seen * Bright;
"""

#: THE PLAIN BELOW is its picture, and the haze of the far side over it. What is warm in it flickers.
FAR = """
float3 Seen = Colour.Sample(ColourSampler, UV).rgb;
float Warm = saturate((Seen.r - 1.3 * Seen.b) * 6);
float Flicker = sin(UV.x * 771 + Now * 2.1) * sin(UV.y * 409 - Now * 1.7) + 0.6 * sin((UV.x + UV.y) * 533 + Now * 3.3);
return lerp(Seen * (1 + 0.22 * Warm * Flicker), float3(0.066, 0.072, 0.083), Mark.r) * Bright;
"""

#: WHAT A CARD CARRIES, as the burning ground's words want it: `Own` its chance and its height. The engine turned the second number of every place over, and the file has it turned already.
#: `Luck` is another number for each fire, so that no two burn alike.
CARD = """
float2 Own = float2(frac(Card.x + Luck), Card.y * 100), More = float2(0, 0);
"""
#: Where a card stands: at its foot, turned to the eye.
STANDS_AT = """
float3 Origin = Where - X * At.x - Y * At.y - Z * At.z;
float Broad = length(X), High3 = length(Z);
float3 Feet = Origin + X * Foot.x * 100 + Y * Foot.y * 100;
float High = 1 - UV.y;
"""

#: A FLAME 50 to 90 cm high: it leans half toward the camera's own up, or the camera, which looks down by 60 degrees, would see it half as high.
FLAME_STANDS = CARD + LIFE + STANDS_AT + """
float Grows = 0.55 + 0.50 * smoothstep(0.0, 0.5, Age);
float Wide = (30 + 14 * I) * Broad * Grows * (H < 0.5 ? -1.0 : 1.0), Tall = Own.y * (0.75 + 0.40 * J) * High3 * Grows;
float3 Up = normalize(float3(0, 0, 1) + 1.1 * ResolvedView.ViewUp), Side = ResolvedView.ViewRight;
float3 Put = Feet + (X * (I - 0.5) + Y * (H - 0.5)) * 8 + Side * ((UV.x - 0.5) * Wide + (J - 0.5) * 0.35 * Tall * High) + Up * (High * Tall);
return Put - Where;
"""
FLAME_LOOKS = CARD + LOOK

SMOKE_AGE = CARD + """
float T = Now / Lives + Own.x, Which = floor(T), Age = T - Which;
float H = frac(sin(fmod(Which, 977.0) * 12.9898 + Own.x * 78.233) * 43758.5453), I = frac(H * 7.13);
"""
#: THIN SMOKE: a sheet leaves the flames every `Lives` / 6 seconds, goes `Drift` cm one way with the wind, widens, and is gone before it is 290 cm up. `Drawn` makes it longer than it is high.
SMOKE_STANDS = SMOKE_AGE + STANDS_AT + """
float Wide = (38 + 105 * Age) * Broad, Turn = ((H - 0.5) * 1.6 + (I < 0.5 ? -0.5 : 0.5) * Age) / Drawn;
float2 Place = float2((UV.x - 0.5) * Drawn, High - 0.5) * Wide;
Place = float2(Place.x * cos(Turn) - Place.y * sin(Turn), Place.x * sin(Turn) + Place.y * cos(Turn));
// THE WIND goes to the right and a little away, as the smoke over the approved city.
float3 Along = float3(0.30, 0.95, 0) * Drift * pow(Age, 1.25);
float3 Put = Feet + Along + float3(0, 0, (30 + 175 * Age) * High3) + ResolvedView.ViewRight * Place.x + ResolvedView.ViewUp * Place.y;
return Put - Where;
"""
SMOKE_LOOKS = SMOKE_AGE + """
float2 C = UV - 0.5;
float Torn = Noise.Sample(NoiseSampler, UV * 0.55 + float2(Own.x * 3.7 + H, I - 0.10 * Age)).r, Broadly = Noise.SampleLevel(NoiseSampler, UV * 0.3 + float2(H, 0.07 * Age + I), 2).r;
float Round = smoothstep(0.5, 0.08, length(C) + 0.22 * (0.5 - Broadly));
Cover = Most * Round * smoothstep(0.22, 0.75, 0.5 * Torn + 0.5 * Broadly) * smoothstep(0.0, 0.14, Age) * pow(1 - Age, 1.3);
return Dark * lerp(float3(0.85, 0.86, 0.90), float3(1.25, 1.22, 1.20), Torn);
"""


def begun(name: str, **more):
    made = fx.create(f"M_War_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in ({"used_with_instanced_static_meshes": True} | more).items():
        fx.set_and_check(made, key, value)
    return made, fx.Graph(made)


def picture(g, name: str, which: str, kind: str):
    samplers = unreal.MaterialSamplerType
    sampler = {"colour": samplers.SAMPLERTYPE_COLOR, "normal": samplers.SAMPLERTYPE_NORMAL, "orm": samplers.SAMPLERTYPE_LINEAR_COLOR}[kind]
    return g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=there(f"{HERE}/T_War_{which}_{kind}"), sampler_type=sampler)


def mark_of(g):
    colour = g.node(unreal.MaterialExpressionVertexColor)
    return g.pair(colour, (colour, "A"))


def piece():
    made, g = begun("Piece")
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Mark": mark_of(g), "Colour": picture(g, "Colour", "wood", "colour"), "Normals": picture(g, "Normals", "wood", "normal"),
             "Orm": picture(g, "Orm", "wood", "orm")}
    # MIRRORS: how much of the picture's metal the game shows: with all of it iron was black under this sky. SHINE: half of what the drawings have, the engine doubles what glows.
    asked |= {name: number(g, name, value) for name, value in {"Iron": 0.0, "Hot": 0.0, "Mirrors": 0.38, "Shine": 0.85, "Bright": 1.0}.items()}
    seen = code(g, PIECE, asked, THREE, (("Skin", THREE), ("Rough", ONE), ("Metal", ONE), ("Glow", THREE)))
    finish(g, made, {(seen, "return"): "BASE_COLOR", (seen, "Skin"): "NORMAL", (seen, "Rough"): "ROUGHNESS", (seen, "Metal"): "METALLIC", (seen, "Glow"): "EMISSIVE_COLOR"}, 0.3)
    return made


def far():
    made, g = begun("Far", shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    # Half of the picture's own light, as the embers.
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Mark": mark_of(g), "Colour": picture(g, "Colour", "far", "colour"), "Now": g.node(unreal.MaterialExpressionTime), "Bright": number(g, "Bright", 0.5)}
    finish(g, made, {code(g, FAR, asked, THREE): "EMISSIVE_COLOR"}, None)
    return made


def burns(name: str, stands: str, looks: str, numbers: dict, more):
    """A card that faces the eye, one sees through it, and nothing lights it. `more` are the inputs of its look alone."""
    made, g = begun(name, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    fx.set_and_check(made, "use_translucency_vertex_fog", False)
    places = {"UV": 0, "Card": 1, "Foot": 2}
    both = {word: g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=index) for word, index in places.items()}
    both |= {"Now": g.node(unreal.MaterialExpressionTime), "Luck": g.node(unreal.MaterialExpressionPerInstanceRandom)} | {word: number(g, word, value) for word, value in numbers.items()}
    # BEFORE THE CORNERS MOVED, or the movement would feed itself.
    where = g.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    own = {"Where": where, "At": g.node(unreal.MaterialExpressionPreSkinnedPosition), "X": common.axis(g, 1, 0, 0), "Y": common.axis(g, 0, 1, 0), "Z": common.axis(g, 0, 0, 1)}
    g.out(code(g, stands, both | own, THREE), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    del both["Foot"]
    look = code(g, looks, both | more(g), THREE, (("Cover", ONE),))
    g.out(g.times((look, "return"), number(g, "Bright", 1.0)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # WHERE THE GROUND CUTS A CARD, the cut is not seen.
    near = g.node(unreal.MaterialExpressionDepthFade, fade_distance_default=10.0)
    g.out(g.times((look, "Cover"), near), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def noise(g):
    found = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    return g.node(unreal.MaterialExpressionTextureObject, texture=found, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)


def materials() -> None:
    for look in LOOKS:
        replace(f"{HERE}/MI_War_{look}")
    for which in ("Piece", "Far", "Flame", "FireSmoke"):
        replace(f"{HERE}/M_War_{which}")
    made = {"Piece": piece(), "Far": far(),
            "Flame": burns("Flame", FLAME_STANDS, FLAME_LOOKS, {"BornAt": -100.0, "ClosesAt": NEVER}, lambda g: {"Hostile": number(g, "Hostile", 0.0), "Fire": g.triple(*FIRE), "Noise": noise(g)}),
            "FireSmoke": burns("FireSmoke", SMOKE_STANDS, SMOKE_LOOKS, {"Lives": 6.5, "Drift": 150.0, "Most": 0.26, "Dark": 0.15, "Drawn": 1.0}, lambda g: {"Noise": noise(g)})}
    for look, (parent, which, numbers) in LOOKS.items():
        one = fx.create(f"MI_War_{look}", HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, made[parent])
        for parameter, kind in (("Colour", "colour"), ("Normals", "normal"), ("Orm", "orm"))[: 0 if which is None else 1 if which == "far" else 3]:
            fx.LIBRARY.set_material_instance_texture_parameter_value(one, parameter, there(f"{HERE}/T_War_{which}_{kind}"))
        for key, value in numbers.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(one, key, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, key) - value) > 1e-3:
                fx.stop(f"MI_War_{look}: {key} did not take {value}")
        fx.save(one)
        unreal.log(f"WAR PIECE LOOK {look}: {parent} {numbers or ''}")


def model(folder: pathlib.Path, name: str, told: dict) -> None:
    moves = told["kind"] == "Fire"
    # SMOKE goes out of the box its cards were made with, as far as the wind takes it.
    reach = None if not moves else (600.0, 1300.0, 120.0) if name == "far_fire" else (190.0, 230.0, 30.0)
    common.model(HERE, folder / f"{name}.fbx", f"SM_War_{name}", told, {f"war_{slot}": f"{HERE}/MI_War_{slot}" for slot in told["slots"]}, "WAR PIECE", 3 if moves else 1, reach, 30.0 if name == "far_end" else 1.0)


def siege_parts(folder: pathlib.Path) -> None:
    missing = [name for name in ("MI_War_wood", "MI_War_iron", "MI_War_camp") if not unreal.EditorAssetLibrary.does_asset_exist(f"{HERE}/{name}")]
    if missing:
        fx.stop(f"not there, so the pieces themselves come first: {', '.join(missing)}")
    common.models(folder / "war_siege_parts.json", model, "WAR PIECE")
    unreal.log("WAR PIECES: DONE.")


def build() -> None:
    if os.environ.get("CATACLYSM_WAR_SIEGE_PARTS"):
        siege_parts(pathlib.Path(os.environ["CATACLYSM_WAR_SIEGE_PARTS"]))
        return
    whole = os.environ.get("CATACLYSM_WAR_PIECES_ONLY") != "materials"
    if whole:
        folder = pathlib.Path(os.environ.get("CATACLYSM_WAR_PIECES") or fx.stop("CATACLYSM_WAR_PIECES does not name the folder of the pieces"))
        place = pathlib.Path(os.environ.get("CATACLYSM_WAR_SETS") or fx.stop("CATACLYSM_WAR_SETS does not name the folder of the pictures"))
        wanted = (*((which, kind) for which in SETS for kind in KINDS), ("far", "colour"))
        missing = [f"{which}_{kind}.png" for which, kind in wanted if not (place / f"{which}_{kind}.png").is_file()] + ([] if (folder / "war_pieces.json").is_file() else ["war_pieces.json"])
        if missing:
            fx.stop(f"not there: {', '.join(missing)}")
        for which, kind in wanted:
            common.picture(HERE, place / f"{which}_{kind}.png", f"T_War_{which}_{kind}", kind, "WAR PIECE")
    materials()
    if whole:
        common.models(folder / "war_pieces.json", model, "WAR PIECE")
    unreal.log("WAR PIECES: DONE.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the pieces of War's battlefield raised {type(error).__name__}: {error}")
        sys.exit(1)
