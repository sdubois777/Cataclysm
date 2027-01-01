"""The ground of War's battlefield in the game: our own pictures and the one material that lays them. Runs inside the editor:

    python tools/models/war_mud.py pictures <folder>
    python tools/run_editor_python.py --allow-rendering tools/generate_war_field.py

`CATACLYSM_WAR_FIELD` names the folder that the first wrote. Everything is made again from scratch into `/Game/Models/WarField`.
`CATACLYSM_WAR_FIELD_ONLY=materials` makes the material alone, from the pictures already in the game; the folder is still read for its numbers.

WHAT THE FLOOR SAYS ABOUT ITSELF (`FCataclysmFieldSoil::Dress`) are six pictures of the whole floor: `Fields` and `More` with a point every 16.7 cm, `Ruts0` to
`Ruts2` with the next wheel's groove, `Steps` with one boot print for every 40 cm and each of four lays. They are place-holders here until the game puts
its own there. Everything else repeats and was drawn by `war_mud.py`.

THE WORDS COUNT AS ITS PICTURES DO: a place is (to the right, up the screen), which is the world's (Y, X).
"""
from __future__ import annotations

import json
import os
import pathlib
import re
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

HERE = "/Game/Models/WarField"
#: Ours. None is a colour: they hold slopes, heights, shade and tones, and the material has the colours.
PICTURES = ("trod_shape", "trod_tones", "dug_shape", "dug_tones", "prints", "groove", "broad", "sky", "calm", "crust")
#: What the game sets for each floor: where it begins in the world, how high it lies, and how many points its pictures have.
FLOOR = {"FromX": 0.0, "FromY": 0.0, "FloorAt": 0.0, "FallsX": 1.0e9, "PointsX": 64.0, "PointsY": 64.0, "PrintsX": 64.0, "PrintsY": 64.0}
#: How light the sky in the water is (0.068 makes the crater's 67 of 255 in the field's light), how much of the shade that is baked into the pictures is used, how light all of it is, and how rough the mud lies.
LOOKS = {"Sky": 0.068, "Baked": 1.0, "Bright": 1.0, "Relief": 1.0}

#: THE FIELD'S OWN SLOPE below its brow fades into a grey haze: `Down` is how far below the walked ground it is. The plain under it has its own (`M_War_Far`). No
#: trench is so deep that it begins there.
HAZE = "1 - exp(-max(Down - 260, 0) / 900)"
HAZED = "float3(0.056, 0.055, 0.055)"

