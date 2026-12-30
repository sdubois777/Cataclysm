"""Make what the Void's dungeons lay on the floor: a chasm and the field of its pull, a seal of the Hollow, the fog of the dark floor, the light that takes voidlings off.

    python tools/run_editor_python.py --allow-rendering tools/generate_void_dungeons.py

This runs inside the editor's interpreter, not the system Python. See `tools/run_editor_python.py`. IT BUILDS WHAT HAS NO FILE and leaves the rest: to
build one again, remove its file from `game/Content/Effects/Materials/` first. `CataclysmVoidFloorLooks.cpp` lays them; until a file is there the game
marks a chasm and a seal flat and draws a light as ground, so nothing is ever unmarked.

THE PROJECT OWNER, after playing, 2026-12-26: "you can't see the chasms?", "there's no atmosphere ... really thick, deeeep purple fog", "they're just
some super bright purple spot ... create an actual texture for it", "like impact spots on the ground with yellow in the cracks ... actual beams of
searing light". Six materials, and no model: the game makes the few flat shapes they are drawn on.

`M_FX_VoidChasm`      a hole in the floor: a torn edge inside the ring that falls, the floor's own stone broken through, a shaft whose walls are lost
                      in the dark, and far below a glimmer of the darkest violet that fades out to every side
`M_FX_VoidChasmPull`  as far as the chasm pulls: shadow and dust that run inward in long streaks, and thin threads of the hole's light among them
`M_FX_VoidSeal`       a slab of black worn stone let into the floor, with carved rings, channels and an eye; `Held` fills the lines with light from the
                      rim inward, a ring as each wave comes, and shuts the eye at the end
`M_FX_CleansingPool`  where the beam stands: seared pale stone and light that lies on the floor as far as it takes voidlings off
`M_FX_CleansingBeam`  the beam itself, on a column the game makes: a wide shaft that only adds light, and with `Core` 1 the searing line in it
`M_FX_VoidDarkFog`    the fog of the dark floor, on three sheets that go with the player: a thin veil as far as `Sight`, thick and deep purple beyond,
                      in billows that roll, with an uneven edge and wisps that reach into the clear ground

The four on the floor are decals of `generate_hurting_floor.decal`, so they begin with its `HEAD` and are told the same things.
"""
from __future__ import annotations

import pathlib
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import generate_effect_materials as fx  # noqa: E402 -- it lies beside this script
import void_dungeon_shapes as shapes  # noqa: E402
from generate_burning_floor import picture, scalar  # noqa: E402
from generate_ground_looks import ONE, THREE, code, fire  # noqa: E402
from generate_hurting_floor import HEAD, decal, noise, vector  # noqa: E402


def still(at: str, level: float = 1.0) -> str:
    """The noise at one sharpness, for a place read round a middle: where the bearing jumps the picture's own choice of sharpness drew a line."""
    return f"Noise.SampleLevel(NoiseSampler, {at}, {level}).r"


def array(name: str, values: tuple) -> str:
    return f"const float {name}[{len(values)}] = {{{', '.join(str(value) for value in values)}}};"


DEEPEST = shapes.SHAFT_STEPS * shapes.SHAFT_STEP_CM

