"""Make what ground that hurts is drawn with where it does not burn: the Void's, Death's and War's.

    python tools/run_editor_python.py --allow-rendering tools/generate_hurting_floor.py

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. IT BUILDS WHAT HAS NO FILE and leaves the rest: to
build one again, remove its file first. `CataclysmHurtingFloor.cpp` lays them and says which ground gets which.

THE FLOOR THAT IS THERE, AND WHAT HAS HAPPENED TO IT (`docs/Enemy_Looks.md`), as with burning ground. Six decals and one tooth:
`M_FX_FloorRift`   a tear that lies flat in the floor, with depth in it; the teeth stand round it
`M_FX_FloorSlime`  black slime that creeps, with bubbles like closed mouths; `Film` leaves only threads in the joints, `Flow` lets it run to the middle
`M_FX_FloorStreams` narrow black streams of wet slime that run to Gravity Well's hole, wider and closer together toward it
`M_FX_FloorFlesh`  the floor has peeled off like skin; the rows of teeth stand in what is under it
`M_FX_FloorFrost`  dirty frost and black earth, with light only in thin cracks
`M_FX_FloorIron`   oil and iron filings; the splinters stand in it
`SM_FX_FloorTooth` one tooth, which its material lets bite, and which is a splinter of iron where `Iron` is 1
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import feeding_dark_shapes  # noqa: E402
import generate_effect_materials as fx  # noqa: E402 -- it lies beside this script
import generate_void_forms as forms  # noqa: E402
from generate_burning_floor import flat, picture, scalar, times  # noqa: E402
from generate_ground_looks import MESHES, NEVER, ONE, THREE, code, fire  # noqa: E402

#: How long the tooth is as it is modelled, in cm: `CataclysmHurtingFloor.cpp` counts in it.
TOOTH_CM = 100.0


def one(at: str, turn: int = 0) -> str:
    """The noise once, turned: THE PICTURE HAS ONE LIGHT STRIPE, and unturned its repeats lay in rows along the world."""
    c, s = ((0.8, 0.6), (0.28, 0.96), (0.96, -0.28))[turn]
    return f"Noise.Sample(NoiseSampler, mul(float2x2({c}, {s}, {-s}, {c}), {at})).r"


def noise(at: str) -> str:
    """The noise twice, turned two ways and of two sizes, so that no repeat is seen. Its middle and its swing are as of one."""
    return f"(0.62 + 0.71 * ({one(at)} + {one(f'(({at}) * 1.31 + 0.37)', 1)} - 1.24))"


#: EVERY DECAL BEGINS WITH THIS. `Here` is the place from the ground's middle in cm, `Way` its own forward. `Half`, `Round`: as `UNDER` in
#: `generate_burning_floor.py` has them. `In` is how far inside the true edge a place lies, `Grow` runs from 0 to 1 as it comes, `Stays` back to 0 as it goes.
HEAD = f"""
float2 P = float2(dot(Here, Way), dot(Here, float2(-Way.y, Way.x))), Q = abs(P) - (Half - Round.x);
float In = Round.x - length(max(Q, 0.0)) - min(max(Q.x, Q.y), 0.0), Out = length(P);
if (Round.y > 0.0 && Round.y < 3.14) In = min(In, sin(clamp(Round.y - abs(atan2(P.y, P.x)), -1.5708, 1.5708)) * Out);
float A = {noise("At / 2.6")}, B = {noise("At / 0.74 + 0.3")};
float Grow = smoothstep(0.0, 1.0, (Now - BornAt) / Comes), Stays = saturate((1.0 - (Now - ClosesAt) - 0.3 * A) * 2.2);
float2 Outward = Here / max(length(Here), 1.0);
"""

#: A TEAR AND NOT A ROUND HOLE: it is so much narrower than long. `CataclysmHurtingFloor.cpp` stands its teeth along the same edge.
NARROWER = 1.9


def edge(turn: str) -> str:
    """How far the tear's edge lies from its middle, as a share of its half length."""
    return f"(0.88 + 0.05 * sin(3.0 * ({turn}) + 1.3) + 0.045 * sin(7.0 * ({turn}) + 0.4) + 0.025 * sin(13.0 * ({turn})))"