GROUND = """
struct FMud
{
    float Fit(float X, float A, float B) { return saturate((X - A) / (B - A)); }
    float Soft(float X, float A, float B) { float T = saturate((X - A) / (B - A)); return T * T * (3 - 2 * T); }
};
FMud M;
const float2 TOSUN = TOSUNIS;
// THE PLACE, as the pictures count it.
float2 W = Where.xy - float2(FromX, FromY), P = W.yx;
float Down = FloorAt - Where.z;
// PAST THE BROW no ground is a trench's.
float Slope = step(FallsX - 20, W.x), Below = Down * (1 - Slope);

// WHAT THE FLOOR SAYS.
float2 At = (W / 16.666667 + 0.5) / float2(PointsX, PointsY);
float4 F = Fields.SampleLevel(FieldsSampler, At, 0), More4 = More.SampleLevel(FieldsSampler, At, 0);
// WHERE THE GROUND FALLS INTO A TRENCH or climbs its bank the picture goes with it, or it would be drawn out into streaks.
float2 Lie = P + float2(0.6, 1.0) * (More4.a * 64 - saturate(More4.a * 8) * max(Below + 16, 0)) + float2(0, 0.5) * Down * Slope;
float2 LX = ddx(Lie), LY = ddy(Lie);
float InTrench = M.Soft(Below, 70, 95);
// IN A TRENCH the water is a level of its own: its walls fall two metres between two points of the floor's picture.
float Over = lerp(lerp(F.r * 20 - 13, Below - 203, InTrench), -13, Slope);
float Wet = max(F.g, M.Fit(Below, 60, 150)), Fresh = max(F.b * (1 - InTrench), 0.30 * M.Fit(Below, 26, 60)), Burn = F.a;
float Firm = More4.r * (1 - M.Fit(Below, 12, 30)), Filled = More4.b;
// WHERE A WAY LEADS OVER IT the trench ends in a wall that looks left or right: there the picture goes down with the wall the other way.
float EndWall = M.Fit(Below, 4, 24) * M.Soft(abs(N.y), 0.35, 0.75);
Lie = lerp(Lie, P + float2(-sign(N.y) * Below, 0), step(0.5, EndWall));

// BROAD PATCHES, laid twice in other sizes and turns: no one finds the same again.
float4 V = (Broad.Sample(TrodShapeSampler, Lie / BROADCM) + Broad.Sample(TrodShapeSampler, float2(0.81 * Lie.x - 0.59 * Lie.y, 0.59 * Lie.x + 0.81 * Lie.y) / (BROADCM * 1.43) + 0.37) - 1) * 5.66;

// THE EARTH, in two lays of other size: THE HIGHER ONE WINS, for two that are mixed half and half take each other's shape away. And dug earth where a spade was.
float2 EA = Lie / TILE, EB = (Lie + float2(171, 293)) / (TILE * 1.31);
float4 SA = TrodShape.Sample(TrodShapeSampler, EA), SB = TrodShape.Sample(TrodShapeSampler, EB);
float4 TA = TrodTones.Sample(TrodShapeSampler, EA) * float4(4, 8, 8, 8) - float4(2, 4, 4, 4), TB = TrodTones.Sample(TrodShapeSampler, EB) * float4(4, 8, 8, 8) - float4(2, 4, 4, 4);
// THREE KINDS OF MUD, on one scale: 0 is trodden, a half has stayed smooth, 1 has dried to a crust. They crumble into one another.
// EACH FADES INTO THE NEXT over one to two metres: its colour evenly (`CalmTone`, `CrustTone`), its relief where it is the higher of the two, so that no edge can be seen.
float Ragged = 0.03 * V.r + 0.020 * TA.g + 0.020 * TA.b;
float CalmTone = M.Soft(More4.g + Ragged, 0.08, 0.42) * (1 - Fresh), CrustTone = M.Soft(More4.g + Ragged, 0.58, 0.92) * (1 - Fresh), Calm = CalmTone, Crust = CrustTone;
float Share = saturate(0.5 + ((SB.b - SA.b) * 16 + 2.2 * V.r) / 0.9);
float4 S = lerp(SA, SB, Share);
// WHAT FEET HAVE TRODDEN stands up the most.
float2 G = (S.rg * 5 - 2.5) * 1.25 * Relief;
float H = (S.b * 16 - 8) * lerp(1, Relief, 0.5), Dark = saturate(1.15 * S.a), Hollow = lerp(TA.r, TB.r, Share);
[branch] if (Calm > 0.01)
{
    float2 EC = float2(0.91 * Lie.x + 0.41 * Lie.y, 0.91 * Lie.y - 0.41 * Lie.x) / (TILE * 1.17);
    float2 CX = float2(0.91 * LX.x + 0.41 * LX.y, 0.91 * LX.y - 0.41 * LX.x) / (TILE * 1.17), CY = float2(0.91 * LY.x + 0.41 * LY.y, 0.91 * LY.y - 0.41 * LY.x) / (TILE * 1.17);
    float4 SC = CalmShape.SampleGrad(TrodShapeSampler, EC, CX, CY);
    float2 Turned = SC.rg * 5 - 2.5;
    Calm = M.Soft(Calm + 0.07 * (SC.b * 16 - 8 - H) * 4 * Calm * (1 - Calm), 0.2, 0.8);
    G = lerp(G, float2(0.91 * Turned.x - 0.41 * Turned.y, 0.91 * Turned.y + 0.41 * Turned.x) * Relief, Calm);
    H = lerp(H, SC.b * 16 - 8, Calm);
    Dark = lerp(Dark, SC.a, Calm);
    Hollow = lerp(Hollow, (SC.b * 16 - 8) * 0.045, Calm);
}
[branch] if (Crust > 0.01)
{
    float2 EK = Lie / (TILE * 0.93) + 0.21;
    float4 SK = CrustShape.SampleGrad(TrodShapeSampler, EK, LX / (TILE * 0.93), LY / (TILE * 0.93));
    Crust = M.Soft(Crust + 0.07 * (SK.b * 16 - 8 - H) * 4 * Crust * (1 - Crust), 0.2, 0.8);
    G = lerp(G, (SK.rg * 5 - 2.5) * Relief, Crust);
    H = lerp(H, SK.b * 16 - 8, Crust);
    Dark = lerp(Dark, SK.a, Crust);
    Hollow = lerp(Hollow, (SK.b * 16 - 8) * 0.55, Crust);
}
float Torn = saturate(max(1.15 * Fresh, 0.45 * M.Soft(V.g, 1.2, 2.2) * Firm * (1 - 0.8 * Calm)));
[branch] if (Torn > 0.01)
{
    float2 ED = Lie / (TILE * 0.9);
    float4 SD = DugShape.SampleGrad(TrodShapeSampler, ED, LX / (TILE * 0.9), LY / (TILE * 0.9));
    // SOFTER THAN ELSEWHERE: what stands up on a rim are clods of their own, and fine relief beneath them looks like hair.
    G = lerp(G, (SD.rg * 5 - 2.5) * 0.5 * Relief, Torn);
    H = lerp(H, SD.b * 16 - 8, Torn);
    Dark = lerp(Dark, 0.5 * SD.a, Torn);
    Hollow = lerp(Hollow, DugTones.SampleGrad(TrodShapeSampler, ED, LX / (TILE * 0.9), LY / (TILE * 0.9)).r * 4 - 2, Torn);
}

// THE WHEELS press the earth flat and squeeze it up. Each of three lays says how far the next groove's middle is and which way lies across it.
float4 Lays[3] = {Ruts0.SampleLevel(FieldsSampler, At, 0), Ruts1.SampleLevel(FieldsSampler, At, 0), Ruts2.SampleLevel(FieldsSampler, At, 0)};
float Pressed = 0;
[unroll] for (int Lay = 0; Lay < 3; ++Lay)
{
    float4 R = Lays[Lay];
    float Press = length(R.zw) * Firm;
    [branch] if (Press > 0.03 && abs(R.x) < GROOVEWIDE / 2 - 0.5)
    {
        float2 Side = float2(cos(R.y), sin(R.y)), Way = float2(-Side.y, Side.x);
        float2 UV = float2(R.x / GROOVEWIDE + 0.5, atan2(R.w, R.z) / 6.2831853);
        float4 T = Groove.SampleGrad(TrodShapeSampler, UV, float2(dot(LX, Side) / GROOVEWIDE, dot(LX, Way) / GROOVELONG), float2(dot(LY, Side) / GROOVEWIDE, dot(LY, Way) / GROOVELONG));
        float Gain = Press * (T.r * 16 - 10), Flat = 0.75 * saturate(-0.25 * (T.r * 16 - 10)) * saturate(Press);
        float2 Own = Press * (T.gb * 5 - 2.5);
        float Shaded = T.a * 2 - 1, Facing = dot(TOSUN, Side);
        Over += saturate(Press) * M.Soft(abs(R.x), 26, 16) * 6.6 * Filled;
        H = H * (1 - Flat) + Gain;
        Pressed = Pressed * (1 - Flat) + Gain;
        G = G * (1 - Flat) + Own.x * Side + Own.y * Way;
        Dark = 1 - (1 - Dark * (1 - Flat)) * (1 - saturate(Facing > 0 ? Shaded : -Shaded) * saturate(1.6 * abs(Facing)) * saturate(1.3 * Press));
        Hollow = Hollow * (1 - Flat) + Gain / (Gain > 0 ? 3.0 : 16.0);
        // WHERE NO WATER STANDS in a groove, it is damp and dark.
        Wet += 0.20 * saturate(Press) * M.Soft(abs(R.x), 20, 12);
    }
}

// THE BOOTS, lay upon lay: in each the four squares round the place are asked for their one print.
float2 Squares = W / 40 - 0.5;
int2 Corner = (int2)floor(Squares);
[loop] for (int Ask = 0; Ask < 16; ++Ask)
{
    int2 Square = Corner + int2(Ask & 1, (Ask >> 1) & 1);
    if (Square.x < 0 || Square.y < 0 || Square.x >= (int)PrintsX || Square.y >= (int)PrintsY) continue;
    float4 One = Steps.Load(int3(Square.x, Square.y + (Ask >> 2) * (int)PrintsY, 0));
    if (One.a <= 0) continue;
    float2 From = P - (float2(Square.y, Square.x) + One.rg) * 40;
    if (dot(From, From) > 380) continue;
    int Which = (int)round(One.b * 255);
    float4 T = Prints.SampleGrad(TrodShapeSampler, (float2(Which & 15, Which >> 4) + From / 40 + 0.5) / float2(16, 8), LX / float2(640, 320), LY / float2(640, 320));
    float Press = One.a * Firm * (1 - 0.75 * Torn) * (1 - 0.25 * Calm) * (1 - 0.55 * Crust), High = T.r * 2.4 - 1.6;
    float Flat = saturate(-1.25 * High * (0.35 + 0.65 * Press)) * saturate(2.5 * Press);
    H = H * (1 - Flat) + Press * DEEP * High;
    G = G * (1 - Flat) + Press * DEEP * lerp(1, Relief, 0.5) * (T.gb * 3 - 1.5);
    Dark = 1 - (1 - Dark * (1 - Flat)) * (1 - saturate(T.a * saturate(1.6 * Press)));
    Hollow = Hollow * (1 - Flat) + Press * (High > 0 ? 3.2 : 0.30) * High;
    Wet += 0.05 * Press * Flat;
}
// A PUDDLE'S SHORE follows the ground's broad shape and the wheels, and little of its crumbs, or it looks torn. Under deep water nothing lies so high that it would look out.
float Deep = Over - (Pressed + 0.20 * (H - Pressed)) * lerp(1, 0.5, M.Fit(Over, 1.5, 4.5));

// THE COLOURS of the approved pictures' mud: pale grey brown where it has dried, darker and a little browner where it is damp.
const float3 MudDark = float3(0.0185, 0.0170, 0.0155), Mud = float3(0.055, 0.0505, 0.0455), MudPale = float3(0.140, 0.131, 0.119);
float N24 = 0.5 + 0.105 * TA.g, N4 = 0.5 + 0.105 * TA.b, N1 = 0.5 + 0.105 * TA.a, NB = 0.5 + 0.1 * TB.g, Broadly = 0.5 + 0.17 * V.a;
float3 Dry = lerp(Mud, MudPale, saturate(0.16 + 0.55 * M.Fit(Broadly, 0.25, 0.75) + lerp(0.0, 0.26, M.Fit(N24, 0.28, 0.72))));
Dry = lerp(Dry, Mud * 0.70, 0.45 * M.Fit(N4, 0.55, 0.78));
Dry = lerp(Dry, float3(0.205, 0.192, 0.172), 0.35 * M.Fit(N1, 0.60, 0.72));
float3 Spade = lerp(float3(0.026, 0.0227, 0.0187), float3(0.100, 0.0885, 0.0745), saturate(0.6 * M.Fit(N24, 0.35, 0.65) + lerp(0.08, 0.22, M.Fit(N4, 0.35, 0.65)) + 0.25 * clamp(Hollow, -1, 1)));
// SMOOTH MUD has one colour, dry crust is pale.
Dry = lerp(Dry, lerp(Mud * 1.2, MudPale * 0.76, 0.3 + 0.5 * M.Fit(Broadly, 0.3, 0.7)), 0.80 * CalmTone * (1 - CrustTone));
Dry = lerp(Dry, lerp(MudPale * 0.95, float3(0.205, 0.192, 0.172), 0.5 * M.Fit(N24, 0.35, 0.7)), 0.22 * CrustTone);
float3 Seen = lerp(Dry, Spade, max(0.80 * saturate(Fresh), EndWall));
// WHAT STANDS UP has dried pale, what lies low has stayed dark.
Seen = lerp(Seen, MudPale * 1.35, saturate(0.42 * Relief) * (1 - 0.6 * Fresh) * M.Fit(Hollow, 0.06, 0.9));
Seen = lerp(Seen, MudDark, saturate(0.50 * Relief) * M.Fit(Hollow, -0.10, -1.05));
float Shore = pow(saturate(1 - max(-Deep, 0) / 4.5), 1.5);
float Damp = M.Soft(Wet + 0.55 * Shore - 0.14 * Hollow - 0.05 * H + lerp(-0.24, 0.24, M.Fit(N24, 0.3, 0.7)) * (1 - 0.8 * CalmTone) + lerp(-0.13, 0.13, M.Fit(N4, 0.3, 0.7)) + 0.02 * CalmTone - 0.25 * CrustTone, 0.24, 0.88);
Seen = lerp(Seen, lerp(MudDark * 0.95, Mud, 0.6 * M.Fit(N24, 0.35, 0.68)), 0.86 * Damp);
float Coal = 0.93 * M.Soft(Burn + lerp(-0.26, 0.26, M.Fit(N24, 0.3, 0.7)) + lerp(-0.12, 0.12, M.Fit(N4, 0.3, 0.7)), 0.34, 0.62);
float3 Cinder = lerp(float3(0.0065, 0.0060, 0.0055), float3(0.034, 0.031, 0.029), M.Fit(N4, 0.42, 0.68));
Seen = lerp(Seen, lerp(Cinder, float3(0.215, 0.208, 0.200), 0.6 * M.Fit(NB, 0.60, 0.70)), Coal);

// WATER is brown and thick, and a grey sky stands in it.
// NO WATER STANDS ON A WALL.
float Water = M.Soft(Deep, 0.0, 0.25) * (1 - EndWall);
float3 Pool = lerp(float3(0.0330, 0.0300, 0.0268), float3(0.0145, 0.0131, 0.0118), M.Fit(Deep, 0, 3.0));
Pool = lerp(Pool, float3(0.070, 0.066, 0.060), 0.22 * M.Soft(NB + 0.03 * TB.b, 0.50, 0.85));
Seen = lerp(Seen, Pool, Water);
// ROUND THE WATER five to ten centimetres of mud are black with it.
Seen *= 1 - 0.42 * M.Soft(Deep, -2.2, -0.2) * (1 - Water) * (1 - EndWall);
// THE SUN NEVER TURNS HERE, so what the pictures raise is shaded in the pictures: the sun's own share of the light is gone there.
Seen *= 1 - saturate(0.55 * Relief) * Baked * Dark * (1 - Water);

// A TRENCH'S END WALL on the right stands full in the sun, which makes its earth yellow and bright; the far wall beside it never does.
Seen *= lerp(1, float3(0.50, 0.52, 0.56), EndWall * saturate(-N.y));

// THE WAY THE SURFACE LOOKS: its picture's right and its picture's up, laid along the model.
float3 Flat3 = normalize(N);
float3 Right3 = normalize(float3(0.02, 1, 0.01) - Flat3 * dot(Flat3, float3(0.02, 1, 0.01)));
float3 Up3 = cross(Right3, Flat3);
Skin = normalize(lerp(Flat3 - G.x * Right3 - G.y * Up3, float3(0, 0, 1), Water));
// NO MIRROR OF THE ENGINE'S, it is dear below 0.4: the sky in the water is our own picture, met where the mirrored line goes through the clouds, so it slides as the camera moves.
Rough = lerp(lerp(lerp(0.80, 0.98, M.Fit(N4, 0.3, 0.7)), lerp(0.50, 0.72, M.Fit(N4, 0.32, 0.68)), max(Damp, 0.75 * Calm * (1 - Crust))), 0.60, Water);
Shine = lerp(0.30, 0.42, Calm * (1 - Crust)) * (1 - Water);
float3 Ray = normalize(Where - Eye);
// PALE FAR FROM THE EYE and dark at its feet, as on the approved picture: `Sky` is how light it is where the crater lies there.
// From the bottom of a trench little of the sky is seen.
float Flatly = 1 - saturate(-Ray.z), Far = 0.2 + 0.8 * pow(Flatly / 0.243, 1.75);
// BUT NEVER LIKE SNOW: at no distance more than 95 of 255.
Far = Far < 0.40 ? Far : 0.40 + 0.18 * (1 - exp((0.40 - Far) / 0.18));
float Mirrors = max(Water, max(0.06 * Damp, 0.05 * Calm * (1 - Crust))) * (1 - 0.72 * InTrench) * Far;
float Cloud = SkyPicture.SampleLevel(TrodShapeSampler, (P + Ray.yx * (2600 / max(-Ray.z, 0.2))) / SKYCM, 1).r;
float Gone = HAZE;
Glow = lerp(lerp(float3(0.86, 0.83, 0.81), float3(1.20, 1.15, 1.11), Cloud) * (Mirrors * Sky), HAZED, Gone);
return Seen * float3(1.03, 1.0, 0.93) * (Bright * (1 - Gone));
"""

