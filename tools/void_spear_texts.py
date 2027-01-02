"""What the materials of the Void's spear work out, as the shader words the editor is given (`tools/generate_void_spear.py`). Plain Python, so that a check can read them."""
from __future__ import annotations

# ---------------------------------------------------------------- Axis

#: THE FLESH CLIMBS IN HALF A SECOND, falls off in less, and stands on a wide foot. Three strands wind round the spear. ITS CORNERS STAND STILL and its tip runs along them, as with
#: every arm (`generate_void_forms.BEND`). As it falls it sinks and its foot runs out. `Shape` is its height and how wide its foot is.
COLUMN = """
float h = UV.y, Falls = 1 - smoothstep(0.0, ClosingSeconds, Left);
float Front = max((1 - pow(1 - saturate(t / 0.5), 2.2)) * (1 - 0.92 * Falls), 0.001);
float3 At[3];
float Lobes = 0;
[loop] for (int i = 0; i < 3; ++i)
{
    float s = h + (i == 2 ? 0.012 : 0), T = UV.x * 6.2831853 + (i == 1 ? 0.06 : 0), Near = s / Front;
    float Turn = T + s * 3.4 + 0.5 * sin(s * 5 + Seed * 9) + Now * 0.22;
    float Lobe = 0.72 + 0.20 * cos(3 * Turn) + 0.11 * cos(5 * Turn + 1.7 + 4 * s);
    // NO POST: thick at its foot, narrow over that, and swollen where its largest eyes are.
    float Fat = 0.44 + 0.70 * exp(-7.5 * s) + 0.13 * exp(-pow((s - 0.79) / 0.13, 2)) + 0.07 * sin(s * 17 + Now * 1.1);
    Fat *= sqrt(saturate((1 - Near) / 0.10)) * (1 + 0.9 * Falls * exp(-4 * s)) * (1 - 0.35 * Falls);
    float R = max(0.5 * Shape.y * Lobe * Fat, Near < 1 ? 0.5 : 0);
    float2 Sways = float2(sin(Now * 1.3 + s * 3), cos(Now * 1.05 + s * 2.4)) * 7 * s * s;
    At[i] = float3(R * cos(T) + Sways.x, R * sin(T) + Sways.y, min(s, Front) * Shape.x);
    if (i == 0) Lobes = Lobe;
}
Bent = normalize(cross(At[1] - At[0], At[2] - At[0]) + N * 0.0001);
On = float2(UV.x * 3, h * Shape.x / 74);
Told = float4(See, t, 0, saturate(1.15 - Lobes));
return At[0] - P;
"""

