"""The ground, the lava, the iron roads and the broken rock of Demonic's lava islands, all our own. Runs inside the editor:

    python tools/models/lava_pictures.py <folder>
    blender --background --factory-startup --python tools/models/lava_road.py -- <folder>
    blender --background --factory-startup --python tools/models/lava_things.py -- <folder>
    python tools/run_editor_python.py --allow-rendering tools/generate_lava_islands.py

`CATACLYSM_LAVA_ISLANDS` names the folder that the first two filled. Everything is made again from scratch into `/Game/Models/LavaIslands`, which the
packaged game takes in; `ACataclysmIslandGround` wears it. Broken faces wear the pictures of the dungeons' plain stone (`generate_dungeon_stone.py`).
`CATACLYSM_LAVA_ONLY=loose` makes the materials and the two loose groups of blocks.
`CATACLYSM_LAVA_ONLY=materials` makes the materials alone, from the pictures already in the game; with the folder named, the lava's pictures too.
`CATACLYSM_LAVA_ONLY=ground` makes the ground's pictures, all materials and the heaps of broken lava.

ON GROUND ONE CAN WALK ON nothing glows but the bottom of a long crack within 2.5 m of the lava. The lava glows where it is open, and the broken rock close to it,
and the coals inside the furnace's mouth.
"""
from __future__ import annotations

import os
import pathlib
import re
import sys

import unreal

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import generate_effect_materials as fx  # noqa: E402
from generate_ground_looks import ONE, THREE, code, replace  # noqa: E402

HERE = "/Game/Models/LavaIslands"
PLAIN = "/Game/Models/Dungeon/T_Dungeon_Plain_"
KINDS = ("colour", "normal", "rough_shade_height")
#: What is made in three pictures, and how many centimetres of the world each covers (`lava_pictures.LONG`).
SURFACES = {"rock": 1600.0, "ash": 500.0, "crust": 1000.0, "iron": 500.0, "wood": 200.0}
DRIFT_CM, FIELDS_CM = 1600.0, 6400.0
GROUND_NEW = ("broken", "broken_normal", "clinker", "clinker_normal", "pitted", "pitted_normal", "dust", "cracks")
#: `FCataclysmIslandTerrain::MostSpeedCm`: what the brightest point of the picture of the flow means, in centimetres a second.
FASTEST = 80.0
MODELS = tuple(f"{kind}_{k}" for kind, many in (("plates", 4), ("slabs", 3), ("slabs_end", 3), ("slabs_edge", 3), ("cobble", 3), ("cobble_side", 3), ("cobble_end", 2), ("cobble_stray", 3), ("rail", 2), ("block", 6)) for k in range(1, many + 1)) + ("rail_end", "rail_torn")
#: The large things, as `lava_things.THINGS` names them. Each has a slot for every look it is made of, named `lava_<look>`.
THINGS = ("furnace", "cage_1", "cage_2", "cage_3", "cage_low", "anvil", "spikes_1", "spikes_2", "horn_1", "horn_2", "house_1", "house_2", "house_low", "well", "cart", "tree_1", "tree_2",
          "crag_1", "crag_2", "crag_3", *(f"heap_{k}" for k in range(1, 10)), "statue")
#: What each look wears. The three stones are the broken rock's material, each with a brightness of its own and without a glow. THE SECOND
#: NUMBER lifts its upright faces, which no sun reaches: what stands in shade is to be seen, at 45 of 255 or more.
LOOKS = {"iron": "M_Lava_Iron", "wood": "M_Lava_Wood", "fire": "M_Lava_Coal", "stone": "MI_Lava_Stone", "wall": "MI_Lava_Wall", "rock": "MI_Lava_Rock", "clinker": "M_Lava_Rubble", "statue": "MI_Lava_Statue"}
STONES = {"MI_Lava_Stone": (0.11, 2.6), "MI_Lava_Wall": (0.30, 1.6), "MI_Lava_Rock": (0.11, 1.0)}
#: The columns of basalt stand in the sun with their upright sides, so they get less of the painted light.
DARKER = {"MI_Lava_Rock": 0.25}
#: The fallen statue lies in the lava: the crags' stone, and its foot is lit from below as the rocks beside it. The lava's crust is at 22 of 255.
IN_THE_LAVA = {"MI_Lava_Statue": (0.31, 2.0)}
WOOD_BRIGHT = 0.35
#: ON THE GROUND the sun gives about 72 of 255, as in the halls, so that enemies stand out.
GROUND_BRIGHT, IRON_BRIGHT, CRUST_BRIGHT = 1.0, 0.29, 0.21
#: How much light each part of the ground gives back. The sun is warm, so all of it is a little blue. Measured in the game against the photographs: rock 62 to 80 of
#: 255, ash 82 to 100, broken lava 30 to 45.
GROUND_PARTS = {"HAZE": "float3(0.042, 0.037, 0.033)", "ROCK": "0.0275", "ASH": "0.0600", "BANK": "0.0120", "CLINKER": "0.0480", "COOL": "float3(0.97, 0.975, 1.29)", "GREY": "float3(0.97, 1.0, 1.09)", "DARK": "float3(1.04, 0.98, 1.03)", "RED": "float3(1.22, 0.93, 0.86)",
                #: How much ash lies: a third of the walked ground. And which of a picture's smaller copies stands for 40 cm of ground.
                "LEVEL": "-0.09", "SOFT": "5.5"}
#: WARMER THAN THEIR PICTURES: under the dungeon's light, which other places share, ash and iron came out at 1.19 red to blue. The approved picture has 1.27 and
#: 1.26, the rock already had 1.33. About as bright as before.
WARM = "float3(1.09, 0.985, 0.89)"
#: How much of what lies behind it the smoke hides where it is thickest. ITS OWN GREY IS LIGHTER THAN THE LAVA'S CRUST, which is at 22 of 255: smoke as dark as
#: the crust could not be seen in the first pictures.
SMOKE_MOST = 0.60
#: The sky's light on upright faces of what stands on walked ground, painted in the material. Without it they were at 6 to 12 of 255 in the sun's shade.
FILL = 0.45
#: Where the picture of the flow lies in the world, until the game says it.
RUNS = {"FromX": 0.0, "FromY": 0.0, "SpanX": 10000.0, "SpanY": 10000.0, "FloorAt": 0.0}
#: How bright the open lava is. ABOVE 1 the engine's bloom spreads it, and orange turns to yellow.
FIRE = 0.8

