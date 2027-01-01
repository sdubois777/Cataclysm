"""The ground of the Void's floating town, its torn side and the depth under it, all our own. Runs inside the editor:

    python tools/models/void_ground.py pictures <folder>
    python tools/run_editor_python.py --allow-rendering tools/generate_void_town.py

`CATACLYSM_VOID_TOWN` names the folder that the first wrote. Everything is made again from scratch into `/Game/Models/VoidTown`.
`CATACLYSM_VOID_TOWN_ONLY=materials` makes the materials alone, from the pictures already in the game; the folder is still read for its numbers.

THE GROUND'S WORDS (`GROUND`) ARE `shade` of `tools/models/void_ground.py`, line for line: that file says why each thing is as it is, and a change is made
there first and looked at; only where the ground falls toward its end do these go their own way, as earth and not as rock. What is added here is only how the game reads. Three things are asked of the floor itself and made in C++ while it is raised
(`FCataclysmTownSoil`): `Fields`, a picture of the whole floor with a point every 16.7 cm; `Whose`, which laying a place belongs to; `Layings`, what
each laying is. They are place-holders in the material until the game puts its own there.

HOW THE PAVING IS READ. The picture of the stones' middles is read point by point (`Load`), without smaller copies and without mixing: a mixed middle is
the middle of no stone. The others are read with the slope given by hand (`SampleGrad`): a place in them jumps from row to row, and the engine would take
the jump for a very far picture and draw a line at every joint.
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

HERE = "/Game/Models/VoidTown"
#: Pictures by name: whether its numbers are a colour, and how it is kept. "numbers" are neither squeezed nor made smaller nor mixed.
PICTURES = {"paving_colour": (True, "squeezed"), "paving_shape": (False, "squeezed"), "paving_middles": (False, "numbers"), "earth_colour": (True, "squeezed"),
            "earth_shape": (False, "squeezed"), "depth": (False, "squeezed")}
#: What earlier ones of these materials read and no one reads now: taken out of the game, each is a file the first floor of a game would wait for.
GONE = ("rock_colour", "rock_shape")
#: What the game sets for each floor: where its fields begin in the world, how far they reach, how high its ground lies, and its seed.
FLOOR = {"FromX": 0.0, "FromY": 0.0, "SpanX": 10000.0, "SpanY": 10000.0, "FloorAt": 0.0, "Seed": 0.0}

GROUND = """
static const float Sides[SIDES] = {EDGES};
struct FGround
{
    float Luck(int A, int B, int C)
    {
        uint H = uint(A) * 374761393u + uint(B) * 668265263u + uint(C) * 1274126177u;
        H = (H ^ (H >> 13)) * 1274126177u;
        return float((H ^ (H >> 16)) & 0xFFFFu) / 65535.0;
    }
    float Fit(float X, float A, float B) { return smoothstep(0, 1, (X - A) / (B - A)); }
    int Whole(float A, int B) { return A - B * floor(A / B); }
};
FGround G;
float2 P = Where.xy - float2(FromX, FromY), Span = float2(SpanX, SpanY), DX = ddx(Where.xy), DY = ddy(Where.xy);
const int Floor = (int)Seed;