RIFT = HEAD + f"""
float2 Bent = P * float2(1.0, {NARROWER});
float Turn = atan2(Bent.y, Bent.x), Off = length(Bent), Reach = Half.x * Grow * smoothstep(0.0, 0.8, Stays);
float Rim = Reach * {edge("Turn")}, Hole = smoothstep(-1.5, 1.5, Rim - Off);
// DOWN ALONG THE LINE OF SIGHT until a wall is met.
float2 Leans = float2(dot(V.xy, Way), dot(V.xy, float2(-Way.y, Way.x))) / max(V.z, 0.35);
float Deep = 230.0, Side = 0.0;
[unroll] for (int k = 11; k >= 1; --k)
{{
    float D = k * 14.0;
    float2 S = (P - Leans * D) * float2(1.0, {NARROWER});
    float T = atan2(S.y, S.x);
    if (length(S) > Reach * {edge("T")} * (1.0 - 0.0016 * D)) {{ Deep = D; Side = T; }}
}}
float Wall = step(Deep, 200.0);
float2 Low = At - Leans * Deep * 0.01;
float Folds = {noise("float2(Side * 1.3, Deep * 0.004 + Now * 0.03)")}, Lives = {noise("Low / 1.3 + float2(0.02, 0.05) * Now")};
float3 Throat = lerp(float3(0.0015, 0.001, 0.002), float3(0.024, 0.017, 0.052) * (0.25 + 1.3 * Folds) * exp(-Deep / 75.0), Wall);
// LIGHT ONLY DEEP IN IT: its walls are wet and black like the Voidling.
Glow = Violet * Hole * (1.0 - Wall) * 0.16 * smoothstep(0.55, 0.95, Lives);
// THE FLOOR ROUND IT is torn up, wet and black to the true edge; its stones are seen between.
float Lip = smoothstep(-6.0, 4.0, In - 14.0 + (A - 0.62) * 60.0 + (B - 0.62) * 40.0) * smoothstep(-24.0, -8.0, In + (B - 0.62) * 20.0) * smoothstep(1.2 * Reach, 1.2 * Reach - 30.0, Out);
float Rolls = saturate((Off - Rim) / 40.0);
Cover = max(Hole, Lip * lerp(0.97, 0.45 + 0.5 * smoothstep(0.5, 0.75, B), Rolls)) * saturate(Stays * 3.0);
Rough = lerp(0.38, 0.9, Hole);
N = normalize(lerp(float3(-Outward * (0.9 - 1.8 * Rolls) * (1.0 - 0.6 * Rolls) + (float2(A, B) - 0.62) * 0.9, 1.0), float3(0.0, 0.0, 1.0), Hole));
return lerp(float3(0.014, 0.012, 0.022) * (0.5 + B), Throat, Hole);
"""