#: COOLED LAVA UNDER ASH, after photographs of real ground (the owner, 2026-12-25: "volcanic rock and magma and ash covered"). Two rocks, each in fields of 10 to 25 m:
#: sheets folded like rope (`ropes`) and broken slabs (`slabs`); the higher one wins, so no line parts them. Level light grey ASH fills the low places first. Along the
#: lava lies newer lava, darker. WHERE NOBODY WALKS the ground is broken lava (`clinker`), nearly black, under models of the same stone. `Lands` is the game's picture of
#: how far each place is from the lava (red, 1 is 10 m) and from walked ground (green), and of where more ash lies (blue: round the old road). A GLOW ONLY at the bottom of the long cracks within 2.5 m of the lava, and
#: between the broken blocks beside it: red on the floor is the game's own warning.
GROUND = """
float2 At = Where.xy, There = (At - float2(FromX, FromY)) / float2(SpanX, SpanY);
float3 Land = Lands.SampleLevel(LandsSampler, There, 0).rgb;
// FROM WALKED GROUND it is counted from half a metre inside.
float2 Away = Land.rg * 1000 - float2(0, 50);
float Above = Where.z - LavaAt;
float3 Dust = Dusts.Sample(DustsSampler, At / 800).rgb, Long = Cracks.Sample(CracksSampler, At / 4800).rgb;
float Field = Fields.Sample(FieldsSampler, At / 6400).g, Middle = Noise.Sample(NoiseSampler, At / 420).r;
float Steep = saturate((0.97 - N.z) * 7);

// WHICH ROCK stands in the cracks' picture, because the cracks follow the edges of the one that lies there.
float2 Place = At / 1600;
float3 Told = Ropes.Sample(RopesSampler, Place).rgb, Slab = Broken.Sample(RopesSampler, Place).rgb;
float Take = smoothstep(-0.05, 0.05, (Long.b - 0.5) * 1.6 + 0.5 * (Slab.r - Told.r));
Told = lerp(Told, Slab, Take);
float High = Told.r, Smooth = lerp(Ropes.SampleLevel(RopesSampler, Place, SOFT).r, Broken.SampleLevel(RopesSampler, Place, SOFT).r, Take);
float2 Tilt = lerp(RopesFacing.Sample(RopesFacingSampler, Place).rg, BrokenFacing.Sample(RopesFacingSampler, Place).rg, Take) * 2 - 1;
float2 Swell = lerp(RopesFacing.SampleLevel(RopesFacingSampler, Place, SOFT).rg, BrokenFacing.SampleLevel(RopesFacingSampler, Place, SOFT).rg, Take) * 2 - 1;

// ASH IS POWDER THAT HAS SETTLED: where little lies it fills the grooves between the ropes, then only the highest edges look out, then nothing. It has no edge.
// An open joint stays black until much ash lies there.
float Level = LEVEL + 0.40 * (Field - 0.45) + 0.42 * (Noise.Sample(NoiseSampler, At / 1900 + float2(0, 0.2)).r - 0.62) + 0.10 * (Middle - 0.62) + 0.03 * (Dust.r - 0.5) + 0.45 * Land.b - 0.5 * Steep;
float Whole = Level - 0.45 * (Smooth - 0.42);
float Ash = smoothstep(-0.09, 0.09, Whole - High + Smooth) * (1 - smoothstep(0.13, 0.04, High) * smoothstep(0.12, -0.02, Level));
float Closed = smoothstep(0.12, 0.26, Whole);
float Fade = (0.62 + 0.60 * Noise.Sample(NoiseSampler, At / 1100 + float2(0, 0.6)).r) * (0.86 + 0.22 * Noise.Sample(NoiseSampler, At / 330).r);
float Stone = ROCK * (0.62 + 0.76 * Told.g) * Told.b;
float Seen = lerp(Stone, ASH * Fade * (0.70 + 0.60 * Dust.r) * lerp(0.55 + 0.45 * Told.b, 1, Closed), Ash);
Tilt = Tilt * (1 - Ash) + (0.75 * Swell + 0.75 * (Dust.gb - 0.5)) * Ash;

// THE LONG CRACKS follow the edges of slabs and sheets. ASH CLOSES THEM: a shallow groove goes on. Their far wall is seen, a little lighter than their bottom.
float Wander = 2.2 * (Noise.Sample(NoiseSampler, At / 130).r - 0.62) + 1.4 * (Noise.Sample(NoiseSampler, At / 40).r - 0.62);
float Edge = (Long.r - 0.5) * 60 + Wander, Ahead = (Cracks.Sample(CracksSampler, (At + float2(5, 0)) / 4800).r - 0.5) * 60 + Wander;
float Bare = 1 - smoothstep(0.15, 0.60, Ash + Closed);
float Crack = smoothstep(0.8, -0.8, Edge + 6 * (1 - Bare)) * Bare, Wall = Crack * smoothstep(-1.2, 1.2, Ahead);
Seen *= (1 - 0.40 * exp(-max(Edge, 0) / 3) * Bare) * (1 - 0.16 * smoothstep(9, -2, Edge) * (1 - Bare));
Seen = lerp(Seen, lerp(0.0008, 0.30 * Stone, Wall), Crack);
float Hot = Crack * (1 - Wall) * smoothstep(-1.0, -3.5, Edge) * smoothstep(250, 120, Away.x) * smoothstep(0.45, 0.8, Long.g);

// NEWER LAVA along every bank, folded like rope. ITS EDGE IS UNEVEN: tongues reach up over the ground in some places, and in others there is none.
float3 Bank = Slabs.Sample(SlabsSampler, At / 1100).rgb;
float Tongue = 30 + 100 * (0.6 * Noise.Sample(NoiseSampler, At / 1500).r + 0.4 * Middle - 0.62), Shore = smoothstep(400, 200, Away.x);
Tongue = min(Tongue, 62) - Above + 30 * (min(Bank.r, 0.75) - 0.52);
float New = smoothstep(-1.5, 2.5, Tongue) * Shore;
Seen = lerp(Seen * (1 - 0.55 * smoothstep(-9, -1, Tongue) * Shore), BANK * (0.45 + 1.1 * Bank.g) * Bank.b, New);
Tilt = lerp(Tilt, 0.9 * (Facing.Sample(FacingSampler, At / 1100).rg * 2 - 1), New);

// BROKEN LAVA where nobody walks. It runs out in single lumps, at an uneven distance from the walked ground, whose own edge has corners.
float3 Block = Rubble.Sample(RubbleSampler, At / 800).rgb;
// IT TELLS THE PLAYER WHERE THEY ARE STOPPED, so it lies within half a metre of that line, and a narrow strip before the lava is broken rock altogether.
float Outside = Away.y + 24 - 66 * saturate(2.2 * (Noise.Sample(NoiseSampler, At / 480).r - 0.38)) - 30 * (Noise.Sample(NoiseSampler, At / 130).r - 0.62);
float Wild = smoothstep(0, 0.10, Block.r - 0.70 + Outside / 45) * smoothstep(20, 65, Away.x + 25 * (Block.r - 0.5));
float Rust = smoothstep(0.80, 0.86, Block.g) * Wild;
Seen = lerp(Seen, CLINKER * (0.25 + 1.3 * min(Block.g, 0.65)) * Block.b, Wild);
Tilt = lerp(Tilt, RubbleFacing.Sample(RubbleFacingSampler, At / 800).rg * 2 - 1, Wild);
Tilt /= max(1, length(Tilt) / 0.95);

Skin = normalize(float3(N.xy / max(N.z, 0.2) + Tilt / sqrt(saturate(1 - dot(Tilt, Tilt)) + 0.01), 1));
Ash *= 1 - max(New, Wild);
Rough = lerp(0.66, 0.95, Ash);
Open = 0.5 + 0.5 * lerp(lerp(lerp(Told.b, 1, Ash), Bank.b, New), Block.b, Wild);
Shine = 0.12 * (1 - Ash) * (1 - Crack) * (1 - 0.6 * Wild);
Glow = float3(0.30, 0.014, 0.003) * Hot * (1 - max(New, Wild));
Glow += float3(0.075, 0.0035, 0.0007) * Wild * smoothstep(0.20, 0.02, Block.b) * smoothstep(220, 110, Away.x) * smoothstep(0.55, 0.80, Middle) * smoothstep(120, 260, Away.y);
Glow *= Fire;
// HAZE where nobody walks: what is far from walked ground loses up to a third of its contrast.
float Hazy = 0.33 * Haze * smoothstep(350, 950, Away.y);
Glow += HAZE * Hazy;
return (1 - Hazy) * Seen * Bright * lerp(lerp(lerp(COOL, GREY, Ash), DARK, Wild), RED, Rust) * (0.22 + 0.78 * smoothstep(0, 24, Above));
"""