// EARTH, in two lays of other size and turn. WHERE THE GROUND FALLS its picture goes down with it, or it would be drawn out into streaks there.
float2 Q = P + N.xy * 0.5 * clamp(FloorAt + 2 - Where.z, 0, 90), QX = ddx(Q), QY = ddy(Q);
float2 EA = Q / EARTH, EB = float2(0.83 * Q.x - 0.56 * Q.y + 211, 0.56 * Q.x + 0.83 * Q.y + 97) / (EARTH * 1.37);
float2 AX = QX / EARTH, AY = QY / EARTH;
float2 BX = float2(0.83 * QX.x - 0.56 * QX.y, 0.56 * QX.x + 0.83 * QX.y) / (EARTH * 1.37), BY = float2(0.83 * QY.x - 0.56 * QY.y, 0.56 * QY.x + 0.83 * QY.y) / (EARTH * 1.37);
float3 SA = EarthShape.SampleGrad(EarthShapeSampler, EA, AX, AY).rgb, SB = EarthShape.SampleGrad(EarthShapeSampler, EB, BX, BY).rgb;
float Share = G.Fit(0.5 + 0.5 * sin(P.x / 151 + 1.7 * sin(P.y / 203)) * sin(P.y / 167 + P.x / 390), 0.35, 0.65);
Share = G.Fit(Share + 0.12 * (SB.b - SA.b) * 16, 0.35, 0.65);
float3 Soil = lerp(EarthColour.SampleGrad(EarthColourSampler, EA, AX, AY).rgb, EarthColour.SampleGrad(EarthColourSampler, EB, BX, BY).rgb, Share);
// THE SECOND LAY IS TURNED, and so are its slopes.
float2 TA = SA.rg * 5 - 2.5, TB = SB.rg * 5 - 2.5;
float2 Slope = lerp(TA, float2(0.83 * TB.x + 0.56 * TB.y, -0.56 * TB.x + 0.83 * TB.y), Share);
float4 Here = Fields.SampleLevel(FieldsSampler, P / Span, 0);
// WHAT FEET AND RAIN HAVE DONE, from the floor: worn pale and smooth, or dirty and mossed over, and earth washed over the stones.
float4 Feet = Whose.SampleLevel(WhoseSampler, P / Span, 0);
// AND PAST THE DIRTIEST, what the Void's growth has drawn out of it: the picture holds -1.5 to 1.
float Use = Feet.b * 2.5 - 1.5, Pale = saturate(Use), Dirt = saturate(-Use), Drained = saturate(-2 - 2 * Use), Grain = lerp(SA.b, SB.b, Share) * 16 - 8, Wash = saturate(Feet.a + 0.10 * Grain * Feet.a);
float Moss = Dirt * G.Fit(Grain + 2.2 * Dirt, 0.2, 2.2);
Soil *= lerp(1, float3(1.38, 1.33, 1.25), Pale) * (1 + 0.45 * Wash) * lerp(1, float3(0.50, 0.57, 0.38), Moss) * lerp(1, 0.84, Dirt) * float3(0.84, 0.86, 0.90);
float Bed = JOINT + 6.0 * Wash + 1.4 * Dirt + 0.9 * Pale + 3.2 * G.Fit(Here.g * 3 - 1.2, 0.3, 0.75) + 2.5 * G.Fit(Here.b * 100 - 50, -5, 25);
float Z = Bed + 0.9 * Grain, Free = 1, Lit = 1;
Rough = 0.95;

