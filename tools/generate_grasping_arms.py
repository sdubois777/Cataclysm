"""Build the material of the arms of Grasping Tentacles, `M_Void_GraspingArm`. Runs inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_grasping_arms.py

THE MODEL AND THE SKIN ARE THE VOID'S ARM's (`generate_void_forms.py`), and neither is changed here. New is only where its corners go: that form stands up, bends or
winds by the time alone, and these arms lie on the floor, grab and slip off by their rule's clock. So `CataclysmGraspingArms.cpp` works out ten points for each arm and
tells them to it as its custom primitive data, and this material lays the arm along a smooth line through them.
"""
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import generate_void_forms as forms  # noqa: E402
from generate_ground_looks import MESHES, ONE, THREE, code, replace  # noqa: E402

NAME = "GraspingArm"
#: WHAT EACH ARM IS TOLD, IN THIS ORDER: `UCataclysmGraspingArms::Tell`. The root lies always equally deep.
POINTS, ROOT_DEEP = 10, 12.0
NUMBERS = (*(f"{axis}{point}" for point in range(1, POINTS) for axis in "XYZ"), "Rooted", "Middled", "Looks", "Owns", *(f"Went{point}" for point in range(3, POINTS, 2)), "Spare")
#: THREE SHARES IN ONE NUMBER, OR A PLACE IN QUARTERS OF A CENTIMETRE: `ThreeInOne` and `TwoInOne` in `CataclysmGraspingArms.cpp`.
THICKEST = 32.0
PACKED = {"Three(v)": "(fmod(floor((v) / float3(1, 256, 65536)), 256) / 255)", "Went(v)": "((Three(v) * 255 - 127) / 4)", "Two(v)": "(float2(fmod(v, 4096), floor((v) / 4096)) / 4 - 512)",
          "Thick": f"(Three(Looks).x * {THICKEST})", "Alive": "Three(Looks).y", "See": "Three(Looks).z", "Seed": "Three(Owns).x", "Winds": "Three(Owns).y"}
#: BRIGHTER WET LIGHTS than the player's arms have: these lie on a dark floor and must be seen there from the game's camera.
SHEEN = 0.85

READ = "\n".join(f"#define {name} Told{at // 4}.{'xyzw'[at % 4]}" for at, name in enumerate(NUMBERS)) + "\n"
READ += "".join(f"#define {name} {text}\n" for name, text in PACKED.items())
#: THESE NAMES END WITH THE NODE: all nodes of a material stand in one file.
FORGET = "".join(f"#undef {name}\n" for name in (*NUMBERS, *(name.split("(")[0] for name in PACKED)))
PLACES = f"float3 At[{POINTS}] = {{float3(Two(Rooted), {-ROOT_DEEP}), " + ", ".join(f"float3(X{k}, Y{k}, Z{k})" for k in range(1, POINTS)) + "};\n"
#: HOW FAR EACH POINT WENT since the last picture: every second one is told, those between lie half way.
MOVED = f"float3 Gone[{POINTS}] = {{0 * At[0], 0 * At[0], " + ", ".join(
    f"Went(Went{k})" if k % 2 else f"0.5 * (Went(Went{k + 1})" + (f" + Went(Went{k - 1}))" if k > 2 else ")") for k in range(2, POINTS)) + "};\n"