#: WHAT LIES ON THE MUD: clods, stones, splinters, arrows, straw and dry grass, each kind in its own `Tint`. They wear the dug earth's tones, laid on by the shape's own
#: places, and each piece has a shade of its own. `Foot` is how much darker a blade is where it comes out of the ground.
SOWN = """
float3 Flat = normalize(N);
Skin = Flat;
float4 Seen = Tones.Sample(TonesSampler, UV + float2(Own * 7.3, Own * 3.1));
float Mottled = lerp(1, 0.45 + 1.1 * Seen.b, 0.6) * lerp(1, 0.55 + 0.9 * Seen.g, 0.5);
return Tint * Mottled * lerp(0.74, 1.18, Own) * lerp(0.55, 1, smoothstep(-0.6, 0.3, Flat.z)) * lerp(1, lerp(0.28, 1, saturate(UV.y * 1.7)), Foot) * float3(1.03, 1.0, 0.93) * Bright;
"""


def words(told: dict) -> str:
    """`GROUND` with the pictures' own numbers in it."""
    sun = told["sun"]
    flat = (sun[0] ** 2 + sun[1] ** 2) ** 0.5
    known = {"HAZE": HAZE, "HAZED": HAZED, "TOSUNIS": f"float2({-sun[0] / flat:.5f}, {-sun[1] / flat:.5f})", "TILE": f"{told['tile']:.1f}", "BROADCM": f"{told['broad']:.1f}", "SKYCM": f"{told['sky']:.1f}",
             "GROOVEWIDE": f"{told['groove'][0]:.1f}", "GROOVELONG": f"{told['groove'][1]:.1f}", "DEEP": f"{told['deep']:.2f}"}
    return re.sub(r"\b(" + "|".join(known) + r")\b", lambda found: known[found.group(1)], GROUND)