// THE PAVING. First for the place itself, then, for the sun's small shadows, for up to three places toward the sun.
uint WhoseWide, WhoseHigh;
Whose.GetDimensions(WhoseWide, WhoseHigh);
const float2 SunWay = SUNWAY;
const int Steps = (int)Shadows;
[loop] for (int Step = 0; Step <= Steps; ++Step)
{
    float Go = Step == 0 ? 0 : Step == 1 ? 1.6 : Step == 2 ? 3.6 : 7.0;
    float2 At = P + SunWay * Go;
    float Best = JOINT;
    float2 Two = Whose.Load(int3(clamp(int2(At / Span * float2(WhoseWide, WhoseHigh)), 0, int2(WhoseWide, WhoseHigh) - 1), 0)).rg;
    // ITS OWN LAYING, the next one where that is near, and the kerb that runs through its own.
    [loop] for (int Next = 0; Next < 3; ++Next)
    {
        int Number = (int)round((Next == 1 ? Two.g : Two.r) * 255);
        if (Number == 0) continue;
        float4 Is = Layings.Load(int3(Number - 1, 0, 0)), Has = Layings.Load(int3(Number - 1, 1, 0)), Looks = Layings.Load(int3(Number - 1, 2, 0));
        // HOW LARGE ITS STONES ARE: the picture is laid on larger, and every length that is read from it grows with it.
        float Large = Next == 2 || Is.x != 0 ? 1 : Looks.x;
        float2 D = At - Is.yz;
        float2 A = float2(cos(Is.w), sin(Is.w)), B = float2(-A.y, A.x);
        float U, V, In, Times = 0, Far = 0, Angle = 0;
        int Row, Count, Its = Number;
        bool bKerb = Next == 2;
        float Aside = dot(D, A);
        float FromKerb = Has.x > 0 ? abs(abs(Aside) - Has.x) : 1000;
        if (Is.x == 1)
        {
            if (bKerb) continue;
            Far = length(D);
            Angle = atan2(D.y, D.x);
            V = Far;
            bool bPale = false;
            [unroll] for (int Ring = 0; Ring < 3; ++Ring)
            {
                float From = Has[Ring + 1];
                if (From <= 0) continue;
                if (Far > From + KERB) V = Far - (Ring + 1) * KERB;
                else if (Far >= From) { bPale = true; V = Ring * KERB + min(Far - From, KERB - 0.001); }
            }
            Count = bPale ? 0 : (int)floor(V / 512);
            In = bPale ? KERBSFROM + V : V - Count * 512.0;
        }
        else
        {
            if (bKerb)
            {
                if (FromKerb > 32) continue;
                float Side = Aside < 0 ? -1 : 1;
                float2 Old = A;
                A = Side * float2(Old.y, -Old.x);
                B = Side * Old;
                U = dot(D, A);
                V = abs(Aside) - Has.x + KERB / 2;
                Its = Number + (Side < 0 ? 100 : 101);
                if (V < 0 || V >= KERB) continue;
                Count = 0;
                In = KERBSFROM + V;
            }
            else
            {
                U = Aside / Large;
                V = dot(D, B) / Large;
                float Period = Is.x == 2 ? SLABSPERIOD : 512.0;
                if (Is.x == 0) V += 30 * sin(U / 207 + 0.7 * sin(V / 620));
                Count = (int)floor(V / Period);
                In = (Is.x == 2 ? 512.0 : 0.0) + V - Count * Period;
            }
        }
        // WHICH ROW: six halvings of the list of rows' sides.
        int Low = 0, High = SIDES - 1;
        [unroll] for (int Half = 0; Half < 6; ++Half)
        {
            int Mid = (Low + High) / 2;
            if (In >= Sides[Mid]) Low = Mid; else High = Mid;
        }
        Row = Low;
        int WholeRow = (Is.x == 1 && In >= 512 ? 50000 + Row : Count * (Row < 42 ? 42 : Row < 48 ? 6 : 0) + Row) + 100000 * Its;
        int Turns = 0;
        if (Is.x == 1)
        {
            float Middle = Far + (Sides[Row] + Sides[Row + 1]) / 2 - In;
            Times = max(1, round(2 * PI * Middle / 512));
            U = (Angle / (2 * PI) + 0.5) * Times * 512;
            Turns = (int)Times;
            A = float2(-sin(Angle), cos(Angle));
            B = float2(cos(Angle), sin(Angle));
        }
        float Push = Is.x == 2 && !bKerb ? floor(G.Luck(WholeRow, 3, Floor) * 7.99) * 64 : floor(G.Luck(WholeRow, 3, Floor) * 2048) * 0.25;
        U += Push;
        float4 Mid4 = Middles.Load(int3((int)floor(U * 4) & 2047, clamp((int)floor(In * 4), 0, 4095), 0));
        int Stone = (int)round(Mid4.b * 255);
        if (Stone == 0) continue;
        float2 InPicture = Mid4.rg * 72 - 36, To = InPicture * Large;
        float Size = Mid4.a * 51 * Large;
        float2 Centre = At + To.x * A + To.y * B;
        if (Is.x == 1)
        {
            float2 Round = float2(Far + To.y, Angle + To.x * 2 * PI / (Times * 512));
            Centre = Is.yz + Round.x * float2(cos(Round.y), sin(Round.y));
        }
        // THREE CENTIMETRES BESIDE THE SEAM: the middle of a slab lies exactly on it, and its points would not agree which picture they are in.
        int Picture = (int)floor((U + InPicture.x + 3) / 512);
        if (Turns > 0) Picture = Picture - Turns * (int)floor(float(Picture) / Turns);
        int Own = Stone + 64 * Picture;
        float C0 = G.Luck(WholeRow, Own, 0), C1 = G.Luck(WholeRow, Own, 1), C2 = G.Luck(WholeRow, Own, 2), C3 = G.Luck(WholeRow, Own, 3), C4 = G.Luck(WholeRow, Own, 4);
        float4 There = Fields.SampleLevel(FieldsSampler, Centre / Span, 0);
        float Line = There.r * 100 - 25, Gone = There.g * 3 - 1.2, Past = There.b * 100 - 50, Inside = There.a * 60;
        int ItsLaying = (int)round(Whose.Load(int3(clamp(int2(Centre / Span * float2(WhoseWide, WhoseHigh)), 0, int2(WhoseWide, WhoseHigh) - 1), 0)).r * 255);
        if (ItsLaying != Number) Inside = -Inside;
        if (Has.x > 0 && !bKerb) Inside = min(Inside, abs(abs(dot(Centre - Is.yz, float2(cos(Is.w), sin(Is.w)))) - Has.x) - KERB / 2 + 2);
        float Holds = 0.62 - 0.27 * C2 + (G.Luck(WholeRow, Own, 5) < 0.085 ? 0.55 : 0) + (Row >= 42 ? 0.12 : 0);
        float Sure = min(min((Line - (C0 < 0.5 ? 1 : Size * 0.8)) / 5, (18 * C1 - 18 - Past) / 5), (Holds - Gone) / 0.035);
        // EVERY LIMIT THAT DEPENDS ON THE FLOOR IS A SHORT RAMP: at the limit itself a stone's points would answer differently.
        Sure = min(Sure, ((Is.x == 2 ? 0.99 : 0.955 - 0.10 * G.Fit(Gone, 0.0, 0.5)) - C2) / 0.012);
        // THE FIELD ENDS at 60 cm, which is more than any stone's half.
        Sure = saturate(min(Sure, (Inside - Size * 0.55 - 1) / 4));
        float Near = pow(saturate(1 - Line / 55), 1.5) * C3, Soft = G.Fit(Gone, 0.05, 0.6);
        float Sink = saturate((0.12 + 0.36 * Soft - C3) / 0.02) * (1.0 + 3.2 * C4) + 4.0 * Near + 9 * (1 - Sure);
        float Tipped = saturate((0.09 + 0.25 * Soft - C4) / 0.02);
        float2 Tip = (0.05 + 0.19 * Tipped) * (Is.x == 2 ? 0.25 : 1.0) * (2 * float2(C1, C2) - 1);
        [branch] if (Near > 0.02)
        {
            float2 E = 14.0 / Span;
            Tip += 0.34 * Near * (100.0 / 28.0) * float2(Fields.SampleLevel(FieldsSampler, Centre / Span + float2(E.x, 0), 0).r - Fields.SampleLevel(FieldsSampler, Centre / Span - float2(E.x, 0), 0).r,
                                                         Fields.SampleLevel(FieldsSampler, Centre / Span + float2(0, E.y), 0).r - Fields.SampleLevel(FieldsSampler, Centre / Span - float2(0, E.y), 0).r);
        }
        float2 UV = float2(U / 512, In / 1024);
        float2 GX = float2(dot(DX, A) / 512, dot(DX, B) / 1024) / Large, GY = float2(dot(DY, A) / 512, dot(DY, B) / 1024) / Large;
        float3 Shape = PavingShape.SampleGrad(PavingShapeSampler, UV, GX, GY).rgb;
        float High_ = Shape.b * 16 - 8.5 - Sink + dot(Tip, At - Centre);
        [branch] if (Step > 0)
        {
            Best = max(Best, High_);
        }
        else
        {
            float4 Seen = PavingColour.SampleGrad(PavingColourSampler, UV, GX, GY);
            float3 Tint = lerp(float3(1.11, 0.99, 0.84), float3(0.95, 0.98, 1.05), C1) * (1 + Looks.z * float3(0.13, 0.02, -0.12)) * Looks.y;
            // WORN STONES are pale and all of one colour; in the dirt they are dark, and moss has the lower ones.
            Tint = lerp(Tint, 1.16 * Looks.y, 0.55 * Pale) * (1 + 0.20 * Pale) * lerp(1, float3(0.68, 0.69, 0.62), Dirt);
            float3 Worn = lerp(Soil, Seen.rgb * Tint * (0.62 + 0.52 * C0) * (1 + 0.22 * Tipped), lerp(0.1, 1, G.Fit(Sure, 0.35, 0.95)));
            float On = G.Fit(High_ - Z, -0.35, 0.55), Beside = G.Fit(High_ - Z, -4.5, 0.3) * (1 - On);
            float2 Own2 = (Shape.rg * 5 - 2.5) * (1 - 0.45 * Pale) / Large;
            Soil = lerp(Soil * (1 - lerp(0.80, 0.66, Wash) * Beside), Worn, On);
            Slope = lerp(Slope, Own2.x * A + Own2.y * B + Tip, On);
            Free = lerp(Free, Seen.a, On);
            Rough = lerp(Rough, 0.86 - 0.06 * Pale, On);
            Z = max(Z, High_);
        }
    }
    if (Step > 0) Lit = min(Lit, 1 - 0.72 * G.Fit(Best - (Z + Go * SUNRISE), 0.0, 0.9));
}
Soil *= Lit * (0.35 + 0.65 * Free) * lerp(1, float3(0.52, 0.52, 0.58), Drained);

