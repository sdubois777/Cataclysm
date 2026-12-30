"""What the material of Shard Rain's glass works out, as text for the engine's shader compiler (`generate_shard_rain.py`).

THE GAME TELLS EACH PIECE SEVEN NUMBERS (`ACataclysmShardRain::Write`): `When` is how long it is drawn, how wide, and its own number from 0 to 1;
`Shape` is how far it is stuck, from 0 to 1, or below nought how much of the splinters behind it is there; how brightly it flashes, from 0 to 1; and which it is: one of the
three pieces, 0 to 2, or 3 for the flash alone. `See` is how much of it is dissolved in fine dots.
ITS SIZE COMES THIS WAY and not by its place in the world, so that a direction turned to the world is never also stretched.
"""
from __future__ import annotations

#: ONLY WHAT IS ASKED FOR IS DRAWN, the rest lies in one point. The wound is drawn round only as far as the piece is stuck. THE SPLINTERS come off the piece one
#: after another and stay behind, each beside its own line, until they are gone about a metre and a half back; they are as large whatever the piece is stretched to.
#: A LENGTH THAT IS STRETCHED turns its faces outward.
MOVES = """
float k = floor(UV.x), In = (UV.x - k) / 0.96;
bool Glass = k < 2.5, Wound = k == 3, Flash = k == 4, Tail = k > 4.5;
float3 Size = float3(When.x, When.y, When.y);
bool Here = Glass ? abs(Shape.z - k) < 0.5 : Flash ? Shape.z > 2.5 : Shape.z < 2.5 && (Wound ? Shape.x > 0 : Shape.x < 0);
On = Glass || Tail ? float2(P.x / 100 + 0.5, UV.y) : float2(In, UV.y);
Told = float4(See, 1 + Shape.y, Glass ? saturate(Shape.x) : k, frac(When.z + In));
Bent = normalize(N / max(Size, 0.001) + float3(0, 0, 0.0001));
float3 To = P * Size;
if (Wound)
{
    To = lerp(float3(12 * Size.x, 0, 0), To, saturate(Shape.x));
}
if (Flash)
{
    // THIN AS IT GOES OUT and further out as it does.
    To = P * When.y * float3(1, 1, 1) * lerp(1.15, 0.6, Shape.y);
    Bent = N;
}
if (Tail)
{
    float Which = floor(In * 9);
    float3 Lot = frac(sin(float3(Which * 12.9 + When.z * 78.2, Which * 39.3 + When.z * 11.1, Which * 73.1 + When.z * 45.7)) * 43758.5453);
    float Way = frac(Now / 0.34 + Which / 9 + 0.05 * Lot.x), Turn = (Which * 0.382 + 0.2 * Lot.y) * 6.2831853, Rolls = Now * (9 + 8 * Lot.z) + Lot.x * 6.28;
    float Big = When.y * smoothstep(0.0, 0.12, Way) * (1 - smoothstep(0.55, 1.0, Way)) * saturate(-Shape.x) * (0.8 + 0.5 * Lot.y);
    float c = cos(Rolls), n = sin(Rolls), Side = lerp(3, 15, Way) * (0.5 + 0.8 * Lot.x);
    float3 Q = float3(P.x, P.y * c - P.z * n, P.y * n + P.z * c);
    Bent = float3(N.x, N.y * c - N.z * n, N.y * n + N.z * c);
    To = Q * Big + float3(-34 - 112 * Way, cos(Turn) * Side, sin(Turn) * Side);
}
return Here ? To - P : float3(-60, 0, 0) - P;
"""

#: BLACK GLASS WITH A LIGHT IN ITS BROKEN EDGES. The body stays black: each face is only a little colder or darker than the next. All round it, where it broke, sits a pale
#: violet light, two to three centimetres wide and never less than a pixel and a half: that is what is seen of it on dark stone from nine metres. IT IS
#: UNEVEN, strong here and weak there, AND NOWHERE OUT, or it would read as a drawn line. Where it is stuck a violet light lies deep in the wound and a little way up inside the glass.
SKIN = """
Skin = normalize(lerp(Nn, Skin, Told.z > 2.5 && Told.z < 3.5 ? 0.7 : 0.10));
float3 Pale = lerp(Violet, float3(0.86, 0.78, 1.0), 0.50);
if (Told.z > 3.5 && Told.z < 4.5)
{
    // THE FLASH: nearly white in its middle, violet at the ends of its spikes.
    Rough = 1;
    Spec = 0;
    Glow = lerp(float3(0.92, 0.86, 1.0), Violet, saturate(On.y * 1.6)) * lerp(3.2, 0.8, On.y) * Sheen * saturate(Told.y - 1);
    return 0;
}
if (Told.z > 2.5 && Told.z < 3.5)
{
    float Down = smoothstep(0.62, 0.80, On.y);
    Skins = float3(0.012, 0.010, 0.014);
    Glow = Glow * (1 - Down) * 0.4 + Violet * Violet * Down * (0.55 + 0.15 * sin(Now * 3.1 + Told.w * 6.28));
    return Skins;
}
bool Small = Told.z > 4.5;
float Off = On.y * 20, Pixel = abs(DDX(Off)) + abs(DDY(Off)), Own = Told.w;
float Lot = smoothstep(0.32, 0.68, HIGH(float2(On.x * 0.9 + Own * 0.13, Own)) / 1.5);
float Wide = max(Small ? 1.0 : 2.1, 1.4 * Pixel) * (0.75 + 0.5 * Lot);
float Line = 1 - smoothstep(0.55 * Wide, Wide, Off);
// CURVED LINES in the dark faces, where the blow ran through it, seen only from near.
float Runs = length(float2(On.x * 3.2 - 0.3, Off * 0.09 - 0.8));
float Lines = pow(0.5 + 0.5 * sin(Runs * Runs * 11 + Own * 6), 6);
Rough = 0.30;
Spec = 0.25;
Glow = Pale * Line * (Small ? 0.45 : 1.0) * lerp(0.5, 1.8, Lot) * Sheen * (1 + 0.6 * saturate(Told.y - 1));
Glow += Violet * Violet * exp(-Off * 0.34) * (Small ? 0.02 : 0.10) + float3(0.55, 0.62, 0.80) * (0.004 + 0.014 * Own * Own + 0.008 * Lines);
if (Told.z <= 1)
{
    Glow += Violet * Violet * Told.z * 0.6 * exp(-7 * abs(On.x - 0.60)) * (0.4 + 0.6 * Own);
}
return float3(0.004, 0.004, 0.006) + 0.005 * Own;
"""
