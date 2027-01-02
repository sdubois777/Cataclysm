"""Build the models and the wet black materials of the Void's forms. Runs inside the editor:

    python tools/run_editor_python.py --allow-rendering tools/generate_void_forms.py

`--allow-rendering` is required from Unreal 5.9: without a renderer it refuses to compile a material.

It makes the models `SM_Void_*` (`void_form_shapes.py`), each with its material `M_Void_*`, for every form in `FORMS`, and replaces what it built
before.
`CataclysmVoidForm.cpp` places them and tells each one when it comes, how long it lasts, how long and how thick it is and which way it
bends; the materials work out the rest from the time, so nothing is told to them each frame.

THEY ARE LIT, unlike our sprites: only a lit surface can shine wet. Black alone is not seen on a dark floor, so three things carry it: a
low roughness for the game's own lights, highlights of its own that need no light, one small and one soft (`Sheen`), and a little violet on
what turns away (`Edge`). NO THIN VIOLET LINE ROUND THE OUTLINE (the coordinating session, 2026-12-23): it makes a dark shape look drawn.

THE MOUTH'S AND THE EYE'S MODELS ARE NOT MADE HERE. `tools/models/skill_import.py` brings them and their pictures into
`/Game/Models/VoidForms`, and `skill_mouth.ush` and `skill_eye.ush` beside it say how they open; without them before this runs, the mouth is
left out, and the log says so. The eye keeps the model that is there and only its material is made anew (`CATACLYSM_ONLY_THESE_FORMS=Eye`). The first model there with the word in its name is copied to the name the game loads, so a newer one may have
another name or more parts. `CATACLYSM_MODEL_SCRIPTS` names another folder to read those texts from.

`M_FX_TestFloor` is only for the pictures of `tools/model_look_shots.py`. It is never committed.
"""
import os
import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
import void_form_shapes  # noqa: E402
from generate_ground_looks import MESHES, NEVER, ONE, THREE, code, replace  # noqa: E402

TWO, FOUR = unreal.CustomMaterialOutputType.CMOT_FLOAT2, unreal.CustomMaterialOutputType.CMOT_FLOAT4
#: The Void's own colour in `game/Data/ElementVisuals.csv`; the game sets it.
VIOLET = (0.485, 0.188, 0.913)
#: `Sheen` is the highlights that need no light, `Edge` the violet on what turns away: at 0.16 it was still a line round the hole.
SCALARS = {"BornAt": 0.0, "ClosesAt": NEVER, "Sheen": 0.55, "Edge": 0.05}