#: Where a place in the slime lies at this moment, on its way inward: two pictures that take turns, so that neither is ever drawn far out of shape.
SLIME = HEAD + f"""
float F0 = frac(Now * 0.22), F1 = frac(Now * 0.22 + 0.5), Turns = abs(1.0 - 2.0 * F0);
float High[3];
[unroll] for (int k = 0; k < 3; ++k)
{{
    float2 S = At + float2(k == 1 ? 0.015 : 0.0, k == 2 ? 0.015 : 0.0);
    // AS FAR AS IT LIES FROM THE MIDDLE, the farther it runs: by an even step everything was drawn out into rays.
    float2 S0 = S + Here * 0.004 * Flow * F0, S1 = S + Here * 0.004 * Flow * F1 + 0.37;
    float Swells = lerp({one("(S0 / 1.25 + float2(0.008, 0.005) * Now)")}, {one("(S1 / 1.25 + float2(0.008, 0.005) * Now)", 1)}, Turns);
    float Runs = lerp({one("(S0 / 0.45 - float2(0.02, 0.013) * Now)", 2)}, {one("(S1 / 0.45 - float2(0.02, 0.013) * Now)")}, Turns);
    High[k] = Swells * 9.0 + Runs * 1.1;
}}
// BUBBLES LIKE CLOSED MOUTHS: each swells, its lips press together, and it sinks back. Not where the slime is a film.
float Slit = 0.0, Dome = 0.0;
float2 Round_ = 0.0;
[branch] if (Bubbles > 0.0)
{{
    [unroll] for (int i = 0; i < 4; ++i)
    {{
        float2 C = floor(At / 0.36 - 0.5) + float2(i % 2, i / 2), M = fmod(abs(C), 289.0);
        float2 R = frac(sin(float2(dot(M, float2(127.1, 311.7)), dot(M, float2(269.5, 183.3)))) * 43758.5453);
        float Life = frac(Now / (2.4 + 2.0 * R.x) + R.y), Wide = (7.0 + 7.0 * R.y) * smoothstep(0.0, 0.5, Life) * smoothstep(1.0, 0.85, Life) * step(0.4, R.x) * Bubbles;
        float2 To = (At - (C + 0.3 + 0.4 * R) * 0.36) * 100.0, Lips = float2(cos(R.x * 6.28), sin(R.x * 6.28));
        float X = dot(To, Lips), Y = dot(To, float2(-Lips.y, Lips.x)), Is = sqrt(saturate(1.0 - dot(To, To) / max(Wide * Wide, 0.01)));
        float Line = smoothstep(2.2, 0.6, abs(Y + 0.16 * Wide * cos(1.7 * X / max(Wide, 1.0)))) * step(abs(X), 0.78 * Wide) * step(1.0, Wide);
        // THE LIPS BULGE to either side of the line between them.
        if (Is > Dome) {{ Dome = Is; Round_ = To / max(Wide, 1.0) + float2(-Lips.y, Lips.x) * sign(Y) * 0.9 * exp(-abs(Y) / 2.5) * step(abs(X), 0.8 * Wide); }}
        Slit = max(Slit, Line);
    }}
}}
float Thick = smoothstep(0.45, 0.7, 0.6 * A + 0.4 * High[0] / 9.0);
// THREADS THAT CREEP: where the noise passes one height, in two sizes.
float Threads = max(1.0 - smoothstep(0.012, 0.05, abs({noise("At / 1.5")} - 0.62)), 0.8 - 0.8 * smoothstep(0.01, 0.045, abs({noise("At / 0.85 + 0.41")} - 0.6)));
float Edge = In - 16.0 + (A - 0.62) * 105.0 + (B - 0.62) * 34.0 - (1.0 - Grow * smoothstep(0.0, 0.9, Stays)) * (Half.y + 40.0);
float Lies = smoothstep(-7.0, 5.0, Edge) * smoothstep(-24.0, -8.0, In + (B - 0.62) * 20.0);
// THE FLOOR'S STONES are seen where it is thin; the joints and the thick places are black.
Cover = Lies * lerp(max(max(0.45 + 0.4 * Threads, 0.97 * Thick), 0.98 * saturate(Dome * 3.0)), max(0.95 * Threads, 0.42 * Thick), Film) * saturate(Stays * 3.0);
N = normalize(float3(lerp(-float2(High[1] - High[0], High[2] - High[0]) / 1.5, Round_ * 1.2, saturate(Dome * 4.0)), 1.0));
Rough = lerp(0.36, 0.4, Film);
float Beats = 0.6 + 0.4 * sin(Now * 1.7 + A * 14.0);
Glow = Violet * Lies * Stays * lerp(0.035 * Slit + 0.02 * Threads * (1.0 - Thick), 0.30 * Threads * Threads * Beats, Film);
return float3(0.013, 0.0095, 0.016) * (0.6 + 0.8 * B) * (1.0 - 0.85 * Slit);
"""