// A STEEP PLACE IS THE SAME EARTH, only darker: it lies in its own shade.
Soil *= 1 - 0.42 * G.Fit(length(N.xy) / max(N.z, 0.1), 0.45, 1.10);
Skin = normalize(float3(N.xy / max(N.z, 0.15) - Slope, 1));
// A PLATE THAT HANGS BELOW lies in the haze, the lower the more.
float Hazy = 0.80 * smoothstep(90, 900, FloorAt - Where.z);
Glow = HAZE * Hazy * Violet;
return Soil * Bright * (1 - Hazy);
"""

#: THE TORN SIDE: dark brown earth in the first metre, dark rock below it. What gives it shape are its ledges and the clods that stand out of it. EACH FACE IS SEEN FROM ITS OWN SIDE: its picture is laid on from the front,
#: from the side or from above, by where the face looks, or it would be drawn out into threads. Violet reaches only what looks down.
TORN = """
float Below = max(FloorAt - Where.z, 0);
float3 Flat = normalize(N);
float Turned = smoothstep(-0.18, 0.18, abs(Flat.y) - abs(Flat.x)), Level = smoothstep(0.52, 0.72, abs(Flat.z));
float2 UX = float2(Where.y, Below + 60) / 300, UY = float2(Where.x + 230, Below + 60) / 300, UZ = Where.xy / 300 + 0.31;
float2 XX = ddx(Where.yz) * float2(1, -1) / 300, XY = ddy(Where.yz) * float2(1, -1) / 300, YX = ddx(Where.xz) * float2(1, -1) / 300, YY = ddy(Where.xz) * float2(1, -1) / 300;
float3 Stone = lerp(Colour.SampleGrad(ColourSampler, UX, XX, XY).rgb, Colour.SampleGrad(ColourSampler, UY, YX, YY).rgb, Turned);
Stone = lerp(Stone, Colour.Sample(ColourSampler, UZ).rgb, Level);
float3 SX = Shape.SampleGrad(ShapeSampler, UX, XX, XY).rgb, SY = Shape.SampleGrad(ShapeSampler, UY, YX, YY).rgb, SZ = Shape.Sample(ShapeSampler, UZ).rgb;
SX.rg = SX.rg * 5 - 2.5;
SY.rg = SY.rg * 5 - 2.5;
SZ.rg = SZ.rg * 5 - 2.5;
// THE PICTURE IS THE GROUND'S EARTH, which has no cracks: one with strokes in it looked drawn on. Here it only gives light and dark.
float Mottled = lerp(1, dot(Stone, 3.75), 0.60);
// THE EARTH GOES DOWN A METRE, here more and there less, by the real depth.
float Wavy = 26 * sin(Where.x / 97 + 1.9 * sin(Where.y / 131)) + 18 * sin(Where.y / 61 + Where.x / 173);
float Band = smoothstep(70, 125, Below + Wavy);
Stone = lerp(float3(0.074, 0.060, 0.047), float3(0.046, 0.042, 0.040), Band) * Mottled;
// WHAT LOOKS DOWN LIES IN ITS OWN SHADE, what lies deep gets less of the sky.
Stone *= lerp(0.30, 1, smoothstep(-0.55, 0.35, Flat.z)) * (1 - 0.55 * smoothstep(60, 330, Below));
float Hazy = smoothstep(160, 560, Below);
Skin = normalize(Flat - 0.60 * lerp(lerp(float3(0, SX.r, -SX.g), float3(SY.r, 0, -SY.g), Turned), float3(SZ.rg, 0), Level));
float Under = saturate(-0.12 - Flat.z) * smoothstep(40, 260, Below);
Glow = (HAZE * 0.45 * Under * (1 - Hazy) + HAZE * 0.7 * Hazy) * Violet;
return Stone * Bright * (1 - Hazy);
"""

#: SMALL STONES, LOOSE PAVING STONES AND SLATES: one picture of grain, laid on by the shape's own places, each piece with a tone of its own. `Tint` is the kind's.
SMALL = """
float3 Flat = normalize(N);
float3 Seen = Colour.Sample(ColourSampler, UV + float2(Own * 7.3, Own * 3.1)).rgb;
float Below = max(FloorAt - Where.z, 0), One = frac(Own * 17.31);
Skin = Flat;
// BELOW THE GROUND it grows dim, and a side that looks down lies in its own shade.
return Tint * lerp(1, dot(Seen, 3.75), 0.45) * lerp(0.62, 1.12, Own) * lerp(float3(1.05, 1.0, 0.93), float3(0.95, 0.99, 1.05), One) * lerp(0.5, 1, smoothstep(-0.6, 0.3, Flat.z)) * (1 - 0.7 * smoothstep(60, 420, Below)) * Bright;
"""

#: HOW WHAT HANGS OVER THE DEPTH MOVES: round its place, once in 14 to 30 seconds, never farther than `Far` in any way.
DRIFTS = """
float Turn = 6.2832 * (Time / lerp(14, 30, Own) + Own * 9.7);
return Far * float3(0.7 * sin(Turn), 0.7 * cos(Turn * 0.83 + Own * 5), sin(Turn * 0.61 + Own * 11));
"""

#: DRY GRASS: straw, dark where it comes out of the ground. The place in the picture is the blade's number and how far up it a point lies.
GRASS = """
float One = frac(UV.x * 7.7 + Own * 3.3);
Skin = normalize(N);
return lerp(float3(0.150, 0.121, 0.074), float3(0.245, 0.203, 0.130), One) * lerp(0.75, 1.1, Own) * lerp(0.28, 1, saturate(UV.y * 1.7)) * Bright;
"""

#: PALE DUST that creeps out over the depth beside the edge, below the walked ground, so it hides nobody and no warning.
DUST = """
float2 Off = abs(UV - 0.5) * 2;
float Edge = saturate(1 - dot(Off, Off));
float2 Slow = float2(Time * 0.006, Time * 0.0035) + Own * 7.0;
float One = Picture.Sample(PictureSampler, UV * 0.23 + Slow).a, Two = Picture.Sample(PictureSampler, UV * 0.41 - Slow * 0.7 + 0.5).a;
Cover = 0.20 * Edge * Edge * smoothstep(0.35, 0.85, One * 0.6 + Two * 0.5) * Most;
return float3(0.0300, 0.0300, 0.0345);
"""

#: THE DEPTH: violet everywhere, never black, with veins that branch and fade and a few thin pale lines in them (`depth` of `void_ground.py` draws the picture).
#: NO SHEETS OF HAZE LIE OVER IT, each would be blended over the whole screen: the haze is read in the same words from the same picture, where the eye's own
#: line goes through a place above the bottom, so it slides over what lies deeper as the camera moves. ALL OF IT CREEPS by less than 3 cm a second, so nothing
#: blinks and nothing runs. Red part of the picture: the thin lines; green: the glow round them; blue: where they are bright; alpha: the clouds.
DEPTH = """
float2 Runs = (Where.xy - Eye.xy) / max(Eye.z - Where.z, 1), Slow = Time / DEPTHCM, At = (Where.xy + Runs * 900) / DEPTHCM;
float2 Bends = float2(Picture.Sample(PictureSampler, At * 0.8 + Slow * float2(2.6, 1.5)).a, Picture.Sample(PictureSampler, float2(-At.y, At.x) * 0.9 + 0.37 + Slow * float2(-1.7, 2.3)).a) - 0.5;
float4 Seen = Picture.Sample(PictureSampler, At + Bends * 0.10);
float2 Over = (Where.xy - Runs * 800) / (DEPTHCM * 0.62);
float Haze = Picture.Sample(PictureSampler, float2(0.8 * Over.x - 0.6 * Over.y, 0.6 * Over.x + 0.8 * Over.y) + Bends * 0.14 + Slow * float2(-2.1, 1.2)).a;
Haze = smoothstep(0.28, 0.80, Haze);
// A FOLD IS LIGHT ON ONE SIDE, like cloth that hangs in the dark.
float Fold = saturate((Bends.x - Bends.y) * 1.6 + 0.35) * smoothstep(0.15, 0.9, Seen.b);
float3 Seen3 = lerp(DARK, HIGH, saturate(0.55 * Haze + 0.55 * Fold));
Seen3 += VEIN * (0.34 * Seen.g * Seen.g * Seen.b + 0.09 * Fold * Seen.g * Seen.g) * (1 - 0.55 * Haze);
Seen3 += FEW * 0.47 * Seen.r * Seen.b * Seen.b * (1 - 0.7 * Haze);
// THE HOLE OVER THE BURNING CITY lies on the FLOOR: what the eye's own line passes there is open all the way down, so its rim stays the ground's while one walks.
Mask = 1;
if (HoleDeep > 0)
{
    float2 Cross = Eye.xy + (Where.xy - Eye.xy) * (Eye.z - FloorAt) / max(Eye.z - Where.z, 1) - float2(HoleX, HoleY);
    float Rim = length(Cross / float2(HoleDeep, HoleWide)) + 0.55 * (Haze - 0.5) * 0.3 + 0.5 * Bends.x;
    Mask = smoothstep(0.98, 1.0, Rim);
    Seen3 = lerp(HAZE, Seen3, smoothstep(1.0, 1.5, Rim));
}
return Seen3 * Violet;
"""

#: The depth's colours as light, worked out backward through the engine's own curve from what the owner approved: half of its pixels at or under 9, 7, 29 of 255,
#: a tenth under 4, 4, 18, the brightest fiftieth 38, 29, 91 and more. THE ENGINE DOUBLES WHAT GLOWS: its own fixed exposure is one step brighter than one
#: (`r.DefaultFeature.AutoExposure.Bias`), so these are half of what the curve alone would ask for. Blue violet: where red comes near to half of blue it turns pink.
LIGHTS = {"DARK": "float3(0.0029, 0.0031, 0.0076)", "HIGH": "float3(0.0086, 0.0078, 0.0232)", "VEIN": "float3(0.0496, 0.0423, 0.1579)", "FEW": "float3(0.0752, 0.0589, 0.2589)",
          "HAZE": "float3(0.0060, 0.0056, 0.0162)"}


def lit(body: str, more: dict | None = None) -> str:
    """Words with the depth's colours in them, and other names with what they stand for."""
    words = LIGHTS | (more or {})
    return re.sub(r"\b(" + "|".join(words) + r")\b", lambda m: words[m.group(1)], body)