#: HOW FAR THROUGH ITS LIFE IT IS. `When` is how late it comes, how long it lasts and its own number; 0 lasts until it is closed.
#: `CataclysmModelLook.h` holds the same closing time as `ClosingSeconds`.
AGE = """
const float ClosingSeconds = 0.45;
float t = Now - BornAt - When.x;
float Left = min(When.y > 0 ? When.y - t : 1e9, ClosesAt + ClosingSeconds - Now);
float Seed = When.z;
"""
#: THE ARM BREAKS OUT OF THE FLOOR TIP FIRST, a little too far and back, then bends toward what it wants, or grips it. Each corner walks to its
#: own place on the bent line. `Shape` is its length, its thickness at the foot, and how far it bends in all, in radians. BELOW NOUGHT the third
#: is how thick the body is that it GRIPS, and then the first is how high over the floor: it stands `Round + 1.2 * thickness` from the body's
#: middle (`FCataclysmVoidForms::GripsFromCm`), rises, and lies once and a third round it; with 1,000 taken off, the body walks. `Up` is how upright it stands: only out of a floor
#: has it a hole and broken pieces round its foot, and a swollen root.
BEND = AGE + """
float r = saturate(t / 0.28) - 1;
float Out = (1 + 2.2 * r * r * r + 1.2 * r * r) * smoothstep(0.0, ClosingSeconds, Left);
float Floor = smoothstep(0.75, 0.95, Up), s = UV.y;
bool Grips = Shape.z < 0, Along = Shape.z < -1000;
float Round = max(-Shape.z, 0) - (Along ? 1000 : 0);
if (Along) Floor = 0;
float Long = Grips ? 8.5 * Round + 1.1 * Shape.x + 1.2 * Shape.y : Shape.x;
if (UV.x > 5.5)
{
    // THE HOLE AND THE PIECES OF THE FLOOR. Its edge stays under three centimetres, because an enemy's warning is drawn over that height.
    float Open = saturate(t / 0.09) * smoothstep(0.0, 0.3, Left) * Floor, Wide = Shape.y * 2.6 / 100 * Open;
    float Jolt = UV.x > 9.5 ? smoothstep(0.0, 0.12, t) * (1 + 0.5 * exp(-9 * t) * sin(t * 40 + floor(UV.x) * 2)) : 1;
    Bent = N;
    On = UV.x > 9.5 ? (P.xy + P.z) / 40 : float2((UV.x - 6) * 0.5, UV.y);
    Told = float4(See * 0.5, t, UV.x, 0);
    return float3(P.xy * Wide, UV.x > 9.5 ? P.z * Wide * Jolt : UV.x > 7.5 ? 0.8 * Open : 0.6 * Open + P.z / 9 * 2.2 * Open) - P;
}
// NEVER THINNER THAN EIGHT CENTIMETRES unless the whole of it is thin; closed over its tip; muscles that are not even.
// ITS CORNERS STAND STILL and its tip runs along them: `Near` is how near the tip each is, 1 at the tip and more before it has come, where the arm is as
// thick as nothing. Pushed out whole, each corner slid so far in one picture that the engine found nothing of it in the one before (2026-12-24).
float Up14 = Grips ? s : s * (1 + 14 / Long) - 14 / Long, Near = Up14 + 1 - saturate(Out);
float Fat = max(0.5 * Shape.y * (0.9 * pow(saturate(1 - Near), 0.8) + 0.1), max(min(4.0, 0.34 * Shape.y), 1.5 / Drawn));
Fat *= sqrt(saturate((1 - Near) / 0.03 + 0.02)) * (1 + 0.07 * sin(s * 19 + Seed * 9) + 0.05 * sin(s * 43 + Seed * 23));
Fat *= (1 + 0.5 * Floor * exp(-s * Long / max(0.45 * Shape.y, 1))) * lerp(0.6, 1, saturate(Out)) * (Near > 1.001 ? 0 : 1) / 10;
float Off = UV.x > 1.5 ? (P.x - s * 100) * Fat : 0;
float3 Here = 0, D = float3(0, 0, 1), Inner = float3(1, 0, 0);
float Twist = 0;
if (Grips)
{
    float Far = Round + 1.2 * Shape.y, Hand = Seed < 0.5 ? -1 : 1, Squeeze = 1 - 0.05 * pow(0.5 + 0.5 * sin(Now * 3.1 + Seed * 9), 3);
    float3 Last = 0;
    [loop] for (int i = 0; i < 3; ++i)
    {
        // JUST BEFORE, JUST AFTER AND AT ITS PLACE, so that the way it runs there is known.
        float u = saturate(s + Off / Long) + (i == 0 ? -0.004 : i == 1 ? 0.004 : 0);
        float About = Hand * 6.2831853 * (0.28 * smoothstep(0.05, 0.42, u) + 1.42 * max(u - 0.26, 0));
        float Away = lerp(Far, Round * Squeeze + 7 * Fat, smoothstep(0.06, 0.40, u)) + 1.5 * smoothstep(0.93, 1.02, u) * (1 + sin(Now * 4 + Seed * 30));
        float High = Shape.x * sin(1.5707963 * saturate(u / 0.42)) - Shape.y * (1.3 + 0.7 * frac(Seed * 7)) * max(u - 0.42, 0);
        float3 At = float3(Far - Away * cos(About), Away * sin(About), High);
        if (i == 0) Last = At;
        if (i == 1) D = normalize(At - Last + float3(0, 0, 0.00001));
        if (i == 2) { Here = At; Inner = float3(cos(About), -sin(About), 0); }
    }
    Inner = normalize(Inner - D * dot(Inner, D));
}
else
{
    float At = Up14 * Long + Off;
    // WHAT IS BEFORE ITS FOOT IS DRAWN TOGETHER: an arm that comes out of a hand has no floor to hide it.
    Fat *= smoothstep(-14, -3, At);
    float Bends = Shape.z * smoothstep(0.1, 0.5, t);
    Here = float3(0, 0, clamp(At, -14, 0));
    const int Steps = 14;
    float Step = max(At, 0) / Steps;
    [loop] for (int i = 0; i < Steps; ++i)
    {
        float u = (i + 0.5) * Step / Long;
        // ITS TIP CURLS IN, and the whole of it winds: nearly straight it looked like a horn (2026-12-23).
        float Lean = 0.12 + Bends * (pow(u, 1.4) + 0.9 * smoothstep(0.62, 1.0, u)) + (0.18 + 0.42 * u) * sin(Now * 2.6 + Seed * 6.28 - 5.5 * u);
        float Side = (0.12 + 0.45 * u) * sin(Now * 1.9 + Seed * 17 - 4.5 * u);
        D = float3(sin(Lean) * cos(Side), sin(Side), cos(Lean) * cos(Side));
        Inner = float3(cos(Lean), 0, -sin(Lean));
        Here += D * Step;
    }
    // THE SUCKERS LOOK TO THE SIDE IT BENDS TO at its foot and run half round it toward the tip, so that some are seen from every side.
    Twist = (Seed < 0.5 ? -1 : 1) * 2.4 * saturate(At / Long);
}
float3 Beside = normalize(cross(-Inner, D)), Above = cross(D, Beside);
float Ct = cos(Twist), St = sin(Twist);
float3 Turned = Beside * Ct + Above * St;
Above = Above * Ct - Beside * St;
Beside = Turned;
float3 To = Here + (Beside * P.y + Above * P.z) * Fat;
Bent = D * N.x + Beside * N.y + Above * N.z;
On = float2(UV.x < 1.5 ? UV.x * 2 : UV.x, s * Long / 34);
Told = float4(See, t, UV.x < 1.5 ? 0 : UV.x, UV.x < 1.5 ? saturate(-P.z / 10) : s);
return To - P;
"""
#: THE TEAR RUNS OPEN FROM ONE END TO THE OTHER in a tenth of a second and closes from both ends. `Shape` is its length, its width, and
#: how far round it runs, in radians: at nought it is straight, else a lying arc round a middle on the side of +Z.
SLIT = AGE + """
float Turn = UV.x * 6.2831853, c = cos(Turn), s = sin(Turn);
if (Shape.z > 0.01)
{
    // EVENLY ALONG AN ARC: by the cosine its corners stood so far apart in the middle that a whole ring had angles (2027-01-01).
    c = abs(UV.x * 4 - 2) - 1;
    s = (UV.x < 0.5 ? 1 : -1) * sqrt(saturate(1 - c * c));
}
float Open = smoothstep(0.0, 0.7, saturate(t / 0.1) * 2.7 - 1 - c) * (1 + 0.3 * exp(-9 * max(t, 0)));
float Lid = Open * smoothstep(0.0, 0.45, saturate(Left / 0.35) * 1.5 - abs(c)) * (1 + 0.07 * sin(Now * 7 + c * 5 + Seed * 9));
float Jag = 1 + 0.35 * sin(c * 9 + Seed * 40) * sin(c * 23 + Seed * 11 + (s > 0 ? 2 : 0));
float Half = 0.5 * Shape.y * Lid, Z = sign(s) * pow(abs(s), 1.4) * Half * Jag;
float3 To;
float In = 0;
if (UV.y < 1.5)
{
    float b = UV.y * 6.2831853;
    float2 Away = normalize(float2(c * 0.35, s + (s < 0 ? -0.001 : 0.001)));
    float Fat = Shape.y * 0.09 * (0.35 + 0.65 * abs(s)) * (0.2 + 0.8 * Lid) * (1 + 0.45 * sin(Turn * 7 + Seed * 20) * sin(Turn * 13))
        * saturate(Lid * 8);
    Bent = float3(Away.x * cos(b), sin(b), Away.y * cos(b));
    To = float3(c * Shape.x * 0.5, 0, Z) + Bent * Fat;
    On = float2(UV.y, UV.x * round(Shape.x / 30));
}
else
{
    In = UV.y - 2;
    float Rest = 1 - In;
    To = float3(c * Shape.x * 0.5 * Rest, -0.6 * Shape.y * Lid * (1 - Rest * Rest) + Shape.y * 0.05 * sin(Turn * 11) * In * Rest, Z * Rest);
    Bent = float3(0, 1, 0);
    // MEASURED ACROSS AND UP, not toward the middle: that drew a violet star.
    On = float2(c * Shape.x * 0.5 * Rest, Z * Rest) / max(Shape.y, 1);
}
if (Shape.z > 0.01)
{
    float Wide = Shape.x / Shape.z, Way = To.x / Wide, Out = Wide - To.z, C = cos(Way), S = sin(Way);
    To = float3(S * Out, To.y, Wide - C * Out);
    Bent = float3(Bent.x * C - Bent.z * S, Bent.y, Bent.x * S + Bent.z * C);
}
// A THIRD NUMBER UNDER NOUGHT IS THE HOLE WHERE AN EYE WAS (`FCataclysmVoidFormAsk::bOfAnEye`, Rip Away): `TEAR_SKIN` knows its rim by -1 and its depth by 3.
bool OfAnEye = Shape.z < -0.5;
Told = float4(See, t, UV.y < 1.5 ? (OfAnEye ? -1 : 0) : (OfAnEye ? 3 : 1) + In, Lid);
return To - P;
"""
#: THE HOLE FALLS OPEN FROM ITS MIDDLE and closes to it. `Shape` is its depth and how wide it is. It lies one centimetre over the floor and
#: its edge stays under three, because an enemy's warning is drawn over that height and must never be covered. ITS THIRD NUMBER ABOVE 4 SAYS THAT SLIME POURS
#: INTO IT (`FCataclysmVoidFormAsk::bSlimePoursIn`, Gravity Well): then its edge is jagged by no lot of its own, so that the streams on the floor
#: (`STREAMS` in `generate_hurting_floor.py`) can end exactly at it, and its wall shows what runs over.
THROAT = AGE + """
float Turn = UV.x * 6.2831853, c = cos(Turn), s = sin(Turn);
float r = saturate(t / 0.22) - 1;
float Open = saturate(1 + 2.4 * r * r * r + 1.4 * r * r) * smoothstep(0.0, 0.4, Left);
float R = 0.5 * Shape.y * Open * (1 + 0.012 * sin(Now * 2.3 + Seed * 9));
bool Pours = Shape.z > 4;
float Its = Pours ? 0 : Seed, Jag = 1 + 0.05 * sin(Turn * 3 + Its * 40) + 0.03 * sin(Turn * 7 + Its * 23);
float3 To;
if (UV.y < 1.5)
{
    float b = UV.y * 6.2831853;
    float Fat = Shape.y * 0.055 * (0.3 + 0.7 * Open) * (1 + 0.5 * sin(Turn * 9 + Seed * 20) * sin(Turn * 14 + Now * 0.8)) * saturate(Open * 8);
    Bent = normalize(float3(c * cos(b), -s * cos(b), 1.4 * sin(b)));
    To = float3(c, -s, 0) * (R * Jag + Fat * (cos(b) + 0.35)) + float3(0, 0, 0.6 + min(0.35 * Fat, 1.9) * sin(b));
    // NO MORE THAN FIVE FOLDS ROUND IT, however large it is: as many as fit lay like the teeth of a zip round Gravity Well (2026-12-30).
    On = float2(UV.y, UV.x * clamp(round(Shape.y / 14), 3, 5));
}
else
{
    To = float3(c, -s, 0) * R * Jag * (3 - UV.y) + float3(0, 0, 1);
    Bent = float3(0, 0, 1);
    On = To.xy;
}
Told = float4(See, t, UV.y < 1.5 ? 0 : (Pours ? 3 : 1) + clamp(Shape.x, 0, 1000) / 1000, R);
return To - P;
"""
#: STRANDS OF STRETCHED TAR HOLD AN ENEMY WHERE THIS STANDS and run along X to the place it is dragged to. They shoot out and hang through; then they
#: are pulled nearly straight, and the patch that holds them on the body slides with it to the other end, faster and faster. `Shape` is the way's
#: length and how thick a strand is where it holds. THREE STRANDS, A FOURTH THAT IS TORN and hangs from the body, THE PATCH, THEN DROPS that fall.
PULL = AGE + """
float Which = min(floor(UV.x), 10), s = P.x / 100, k = Which;
float Drop = Which - 5, Fell = 0;
if (Drop >= 0)
{
    float Falls = Now / 0.55 + frac(Drop * 0.37 + Seed * 5);
    k = fmod(Drop, 3);
    s = 0.2 + 0.6 * frac(sin(floor(Falls) * 12.9 + Drop * 78.2) * 437.5);
    Fell = frac(Falls);
}
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453) - 0.5;
bool Torn = k > 2.5;
float Shot = saturate(t / 0.09 - k * 0.22);
float Pull = When.y > 0 ? saturate((t - 0.14) / max(When.y - 0.26, 0.08)) : 0;
Pull *= Pull;
float Loose = When.y > 0 ? 1 - smoothstep(0.12, 0.24, t) : 0.5;
float Long = Shape.x, From = Pull * Long, Mid = 0, Fan = 0;
// ITS CORNERS STAND STILL along the way, and it is as thick as nothing where its tip has not come yet or its end has gone. Drawn long out of the
// body instead, a corner went a metre and a half in one picture, and the engine found nothing of it in the picture before: loose grains (2026-12-24).
float Begins = min(From + 6, Long), Whole = Torn ? min(0.3 * Long, 46) : Long - 6, Tip = Torn ? Begins + Whole * Shot : 6 + Whole * Shot;
float3 To = float3((Torn ? Begins : 6) + Whole * s, 0, 0);
// APART IN THE MIDDLE by more than a strand is thick, or they were drawn as one bundle of hair (2026-12-24).
float Side = Torn ? 1.5 : k - 1;
// ITS SPREAD AND ITS SAG GO BY WHAT IS LEFT between the body, which comes along, and the hand.
float Rest = Torn ? s : saturate((To.x - Begins) / max(Long - Begins, 1));
Mid = 4 * Rest * (1 - Rest);
Fan = pow(1 - Rest, 1.6);
To.y = Side * Shape.y * (0.75 * Fan + (Torn ? 0.5 : 1.25 * Mid) + 0.10) + Lot.x * 4 * Fan + Mid * (Loose * 14 * Lot.z + 1.2 * sin(Now * 5 + k * 2));
To.z = (k == 1 ? 0.9 : -0.5) * Shape.y * Fan - (Torn ? 62 * s * s + 5 * s * sin(Now * 6) : Mid * (5 + 2 * k + Loose * (14 + 15 * k + 14 * Lot.z)) * saturate(Long / 220)) + Mid * sin(Now * 7 + k);
float About = (UV.x - Which) / 0.96 * 6.2831853, Goes = saturate(Left / 0.12);
On = float2(Which + About / 6.2831853, s * Long / 60);
Told = float4(See, t, Which, 1);
if (Which < 3.5)
{
    // AS THICK AS A WRIST WHERE IT STICKS, spread out on the skin; within 20 cm as thin as a finger; thick again in the hand that pulls.
    float Past = To.x - Begins, Off = max(Past - 8, 0), Before = Tip - To.x;
    float Fat = 0.19 + 0.27 * exp(-Off / 8) + 0.30 * exp(-Off * Off / 14) + (Torn ? 0.14 * exp(-Before * Before / 30) : 0.26 * exp(-Before / 9));
    // ONE HEAVY PLACE that runs along it.
    Fat += Torn ? 0 : 0.09 * pow(saturate(sin(s * (9 + 5 * Lot.x) + k * 2 - Now * 1.6)), 6);
    Fat *= Shape.y * (1 + 0.3 * Lot.z);
    // NEVER UNDER THREE DRAWN PIXELS, or three centimetres: `Drawn` is how many pixels a centimetre has there. TOGETHER AT BOTH ENDS, or one looks
    // into a cut pipe; pointed while it flies.
    // AND TWICE AS THICK, or the engine's edge smoothing mixes the floor of the picture before into a strand that moves (2026-12-24).
    Fat = max(1.9 * Fat, max(3.5, 3.5 / Drawn)) * (Shot < 1 ? sqrt(saturate(Before / 30)) : saturate(Before / 2 + 0.15)) * saturate(Past / 4 + 0.15) * (Past < 0 || Before < 0 ? 0 : 1) * Goes;
    Bent = float3(0, cos(About), sin(About));
    To += Bent * Fat;
    Told.w = Fat;
}
else if (Which < 4.5)
{
    float Grown = saturate(t / 0.07) * Goes, Turn = P.y * Grown / 15, c = cos(Turn), n = sin(Turn), Thick = 15.5 + P.x * Grown;
    To = float3(From + Thick * c, Thick * n, P.z * 1.35 * Grown - 1);
    Bent = float3(N.x * c - N.y * n, N.x * n + N.y * c, N.z);
}
else
{
    To += P * 1.5 * saturate(Fell * 5) * saturate((1 - Fell) * 8) * Goes * (Shot >= 1 && To.x > Begins + 10 ? 1 : 0);
    To.z -= 150 * Fell * Fell;
    Bent = N;
}
return To - P;
"""
#: BROKEN BLACK GLASS STANDS OUT OF THE BODY round which this stands, in three bundles, at a shoulder, in the back and at a thigh, each in a crater of
#: its own. `Shape` is the body's height and its width, and WHICH BUNDLE THIS IS, from 1: then only that one is drawn, its root where this stands and
#: pointing along X, so that the game can stand it on a bone. At 0 all three stand round the middle.
STUCK = AGE + """
float k = min(floor(UV.x), 11);
bool Crater = k > 8.5;
float Bundle = Crater ? k - 9 : floor(k / 3), Nth = Crater ? 0 : k - Bundle * 3;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453);
float Turn = Bundle * 2.0944 + Seed * 6.2832 + 0.5 * sin(Seed * 50 + Bundle), Tall = Shape.x / 130;
// HOW HIGH ON THE BODY, how far from its middle, and how steeply upward each bundle stands.
float High = Bundle < 0.5 ? 0.36 : Bundle < 1.5 ? 0.14 : -0.24, Off = Bundle < 1.5 ? 0.235 : 0.27, Rise = Bundle < 0.5 ? 0.95 : Bundle < 1.5 ? 0.45 : 0.1;
float3 Out = normalize(float3(cos(Turn), sin(Turn), Rise)), Beside = float3(-sin(Turn), cos(Turn), 0), Above = cross(Out, Beside);
float3 Root = float3(cos(Turn), sin(Turn), 0) * Shape.y * Off + float3(0, 0, High * Shape.x);
if (Shape.z > 0.5)
{
    Out = float3(1, 0, 0);
    Beside = float3(0, 1, 0);
    Above = float3(0, 0, 1);
    Root = 0;
}
float In = saturate((t - Bundle * 0.03 - Nth * 0.015) / 0.07), Goes = saturate(Left / 0.3), Big = Tall * Goes * (In > 0 ? 1 : 0) * (Shape.z > 0.5 && abs(Shape.z - 1 - Bundle) > 0.5 ? 0 : 1);
float3 D = Out;
if (!Crater)
{
    // ONE LONG ONE AND TWO SHORTER ONES in each bundle, each its own way.
    float Spin = Lot.x * 6.2832, Apart = Nth < 0.5 ? 0.22 : 0.62 + 0.3 * Lot.y;
    D = normalize(Out + (Beside * cos(Nth * 2.6 + Spin) + Above * sin(Nth * 2.6 + Spin)) * Apart);
    Beside = normalize(cross(float3(0.13, 0.31, 0.94), D));
    Above = cross(D, Beside);
    float3 Rolled = Beside * cos(Spin) + Above * sin(Spin);
    Above = cross(D, Rolled);
    Beside = Rolled;
}
float Long = Crater ? 1 : Nth < 0.5 ? 1.25 + 0.4 * Lot.z : 0.5 + 0.45 * Lot.z, Wide = Crater ? 0.95 : Nth < 0.5 ? 1.75 + 0.4 * Lot.y : 1.15 + 0.5 * Lot.y;
// A THIRD LARGER, or it was not recognised as glass from the game's camera (2026-12-24).
Long *= Crater ? 1 : 1.33;
Wide *= Crater ? 1 : 1.33;
// IT BREAKS OUT FROM ITS ROOT, and its corners stand still while it does: only where its point has passed has it any thickness.
float There = Crater ? 1 : saturate((In * 1.35 - (P.x + 9) / 43) / 0.35);
float3 To = Root + D * (P.x * Long + (Crater ? 2.5 : 0)) * Big + (Beside * P.y + Above * P.z) * Wide * Big * There;
// A LENGTH THAT IS STRETCHED turns its faces outward.
Bent = normalize(D * N.x / Long + (Beside * N.y + Above * N.z) / Wide);
On = float2((UV.x - k) / 0.96, UV.y);
Told = float4(See, t, k, Lot.y);
return To - P;
"""
#: STRANDS OF SLIME THAT HANG from a hand, an elbow or the chin while the slime lies on the body. `Shape` is how long the longest is and how thick.
HANG = AGE + """
float k = min(floor(UV.x), 3), s = UV.y, About = (UV.x - k) / 0.96 * 6.2831853;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453);
if (Shape.z > 0.5)
{
    // EACH STRING IS A DROP THAT FALLS instead (`FCataclysmVoidFormAsk::bFalls`), again and again: `Shape.x` is how far, and it takes as long as anything that
    // falls does. It swells where it comes out, and is as thick as nothing before it falls anew.
    float Takes = sqrt(max(Shape.x, 10) / 490), Each = Takes + 0.25 + 0.5 * Lot.x, Goes = frac(Now / Each + Lot.y) * Each, Fell = Goes / Takes;
    float Full = saturate(t / 0.2) * saturate(Left / 0.2) * saturate(Goes * 9) * saturate((1 - Fell) * 10), Thick = Shape.y * sqrt(saturate(s * (1 - s))) * Full;
    Bent = float3(cos(About), sin(About), 0);
    On = float2(k + About / 6.2831853, s);
    Told = float4(See, t, 0, Thick);
    return float3((Lot.x - 0.5) * 8, (Lot.z - 0.5) * 8, -Shape.x * Fell * Fell - 2.4 * Shape.y * Full * (s - 0.5)) + float3(P.xy * Thick, 0) - P;
}
float Slow = 0.5 + 0.5 * sin(Now * (1.6 + Lot.x) + k * 2.4), Long = Shape.x * (0.35 + 0.65 * Lot.y) * (0.65 + 0.35 * Slow) * saturate(t / 0.2) * saturate(Left / 0.2);
float Fat = 0.5 * Shape.y * (0.28 + 1.1 * pow(1 - s, 4) + 0.75 * exp(-pow((s - 0.88) * 11, 2))) * saturate(Long / 4);
Bent = float3(cos(About), sin(About), 0);
float3 To = float3((Lot.x - 0.5) * 6 + 2.5 * s * s * sin(Now * 3 + k), (Lot.z - 0.5) * 6 + 2.5 * s * s * cos(Now * 2.6 + k), -Long * s) + float3(P.xy * Fat, 0);
On = float2(k + About / 6.2831853, s * Long / 40);
Told = float4(See, t, 0, Fat);
return To - P;
"""
#: THE WET BLACK SKIN of every form, its height bent into the light as in `generate_ground_looks.py`. `Pale` is what is not quite black.
#: The line of `WET_ONLY` that says how high its folds are here and a pixel further.
FOLDS = "float H = HIGH(On), Hx = HIGH(On + Ux) - H, Hy = HIGH(On + Uy) - H;\n"
WET_ONLY = """
float2 Ux = DDX(On), Uy = DDY(On);
const float2 Moved = float2(0.31, 0.17);
#define HIGH(U) (Noise.SampleGrad(NoiseSampler, U, Ux, Uy).r + 0.5 * Noise.SampleGrad(NoiseSampler, (U) * 3 + Moved, Ux * 3, Uy * 3).r)
float H = HIGH(On), Hx = HIGH(On + Ux) - H, Hy = HIGH(On + Uy) - H;
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N);
float3 A = cross(Py, Nn), B = cross(Nn, Px);
float Area = dot(Px, A);
Skin = normalize(abs(Area) * Nn - 2.6 * sign(Area) * (Hx * A + Hy * B) + Nn * 0.0000001);
float Deep = saturate(H / 1.5);
Rough = 0.09 + 0.24 * (1 - Deep);
Spec = 0.6;
float Rim = pow(1 - saturate(dot(Skin, V)), 2.2);
float3 Back = reflect(-V, Skin);
// HIGHLIGHTS THAT NEED NO LIGHT, from above and a little behind, broken up by the skin: a small sharp one, and a soft one that shows the
// roundness of what is black.
float Up = saturate(dot(Back, normalize(float3(0.35, -0.3, 0.89))));
float Shine = pow(Up, 70) + 0.09 * pow(Up, 9) * (0.3 + 0.7 * Deep);
// AND A WET EDGE, grey and broken up by the skin, never a whole line: on a floor as black as it is nothing else shows its shape.
float Wet = pow(Rim, 1.4) * Deep * Deep;
Glow = Violet * Rim * Edge * (0.3 + 0.9 * Deep) + lerp(float3(1, 1, 1), Violet, 0.35) * Shine * Sheen + float3(0.55, 0.53, 0.62) * Wet * 0.07;
float3 Skins = float3(0.006, 0.005, 0.008) * (0.4 + 1.2 * Deep);
"""
WET = WET_ONLY + """
// FINE DOTS where it must be seen through.
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots || Told.y <= 0 ? 0 : 1;
"""
ARM_SKIN = WET + """
// FOLDS RUN ROUND IT, closer on the side of the suckers, uneven, dark in their depth.
if (Told.z < 1.5)
{
    // WET AND BLACK, its lights grey and long, not violet: with the slime's fine bumps it glittered.
    Skin = normalize(lerp(Nn, Skin, 0.25));
    Rough = 0.20 + 0.15 * (1 - Deep);
    Rim = pow(1 - saturate(dot(Skin, V)), 2.4);
    Up = saturate(dot(reflect(-V, Skin), normalize(float3(0.15, -0.3, 0.94))));
    Glow = float3(0.78, 0.80, 0.86) * (0.55 * pow(Up, 30) + 0.10 * pow(Up, 4)) * (0.35 + 0.65 * Deep) * Sheen + float3(0.40, 0.42, 0.52) * Rim * 0.035;
    float Fold = 0.5 + 0.5 * sin(On.y * 21 + 3.2 * (H - 0.75) + 1.3 * sin(On.x * 3.1416)), Deeper = lerp(0.35, 1, saturate(Told.w * 2));
    float Slope = cos(On.y * 21 + 3.2 * (H - 0.75) + 1.3 * sin(On.x * 3.1416)) * Deeper;
    Skin = normalize(Skin - 0.35 * Slope * normalize(sign(Area) * (Uy.y * B + Ux.y * A) + 0.0000001));
    Glow *= lerp(1, 0.12 + 0.88 * Fold * Fold, Deeper);
    Skins = lerp(Skins, float3(0.030, 0.026, 0.034), 0.5 * Fold);
}
else if (Told.z < 3.5)
{
    // THE CUPS ARE PALER THAN THE SKIN, so that they are seen on a dark floor, and dark inside.
    float Lip = 1 - smoothstep(2.55, 2.85, Told.z);
    Skins = lerp(float3(0.03, 0.015, 0.03), float3(0.21, 0.17, 0.18) * (0.55 + 0.6 * Deep), Lip);
    Rough = 0.28;
    Glow *= 0.5;
}
else if (Told.z < 5.5)
{
    Skins = float3(0.50, 0.44, 0.34) * (0.35 + 0.8 * saturate(Told.z - 4));
    Rough = 0.35;
    Glow *= 0.25;
}
else if (Told.z < 7.5)
{
    // THE EDGE OF ITS HOLE: wet and black, its lights grey like the arm's. Only its dark places keep a little violet.
    Skin = normalize(lerp(Nn, Skin, 0.55));
    Glow = lerp(dot(Glow, float3(0.33, 0.34, 0.33)).xxx * float3(0.95, 0.96, 1.08), Glow, 0.25) * 0.5;
}
else if (Told.z > 9.5)
{
    // PIECES OF THE FLOOR: dry stone, and nothing of the slime's light.
    Skin = normalize(Nn + 0.35 * (Skin - Nn));
    // AS DARK AND AS GREY AS THE STONE BESIDE THEM: they were up to 60 steps of 255 lighter and read as cardboard (2026-12-24). With its grain, and
    // darker where it broke (`On.y` runs up its broken side and is 2 on its top).
    Skins = float3(0.049, 0.047, 0.043) * (0.42 + 1.00 * Deep) * (On.y < 1.5 ? 0.5 : 1);
    Glow = 0;
    Rough = 0.9;
    Spec = 0.25;
}
else if (Told.z > 7.5)
{
    Skins = 0;
    Glow = 0;
    Rough = 1;
    Spec = 0;
}
return Skins;
"""
TEAR_SKIN = WET + """
float In = Told.z - 1;
if (Told.z < -0.5)
{
    // THE RIM OF THE HOLE WHERE AN EYE WAS: one thin violet line all round, broken up a little by the skin, so that a black hole is seen in a dark face.
    Glow += Violet * (0.35 + 0.35 * Deep);
}
else if (Told.z > 2.5)
{
    // AND NOTHING BUT BLACK IN IT.
    Glow = 0;
    Skins = 0;
    Rough = 1;
    Spec = 0;
}
else if (Told.z > 0.5)
{
    // BEHIND THE EDGE: black, as the hole is, and far in a deep violet haze that wanders slowly. IN WAVES, NOT IN THE PICTURE OF THE NOISE: that
    // has steep steps, and drawn so wide they looked like lit windows (2026-12-23). It is only the grain. NOTHING IN IT SHINES.
    const float2 Grain = float2(0.35, 0.5);
    float Fine = Noise.SampleGrad(NoiseSampler, On * Grain + float2(Now * 0.03, Now * 0.02), Ux * Grain, Uy * Grain).r;
    float2 Q = On + 0.35 * float2(sin(On.y * 3.1 + Now * 0.6), sin(On.x * 2.3 - Now * 0.45));
    float Haze = 0.5 + 0.22 * sin(Q.x * 2.1 + Q.y * 1.7 + Now * 0.33) + 0.17 * sin(Q.x * 3.7 - Q.y * 2.9 - Now * 0.41) + 0.11 * sin(Q.x * 6.3 + Q.y * 5.1 + Now * 0.7);
    // How far in it is, is measured across the slit: toward its middle it drew a star.
    float Far = saturate(1 - pow(On.y / max(0.46 * Told.w, 0.05), 2)) * saturate(In * 2.5);
    float Light = Far * Far * pow(saturate(Haze), 3) * lerp(0.5, 1.15, Fine);
    Glow = Violet * Violet * Light * (0.30 + 2.2 * exp(-9 * Told.y)) * saturate(Told.w * 3);
    Skins = float3(0.002, 0.0015, 0.003);
    Rough = 1;
    Spec = 0;
}
return Skins;
"""
#: THE DEPTH IS DRAWN, the floor stays whole: from each pixel the look goes on into a round shaft until it meets the wall or the ground. The
#: model stands unturned, so the world's directions are its own. WHERE SLIME POURS IN (its third number is 3 and more, not 1) it comes over the rim all round and
#: runs down the wall in tongues of unequal length, 18 to 120 cm, black with a few wet lights that fall with it, and is lost in the dark: the camera sees the far wall.
HOLE_SKIN = WET + """
if (Told.z > 0.5)
{
    bool Pours = Told.z > 2.5;
    float Depth = (Told.z - (Pours ? 3 : 1)) * 1000, R = max(Told.w * 1.1, 1);
    float3 D = -V;
    D.z = min(D.z, -0.05);
    float a = max(dot(D.xy, D.xy), 0.0001), b = dot(On, D.xy), Far = (sqrt(max(b * b + a * (R * R - dot(On, On)), 0)) - b) / a;
    float Down = -D.z * Far;
    bool Ground = Down > Depth;
    if (Ground) { Far = -Depth / D.z; Down = Depth; }
    float2 At = On + D.xy * Far;
    float3 Q = float3(At, Down);
    float2 Gx = float2(length(DDX(Q)) / 110, 0), Gy = float2(0, length(DDY(Q)) / 110);
    // FOLDS GO DOWN THE WALL, turning a little, and are swallowed slowly.
    float2 U = Ground ? At / 90 + Now * float2(0.03, 0.05) : float2((atan2(At.y, At.x) / 6.2831853 + Down * 0.0008) * 5, Down / 150 - Now * 0.09);
    float f = Noise.SampleGrad(NoiseSampler, U, Gx, Gy).r, g = Noise.SampleGrad(NoiseSampler, U * 3 + 0.37, Gx * 3, Gy * 3).r;
    float Fold = saturate(f * 1.3 - 0.15 + 0.35 * (g - 0.5)), Near = exp(-Down / max(R, 40)), Low = Depth > 1 ? saturate(Down / Depth) : 0;
    // BLACK FIRST: violet only as strings far down, and the folds just under the edge catch a little light.
    Glow = Violet * Violet * (Ground ? 0.03 + 0.5 * pow(f, 5) : 0.10 * pow(Low, 3) * (0.1 + 1.2 * Fold)) * saturate(Depth / 60)
        + lerp(float3(1, 1, 1), Violet, 0.6) * pow(Fold, 7) * Near * 0.12 * saturate(Depth / 60);
    Skins = float3(0.006, 0.0045, 0.008) * Fold * Near;
    if (Pours && !Ground)
    {
        float Round = atan2(At.y, At.x), Long = max(58 + 30 * sin(Round * 5 + 1.3) + 22 * sin(Round * 11 + 4.0) + 12 * sin(Round * 23 + 2.0), 18);
        float Tongue = smoothstep(Long, 0.35 * Long, Down), Falls = Noise.SampleGrad(NoiseSampler, float2(Round / 6.2831853 * 12, Down / 260 - Now * 0.58), Gx, Gy).r;
        Skins = lerp(Skins, float3(0.006, 0.005, 0.009), Tongue);
        Glow = lerp(Glow, float3(0.72, 0.74, 0.86) * 0.30 * smoothstep(0.62, 0.85, Falls) * exp(-Down / 60), 0.92 * Tongue);
    }
    Skin = float3(0, 0, 1);
    Rough = 1;
    Spec = 0;
}
else
{
    // A LARGE ONE'S EDGE is dull, with a wet light here and there and none at equal steps.
    float Large = smoothstep(60, 120, Told.w), Lit = smoothstep(0.55, 0.80, HIGH(On * float2(0.2, 0.61)) / 1.5);
    Glow *= lerp(1, 0.10 + 0.55 * Lit, Large);
    Rough = lerp(Rough, 0.6, Large);
}
return Skins;
"""
#: TAR: smooth, without any fibre, one narrow wet line along its upper side where it is thick enough to show one. The patch on the body
#: has the slime's own skin.
THREAD_SKIN = WET + """
bool Patch = Told.z > 3.5 && Told.z < 4.5;
Skin = normalize(lerp(Nn, Skin, Patch ? 0.45 : 0));
Rough = 0.30;
Spec = 0.35;
float Lights = saturate(dot(Skin, normalize(V + normalize(float3(-0.25, 0.1, 1.0)) * 1.1)));
// ONE NARROW WET LINE, only where the strand is thick enough for it: under a pixel wide it was drawn as loose dots. `Told.w` is how thick it is.
float Runs = 0.55 + 0.45 * sin(On.y * 7.3 + Told.z * 2.1 - Now * 1.3);
Glow = float3(0.72, 0.76, 0.85) * (0.62 * smoothstep(0.970, 0.996, Lights) * Runs * Runs * (Patch ? 0.7 : smoothstep(1.2, 3.0, Told.w)) + 0.010 * pow(Lights, 4)) * Sheen;
return float3(0.006, 0.005, 0.007);
"""
#: BLACK GLASS: each face takes the light as a whole, some bright and some black, and its broken edges glint white in places. What little violet
#: there is lies in the crater the pieces stand in.
SHARD_SKIN = WET + """
bool Crater = Told.z > 8.5;
Skin = normalize(lerp(Nn, Skin, Crater ? 0.7 : 0.16));
if (Crater)
{
    // TORN AND BLACK, and light only down in the crack.
    float Down = smoothstep(0.62, 0.80, On.y), Beats = 0.8 + 0.2 * sin(Now * 3.1 + Told.w * 6.28);
    Skins = float3(0.012, 0.010, 0.014);
    Glow = Glow * (1 - Down) * 0.4 + Violet * Violet * Down * (0.16 * Beats + 0.5 * exp(-9 * Told.y));
    return Skins;
}
float Sides = 3 + fmod(Told.z, 3), Way = On.x * Sides, Face = floor(Way + 0.001), Beside = abs(frac(Way) - 0.5) * 2;
float Own = frac(sin(Face * 12.9 + Told.z * 78.2) * 437.5453);
Rough = 0.34;
Spec = 0.2;
float Light = saturate(dot(reflect(-V, Skin), normalize(float3(0.35, -0.3, 0.89))));
float Edges = smoothstep(1 - min((abs(DDX(Way)) + abs(DDY(Way))) * 1.6 + 0.04, 0.24), 1.0, Beside) * smoothstep(0.60, 0.76, HIGH(float2(Told.z * 0.13 + Face * 0.31, On.y * 0.7)) / 1.5 + 0.12);
Glow = float3(0.80, 0.84, 0.95) * (0.13 * pow(Light, 24) + 0.03 * pow(Light, 3) + 0.012 * Own + 0.54 * Edges) * Sheen;
return float3(0.004, 0.004, 0.006) + 0.004 * Own;
"""
FORMS = {"Arm": (BEND, ARM_SKIN, False), "Tear": (SLIT, TEAR_SKIN, True), "Hole": (THROAT, HOLE_SKIN, False), "Threads": (PULL, THREAD_SKIN, False), "Shards": (STUCK, SHARD_SKIN, False),
         "Drips": (HANG, THREAD_SKIN, False)}