#: `Open` lets it tear open as it comes. THE EDGE IS READ FROM THE BEARING ALONE, so the shaft's walls can be found with it; the chips are only at the top.
CHASM = HEAD + f"""
float Turn = atan2(P.y, P.x), Open = Grow * saturate(Stays * 3.0);
float Rim = (Half.x * {shapes.edge_words("Turn")} - abs(B - 0.62) * 36.0) * Open, Hole = smoothstep(-1.5, 1.5, Rim - Out);
// DOWN ALONG THE LINE OF SIGHT until a wall is met. Each step lies a little higher or lower by the noise, so that the walls are rock and not stairs.
float2 Lean = V.xy / max(V.z, 0.35), Leans = float2(dot(Lean, Way), dot(Lean, float2(-Way.y, Way.x)));
float Deep = {DEEPEST + 60.0}, Side = 0.0;
[unroll] for (int k = {shapes.SHAFT_STEPS}; k >= 1; --k)
{{
    float D = (k - 0.6 + 1.3 * (A - 0.62)) * {shapes.SHAFT_STEP_CM};
    float2 S = P - Leans * D;
    float T = atan2(S.y, S.x);
    if (length(S) > Half.x * {shapes.edge_words("T")} * Open * (1.0 - 0.0004 * D)) {{ Deep = D; Side = T; }}
}}
float Wall = step(Deep, {DEEPEST});
// THE FLOOR'S OWN STONE, BROKEN THROUGH: a paler band a hand deep under the edge. Under it wet black folds, each lower one darker.
float Folds = {still("float2(cos(Side), sin(Side)) * 0.9 + float2(Deep, -Deep) * 0.0035", 0.0)}, Cut = step(Deep, {1.5 * shapes.SHAFT_STEP_CM});
float3 Shaft = lerp(float3(0.020, 0.017, 0.030) * (0.35 + 1.3 * Folds) * exp(-Deep / 150.0), float3(0.060, 0.056, 0.058) * (0.5 + 0.9 * B), Cut * 0.8);
// FAR BELOW A GLIMMER, the darkest violet that is still seen, and the only light in the hole. IT IS WORKED OUT FROM TWO EVEN CIRCLES, the shaft's at its
// deepest and the hole's at the top, and asks no step of the wall: so it fades out to every side and has no edge, wherever the camera stands.
float Even = Half.x * {shapes.EDGE_MIDDLE} * Open;
float Far = smoothstep({shapes.GLIMMER_FROM_THE_WALL[0]}, {shapes.GLIMMER_FROM_THE_WALL[1]}, Even * {round(1.0 - 0.0004 * DEEPEST, 4)} - length(P - Leans * {DEEPEST})) * smoothstep({shapes.GLIMMER_FROM_THE_EDGE[0]}, {shapes.GLIMMER_FROM_THE_EDGE[1]}, Even - Out);
float Mist = {noise("(At - Lean * " + str(shapes.MIST_BELOW_M) + ") / 3.1 + float2(0.013, 0.021) * Now")};
Glow = Violet * Hole * Far * {shapes.GLIMMER} * (1.0 - {shapes.GLIMMER_DRIFTS} * smoothstep(0.85, 0.35, Mist));
// THE FLOOR ROUND IT HAS SAGGED: dark toward the edge, a pale line where the stone broke, and cracks that run out a step or two.
float Past = Out - Rim, Near = smoothstep({shapes.LIP_CM}, 0.0, Past) * (1.0 - Hole);
float Crack = (1.0 - smoothstep(0.006, 0.026, abs({noise("At / 1.1 + 0.3")} - 0.62))) * Near * smoothstep(0.45, 0.62, A);
float Broke = smoothstep(7.0, 1.5, Past) * (1.0 - Hole);
float Ends = smoothstep(Half.x + {shapes.LIP_CM - 4.0}, Half.x + {shapes.LIP_CM - 30.0}, Out);
Cover = max(Hole, max(max(0.55 * Near * Near, Crack), 0.8 * Broke) * Ends) * step(0.001, Open);
Rough = lerp(0.8, 0.95, Hole);
N = normalize(lerp(float3((-Outward * 0.55 + (float2(A, B) - 0.62) * 0.5) * Near, 1.0), float3(0.0, 0.0, 1.0), Hole));
float3 Lip = lerp(lerp(float3(0.012, 0.011, 0.016), float3(0.002, 0.002, 0.003), Crack), float3(0.085, 0.080, 0.082) * (0.6 + 0.7 * B), Broke);
return lerp(Lip, lerp(float3(0.0015, 0.001, 0.002), Shaft, Wall), Hole);
"""

#: READ ROUND THE HOLE A WHOLE NUMBER OF TIMES, so that there is no seam. What runs inward: the same picture is found nearer the hole as time passes.
PULL = HEAD + f"""
float Turn = atan2(P.y, P.x) / 6.2832;
// HOW STRONGLY IT IS SEEN: nothing where the pull ends, most at the hole's edge, nothing in the hole.
float Near = saturate((Half.x - Out) / max(Half.x - HoleCm, 1.0)) * step(HoleCm - 30.0, Out) * Grow * saturate(Stays * 3.0);
float Run = Now * 0.07;
float S1 = {still("float2(Turn * 9.0, Out / 1500.0 + Run)")}, S2 = {still("float2(Turn * 14.0 + 0.31, Out / 2300.0 + Run * 1.7 + 0.4)")};
float Streak = smoothstep(0.36, 0.62, S1 * S2);
// THIN THREADS of the hole's own light among them, with a beat that runs inward.
float S3 = {still("float2(Turn * 6.0 + 0.57, Out / 1900.0 + Run * 2.6)")};
float Thread = (1.0 - smoothstep(0.004, 0.018, abs(S3 - 0.62))) * smoothstep(0.5, 0.7, S2);
float Runs = 0.55 + 0.45 * sin(Out * 0.021 + Now * 3.4 + S1 * 9.0);
Cover = saturate(0.62 * Streak * pow(Near, 0.8) + 0.30 * Near * Near * Near + Thread * Near);
Glow = Violet * Thread * Near * Near * Runs * 0.75;
Rough = 0.85;
N = float3(0.0, 0.0, 1.0);
return float3(0.011, 0.009, 0.017) * (0.6 + 0.8 * B);
"""