#: THE ROWS STAND ACROSS, `Rows` apart, the first `FirstRow` from the point: `CataclysmHurtingFloor.cpp` plants the teeth in the same lines.
FLESH = HEAD + f"""
float Gone = smoothstep(0.0, 60.0, Half.x * 1.1 * Grow * saturate(Stays * 1.4) - Out);
// NO STRAIGHT EDGE: it is torn off in flaps, and the rows of teeth wave.
float Torn = In - 26.0 + (A - 0.62) * 110.0 + (B - 0.62) * 40.0, Wave = 30.0 * sin(P.y / 190.0 + 1.0) + 13.0 * sin(P.y / 67.0 + 2.1);
float High[3];
[unroll] for (int k = 0; k < 3; ++k)
{{
    float2 E = float2(k == 1 ? 1.5 : 0.0, k == 2 ? 1.5 : 0.0), S = At + E * 0.01;
    float Far = length(Here + E) + Wave;
    High[k] = 5.0 * pow(0.5 + 0.5 * cos((Far - FirstRow) / Rows * 6.2832), 2.0) + 6.0 * {one("(S / 0.62 + float2(0.012, 0.02) * Now)")} + 0.7 * {one("(S / 0.21)", 1)};
}}
float Ridge = pow(0.5 + 0.5 * cos((Out + Wave - FirstRow) / Rows * 6.2832), 2.0);
// THE SKIN THAT PEELED OFF lies rolled up along the edge, paler, with a dark line under it.
float Roll = smoothstep(-5.0, 3.0, Torn) * smoothstep(24.0, 14.0, Torn), Shadow = smoothstep(12.0, 20.0, Torn) * smoothstep(52.0, 22.0, Torn);
float Veins = 1.0 - smoothstep(0.01, 0.045, abs({noise("At / 0.95")} - 0.62));
float Wet = {noise("At / 0.33")};
float3 Meat = lerp(float3(0.006, 0.005, 0.011), float3(0.019, 0.014, 0.038), saturate(0.25 + 0.55 * Ridge + 0.5 * (Wet - 0.6))) * (1.0 - 0.8 * Shadow);
Glow = Violet * Veins * (1.0 - Ridge) * 0.05 * (1.0 - Roll) * Gone * smoothstep(10.0, 40.0, Torn) * (0.6 + 0.4 * sin(Now * 2.1 - Out * 0.012));
N = normalize(float3(-(High[1] - High[0]) / 1.5, -(High[2] - High[0]) / 1.5, 1.0));
Rough = lerp(0.36, 0.7, Roll);
Cover = smoothstep(-5.0, 1.0, Torn) * Gone * 0.985;
return lerp(Meat, float3(0.058, 0.056, 0.074) * (0.35 + 0.9 * Wet), Roll);
"""