#: `FCataclysmGraspingArm::HalfThickAt` is the same but for the wet lumps.
FAT = """
float Fat = max(0.5 * Thick * (0.9 * pow(saturate(1 - s), 0.5) + 0.1), max(2.0, 1.5 / Drawn));
Fat *= sqrt(saturate((1 - s) / 0.03 + 0.02)) * (1 + 0.07 * sin(s * 19 + Seed * 9) + 0.05 * sin(s * 43 + Seed * 23)) / 10;
"""
LAID = READ + PLACES + MOVED + """
if (UV.x > 5.5)
{
    // THE ROUND HOLE of the Void's arm and its pieces of the floor: these come out of a crack, which is a model of its own.
    Bent = N;
    Before = -P;
    On = 0;
    Told = float4(1, 0, 0, 0);
    return -P;
}
float s = UV.y;
""" + FAT + """
// A SUCKER'S OWN SIZE ALONG THE ARM IS KEPT, however far the arm is stretched there: `Fast` is how many cm one share of its length is.
float Off = UV.x > 1.5 ? (P.x - s * 100) * Fat : 0, Fast = 260;
float3 Here = 0, Moved = 0, D = float3(0, 0, 1);
[loop] for (int Pass = 0; Pass < 2; ++Pass)
{
    float u = clamp(s + Off / Fast, 0, 0.9999) * (""" + str(POINTS - 1) + """);
    int i = (int)u;
    float f = u - i;
    float3 B = At[i], C = At[i + 1], A = i > 0 ? At[i - 1] : 2 * B - C, E = i < """ + str(POINTS - 2) + """ ? At[i + 2] : 2 * C - B;
    float3 K1 = 0.5 * (C - A), K2 = A - 2.5 * B + 2 * C - 0.5 * E, K3 = 0.5 * (E - A) + 1.5 * (B - C);
    Moved = lerp(Gone[i], Gone[i + 1], f);
    Here = B + f * (K1 + f * (K2 + f * K3));
    D = K1 + f * (2 * K2 + f * 3 * K3);
    Fast = max(length(D) * (""" + str(POINTS - 1) + """), 60);
    D = normalize(D + float3(0, 0, 0.0001));
}
// ITS SUCKERS LOOK DOWN where it lies, and turn out to the side toward the tip so that some are seen; where it winds they look at what it holds.
float2 Way = normalize(D.xy + 0.05 * (At[2].xy - At[0].xy) / max(length(At[2].xy - At[0].xy), 1) + float2(0.0001, 0));
float3 Inner = float3(Way * D.z, -dot(Way, D.xy));
float Round = Winds * smoothstep(0.2, 0.36, s);
Inner = lerp(Inner, normalize(float3(Two(Middled) - Here.xy, 0.001)), Round);
Inner = normalize(Inner - D * dot(Inner, D) + float3(0.0001, 0, 0));
float Twist = (Seed < 0.5 ? -1 : 1) * 1.25 * smoothstep(0.1, 0.8, s) * (1 - Round);
float3 Beside = normalize(cross(-Inner, D)), Above = cross(D, Beside);
float Ct = cos(Twist), St = sin(Twist);
float3 Turned = Beside * Ct + Above * St;
Above = Above * Ct - Beside * St;
Beside = Turned;
float3 Out = (Beside * P.y + Above * P.z) * Fat;
// A SLACK ARM LIES FLAT under its own weight.
Out.z *= lerp(0.72, 1, saturate(Alive + Round));
Bent = D * N.x + Beside * N.y + Above * N.z;
On = float2(UV.x < 1.5 ? UV.x * 2 : UV.x, s * 260 / 34);
Told = float4(See, 1, UV.x < 1.5 ? 0 : UV.x, UV.x < 1.5 ? saturate(-P.z / 10) : s);
// WHERE IT WAS ONE PICTURE AGO. Told nothing, the engine takes it for still, and its smoothing over several pictures tears it into dots.
Before = Here - Moved + Out - P;
return Here + Out - P;
""" + FORGET
#: DULL AND STILL while it can hold nobody: its lights go out and it is grey and dry, so that one sees that it is harmless.
ENDS = "return Skins;\n"
DULL = """
Glow *= lerp(0.10, 1, Alive);
Rough = lerp(0.82, Rough, Alive);
Spec = lerp(0.2, Spec, Alive);
Skins = lerp(0.022 + 0.6 * Skins, Skins, Alive);
return Skins;
"""


def skin() -> str:
    if not forms.ARM_SKIN.endswith(ENDS):
        fx.stop("the skin of the Void's arm ends otherwise than it did")
    return READ + forms.ARM_SKIN[:-len(ENDS)] + DULL + FORGET


def build() -> None:
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    if not unreal.EditorAssetLibrary.does_asset_exist(f"{MESHES}/SM_Void_Arm"):
        fx.stop("SM_Void_Arm is not there; generate_void_forms.py makes it")
    replace(f"{fx.MATERIALS}/M_Void_{NAME}")
    made = fx.create(f"M_Void_{NAME}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "tangent_space_normal", False)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    # ITS CORNERS MOVE BY WHAT THE GAME TELLS IT, of which the engine knows nothing one picture ago.
    fx.set_and_check(made, "has_pixel_animation", True)
    g = fx.Graph(made)
    told = {}
    for at in range(0, len(NUMBERS), 4):
        four = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=f"Told{at // 4}", default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0),
                      use_custom_primitive_data=True, primitive_data_index=at)
        # ALL FOUR OF THEM: a vector parameter's first output has three.
        told[f"Told{at // 4}"] = g.two(unreal.MaterialExpressionAppendVector, four, (four, "A"))
    where = g.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    drawn = code(g, forms.DRAWN, {"There": g.node(unreal.MaterialExpressionWorldPosition,
                                                  world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE_NO_OFFSETS)}, ONE)
    place = g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                   local_origin=unreal.LocalPositionOrigin.INSTANCE)
    facing = forms.turned(g, g.node(unreal.MaterialExpressionVertexNormalWS), False)
    laid = code(g, LAID, {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "P": place, "N": facing, "Drawn": drawn, **told}, THREE,
                (("Bent", THREE), ("Before", THREE), ("On", forms.TWO), ("Told", forms.FOUR)))
    # BOTH ARE THE ARM AS IT IS TOLD NOW; only this node lets the engine ask for the other one when it works out how far a pixel went.
    place = g.two(unreal.MaterialExpressionPreviousFrameSwitch, (laid, "return"), (laid, "Before"), ("Current Frame", "Previous Frame"))
    violet = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Violet", default_value=unreal.LinearColor(*forms.VIOLET, 1.0))
    look = code(g, skin(), {"N": forms.carried(g, forms.turned(g, (laid, "Bent"), True)), "On": forms.carried(g, (laid, "On")),
                            "Told": forms.carried(g, (laid, "Told")), "V": g.node(unreal.MaterialExpressionCameraVectorWS), "Where": where,
                            "Violet": (violet, "RGB"),
                            "Sheen": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Sheen", default_value=SHEEN),
                            "Edge": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Edge", default_value=forms.SCALARS["Edge"]),
                            "Noise": forms.picture(g, noise, "MASKS"), **told}, THREE, forms.LOOKS)
    forms.ended(made, g, place, look)
    unreal.log(f"Built M_Void_{NAME}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the arms of Grasping Tentacles raised {type(error).__name__}: {error}")
        sys.exit(1)