#: THE LAVA LIES IN DIPS AND RUNS LIKE WATER. `Runs` is a picture of the whole floor that the game makes with its land (`FCataclysmIslandTerrain`): which way
#: the lava runs there, and how high the ground under it is. STONE FIRST: a grey skin covers it (`skin` in `tools/models/lava_pictures.py`, which holds its
#: thickness and its shadows too), and the glow lies in a few cracks. Two layers of it are each carried along the flow for six seconds;
#: a layer melts from its cracks before it begins again, while the other is whole, and not everywhere at the same time.
#: TWO LOOKS, BOTH AFTER REAL LAVA (the owner, 2026-12-25). Pools and lakes: dark grey skin with long zigzag cracks, yellow inside, red at their sides. The middle
#: of a river: one wet red stream with long fine streaks, and torn grey pieces of skin that drift on it. The fourth part of `Runs` says how near a river's middle a
#: place is. THE STREAM FOLLOWS THE RIVER: it is laid in tiles of 1.6 m, each turned to the way the river runs at the tile's middle, and the four next ones are blended.
#: One way of 24, or two tiles whose rivers run a hair differently would not fit each other. It runs on for ever and never begins again.
#: THE SKIN HARDLY MOVES: one round takes a minute, at most 3 cm a second, and each round begins at another place of the picture, so nothing repeats. At a bank
#: and beside a stream it stands still, as real skin sticks to the bank.
LAVA = """
float2 Told = float2(FromX, FromY), Span = float2(SpanX, SpanY);
float4 Here = Runs.Sample(RunsSampler, (Where.xy - Told) / Span);
float2 Run = (Here.rg * 255 - 127.5) / 127.5 * FASTEST;
float Depth = LavaAt - (FloorAt + Here.b * 255 - 200), River = Here.a;
float Wide = Noise.Sample(NoiseSampler, Where.xy / 5200 + float2(Time * 0.0010, 0)).r, Lumps = Noise.Sample(NoiseSampler, Where.xy / 1700 + float2(0, 0.4)).r;
float Warm = (0.55 + 0.45 * smoothstep(0.42, 0.66, 0.65 * Wide + 0.35 * Lumps)) * smoothstep(8, 34, Depth) * (1 - 0.75 * smoothstep(0.05, 0.3, River));

const float TileCm = 160;
float2 Tile = Where.xy / TileCm - 0.5, First = floor(Tile), Between = smoothstep(0.2, 0.8, Tile - First);
float2 AlongX = ddx(Where.xy) / MeltCm, AlongY = ddy(Where.xy) / MeltCm;
float3 Flow = 0;
[unroll] for (int Next = 0; Next < 4; ++Next)
{
    float2 Off = float2(Next % 2, Next / 2);
    float2 Way = Runs.SampleLevel(RunsSampler, ((First + Off + 0.5) * TileCm - Told) / Span, 0).rg * 255 - 127.5;
    float Angle = round(atan2(Way.y, Way.x + 0.001) * 3.8197) / 3.8197, C = cos(Angle), S = sin(Angle);
    float2 At = float2(dot(Where.xy, float2(C, S)), dot(Where.xy, float2(-S, C))) / MeltCm - float2(frac(Time * 55 / MeltCm), 0);
    float2 Weight = lerp(1 - Between, Between, Off);
    Flow += Weight.x * Weight.y * Melt.SampleGrad(MeltSampler, At, float2(dot(AlongX, float2(C, S)), dot(AlongX, float2(-S, C))), float2(dot(AlongY, float2(C, S)), dot(AlongY, float2(-S, C)))).rgb;
}
float Inside = (River - 0.56) * 290 + 44 * (Noise.Sample(NoiseSampler, Where.xy / 640).r - 0.62) + 16 * (Flow.g - 0.4) + 9 * (Noise.Sample(NoiseSampler, Where.xy / 90).r - 0.62);
float Stream = smoothstep(-1, 1, Inside), Piece = (Flow.g - 0.5) * 42, Skinned = max(-Inside, Piece);
float Open = smoothstep(0.5, -0.5, Skinned) * Stream;
// THE SKIN HAS A SIDE, dark, and the camera, which looks toward +X, sees it where the skin lies beyond the melt.
float Side = clamp(0.35 + 1.1 * ddy(Skinned) / min(ddy(Where.x), -0.02), 0.15, 1) * 17, Lip = smoothstep(0, 1, -Skinned / Side);

// BENT, so that the cracks do not lie in rows over a whole floor. By wide waves only (the noise at 8 by 8): narrow ones would pull a crack out like a flame.
float Pixels, Lines, Levels;
Noise.GetDimensions(0, Pixels, Lines, Levels);
float2 Bent = 1100 * float2(Noise.SampleLevel(NoiseSampler, Where.xy / 5200, Levels - 4).r, Noise.SampleLevel(NoiseSampler, Where.xy / 5200 + float2(0.37, 0.61), Levels - 4).r);
const float Round = 60;
float2 Drift = Run * 3 / max(length(Run), 3) * smoothstep(30, 72, Depth) * (1 - smoothstep(0, 0.3, River)) * Round;
float Turn = Time / Round + 1.1 * Noise.Sample(NoiseSampler, Where.xy / 3300).r;
float3 Seen = 0; float2 Tilt = 0, Own = 0; float Best = -1000;
[unroll] for (int Which = 0; Which < 2; ++Which)
{
    float Part = frac(Turn + 0.5 * Which), New = frac(floor(Turn + 0.5 * Which) * 0.618 + 0.37 * Which), Share = 1 - abs(2 * Part - 1);
    float2 At = Where.xy + Bent - Drift * (Part - 0.5) + SlabsCm * New * float2(1, 1.37);
    float3 Slab = Slabs.Sample(SlabsSampler, At / SlabsCm).rgb;
    float Edge = Slab.r * 80 - 21 - 2.5 * Warm - 90 * (1 - smoothstep(0.32, 0.56, Share));
    float Take = step(Best, Edge);
    Best = max(Best, Edge);
    Seen = lerp(Seen, Colour.Sample(ColourSampler, At / CrustCm).rgb, Take);
    Tilt = lerp(Tilt, Facing.Sample(FacingSampler, At / SlabsCm).rg * 2 - 1 + 0.3 * (Normals.Sample(NormalsSampler, At / CrustCm).rg * 2 - 1), Take);
    Own = lerp(Own, Slab.gb, Take);
}
float Whole = smoothstep(-1.0, 1.2, Best);
float Hot = saturate((Flow.r - 0.30) * 1.75 * (0.60 + 0.40 * smoothstep(0, 70, Inside)) - 0.34 * smoothstep(0.55, 0.72, Flow.b));
float3 Molten = lerp(float3(0.17, 0.0085, 0.0040), float3(0.72, 0.060, 0.0170), Hot) * lerp(0.06, 1, Lip);
// A WEAK PALE REFLECTION OF THE SKY, painted along the streaks. The sun has no mirror on the melt: it made whole stretches of a river pale pink.
Molten += float3(0.12, 0.080, 0.066) * smoothstep(0.50, 0.85, Flow.b) * smoothstep(0.60, 0.76, 0.7 * Noise.Sample(NoiseSampler, Where.xy / 1300).r + 0.3 * Noise.Sample(NoiseSampler, Where.xy / 420).r) * Lip;
float Heat = Warm * (0.15 + 0.85 * smoothstep(0, 7, -Best));
float3 Crack = lerp(float3(0.26, 0.0110, 0.0020), float3(0.75, 0.070, 0.0110), smoothstep(0.10, 0.55, Heat));
Crack = lerp(Crack, float3(1.0, 0.36, 0.05), smoothstep(0.55, 0.95, Heat)) * smoothstep(0, 0.22, Heat) * (1 - Whole);
Crack += float3(0.20, 0.0085, 0.0008) * exp(-max(Best, 0) / 13) * Whole * Warm * (1.1 - 0.6 * Own.y);
Glow = (Crack * (1 - Stream) + Molten * Open) * Fire;
Tilt *= lerp(1, 0.08, Open);
Tilt /= max(1, length(Tilt) / 0.95);
Skin = normalize(float3(Tilt, sqrt(saturate(1 - dot(Tilt, Tilt)))));
// A SATIN SHEEN toward the sun, as fresh crust has it.
Rough = lerp(0.72 - 0.10 * Own.x, 1, Open);
Shine = 0.15 * (1 - Open);
Shut = lerp(0.5 + 0.5 * Own.y, 1, Stream);
float Grey = (0.35 + 1.5 * Own.x) * lerp(Own.y * Whole, 0.65 + 0.5 * Flow.b, Stream) * lerp(1, 0.55 + 0.45 * smoothstep(0, 5, Skinned), smoothstep(-9, -6, Inside));
return dot(Seen, float3(0.3333, 0.3333, 0.3333)) * float3(0.61, 1.05, 2.06) * Bright * (Grey * (1 - Open) + 0.02) * (1 - 0.60 * exp(-max(Depth, 0) / 14));
"""