#: WHEN THE MOUTH IS HOW FAR OPEN. It grows out of nothing, gapes, SNAPS SHUT in a seventh of a second and is drawn back.
JAWS = AGE + """
Told = float4(See, t, saturate(t / 0.16), Left);
float Gape = smoothstep(0.02, 0.2, t) * (0.94 + 0.06 * sin(Now * 9 + Seed * 9));
float Bite = saturate((0.40 - Left) / 0.14);
// `Shut` KEEPS IT CLOSED but for its lips, which work a little.
float Lips = saturate(Shut) * (1 - 0.05 * (0.5 + 0.5 * sin(Now * 2.1 + Seed * 40)));
return Gape * (1 - Bite * Bite) * (1 - Lips);
"""
#: WHERE THE EYE LOOKS AND HOW FAR IT IS OPEN. It opens slowly, looks about in small jumps, and shuts. `Look` is up and to the side, in degrees.
LIDS = AGE + """
Told = float4(See, t, saturate(t / 0.2), Left);
float Beat = Now * 1.4 + Seed * 31, Whole = floor(Beat);
float2 Last = frac(sin(float2(Whole * 12.9, Whole * 39.3) + Seed * 7) * 43758.5453) - 0.5;
float2 Next = frac(sin(float2((Whole + 1) * 12.9, (Whole + 1) * 39.3) + Seed * 7) * 43758.5453) - 0.5;
// UP TOWARD THE CAMERA, which stands up to 35 degrees above where the eye is turned.
Look = lerp(Last, Next, smoothstep(0.88, 1.0, Beat - Whole)) * float2(16, 26) + float2(16, 0);
LooksUp = 0;
// WIDER THAN THE MODEL'S OWN 1: there the upper lid stops 19 degrees above the middle, and from the camera it hid the iris (2026-12-24).
return 2.2 * smoothstep(0.08, 0.34, t) * smoothstep(0.1, 0.24, Left);
"""
#: The size of what has a model of its own, after its text has opened it. `Shape` is its depth and its width; the mouth's model is 220 cm deep
#: and 200 wide, the eye's 100 all round.
GROWS = """
float Grown = Told.z - 1;
float Big = (1 + 2.2 * Grown * Grown * Grown + 1.2 * Grown * Grown) * smoothstep(0.0, 0.16, Told.w);
float3 To = P + Moved + float3(0, sin(Now * 7 + Feel.y * 6.28), cos(Now * 5 + Feel.y * 6.28)) * Feel.x * 9;
"""
GROWN = {"Mouth": GROWS + "return To * float3(Shape.x / 220, Shape.y / 200, Shape.y / 200) * Big - P;",
         "Eye": GROWS + "return To * (Shape.y / 100) * Big - P;"}