FROST = HEAD + f"""
float Edge = In - 16.0 + (A - 0.62) * 105.0 + (B - 0.62) * 36.0 - (1.0 - Grow * smoothstep(0.0, 0.9, Stays)) * (Half.y + 40.0);
float Lies = smoothstep(-14.0, 26.0, Edge) * smoothstep(-24.0, -8.0, In + (B - 0.62) * 20.0);
float Fine = {noise("At / 0.31")}, Grain = {noise("At / 0.12 + 0.17")};
float Earth = Lies * saturate(smoothstep(0.35, 0.75, 0.55 * A + 0.45 * B) + Grave * smoothstep(210.0, 120.0, Out));
// FROST GROWS IN FEATHERS from the black earth's edge over the stones.
float Rime = Lies * lerp(1.0, 0.25 + 0.75 * smoothstep(120.0, 230.0, Out), Grave) * smoothstep(0.5, 0.78, 0.5 * Fine + 0.35 * Grain + 0.3 * (1.0 - abs(2.0 * B - 1.2)));
float Crack = max(1.0 - smoothstep(0.005, 0.021, abs({noise("At / 1.35")} - 0.62)), 0.5 - 0.5 * smoothstep(0.005, 0.018, abs({noise("At / 0.8 + 0.23")} - 0.63)));
// IN SOME PLACES, not as a net over all of it; and the dead lie dark: no light in the open grave.
Crack *= Lies * smoothstep(0.0, 30.0, In) * smoothstep(0.50, 0.66, A) * lerp(1.0, smoothstep(145.0, 200.0, Out), Grave);
Cover = saturate(max(max(0.9 * Earth, lerp(0.62, 0.34, Hostile) * Rime), Crack) + 0.2 * Lies) * saturate(Stays * 3.0);
Rough = lerp(0.93, 0.5, Rime * (1.0 - Earth));
float dX = {noise("(At + float2(0.012, 0.0)) / 0.31")} - Fine, dY = {noise("(At + float2(0.0, 0.012)) / 0.31")} - Fine;
N = normalize(float3(-float2(dX, dY) * 5.0, 1.0));
Glow = Fire * Crack * Crack * lerp(0.42, 0.26, Hostile) * (0.75 + 0.25 * sin(Now * 0.9 + A * 11.0)) * Stays;
return lerp(lerp(float3(0.30, 0.32, 0.31) * (0.6 + 0.5 * Grain), float3(0.013, 0.0115, 0.010) * (0.5 + Fine), saturate(Earth * 1.2)), float3(0.004, 0.004, 0.004), Crack);
"""

IRON = HEAD + f"""
float Edge = In - 14.0 + (A - 0.62) * 95.0 + (B - 0.62) * 34.0 - (1.0 - Grow * smoothstep(0.0, 0.9, Stays)) * (Half.y + 40.0);
float Lies = smoothstep(-8.0, 10.0, Edge) * smoothstep(-24.0, -8.0, In + (B - 0.62) * 20.0);
float Fine = {noise("At / 0.3")}, Grain = {noise("At / 0.085")};
float Pool = smoothstep(0.56, 0.61, 0.7 * {noise("At / 1.45 + 0.11")} + 0.3 * B), Filing = smoothstep(0.80, 0.86, Grain) * (1.0 - Pool);
// OIL STANDS in smooth black pools with an edge; between them the stones are only grimy.
Cover = Lies * saturate(max(0.93 * Pool, 0.18 + 0.42 * smoothstep(0.45, 0.8, Fine)) + Filing) * saturate(Stays * 3.0);
Rough = lerp(lerp(0.75, 0.44, Pool), 0.35, Filing);
N = normalize(float3((float2(Fine, Grain) - 0.62) * (1.0 - Pool) * 0.5, 1.0));
Glow = 0.0;
return lerp(lerp(float3(0.02, 0.018, 0.016), float3(0.006, 0.0055, 0.005), Pool), float3(0.16, 0.165, 0.17), Filing);
"""

#: `More` is its chance, how much later it comes, how it leans in rest and how far it swings, in radians, toward its own +X.
BITES = f"""
float Up = saturate((Now - BornAt - More.y) * 3.5), Down = saturate(1.0 - (Now - ClosesAt) * 2.4);
Up = Up * Up * (3.0 - 2.0 * Up) * Down;
float Beat = pow(0.5 + 0.5 * sin(Now * (3.1 + 0.5 * More.x) + More.x * 1.4 + Own), 3.0);
float Lean = More.z + More.w * Beat, S = sin(Lean), C = cos(Lean);
float3 To = float3(P.x * C + P.z * S, P.y, P.z * C - P.x * S);
To.z -= (1.0 - Up) * {TOOTH_CM * 1.3};
return To - P;
"""