#: Broken stone by the place in the model. Tone holds what the models wrote on each corner: brightness, light, ash. NEAR THE LAVA it is burnt black, and its
#: foot is lit by it; `Glow` is nothing for what stands on walked ground. `Fronts` is how much brighter its upright faces are, which no sun reaches.
#: THE LUMPS OF BROKEN LAVA, pitted. Between them lies the ground's own picture of small rubble (the colour's blue part). The deep places of a heap at the lava glow.
RUBBLE = """
float3 Block = Rubble.Sample(RubbleSampler, Where.xy / 800).rgb;
float2 Pit = Pits.Sample(PitsSampler, UV).rg;
float Small = Tone.b, Red = lerp(smoothstep(0.80, 0.90, Tone.r), smoothstep(0.80, 0.86, Block.g), Small);
float Lump = lerp(min(Tone.r, 0.65), min(Block.g, 0.65), Small), Light = lerp(Tone.g * Pit.r, Block.b, Small);
Rough = 0.72;
Open = 0.35 + 0.65 * Light;
float Near = saturate(1 - (Where.z - LavaAt) / 60), Moves = Noise.Sample(NoiseSampler, Where.xy / 420).r;
Glow = float3(0.080, 0.0038, 0.0008) * Near * Near * smoothstep(0.45, 0.1, lerp(Tone.g, Block.b, Small)) * smoothstep(0.55, 0.80, Moves) * Fire;
float Hazy = 0.33 * Haze * smoothstep(350, 950, Lands.SampleLevel(LandsSampler, (Where.xy - float2(FromX, FromY)) / float2(SpanX, SpanY), 0).g * 1000 - 50);
Glow += HAZE * Hazy;
return (1 - Hazy) * CLINKER * (0.25 + 1.3 * Lump) * Light * Bright * lerp(DARK, RED, Red);
"""

BROKEN = """
float2 Seen = Mask.Sample(MaskSampler, UV * Tiles).rg;
float Above = Where.z - LavaAt;
float Near = Shines * saturate(1 - Above / 60);
float3 Stone = Colour.Sample(ColourSampler, UV * Tiles).rgb;
// NEUTRAL, as the ground is.
Stone = dot(Stone, float3(0.3333, 0.3333, 0.3333)) * float3(0.98, 1.0, 1.07);
float Ash = Tone.b * smoothstep(0.55, 0.95, N.z) * smoothstep(0.25, 0.6, Tone.b + dot(Stone, float3(2.2, 2.2, 2.2)) - 0.45);
Rough = lerp(Seen.r, 0.95, Ash);
Open = Seen.g * Tone.g;
float Moves = Noise.Sample(NoiseSampler, Where.xy / 420 + Time * float2(0.008, 0.005)).r;
float Lit = Near * Near * Near * saturate(1.3 - max(N.z, 0) * 1.5) * smoothstep(0.25, 0.75, Moves);
Glow = lerp(float3(0.17, 0.0085, 0.0040), float3(0.45, 0.032, 0.010), Lit) * Lit * Fire * (0.6 + 5 * Stone.r);
Stone = lerp(Stone * Tone.r * 2, float3(0.108, 0.110, 0.115) * (0.8 + 1.4 * Stone.r), Ash);
Glow += Stone * Tone.g * Fill * saturate(1 - N.z * 1.6) * smoothstep(-0.75, 0.05, N.z);
return Stone * Tone.g * Bright * lerp(1, 0.22, sqrt(Near)) * lerp(Fronts, 1, saturate(N.z * 1.6));
"""

IRON = """
float3 Told = Mask.Sample(MaskSampler, UV).rgb;
Rough = lerp(Told.r, 0.94, 0.65);
Open = Told.g * Tone.g;
return Colour.Sample(ColourSampler, UV).rgb * WARM * Tone.r * 2 * Tone.g * Bright;
"""


#: Coals inside the furnace. How hot each is, its corners say.
COAL = """
float Moves = Noise.Sample(NoiseSampler, Where.yz / 300 + Time * float2(0.010, 0.007)).r;
float Hot = saturate(Tone.r * (0.6 + 0.8 * Moves));
Glow = lerp(float3(0.10, 0.003, 0.0002), float3(1.0, 0.16, 0.010), Hot * Hot) * Fire * (0.5 + 0.7 * Moves);
return float3(0.010, 0.008, 0.007);
"""