#: THE FLOOR TURNS, a third of a turn in six seconds. Only its light and dark turn with it, and what lies on it: the picture of the floor is never read from further than
#: `SHIFT_CM` away (the coordinating session, 2027-01-01: at most 12 cm, or the eye swims), and never from a place where somebody stands.
SHIFT_CM = 12.0
TURNS_A_SECOND = 0.36
#: SEVEN FOLDS OF LIGHT AND SHADE ALONE, no two as wide, as high, as curved or as far apart as others; none begins or ends where another does. Equal ones in violet read as
#: a flower on the greatsword's floor (2027-01-01), and four were too few to be seen turning wherever the eye rests.
FOLDS = """
const float Base[7] = {0.20, 0.92, 2.05, 2.78, 3.96, 4.62, 5.55}, Wide[7] = {0.135, 0.070, 0.160, 0.085, 0.115, 0.062, 0.100}, Tall[7] = {1.0, 0.56, 0.90, 0.68, 0.82, 0.50, 0.74};
const float Curl[7] = {1.50, 1.05, 1.80, 1.25, 1.65, 0.90, 1.40}, Starts[7] = {0.06, 0.34, 0.10, 0.26, 0.16, 0.45, 0.21}, Ends[7] = {0.95, 0.72, 0.90, 0.80, 0.97, 0.86, 0.67};
"""
SPIN = f"float Spin = {TURNS_A_SECOND} * (T - 0.35 * (1 - exp(-T / 0.35)));\n"
#: At its corners only how far the floor's picture is shifted there: across each fold, toward its ridge.
TURNS = FOLDS + """
float T = max(t, 0), Round = UV.x * 6.2831853, Out = UV.y;
""" + SPIN + f"""
float Rim = 0.5 * Shape.y * (0.95 + 0.03 * sin(Round * 3 + 0.9) + 0.02 * sin(Round * 7 + 2.3)) * (1 - pow(1 - saturate(T / 0.4), 3));
float Pull = 0;
[loop] for (int i = 0; i < 7; ++i)
{{
    float D = Round - Base[i] - Curl[i] * (1 - Out) - Spin;
    D -= 6.2831853 * round(D / 6.2831853);
    float Off = D * Out / Wide[i];
    Pull += Tall[i] * Off * exp(-Off * Off) * smoothstep(Starts[i], Starts[i] + 0.16, Out) * smoothstep(Ends[i], Ends[i] - 0.25, Out);
}}
float2 Along = float2(-sin(Round), cos(Round));
Bent = float3(Along * clamp(Pull * 2.3, -1, 1) * {SHIFT_CM} * smoothstep(0.0, 0.3, Left), 0);
On = float2(Round, Out);
Told = float4(1.5, t, Out, Rim);
return float3(cos(Round) * Out * Rim, sin(Round) * Out * Rim, 1.5) - P;
"""
#: ONE SIDE OF A FOLD IS LIT AND THE OTHER IN SHADE, as the same light falls on all of them while they turn: that is what the eye sees turning. With them go crumbs of the
#: floor and thin slime, each at its own place. NEVER MORE THAN 0.3 OF THE LIGHT TAKEN over the whole of it once it lies: what stands on it must be seen, and the red marks are
#: drawn after it. The slime is thin and lies in short pieces: nothing of it goes all the way round.
TURNS_SKIN = FOLDS + """
float T = max(Told.y, 0), Out = Told.z, Rim = max(Told.w, 1), Round = On.x;
""" + SPIN + """
float2 Along = float2(-sin(Round), cos(Round));
const float2 Sun = float2(-0.45, 0.89);
float Leans = 0, Between = 0, Ridge = 0;
[loop] for (int i = 0; i < 7; ++i)
{
    float D = Round - Base[i] - Curl[i] * (1 - Out) - Spin - 0.10 * sin(Out * 9 + Base[i] * 3);
    D -= 6.2831853 * round(D / 6.2831853);
    float Off = D * Out / Wide[i], Here = exp(-Off * Off) * smoothstep(Starts[i], Starts[i] + 0.16, Out) * smoothstep(Ends[i], Ends[i] - 0.25, Out);
    Leans += Tall[i] * 2.3 * Off * Here * dot(Along, Sun);
    // ITS RIDGE CATCHES A LITTLE and its feet are dark, whichever way it lies by then: a fold that runs toward the light has no side in shade.
    Ridge = max(Ridge, Tall[i] * Here * Here);
    Between = max(Between, Tall[i] * exp(-pow(Off - 1.5, 2) * 2.2) * smoothstep(Starts[i], Starts[i] + 0.16, Out) * smoothstep(Ends[i], Ends[i] - 0.3, Out));
}
float Mine = Round - Spin, Turns = Mine / 6.2831853;
// WHOLE NUMBERS ROUND, so that it closes where the first corner meets the last.
float2 Strand = float2(Turns * 2 + 0.5 * Out, Out * Rim / 210 + Turns * 3), Broad = float2(Turns * 1, Out * Rim / 900 + Turns);
float Ropes = Noise.SampleGrad(NoiseSampler, Strand, DDX(Strand), DDY(Strand)).r, Where_ = Noise.SampleGrad(NoiseSampler, Broad + 0.37, DDX(Broad), DDY(Broad)).r;
float Slime = smoothstep(0.035, 0.012, abs(Ropes - 0.52)) * smoothstep(0.48, 0.66, Where_);
// CRUMBS: one in every other field, each of another size and at another place in it. A field is two thirds of a meter.
float Row = Out * Rim / 66, Ring = floor(Row), Many = max(round(6.2831853 * (Ring + 0.5)), 1), Field = frac(Turns + 8) * Many;
float2 Cell = float2(floor(Field), Ring), In = float2(frac(Field), frac(Row)) - 0.5;
float3 Lot = frac(sin(float3(dot(Cell, float2(12.9898, 78.233)), dot(Cell, float2(39.346, 11.135)), dot(Cell, float2(73.156, 52.235)))) * 43758.5453);
float2 From = (In - (Lot.xy - 0.5) * 0.7) * 66;
float Big = lerp(3.5, 9.0, Lot.z * Lot.z), Lies = length(From * float2(1, 1.3)) - Big * (1 + 0.25 * sin(atan2(From.y, From.x) * 3 + Lot.x * 9));
float Crumb = Lot.z * 7 - floor(Lot.z * 7) < 0.5 ? smoothstep(1.2, -0.6, Lies) : 0;
float Lit = saturate(0.5 + 0.5 * dot(From / Big, float2(dot(float2(-sin(Round), cos(Round)), Sun), dot(float2(cos(Round), sin(Round)), Sun))));
float Dark = 0.06 * smoothstep(1.0, 0.6, Out) + 0.22 * Between + 0.30 * saturate(-Leans) + 0.10 * smoothstep(0.22, 0.05, Out);
Dark = min(Dark, 0.30);
float Fades = smoothstep(1.0, 0.88, Out) * smoothstep(0.0, 0.25, T) * Stays;
Clear = Is * Fades;
float3 Seen = Floor * (1 - Dark) * (1 + 0.45 * saturate(Leans) + 0.18 * Ridge);
Seen = lerp(Seen, Floor * lerp(0.35, 1.25, Lit), Crumb * 0.9);
return lerp(Seen, float3(0.006, 0.005, 0.009) + Floor * 0.15, Slime * 0.75);
"""
#: How much of it is still there as it ends: all of it, then none.
TURNS_STAYS = """
float Left = min(When.y > 0 ? When.y - (Now - BornAt - When.x) : 1e9, ClosesAt + 0.45 - Now);
return smoothstep(0.0, 0.3, Left);
"""