#: THE EYE'S IRIS HAS LIGHT OF ITS OWN THAT LASTS TO PLAY DISTANCE: `EYE_LIGHT` stands in the eye's skin in place of `FLESH_LIGHT`. The iris is a disc of thin rays, and from near as from the game's camera
#: its picture holds 3 in 100 of full light on average (measured 2027-01-02). A rule that left out what is under 3 in 100 kept a few flecks of it, and every eye was a black ball. Slit, lids and ball are 0
#: in the picture and stay black.
FLESH_LIGHT = "Violet * (Of.b * 1.7 + "
EYE_LIGHT = "lerp(Violet, float3(1, 1, 1), 0.22) * 0.75 * (1 - exp(-18 * max(Of.b - 0.006, 0))) + Violet * ("
FLESH_SKIN = """
float2 Ux = DDX(UV), Uy = DDY(UV);
float3 Of = Mask.SampleGrad(MaskSampler, UV, Ux, Uy).rgb, Skins = Colour.SampleGrad(ColourSampler, UV, Ux, Uy).rgb * Of.g;
// BLACK WHERE IT IS SLIME: only what is light in the picture, teeth and iris, stays as light as it is.
Skins *= lerp(0.35, 1, smoothstep(0.12, 0.4, max(Skins.r, max(Skins.g, Skins.b))));
// DARKER THE DEEPER it lies in a fold or a throat, as the model's own colour says.
Skins *= 1 - 0.9 * saturate(Fold);
// SHUT, ITS SKIN IS DRAWN LONG over the front, and the folds of its picture became pale stripes in the sun (2026-12-24): flatter then, and duller.
float Wide = saturate(Open * 1.6);
float2 Bump = (Normals.SampleGrad(NormalsSampler, UV, Ux, Uy).rg * 2 - 1) * lerp(0.45, 1, Wide);
// THE PICTURE'S DIRECTIONS FROM THE SCREEN, because the corners have moved and the model's own no longer fit.
float3 Px = DDX(Where), Py = DDY(Where), Nn = normalize(N), A = cross(Py, Nn), B = cross(Nn, Px);
float3 T = A * Ux.x + B * Uy.x, S = A * Ux.y + B * Uy.y;
float Most = sign(dot(Px, A)) / sqrt(max(max(dot(T, T), dot(S, S)), 0.0000000001));
Skin = normalize((T * Bump.x + S * Bump.y) * Most + Nn * sqrt(saturate(1 - dot(Bump, Bump))) + Nn * 0.0001);
Rough = lerp(max(Of.r, 0.42), Of.r, Wide);
Spec = lerp(0.16, 0.6, Wide);
float Up = saturate(dot(reflect(-V, Skin), normalize(float3(0.35, -0.3, 0.89))));
float Shine = (pow(Up, 70) + 0.09 * pow(Up, 9)) * saturate(1.2 - 2 * Rough) * lerp(0.4, 1, Wide);
Glow = Violet * (Of.b * 1.7 + 0.2 * Edge * pow(1 - saturate(dot(Skin, V)), 5) * Of.g) + Shine * Sheen * Of.g
    + float3(0.55, 0.53, 0.62) * pow(1 - saturate(dot(Skin, V)), 2.4) * saturate(1.2 - 2 * Rough) * Of.g * 0.16;
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots || Told.y <= 0 ? 0 : 1;
return Skins;
"""
#: THE SLIME THAT COMES OVER THE PLAYER'S OWN BODY, out of the hands: a second material on the body, `FCataclysmVoidSlime` lays it on. Everything is
#: measured on the body AS ITS MODEL WAS MADE, before its bones move it, so nothing has to be told each frame. `HandR` and `HandL` are where the
#: wrists are in the model, `ReachR` and `ReachL` how far from them it comes, in cm; 0 is not at all, and more than the body's height is all of it.
COAT = """
float Out = saturate((Now - BornAt) / 0.22), Share = (1 - (1 - Out) * (1 - Out)) * saturate((ClosesAt + 0.3 - Now) / 0.3);
float In = max(ReachR > 0 ? ReachR * Share - length(P - HandR) : -1000, ReachL > 0 ? ReachL * Share - length(P - HandL) : -1000);
"""
#: IT MOVES THE BODY'S OWN SKIN BY LESS THAN HALF A CENTIMETRE: moved further, each side of a hard edge went its own way and it tore into feathers
#: (2026-12-23). How thick it looks is in its light. What hangs from it is the form `Drips`.
COAT_MOVES = COAT + """
float On = smoothstep(0.0, 5.0, In);
return N * On * (0.28 + 0.12 * sin(P.z * 0.21 + P.x * 0.13 + Now * 1.7));
"""
#: LAID ON IN ONE SLANTING WAY, for its torn edge only, because the body's own picture is cut up into pieces; drawn out in height, and it runs down.
COAT_ON = "return float2((P.x + 0.7 * P.y) / 30, (P.z + 0.2 * P.y) / 78 + Now * 0.035);"
#: ITS FOLDS ONCE FROM THE SIDE AND ONCE FROM THE FRONT, whichever the skin faces (`Own`, before the bones move it). Laid on in one slanting way
#: they were drawn out sideways wherever the skin lay across it, and ran round trunk and arms like wound cord (2026-12-24).
COAT_FOLDS = """
float Faces = smoothstep(0.35, 0.65, abs(Own.x) / (abs(Own.x) + abs(Own.y) + 0.001));
float3 Rx = DDX(P), Ry = DDY(P);
#define FOLD(U, X, Y) (Noise.SampleGrad(NoiseSampler, U, X, Y).r + 0.5 * Noise.SampleGrad(NoiseSampler, (U) * float2(3, 2) + Moved, (X) * 3, (Y) * 3).r)
#define DOWN(Q, W) float2((Q).W / 24, ((Q).z + 5 * sin((Q).W * 0.23)) / 95 + Now * 0.035)
#define LAID(Q, W) FOLD(DOWN(Q, W), float2(Rx.W / 24, Rx.z / 95), float2(Ry.W / 24, Ry.z / 95))
#define ROUND(Q) lerp(LAID(Q, x), LAID(Q, y), Faces)
float H = ROUND(P), Hx = ROUND(P + Rx) - H, Hy = ROUND(P + Ry) - H;
"""
#: NOTHING VIOLET ON IT: deep black, strong wet lights and a grey-blue edge.
COAT_SKIN = WET_ONLY.replace(FOLDS, COAT_FOLDS) + COAT + """
float Ragged = In + (Noise.SampleGrad(NoiseSampler, On * 1.7 + 0.3, Ux * 1.7, Uy * 1.7).r - 0.5) * 11;
Cover = smoothstep(0.0, 0.9, Ragged);
float Runs = smoothstep(0.35, 0.75, H / 1.5);
Rough = 0.10 + 0.16 * (1 - Runs);
Skin = normalize(lerp(Nn, Skin, 0.6));
float Lights = saturate(dot(reflect(-V, Skin), normalize(float3(0.1, -0.25, 0.95))));
Glow = float3(0.78, 0.84, 0.95) * (0.9 * pow(Lights, 60) + 0.10 * pow(Lights, 7) * Runs) * Sheen + float3(0.30, 0.38, 0.50) * pow(Rim, 1.5) * 0.06;
return float3(0.005, 0.005, 0.007);
"""
COAT_SCALARS = {"ReachR": 0.0, "ReachL": 0.0}
MODELS = "/Game/Models/VoidForms"
OTHERS = ("edge", "floor", "ground", "small")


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


