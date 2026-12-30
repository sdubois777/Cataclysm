"""What the material of Shard Rain's glass works out, as text for the engine's shader compiler (`generate_shard_rain.py`).

THE GAME TELLS EACH PIECE SEVEN NUMBERS (`ACataclysmShardRain::Write`): `When` is how long it is drawn, how wide, and its own number from 0 to 1;
`Shape` is how far it is stuck, from 0 to 1, how brightly it flashes, from 0 to 1, and nothing; `See` is how much of it is dissolved in fine dots.
ITS SIZE COMES THIS WAY and not by its place in the world, so that a direction turned to the world is never also stretched.
"""
from __future__ import annotations

#: The wound is drawn round only as far as the piece is stuck. A LENGTH THAT IS STRETCHED turns its faces outward.
MOVES = """
float k = floor(UV.x);
bool Wound = k > 0.5;
float3 Size = float3(When.x, When.y, When.y);
On = float2((UV.x - k) / 0.96, UV.y);
Told = float4(See, 1 + Shape.y, Wound ? 9 : Shape.x, When.z);
Bent = normalize(N / max(Size, 0.001) + float3(0, 0, 0.0001));
float3 To = P * Size;
if (Wound)
{
    To = lerp(float3(12 * Size.x, 0, 0), To, Shape.x);
}
return To - P;
"""

#: BLACK GLASS. Each face takes the cold light of the room as a whole, one bright, the next black; curved lines run through it where it broke; its edges are
#: chipped and white in places. WHERE IT IS STUCK a violet light lies deep in the wound and a little way up inside the glass, and nowhere else.
SKIN = """
Skin = normalize(lerp(Nn, Skin, Told.z > 8.5 ? 0.7 : 0.12));
if (Told.z > 8.5)
{
    float Down = smoothstep(0.62, 0.80, On.y);
    Skins = float3(0.012, 0.010, 0.014);
    Glow = Glow * (1 - Down) * 0.4 + Violet * Violet * Down * (0.30 + 0.12 * sin(Now * 3.1 + Told.w * 6.28));
    return Skins;
}
float Way = On.x * 4, Face = floor(Way + 0.001), Beside = abs(frac(Way) - 0.5) * 2;
float Own = frac(sin(Face * 12.9 + Told.w * 78.2) * 437.5453);
Rough = 0.22;
Spec = 0.35;
float Light = saturate(dot(reflect(-V, Skin), normalize(float3(0.35, -0.3, 0.89))));
// THE CURVED LINES run round the place where the blow broke it, closer together the farther away.
float Off = length(float2(On.y * 3.2 - 0.3 - Own, frac(Way) - 0.5 + 0.8 * (Own - 0.5)));
float Lines = pow(0.5 + 0.5 * sin(Off * Off * 9 + Own * 6), 6) * smoothstep(0.15, 0.6, Off);
float Wide = min((abs(DDX(Way)) + abs(DDY(Way))) * 1.8 + 0.05, 0.3);
float Edges = smoothstep(1 - Wide, 1.0, Beside) * smoothstep(0.50, 0.70, HIGH(float2(Told.w * 3.1 + Face * 0.31, On.y * 0.7)) / 1.5 + 0.12);
// ONE OF ITS EDGES IS WHOLE and flashes hard while it flies: that is what is seen of it in the third of a second it is in the air.
float Hard = (abs(Way - 1) < 0.5 ? 1 : 0) * smoothstep(1 - 0.7 * Wide, 1.0, Beside) * (0.5 + 1.5 * saturate(Told.y - 1));
float Bright = Hard + 0.34 * pow(Light, 14) + 0.07 * pow(Light, 3) * (0.4 + 1.2 * Own) + 0.05 * Lines * (0.3 + Light) + 0.75 * Edges + 0.05 * pow(Rim, 1.5);
Glow = float3(0.78, 0.84, 0.95) * Bright * Sheen * (1 + 1.5 * saturate(Told.y - 1));
Glow += Violet * Violet * saturate(Told.z) * 0.5 * exp(-7 * abs(On.y - 0.60)) * (0.4 + 0.6 * Own);
return float3(0.005, 0.005, 0.007) + 0.006 * Own;
"""