#: What the words above read from the pictures' eight bits. `war_mud.py` says what it wrote, and the two must agree.
READ = {"slope": [-2.5, 2.5], "height": [-8.0, 8.0], "hollow": [-2.0, 2.0], "tone": [-4.0, 4.0], "print height": [-1.6, 0.8], "print slope": [-1.5, 1.5], "groove height": [-10.0, 6.0],
        "groove slope": [-2.5, 2.5]}


def there(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def pictures(folder: pathlib.Path) -> None:
    for name in PICTURES:
        replace(f"{HERE}/T_War_{name}")
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(folder / f"war_{name}.png"), "destination_path": HERE, "destination_name": f"T_War_{name}", "automated": True, "save": False,
                           "replace_existing": True}.items():
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        made = there(f"{HERE}/T_War_{name}")
        for key, value in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_BC7, "address_x": unreal.TextureAddress.TA_WRAP, "address_y": unreal.TextureAddress.TA_WRAP,
                           "never_stream": True}.items():
            fx.set_and_check(made, key, value)
        fx.save(made)
        unreal.log(f"WAR FIELD PICTURE {name}: {made.blueprint_get_size_x()} by {made.blueprint_get_size_y()}")


def material(told: dict) -> None:
    for name, wanted in READ.items():
        if list(told["held"][name]) != wanted:
            fx.stop(f"the pictures hold {name} from {told['held'][name]} and the material reads it from {wanted}")
    replace(f"{HERE}/M_War_Ground")
    made = fx.create("M_War_Ground", HERE, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "tangent_space_normal", False)
    g = fx.Graph(made)
    numbers = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Eye": g.node(unreal.MaterialExpressionCameraPositionWS)}
    named = {"TrodShape": "trod_shape", "TrodTones": "trod_tones", "DugShape": "dug_shape", "DugTones": "dug_tones", "CalmShape": "calm", "CrustShape": "crust", "Prints": "prints", "Groove": "groove", "Broad": "broad", "SkyPicture": "sky"}
    for name, picture in named.items():
        asked[name] = g.node(unreal.MaterialExpressionTextureObject, texture=there(f"{HERE}/T_War_{picture}"), sampler_type=numbers)
    # THE GAME PUTS ITS OWN PICTURES HERE.
    for name in ("Fields", "More", "Ruts0", "Ruts1", "Ruts2", "Steps"):
        asked[name] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=there(f"{HERE}/T_War_broad"), sampler_type=numbers)
    for name, value in (FLOOR | LOOKS).items():
        asked[name] = g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
    seen = code(g, words(told), asked, THREE, (("Skin", THREE), ("Rough", ONE), ("Shine", ONE), ("Glow", THREE)))
    for out, kind in {"return": "BASE_COLOR", "Skin": "NORMAL", "Rough": "ROUGHNESS", "Shine": "SPECULAR", "Glow": "EMISSIVE_COLOR"}.items():
        g.out((seen, out), getattr(unreal.MaterialProperty, f"MP_{kind}"))
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def sown() -> None:
    """What lies about by the hundred (`FCataclysmFieldSown` says where), all of it instances."""
    replace(f"{HERE}/M_War_Sown")
    made = fx.create("M_War_Sown", HERE, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"tangent_space_normal": False, "used_with_instanced_static_meshes": True, "two_sided": True}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)
    tint = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Tint", default_value=unreal.LinearColor(0.07, 0.062, 0.052, 1.0))
    only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(tint, only, "")
    asked = {"N": g.node(unreal.MaterialExpressionVertexNormalWS), "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Own": g.node(unreal.MaterialExpressionPerInstanceRandom), "Tint": only,
             "Tones": g.node(unreal.MaterialExpressionTextureObject, texture=there(f"{HERE}/T_War_dug_tones"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
             "Foot": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Foot", default_value=0.0), "Bright": g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Bright", default_value=1.0)}
    seen = code(g, SOWN, asked, THREE, (("Skin", THREE),))
    for (node, out), kind in {(seen, "return"): "BASE_COLOR", (seen, "Skin"): "NORMAL", (g.number(0.88), ""): "ROUGHNESS", (g.number(0.25), ""): "SPECULAR"}.items():
        g.out((node, out), getattr(unreal.MaterialProperty, f"MP_{kind}"))
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_WAR_FIELD") or fx.stop("CATACLYSM_WAR_FIELD does not name the folder of the pictures"))
    missing = [name for name in (*(f"war_{one}.png" for one in PICTURES), "war_mud.json") if not (folder / name).is_file()]
    if missing:
        fx.stop(f"not in {folder}: {', '.join(missing)}")
    if os.environ.get("CATACLYSM_WAR_FIELD_ONLY") != "materials":
        pictures(folder)
    sown()
    material(json.loads((folder / "war_mud.json").read_text()))
    unreal.log("WAR FIELD: DONE, the ground of War's battlefield is made.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building War's battlefield raised {type(error).__name__}: {error}")
        sys.exit(1)