#: HOW MANY PIXELS THE GAME DRAWS FOR A CENTIMETRE THERE, before the picture is made as large as the screen. Never under 0.3, which is
#: 20 metres away: whatever view asks, a strand is not made thicker than ten centimetres by it.
DRAWN = "return max(0.5 * View.ViewSizeAndInvSize.y * View.ViewToClip[1][1] / max(length(There), 1), 0.3);"


def begun(name: str, both_sides: bool):
    """A wet black material with everything in it that each form is told."""
    replace(f"{fx.MATERIALS}/M_Void_{name}")
    made = fx.create(f"M_Void_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    fx.set_and_check(made, "two_sided", both_sides)
    g = fx.Graph(made)
    return made, g, told_to_all(g)


def told_to_all(g) -> dict:
    """What every form is told, by the names its texts use."""
    told = [g.node(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=at,
                   const_default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)) for at in (0, 3)]
    has = {"When": told[0], "Shape": told[1], "Now": g.node(unreal.MaterialExpressionTime),
           "See": g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=6, const_default_value=0.0),
           "P": g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
                       local_origin=unreal.LocalPositionOrigin.INSTANCE),
           "N": turned(g, g.node(unreal.MaterialExpressionVertexNormalWS), False),
           "Where": g.node(unreal.MaterialExpressionWorldPosition,
                           world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
           "V": g.node(unreal.MaterialExpressionCameraVectorWS)}
    # AT THE CORNER, because it says how thick a strand has to be there. The view's own numbers: the lines the game draws, not those of the screen.
    has["Drawn"] = code(g, DRAWN, {"There": g.node(unreal.MaterialExpressionWorldPosition,
                                                   world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE_NO_OFFSETS)}, ONE)
    has |= {key: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=key, default_value=value) for key, value in SCALARS.items()}
    violet = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Violet", default_value=unreal.LinearColor(*VIOLET, 1.0))
    has["Violet"] = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
    g.wire(violet, has["Violet"], "")
    return has