TOOTH = f"""
float Along = saturate((UV.x - 0.02) / 0.96), Streak = {noise("float2(UV.x * 0.4 + Chance * 3.7, UV.y * 0.9 + Chance)")};
// GUM ROUND ITS ROOT, then a brown neck, then old bone, worn at the tip.
float3 Bone = lerp(float3(0.075, 0.045, 0.025), float3(0.36, 0.31, 0.21), smoothstep(0.22, 0.65, Along + 0.25 * (Streak - 0.6))) * (0.55 + 0.7 * Streak);
Bone = lerp(float3(0.011, 0.009, 0.020), Bone, smoothstep(0.13, 0.24, Along));
float Rust = smoothstep(0.55, 0.8, Streak);
float3 Steel = lerp(float3(0.13, 0.135, 0.145), float3(0.075, 0.032, 0.014), Rust * (1.0 - 0.6 * Along));
Rough = lerp(lerp(0.2, 0.42, smoothstep(0.13, 0.24, Along)), lerp(0.32, 0.85, Rust), Iron);
Metal = Iron * (1.0 - Rust);
return lerp(Bone, Steel, Iron);
"""

#: THE FLOOR OF GRAVITY WELL: WET SLIME THAT RUNS TO THE HOLE, and not a stain (the coordinating session, 2026-12-30: flat violet with a hard edge was read as moss).
#: LONG NARROW STREAMS from the outside in, nearly black: sixteen that begin near the rim and twenty-six shorter ones that begin further in, each at its own place
#: round the well, as wide as its own lot says, winding its own way. THEY ARE WIDER AND CLOSER TOGETHER TOWARD THE HOLE, where they are one; in the outer half the
#: floor between them stays seen, and where a stream begins it thins out over a metre and a half, so the well has no edge. IT FLOWS: what lies on a stream, its
#: swells and its wet lights, comes inward at 150 cm a second at the hole's edge (22 of 100 of the way out, `HoleThatDrawsIn`) and in that share slower outside.
#: ITS LIGHTS NEED NO LAMP and it throws none back (`decal`): one flank of each stream shows the dungeon's sun, broken up by what flows.
#: THEY END AT THE HOLE'S RIM AND NO LINE CROSSES THE OPENING (the coordinating session, 2026-12-30: drawn over it, they met in one point and the deep hole was a flat
#: disc with a star on it). The rim is the hole's own jagged one: `THROAT` in `generate_void_forms.py` holds the same three numbers for a hole that slime pours
#: into, and `HoleThatDrawsIn` the hole's width, 44 of 100 of the well's and 150 to 320 cm. What goes over the rim and down the wall is the hole's (`HOLE_SKIN`).
STREAMS = HEAD + """
float Wide = max(Half.x, 1.0), X = Out / Wide, Turn = atan2(P.y, P.x);
// HOW LONG A DROP HERE STILL HAS TO THE MIDDLE, and the time that has passed: what is drawn by this comes inward as fast as the slime does.
float Runs = Out * Out / (2.0 * 150.0 * 0.22 * Wide) + Now;
float Lies = 0.0, Flank = 0.0;
[unroll] for (int Kind = 0; Kind < 2; ++Kind)
{
    float Count = Kind == 0 ? 16.0 : 26.0, Cell = Turn / 6.2831853 * Count + (A - 0.62) * 30.0 / max(Out, 30.0) * Count / 6.2831853;
    [unroll] for (int Next = -1; Next <= 1; ++Next)
    {
        float Which = floor(Cell) + Next, Wrapped = fmod(Which + 2.0 * Count, Count);
        float2 Lot = frac(sin(float2(Wrapped * 12.9 + Kind * 31.7, Wrapped * 39.3 + Kind * 7.1)) * 43758.5453);
        float Middle = Which + 0.5 + 0.3 * (Lot.x - 0.5) + 0.24 * sin(X * (5.0 + 4.0 * Lot.y) + Lot.x * 40.0) + 0.10 * sin(X * 17.0 + Lot.y * 20.0);
        float Begins = (Kind == 0 ? 0.86 + 0.14 * Lot.x : 0.50 + 0.45 * Lot.x) * Wide;
        float Half_ = Wide * (Kind == 0 ? 0.024 + 0.05 * (1.0 - X) * (1.0 - X) : 0.014 + 0.03 * (1.0 - X) * (1.0 - X)) * (0.65 + 0.8 * Lot.y)
                      * saturate((Begins - Out) / 150.0) * (0.8 + 0.3 * sin(Runs * 3.1 + Lot.x * 30.0));
        float Off = (Cell - Middle) / Count * 6.2831853 * Out, Is = Half_ > 0.3 ? smoothstep(Half_, 0.55 * Half_, abs(Off)) : 0.0;
        if (Is > Lies) { Lies = Is; Flank = clamp(Off / max(Half_, 0.3), -1.0, 1.0); }
    }
}
// IT COMES FROM THE RIM INWARD and is gone as the ground goes.
float Comes_ = smoothstep(Wide * (1.0 - Grow) - 30.0, Wide * (1.0 - Grow) + 30.0, Out + 60.0 * Grow);
// LONG ALONG ITS WAY AND NARROW ACROSS IT, as what a stream carries is.
float Ripple = Noise.SampleLevel(NoiseSampler, Outward * 6.0 + Runs * float2(0.15, 0.09), 0).r;
// A STREAM STANDS A LITTLE OVER THE FLOOR: each flank leans its own way, and what flows on it leans along its way.
N = normalize(float3(float2(-Outward.y, Outward.x) * Flank * 0.9 + Outward * (Ripple - 0.5) * 0.5, 1.0));
float ToSun = saturate(dot(reflect(-V, N), normalize(float3(0.612, -0.354, 0.707))));
float Round_ = atan2(Here.y, Here.x), Rim = clamp(0.22 * Wide, 75.0, 160.0) * (1.0 - 0.05 * sin(3.0 * Round_) - 0.03 * sin(7.0 * Round_));
Cover = Lies * Comes_ * smoothstep(0.0, 30.0, In) * saturate(Stays * 3.0) * 0.97 * smoothstep(1.02 * Rim, 1.06 * Rim, length(Here));
Rough = 0.12;
Glow = float3(0.72, 0.74, 0.86) * (0.30 * pow(ToSun, 60.0) * (0.3 + Ripple) + 0.045 * smoothstep(0.62, 0.80, Ripple) * (1.0 - abs(Flank))) + Violet * Violet * 0.004;
return float3(0.006, 0.005, 0.009) * (0.6 + 0.8 * Ripple);
"""