def there(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def pictures(folder: pathlib.Path) -> None:
    kinds, address = unreal.TextureCompressionSettings, unreal.TextureAddress
    for name, (colour, kept) in PICTURES.items():
        path = f"{HERE}/T_Void_{name}"
        replace(path)
        task = unreal.AssetImportTask()
        for key, value in {"filename": str(folder / f"void_{name}.png"), "destination_path": HERE, "destination_name": f"T_Void_{name}", "automated": True, "save": False,
                           "replace_existing": True}.items():
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        made = there(path)
        asked = {"srgb": colour, "compression_settings": kinds.TC_BC7, "address_x": address.TA_WRAP, "address_y": address.TA_WRAP, "never_stream": True}
        if kept == "numbers":
            # READ POINT BY POINT, so it is kept as it was written.
            asked |= {"compression_settings": kinds.TC_VECTOR_DISPLACEMENTMAP, "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, "filter": unreal.TextureFilter.TF_NEAREST}
        for key, value in asked.items():
            fx.set_and_check(made, key, value)
        fx.save(made)
        unreal.log(f"VOID TOWN PICTURE {name}: {made.blueprint_get_size_x()} by {made.blueprint_get_size_y()}")


def begun(name: str, tangent: bool):
    replace(f"{HERE}/M_Void_{name}")
    made = fx.create(f"M_Void_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "tangent_space_normal", tangent)
    return made, fx.Graph(made)


def picture(g, name: str):
    colour = PICTURES[name][0]
    kind = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if colour else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    return g.node(unreal.MaterialExpressionTextureObject, texture=there(f"{HERE}/T_Void_{name}"), sampler_type=kind)


def number(g, name: str, value: float):
    return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)


def finish(g, made, outs: dict, shine: float | None = 0.3) -> None:
    for out, kind in outs.items():
        g.out(out, getattr(unreal.MaterialProperty, f"MP_{kind}"))
    if shine is not None:
        g.out(g.number(shine), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def ground_words(told: dict) -> str:
    """`GROUND` with the picture's own numbers in it."""
    sides, sun = told["sides"], told["sun"]
    flat = (sun[0] ** 2 + sun[1] ** 2) ** 0.5
    # THE SCRIPT HAS x TO THE RIGHT AND y UP THE SCREEN; the game's camera looks along +X, so its X is the script's y and its Y the script's x.
    words = {"SIDES": str(len(sides)), "EDGES": ", ".join(f"{s:.4f}" for s in sides), "EARTH": f"{told['earth']:.1f}", "JOINT": f"({told['joint']:.2f})", "KERBSFROM": f"{told['kinds']['kerbs'][0]:.1f}",
             "KERB": f"{told['kerb']:.5f}", "SLABSPERIOD": f"{told['kinds']['slabs'][1]:.1f}", "SUNWAY": f"float2({sun[1] / flat:.5f}, {sun[0] / flat:.5f})", "SUNRISE": f"{sun[2] / flat:.5f}"}
    return lit(GROUND, words)


def materials(told: dict) -> None:
    held = told["held"]
    for name, wanted in {"slope": [-2.5, 2.5], "height": [-8.5, 7.5], "way": [-36.0, 36.0], "half": [0.0, 51.0], "earth height": [-8.0, 8.0]}.items():
        if list(held[name]) != wanted:
            fx.stop(f"the pictures hold {name} from {held[name]} and the material reads it from {wanted}")
    made, g = begun("Ground", False)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Bright": number(g, "Bright", 1.0), "Shadows": number(g, "Shadows", 3.0),
             "Violet": number(g, "Violet", 1.0)}
    asked |= {"PavingColour": picture(g, "paving_colour"), "PavingShape": picture(g, "paving_shape"), "Middles": picture(g, "paving_middles"), "EarthColour": picture(g, "earth_colour"), "EarthShape": picture(g, "earth_shape")}
    # THE GAME PUTS ITS OWN PICTURES HERE.
    for name in ("Fields", "Whose", "Layings"):
        asked[name] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=there(f"{HERE}/T_Void_paving_middles"),
                             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    asked |= {name: number(g, name, value) for name, value in FLOOR.items()}
    seen = code(g, ground_words(told), asked, THREE, (("Skin", THREE), ("Rough", ONE), ("Glow", THREE)))
    finish(g, made, {(seen, "return"): "BASE_COLOR", (seen, "Skin"): "NORMAL", (seen, "Rough"): "ROUGHNESS", (seen, "Glow"): "EMISSIVE_COLOR"}, 0.3)

    made, g = begun("Torn", False)
    # THE CLODS THAT STAND OUT OF IT wear it too.
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "N": g.node(unreal.MaterialExpressionVertexNormalWS),
             "Bright": number(g, "Bright", 1.0), "Violet": number(g, "Violet", 1.0), "FloorAt": number(g, "FloorAt", 0.0), "Colour": picture(g, "earth_colour"), "Shape": picture(g, "earth_shape")}
    seen = code(g, lit(TORN), asked, THREE, (("Skin", THREE), ("Glow", THREE)))
    finish(g, made, {(seen, "return"): "BASE_COLOR", (seen, "Skin"): "NORMAL", (seen, "Glow"): "EMISSIVE_COLOR"}, 0.2)

    made, g = begun("Depth", True)
    fx.set_and_check(made, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_MASKED)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "Eye": g.node(unreal.MaterialExpressionCameraPositionWS), "Time": g.node(unreal.MaterialExpressionTime), "Violet": number(g, "Violet", 1.0),
             "Picture": picture(g, "depth"), **{name: number(g, name, 0.0) for name in ("FloorAt", "HoleX", "HoleY", "HoleDeep")}, "HoleWide": number(g, "HoleWide", 600.0)}
    seen = code(g, lit(DEPTH, {"DEPTHCM": f"{told['depth']:.1f}"}), asked, THREE, (("Mask", ONE),))
    finish(g, made, {(seen, "return"): "EMISSIVE_COLOR", (seen, "Mask"): "OPACITY_MASK"}, None)
    sown()
    for name in GONE:
        replace(f"{HERE}/T_Void_{name}")