#: Smoke over the open lava: two layers of the noise picture that rise at different speeds, dark, a little red near the lava, thin everywhere and gone at the
#: sheet's edges. SPARKS are in the same sheet, a few at a time, each in a square of its own that rises: no particles, no second draw. UV.x runs up the sheet.
SMOKE = """
float Own = frac(dot(Middle.xy, float2(0.00137, 0.00291)));
float2 At = Where.yx / float2(1500, 900) + Own;
float One = Noise.Sample(NoiseSampler, At - Time * float2(0.004, 0.030)).r;
float Two = Noise.Sample(NoiseSampler, At * 2.3 + One * 0.12 - Time * float2(-0.006, 0.052)).r;
float Edge = smoothstep(0, 0.30, UV.x) * smoothstep(1, 0.35, UV.x) * smoothstep(0, 0.32, UV.y) * smoothstep(1, 0.68, UV.y);
float Thick = smoothstep(0.38, 0.95, One * 0.62 + Two * 0.52) * Edge;
float2 Net = float2(UV.y * 9, UV.x * 5 - Time * 0.23);
float2 Cell = floor(Net), In = frac(Net);
float3 Luck = frac(sin(float3(dot(Cell, float2(127.1, 311.7)), dot(Cell, float2(269.5, 183.3)), dot(Cell, float2(419.2, 371.9))) + Own * 6.0) * 43758.5);
float2 Off = (In - 0.25 - 0.5 * Luck.xy - float2(0.10 * sin(Time * 1.7 + Luck.x * 40), 0)) * float2(100, 130);
float Spark = step(0.90, Luck.z) * saturate(1.6 - length(Off * float2(1, 0.45))) * smoothstep(0.02, 0.12, UV.x) * smoothstep(0.95, 0.40, UV.x) * (0.5 + 0.5 * sin(Time * 7 + Luck.y * 50));
Cover = saturate(Thick * Most + Spark);
return lerp(float3(0.040, 0.034, 0.031) + float3(0.050, 0.0070, 0.0006) * smoothstep(0.55, 0, UV.x), float3(1.0, 0.20, 0.015) * Fire, saturate(Spark * 2));
"""


#: THE AIR (`FCataclysmIslandAir` in the game says how much of everything there is). Each model is loose squares: UV is the corner, UV1 and UV2 are four numbers of
#: luck. ONE WIND: it blows across the picture and swings by twenty degrees to each side within a minute. `Start` is where a square was built.
WIND = """
float2 Blown = Wind * float2(3.3 * sin(Time * 0.105), Time), Blows = Wind * float2(0.35 * cos(Time * 0.105), 1);
float3 Start = Where - float3((UV - 0.5) * 2, 0);
"""
#: A square that faces the camera with half sides `Half`, turned by `Turn` in the picture.
FACES = """
float3 To = normalize(Eye - At), Right = normalize(cross(float3(0, 0, 1), To)), Up = cross(To, Right);
float2 Corner = (UV - 0.5) * 2 * Half;
Corner = float2(Corner.x * cos(Turn) - Corner.y * sin(Turn), Corner.x * sin(Turn) + Corner.y * cos(Turn));
return At + Right * Corner.x + Up * Corner.y - Where;
"""
#: FALLING ASH. A flake stays where it is in the world while the player runs: a box round what the camera sees takes it in at the other side when it leaves. AT THE BOX'S SIDES
#: and in the last 20 cm over the ground it is too small to be seen, so none is born or dies in the picture.
FLAKES_GO = WIND + """
float3 Box = float3(BoxX, BoxY, BoxZ);
float Turns = Time * lerp(0.5, 1.5, Luck.z);
float2 Sways = 9 * float2(sin(Turns * 1.3 + Luck.x * 40), cos(Turns + Luck.y * 40));
float3 Flown = float3(Start.xy + Blown + Sways, Start.z - FloorAt - Falls * lerp(0.67, 1.33, Luck.x) * Time);
float3 Low = float3(Eye.xy + float2(0.577 * (Eye.z - FloorAt), 0) - Box.xy / 2, 0);
float3 In = frac((Flown - Low) / Box) * Box, Off = min(In, Box - In);
float3 At = Low + In + float3(0, 0, FloorAt);
float Far = distance(Eye, At);
float Wide = max(lerp(Small, Large, pow(Luck.y, 1.4)) * (Luck.w > 0.96 ? 1.5 : 1), Far * 0.0013);
Wide *= saturate(Off.x / 90) * saturate(Off.y / 90) * saturate(In.z / 20) * saturate((Box.z - In.z) / 60) * saturate(Far / 60 - 1.5);
float2 Half = 0.5 * Wide * float2(1, lerp(0.4, 1, abs(cos(Turns * 1.7 + Luck.w * 9))));
float Turn = Turns + Luck.w * 6.28;
""" + FACES
#: Torn at its edge, each otherwise; a small one is two or three points wide and only a grey speck.
FLAKES_SEEN = """
float2 Out = UV * 2 - 1;
float Torn = Noise.Sample(NoiseSampler, UV * 0.22 + floor(Luck.xy * 7) * 0.143).r - 0.62;
Cover = 0.92 * smoothstep(0, 0.18, 0.86 - length(Out * float2(1, 1.25)) - 1.5 * Torn);
return float3(1.0, 0.97, 0.94) * Bright * lerp(0.62, 1.12, Luck.w);
"""
#: SMOKE: a piece rises off the lava, drifts with the wind, grows, tears apart and is gone after four to six seconds; then it begins again.
AGE = "float Life = lerp(4, 6, Luck.y), Age = frac(Time / Life + Luck.x), Round = floor(Time / Life + Luck.x);\n"
SMOKE_GO = WIND + AGE + """
float3 At = Start + float3(Blows * Age * Life * 0.8, 25 + Rises * pow(Age, 0.8));
At.xy += 90 * (frac(sin(Round * float2(12.99, 78.23) + Luck.xw * 50) * 43758.5) - 0.5);
float2 Half = 0.5 * Size * lerp(0.45, 1.15, Age) * lerp(0.8, 1.15, Luck.w);
float Turn = Luck.w * 6.28 + 0.5 * (Luck.x - 0.5) * Age;
""" + FACES
#: OVER WALKED GROUND it is thinner: what counts is what lies behind each point of it, as the camera looks. A little red from below only in its first half metre.
SMOKE_SEEN = AGE + """
// STRETCHED ALONG THE WIND AND TORN by two layers of noise, so that no piece is a disc.
float2 Span = (UV * 2 - 1) * float2(1, 1.35);
float Out = length(Span);
float One = Noise.Sample(NoiseSampler, UV * 0.33 + Luck.xy * 7 + Round * 0.37 + Time * 0.010).r - 0.62;
float Two = Noise.Sample(NoiseSampler, UV * 0.85 + One * 0.5 + Luck.zw * 5 - Time * 0.025).r - 0.62;
float Thick = smoothstep(0, 1.0, 0.72 - Out + 2.9 * One + 1.7 * Two - 0.35 * Age) * smoothstep(1, 0.45, Out);
float2 Behind = Eye.xy + (Where.xy - Eye.xy) * (Eye.z - FloorAt) / max(Eye.z - Where.z, 50);
float Away = Lands.SampleLevel(LandsSampler, (Behind - float2(FromX, FromY)) / float2(SpanX, SpanY), 0).g * 1000 - 50;
Cover = Most * Luck.z * Thick * smoothstep(0, 0.18, Age) * smoothstep(1, 0.5, Age) * lerp(0.4, 1, smoothstep(0, 150, Away)) * saturate((Behinds - Before) / 50);
return Bright * float3(1.04, 1.0, 0.97) + float3(0.080, 0.010, 0.001) * smoothstep(70, 10, Where.z - LavaAt);
"""
#: SPARKS over open lava: they fly up, slow down and go out within a second and a half.
SPARK = """
float Every = lerp(1.7, 3.4, Luck.y), Lives = lerp(0.7, 1.5, Luck.z), Since = frac(Time / Every + Luck.x) * Every, Round = floor(Time / Every + Luck.x);
float Age = saturate(Since / Lives);
"""
SPARKS_GO = WIND + SPARK + """
float2 Else = frac(sin(Round * float2(12.99, 78.23) + Luck.xw * 50) * 43758.5);
float3 At = Start + float3((Else - 0.5) * 90 + Blows * Since * 0.7 + 7 * sin(Since * 7 + Luck.w * 40), 4 + Rises * lerp(0.6, 1.25, Else.x) * Age * (1.5 - 0.5 * Age));
float Wide = max(Size * lerp(0.7, 1.35, Luck.w), distance(Eye, At) * 0.0014) * step(Since, Lives);
float2 Half = 0.5 * Wide * float2(1, 1.7);
float Turn = 0.5 * sin(Since * 7 + Luck.w * 40);
""" + FACES
SPARKS_SEEN = SPARK + """
Cover = smoothstep(1, 0.45, length(UV * 2 - 1)) * smoothstep(1, 0.8, Age);
return Bright * lerp(float3(1.0, 0.40, 0.060), float3(0.22, 0.012, 0.001), sqrt(Age));
"""


