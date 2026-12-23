"""Build the dry materials of Death's signs and put them on their models. Runs inside the editor, from Unreal 5.9 on:

    python tools/run_editor_python.py --allow-rendering tools/generate_death_signs.py

NOT RUN YET (2026-12-23). `--allow-rendering` is required from 5.9: without a renderer it refuses to compile a material. THE MODELS COME FIRST:
`tools/models/skill_import.py` brings them and their one set of pictures into `MODELS`; without them this stops and says which is missing. It
puts its materials on copies of them in `/Game/Effects/Meshes`, so run this again after every such import.

It makes `M_Death_Body`, the rime and the grey rot laid over an enemy, and for every sign in `SIGNS` its material `M_Death_*`, and replaces
what it built before. The game is to place the signs as it places the Void's forms: each is told once when it comes, how long it lasts and how
large it is, and its material works out the rest from the time. The seven numbers are the same: late, seconds, its own number, length, size,
bend, see through.

WHAT THE MODELS SAY (`tools/models/death_shapes.py`): the second picture place holds how far a corner is from the fixed end, and the number of
its piece plus a random share. All pieces of one model lie at the same place, and the material moves them apart. The third picture is
roughness, shade and COVER, where there is cloth at all.

DRY AND DULL, the opposite of the Void's wet black: rough, no highlight, no light of its own. A little of its own colour is added (`Lift`), so
that bone and linen are still seen on a dark floor. There is no blue in them: the cold light belongs to eyes, edges and souls.

NOTHING FADES AS A WHOLE. A bone sinks back, joint after joint; linen lets go of the arm, falls and goes to threads.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import MESHES, NEVER, ONE, THREE, code, replace  # noqa: E402

FOUR = unreal.CustomMaterialOutputType.CMOT_FLOAT4
SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER, "Lift": 0.10}
MODELS, PICTURES = "/Game/Models/DeathThings", "T_Death_Things_"

#: HOW FAR THROUGH ITS LIFE IT IS. `When` is how late it comes, how long it lasts and its own number; 0 lasts until it is closed.
AGE = """
const float ClosingSeconds = 0.45;
float t = Now - BornAt - When.x;
float Left = min(When.y > 0 ? When.y - t : 1e9, ClosesAt + ClosingSeconds - Now);
float Seed = When.z;
"""
#: BONES BREAK OUT OF THE FLOOR JOINT AFTER JOINT along X. Each joint has a place of its own and is pushed up a little too far and back; each bone lies
#: straight between two joints. The first joint stays under the floor, the last is the point. `Shape` is the way's length, a bone's
#: thickness, and how high the point stands, in cm.
RISE = AGE + """
float k = min(floor(Piece.y), 2);
const float Heights[4] = {-0.22, 0.62, 0.30, 1.0};
float3 Joint[2];
[loop] for (int i = 0; i < 2; ++i)
{
    int j = (int)k + i;
    float3 Lot = frac(sin(float3(j * 12.9 + Seed * 78.2, j * 39.3 + Seed * 11.1, j * 73.1 + Seed * 45.7)) * 43758.5453) - 0.5;
    float r = saturate((t - 0.055 * j) / 0.10) - 1;
    float Up = (1 + 2.4 * r * r * r + 1.4 * r * r) * smoothstep(0.0, 0.26, Left - 0.055 * (3 - j));
    float High = Heights[j] * Shape.z * (1 + 0.3 * Lot.x);
    Joint[i] = float3((j + (j == 3 ? 0.0 : 0.35 * Lot.y)) * Shape.x / 3, Lot.z * 0.16 * Shape.x * (j == 3 ? 0.0 : 1.0), lerp(-1.6 * Shape.y, High, Up));
}
float3 Way = Joint[1] - Joint[0];
float Long = max(length(Way), 1);
float3 D = Way / Long, Beside = normalize(cross(float3(0, 0, 1), D)), Above = cross(D, Beside);
float Fat = Shape.y / 13 * (1 - 0.14 * k);
// THE HEADS KEEP THEIR LENGTH when the shaft is drawn long, so that they stay round.
float Shaft = saturate((P.x - 12) / 76);
float At = P.x < 12 ? P.x * Fat : P.x > 88 ? Long - (100 - P.x) * Fat : lerp(12 * Fat, Long - 12 * Fat, Shaft);
// IT TREMBLES as it breaks through and then stands quite still.
float Shake = 1.6 * exp(-14 * max(t - 0.055 * k, 0)) * sin(Now * 90 + k * 2);
float3 To = Joint[0] + D * At + (Beside * (P.y + Shake) + Above * P.z) * Fat;
Bent = D * N.x + Beside * N.y + Above * N.z;
Told = float4(See, t, 0, To.z);
return To - P;
"""
#: STRIPS OF LINEN HANG FROM AN ARM that lies along X. They fall open from above, swing slowly, each to its own beat, and lag behind the
#: arm the more the further down they are. THE ARM TURNS WITH ITS BONE AND THE LINEN STILL HANGS TO THE FLOOR: `Fall` and `East` are the world's down and
#: its X, seen from the model. `Shape` is their length, their width, and how far they lean toward the world's Y, in radians.
HANG = AGE + """
float k = min(floor(Piece.y), 2), Across = P.x / 10, Down = Piece.x;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453) - 0.5;
float Open = saturate((t - 0.05 * k) / 0.3);
Open = Open * Open * (3 - 2 * Open);
float Long = Shape.x * (0.8 + 0.5 * Lot.x) * lerp(0.12, 1, Open), Wide = Shape.y * (0.85 + 0.5 * Lot.y);
// IT FALLS OPEN AND SWINGS ON, less and less; after that only the air moves it.
float Swing = 0.55 * exp(-2.6 * max(t, 0)) * sin(7.5 * t + k) + 0.13 * sin(Now * 1.7 + Seed * 6.28 + k * 2.1) + Shape.z;
float3 Here = 0, Step = 0;
// WHICH WAY A STRIP FACES IS FIXED IN THE ROOM and not taken from the arm: of an arm that hangs nearly straight down, as at rest, no level
// direction could be taken that does not jump as it swings.
float3 Up = -normalize(Fall), Level = normalize(East), Square = cross(Up, Level);
float Lean = 0, Side = 0;
const int Steps = 8;
[loop] for (int i = 0; i < Steps; ++i)
{
    float u = (i + 0.5) / Steps * Down;
    Lean = Swing * (0.35 + 0.65 * u) + 0.30 * u * sin(Now * 3.1 - 5 * u + Seed * 9 + k * 1.3);
    Side = 0.10 * sin(Now * 1.3 + k * 2.6 + Seed * 4 - 2 * u);
    Step = float3(sin(Side), sin(Lean) * cos(Side), -cos(Lean) * cos(Side));
    Here += Step * Long * Down / Steps;
}
// IT TWISTS toward its lower end and is bent across like a gutter.
float Twist = (0.5 + Lot.x) * 1.1 * Down + 0.25 * sin(Now * 1.1 + k * 3) * Down;
float3 Flat = normalize(float3(cos(Twist), sin(Twist), 0)), Out = normalize(cross(Flat, Step));
// AT ITS END it lets go of the arm and falls.
float Gone = saturate((ClosingSeconds - Left) / ClosingSeconds);
float3 To = Here + Flat * Across * Wide + Out * (0.06 * Wide * (1 - 4 * Across * Across)) - float3(0, 0, 1) * 490 * pow(Gone * ClosingSeconds, 2);
To = float3((k - 1) * Shape.y * 1.25 + Lot.z * 6, 0, 0) + Level * To.x + Square * To.y + Up * To.z;
Bent = normalize(Out + Flat * 0.45 * Across);
Bent = Level * Bent.x + Square * Bent.y + Up * Bent.z;
Told = float4(See, t, Down, Gone);
return To - P;
"""
#: WHAT BOTH SKINS BEGIN WITH: the pictures, and their bumps turned into the world from the screen, because the corners have moved and the
#: model's own directions no longer fit. As in the Void's `FLESH_SKIN`, without its shine.
DRY = """
float2 Ux = DDX(UV), Uy = DDY(UV);
float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).rgb, Skins = Colour.SampleGrad(ColourSampler, UV, Ux, Uy).rgb * Of.g;
float2 Bump = Normals.SampleGrad(NormalsSampler, UV, Ux, Uy).rg * 2 - 1;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N), A = cross(Py, Nn), B = cross(Nn, Px);
float3 T = A * Ux.x + B * Uy.x, S = A * Ux.y + B * Uy.y;
float Most = sign(dot(Px, A)) / sqrt(max(max(dot(T, T), dot(S, S)), 0.0000000001));
Skin = normalize((T * Bump.x + S * Bump.y) * Most + Nn * sqrt(saturate(1 - dot(Bump, Bump))) + Nn * 0.0001);
Rough = max(Of.r, 0.7);
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots || Told.y <= 0 ? 0 : 1;
float Grain = Noise.SampleGrad(NoiseSampler, UV * 7, Ux * 7, Uy * 7).r;
"""
BONE_SKIN = DRY + """
// BLACK EARTH STICKS TO IT, the more the nearer the floor.
Skins = lerp(Skins, float3(0.018, 0.014, 0.011), saturate(1.1 - Told.w / 22) * smoothstep(0.35, 0.6, Grain + 0.1));
Glow = Skins * Lift;
return Skins;
"""
LINEN_SKIN = DRY + """
// THE PICTURE TEARS IT. As it falls it goes to threads: the gaps between them widen until nothing is left.
float Threads = 0.5 + 0.5 * sin(UV.x * 520);
Cover *= Of.b > 0.5 && Grain * 0.6 + 0.4 * Threads > Told.w * 1.05 ? 1 : 0;
Glow = Skins * Lift;
return Skins;
"""
#: RIME AND GREY ROT, laid over an enemy's own material: one material for both, because a body has one place for such a layer. Everything is measured
#: on the body AS ITS MODEL WAS MADE, before its bones move it, so that the rime stays on the shin that is lifted and the rot stays at its wound.
#: `Bottom` and `Tall` are where the model's feet are and how tall it is, `Wound` and `RotCm` the wound's middle and how far the rot reaches.
#: RIME climbs from `RimeWas` to `RimeTo` (a share of the height; 0 is none) and at its end cracks off, plate after plate. ROT creeps out from its
#: wound, and at its end falls to dust.
BODY = """
float2 Flat = P.xz / 34 + P.y * float2(0.011, 0.007), Other = P.yz / 21 + P.x * float2(0.009, 0.013);
float A = Noise.Sample(NoiseSampler, Flat).r, B = Noise.Sample(NoiseSampler, Other).r, C = Noise.Sample(NoiseSampler, Flat * 3.7 + 0.4).r;
float Up = (P.z - Bottom) / max(Tall, 1);
// THE EDGE IS IN NEEDLES that point upward, longer and shorter.
float Needles = Noise.Sample(NoiseSampler, float2(P.x + P.y, P.z * 0.16) / 9).r;
float Climbs = saturate((Now - RimeFrom) / 0.35);
float Reach = lerp(RimeWas, RimeTo, 1 - (1 - Climbs) * (1 - Climbs));
float In = (Reach - Up) * Tall / 9 + (Needles - 0.5) * 2.2;
float Rime = Reach > 0.001 ? smoothstep(0.0, 0.5, In) : 0;
// PLATES: what lies between two steps of the noise breaks off as one piece.
float2 Broad = float2(P.x + 0.6 * P.y, P.z) / 60;
float Plate = frac(floor(Noise.Sample(NoiseSampler, Broad).r * 11) * 0.379 + floor(Noise.Sample(NoiseSampler, Broad + 0.47).r * 11) * 0.617);
Rime *= Plate < saturate((Now - RimeEnds) / 0.45) * 1.01 ? 0 : 1;
float Crust = saturate(0.45 + 0.8 * (C - 0.5) + 0.5 * (A - 0.4));
float Crack = smoothstep(0.90, 0.98, 1 - abs(2 * B - 1));
// THICK AT THE FEET, and toward its edge only in patches, through which the body is seen.
float Thick = saturate(1 - Up / max(Reach, 0.02));
float RimeCover = Rime * smoothstep(0.0, 0.35, Crust + 0.9 * Thick - 0.42) * lerp(0.55, 0.92, Crust) * lerp(1, 0.35, Crack);
float3 RimeColour = lerp(float3(0.105, 0.102, 0.092), float3(0.37, 0.375, 0.36), Crust * Crust);
// THE ROT.
float3 Off = P - Wound;
float Far = length(Off), Creeps = saturate((Now - RotFrom) / 0.7);
float Wide = RotCm * (1 - (1 - Creeps) * (1 - Creeps));
float Rot = RotCm > 0.1 ? smoothstep(0.0, 0.45, (Wide - Far) / max(RotCm, 1) + (A - 0.5) * 0.75) : 0;
// BLACK VEINS RUN OUT FROM THE WOUND, beyond the grey.
float3 Way = Off / max(Far, 0.1);
float Vein = 1 - abs(2 * Noise.Sample(NoiseSampler, Way.xz * 0.24 + Way.y * 0.13 + Far * 0.0075 + (A - 0.5) * 0.16 + (B - 0.5) * 0.10).r - 1);
Vein = RotCm > 0.1 ? smoothstep(0.90, 0.97, Vein) * saturate((Wide * 1.55 - Far) / max(RotCm * 0.5, 1)) : 0;
float Dust = saturate((Now - RotEnds) / 0.5);
float Left = Dust > 0 ? smoothstep(0.0, 0.08, C * 0.6 + B * 0.4 - Dust * 1.1) : 1;
float RotCover = max(Rot * 0.88, Vein * 0.95) * Left;
float3 RotColour = lerp(float3(0.050, 0.048, 0.044), float3(0.150, 0.146, 0.134), A) * lerp(0.35, 1, saturate(Far / max(RotCm * 0.55, 1)));
RotColour = lerp(RotColour, float3(0.006, 0.006, 0.006), Vein);
// RIME LIES ON TOP, raised; the rot is sunk in.
Cover = max(RimeCover, RotCover);
float On = saturate(RimeCover / max(Cover, 0.001));
float High = 0.9 * Crust * Rime - 1.6 * Rot * Left * (1 - 0.5 * saturate(Far / max(RotCm, 1))) - 0.5 * Vein;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N);
float3 Ax = cross(Py, Nn), Bx = cross(Nn, Px);
float Area = dot(Px, Ax);
Skin = normalize(abs(Area) * Nn - sign(Area) * (DDX(High) * Ax + DDY(High) * Bx) + Nn * 0.0000001);
Rough = lerp(0.95, 0.7, On);
float3 Skins = lerp(RotColour, RimeColour, On);
Glow = Skins * Lift;
return Skins;
"""
BODY_SCALARS = {"Bottom": 0.0, "Tall": 180.0, "RimeWas": 0.0, "RimeTo": 0.0, "RimeFrom": 0.0, "RimeEnds": NEVER, "RotCm": 0.0, "RotFrom": 0.0,
                "RotEnds": NEVER, "Lift": 0.06}
#: The model it is put on, what moves it, its skin, and whether both sides are drawn.
SIGNS = {"Bones": ("SM_Death_bones", RISE, BONE_SKIN, False), "Linen": ("SM_Death_linen", HANG, LINEN_SKIN, True)}
LOOKS = (("Glow", THREE), ("Skin", THREE), ("Rough", ONE), ("Cover", ONE))


def turned(g, source, to_the_world: bool):
    """A direction from the model's own axes to the world's, or back."""
    world, own = (unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE)
    to_world, to_own = unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD, unreal.MaterialVectorCoordTransform.TRANSFORM_INSTANCE
    made = g.node(unreal.MaterialExpressionTransform, transform_source_type=own if to_the_world else world,
                  transform_type=to_world if to_the_world else to_own)
    g.wire(source, made, "")
    return made


def carried(g, source):
    """Worked out at the corners and carried to the pixels."""
    made = g.node(unreal.MaterialExpressionVertexInterpolator)
    g.wire(source, made, "")
    return made


def found(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def picture(g, texture, kind: str):
    return g.node(unreal.MaterialExpressionTextureObject, texture=texture, sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))


def material(name: str, moves: str, skin: str, both_sides: bool, noise):
    replace(f"{fx.MATERIALS}/M_Death_{name}")
    made = fx.create(f"M_Death_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", both_sides)
    g = fx.Graph(made)
    when, shape = (g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=at,
                          const_default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)) for at in (0, 3))
    now = g.node(unreal.MaterialExpressionTime)
    numbers = {key: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=key, default_value=value) for key, value in SCALARS.items()}
    its = code(g, moves, {
        "Piece": g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1), "When": when, "Shape": shape,
        "Now": now, "BornAt": numbers["BornAt"], "ClosesAt": numbers["ClosesAt"],
        "See": g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=6, const_default_value=0.0),
        "P": g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                    local_origin=unreal.LocalPositionOrigin.INSTANCE),
        "Fall": turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, -1.0, 0.0)), False),
        "East": turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 0.0, 0.0, 0.0)), False),
        "N": turned(g, g.node(unreal.MaterialExpressionVertexNormalWS), False)}, THREE, (("Bent", THREE), ("Told", FOUR)))
    look = code(g, skin, {
        "N": carried(g, turned(g, (its, "Bent"), True)), "Told": carried(g, (its, "Told")), "UV": g.node(unreal.MaterialExpressionTextureCoordinate),
        "Lift": numbers["Lift"], "Colour": picture(g, found(f"{MODELS}/{PICTURES}colour"), "COLOR"),
        "Normals": picture(g, found(f"{MODELS}/{PICTURES}normal"), "NORMAL"),
        "Mask": picture(g, found(f"{MODELS}/{PICTURES}rough_shade_cover"), "MASKS"),
        "Where": g.node(unreal.MaterialExpressionWorldPosition,
                        world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
        "Noise": picture(g, noise, "MASKS")}, THREE, LOOKS)
    g.out(turned(g, (its, "return"), True), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS),
                       ("Cover", unreal.MaterialProperty.MP_OPACITY_MASK)):
        g.out((look, out), where)
    g.out(g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def body(noise) -> None:
    replace(f"{fx.MATERIALS}/M_Death_Body")
    made = fx.create("M_Death_Body", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # LIT BY THE ROOM, or white frost would shine in the dark. The cheaper of the two ways to light it; what it costs has to be measured.
    fx.set_and_check(made, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    g = fx.Graph(made)
    wound = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Wound", default_value=unreal.LinearColor(0.0, 0.0, 120.0, 0.0))
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(wound, only, "")
    asked = {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value) for name, value in BODY_SCALARS.items()}
    look = code(g, BODY, asked | {
        "Now": g.node(unreal.MaterialExpressionTime), "Wound": only,
        "P": carried(g, g.node(unreal.MaterialExpressionPreSkinnedPosition)), "N": g.node(unreal.MaterialExpressionVertexNormalWS),
        "Where": g.node(unreal.MaterialExpressionWorldPosition,
                        world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
        "Noise": picture(g, noise, "MASKS")}, THREE, LOOKS)
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS),
                       ("Cover", unreal.MaterialProperty.MP_OPACITY)):
        g.out((look, out), where)
    g.out(g.number(0.15), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def dress(name: str, model: str, look) -> None:
    """A copy of the model beside the other effects' models, which is where the game looks and what the packaged game takes with it."""
    found(f"{MODELS}/{model}")
    replace(f"{MESHES}/SM_Death_{name}")
    shape = unreal.EditorAssetLibrary.duplicate_asset(f"{MODELS}/{model}", f"{MESHES}/SM_Death_{name}") or fx.stop(f"{model} was not copied")
    # A SCRIPT RUN HAS NO INSTANCE of this subsystem (Unreal 5.9); the class's own object answers as well.
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    rows = meshes.get_num_uv_channels(shape, 0)
    if rows != 2:
        fx.stop(f"{model} has {rows} rows of picture places and not 2, so its pieces would not come apart")
    for part in range(len(shape.static_materials)):
        shape.set_material(part, look)
    fx.save(shape)


def build() -> None:
    noise = found(f"{fx.TEXTURES}/T_FX_Noise")
    for name, (shape, moves, skin, both_sides) in SIGNS.items():
        dress(name, shape, material(name, moves, skin, both_sides, noise))
    body(noise)
    unreal.log(f"Built {len(SIGNS)} of Death's signs, and the rime and rot of a body.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building Death's signs raised {type(error).__name__}: {error}")
        sys.exit(1)