def vector(g, name: str, *value: float):
    return g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value))


def decal(name: str, words: str, **numbers: float) -> None:
    made = fx.create(f"M_FX_{name}", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    fx.set_and_check(made, "material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    fx.set_and_check(made, "tangent_space_normal", False)
    g = fx.Graph(made)
    # FROM THE GROUND'S OWN MIDDLE, WORKED OUT HERE: far from nought a place in the world is too large a number for the text's arithmetic.
    off = g.node(unreal.MaterialExpressionSubtract)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), off, "A")
    g.wire(vector(g, "Middle", 0.0, 0.0, 0.0, 0.0), off, "B")
    near = g.node(unreal.MaterialExpressionTruncateLWC)
    g.wire(off, near, "")
    half = vector(g, "Half", 200.0, 200.0, 200.0, 0.0)
    asked = {**times(g), "Here": flat(g, near), "Way": flat(g, vector(g, "Way", 1.0, 0.0, 0.0, 0.0)), "Half": flat(g, half), "Round": g.pair((half, "B"), (half, "A")),
             "At": g.over(flat(g, g.node(unreal.MaterialExpressionWorldPosition)), 100.0), "Comes": scalar(g, "Comes", 0.5), "Noise": picture(g, "T_FX_Noise"),
             "V": g.node(unreal.MaterialExpressionCameraVectorWS), "Hostile": scalar(g, "Hostile", 0.0), "Fire": fire(g)}
    asked["Violet"] = asked["Fire"]
    for key, value in numbers.items():
        asked[key] = scalar(g, key, value)
    look = code(g, words, asked, THREE, (("Cover", ONE), ("Glow", THREE), ("Rough", ONE), ("N", THREE)))
    for out, where in (("return", unreal.MaterialProperty.MP_BASE_COLOR), ("Cover", unreal.MaterialProperty.MP_OPACITY), ("Glow", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("Rough", unreal.MaterialProperty.MP_ROUGHNESS), ("N", unreal.MaterialProperty.MP_NORMAL)):
        g.out((look, out), where)
    # BLACK UNDER THE SUN TOO: with the usual share of thrown back light what is wet and dark was silver.
    # AND NONE AT ALL for what flows and for oil: they lie where the sun is thrown back at the camera, and were as light as the stone.
    if name == "FloorSlime":
        shines = g.node(unreal.MaterialExpressionLinearInterpolate, const_a=0.05, const_b=0.0)
        g.wire(asked["Flow"], shines, "Alpha")
    else:
        shines = g.number(0.0 if name in ("FloorIron", "FloorStreams") else 0.05)
    g.out(shines, unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def tooth_faces():
    """One tooth that stands on the floor and leans to its own +X, of Feeding Dark's making."""
    points, faces = [], []
    feeding_dark_shapes._tooth(points, faces, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), (1.0, 0.0, 0.0), TOOTH_CM, 1.15, (0.0, 0.0, 1.0, 1.0), 0.0)
    return faces


def tooth() -> None:
    made = fx.create("M_FX_FloorTooth", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "two_sided", True)
    g = fx.Graph(made)

    def own(index: int, value: float):
        return g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=index, const_default_value=value)

    place = g.node(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.INSTANCE)
    more = g.node(unreal.MaterialExpressionAppendVector)
    g.wire(g.pair(own(0, 0.3), own(1, 0.0)), more, "A")
    g.wire(g.pair(own(2, 0.1), own(3, 0.4)), more, "B")
    moves = code(g, BITES, {"P": place, "More": more, "Own": g.number(0.0), **times(g)}, THREE)
    g.out(forms.turned(g, moves, True), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    look = code(g, TOOTH, {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Chance": forms.carried(g, own(0, 0.3)), "Iron": scalar(g, "Iron", 0.0), "Noise": picture(g, "T_FX_Noise")},
                THREE, (("Rough", ONE), ("Metal", ONE)))
    g.out((look, "return"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out((look, "Rough"), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out((look, "Metal"), unreal.MaterialProperty.MP_METALLIC)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)
    forms.model("SM_FX_FloorTooth", tooth_faces(), made)


#: AS `CataclysmHurtingFloor.cpp` HOLDS THEM: how far the rows of teeth lie from each other, and the first from the point.
ROWS_CM, FIRST_ROW_CM = 130.0, 260.0

DECALS = {
    "FloorRift": (RIFT, {}),
    "FloorSlime": (SLIME, {"Film": 0.0, "Flow": 0.0, "Bubbles": 1.0}),
    "FloorFlesh": (FLESH, {"Rows": ROWS_CM, "FirstRow": FIRST_ROW_CM}),
    "FloorFrost": (FROST, {"Grave": 0.0}),
    "FloorIron": (IRON, {}),
    "FloorStreams": (STREAMS, {}),
}


def build() -> None:
    assert NEVER > 1.0e8  # what `times` tells a material that nobody has ended
    for name, (words, numbers) in DECALS.items():
        if fx.there(fx.MATERIALS, f"M_FX_{name}") is None:
            decal(name, words, **numbers)
    if fx.there(MESHES, "SM_FX_FloorTooth") is None or fx.there(fx.MATERIALS, "M_FX_FloorTooth") is None:
        tooth()
    unreal.log(f"Built the floor that hurts without fire: {', '.join(DECALS)} and one tooth.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the floor that hurts raised {type(error).__name__}: {error}")
        sys.exit(1)
