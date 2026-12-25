"""What the materials of Feeding Dark work out, as the shader's own text, apart from the script that builds them (`generate_feeding_dark.py`), so that a
check and a drawing outside the editor can read them.

THE BODY UNDER THE STONE and what runs there are DECALS: they darken the floor and leave its pattern to be seen, they lie under every enemy's warning,
and they give no light. Only their colour is laid on, so the stone stays as dry as it is.
"""
from __future__ import annotations

#: How many places of its back the game tells the body's material, two in each `P`. `FCataclysmSwimmersWay::Places`.
PLACES = 16

#: THE BODY. `At` is the floor's place from the middle of the decal, `P0` to `P7` its back from the snout to the tail from there, `Long` its length,
#: `Wide` half its width at the widest, `Shown` how much of it is there.
SWIMS = """
float2 Q[16] = {P0.xy, P0.zw, P1.xy, P1.zw, P2.xy, P2.zw, P3.xy, P3.zw, P4.xy, P4.zw, P5.xy, P5.zw, P6.xy, P6.zw, P7.xy, P7.zw};
float Best = 1e9, s = 0, Aside = 0, Past = 0;
for (int i = 0; i < 15; i++)
{
    float2 Next = Q[i + 1] - Q[i], From = At - Q[i];
    float u = dot(From, Next) / max(dot(Next, Next), 1), In = saturate(u);
    float2 Off = From - Next * In;
    if (dot(Off, Off) < Best)
    {
        Best = dot(Off, Off);
        s = (i + In) / 15;
        Aside = Next.x * From.y - Next.y * From.x > 0 ? sqrt(Best) : -sqrt(Best);
        Past = i < 0.5 ? max(-u, 0) * length(Next) : 0;
    }
}
float Far = abs(Aside);
Cover = 0;
if (Far > Wide * 2.4)
{
    return 0;
}
float Along = s * Long, Side = Aside > 0 ? 1 : -1, Lies = Side * 0.5;
float Fine = Noise.SampleLevel(NoiseSampler, float2(Along / 150 + Seed, Aside / 130), 1).r - 0.5;
float Broad = Noise.SampleLevel(NoiseSampler, float2(Along / 420 - Seed, Aside / 300 + 0.3), 2).r - 0.5;
// THE BODY: a long narrow head, a neck, the thick of it, and lumps that no two sides share. Behind the middle it thins out.
float Half = Wide * (0.62 + 0.38 * smoothstep(0.10, 0.34, s) - 0.16 * exp(-pow((s - 0.17) / 0.05, 2)) + 0.5 * Broad) * sqrt(saturate((s + 0.004) / 0.13)) * (1 - 0.80 * smoothstep(0.36, 0.70, s)) * smoothstep(1.0, 0.72, s);
float Soft = lerp(6, 24, saturate(Half / Wide)), In = saturate((Half - Far - Past) / Soft + 0.5 + 0.35 * Fine);
// TWO PAIRS OF FINS, swept back, that beat one after the other.
for (int f = 0; f < 2; f++)
{
    float Beat = sin(Now * 2.3 - f * 1.4 + Lies), Reach = Wide * (f ? 0.95 : 1.55) * (0.86 + 0.14 * Beat), Out = saturate((Far - 0.5 * Half) / Reach);
    float Front = (f ? 0.52 : 0.30) + 0.02 * Lies + Out * (0.11 + 0.025 * Beat) + 0.03 * Out * Out, Deep = 0.125 * (1 - 0.88 * Out * Out);
    float Edge = min(s - Front, Front + Deep - s) * Long, Fin = saturate(Edge / 14 + 0.4 + 0.4 * Fine) * saturate((0.5 * Half + Reach - Far) / 14) * step(0.45 * Half, Far);
    In = max(In, Fin * (0.92 - 0.40 * Out));
}
// AND ITS TAIL IS FIVE LONG ARMS that stream behind it, each by its own beat.
for (int a = 0; a < 5; a++)
{
    float Own = frac(a * 0.618 + Seed), Ends = 0.80 + 0.19 * Own, Goes = saturate((s - 0.46) / (Ends - 0.46));
    float Middle = Wide * Goes * ((a - 2) * 0.42 + 0.34 * sin(s * 17 - Now * (2.0 + Own) + Own * 6.28));
    float Thick = Wide * 0.21 * pow(1 - Goes, 0.7) * step(0.46, s);
    In = max(In, saturate((Thick - abs(Aside - Middle)) / 6 + 0.45 + 0.3 * Fine) * step(s, Ends) * step(0.5, Thick) * 0.94);
}
In = smoothstep(0, 1, In);
// ITS BACK: a row of uneven knobs down the middle and folds beside it, a little lighter, that go along with it. By them one sees a body and no shadow.
float Bends = Along + 46 * Broad - Far * 0.55, Mid = saturate(1 - Far / max(Half, 1)), Skin = smoothstep(0.02, 0.10, s) * smoothstep(0.72, 0.5, s);
float Knob = pow(0.5 + 0.5 * sin(Bends * 0.21), 3) * exp(-pow(Aside / (0.17 * Wide), 2));
float Fold = smoothstep(0.45, 0.95, 0.5 + 0.5 * sin(Bends * 0.21 + 1.6 + 2.2 * Fine)) * smoothstep(0, 0.4, Mid) * smoothstep(1, 0.7, Mid) * saturate(0.6 + 2 * Broad);
Cover = In * (0.72 + 0.10 * Mid - Skin * (0.30 * Knob + 0.17 * Fold) + 0.05 * Fine);
// PALE EYES of four sizes on the head and behind it, on no line; each opens and shuts by itself.
float Eyes = 0, Size = 0;
for (int k = 0; k < 4; k++)
{
    float Own = frac(k * 0.618 + Seed * 7), Beat = frac(Now * (0.16 + 0.05 * Own) + Own * 3.7);
    float Open = smoothstep(0.02, 0.07, Beat) * smoothstep(0.80, 0.74, Beat), Big = (8.5 + 5 * frac(Own * 5.3)) * Wide / 52;
    float2 Off = float2(Along - (0.055 + 0.075 * k + 0.02 * Own) * Long, Aside - (k % 2 ? -1 : 1) * (0.30 + 0.22 * Own) * Wide);
    float Lid = length(Off / float2(Big, max(0.62 * Big * Open, 0.05)));
    float Its = Open > 0.03 ? smoothstep(1.10, 0.72, Lid) * lerp(0.06, 1, smoothstep(0.07, 0.15, length(Off / float2(3.6, 0.6)) / Big)) * lerp(1, 0.6, saturate(Lid)) : 0;
    Eyes = max(Eyes, Its);
}
Eyes *= step(0.5, In);
Cover = saturate(lerp(Cover, 0.80, Eyes)) * Shown;
return lerp(float3(0.0040, 0.0038, 0.0048), float3(0.34, 0.33, 0.27), Eyes);
"""