#: `Held` runs from 0 to 1. A line at a share `r` of the radius is lit once `Held` has passed `1 - r / {shapes.SEAL_OUTER_RING}` (`shapes.filled_at`).
SEAL = HEAD + f"""
float Turn = atan2(P.y, P.x), Shut = step(1.0, Held), Shown = Grow * saturate(Stays * 3.0);
// THE SLAB: black stone let into the floor, its edge chipped, a dark joint round it.
float Edge = In + (B - 0.62) * 16.0 - 3.0, Stone = smoothstep(-1.0, 2.0, Edge);
// CARVED INTO IT: {shapes.SEAL_WAVES} rings, the channels that join them at uneven bearings, a ring of strokes of unequal length, and an eye.
{array("Ring", tuple(round(ring, 4) for ring in shapes.SEAL_RINGS))}
{array("Outer", shapes.SEAL_CHANNELS[0])}
{array("Inner", shapes.SEAL_CHANNELS[1])}
float Carved = 0.0;
[unroll] for (int k = 0; k < {shapes.SEAL_WAVES}; ++k) Carved = max(Carved, smoothstep(3.6, 1.8, abs(Out - Half.x * Ring[k])));
[unroll] for (int i = 0; i < {len(shapes.SEAL_CHANNELS[0])}; ++i)
{{
    float Off = Turn - Outer[i];
    Carved = max(Carved, smoothstep(2.6, 1.2, abs(sin(Off)) * Out) * step(0.0, cos(Off)) * step(Half.x * Ring[1], Out) * step(Out, Half.x * Ring[0]));
}}
[unroll] for (int j = 0; j < {len(shapes.SEAL_CHANNELS[1])}; ++j)
{{
    float Off = Turn - Inner[j];
    Carved = max(Carved, smoothstep(2.6, 1.2, abs(sin(Off)) * Out) * step(0.0, cos(Off)) * step(Half.x * Ring[2], Out) * step(Out, Half.x * Ring[1]));
}}
float Strokes = smoothstep(2.4, 1.0, abs(Out - Half.x * 0.75)) * step(0.15, sin(Turn * 5.0 + 0.7) * sin(Turn * 8.0 + 2.1) + 0.3 * sin(Turn * 13.0));
Carved = max(Carved, Strokes);
// THE EYE IS OPEN WHILE THE SEAL IS, a slit of the hole's light in it, AND SHUTS WITH IT: two lids that meet in one line.
float Wide = Half.x * {shapes.SEAL_EYE_WIDE}, Lid = max(Half.x * {shapes.SEAL_EYE_OPEN} * (1.0 - smoothstep({shapes.SEAL_EYE_SHUTS_FROM}, 1.0, Held)), 1.2);
float Bow = (Wide * Wide + Lid * Lid) / (2.0 * Lid), Lens = max(length(P - float2(0.0, Lid - Bow)), length(P - float2(0.0, Bow - Lid))) - Bow;
float InEye = step(Lens, 0.0), Lids = smoothstep(3.2, 1.6, abs(Lens)) * step(abs(P.x), Wide + 3.0);
float Pupil = InEye * smoothstep(7.0, 4.0, abs(P.x)) * (1.0 - Shut);
// THE LIGHT FILLS THE LINES FROM THE RIM INWARD as the seal is held, a bright front first. SHUT, every line is lit, pale and still.
float F = 1.0 - Out / (Half.x * {shapes.SEAL_OUTER_RING});
float Lit = smoothstep(F - 0.012, F + 0.012, Held) * step(0.0005, Held), Front = exp(-abs(Held - F) * 55.0) * step(0.0005, Held) * (1.0 - Shut);
float3 Light = lerp(Violet, float3(0.62, 0.55, 0.86), Shut);
Glow = (Light * (Carved * (Lit * lerp(1.5 * (0.8 + 0.2 * sin(Now * 2.3 + Out * 0.05)), 0.75, Shut) + Front * 3.0) + Lids * Shut * 0.75)
        + Violet * Pupil * 0.6 * (0.7 + 0.3 * sin(Now * 1.3))) * Stone * Shown;
// WORN WHERE IT WAS WALKED ON, with a few hair cracks. An unlit line is only darker than the stone.
float Hair = (1.0 - smoothstep(0.004, 0.016, abs({noise("At / 1.7 + 0.31")} - 0.62))) * smoothstep(0.55, 0.7, B);
float3 Slab = lerp(float3(0.011, 0.0105, 0.013), float3(0.030, 0.029, 0.033), 0.7 * smoothstep(0.45, 0.8, A)) * (0.6 + 0.8 * B);
Slab = lerp(Slab, float3(0.010, 0.006, 0.020), InEye);
Slab = lerp(Slab, float3(0.003, 0.003, 0.004), max(max(Carved, Lids), Hair));
Cover = smoothstep(-9.0, -6.5, Edge) * Shown;
Rough = lerp(0.95, lerp(0.5, 0.82, B), Stone);
N = normalize(float3((float2(A, B) - 0.62) * 0.35 * Stone, 1.0));
return lerp(float3(0.002, 0.002, 0.003), Slab, Stone);
"""

