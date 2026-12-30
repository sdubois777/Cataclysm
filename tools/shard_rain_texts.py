"""What the material of Shard Rain's glass works out, as text for the engine's shader compiler (`generate_shard_rain.py`).

THE GAME TELLS EACH PIECE SEVEN NUMBERS (`ACataclysmShardRain::Write`): `When` is how long it is drawn, how wide, and its own number from 0 to 1;
`Shape` is how far it is stuck, from 0 to 1, or below nought how much of the splinters behind it is there; how brightly it flashes, from 0 to 1; and which it is: one of the
three pieces, 0 to 2, or 3 for the flash alone. `See` is how much of it is dissolved in fine dots.
ITS SIZE COMES THIS WAY and not by its place in the world, so that a direction turned to the world is never also stretched.
"""
from __future__ import annotations

#: ONLY WHAT IS ASKED FOR IS DRAWN, the rest lies in one point. The wound is drawn round only as far as the piece is stuck. THE SPLINTERS come off the piece one
#: after another and stay behind, each beside its own line, until they are gone about a metre and a half back; they are as large whatever the piece is stretched to.
#: A LENGTH THAT IS STRETCHED turns its faces outward. A FACET OF THE GLASS LOOKS ITS OWN WAY, further from the flat of the pane than it is cut: every face of one facet
#: is given the same direction, so it takes the light as one face, and none takes it as the next does.
MOVES = """
float k = floor(UV.x), In = (UV.x - k) / 0.96;
bool Glass = k < 2.5, Wound = k == 3, Flash = k == 4, Tail = k > 4.5;
float3 Size = float3(When.x, When.y, When.y);
bool Here = Glass ? abs(Shape.z - k) < 0.5 : Flash ? Shape.z > 2.5 : Shape.z < 2.5 && (Wound ? Shape.x > 0 : Shape.x < 0);
On = Glass || Tail ? float2(P.x / 100 + 0.5, UV.y) : float2(In, UV.y);
Told = float4(See, 1 + Shape.y, Glass ? saturate(Shape.x) : k, frac(When.z + In));
Bent = normalize(N / max(Size, 0.001) + float3(0, 0, 0.0001));
float Facet = floor(In * 11);
if (Glass && Facet < 9.5)
{
    float2 Its = frac(sin(float2(Facet * 12.9 + k * 78.2, Facet * 39.3 + k * 11.1)) * 43758.5453);
    float Leans = 0.22 + 0.34 * Its.x, About = Its.y * 6.2831853;
    Bent = normalize(float3(cos(About) * Leans, sin(About) * Leans, Facet < 4.5 ? 1 : -1));
}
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
    float Big = When.y * smoothstep(0.0, 0.12, Way) * (1 - smoothstep(0.55, 1.0, Way)) * saturate(-Shape.x) * (0.55 + 0.35 * Lot.y);
    float c = cos(Rolls), n = sin(Rolls), Side = lerp(3, 15, Way) * (0.5 + 0.8 * Lot.x);
    float3 Q = float3(P.x, P.y * c - P.z * n, P.y * n + P.z * c);
    Bent = float3(N.x, N.y * c - N.z * n, N.y * n + N.z * c);
    To = Q * Big + float3(-34 - 112 * Way, cos(Turn) * Side, sin(Turn) * Side);
}
return Here ? To - P : float3(-60, 0, 0) - P;
"""