def there(path: str):
    return unreal.EditorAssetLibrary.load_asset(path) or fx.stop(f"{path} is not there")


def import_file(file: pathlib.Path, name: str, options=None) -> None:
    replace(f"{HERE}/{name}")
    task = unreal.AssetImportTask()
    values = {"filename": str(file), "destination_path": HERE, "destination_name": name, "automated": True, "save": False, "replace_existing": True}
    if options:
        values |= {"options": options, "factory": unreal.FbxFactory()}
    for key, value in values.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def pictures(folder: pathlib.Path, wanted=None) -> None:
    kinds, wrap = unreal.TextureCompressionSettings, unreal.TextureAddress.TA_WRAP
    for one in (*(f"{surface}_{kind}" for surface in SURFACES for kind in KINDS), "slabs", "slabs_normal", "skin", "skin_normal", "ropes", "ropes_normal", *GROUND_NEW, "melt", "fields"):
        if wanted and one not in wanted:
            continue
        name = f"T_Lava_{one}"
        import_file(folder / f"lava_{one}.png", name)
        made = there(f"{HERE}/{name}")
        squeezed = kinds.TC_NORMALMAP if one.endswith("_normal") else kinds.TC_VECTOR_DISPLACEMENTMAP if one == "fields" else kinds.TC_BC7
        # NEVER STREAMED, for the reason `generate_dungeon_stone.py` gives.
        for key, value in {"srgb": one.endswith("_colour"), "compression_settings": squeezed, "address_x": wrap, "address_y": wrap, "never_stream": True}.items():
            fx.set_and_check(made, key, value)
        fx.save(made)


def begun(name: str, tangent: bool):
    replace(f"{HERE}/M_Lava_{name}")
    made = fx.create(f"M_Lava_{name}", HERE, unreal.Material, unreal.MaterialFactoryNew())
    fx.set_and_check(made, "used_with_instanced_static_meshes", True)
    fx.set_and_check(made, "tangent_space_normal", tangent)
    return made, fx.Graph(made)


def picture(g, path: str, sampler: str):
    return g.node(unreal.MaterialExpressionTextureObject, texture=there(path), sampler_type=getattr(unreal.MaterialSamplerType, f"SAMPLERTYPE_{sampler}"))


def three(g, path: str, names=("Colour", "Normals", "Mask")) -> dict:
    return {name: picture(g, path + kind, sampler) for name, kind, sampler in zip(names, KINDS, ("COLOR", "NORMAL", "LINEAR_COLOR"), strict=True) if name}


def number(g, name: str, value: float):
    return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)


def finish(g, made, seen, more: tuple, skin=None, shine=0.3) -> None:
    where = {"return": "BASE_COLOR", "Skin": "NORMAL", "Rough": "ROUGHNESS", "Open": "AMBIENT_OCCLUSION", "Shut": "AMBIENT_OCCLUSION", "Shine": "SPECULAR", "Glow": "EMISSIVE_COLOR"}
    for out in ("return", *more):
        g.out((seen, out), getattr(unreal.MaterialProperty, f"MP_{where[out]}"))
    if skin:
        g.out(skin, unreal.MaterialProperty.MP_NORMAL)
    if shine is not None:
        g.out(g.number(shine), unreal.MaterialProperty.MP_SPECULAR)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)