#: NOT CRACKS WITH YELLOW IN THEM: light that lies on the stone, brightest where the beam stands, and a thin broken line where it ends.
POOL = HEAD + f"""
float Turn = atan2(P.y, P.x) / 6.2832, Far = saturate(Out / Half.x), Shown = Grow * saturate(Stays * 3.0);
float Rays = smoothstep(0.50, 0.85, {still("float2(Turn * 5.0, 0.13 + Now * 0.016)")} + 0.25 * {still("float2(Turn * 11.0 + 0.4, 0.61 - Now * 0.023)")} - 0.15);
float Pool = pow(1.0 - Far, 1.7), Seared = smoothstep(0.42, 0.10, Far), Lies = smoothstep(0.0, 6.0, In);
// WHERE IT ENDS: strokes of unequal length along the true edge, which is as far as it takes voidlings off.
float Line = smoothstep(4.5, 1.5, abs(In - 7.0)) * step(0.52, {still("float2(Turn * 4.0 + 0.2, 0.37)")} + 0.12 * sin(Turn * 56.5487));
Cover = Lies * saturate(0.20 + 0.55 * Seared + 0.25 * Pool + Line) * Shown;
Glow = Fire * Lies * (1.1 * Pool * Pool + 0.16 * Rays * (1.0 - Far) + 0.03 + 0.9 * Line) * Shown;
Rough = lerp(0.8, 0.55, Seared);
N = float3(0.0, 0.0, 1.0);
return lerp(float3(0.10, 0.095, 0.085), float3(0.52, 0.47, 0.36), Seared) * (0.7 + 0.5 * B);
"""

#: ON THE SIDE OF A COLUMN: `UV.x` runs once round it and `UV.y` from the floor up. It only adds light, so it hides nobody.
BEAM = f"""
// FADED TO ITS OUTLINE, so that it is a body of light and not a pipe: thickest where the camera looks through its middle.
float Facing = dot(normalize(N.xy + 0.0001), normalize(V.xy + 0.0001)), Through = abs(Facing);
float Up = UV.y, Fades = smoothstep(1.0, 0.30, Up);
// LIGHT RUNS DOWN IT in long streaks at unequal distances: here drawn together and there apart, and each time the picture comes round it is read at
// another height, so that no two streaks are alike.
float Streaks = Noise.Sample(NoiseSampler, float2(UV.x * 7.0 + 0.24 * sin(UV.x * 12.5664 + 1.1), Up * 0.6 + UV.x + Now * 0.05)).r;
Streaks *= Streaks;
// DUST RISES IN ITS LOWEST THIRD, in the light only and not in the core: cells of which most are empty, each mote by its own numbers.
float Motes = 0.0;
[branch] if (Up < {shapes.MOTES_UP_TO} && Core < 0.5)
{{{shapes.mote_words()}    Motes *= smoothstep({shapes.MOTES_UP_TO}, 0.15, Up);
}}
// THE SHAFT IS WARM WHITE WITH A LITTLE GOLD, as bright as the light's own colour: thin over grey stone, that colour alone read as khaki.
float3 Warm = lerp(Fire, float3(1.0, 0.95, 0.84) * max(Fire.r, max(Fire.g, Fire.b)), 0.75);
float3 Shaft = Warm * (({round(shapes.BEAM_SHAFT_AT_MOST - 0.22, 3)} + 0.22 * Streaks) * pow(Through, 1.5) * Fades * smoothstep(0.0, 0.02, Up) + Motes * Through);
// THE CORE BEGINS OVER A CREATURE'S HEAD: whoever stands in the light is not hidden by it. IT FADES OUT OVER ITS OUTER THIRD: as bright in the
// middle as before and nothing at its outline. Falling evenly with `Through` it stayed over white to a twentieth from the outline and was a hard bar.
float Within = Through * Through * Through;
float3 Hot = lerp(Fire, float3(1.0, 1.0, 1.0), 0.55) * 1.5 * Within * smoothstep({shapes.BEAM_CORE_BEGINS}, {shapes.BEAM_CORE_WHOLE}, Up) * Fades * (0.85 + 0.15 * sin(Now * 7.0 + Up * 40.0));
return lerp(Shaft, Hot, Core);
"""