LOOKS = (("Glow", THREE), ("Skin", THREE), ("Rough", ONE), ("Cover", ONE), ("Spec", ONE))


def ended(made, g, offset, look):
    g.out(turned(g, offset, True), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS),
                       ("Cover", unreal.MaterialProperty.MP_OPACITY_MASK), ("Spec", unreal.MaterialProperty.MP_SPECULAR)):
        g.out((look, out), where)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    return made


def picture(g, texture, kind):
    return g.node(unreal.MaterialExpressionTextureObject, texture=texture, sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{kind}"))


def brought(name: str, word: str, words: str | None):
    """The model `tools/models/skill_import.py` brought in for this form, copied to the name the game loads, its pictures, and the text that
    moves it, if it has one. None when one of them is not there, and the log says which."""
    text = pathlib.Path(os.environ.get("CATACLYSM_MODEL_SCRIPTS") or pathlib.Path(__file__).resolve().parent / "models") / (words or "")
    there = sorted(str(path).split(".")[0] for path in unreal.EditorAssetLibrary.list_assets(MODELS))
    kept = f"{MESHES}/SM_Void_{name}"

    def first(kind, part):
        # THE SMALL ONES AND THOSE FOR THE GROUND, THE FLOOR AND A HOLE'S EDGE are other things than the large one that hangs in the air.
        names = [(path, path.rsplit("/", 1)[1].lower()) for path in there]
        return next((path for path, its in names if its.startswith(kind) and part in its and not any(no in its for no in OTHERS)), None)

    # THE MODEL ITSELF IS NOT IN THE REPOSITORY, only the copy the game loads: that one is kept, and its material alone is made anew.
    found = [first("sm_", word) or (kept if unreal.EditorAssetLibrary.does_asset_exist(kept) else None), first("t_", "colour"), first("t_", "normal"), first("t_", "rough")]
    if (words and not text.is_file()) or None in found:
        unreal.log(f"THE VOID'S {name.upper()} HAS NO MODEL: {text} is {'there' if text.exists() else 'not there'}, and of the assets {found}")
        return None
    if found[0] == kept:
        shape = unreal.EditorAssetLibrary.load_asset(kept)
    else:
        replace(f"{MESHES}/SM_Void_{name}")
        shape = unreal.EditorAssetLibrary.duplicate_asset(found[0], f"{MESHES}/SM_Void_{name}") or fx.stop(f"{found[0]} was not copied")
    unreal.log(f"The Void's {name.lower()} is {found[0]}")
    return shape, [unreal.EditorAssetLibrary.load_asset(path) for path in found[1:]], text.read_text(encoding="utf-8") if words else ""


def dressed(shape, made, g, has, facing, timed, pictures, offset) -> bool:
    """The skin of every model made in Blender, all from the one set of pictures."""
    colour, normals, mask = pictures
    # WITHOUT COLOURS OF ITS OWN every corner reads as white, which would mean the deepest fold everywhere.
    # A SCRIPT RUN HAS NO INSTANCE of this subsystem (Unreal 5.9), and the function needs none: the class's own object answers as well.
    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    coloured = meshes.has_vertex_colors(shape)
    if not coloured:
        unreal.log(f"{shape.get_name()} HAS NO COLOURS AT ITS CORNERS, so its folds are not darker")
    look = code(g, FLESH_SKIN.replace(FLESH_LIGHT, EYE_LIGHT) if shape.get_name() == "SM_Void_Eye" else FLESH_SKIN, {"N": carried(g, turned(g, facing, True)), "UV": g.node(unreal.MaterialExpressionTextureCoordinate),
                                "Told": carried(g, (timed, "Told")), "Open": carried(g, (timed, "return")), "V": has["V"], "Violet": has["Violet"], "Sheen": has["Sheen"], "Edge": has["Edge"],
                                "Where": has["Where"], "Fold": (g.node(unreal.MaterialExpressionVertexColor), "B") if coloured else g.number(0.0),
                                "Colour": picture(g, colour, "COLOR"), "Normals": picture(g, normals, "NORMAL"),
                                "Mask": picture(g, mask, "MASKS")}, THREE, LOOKS)
    skin = ended(made, g, offset, look)
    for part in range(len(shape.static_materials)):
        shape.set_material(part, skin)
    fx.save(shape)
    return True


def fleshed(name: str, word: str, words: str, timing: str, extra: tuple, rows: dict, feelers: int) -> bool:
    """A form with a model of its own: `timing` says how far open it is, `words` moves its corners, `GROWN` gives it its size."""
    got = brought(name, word, words)
    if not got:
        return False
    shape, pictures, text = got
    made, g, has = begun(name, False)

    def row(at):
        return g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=at)

    told = {key: has[key] for key in ("When", "See", "Now", "BornAt", "ClosesAt")}
    if "Shut" in timing:
        told["Shut"] = code(g, "return Shape.z;", {"Shape": has["Shape"]}, ONE)
    timed = code(g, timing, told, ONE, (("Told", FOUR), *extra))
    opened = code(g, text, {"P": has["P"], "N": has["N"], **{key: row(at) for key, at in rows.items()}, "Open": (timed, "return"),
                            **{key: (timed, key) for key, _ in extra}}, THREE, (("Facing", THREE),))
    # THE ONLY OUTPUT OF A NODE HAS NO NAME; beside others it is called "return".
    offset = code(g, GROWN[name], {"P": has["P"], "Moved": (opened, "return"), "Told": (timed, "Told"), "Shape": has["Shape"],
                                   "Feel": row(feelers), "Now": has["Now"]}, THREE)
    return dressed(shape, made, g, has, (opened, "Facing"), timed, pictures, offset)