#: WHAT RUNS OR OPENS IN THE FLOOR FOR A MOMENT. `Kind` 0 is the lump that runs along `Way` from where one was taken to the user, 1 the dark place one
#: sinks into, 2 the floor that sags. `At` is the floor's place from the decal's middle, `Long` and `Wide` are its sides, `Lasts` its seconds.
RUNS = """
float t = saturate((Now - BornAt) / Lasts), Came = step(BornAt, Now) * step(Now, BornAt + Lasts);
float2 Mid = float2(dot(At, Way), Way.x * At.y - Way.y * At.x), On = float2(Mid.x + 0.5 * Long, Mid.y);
float Fine = Noise.SampleLevel(NoiseSampler, On / 260 + BornAt, 1).r - 0.5;
if (Kind < 0.5)
{
    // THICK IN FRONT, and thinner behind it for as far as it came in a tenth of a second.
    float Room = 0.34 * Wide, Head = lerp(Room, Long - Room, t), Behind = Head - On.x, Lies = saturate(Behind / max(0.33 * Long, 60));
    float Half = 0.29 * Wide * (Behind < 0 ? 1 : 1 - 0.85 * Lies), Off = Behind < 0 ? length(float2(Behind, On.y)) : abs(On.y);
    Cover = Came * smoothstep(0, 1, saturate((Half - Off) / 12 + 0.5 + Fine)) * (Behind < 0 ? 1 : 1 - Lies) * 0.80 * smoothstep(0, 0.12, t) * smoothstep(1, 0.85, t);
}
else if (Kind < 1.5)
{
    float Half = 0.40 * Wide * smoothstep(0, 0.22, t) * smoothstep(1, 0.62, t);
    Cover = Came * smoothstep(0, 1, saturate((Half * (1 + 0.5 * Fine) - length(Mid)) / 9 + 0.5)) * step(1, Half) * 0.93;
}
else
{
    // A DISH: darkest a little off its middle, away from the light.
    float Sags = sin(3.1416 * sqrt(t)), Off = length(Mid) / (0.5 * Wide);
    Cover = Came * Sags * saturate(1 - Off) * (0.55 + 0.35 * saturate(0.6 - length(Mid / (0.5 * Wide) + float2(0.25, 0.25))) + 0.3 * Fine) * 1.1;
}
Cover = saturate(Cover);
return float3(0.004, 0.0038, 0.0048);
"""