#: ON SHEETS THAT GO WITH THE PLAYER. `UV.y` says which sheet, 0 the lowest. `Near` is the place from where the fog was raised and `Here` the player's from
#: there, so the wisps stay where they are in the world while the sheets move. HOW FAR A PLACE IS AWAY IS MEASURED WHERE THE CAMERA'S LINE MEETS THE FLOOR:
#: that is where the feet of whoever is seen there stand.
FOG = f"""
float Sheet = UV.y, High = Near.z - Here.z;
float2 Rel = Near.xy - Here.xy, Floor = Rel - V.xy * (High / max(V.z, 0.3));
float Lowest = step(Sheet, 0.25);
// BILLOWS THAT ROLL: the picture at two sizes, turned two ways and drifting against each other, so that they fold into each other and do not slide by
// as one. NEARLY THE SAME ON ALL THREE SHEETS, each a step aside: a different picture on each had the three blur into one smooth curtain.
float2 Lies = Near.xy + Sheet * float2(110.0, -70.0);
float Large = Noise.Sample(NoiseSampler, mul(float2x2(0.8, 0.6, -0.6, 0.8), Lies / {shapes.NOISE_CLOUDS_ACROSS * shapes.FOG_BILLOWS_CM[0]}) + float2(0.012, 0.008) * Now).r;
float Small = Noise.Sample(NoiseSampler, mul(float2x2(0.28, 0.96, -0.96, 0.28), Lies / {shapes.NOISE_CLOUDS_ACROSS * shapes.FOG_BILLOWS_CM[1]}) - float2(0.021, 0.015) * Now).r;
float Billow = smoothstep(0.47, 0.77, 0.6 * Large + 0.4 * Small);
// AN UNEVEN EDGE THAT DRIFTS, read where the camera's line meets the floor, so the three sheets agree about it. Nearer only on the lowest sheet.
float2 Ground = Floor + Here.xy;
float Ragged = clamp((Noise.SampleLevel(NoiseSampler, mul(float2x2(0.6, 0.8, -0.8, 0.6), Ground / 1900.0) + float2(0.009, -0.006) * Now, 1.0).r - 0.62) * {round(shapes.FOG_EDGE_CM / 0.2, 1)}, -{shapes.FOG_EDGE_CM}, {shapes.FOG_EDGE_CM});
float Away = length(Floor) + min(Ragged, 0.0) + max(Ragged, 0.0) * Lowest;
// CLEAR AS FAR AS THE PLAYER SEES, the higher sheets further out than the lowest, AND THICK BEYOND.
float Wall = smoothstep(lerp(Clear, {shapes.FOG_HIGHEST_FROM}, Sheet) * Sight, lerp(1.0, {shapes.FOG_HIGHEST_WHOLE}, Sheet) * Sight, Away);
float Thick = lerp(lerp({shapes.FOG_COVERS[0]}, {shapes.FOG_COVERS[1]}, saturate(Sheet * 2.0)), {shapes.FOG_COVERS[2]}, saturate(Sheet * 2.0 - 1.0)) * Wall * (0.88 + 0.12 * Billow);
// A THIN VEIL OVER THE GROUND THAT IS SEEN, on the lowest sheet, which hides nothing.
float Mist = step(Sheet, 0.25) * lerp({shapes.FOG_VEIL_AT_LEAST}, {shapes.FOG_MIST_AT_MOST}, Billow);
// AND WISPS THAT REACH INTO IT FROM THE EDGE AND DRIFT, at a creature's knee: tongues of the fog and thin winding threads between them.
float Curl = Noise.SampleLevel(NoiseSampler, mul(float2x2(0.96, -0.28, 0.28, 0.96), Ground / 1300.0) + float2(-0.016, 0.011) * Now, 1.0).r;
float Tongue = max(smoothstep(0.70, 0.84, Curl), 0.7 * (1.0 - smoothstep(0.008, 0.03, abs(Curl - 0.56))));
float Wisps = Lowest * {shapes.FOG_WISPS_AT_MOST} * Tongue * smoothstep(Clear * Sight - {shapes.FOG_WISPS_REACH_CM}, Clear * Sight, length(Floor));
// NO HARD LINE where a sheet meets a wall, a pillar or a body.
Cover = max(Thick, max(Mist, Wisps)) * saturate((Behinds - Before) / 60.0);
// THE LIGHT SIDE OF A BILLOW IS MORE THAN TWICE ITS DARK SIDE, and a wisp is as light as a billow's light side.
return Fog * lerp({shapes.FOG_DARK}, {shapes.FOG_LIGHT}, max(Billow, Tongue * Lowest * (1.0 - Wall)));
"""