# ---------------------------------------------------------------- Long Dark

#: THE DARK IS PAINTED ON THE FLOOR ITSELF, so it lies on stairs and at the bottom of a trench, and no upright face of a wall takes it. NOTHING OF IT NEARER THAN 5 METERS, by the
#: rule's own distance; its edge is uneven and goes only outward; all of it from 6.5 on, and AT MOST 0.45 OF THE LIGHT TAKEN. `World` is the place in the world: its cloudy
#: pattern stays on the floor while the user runs. WHERE A PIXEL IS WIDER THAN 25 CM, which is the edge of a thing, the way it faces cannot be told and it counts as floor.
DARK_FROM, DARK_FULL, DARK_MOST, SCRATCH_CM = 500.0, 650.0, 0.45, 152.0
LONG_DARK = f"""
float t = Now - BornAt, Goes = 1 - saturate((Now - ClosesAt) / 0.4), Out = length(At.xy);
float2 World = At.xy + Middle.xy;
float Broad = Noise.SampleLevel(NoiseSampler, World / 900, 1).r, Fine = Noise.SampleLevel(NoiseSampler, World / 230 + 0.3, 1).r;
float Ragged = saturate(0.7 * Broad + 0.5 * Fine - 0.1);
float In = smoothstep(0, 1, (Out - {DARK_FROM} - 75 * Ragged) / 75);
// IT SPREADS FROM THERE OUTWARD in half a second, and thins out again before the picture's edge would be seen.
In *= saturate((t * 5200 + 560 - Out) / 420) * smoothstep(0.0, 0.15, t) * smoothstep(3000, 2300, Out);
float3 Dx = DDX(At), Dy = DDY(At);
float Up = max(dot(Dx, Dx), dot(Dy, Dy)) > 625 ? 1 : smoothstep(0.45, 0.75, abs(normalize(cross(Dx, Dy) + float3(0, 0, 0.000001)).z));
float Cloud = 0.74 + 0.26 * smoothstep(0.25, 0.75, Noise.SampleLevel(NoiseSampler, World / 520 + Now * float2(0.011, 0.007), 1).r);
Cover = {DARK_MOST} * In * Cloud * Up * Goes;
Rough = 0.62;
// THE POINT DRAWS ITS CIRCLE, once round to the left, and it is gone before it is a whole one: a broken, dark scratch, {SCRATCH_CM:.0f} cm from the foot the body turns on.
float2 Off = World - DrawnAt.xy;
float Turned = (DrawnAt.z - atan2(Off.y, Off.x)) / 6.2831853, Since = t / {{DRAWS}} - (Turned - floor(Turned));
float Line = smoothstep(8.0, 3.0, abs(length(Off) - {SCRATCH_CM} - 7 * (Fine - 0.5)) + 2.2 * Fine);
float Old = Since * {{DRAWS}}, Torn = smoothstep(0.36, 0.5, Noise.SampleLevel(NoiseSampler, World / 75, 0).r);
Cover = max(Cover, 0.8 * Line * Torn * step(0, Since) * smoothstep(0.42, 0.18, Old) * smoothstep(0.8, 0.6, t) * Up);
return float3(0.0045, 0.0030, 0.0085);
"""
#: As long as the clip draws it (`own_movements_void_spear.SCRATCH_TO`).
LONG_DARK = LONG_DARK.replace("{DRAWS}", "0.5")

#: WHO STANDS OUT THERE: a hull 1.8 cm wider than the body, in the world, so as thick on an imp as on a giant. Where the body is close behind a pixel of it nothing is drawn;
#: where it is not, that pixel is beside the body, and is the outline. THE WAY TO THE CAMERA IS WORKED OUT HERE, as `generate_void_dagger.TO_CAMERA` has it: the engine's
#: own node for it is there for pixels alone. FAINT: half of it is see-through. `Fills` makes the whole body violet: the copy that shrinks to a point.
FAR_MOVES = """
float3 V = -FromCamera / max(length(FromCamera), 1.0);
return N * 1.8 * smoothstep(0.0, 0.25, Now - BornAt) + V * 0.4;
"""
FAR_SKIN = """
float Beside = smoothstep(5.0, 13.0, Behind) * smoothstep(0.0, 0.25, Now - BornAt);
float Breathes = 0.86 + 0.14 * sin(Now * 2.1 + Where.z / 34);
Cover = lerp(0.55 * Beside * Breathes, 1, Fills);
Glow = Violet * lerp(0.42, 1.5 + 1.0 * Fills * Fills, Fills);
return float3(0, 0, 0);
"""