#: BROKEN BLACK GLASS, AND NO LINE ROUND IT (the coordinating session, 2026-12-30: a flat dark shape with an even bright line round it is how a sticker is drawn).
#: IT IS SEEN BY THREE THINGS. Its facets, three to five to a side, are each of another darkness, 10 to 45 of 255, by the way each looks at the dungeon's sun
#: (`tools/dungeon_light.py`). One or two of them throw that sun or a light place of the sky back at the camera, sharply, and which ones changes as the piece or the player turns: the
#: glass is curved a little where the blow ran through it, so such a light wanders over its facet. And WHERE IT BROKE, on a third of its outline, the edge carries a
#: pale violet light, a third as wide as it was, uneven, brightest at the point and at the broken end. A faint violet light lies inside near the broken end, seen
#: through the thin side. THESE LIGHTS NEED NO LAMP: black glass in a dark room would be seen by nothing. Where it is stuck a violet light lies deep in the wound.
SKIN = """
float3 Pale = lerp(Violet, float3(0.86, 0.78, 1.0), 0.50);
if (Told.z > 3.5 && Told.z < 4.5)
{
    // THE FLASH: nearly white in its middle, violet at the ends of its spikes.
    Skin = Nn;
    Rough = 1;
    Spec = 0;
    Glow = lerp(float3(0.92, 0.86, 1.0), Violet, saturate(On.y * 1.6)) * lerp(3.2, 0.8, On.y) * Sheen * saturate(Told.y - 1);
    return 0;
}
if (Told.z > 2.5 && Told.z < 3.5)
{
    float Down = smoothstep(0.62, 0.80, On.y);
    Skin = normalize(lerp(Nn, Skin, 0.7));
    Skins = float3(0.012, 0.010, 0.014);
    Glow = Glow * (1 - Down) * 0.4 + Violet * Violet * Down * (0.55 + 0.15 * sin(Now * 3.1 + Told.w * 6.28));
    return Skins;
}
bool Small = Told.z > 4.5, Dull = On.y > 1.5;
float Unlit = Dull ? 2 : 0, Off = (On.y - Unlit) * 20, Pixel = abs(DDX(Off)) + abs(DDY(Off)), Own = Told.w;
// CURVED LIKE A SHELL round the place near its broken end where the blow went in, with fine waves: how high the glass stands there, in centimetres.
#define SHELL(U) length(float2(((U).x - 0.12) * 72, ((U).y - Unlit) * 20 - 5))
#define GLASS(U) (0.005 * SHELL(U) * SHELL(U) + 0.035 * sin(SHELL(U) * 0.7 + Own * 6))
float High = GLASS(On), Hx2 = GLASS(On + Ux) - High, Hy2 = GLASS(On + Uy) - High;
Skin = Small ? Nn : normalize(abs(Area) * Nn - sign(Area) * (Hx2 * A + Hy2 * B) + Nn * 0.0000001);
// WHERE THE DUNGEON'S SUN STANDS, and what this facet throws back at the camera of it and of the sky.
float3 Sun = normalize(float3(0.612, -0.354, 0.707)), Mirror = reflect(-V, Skin);
float ToSun = saturate(dot(Mirror, Sun)), Shade = saturate(0.6 * saturate(dot(Nn, Sun)) + 0.4 * Own);
float3 Body = float3(0.80, 0.78, 1.0) * (0.0031 + 0.023 * Shade * Shade);
// THE SKY IS NOT ONE BRIGHTNESS: lighter and darker places lie over it, with sharp edges, and a facet that looks at a light one shows it.
float Sky = sin(Mirror.x * 6.1 + 1.3) * sin(Mirror.y * 5.3 + 0.4) + 0.5 * sin(Mirror.z * 9.0 + Mirror.x * 4.0);
float3 Glint = float3(0.84, 0.88, 1.0) * (1.5 * pow(ToSun, 180) + 0.10 * pow(ToSun, 22)) + float3(0.62, 0.68, 0.86) * 0.30 * smoothstep(0.62, 0.70, Sky) * saturate(Mirror.z * 2 + 0.4);
// THE BREAK: uneven along its way, as thin as a third of what it was and never thinner than most of a pixel, and gone where the glass did not break.
float Lot = smoothstep(0.38, 0.62, HIGH(float2(On.x * 1.9 + Own * 0.13, Own)) / 1.5);
float Ends = max(smoothstep(0.72, 0.98, On.x), 1 - smoothstep(0.03, 0.30, On.x));
float Wide = max(0.7, 0.8 * Pixel) * (0.55 + 0.9 * Lot);
float Line = Dull || Small ? 0 : (1 - smoothstep(0.5 * Wide, Wide, Off)) * (0.25 + 0.75 * Ends) * lerp(0.04, 1.0, Lot);
float Root = 1 - smoothstep(0.03, 0.32, On.x);
Rough = 0.30;
Spec = 0.25;
Glow = Body * (Small ? 0.7 : 1.0) + Glint * (Small ? 0.5 : 1.0) * Sheen / 0.55 + Pale * Line * 2.2 * Sheen * (1 + 0.6 * saturate(Told.y - 1));
Glow += Violet * Violet * Root * (Small ? 0 : 0.012 + 0.07 * exp(-Off * 0.30));
if (Told.z <= 1)
{
    // WHERE IT WENT IN, a faint light a hand wide: at 0.6 and twice as wide the whole piece was violet and no glass.
    Glow += Violet * Violet * Told.z * 0.22 * exp(-14 * abs(On.x - 0.60)) * (0.4 + 0.6 * Own);
}
return float3(0.004, 0.004, 0.006) + 0.004 * Own;
"""