DECALS = {
    "VoidChasm": (CHASM, {}),
    "VoidChasmPull": (PULL, {"HoleCm": shapes.HOLE_CM}),
    "VoidSeal": (SEAL, {"Held": 0.0}),
    "CleansingPool": (POOL, {}),
}


def beam() -> None:
    made = fx.create("M_FX_CleansingBeam", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"blend_mode": unreal.BlendMode.BLEND_ADDITIVE, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "two_sided": True}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "V": g.node(unreal.MaterialExpressionCameraVectorWS),
             "Now": g.node(unreal.MaterialExpressionTime), "Noise": picture(g, "T_FX_Noise"), "Fire": fire(g), "Core": scalar(g, "Core", 0.0)}
    g.out(code(g, BEAM, asked, THREE), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def fog() -> None:
    made = fx.create("M_FX_VoidDarkFog", fx.MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for key, value in {"blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "two_sided": True}.items():
        fx.set_and_check(made, key, value)
    g = fx.Graph(made)
    # FROM WHERE THE FOG WAS RAISED, WORKED OUT HERE: far from nought a place in the world is too large a number for the text's arithmetic.
    off = g.node(unreal.MaterialExpressionSubtract)
    g.wire(g.node(unreal.MaterialExpressionWorldPosition), off, "A")
    g.wire(vector(g, "Middle", 0.0, 0.0, 0.0, 0.0), off, "B")
    near = g.node(unreal.MaterialExpressionTruncateLWC)
    g.wire(off, near, "")

    def three(source):
        only = g.node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
        g.wire(source, only, "")
        return only

    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Near": near, "Here": three(vector(g, "Here", 0.0, 0.0, 0.0, 0.0)), "V": g.node(unreal.MaterialExpressionCameraVectorWS),
             "Now": g.node(unreal.MaterialExpressionTime), "Noise": picture(g, "T_FX_Noise"), "Sight": scalar(g, "Sight", 1000.0), "Clear": scalar(g, "Clear", 0.6),
             "Fog": three(vector(g, "Fog", *shapes.FOG_COLOUR, 1.0)), "Behinds": g.node(unreal.MaterialExpressionSceneDepth), "Before": g.node(unreal.MaterialExpressionPixelDepth)}
    seen = code(g, FOG, asked, THREE, (("Cover", ONE),))
    g.out((seen, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((seen, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def build() -> None:
    made = []
    for name, (words, numbers) in DECALS.items():
        if fx.there(fx.MATERIALS, f"M_FX_{name}") is None:
            decal(name, words, **numbers)
            made.append(name)
    for name, make in (("CleansingBeam", beam), ("VoidDarkFog", fog)):
        if fx.there(fx.MATERIALS, f"M_FX_{name}") is None:
            make()
            made.append(name)
    unreal.log(f"Built what the Void's dungeons lay on the floor: {', '.join(made) or 'nothing, every file was there'}.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building what the Void's dungeons lay on the floor raised {type(error).__name__}: {error}")
        sys.exit(1)