def material(name: str, moves: str, skin: str, both_sides: bool, noise):
    made, g, has = begun(name, both_sides)
    if name in ("Threads", "Drips"):
        # THE SMOOTHING TAKES WHAT IS THIN AND MOVES FOR FLICKER and calms it away, unless it is told that the pixels themselves move.
        fx.set_and_check(made, "has_pixel_animation", True)
    if name == "Arm":
        # HOW UPRIGHT IT STANDS: what is up on the model, seen in the world.
        up = turned(g, g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), True)
        its_own = {"Up": g.node(unreal.MaterialExpressionComponentMask, r=False, g=False, b=True, a=False)}
        g.wire(up, its_own["Up"], "")
    else:
        its_own = {}
    its = code(g, moves, {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), **its_own,
                          **{key: has[key] for key in ("P", "N", "When", "Shape", "See", "Now", "BornAt", "ClosesAt", "Drawn")}}, THREE,
               (("Bent", THREE), ("On", TWO), ("Told", FOUR)))
    look = code(g, skin, {"N": carried(g, turned(g, (its, "Bent"), True)), "On": carried(g, (its, "On")), "Told": carried(g, (its, "Told")),
                          **{key: has[key] for key in ("V", "Now", "Violet", "Sheen", "Edge", "Where")},
                          "Noise": picture(g, noise, "MASKS")}, THREE, LOOKS)
    return ended(made, g, (its, "return"), look)