#: THE JAWS: up out of the floor wide open, SHUT WITHIN 0.15 SECONDS, and down within 0.23. `Shape` is how high and how wide they are, from the middle.
#: `ACataclysmDarkFeast::ShutsAfterSeconds` holds the moment they meet, 0.35. They stand shut on the model; `UV.x` over 1.5 is the jaw on the other side.
JAWS = """
float Way = UV.x > 1.5 ? -1 : 1, Up = smoothstep(0, 0.15, t), Shuts = saturate((t - 0.20) / 0.15), Sinks = 1 - saturate(Left / 0.22);
Shuts *= Shuts;
Sinks *= Sinks;
// THEY GAPE A LITTLE WIDER just before they shut, and spring back a little when they meet.
float Turn = (lerp(1.75, 0.92, Up) + 0.12 * smoothstep(0.10, 0.20, t)) * (1 - Shuts) + 0.09 * sin(saturate((t - 0.35) / 0.10) * 3.1416);
float c = cos(Turn), n = sin(Turn) * Way;
float3 To = P * float3(Shape.y, Shape.y, Shape.x) / 100;
To = float3(To.x * c + To.z * n, To.y, To.z * c - To.x * n);
To.z -= Shape.x * (0.35 * (1 - Up) + 1.2 * Sinks);
Bent = normalize(float3(N.x * c + N.z * n, N.y, N.z * c - N.x * n));
// DARKER THE DEEPER INSIDE.
Told = float4(See, t, dot(N, P) < 0 ? 0.75 * saturate(abs(P.x) / 85) : 0, Left);
return To - P;
"""

#: THE FLOOR THEY COME THROUGH, `Shape.y` from its middle to its edge. The slabs are pushed up at their inner edge and drop back; the pieces fly and fall;
#: all of it is gone in fine dots at the end.
BREAK = """
float k = min(floor(UV.x), 18), Wide = Shape.y / 100;
float3 Lot = frac(sin(float3(k * 12.9 + Seed * 78.2, k * 39.3 + Seed * 11.1, k * 73.1 + Seed * 45.7)) * 43758.5453), To = P;
float Falls = saturate((t - 0.42 - 0.08 * Lot.x) / 0.14);
Bent = N;
if (k < 0.5)
{
    // THE DARK opens at once and shuts under the slabs that drop back.
    To = float3(P.xy * Wide * 0.98 * smoothstep(0, 0.09, t) * smoothstep(0.80, 0.55, t), 1.0);
}
else if (k < 11.5)
{
    float Turns = (k + 0.24 * sin(k * 2.7)) / 11 * 6.2831853, Leans = (0.35 + 0.42 * Lot.y) * smoothstep(0, 0.08, t) * (1 - Falls * Falls);
    Leans += 0.06 * sin(saturate((t - 0.56 - 0.08 * Lot.x) / 0.10) * 3.1416);
    // ROUND ITS OUTER EDGE, which stays on the floor.
    float3 Ahead = float3(cos(Turns), sin(Turns), 0), Foot = Ahead * 118;
    float3 From = P - Foot;
    float Out = dot(From, Ahead), c = cos(Leans), n = sin(Leans);
    To = Foot + (From - Ahead * Out - float3(0, 0, From.z)) + Ahead * (Out * c + From.z * n) + float3(0, 0, From.z * c - Out * n);
    float Faces = dot(N, Ahead);
    Bent = normalize(N - Ahead * Faces - float3(0, 0, N.z) + Ahead * (Faces * c + N.z * n) + float3(0, 0, N.z * c - Faces * n));
    To = To * Wide + float3(0, 0, 2.5);
}
else
{
    // UP, OUTWARD AND DOWN AGAIN, turning as it flies.
    float Turns = (k + Lot.x) * 0.9 + Seed * 6.28, Flies = saturate(t / (0.34 + 0.14 * Lot.y)), Spin = (1 - Flies) * (3 + 5 * Lot.z) * (Lot.y > 0.5 ? 1 : -1);
    float3 Axis = normalize(float3(-sin(Turns), cos(Turns), 0.3));
    float c = cos(Spin), n = sin(Spin);
    To = P * c + cross(Axis, P) * n + Axis * dot(Axis, P) * (1 - c);
    Bent = N * c + cross(Axis, N) * n + Axis * dot(Axis, N) * (1 - c);
    To += float3(cos(Turns), sin(Turns), 0) * Shape.y * lerp(0.25, 1.05 + 0.5 * Lot.z, Flies);
    To.z += 6 + (110 + 70 * Lot.x) * Flies * (1 - Flies) * 1.6;
}
On = P.xy + k * 37;
Told = float4(max(See, 1 - saturate(Left / 0.22)), t, k, UV.y);
return To - P;
"""

#: Dry stone as dark and as grey as the floor (`ARM_SKIN` in `generate_void_forms.py`), and the dark between.
BREAK_SKIN = """
float Of = Noise.SampleLevel(NoiseSampler, On / 95, 1).r;
Skin = normalize(N);
Rough = 0.9;
Spec = Told.z < 0.5 ? 0 : 0.25;
Glow = 0;
float Dots = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
Cover = Told.x > Dots || Told.y <= 0 ? 0 : 1;
return Told.z < 0.5 ? float3(0, 0, 0) : float3(0.056, 0.054, 0.049) * (0.42 + Of) * (Told.w < 1.5 ? 0.5 : 1);
"""
