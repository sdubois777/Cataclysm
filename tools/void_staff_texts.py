"""What the materials of the Void's Staff work out, as text for the engine's shader compiler (`generate_void_staff.py`).

THE GAME TELLS EACH FORM THE SAME SEVEN NUMBERS as every other (`AGE` in `generate_void_forms.py`): `When` is how late it comes, how long it lasts and its
own number, and the script puts that text before each that moves something; `Shape` is its length, its size and one number more; `See` is how much of it is
dissolved in fine dots. What the three of `Shape` mean here stands above each text. THE CORNERS OF WHAT MOVES FAST STAND STILL AS LONG AS THEY CAN, or the engine finds nothing of them in the picture before.
"""
from __future__ import annotations

#: HOW WIDE A BALL IS AT THIS MOMENT. `Shape` is how wide it is at its end, how wide at its widest, and what it does: at 0 it stays as it is until it is
#: ended and is then gone at once, because what it ends with is shown where it ended; at 1 it stands for a fourth of its time and then shrinks, slowly and
#: then faster, until it is as wide as its end, or falls into itself where that is nought. The lens round it goes by the same.
WIDE = """
bool Shuts = Shape.z > 0.5;
float Done = When.y > 0 ? saturate(t / max(When.y, 0.05)) : 0, Fall = saturate((Done - 0.25) / 0.75);
float Wide = Shuts ? lerp(Shape.y, Shape.x, Fall * Fall * (1.6 - 0.6 * Fall)) : Shape.y;
Wide *= Shuts ? smoothstep(0.0, 0.10, t) * smoothstep(0.0, 0.10, Left) : smoothstep(0.0, 0.14, t) * smoothstep(0.37, 0.44, Left);
"""
#: ITS SKIN GOES IN SLOW WAVES, and in quicker, deeper ones while it shrinks, as if something strained against it.
BALL = WIDE + """
float3 D = P / 50;
float Strains = Shuts ? Fall * (1 - Fall) * 4 : 0;
float Wave = sin(D.x * 3.1 + Now * 2.3 + Seed * 9) * sin(D.y * 2.7 - Now * 1.9 + Seed * 23) + 0.6 * sin(D.z * 4.3 + D.x * 2.2 + Now * 3.1 + Seed * 5);
float R = 0.5 * Wide * (1 + (0.025 + 0.07 * Strains) * Wave);
Bent = N;
// AS LARGE A FOLD ON A LARGE BALL AS ON A SMALL ONE would be drawn as fine sand there, so it goes by its size.
float Folds = max(round(Wide / 60), 1);
On = float2(UV.x / 0.96 * 2 * Folds, UV.y * Folds - Now * 0.05 + Fall * 0.8);
Told = float4(saturate(max(See * (1 - 0.85 * Fall * Fall), 1 - t / 0.16)), t, Fall, Wide);
return D * R - P;
"""
#: HALF CLEAR IN THE MIDDLE AND NOT AT ITS EDGE, as a bubble is, so that whoever stands in it is seen and it still has a shape. No violet ring: a dull
#: violet light lies only in its folds, deep.
BALL_SKIN = """
float Face = saturate(dot(Nn, V));
float Clear = Told.x * smoothstep(0.10, 0.62, Face);
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Clear > Dots || Told.y <= 0 || Told.w < 0.5 ? 0 : 1;
Glow = Glow * 0.8 + Violet * Violet * pow(1 - Deep, 4) * 0.10 * Face;
return Skins * 0.7;
"""
#: THE RING OF BENT LIGHT ROUND A BALL: a second ball, wider and clear, that only shifts what is seen through it. `Told` is how large it is there.
LENS = WIDE + """
Bent = N;
On = UV;
Told = float4(0, t, 0, Wide);
return P / 100 * Wide - P;
"""
#: AND THE LIGHT THAT GOES ROUND A SMALL BALL: a thin, pale violet arc, uneven, bright on one side and nearly gone on the other, which wanders round it. Round
#: Crush's large ball there is none until it is small. It comes out of `Glow`, how much of it covers what is behind it out of `Clear`.
LENS_LIGHT = """
float Face = saturate(dot(normalize(N), V)), Out = sqrt(1 - Face * Face);
float Turn = atan2(dot(N, View.ViewUp), dot(N, View.ViewRight)) - Now * 2.6;
float Side = 0.5 + 0.5 * cos(Turn), Thick = 0.035 + 0.055 * Side * Side + 0.012 * sin(Turn * 5 + Now * 3);
float At = 0.60 + 0.03 * sin(Turn * 2 + Now * 1.7) + 0.015 * sin(Turn * 7 - Now * 4);
float Arc = smoothstep(Thick, Thick * 0.25, abs(Out - At)) * (0.05 + 0.95 * pow(Side, 1.6)) * smoothstep(260, 170, Told.w);
Clear = saturate(Arc) * (Told.y > 0 ? 1 : 0);
return lerp(Violet, float3(0.80, 0.72, 1.0), 0.55 * Side) * 1.6 * Sheen;
"""
#: HOW FAR IT SHIFTS THE PICTURE, as a share of the screen: toward the middle, most in a ring, nothing at its edge, so that no edge is seen.
LENS_BENDS = """
float Face = saturate(dot(normalize(N), V)), Ring = smoothstep(0.05, 0.45, Face) * (1 - smoothstep(0.70, 0.98, Face));
float2 Side = float2(dot(N, View.ViewRight), -dot(N, View.ViewUp));
return -Side * Ring * 0.42 * 0.5 * Told.w * Drawn * View.ViewSizeAndInvSize.zw * (Told.y > 0 ? 1 : 0);
"""
#: STONES, DUST AND STRANDS OF SLIME DRAWN INTO A HOLE. `Shape` is how far out they begin and how wide the hole is. THE OUTER END OF EVERY STRAND LIES WHERE
#: THE WELL ENDS, and stones and dust start there: that shows how large it is without a ring. The strands have different lengths and lie at uneven angles. A stone
#: creeps inward, turns a little about the middle, goes faster the nearer it is, tips over the edge and falls, each in its own time.
STONES = """
float k = floor(UV.x);
bool Chip = k > 17.5;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453);
float Beat = Now / (Chip ? 2.2 + 1.6 * Lot.y : 3.6 + 2.6 * Lot.y) + Lot.z, Way = frac(Beat), Nth = floor(Beat);
float3 New = frac(sin(float3(k * 3.7 + Nth * 17.3, k * 9.1 + Nth * 5.9, k * 5.3 + Nth * 29.7) + Seed * 31) * 43758.5453);
float Hole = 0.5 * Shape.y, From = Shape.x * lerp(0.93, 1.0, New.x), Goes = Way * Way * (0.55 + 0.45 * Way);
float Far = lerp(From, Hole * 0.72, saturate(Goes * 1.12)), Turn = New.y * 6.2831853 + 0.9 * Goes;
float Falls = saturate((Hole * 0.98 - Far) / (Hole * 0.26));
float Big = (Chip ? 0.45 + 0.35 * Lot.x : 1.3 + 1.7 * Lot.x) * smoothstep(0.0, 0.10, Way) * (1 - Falls * Falls) * saturate(t / 0.3) * smoothstep(0.0, 0.3, Left);
// IT ROLLS AS IT IS DRAGGED, by jerks.
float Rolls = (From - Far) / (Chip ? 9 : 17) + 0.4 * sin(Now * 5 + k), c = cos(Rolls), n = sin(Rolls), C = cos(Turn), S = sin(Turn);
float3 Q = float3(P.x * c + P.z * n, P.y, P.z * c - P.x * n), M = float3(N.x * c + N.z * n, N.y, N.z * c - N.x * n);
float3 To = float3(Q.x * C - Q.y * S, Q.x * S + Q.y * C, Q.z) * Big + float3(C * Far, S * Far, 1.6 * Big - 60 * Falls * Falls);
Bent = float3(M.x * C - M.y * S, M.x * S + M.y * C, M.z);
On = float2((P.x + P.z) * 0.05 + k * 0.37, P.y * 0.07);
Told = float4(See, t, k, Falls);
if (k > 47.5)
{
    // A STRAND: `P.x` runs from its outer end inward, 0 to 100; it lies in slow bends, thin outside, thick inside, and lumps run along it to the hole.
    float u = saturate(P.x / 100), Long = (Shape.x - Hole) * (0.40 + 0.58 * Lot.x), Angle = (k - 48 + 0.75 * Lot.y) / 13 * 6.2831853;
    float Bends = (sin(u * 4 + Seed * 9 + k) + 0.5 * sin(u * 9 - Now * 0.9 + k * 3)) * 0.05 * u * (1 - 0.4 * u);
    float a = Angle + Bends + 0.30 * u * u * Lot.z, r = Shape.x - Long * u * saturate(t / 0.45);
    float Lump = pow(0.5 + 0.5 * sin(u * Long * 0.045 - Now * 3.4 + k * 2), 3);
    float Thick = (2.2 + 7.0 * u + 4.5 * Lump * u) * smoothstep(0.0, 0.04, u) * smoothstep(0.0, 0.3, Left) * saturate(t / 0.2);
    float ca = cos(a), sa = sin(a);
    // IT RUNS INWARD, so its own right is turned as well, or it would be mirrored and seen from inside.
    To = float3(ca * r + sa * P.y * Thick, sa * r - ca * P.y * Thick, P.z * Thick * 0.55);
    Bent = normalize(float3(sa * N.y, -ca * N.y, N.z * 1.6) + float3(0, 0, 0.0001));
    On = float2(UV.y * 2 + k * 0.37, u * Long / 60 - Now * 0.9);
    Told = float4(See, t, k, 1);
}
return To - P;
"""
#: Pieces of the floor: dull grey stone, wet and black where the slime has it already.
STONES_SKIN = """
float Slimed = Told.z > 47.5 ? 1 : saturate(0.35 + 0.5 * Told.w + 0.8 * (Deep - 0.5));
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
float Half = Shape.z < 0.5 ? 0 : Shape.z < 1.5 ? 1 : 2, Takes = max(When.y * (Half < 0.5 ? 1 : 0.86), 0.05), Part = saturate(t / Takes);
float Up = Half < 0.5 ? smoothstep(0.0, 0.7, Part) : Half < 1.5 ? 1 : smoothstep(0.0, 0.25, Part);
float Runs = Half < 0.5 ? 0 : Half < 1.5 ? Part : saturate((Part - 0.25) / 0.75);
// THE LAST THIRD IS THE SHUTTING.
float Edge = 0.5 * Shape.y, Near = min(200, Edge * 0.6), In = saturate(Runs / 0.62), Shut = saturate((Runs - 0.62) / 0.30), Drops = smoothstep(0.88, 1.0, Runs);
float Front = lerp(lerp(Edge, Near, In * In * (1.5 - 0.5 * In)), 34, smoothstep(0.0, 1.0, Shut));
float Ending = saturate((ClosesAt + ClosingSeconds - Now) / ClosingSeconds);
bool Taken = Half < 0.5 && Part > 0.9 && Ending < 0.999;
Up *= Half < 0.5 ? smoothstep(0.0, 1.0, Ending) : 1;
float Melts = Half < 0.5 ? 1 : smoothstep(0.0, 0.22, Left);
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
        float L = lerp(Shape.x * Uneven, Reach * 0.85 + 330, smoothstep(0.0, 0.7, Shut)) * Up, k = max((0.35 + 0.75 * In + 1.35 * Shut) * s, 0.001);
        Off = max(Reach - L * s * (1 - cos(k)) / k, 0);
        High = L * s * sin(k) / k + 9 * saturate(Behind / 60) * (1 - s);
    }
    At[i] = float3(cos(a) * Off, sin(a) * Off, High * (1 - 0.9 * Drops) * Melts * (1 + 0.05 * sin(a * 9 - Now * 4)) - 3);
}
float3 Round = At[1] - At[0], Rises = At[2] - At[0];
Bent = normalize(cross(Round, Rises) + float3(cos(UV.x * 6.2831853), sin(UV.x * 6.2831853), 0.2) * 0.0001);
float Rim = Edge * 6.2831853;
On = float2(UV.x * max(round(Rim / 160), 4), UV.y * 5 - Now * 0.06);
// WHERE IT STANDS UP between the camera and the fight it is dissolved in fine dots.
float2 Camera = normalize(-View.ViewForward.xy + float2(0.0001, 0));
float Before = smoothstep(-0.25, 0.55, dot(float2(cos(UV.x * 6.2831853), sin(UV.x * 6.2831853)), Camera)) * (UV.y > 0.7 ? 1 : 0) * (1 - Drops);
Told = float4(max(See, 0.45 * Before), Taken ? -1 : t, UV.y, 0);
return At[0] - P;
"""
#: Skin and not slime: thick, black, with veins that stand out, torn at its upper edge.
SACK_SKIN = """
// ITS UPPER EDGE IS TORN and thin, and a little of the violet deep inside shows through there.
float Torn = Told.z + 0.10 * (H / 1.5 - 0.5);
Cover = Torn > 0.985 ? 0 : Cover;
float Thin = smoothstep(0.80, 0.98, Torn);
Glow = Glow * (1 - 0.5 * Thin) + Violet * Violet * Thin * 0.05 * Deep;
return Skins;
"""
#: THE FLOOR FOLDS UP LIKE PAPER. `Shape` is how long the strip is and how wide. Its folds lie across the way, five of them, and rise and sink again in its time.
#: At its two ends and at both sides it lies on the floor, so that nobody sees where it begins.
FOLD = """
float Done = saturate(t / max(When.y, 0.05)), Up = smoothstep(0.0, 0.22, Done) * (1 - smoothstep(0.45, 1.0, Done));
float Which = UV.x * 5, Slope = abs(frac(Which) * 2 - 1), Side = 0.5 - abs(UV.y - 0.5);
// ONE AFTER ANOTHER along the way, and no two as high.
float Late = saturate(Up * 1.5 - 0.5 * abs(UV.x - Done * 1.4)), Tall = 0.82 + 0.18 * sin(floor(Which) * 2.4 + 1);
float High = min(0.80 * Shape.x / 10, 48) * (1 - Slope) * Late * Tall * smoothstep(0.02, 0.30, Side);
Bent = float3(0, 0, 1);
On = float2(Which, UV.y);
Told = float4(High, t, Side, Up);
return float3(P.x / 100 * Shape.x, P.y / 100 * Shape.y, High + 1.5) - P;
"""
#: WHERE THE FLOOR UNDER THIS PIXEL IS ON THE SCREEN AS IT LAY BEFORE IT ROSE: the strip shows the game's own floor, bent, and lays none of its own.
FOLD_WHERE = """
float4 Lay = mul(float4(Where - float3(0, 0, Told.x), 1), View.TranslatedWorldToClip);
return saturate(float2(Lay.x, -Lay.y) / max(Lay.w, 0.001) * 0.5 + 0.5);
"""
#: ONE SLOPE IN SHADOW, THE NEXT IN LIGHT, a black line where it is creased below, a pale one where it is creased above: that is what makes it paper.
FOLD_SKIN = """
float Slope = abs(frac(On.x) * 2 - 1), Rose = saturate(Told.x / 18 + Told.w * 0.6) * smoothstep(0.0, 0.10, Told.z);
float Turned = frac(On.x) < 0.5 ? 0.34 : 1.18, Below = smoothstep(0.86, 1.0, Slope), Above = 1 - smoothstep(0.0, 0.07, Slope);
float Light = lerp(1, Turned * (1 - 0.8 * Below) + 0.35 * Above, Rose);
Clear = smoothstep(0.0, 0.05, Told.z) * smoothstep(0.0, 0.12, Told.w) * (Told.y > 0 ? 1 : 0);
return Floor * Light + Violet * Violet * Below * Rose * 0.03;
"""