def coat(noise) -> None:
    """The slime over the player's own body, as `COAT` says."""
    replace(f"{fx.MATERIALS}/M_Void_Slime")
    made = fx.create("M_Void_Slime", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    fx.set_and_check(made, "used_with_morph_targets", True)
    fx.set_and_check(made, "tangent_space_normal", False)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    g = fx.Graph(made)
    asked = {name: g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
             for name, value in (SCALARS | COAT_SCALARS).items()}
    for name, value in (("Violet", VIOLET), ("HandR", (0.0, 0.0, 0.0)), ("HandL", (0.0, 0.0, 0.0))):
        told = g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value, 0.0))
        asked[name] = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
        g.wire(told, asked[name], "")
    now, place, facing = (g.node(kind) for kind in (unreal.MaterialExpressionTime, unreal.MaterialExpressionPreSkinnedPosition,
                                                    unreal.MaterialExpressionVertexNormalWS))
    where = {name: asked[name] for name in ("BornAt", "ClosesAt", "ReachR", "ReachL", "HandR", "HandL")}
    g.out(code(g, COAT_MOVES, where | {"Now": now, "P": place, "N": facing, "Own": g.node(unreal.MaterialExpressionPreSkinnedNormal)}, THREE),
          unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    on = code(g, COAT_ON, {"P": place, "Now": now}, TWO)
    look = code(g, COAT_SKIN, asked | {"Now": now, "P": carried(g, place),
                                       "Own": carried(g, g.node(unreal.MaterialExpressionPreSkinnedNormal)), "On": carried(g, on), "N": facing, "V": g.node(unreal.MaterialExpressionCameraVectorWS),
                                       "Where": g.node(unreal.MaterialExpressionWorldPosition,
                                                       world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE),
                                       "Noise": picture(g, noise, "MASKS")}, THREE, LOOKS)
    for out, into in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                      ("Skin", unreal.MaterialProperty.MP_NORMAL), ("Rough", unreal.MaterialProperty.MP_ROUGHNESS),
                      ("Cover", unreal.MaterialProperty.MP_OPACITY), ("Spec", unreal.MaterialProperty.MP_SPECULAR)):
        g.out((look, out), into)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def model(name: str, faces, look, reaches: float = 600.0) -> None:
    replace(f"{MESHES}/{name}")
    made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MESHES, unreal.StaticMesh, None) or fx.stop(f"no {name}")
    # A SLOT WITH THE MATERIAL IN IT. Without one the engine asks no material how the model is drawn, and leaves it out where it draws what is see-through:
    # Fold Space's floor and the lens were in no picture for that (2026-12-30). `set_material` makes none.
    slot = made.add_material(look)
    told = unreal.StaticMesh.create_static_mesh_description(made)
    group = told.create_polygon_group()
    told.set_polygon_group_material_slot_name(group, slot)
    vertices, built = {}, 0
    for number, face in enumerate(faces):
        places = [tuple(round(one, 3) for one in at) for at, _, _ in face]
        if len(set(places)) < 3:
            continue
        corners = []
        # THE ENGINE'S FRONT is the other way round from the order there.
        for place, (_, on, _) in reversed(list(zip(places, face, strict=True))):
            known = void_form_shapes.corner_key(name, number, face, place)
            if known not in vertices:
                vertices[known] = told.create_vertex()
                told.set_vertex_position(vertices[known], unreal.Vector(*place))
            one = told.create_vertex_instance(vertices[known])
            told.set_vertex_instance_uv(one, unreal.Vector2D(*on), 0)
            corners.append(one)
        told.create_triangle(group, corners)
        built += 1
    made.build_from_static_mesh_descriptions([told], False, False)
    if [one.get_editor_property("material_interface") for one in made.static_materials] != [look]:
        fx.stop(f"{name} has not its one material")
    # THE MATERIAL MOVES IT FAR OUT OF ITS OWN BOX, and outside its box it is not drawn. `reaches` is how far.
    for side in ("positive_bounds_extension", "negative_bounds_extension"):
        made.set_editor_property(side, unreal.Vector(reaches, reaches, reaches))
    if made.get_num_triangles(0) != built:
        fx.stop(f"{name}: {made.get_num_triangles(0)} faces instead of {built}")
    fx.save(made)


def test_floor() -> None:
    replace(f"{fx.MATERIALS}/M_FX_TestFloor")
    made = fx.create("M_FX_TestFloor", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    # THE BODIES OF THE PICTURES are painted with it too.
    fx.set_and_check(made, "used_with_skeletal_mesh", True)
    # OUR OWN BODIES ARE MOVED BY MORPH TARGETS: without this the engine draws its grey material on them in a packaged game.
    fx.set_and_check(made, "used_with_morph_targets", True)
    g = fx.Graph(made)
    g.out(g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Color", default_value=unreal.LinearColor(0.2, 0.2, 0.2, 1.0)),
          unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.node(unreal.MaterialExpressionScalarParameter, parameter_name="Rough", default_value=0.9), unreal.MaterialProperty.MP_ROUGHNESS)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def eye() -> bool:
    return fleshed("Eye", "eye", "skill_eye.ush", LIDS, (("Look", TWO), ("LooksUp", ONE)), {"A": 1}, 2)


def build() -> None:
    noise = unreal.EditorAssetLibrary.load_asset(f"{fx.TEXTURES}/T_FX_Noise") or fx.stop("T_FX_Noise is not there")
    # ONLY THESE OF `FORMS`, by their names with a comma between them, when one text was changed: the others keep their files.
    only = [name for name in os.environ.get("CATACLYSM_ONLY_THESE_FORMS", "").split(",") if name]
    for name, (moves, skin, both_sides) in {name: FORMS[name] for name in only or FORMS if name != "Eye"}.items():
        model(f"SM_Void_{name}", void_form_shapes.SHAPES[f"SM_Void_{name}"](), material(name, moves, skin, both_sides, noise))
    if "Eye" in only and not eye():
        fx.stop("the eye was not made")
    if only:
        unreal.log(f"Built only {', '.join(only)} of the Void's forms.")
        return
    more = [fleshed("Mouth", "mouth", "skill_mouth.ush", JAWS, (), {"A": 3, "B": 4, "C": 5}, 6),
            eye()]
    coat(noise)
    test_floor()
    unreal.log(f"Built {len(FORMS) + sum(more)} of the Void's forms.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the Void's forms raised {type(error).__name__}: {error}")
        sys.exit(1)
