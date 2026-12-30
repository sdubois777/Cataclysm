"""What the materials of the Void's Staff work out, as text for the engine's shader compiler (`generate_void_staff.py`).

THE GAME TELLS EACH FORM THE SAME SEVEN NUMBERS as every other (`AGE` in `generate_void_forms.py`): `When` is how late it comes, how long it lasts and its
own number, and the script puts that text before each that moves something; `Shape` is its length, its size and one number more; `See` is how much of it is
dissolved in fine dots. What the three of `Shape` mean here stands above each text. THE CORNERS OF WHAT MOVES FAST STAND STILL AS LONG AS THEY CAN, or the engine finds nothing of them in the picture before.
"""
from __future__ import annotations

#: HOW WIDE A BALL IS AT THIS MOMENT. `Shape` is how wide it is at its end, how wide at its widest, and what it does: at 0 it stays as it is until it is
#: ended and is then gone at once, because what it ends with is shown where it ended; at 1 it stands for a fourth of its time and then shrinks, slowly and
#: then faster, until it is as wide as its end, or falls into itself where that is nought; at 2 it does the same and then HANGS THERE for its last `Hangs` seconds
#: (`FCataclysmVoidFormAsk::HangsSeconds`), and `Hung` runs from 0 to 1 while it does. The lens round it goes by the same.
WIDE = """
const float Hangs = 0.2;
bool Shuts = Shape.z > 0.5, Dark = Shape.z > 1.5;
float Done = When.y > 0 ? saturate(t / max(When.y - (Dark ? Hangs : 0), 0.05)) : 0, Fall = saturate((Done - 0.25) / 0.75);
float Hung = Dark ? saturate((t - (When.y - Hangs)) / Hangs) : 0;
float Wide = Shuts ? lerp(Shape.y, Shape.x, Fall * Fall * (1.6 - 0.6 * Fall)) : Shape.y;
Wide *= Shuts ? smoothstep(0.0, 0.10, t) * smoothstep(0.0, Dark ? 0.05 : 0.10, Left) : smoothstep(0.0, 0.14, t) * smoothstep(0.37, 0.44, Left);
"""
#: A BLACK CORE, never quite round: its skin goes in slow waves, and in quicker, deeper ones while it shrinks, as if something strained against it.
#: BEHIND ONE THAT FLIES TRAIL A FEW TORN THREADS (`void_staff_shapes.THREADS`), along its own -X, which is where it came from: each as long, as thick and as far
#: round as its own lot says, thinner toward its end, and it whips. One that falls into itself has none: nobody knows there which way it came.
BALL = WIDE + """
float k = floor(UV.x), s = UV.y;
float3 D = P / 50;
float Strains = Shuts ? Fall * (1 - Fall) * 4 : 0;
float Wave = sin(D.x * 3.1 + Now * 2.3 + Seed * 9) * sin(D.y * 2.7 - Now * 1.9 + Seed * 23) + 0.6 * sin(D.z * 4.3 + D.x * 2.2 + Now * 3.1 + Seed * 5);
float R = 0.5 * Wide * (1 + (0.05 + 0.07 * Strains) * Wave);
Bent = N;
// AS LARGE A FOLD ON A LARGE BALL AS ON A SMALL ONE would be drawn as fine sand there, so it goes by its size.
float Folds = max(round(Wide / 60), 1);
On = float2(UV.x / 0.96 * 2 * Folds, UV.y * Folds - Now * 0.05 + Fall * 0.8);
Told = float4(saturate(max(See * (1 - 0.85 * Fall * Fall), 1 - t / 0.16)), t, Fall, Wide);
float3 To = D * R;
if (k > 0.5)
{
    float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453);
    float Long = Wide * (1.2 + 1.5 * Lot.x), Thick = Wide * (0.055 + 0.03 * Lot.y) * (1 - 0.75 * s), Turn = k * 1.7 + Lot.z * 1.2, Whips = (0.10 + 0.22 * s) * Wide * s;
    float3 Root = 0.5 * Wide * float3(-0.70, 0.62 * cos(Turn), 0.62 * sin(Turn)) * float3(1, 1 - 0.55 * s, 1 - 0.55 * s);
    To = Root + float3(-s * Long, sin(s * 5.3 - Now * 9 + Lot.x * 6.28) * Whips, sin(s * 4.1 - Now * 7 + Lot.y * 6.28) * Whips) + float3(0, P.y, P.z) * Thick;
    To = Shuts ? float3(0, 0, 0) : To;
    On = float2(s * 2.2 + Lot.x * 7, k * 0.37);
    Told.z = 2 + s;
}
return To - P;
"""
#: BLACK ALL THROUGH, with a little of the wet skin's light so that it is a body and not a hole in the picture. No ring and no violet on it: the one arc on its
#: rim is the lens's. A THREAD IS TORN: there are gaps in it, more of them toward its end, and it has no light at all.
BALL_SKIN = """
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots || Told.y <= 0 || Told.w < 0.5 ? 0 : 1;
Glow = lerp(float3(1, 1, 1), Violet, 0.35) * Shine * Sheen * 0.3;
if (Told.z > 1.5)
{
    Cover *= H / 1.5 > 0.22 + 0.42 * (Told.z - 2) ? 1 : 0;
    Skin = Nn;
    Rough = 0.7;
    Spec = 0.1;
    Glow = float3(0.0035, 0.003, 0.005) * (0.5 + Deep);
}
return Skins * 0.5;
"""
#: THE PLACE WHERE SPACE IS PRESSED TOGETHER, whose number says what it is: round a small black core, wider than that (0 and 1); or CRUSH'S OWN (2), as wide as
#: the blow, which shrinks to a fist whose middle rises over the floor as it does, and hangs. `Told` is which of them, how long it is there, how far it has
#: shrunk AND ON TOP OF THAT how far it has hung, and how large it is.
LENS = WIDE + """
Bent = N;
On = UV;
Told = float4(Shape.z, t, Fall + Hung, Wide);
return P / 100 * Wide + float3(0, 0, Dark ? 95 * Fall * Fall : 0) - P;
"""
#: HOW MUCH SPACE IS PRESSED THERE, from 0 to 1: most where the line of sight goes through the middle, nothing at the rim, AND NOTHING WHERE IT MEETS THE FLOOR, by
#: how far that line still has to the floor: so it has no edge anywhere, and no line where a ball would cut the floor. The picture is shifted and darkened by it.
PRESSED = """
float3 Nn = normalize(N);
bool Crush = Told.x > 1.5;
float Face = saturate(dot(Nn, V)), Out = sqrt(1 - Face * Face), R = max(0.5 * Told.w, 1), Fall = saturate(Told.z), Hung = saturate(Told.z - 1);
float Floor = Crush ? saturate(max(Nn.z * R + 95 * Fall * Fall, 0) / max(V.z, 0.2) / R) : 1;
float Space = Face * Face * Face * Floor * Floor;
// HOW ITS SKIN LEANS AWAY FROM WHOEVER LOOKS, across the picture: nought in its middle wherever it stands. By the camera's own axes a ball at the picture's
// edge leaned as a whole, so its arc was gone on one side and all behind it was pushed aside.
float3 Leans = Nn - V * dot(Nn, V);
float2 Side = float2(dot(Leans, View.ViewRight), dot(Leans, View.ViewUp));
"""
#: WHAT IS SEEN OF IT. IT IS DARKER TOWARD ITS MIDDLE and dissolves outward: no line, no ring, no disc. AS CRUSH'S CLOSES, short thin dark streaks and wider smears
#: of the floor's dust run INTO it, each at its own place, time and speed, a third of the places empty, and none reaches its middle: they are not rays. WHILE IT HANGS it draws together into A BLACK CORE
#: with an uneven rim, and for its last 0.12 seconds ONE thin pale arc lies on a third of that rim and turns quickly, thicker in its middle, gone at its ends.
#: Round the small core of the basic attack the same arc lies from the first moment. It comes out of `return`, how much of it covers what is behind out of `Clear`.
LENS_LIGHT = PRESSED + """
float Round = atan2(Side.y, Side.x);
float3 Pale = lerp(Violet, float3(0.86, 0.78, 1.0), 0.6), Black = float3(0.002, 0.0015, 0.003), Dust = float3(0.022, 0.020, 0.018);
// THE CORE'S RIM, as a share of this ball: the small core is a body of its own inside, Crush's is drawn here.
float Rim = Crush ? 0.80 + 0.035 * sin(Round * 3 + Now * 5) + 0.02 * sin(Round * 7 - Now * 8) : 0.47 + 0.02 * sin(Round * 3 + Now * 4);
float Core = Crush ? smoothstep(Rim + 0.05, Rim - 0.03, Out) * smoothstep(0.0, 0.4, Hung) : 0;
float Dark = Space * (Crush ? lerp(0.72, 0.97, Fall) : 0.55);
// WHAT RUNS IN: seventeen places round it.
float Cell = (Round + 0.35 * sin(Round * 2 + 0.8)) / 6.2831853 * 17, Lot = frac(sin(floor(Cell) * 12.9 + 4.1) * 437.5453), Is = step(0.33, frac(Lot * 7.3 + 0.2));
float Beside = abs(frac(Cell) - 0.5 - 0.5 * (Lot - 0.5)) / 17 * 6.2831853 * Out * R;
float Runs = frac(Out * 2.5 + Told.y * (2.5 + 3.5 * Lot) + Lot * 7.3), Closing = Crush ? smoothstep(0.03, 0.3, Fall) * (1 - Hung) * pow(Space, 0.25) * smoothstep(0.12, 0.35, Out) : 0;
float Streak = smoothstep(1.5 + 0.012 * R, 0.4, Beside) * smoothstep(0.6, 1.0, Runs) * Is * Closing;
float Smear = smoothstep(7 + 0.04 * R, 2, Beside) * smoothstep(0.3, 0.7, Runs) * smoothstep(1.0, 0.8, Runs) * (1.4 - Is) * Closing * 0.22;
float Turn = Round - Now * 13;
float Third = smoothstep(0.5, 0.86, cos(Turn)), Thin = 0.035 + 0.05 * Third;
float Arc = smoothstep(Thin, Thin * 0.3, abs(Out - Rim)) * Third * (0.45 + 0.55 * pow(0.5 + 0.5 * sin(Turn * 5 + Now * 9), 2)) * (Crush ? smoothstep(0.35, 0.5, Hung) : 1);
Clear = saturate(max(max(max(Dark, Core), max(0.7 * Streak, Smear)), Arc)) * (Told.y > 0 ? 1 : 0);
return lerp(lerp(Black, Dust, saturate(Smear * 3) * (1 - Core) * (1 - Streak)), Pale * 2.8 * Sheen, saturate(Arc));
"""
#: HOW FAR IT SHIFTS THE PICTURE: what is drawn at a place is taken from FURTHER OUT, so all that is behind it is seen nearer its middle, pressed together; by
#: more the nearer the middle as a share of the way there, and by nothing at its rim or where it meets the floor. Through Crush's by at most 60 centimetres, more
#: as it closes; round the small core by a fourth of its width. THE ENGINE TAKES THIS with x to the right and y upward, multiplies it by 0.00023, by the picture's
#: width and by how narrow the view is, and adds it to the place it reads, as a share of the screen (`DistortionCommon.ush`, `DistortApplyScreenPS.usf`, read
#: 2026-12-30 in 5.9): so it is divided by that here. Until then it bent inward to the sides and outward above and below, by a third of what was written.
LENS_BENDS = PRESSED + """
// ROUND THE SMALL CORE ONLY WHAT LIES OUTSIDE IT IS SHIFTED: shifted itself, a core of 40 cm was seen as one of 25.
float Cm = Crush ? min(lerp(0.5, 0.9, Fall) * R, 210) * (1 - Hung) : 0.6 * R * smoothstep(0.47, 0.62, Out);
return Side * Space * Cm * Drawn * View.ViewSizeAndInvSize.zw / (0.00023 * View.ViewSizeAndInvSize.x * View.ViewToClip[0][0]) * (Told.y > 0 ? 1 : 0);
"""
#: STONES AND DUST DRAWN INTO A HOLE. `Shape` is how far out they begin, how wide the hole is, and whether it is A HOLE IN THE FLOOR (0) or CRUSH'S FIST (1).
#: INTO A HOLE: they start where the well ends; how large it is the floor itself shows (`ECataclysmFloorKind::Well`). A stone creeps inward, turns a little about
#: the middle, goes faster the nearer it is, tips over the edge and falls, each in its own time, again and again.
#: INTO THE FIST, ONCE: small crumbs of the floor, each from its own place in the blow's width and at its own moment, slowly and then fast, rising to the fist
#: as they near it; all are in it as the blow falls, which is 0.2 seconds before their time ends: it hangs that long (`WIDE`).
STONES = """
float k = floor(UV.x);
bool Chip = k > 17.5, Fist = Shape.z > 0.5;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453);
float Beat = Now / (Chip ? 2.2 + 1.6 * Lot.y : 3.6 + 2.6 * Lot.y) + Lot.z, Ends = max(When.y - 0.2, 0.1), Starts = (0.08 + 0.5 * Lot.y) * Ends;
float Way = Fist ? saturate((t - Starts) / max(Ends - Starts, 0.05)) : frac(Beat), Nth = Fist ? 0 : floor(Beat);
float3 New = frac(sin(float3(k * 3.7 + Nth * 17.3, k * 9.1 + Nth * 5.9, k * 5.3 + Nth * 29.7) + Seed * 31) * 43758.5453);
float Hole = 0.5 * Shape.y, From = Shape.x * (Fist ? 0.3 + 0.7 * sqrt(New.x) : lerp(0.93, 1.0, New.x)), Goes = Way * Way * (Fist ? Way : 0.55 + 0.45 * Way);
float Far = Fist ? From * (1 - Goes) : lerp(From, Hole * 0.72, saturate(Goes * 1.12)), Turn = New.y * 6.2831853 + 0.9 * Goes;
float Falls = Fist ? smoothstep(0.86, 1.0, Way) : saturate((Hole * 0.98 - Far) / (Hole * 0.26));
float Big = (Fist ? (Chip ? 0.5 + 0.4 * Lot.x : 0.55 + 0.6 * Lot.x) : Chip ? 0.45 + 0.35 * Lot.x : 1.3 + 1.7 * Lot.x) * smoothstep(0.0, 0.10, Way) * (1 - Falls * Falls) * saturate(t / 0.3) * smoothstep(0.0, 0.3, Left);
// IT ROLLS AS IT IS DRAGGED, by jerks.
float Rolls = (From - Far) / (Chip ? 9 : 17) + 0.4 * sin(Now * 5 + k), c = cos(Rolls), n = sin(Rolls), C = cos(Turn), S = sin(Turn);
float3 Q = float3(P.x * c + P.z * n, P.y, P.z * c - P.x * n), M = float3(N.x * c + N.z * n, N.y, N.z * c - N.x * n);
float3 To = float3(Q.x * C - Q.y * S, Q.x * S + Q.y * C, Q.z) * Big + float3(C * Far, S * Far, 1.6 * Big + (Fist ? 95 * Goes * Goes : -60 * Falls * Falls));
Bent = float3(M.x * C - M.y * S, M.x * S + M.y * C, M.z);
On = float2((P.x + P.z) * 0.05 + k * 0.37, P.y * 0.07);
Told = float4(See, t, k, Fist ? 0 : Falls);
return To - P;
"""
#: Pieces of the floor: dull grey stone, wet and black where the slime has it already.
STONES_SKIN = """
float Slimed = saturate(0.35 + 0.5 * Told.w + 0.8 * (Deep - 0.5));
Skin = normalize(lerp(Nn, Skin, 0.5));
Rough = lerp(0.85, 0.22, Slimed);
Spec = lerp(0.2, 0.5, Slimed);
Glow *= Slimed * 0.6;
return lerp(float3(0.085, 0.080, 0.078) * (0.6 + 0.6 * Deep), Skins, Slimed);
"""
#: A SKIN THAT RISES AT THE EDGE, RUNS INWARD AND CLOSES IN THE MIDDLE. `Shape` is how high its front is, how wide it stands, and which half of it this is: 0 the
#: rising, 1 the closing, 2 both. THE CLOSING BEGINS AS THE RISING ENDS, in the same shape, because the blow falls between them; so what is uneven in it
#: does not go by its own number. IT HIDES NOBODY: until it is `CLOSES` from the middle its front is no higher than a hip, and what it drags behind it lies in low
#: folds. Only there it stands up and shuts. Seven tenths of `UV.y` lie on the floor, the rest is the front, a line bent by `k` in all: as long as `L` it comes in
#: by L (1 - cos k) / k and up by L sin k / k.
SACK = """
float Half = Shape.z < 0.5 ? 0 : Shape.z < 1.5 ? 1 : 2, Takes = max(When.y * (Half < 0.5 ? 1 : 0.80), 0.05), Part = saturate(t / Takes);
float Up = Half < 0.5 ? smoothstep(0.0, 0.7, Part) : Half < 1.5 ? 1 : smoothstep(0.0, 0.25, Part);
float Runs = Half < 0.5 ? 0 : Half < 1.5 ? Part : saturate((Part - 0.25) / 0.75);
// IT SHUTS IN A FOURTH OF ITS TIME, STANDS SHUT FOR A FIFTH, and falls down on whoever is in it.
float Edge = 0.5 * Shape.y, Near = min(200, Edge * 0.6), In = saturate(Runs / 0.52), Shut = smoothstep(0.52, 0.76, Runs);
float Drops = Half < 0.5 ? 0 : smoothstep(0.0, 0.16, t - Takes * 0.97);
float Front = lerp(lerp(Edge, Near, In * In * (1.5 - 0.5 * In)), min(160, Edge * 0.5), Shut);
float Ending = saturate((ClosesAt + ClosingSeconds - Now) / ClosingSeconds);
bool Taken = Half < 0.5 && Part > 0.9 && Ending < 0.999;
Up *= Half < 0.5 ? smoothstep(0.0, 1.0, Ending) : 1;
float Melts = Half < 0.5 ? 1 : smoothstep(0.0, 0.14, Left);
float3 At[3];
[unroll] for (int i = 0; i < 3; ++i)
{
    float a = UV.x * 6.2831853 + (i == 1 ? 0.02 : 0), v = UV.y + (i == 2 ? 0.02 : 0);
    float Uneven = 1 + 0.20 * sin(a * 3 + 0.7) + 0.13 * sin(a * 7 + 2.1) + 0.09 * sin(a * 13 + 4.0) + 0.05 * sin(a * 23 + Now * 3);
    float Pleats = (0.55 + 0.45 * sin(a * 3 + 1.9)) * sin(a * 17 + 2.2 * sin(a * 2 + 0.6)) + 0.55 * sin(a * 9 + 1.6 * sin(a * 5) + 2.7);
    // NO PART OF IT RUNS AS FAST AS THE NEXT, so its line is never a circle.
    float Reach = Front * (1 + 0.07 * In * (1 - 0.6 * Shut) * Pleats + 0.05 * sin(a * 5 + 1.0) * In);
    float Behind = min(Edge - Reach, 240 * (1 - 0.7 * Shut)), s = saturate((v - 0.7) / 0.3);
    float Off, High;
    if (v < 0.7)
    {
        float q = saturate(v / 0.7);
        Off = Reach + max(Behind, 0) * (1 - q);
        // THE FOLDS COME AND GO round it and run into one another, or they would be rings.
        float Fold = pow(0.5 + 0.5 * sin(q * 10 - Now * 6 + 2.6 * sin(a * 3 + 0.4) + 1.7 * sin(a * 7 + q * 3) + 0.8 * sin(a * 19)), 2);
        High = (7 + 26 * Fold * (0.25 + 0.75 * pow(0.5 + 0.5 * sin(a * 5 + q * 5 + 1.3), 1.5)) + 7 * Pleats * q) * smoothstep(0.0, 0.25, q) * saturate(Behind / 60) * Up * (0.7 + 0.3 * Uneven);
    }
    else
    {
        // SHUT IT ENDS IN ONE POINT over the middle, gathered in folds, and is as full as a sack: whoever stands 90 cm from the middle has the head in it too.
        float L = lerp(Shape.x * Uneven, Reach * 1.74, Shut) * Up, k = max(lerp(0.35 + 0.75 * In, 1.50, Shut) * s, 0.001);
        Off = max(Reach - L * s * (1 - cos(k)) / k, 0);
        High = L * s * sin(k) / k * lerp(1, 1.35, Shut) + 9 * saturate(Behind / 60) * (1 - s);
    }
    At[i] = float3(cos(a) * Off, sin(a) * Off, High * (1 - 0.9 * Drops) * Melts * (1 + 0.05 * sin(a * 9 - Now * 4)) - 3);
}
float3 Round = At[1] - At[0], Rises = At[2] - At[0];
Bent = normalize(cross(Round, Rises) + float3(cos(UV.x * 6.2831853), sin(UV.x * 6.2831853), 0.2) * 0.0001);
float Rim = Edge * 6.2831853;
On = float2(UV.x * max(round(Rim / 160), 4), UV.y * 5 - Now * 0.06);
// WHERE IT STANDS UP between the camera and the fight it is dissolved in fine dots, but for the moment it is shut: then it is one black sack.
float2 Camera = normalize(-View.ViewForward.xy + float2(0.0001, 0));
float Before = smoothstep(-0.25, 0.55, dot(float2(cos(UV.x * 6.2831853), sin(UV.x * 6.2831853)), Camera)) * (UV.y > 0.7 ? 1 : 0) * (1 - Shut);
Told = float4(max(See, 0.45 * Before), Taken ? -1 : t, UV.y, Shut);
return At[0] - P;
"""
#: BLACK AND WET, and nothing on it is gray: it is not lit by the room as cloth is, but by a few narrow lights of its own, on less than a tenth of it. VIOLET LIES ONLY DEEP IN ITS
#: FOLDS, never along its edge: with that the low wall of the first moment was one lilac band (2026-12-30). Its upper edge is torn.
SACK_SKIN = """
float Torn = Told.z + 0.10 * (H / 1.5 - 0.5);
Cover = Torn > 0.985 && Told.w < 0.5 ? 0 : Cover;
Skin = normalize(lerp(Nn, Skin, 0.5));
Rough = 0.60;
Spec = 0.10;
float Lights = saturate(dot(reflect(-V, Skin), normalize(float3(0.25, -0.3, 0.92))));
float Folds = pow(1 - Deep, 4);
Glow = float3(0.66, 0.68, 0.78) * (0.55 * pow(Lights, 90) + 0.020 * pow(Lights, 6) * (0.4 + 0.6 * Deep)) * Sheen + Violet * Violet * Folds * 0.05;
return float3(0.0045, 0.0040, 0.0055) * (0.5 + Deep);
"""
#: THE FLOOR FOLDS UP LIKE PAPER. `Shape` is how long the strip is and how wide. Its folds lie across the way, five of them. THEY STAND AT ONCE, because the player is
#: there at once, and sink from the side they came from toward them: in 0.55 seconds all of it lies flat. At its two ends and at both sides it lies on the
#: floor, so that nobody sees where it begins.
FOLD = """
float Sinks = 0.15 + 0.15 * UV.x, Up = smoothstep(0.0, 0.05, t) * (1 - smoothstep(Sinks, Sinks + 0.25, t));
float Which = UV.x * 5, Slope = abs(frac(Which) * 2 - 1), Side = 0.5 - abs(UV.y - 0.5);
// NO TWO AS HIGH.
float Tall = 0.82 + 0.18 * sin(floor(Which) * 2.4 + 1);
float High = min(0.80 * Shape.x / 10, 46) * (1 - Slope) * Up * Tall * smoothstep(0.02, 0.30, Side);
Bent = float3(0, 0, 1);
On = float2(Which, UV.y);
Told = float4(High, t, Side, Up);
// AND NONE STRAIGHT: a crease runs a little askew across the way.
float Askew = 0.022 * sin(UV.y * 3.6 + UV.x * 7) * sin(UV.x * 3.14159);
return float3((P.x / 100 + Askew) * Shape.x, P.y / 100 * Shape.y, High + 1.5) - P;
"""
#: WHERE THE FLOOR UNDER THIS PIXEL IS ON THE SCREEN AS IT LAY BEFORE IT ROSE: the strip shows the game's own floor, bent, and lays none of its own.
FOLD_WHERE = """
float4 Lay = mul(float4(Where - float3(0, 0, Told.x), 1), View.TranslatedWorldToClip);
return saturate(float2(Lay.x, -Lay.y) / max(Lay.w, 0.001) * 0.5 + 0.5);
"""
#: ONE SLOPE IN SHADOW, THE NEXT IN LIGHT, a black line where it is creased below, a pale one where it is creased above: that is what makes it paper.
FOLD_SKIN = """
float Slope = abs(frac(On.x) * 2 - 1), Rose = saturate(Told.x / 18 + Told.w * 0.6) * smoothstep(0.0, 0.05 + 0.13 * (0.5 + 0.5 * sin(On.x * 2.9 + 1)), Told.z);
float Turned = frac(On.x) < 0.5 ? 0.34 : 1.18, Below = smoothstep(0.86, 1.0, Slope), Above = 1 - smoothstep(0.0, 0.07, Slope);
float Light = lerp(1, Turned * (1 - 0.8 * Below) + 0.35 * Above, Rose);
Clear = smoothstep(0.0, 0.05, Told.z) * smoothstep(0.0, 0.12, Told.w) * (Told.y > 0 ? 1 : 0);
return Floor * Light + Violet * Violet * Below * Rose * 0.03;
"""