def materials() -> None:
    kinds = {"Skin": THREE, "Rough": ONE, "Open": ONE, "Shut": ONE, "Shine": ONE, "Glow": THREE}

    def outs(*names):
        return tuple((name, kinds[name]) for name in names)

    noise = f"{fx.TEXTURES}/T_FX_Noise"
    made, g = begun("Ground", False)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "Bright": number(g, "Bright", GROUND_BRIGHT), "Fields": picture(g, f"{HERE}/T_Lava_fields", "LINEAR_COLOR")}
    asked |= {"Dusts": picture(g, f"{HERE}/T_Lava_dust", "LINEAR_COLOR"), "Broken": picture(g, f"{HERE}/T_Lava_broken", "LINEAR_COLOR"), "BrokenFacing": picture(g, f"{HERE}/T_Lava_broken_normal", "NORMAL"),
              "Cracks": picture(g, f"{HERE}/T_Lava_cracks", "LINEAR_COLOR")}
    asked |= {"Ropes": picture(g, f"{HERE}/T_Lava_ropes", "LINEAR_COLOR"), "RopesFacing": picture(g, f"{HERE}/T_Lava_ropes_normal", "NORMAL")}
    asked |= {"Rubble": picture(g, f"{HERE}/T_Lava_clinker", "LINEAR_COLOR"), "RubbleFacing": picture(g, f"{HERE}/T_Lava_clinker_normal", "NORMAL")}
    # THE GAME PUTS ITS OWN PICTURE HERE.
    asked["Lands"] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Lands", texture=there(f"{HERE}/T_Lava_fields"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    asked |= {name: number(g, name, value) for name, value in RUNS.items() if name != "FloorAt"}
    asked |= {"Slabs": picture(g, f"{HERE}/T_Lava_slabs", "LINEAR_COLOR"), "Facing": picture(g, f"{HERE}/T_Lava_slabs_normal", "NORMAL")}
    asked |= {"N": g.node(unreal.MaterialExpressionVertexNormalWS), "LavaAt": number(g, "LavaAt", -65.0), "Fire": number(g, "Fire", FIRE), "Noise": picture(g, noise, "MASKS")}
    asked["Haze"] = number(g, "Haze", 1.0)
    ground = GROUND
    for part, much in GROUND_PARTS.items():
        ground = re.sub(rf"\b{part}\b", much, ground)
    finish(g, made, code(g, ground, asked, THREE, outs("Skin", "Rough", "Open", "Shine", "Glow")), ("Skin", "Rough", "Open", "Shine", "Glow"), shine=None)

    made, g = begun("Lava", False)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "Time": g.node(unreal.MaterialExpressionTime), "Bright": number(g, "Bright", CRUST_BRIGHT), "Fire": number(g, "Fire", FIRE)}
    asked |= three(g, f"{HERE}/T_Lava_crust_", ("Colour", "Normals", None)) | {"Slabs": picture(g, f"{HERE}/T_Lava_skin", "LINEAR_COLOR"), "Facing": picture(g, f"{HERE}/T_Lava_skin_normal", "NORMAL"), "Melt": picture(g, f"{HERE}/T_Lava_melt", "LINEAR_COLOR"), "Noise": picture(g, noise, "MASKS")}
    level = number(g, "LavaAt", -65.0)
    asked |= {"SlabsCm": g.number(DRIFT_CM), "MeltCm": g.number(640.0), "CrustCm": g.number(700.0), "LavaAt": level} | {name: number(g, name, value) for name, value in RUNS.items()}
    # THE GAME PUTS ITS OWN PICTURE HERE. Until then nothing runs.
    asked["Runs"] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Runs", texture=there(f"{HERE}/T_Lava_fields"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    # ITS SURFACE GOES WHERE ITS LEVEL IS: one number moves it, its shores and what glows beside it.
    lifts = code(g, "return float3(0, 0, LavaAt - BuiltAt);", {"LavaAt": level, "BuiltAt": number(g, "BuiltAt", -65.0)}, THREE, ())
    g.out(lifts, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    finish(g, made, code(g, LAVA.replace("FASTEST", f"{FASTEST:.1f}"), asked, THREE, outs("Skin", "Rough", "Shut", "Shine", "Glow")), ("Skin", "Rough", "Shut", "Shine", "Glow"), shine=None)

    made, g = begun("Broken", True)
    place = g.node(unreal.MaterialExpressionTextureCoordinate)
    tiles = number(g, "Tiles", 1.0)
    asked = {"UV": place, "Tiles": tiles, "Tone": g.node(unreal.MaterialExpressionVertexColor), "N": g.node(unreal.MaterialExpressionVertexNormalWS), "Where": g.node(unreal.MaterialExpressionWorldPosition),
             "Time": g.node(unreal.MaterialExpressionTime), "Bright": number(g, "Bright", 0.5), "Shines": number(g, "Glow", 0.0), "LavaAt": number(g, "LavaAt", -65.0), "Fronts": number(g, "Fronts", 1.0), "Fill": number(g, "Fill", 0.0),  "Fire": number(g, "Fire", FIRE),
             "Noise": picture(g, noise, "MASKS")}
    asked |= three(g, PLAIN, ("Colour", None, "Mask"))
    seen = code(g, BROKEN, asked, THREE, outs("Rough", "Open", "Glow"))
    bent = g.node(unreal.MaterialExpressionTextureSample, texture=there(f"{PLAIN}normal"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    wider = g.node(unreal.MaterialExpressionMultiply)
    g.wire(place, wider, "A")
    g.wire(tiles, wider, "B")
    g.wire(wider, bent, "UVs")
    finish(g, made, seen, ("Rough", "Open", "Glow"), bent)

    # LUMPS have the relief of their pits, and what lies between them that of the ground's picture.
    made, g = begun("Rubble", True)
    place, tone = g.node(unreal.MaterialExpressionTextureCoordinate), g.node(unreal.MaterialExpressionVertexColor)
    asked = {"UV": place, "Tone": tone, "Where": g.node(unreal.MaterialExpressionWorldPosition), "Bright": number(g, "Bright", 1.0), "LavaAt": number(g, "LavaAt", -65.0), "Fire": number(g, "Fire", FIRE),
             "Noise": picture(g, noise, "MASKS"), "Rubble": picture(g, f"{HERE}/T_Lava_clinker", "LINEAR_COLOR"), "Pits": picture(g, f"{HERE}/T_Lava_pitted", "LINEAR_COLOR")}
    asked["Lands"] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Lands", texture=there(f"{HERE}/T_Lava_fields"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    asked |= {name: number(g, name, value) for name, value in RUNS.items() if name != "FloorAt"} | {"Haze": number(g, "Haze", 1.0)}
    lumps = RUBBLE
    for part, much in GROUND_PARTS.items():
        lumps = re.sub(rf"\b{part}\b", much, lumps)
    seen = code(g, lumps, asked, THREE, outs("Rough", "Open", "Glow"))
    bent = code(g, "float3 Way = Facing.Sample(FacingSampler, UV).rgb * 2 - 1; return normalize(lerp(float3(Way.rg, sqrt(saturate(1 - dot(Way.rg, Way.rg)))), float3(0, 0, 1), Tone.b));",
                {"UV": place, "Tone": tone, "Facing": picture(g, f"{HERE}/T_Lava_pitted_normal", "NORMAL")}, THREE, ())
    finish(g, made, seen, ("Rough", "Open", "Glow"), bent, shine=0.10)

    # DULL: the sun's reflection made one part of a road brighter than the rock.
    for name, look, bright in (("Iron", "iron", IRON_BRIGHT), ("Wood", "wood", WOOD_BRIGHT)):
        made, g = begun(name, True)
        asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Tone": g.node(unreal.MaterialExpressionVertexColor), "Bright": number(g, "Bright", bright)}
        asked |= three(g, f"{HERE}/T_Lava_{look}_", ("Colour", None, "Mask"))
        bent = g.node(unreal.MaterialExpressionTextureSample, texture=there(f"{HERE}/T_Lava_{look}_normal"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        finish(g, made, code(g, IRON.replace("WARM", WARM), asked, THREE, outs("Rough", "Open")), ("Rough", "Open"), bent, shine=0.10)

    made, g = begun("Coal", True)
    asked = {"Where": g.node(unreal.MaterialExpressionWorldPosition), "Tone": g.node(unreal.MaterialExpressionVertexColor), "Time": g.node(unreal.MaterialExpressionTime), "Fire": number(g, "Fire", FIRE),
             "Noise": picture(g, noise, "MASKS")}
    finish(g, made, code(g, COAL, asked, THREE, outs("Glow")), ("Glow",))

    made, g = begun("Smoke", True)
    for key, value in {"blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT}.items():
        fx.set_and_check(made, key, value)
    asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Where": g.node(unreal.MaterialExpressionWorldPosition), "Middle": g.node(unreal.MaterialExpressionObjectPositionWS),
             "Time": g.node(unreal.MaterialExpressionTime), "Most": number(g, "Most", SMOKE_MOST), "Fire": number(g, "Fire", FIRE), "Noise": picture(g, noise, "MASKS")}
    seen = code(g, SMOKE, asked, THREE, (("Cover", ONE),))
    g.out((seen, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out((seen, "Cover"), unreal.MaterialProperty.MP_OPACITY)
    fx.LIBRARY.recompile_material(made)
    fx.save(made)

    air(noise)

    for name, (bright, fronts) in (STONES | IN_THE_LAVA).items():
        replace(f"{HERE}/{name}")
        one = fx.create(name, HERE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        fx.LIBRARY.set_material_instance_parent(one, there(f"{HERE}/M_Lava_Broken"))
        for key, value in {"Bright": bright, "Fronts": fronts, "Glow": float(name not in STONES), "Fill": FILL * (name in STONES) * DARKER.get(name, 1.0)}.items():
            fx.LIBRARY.set_material_instance_scalar_parameter_value(one, key, value)
            if abs(fx.LIBRARY.get_material_instance_scalar_parameter_value(one, key) - value) > 1e-4:
                fx.stop(f"{name}: {key} did not take {value}")
        fx.save(one)


def air(noise: str) -> None:
    """Three materials without light of their own, each of which moves the squares of its model."""
    for name, go, look, numbers in (("AirFlakes", FLAKES_GO, FLAKES_SEEN, {"BoxX": 1400.0, "BoxY": 2400.0, "BoxZ": 600.0, "Small": 1.4, "Large": 4.5, "Falls": 45.0, "Bright": 0.17}),
                                    ("AirSmoke", SMOKE_GO, SMOKE_SEEN, {"Size": 300.0, "Rises": 260.0, "Most": 0.52, "Bright": 0.10}), ("AirSparks", SPARKS_GO, SPARKS_SEEN, {"Size": 2.0, "Rises": 170.0, "Bright": 2.2})):
        made, g = begun(name, True)
        for key, value in {"blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "two_sided": True}.items():
            fx.set_and_check(made, key, value)
        if name != "AirSmoke":
            # TWO OR THREE POINTS WIDE AND MOVING: the picture's smoothing drew each as a dotted line, so they are drawn after it.
            fx.set_and_check(made, "translucency_pass", unreal.MaterialTranslucencyPass.MTP_AFTER_MOTION_BLUR)
        one, two = (g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=k) for k in (1, 2))
        both = g.node(unreal.MaterialExpressionAppendVector)
        g.wire(one, both, "A")
        g.wire(two, both, "B")
        asked = {"UV": g.node(unreal.MaterialExpressionTextureCoordinate), "Luck": both, "Where": g.node(unreal.MaterialExpressionWorldPosition), "Eye": g.node(unreal.MaterialExpressionCameraPositionWS),
                 "Time": g.node(unreal.MaterialExpressionTime), "Wind": number(g, "Wind", 60.0), "LavaAt": number(g, "LavaAt", -65.0)}
        asked |= {key: number(g, key, value) for key, value in (RUNS | numbers).items()}
        g.out(code(g, go, asked, THREE), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
        asked["Noise"] = picture(g, noise, "MASKS")
        if name == "AirSmoke":
            asked["Lands"] = g.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Lands", texture=there(f"{HERE}/T_Lava_fields"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            asked |= {"Behinds": g.node(unreal.MaterialExpressionSceneDepth), "Before": g.node(unreal.MaterialExpressionPixelDepth)}
        seen = code(g, look, asked, THREE, (("Cover", ONE),))
        g.out((seen, "return"), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        g.out((seen, "Cover"), unreal.MaterialProperty.MP_OPACITY)
        fx.LIBRARY.recompile_material(made)
        fx.save(made)


def models(folder: pathlib.Path, only: tuple = ()) -> None:
    for name in only or MODELS + THINGS:
        ui = unreal.FbxImportUI()
        ui.import_as_skeletal = ui.import_materials = ui.import_textures = ui.import_animations = False
        ui.import_mesh, ui.automated_import_should_detect_type = True, False
        ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        for key, value in {"combine_meshes": True, "auto_generate_collision": False, "generate_lightmap_u_vs": False, "normal_import_method": unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                           "vertex_color_import_option": unreal.VertexColorImportOption.REPLACE}.items():
            ui.static_mesh_import_data.set_editor_property(key, value)
        import_file(folder / f"{name}.fbx", f"SM_Lava_{name}", ui)
        made = there(f"{HERE}/SM_Lava_{name}")
        for slot, seen in enumerate(made.static_materials):
            look = str(seen.material_slot_name).removeprefix("lava_")
            wears = LOOKS[look] if name in THINGS else "M_Lava_Iron" if name.startswith(("plates", "rail")) else "M_Lava_Broken"
            made.set_material(slot, there(f"{HERE}/{wears}"))
        fx.save(made)
        size = made.get_bounding_box()
        unreal.log(f"LAVA MODEL {name}: {made.get_num_triangles(0)} triangles, from {size.min} to {size.max}")


def build() -> None:
    if os.environ.get("CATACLYSM_LAVA_ONLY") == "materials":
        if os.environ.get("CATACLYSM_LAVA_ISLANDS"):
            pictures(pathlib.Path(os.environ["CATACLYSM_LAVA_ISLANDS"]), ("slabs", "slabs_normal", "skin", "skin_normal", "melt"))
        materials()
    elif os.environ.get("CATACLYSM_LAVA_ONLY") == "loose":
        materials()
        models(pathlib.Path(os.environ["CATACLYSM_LAVA_ISLANDS"]), ("heap_6", "heap_7", "heap_8", "heap_9"))
    elif os.environ.get("CATACLYSM_LAVA_ONLY") == "ground":
        folder = pathlib.Path(os.environ["CATACLYSM_LAVA_ISLANDS"])
        pictures(folder, ("ropes", "ropes_normal", *GROUND_NEW))
        materials()
        models(folder, tuple(name for name in THINGS if name.startswith("heap")))
    else:
        folder = pathlib.Path(os.environ.get("CATACLYSM_LAVA_ISLANDS") or fx.stop("CATACLYSM_LAVA_ISLANDS does not name the folder of the pictures and models"))
        wanted = [f"lava_{surface}_{kind}.png" for surface in SURFACES for kind in KINDS] + ["lava_slabs.png", "lava_slabs_normal.png", "lava_skin.png", "lava_skin_normal.png", "lava_ropes.png", "lava_ropes_normal.png", *(f"lava_{one}.png" for one in GROUND_NEW), "lava_melt.png", "lava_fields.png"] + [f"{name}.fbx" for name in MODELS + THINGS]
        missing = [name for name in wanted if not (folder / name).is_file()]
        if missing:
            fx.stop(f"not in {folder}: {', '.join(missing)}")
        pictures(folder)
        materials()
        models(folder)
    unreal.log("Made the lava islands' ground, lava, iron and broken rock.")


if __name__ == "__main__":
    try:
        build()
    except SystemExit:
        raise
    except Exception as error:  # noqa: BLE001 -- report and fail, do not hide
        unreal.log_error(f"Building the lava islands raised {type(error).__name__}: {error}")
        sys.exit(1)