def sown() -> None:
    """What lies, grows and hangs about the town (`FCataclysmTownSown` puts it up), all of it instances."""
    for name in ("Small", "Drifting"):
        made, g = begun(name, False)
        fx.set_and_check(made, "used_with_instanced_static_meshes", True)
        own = g.node(unreal.MaterialExpressionPerInstanceRandom)
        tint = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Tint", default_value=unreal.LinearColor(0.2, 0.2, 0.2, 1.0))
        only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
        g.wire(tint, only, "")
        asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Own": own, "Tint": only,
                 "FloorAt": number(g, "FloorAt", 0.0), "Bright": number(g, "Bright", 1.0), "Colour": picture(g, "earth_colour")}
        seen = code(g, SMALL, asked, THREE, (("Skin", THREE),))
        outs = {(seen, "return"): "BASE_COLOR", (seen, "Skin"): "NORMAL", g.number(0.9): "ROUGHNESS"}
        if name == "Drifting":
            # THE GAME SAYS HOW FAR: it keeps every stone that much away from where a body can be.
            outs[code(g, DRIFTS, {"Time": g.node(unreal.MaterialExpressionTime), "Own": own, "Far": number(g, "Far", 0.0)}, THREE)] = "WORLD_POSITION_OFFSET"
        finish(g, made, outs, 0.2)

    made, g = begun("Grass", False)
    for key in ("used_with_instanced_static_meshes", "two_sided"):
        fx.set_and_check(made, key, True)
    asked = {"N": g.node(unreal.MaterialExpressionVertexNormalWS), "UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Own": g.node(unreal.MaterialExpressionPerInstanceRandom), "Bright": number(g, "Bright", 1.0)}
    seen = code(g, GRASS, asked, THREE, (("Skin", THREE),))
    finish(g, made, {(seen, "return"): "BASE_COLOR", (seen, "Skin"): "NORMAL", g.number(0.95): "ROUGHNESS"}, 0.1)

    made, g = begun("Dust", True)
    for key, value in {"used_with_instanced_static_meshes": True, "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT}.items():
        fx.set_and_check(made, key, value)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Time": g.node(unreal.MaterialExpressionTime), "Own": g.node(unreal.MaterialExpressionPerInstanceRandom), "Most": number(g, "Most", 1.0), "Picture": picture(g, "depth")}
    seen = code(g, DUST, asked, THREE, (("Cover", ONE),))
    finish(g, made, {(seen, "return"): "EMISSIVE_COLOR", (seen, "Cover"): "OPACITY"}, None)


def build() -> None:
    folder = pathlib.Path(os.environ.get("CATACLYSM_VOID_TOWN") or fx.stop("CATACLYSM_VOID_TOWN does not name the folder of the pictures"))
    missing = [f"void_{name}.png" for name in PICTURES if not (folder / f"void_{name}.png").is_file()] + ([] if (folder / "void_ground.json").is_file() else ["void_ground.json"])
    if missing:
        fx.stop(f"not in {folder}: {', '.join(missing)}")
    if os.environ.get("CATACLYSM_VOID_TOWN_ONLY") != "materials":
        pictures(folder)
    materials(json.loads((folder / "void_ground.json").read_text()))
    unreal.log("VOID TOWN: DONE, the ground, its torn side, the depth and what lies and hangs there are made.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the Void's town raised {type(error).__name__}: {error}")
        sys.exit(1)
